"""ARM7TDMI build for Initial D GBA v0.8.4. Every private include and binary is checked."""
from pathlib import Path
import csv
import hashlib
import os
import re
import shutil
import struct
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ENGINE = HERE / 'engine'
BASE = 0x08000000
SIZE = 32 << 20
TARGET = 'InitialD-GBA-v0.8.4.gba'
REFERENCE = 'f55f2a8cf60f19373bb7d423c30afc31eefccb703160f1309645dc7ae33e1323'
ZIG_VERSION = '0.15.2'


def require(condition, why):
    if not condition:
        raise ValueError(why)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def manifest(name):
    with (HERE / name).open(encoding='ascii', newline='') as f:
        rows = list(csv.DictReader(f))
    consumed = {}
    symbols = set()
    for row in rows:
        path = row['path']
        require(re.fullmatch(r'[a-zA-Z0-9_./-]+', path) and '..' not in path
                and str(Path(path).as_posix()) == path and not path.startswith('/'),
                f'Bad path in {name}')
        key = row.get('symbol', path)
        if 'symbol' in row:
            require(re.fullmatch(r'[A-Za-z_]\w*', key), 'Invalid assembly symbol')
        require(key not in symbols, f'Duplicate entry in {name}')
        symbols.add(key)
        start, size = int(row.get('offset', 0)), int(row['size'])
        require(start == consumed.get(path, 0) and 0 < size <= SIZE, f'Invalid range for {key}')
        consumed[path] = start + size
        require(re.fullmatch('[a-f0-9]{64}', row['sha256']), 'Invalid digest')
    return rows


def check(root, rows):
    """Inspect the complete file as well as individual slices of shared banks."""
    results = []
    sizes = {r['path']: int(r.get('offset', 0)) + int(r['size']) for r in rows}
    for r in rows:
        p = root / r['path']
        key = r.get('symbol', r['path'])
        start, size = int(r.get('offset', 0)), int(r['size'])
        record = {'name': key, 'path': r['path'], 'size': size, 'sha256': None}
        if not p.is_file():
            status = 'missing'
        elif p.is_symlink() or not p.resolve().is_relative_to(root.resolve()) or p.stat().st_size != sizes[r['path']]:
            status = 'mismatch'
        else:
            with p.open('rb') as f:
                f.seek(start)
                data = f.read(size)
            record['sha256'] = sha(data)
            status = 'match' if len(data) == size and record['sha256'] == r['sha256'] else 'mismatch'
        results.append(dict(record, status=status))
    counts = {s: sum(t['status'] == s for t in results) for s in ('match', 'mismatch', 'missing')}
    counts.update(total=len(results), matched_bytes=sum(t['size'] for t in results if t['status']=='match'))
    return dict(counts=counts, files=results)


def report(root):
    assets, inputs = manifest('r75.csv'), manifest('inputs.csv')
    require(len(assets) == 268 and len(inputs) == 72, 'R75 manifest incomplete')
    return dict(assets=check(root, assets), includes=check(root, inputs))


def ready(state):
    return all(part['counts']['match'] == part['counts']['total'] for part in state.values())


def command(*args, cwd=None, env=None):
    p = subprocess.run(args, cwd=cwd, env=env, text=True, stdout=subprocess.PIPE, check=True)
    return p.stdout


def tools():
    found = {}
    for name in ('zig', 'arm-none-eabi-g++', 'arm-none-eabi-gcc', 'arm-none-eabi-nm', 'arm-none-eabi-size'):
        exe = shutil.which(os.environ.get('ZIG', 'zig') if name == 'zig' else name)
        if not exe:
            raise FileNotFoundError(f'Tool not found: {name}')
        found[name] = str(Path(exe).absolute())
    version = command(found['zig'], 'version').strip()
    require(version == ZIG_VERSION, f'R75 uses Zig {ZIG_VERSION}, found {version}')
    versions = dict(zig=version, gcc=command(found['arm-none-eabi-gcc'], '-dumpfullversion').strip(),
                    binutils=command(found['arm-none-eabi-nm'], '--version').splitlines()[0])
    return found, versions


def assemble(rows):
    lines = [(ENGINE/'boot.s').read_text().rstrip()]
    for row in rows:
        name = row['symbol']
        # Two pairs of banks share an unpadded halfword boundary in R75.
        if name not in ('banks', 'strip42'):
            lines.append('.balign 4')
        lines.append(f'.global {name}')
        lines.append(f'{name}: .incbin "{row["path"]}",{row["offset"]},{row["size"]}')
    return '\n'.join(lines) + '\n.balign 4\n'


