"""Assemble a conventional local ad hoc macOS app. Nothing is notarized."""
from pathlib import Path
import struct
from hashlib import sha256, sha1
import shutil
import plistlib

out = Path('dist/macOS/Initial D GBA ROM Builder.app/Contents')
out.mkdir(exist_ok=True, parents=True)
(out/'MacOS').mkdir(exist_ok=True)
(out/'_CodeSignature').mkdir(exist_ok=True)
info = Path('resources/Info.plist').read_bytes()
(out/'Info.plist').write_bytes(info)
bundle = plistlib.loads(info)
ident = bundle['CFBundleIdentifier'].encode() + bytes(1)
rules = {'^Resources/': True, '^Resources/.*\\.lproj/': {'optional': True, 'weight': 1000},
         '^Resources/.*\\.lproj/locversion.plist$': {'omit': True, 'weight': 1100},
         '^Resources/Base\\.lproj/': {'weight': 1010}, '^version.plist$': True}
rules2 = {**rules, '^.*': True,
          '^[^/]+$': {'nested': True, 'weight': 10}, '^.*\\.dSYM($|/)': {'weight': 11},
          '^(.*/)?\\.DS_Store$': {'omit': True, 'weight': 2000},
          '^(Frameworks|SharedFrameworks|PlugIns|Plug-ins|XPCServices|Helpers|MacOS|Library/(Automator|Spotlight|LoginItems))/': {'nested': True, 'weight': 10},
          '^Info\\.plist$': {'omit': True, 'weight': 20},
          '^PkgInfo$': {'omit': True, 'weight': 20},
          '^Resources/': {'weight': 20}, '^version.plist$': {'weight': 20}}
(out/'Resources').mkdir(exist_ok=True)
(out/'PkgInfo').write_bytes(b'APPL????')
files, files2 = {}, {}
for p in [Path('build/InitialD-084.idpkg'),Path('resources/Builder.applescript')]:
    name = 'Resources/' + p.name
    shutil.copyfile(p,out/name)
    content = p.read_bytes()
    files[name] = sha1(content).digest()
    files2[name] = {'hash': files[name], 'hash2': sha256(content).digest()}
resources = plistlib.dumps(dict(files=files, files2=files2, rules=rules, rules2=rules2))
(out/'_CodeSignature/CodeResources').write_bytes(resources)

def fmt(fmt, *args):
    return struct.pack('>' + fmt, *args)

def up(size, block):
    return -(-size // block) * block

def sign_one(path):
    data = bytearray(Path(path).read_bytes())
    cpu, sub, kind, count, size = struct.unpack_from('<5I', data, 4)
    assert kind == 2
    lc = 32
    sigloc = None
    for _ in range(count):
        cmd, length = struct.unpack_from('<II', data, lc)
        if cmd == 0x1d:
            sigloc = lc
            limit, olds = struct.unpack_from('<II', data, lc+8)
            assert limit+olds == len(data)
            data = data[:limit]
        if cmd == 0x19:
            name = data[lc+8:lc+24].strip(b'\0')
            if name == b'__LINKEDIT':
                le = lc
            if name == b'__TEXT':
                textbase,textsize = struct.unpack_from('<QQ',data,lc+40)
        lc += length
    assert lc == 32+size
    if sigloc is None:
        assert data[lc:lc+16] == bytes(16)
        sigloc = lc
        struct.pack_into('<II', data, 16, count+1, size+16)
    data.extend(bytes(-len(data)%16))
    limit = len(data)
    pages = up(limit,4096)//4096
    requirements = fmt('III',0xfade0c01,12,0)
    blank_cms = fmt('II',0xfade0b01,8)
    slots = b''.join(sha256(x).digest() for x in (resources, requirements, info))
    firsthash = 88+len(ident)+len(slots)
    cdsize = firsthash+pages*32
    sigsize = 36+cdsize+len(requirements)+len(blank_cms)
    reserve = up(sigsize,16)
    struct.pack_into('<4I',data,sigloc,0x1d,16,limit,reserve)
    leaddr = struct.unpack_from('<Q',data,le+40)[0]
    lesize = limit+reserve-leaddr
    struct.pack_into('<Q',data,le+32,up(lesize,16384 if cpu==0x100000c else 4096))
    struct.pack_into('<Q',data,le+48,lesize)
    cd = fmt('9I4B4I4Q',0xfade0c02,cdsize,0x20400,2,firsthash,88,3,pages,limit,
             32,2,0,12,0,0,0,0,0,textbase,textsize,1)
    assert len(cd)==88
    cd += ident+slots+b''.join(sha256(data[i:i+4096]).digest() for i in range(0,limit,4096))
    sig = fmt('9I',0xfade0cc0,sigsize,3,0,36,2,36+cdsize,0x10000,36+cdsize+12)
    sig += cd+requirements+blank_cms
    assert len(sig)==sigsize
    return cpu, sub, data+sig+bytes(reserve-sigsize)

slices = [sign_one('build/amd64'), sign_one('build/arm64')]
digest = bytearray(fmt('II',0xcafebabe,len(slices))+bytes(20*len(slices)))
for index,(cpu,sub,raw) in enumerate(slices):
    digest += bytes(-len(digest) % 16384)
    struct.pack_into('>5I',digest,8+index*20,cpu,sub,len(digest),len(raw),14)
    digest.extend(raw)
binary = out/'MacOS'/bundle['CFBundleExecutable']
binary.write_bytes(digest)
binary.chmod(0o755)
