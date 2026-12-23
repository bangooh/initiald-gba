"""Build the R75 screen, HUD and art sections from the PC repository."""
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

import numpy as np
from PIL import Image

from course import lz
from . import announce, bake, challenger, result
from .layout import ROWS, SCALE, banner, digits, emblem, header, miniature, pack, wordmark
from .panels import panels

HERE = Path(__file__).resolve().parent


def compile_tool(name, work):
    binary = work / name
    subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-ffp-contract=off',
                    HERE / (name+'.cpp'), '-o', binary], check=True)
    return binary


def write(root, name, data):
    dest = root / name
    dest.parent.mkdir(exist_ok=True, parents=True)
    dest.write_bytes(data)


def numbers(text, symbol, count):
    match = re.search(r'\b' + symbol + r'\s*=?\s*\{([\d,\s]+)\}', text)
    if not match:
        raise ValueError(f'Missing {symbol} in PC source')
    entries = [int(n) for n in re.findall(r'\d+', match[1])]
    if len(entries) != count:
        raise ValueError(f'Unexpected {symbol} length')
    return entries


class Bank:
    """PNG export and the corresponding preserved menu polygon bounds."""
    def __init__(self, folder):
        self.folder = folder
        self.mesh = (folder / 'original_pol.bin').read_bytes()
        table = (folder / 'original_pol.tbl').read_bytes()
        self.offsets = [i for i, in struct.iter_unpack('<I', table)]

    def image(self, index):
        with Image.open(self.folder/'textures'/f'texture_{index:03d}.png') as image:
            return image.convert('RGBA').transpose(Image.Transpose.FLIP_TOP_BOTTOM)

    def quad(self, chunk):
        base = self.offsets[chunk]
        u32 = lambda i: struct.unpack_from('<I', self.mesh, base + i)[0]
        if u32(188) != 4 or u32(184) not in (10, 74):
            raise ValueError(f'Unexpected polygon layout for chunk {chunk}')
        tex = self.image(u32(132))
        step = 32 if u32(184) == 74 else 24
        xyzuv = np.array([struct.unpack_from('<5f', self.mesh, base+196+step*i) for i in range(4)])
        size = tuple(round(100 * d) for d in np.ptp(xyzuv[:, :2], axis=0))
        w, h = np.rint(np.max(xyzuv[:, 3:] * (tex.width, -tex.height), axis=0)).astype(int)
        # The minicar at slot 15 intentionally samples one pixel below
        # the last row. Match the transparent edge of the original crop.
        top = round(-xyzuv[:, 4].max() * tex.height)
        if not (0 <= top <= 1 and 0 < w <= tex.width and top < h <= tex.height + top):
            raise ValueError('Invalid UV box')
        return tex.crop((0, top, w, h)), size


def selectors(src):
    """Map the PC legend screen choices to battle IDs for Tour portraits."""
    menu = (src / 'original_legend_menu.cpp').read_text(encoding='utf-8')
    battle = (src / 'original_battle_profile.cpp').read_text(encoding='utf-8')
    first = numbers(battle, 'firstEnemy', 9)
    overrides = {(int(c), int(k)): int(e) for c, k, e in
                 re.findall(r'if\(course==(\d+)&&choice==(\d+)\)return (\d+);', battle)}
    rows = re.findall(r'\{0x[0-9a-f]+u,0x[0-9a-f]+u,0x([0-9a-f]+)u,\{\{(.*?)\}\}\},', menu, re.S)
    if len(rows) != len(first):
        raise ValueError('Unexpected number of Legend courses')
    faces = {}
    for course, (count, body) in enumerate(rows):
        ids = re.findall(r'\{\{0x3([0-9a-f]{4})u,', body)
        if len(ids) != int(count, 16):
            raise ValueError('Invalid Legend course')
        for choice, selector in enumerate(ids):
            enemy = overrides.get((course, choice), first[course] + choice)
            if enemy in faces:
                raise ValueError('Duplicate Legend enemy')
            faces[enemy] = int(selector, 16)
    if sorted(faces) != list(range(31)):
        raise ValueError('Missing Legend enemies')
    return [faces[i] for i in range(31)]