def stage(data, work):
    resources = manifest('r75.csv')
    includes = manifest('inputs.csv')
    for path in sorted({item['path'] for item in resources + includes}):
        to = work/path
        to.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(data/path, to)
    require(ready(report(work)), 'Inputs changed during staging')
    from landscape.revision80 import finish
    finish(work, resources)
    from plates import generate
    generate(work / 'build')
    for p in sorted(ENGINE.rglob('*')):
        if not p.is_file():
            continue
        rel = p.relative_to(ENGINE)
        require(not p.is_symlink() and p.suffix in ('.c','.h','.S','.s','.ld'), 'Unexpected engine file')
        if rel.parts[0] == 'config':
            rel = Path('build', *rel.parts[1:])
        to = work/rel
        require(not to.exists(), 'Generated include collision: ' + str(rel))
        to.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(p, to)
    from landscape.bake import generate as generate_optics
    generate_optics(work)
    (work/'build/link.s').write_text(assemble(resources))


def compile_arm(work, compiler):
    env = dict(os.environ, ZIG_LOCAL_CACHE_DIR=str(work/'.zig-local'),
               ZIG_GLOBAL_CACHE_DIR=str(work/'.zig-global'))
    flags = ('-mthumb -mcpu=arm7tdmi -ffreestanding -fno-builtin -fno-strict-aliasing '
             '-fno-unwind-tables -fomit-frame-pointer -fstack-usage -Os -Wall -Wextra -Werror').split()
    for src, obj in [('ram.S','leaf72'), ('transport.c','flash72'), ('card.c','card72')]:
        command(compiler['arm-none-eabi-gcc'], *flags, '-c', 'red72/'+src, '-o', 'build/'+obj+'.o',
                cwd=work, env=env)
    cxx = compiler['arm-none-eabi-g++']
    command(cxx, *flags, '-std=c++17', '-fno-exceptions', '-fno-rtti',
            '-fno-threadsafe-statics', '-fno-use-cxa-atexit', '-c',
            HERE/'wireless/adapter.cpp', '-o', 'build/adapter83.o', cwd=work, env=env)
    command(compiler['zig'], 'cc', '-target', 'arm-freestanding-eabi', '-mcpu=arm7tdmi',
            '-O2', '-Wall', '-Wextra', '-Werror', '-fno-builtin', '-nostdlib', '-rtlib=compiler-rt',
            '-Wl,-T,race16/summit.ld', 'title_v3/summit.c', 'build/link.s', 'build/flash72.o',
            'build/card72.o', 'build/leaf72.o', 'build/adapter83.o', '-o', 'build/tour.elf', cwd=work, env=env)


def cartridge(elf):
    require(elf[:6] == b'\x7fELF\x01\x01' and len(elf) >= 52 and
            struct.unpack_from('<H', elf, 18)[0] == 40, 'Expected ARM ELF32')
    start = struct.unpack_from('<I', elf, 28)[0]
    stride, count = struct.unpack_from('<HH', elf, 42)
    require(stride >= 32 and count and start + stride * count <= len(elf), 'Bad program headers')
    rom = bytearray(b'\xff') * SIZE
    used = 0
    for i in range(count):
        kind, offset, _, load, size = struct.unpack_from('<5I', elf, start+i*stride)
        if kind != 1 or size == 0:
            continue
        pos = load - BASE
        require(used <= pos and pos + size <= SIZE and offset + size <= len(elf), 'Invalid segment')
        rom[pos:pos+size] = elf[offset:offset+size]
        used = pos + size
    require(rom[3] == 0xea and not any(rom[4:192]), 'Invalid GBA boot block')
    # Standard GBA cartridge boot check field, from the port's GBA header writer.
    rom[4:160] = bytes.fromhex(
        '24ffae51699aa2213d84820a84e409ad11248b98c0817f21a352be199309'
        'ce2010464a4af82731ec58c7e83382e3cebf85f4df94ce4b09c194568ac0'
        '1372a7fc9f844d73a3ca9a615897a327fc039876231dc7610304ae56bf38'
        '840040a70efdff52fe036f9530f197fbc08560d68025a963be03014e38e2'
        'f9a234ffbb3e0344780090cb88113a9465c07c6387f03cafd625e48b380a'
        'ac7221d4f807'
    )
    rom[160:179] = b'TOUR R75RED6B75E00\x96'
    rom[188] = 34
    rom[189] = (-sum(rom[160:189])-25) & 255
    require(len(rom) == SIZE and (sum(rom[160:190])+25) & 255 == 0, 'Header check failed')
    require(rom.count(b'FLASH1M_V103') == 1 and not any(s in rom for s in
            (b'SRAM_V', b'FLASH512_V', b'EEPROM_V', b'FLASH_V')), 'Unexpected save type')
    return rom, used


