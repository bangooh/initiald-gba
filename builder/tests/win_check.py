"""Check the Windows program and embedded, read-only, non-executable game resource."""
from pathlib import Path
import json, re, struct, hashlib, subprocess
if not __debug__: raise RuntimeError('Use Python without -O')
exe=Path('dist/Windows/InitialDRomBuilder-0.8.4.exe')
data=exe.read_bytes()
package=Path('build/InitialD-084.idpkg').read_bytes()
assert data[:2]==b'MZ'
pe=struct.unpack_from('<I',data,60)[0]
assert data[pe:pe+4]==b'PE\0\0'
cpu,count=struct.unpack_from('<HH',data,pe+4)
assert cpu==0x8664
opt=pe+24
assert struct.unpack_from('<H',data,opt)[0]==0x20b
assert struct.unpack_from('<H',data,opt+68)[0]==2
off=opt+struct.unpack_from('<H',data,pe+20)[0]
# Verify the numeric file and product versions in VS_FIXEDFILEINFO (0.8.4.0).
version = struct.pack('<6I', 0xfeef04bd, 0x10000, 8, 4 << 16, 8, 4 << 16)
has_resource = has_package = False
for i in range(count):
    sec=off+i*40
    name=data[sec:sec+8].rstrip(b'\0')
    size,pos=struct.unpack_from('<II',data,sec+16)
    if name==b'.rsrc':
        resource=data[pos:pos+size]
        assert version in resource and exe.name.encode('utf-16-le') in resource
        has_resource = True
    if name==b'.rdata':
        flag=struct.unpack_from('<I',data,sec+36)[0]
        assert flag&0xe0000000 == 0x40000000
        assert data[pos:pos+size].count(package)==1
        has_package = True
assert has_resource and has_package
results=json.loads(Path('build/results.json').read_text())
assert all(results[k].encode() in data for k in ('rom_sha256','gd_sha256'))
assert data.count(package)==1
for token in ['GetOpenFileNameW','GetSaveFileNameW','MessageBoxW','gds-0033.chd','MoveFileExW','ReadFile','WriteFile']:
    assert token.encode() in data,token
assert 'v0.8.4 Hotfix'.encode('utf-16-le') in data
assert 'Initial D GBA ROM Builder 0.8.4'.encode('utf-16-le') in data
assert 'InitialD-GBA-v0.8.4.gba'.encode('utf-16-le') in data
libs=re.findall('DLL Name: (.*)',subprocess.check_output(['objdump','-p',exe],text=True))
assert libs and all(lib.lower() in ('bcrypt.dll','comdlg32.dll','comctl32.dll','user32.dll','gdi32.dll','kernel32.dll','ntdll.dll') or lib.startswith('api-ms-win-crt-') for lib in libs)
print(json.dumps(dict(check='static-only',on_windows=False,machine='Windows x64 GUI',
     sha256=hashlib.sha256(data).hexdigest(),imports=libs,package_section='.rdata (read-only)'),indent=2))
