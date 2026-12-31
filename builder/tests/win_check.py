"""Check the Windows program and embedded, read-only, non-executable game resource."""
from pathlib import Path
import json, re, struct, hashlib, subprocess
if not __debug__: raise RuntimeError('Use Python without -O')
exe=Path('dist/Windows/InitialDRomBuilder-0.8.3.exe')
data=exe.read_bytes()
package=Path('build/InitialD-083.idpkg').read_bytes()
assert data[:2]==b'MZ'
pe=struct.unpack_from('<I',data,60)[0]
assert data[pe:pe+4]==b'PE\0\0'
cpu,count=struct.unpack_from('<HH',data,pe+4)
assert cpu==0x8664
opt=pe+24
assert struct.unpack_from('<H',data,opt)[0]==0x20b
assert struct.unpack_from('<H',data,opt+68)[0]==2
off=opt+struct.unpack_from('<H',data,pe+20)[0]
for i in range(count):
    sec=off+i*40
    name=data[sec:sec+8].rstrip(b'\0')
    if name==b'.rdata':
        size,pos=struct.unpack_from('<II',data,sec+16)
        flag=struct.unpack_from('<I',data,sec+36)[0]
        assert flag&0xe0000000 == 0x40000000
        assert data[pos:pos+size].count(package)==1
        break
else: raise ValueError('Missing read-only section')
assert data.count(package)==1
for token in ['GetOpenFileNameW','GetSaveFileNameW','MessageBoxW','gds-0033.chd','MoveFileExW','ReadFile','WriteFile']:
    assert token.encode() in data,token
assert 'Initial D GBA ROM Builder 0.8.3'.encode('utf-16-le') in data
assert 'InitialD-GBA-v0.8.3.gba'.encode('utf-16-le') in data
libs=re.findall('DLL Name: (.*)',subprocess.check_output(['objdump','-p',exe],text=True))
assert libs and all(lib.lower() in ('bcrypt.dll','comdlg32.dll','comctl32.dll','user32.dll','gdi32.dll','kernel32.dll','ntdll.dll') or lib.startswith('api-ms-win-crt-') for lib in libs)
print(json.dumps(dict(check='static-only',on_windows=False,machine='Windows x64 GUI',
     sha256=hashlib.sha256(data).hexdigest(),imports=libs,package_section='.rdata (read-only)'),indent=2))