def inspect(work, rom, used, compiler, rows, actors8=None):
    elf = work/'build/tour.elf'
    listing = command(compiler['arm-none-eabi-nm'], '-n', elf)
    sym = {name: int(a, 16) for a, name in re.findall(r'^(\w{8}) \w (\w+)$', listing, re.M)}
    sizes = command(compiler['arm-none-eabi-size'], '-A', elf)
    sections = {name: (int(addr),int(length)) for name, length, addr in
                re.findall(r'^(\.\w+)\s+(\d+)\s+(\d+)\s*$', sizes, re.M)}
    require(sym['__iw_start'] == 0x03002800 and sym['__iw_end'] <= 0x03007800, 'IWRAM overflow')
    require(0x02000100 <= sym['__bss_start'] < sym['__bss_end'] <= sections['.scratch'][0]
            and sum(sections['.scratch']) <= 0x0203fe00, 'EWRAM overflow')
    require(sym['__bss_start'] <= sym['mirror72'] <= sym['__bss_end'] - 32768, 'Bad save mirror')
    address, length = sections['.assets']
    require(address - BASE + length == used and not rom[used:].strip(b'\xff'), 'Bad asset range')
    from landscape.revision80 import LINKED
    if actors8 is not None:
        LINKED = dict(LINKED, world_actors=actors8)
    last = address - BASE
    for item in rows:
        pos = sym[item['symbol']] - BASE
        end = pos + int(item['size'])
        require(last <= pos < end <= used and sha(rom[pos:end]) == LINKED.get(item['symbol'], item['sha256']),
                'Wrong linked bytes: ' + item['symbol'])
        last = end
    cue = sym['chimeData53'] - BASE
    require(rom[cue:cue+12096] == (work/'chime53/chime.bin').read_bytes(), 'Chime mismatch')
    return dict(rom_used=used, rom_free=SIZE-used, iwram_free=0x03007800-sym['__iw_end'],
                ewram_free=0x0203fe00-sum(sections['.scratch']), sections_verified=len(rows), sections_input=268,
                flash_bytes=131072, rom_sha256=sha(rom), reference_match=sha(rom)==REFERENCE)


def link(data, destination, native=None):
    """Called only with a fully verified private conversion. Never searches for a fallback."""
    require(ready(report(data)), 'Incomplete or incorrect R75 build inputs')
    compiler, versions = tools()
    require(not destination.exists() and not destination.is_symlink(), 'Output already exists')
    with tempfile.TemporaryDirectory(dir=destination.parent, prefix='.arm-') as tmp:
        work = Path(tmp).resolve()
        if not __debug__:
            raise RuntimeError("Enable Python assertions for resource verification")
        if native is None:
            path = os.environ.get('IDGBA_MODELS')
            require(path, 'Set IDGBA_MODELS to the pinned Native directory, or use build_pc.py')
            native = Path(path).resolve(strict=True)
        from view83 import generate as render_rivals
        from pack83 import align_shrub4, pack, packspace
        stage(data, work)
        align_shrub4(work)
        from landscape import terrain84, trees84, woods8
        render_rivals(native, work)
        woods8.apply(work)
        art = trees84.apply(work, data)
        rows = packspace(work, pack(work))
        actor, = (r for r in rows if r['symbol'] == 'world_actors')
        require(int(actor['offset']) == 0 and int(actor['size']) == art['old'],
                'Unexpected actor bank layout')
        actor.update(size=str(art['new']), sha256=art['sha256'])
        bank, = (r for r in rows if r['symbol'] == 'banks')
        require(bank['path'] == 'wall61/banks.dat' and int(bank['offset']) == 0
                and int(bank['size']) == 249284, 'Unexpected terrain bank layout')
        bank['sha256'] = terrain84.install(work, native)
        (work/'build/link.s').write_text(assemble(rows))
        compile_arm(work, compiler)
        elf = work/'build/tour.elf'
        image, used = cartridge(elf.read_bytes())
        info = inspect(work, image, used, compiler, rows, actors8=art['sha256'])
        require(info['reference_match'], 'ROM checksum mismatch: ' + info['rom_sha256'])
        output = work/'release'
        output.mkdir()
        (output/TARGET).write_bytes(image)
        shutil.copyfile(elf, output/'tour.elf')
        (output/'SHA256SUMS').write_text(f'{info["rom_sha256"]}  {TARGET}\n')
        require(not destination.exists() and not destination.is_symlink(), "Output already exists")
        output.rename(destination)
        return dict(info, toolchain=versions)