def menus(src, model, work, output):
    modes = Bank(model / 'v3sS11mode')
    common = Bank(model / 'v3sS00common')
    m = {i: modes.image(i) for i in (6,7,8,9,11,13,15,16,17,18)}
    c = {i: common.image(i) for i in (1,2,3)}
    mode = header(m,c) + b''.join(banner(m, row, flag) for row in ROWS
                                    for flag in [False, True]) + b''.join(digits(c))
    write(work, 'arcade/mode.bin', mode)
    logos = Bank(model/'v3sS00emblem')
    names = Bank(model/'v3sS04maker')
    cars = Bank(model/'v3sS00minicar')
    frontend = (src / 'frontend.cpp').read_text(encoding='utf-8')
    makers = numbers(frontend, 'profileMakeIds', 7)
    table = numbers(frontend, 'menuCarIndex', 35)
    if sorted(makers) != list(range(7)) or sorted(table) != list(range(35)):
        raise ValueError('Unexpected car menu order')
    order = sorted(range(7), key=makers.__getitem__)
    write(work, 'garage/brand/brands.bin', b''.join(emblem(logos.quad(i)) for i in order))
    write(work, 'garage/brand/names.bin', b''.join(wordmark(names.quad(i)) for i in order))
    write(work, 'garage/brand/mini.bin', b''.join(miniature(cars.quad(i+8)) for i in table))
    panels(work)
    for path in (work / 'build/panel31').glob('*.bin'):
        write(output, 'build/panel31/' + path.name, path.read_bytes())
    faces = Bank(model/'v3sK00rivalface')
    portraits = []
    for chunk in selectors(src):
        picture, _ = faces.quad(chunk)
        if picture.size != (80,104):
            raise ValueError('Wrong portrait rectangle')
        portraits.append(pack(picture.resize((50,64), SCALE)))
    write(output, 'build/s30/faces19.bin', b''.join(portraits))


def index_tiles(raw):
    # Keep the palette, font, static panels and the extension banner inline.
    # Each 8x8 4bpp tile of the variable displays gets a 16-bit dictionary ID.
    if len(raw) != 951360:
        raise ValueError("Invalid HUD layout")
    ids = {}
    encoded = bytearray(raw[:5312])
    for offset in range(5312, len(raw) - 896, 32):
        tile = raw[offset:offset + 32]
        encoded += struct.pack("<H", ids.setdefault(tile, len(ids)))
    encoded += raw[-896:]
    return bytes(encoded), b"".join(ids)


def scale_header(src):
    """Compute the stock car -> tachometer Q24 table for meters21."""
    types = numbers((src / "original_hud.cpp").read_text(encoding="utf-8"), "types", 35)
    # Preserve the R75 generated header comment for byte-level manifest checks.
    lines = ["// Generated from the GDS-0033 stock tachometer table.",
             "static const struct { unsigned factor, base; } dialScale21[35]={"]
    for car, face in enumerate(types):
        rpm = (8000, 9000, 10000, 12000)[face]
        scale = ((1 << 31) + rpm - 1) // rpm
        if any((n * scale + (1 << 23)) >> 24 != (128*n + rpm//2)//rpm
               for n in range(rpm + 1)):
            raise ValueError("Tachometer rounding error")
        lines.append(f"    {{{scale},{129*face}}}, // {car} : {rpm} rpm")
    return ("\n".join(lines) + "\n};\n").encode("ascii")


def build(native: Path, output: Path):
    native = native.resolve()
    src = native / 'src'
    assets = native / 'data/original_assets'
    menu = assets / 'menus/v3'
    with tempfile.TemporaryDirectory(prefix='tour-screens-') as temp:
        work = Path(temp)
        def render(tool, folder, name, *args):
            path = work / name
            path.parent.mkdir(parents=True, exist_ok=True)
            exe = work / tool
            if not exe.exists():
                exe = compile_tool(tool, work)
            subprocess.run([exe, folder, path, *args], check=True)
            return path.read_bytes()

        # Compile the native rendering units before allocating the larger
        # geometry, picture and palette buffers.
        program = work/'result'
        result.build(native, work, program)
        result.bake(assets, program, work/'result.h')
        write(output, 'result34/art.h', (work/'result.h').read_bytes())

        write(output, 'build/title_v3/title.bin', render('pack_title', menu/'adv_newtitle', 'title.bin'))
        render('menu_art', menu, 'build/title_v3/menu.bin')
        menus(src, menu, work, output)
        ta = render('pack_ta', assets, 'ta.bin')
        write(output, 'build/r17/taArt.bin', ta)
        write(output, 'build/world/timeup.bin', render('pack_ta', assets, 'timeup', 'timeout'))
        frames = render('pack_loading', assets, 'frames')
        if len(frames) != 11 * 240 * 160 * 2:
            raise ValueError('Invalid loading frame count')
        write(output, 'build/r17/taLoading.bin', lz.pack(frames, 240 * 160 * 2))
        tiles, dictionary = index_tiles(render('pack_hud', assets, 'tiles'))
        write(output, 'build/r17/v3Tiles.bin', tiles)
        write(output, 'build/r17/hudDict.bin', dictionary)
        write(output, 'meters21/scale.h', scale_header(src))

        write(output, 'announce26/art26.h', announce.generate(assets, ta[:24]))
        write(output, 'challenge53/banner.h', challenger.generate(native.parent/'Assets'))
        cup = compile_tool('cup', work)
        subprocess.run([cup, assets, work/'tiles', work/'cup.h'], check=True)
        write(output, 'cup34/art.h', (work/'cup.h').read_bytes())
        frames = render('conquer', assets, 'cards')
        cards, info = bake.convert(frames, src/'original_conquer_animation.h')
        write(output, 'clear25/graphics.bin', cards)
        write(output, 'clear25/graphics.h', info)
