"""Local, private integration checks. No desktop OS, network or cartridge needed."""
import hashlib, json, os, shutil, subprocess, sys, tempfile
from pathlib import Path

if not __debug__:
    raise ValueError("Use the Python interpreter without -O.")
here = Path(__file__).resolve().parents[1]
gd, rom = [Path(v).resolve() for v in sys.argv[1:]]
os.chdir(here)
def sha(b):
    return hashlib.sha256(b).hexdigest()
expected = rom.read_bytes()
assert len(expected) == 33554432 and sha(expected) == 'f55f2a8cf60f19373bb7d423c30afc31eefccb703160f1309645dc7ae33e1323'
before = sha(gd.read_bytes())
assert before == '9be8db03c0f75415373937545786ac6f6b9d12627f0f0584ff9f2f5cd414cf8e'
exe = Path('dist/Windows/InitialDRomBuilder-0.8.4.exe').read_bytes()
app = Path('dist/macOS/Initial D GBA ROM Builder.app/Contents')
package = (app/'Resources/InitialD-084.idpkg').read_bytes()
assert len(package) == 33554500 and package == Path('build/InitialD-084.idpkg').read_bytes()
assert exe.count(package)==1 and Path('build/driver').read_bytes().count(package)==1
assert expected not in exe and expected not in package
report = dict(verification='Linux host integration tests on the shared C and Zig code',gd_sha256=before,
              rom_sha256=sha(expected),package_sha256=sha(package),windows_sha256=sha(exe),
              macos_binary_sha256=sha((app/'MacOS/builder').read_bytes()),native_windows_ui=False,
              native_mac_ui=False,tests=[])
version = subprocess.check_output(['build/MacOS/builder', '--version'], text=True, timeout=10)
assert version.splitlines() == ['Initial D GBA ROM Builder 0.8.4', 'ROM v0.8.4']
report['tests'].append({'name': 'app-version', 'return_code': 0})
with tempfile.TemporaryDirectory(prefix="이니셜 D ' test ") as temp:
    base=Path(temp)
    localgd=base/"원본 ' GD.chd"
    localgd.symlink_to(gd)
    src=base/'macOS.idpkg'
    src.write_bytes(package)
    win=base/'Windows.idpkg'
    pos=exe.index(package)
    win.write_bytes(exe[pos:pos+len(package)])
    def test(name,code=0,disc=localgd,pack=src,stop=101,ext='.gba',existing=False,cli=False):
        file=base/(name+" 결과"+ext)
        if existing: file.write_bytes(b"untouched")
        args=['build/driver',disc,pack,file,str(stop)]
        if cli: args=[base/'MacOS/builder','--build',disc,file]
        run=subprocess.run(args,capture_output=True,timeout=60)
        assert run.returncode==code,(name,code,run.returncode,run.stderr[-180:])
        result={'name':name,'return_code':code}
        if code==0:
            assert file.read_bytes()==expected
            result['equal_bytes']=len(expected)
        elif existing:
            assert file.read_bytes()==b'untouched'
        else:
            assert not os.path.lexists(file)
        assert not list(base.glob('*.partial.*'))
        if file.exists(): file.unlink()
        report['tests'].append(result)
        print(name,code,'passed',flush=True)
    test("windows-embedded-data",pack=win)
    test("compiled-memory",pack='embedded',ext='.GBA')
    test("mac-resources")
    (base/'MacOS').mkdir()
    (base/'Resources').mkdir()
    shutil.copy2('build/MacOS/builder',base/'MacOS/builder')
    shutil.copy2(src,base/'Resources/InitialD-084.idpkg')
    test('app-resource-lookup',cli=True)
    test('same-name',9,existing=True)
    test('wrong-extension',10,ext='.sav')
    test('missing-disc',4,disc=base/'no-file.chd')
    test('short-disc',4,disc=src)
    bad=base/'other.chd'
    with bad.open('wb') as f: f.truncate(gd.stat().st_size)
    test('wrong-disc-same-length',4,disc=bad)
    bad.unlink()
    test('missing-data',1,pack=bad)
    bad.write_bytes(package[:-1])
    test('short-data',2,pack=bad)
    bad.write_bytes(package+b'x')
    test('extra-data',2,pack=bad)
    bad.write_bytes(b'IDGT083' + package[7:])
    test('previous-package-version',2,pack=bad)
    bad.write_bytes(package)
    for name,i,code in [('magic',0,2),('salt',10,5),('nonce',44,5),('body',144999,5),('tag',len(package)-1,5)]:
        with bad.open('r+b') as f:
            f.seek(i)
            f.write(bytes([package[i]^1]))
        test('changed-'+name,code,pack=bad)
        with bad.open('r+b') as f:
            f.seek(i)
            f.write(package[i:i+1])
    for stop in [0,32,74,82,90,95,97,99]:
        test('cancel-%02d'%stop,8,stop=stop)
    # Race two builders for a single fresh name. Exactly one may publish.
    dest=base/'race.gba'
    children=[subprocess.Popen(['build/driver',localgd,m,dest,'101'],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
              for m in (win,'embedded')]
    for child in children: child.communicate(timeout=60)
    codes=sorted(c.returncode for c in children)
    assert codes==[0,9] and dest.read_bytes()==expected and not list(base.glob('*.partial.*'))
    report['tests'].append({'name':'concurrent-save','return_codes':codes})
assert sha(gd.read_bytes())==before and rom.read_bytes()==expected
report['passed']=len(report['tests'])
Path('build/results.json').write_text(json.dumps(report,indent=2)+'\n')
print('Passed',report['passed'])
