"""Check both macOS slices and ad hoc signature integrity, including all resource files."""
from pathlib import Path
from macholib.MachO import MachO
import struct, plistlib, subprocess, hashlib, json
if not __debug__: raise AssertionError('do not run with optimizations')
root = Path('dist/macOS/Initial D GBA ROM Builder.app/Contents')
info = (root/'Info.plist').read_bytes()
plist = plistlib.loads(info)
resources = (root/'_CodeSignature/CodeResources').read_bytes()
res = plistlib.loads(resources)
names={str(f.relative_to(root)) for f in (root/'Resources').rglob('*') if f.is_file()}
assert names == {'Resources/Builder.applescript','Resources/InitialD-084.idpkg'}
assert set(res['files2'])==names==set(res['files'])
for name in names:
    content=(root/name).read_bytes()
    assert res['files2'][name]['hash2']==hashlib.sha256(content).digest()
    assert res['files2'][name]['hash']==res['files'][name]==hashlib.sha1(content).digest()
assert (root/'Resources/Builder.applescript').read_bytes()==Path('resources/Builder.applescript').read_bytes()
script = (root/'Resources/Builder.applescript').read_text()
assert 'v0.8.4 Hotfix' in script
assert 'ROM Builder 0.8.4' in script and 'InitialD-GBA-v0.8.4.gba' in script
assert info==Path('resources/Info.plist').read_bytes()
binary = root/'MacOS'/plist['CFBundleExecutable']
raw = binary.read_bytes()
assert binary.stat().st_mode & 0o111
assert plist['CFBundleShortVersionString']=='0.8.4' and plist['CFBundleVersion']=='84' and plist['LSMinimumSystemVersion']=='12.0'
results=json.loads(Path('build/results.json').read_text())
rom=results['rom_sha256']
model = MachO(str(binary))
assert len(model.headers)==2
assert {x.header.cputype for x in model.headers}=={0x1000007,0x100000c}
sha = lambda x: hashlib.sha256(x).digest()
checks = []
for h in model.headers:
    assert h.offset % 16384==0 and h.header.filetype==2
    data = raw[h.offset:h.offset+h.size]
    assert rom.encode() in data and results['gd_sha256'].encode() in data
    assert b'InitialD-084.idpkg' in data and b'/usr/bin/osascript' in data
    libs=[d.split(bytes(1))[0].decode() for l,c,d in h.commands if l.cmd == 12]
    assert libs == ['/usr/lib/libSystem.B.dylib'],libs
    cmd = {l.cmd:c for l,c,d in h.commands}
    assert cmd[50].minos==0xc0000 and cmd[50].platform==1
    assert 0x80000028 in cmd
    le = next(c for l,c,d in h.commands if l.cmd==25 and c.segname.startswith(b'__LINKEDIT'))
    assert le.fileoff + le.filesize == len(data)
    assert 29 in cmd and cmd[29].dataoff+cmd[29].datasize==len(data)
    offset = cmd[29].dataoff
    blob = data[offset:]
    get = lambda x,i: struct.unpack_from('>I',x,i)[0]
    assert get(blob,0)==0xfade0cc0 and get(blob,8)==3
    assert 0<=len(blob)-get(blob,4)<16
    blocks = {}
    for k in range(3):
        kind,pos=struct.unpack_from('>II',blob,12+8*k)
        blocks[kind]=blob[pos:pos+get(blob,pos+4)]
    cd = blocks[0]
    assert get(cd,0)==0xfade0c02 and get(cd,12)==2
    assert get(cd,24)==3 and get(cd,32)==offset
    assert cd[get(cd,20):].split(bytes(1))[0].decode()==plist['CFBundleIdentifier']
    assert cd[36:40]==bytes([32,2,0,12])
    pos = get(cd,16)
    for j,content in enumerate([info, blocks[2], resources]):
        assert cd[pos-32*(j+1):pos-32*j] == sha(content)
    pages = get(cd,28)
    assert pages==(offset+4095)//4096
    for j in range(pages):
        assert cd[pos+32*j:pos+32*(j+1)]==sha(data[4096*j:min(offset,4096*(j+1))])
    checks.append({'arch':'arm64' if h.header.cputype==0x100000c else 'x86_64',
                   'adhoc_pages_checked':pages,'special_slots_verified':3,'cdhash':sha(cd).hex()[:40]})
print(json.dumps({'check':'static-only','on_macos':False,'resources_verified':sorted(names),'target_rom':rom,'slices':checks,
                  'sha256':sha(raw).hex(),'size':len(raw)},indent=2))
