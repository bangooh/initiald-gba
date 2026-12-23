"""Turn verified GDS-0033 textures into R75 title, menu, badges and portraits."""
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from pvr import Bank
from layout import ROWS, SCALE, header, digits, banner, emblem, wordmark, miniature, pack
from panels import panels

HERE = Path(__file__).resolve().parent


def build(host, output):
    host = host.resolve()
    folder = output / 'build/title_v3'
    folder.mkdir(parents=True, exist_ok=True)
    model = host / 'model'
    with tempfile.TemporaryDirectory() as tmp:
        for tool, source, target in [('pack_title', model/'adv_newtitle', 'title.bin'),
                                     ('menu_art', model, 'menu.bin')]:
            exe = Path(tmp) / tool
            subprocess.run([os.environ.get('CXX','c++'), '-std=c++17', '-O2', '-ffp-contract=off',
                            HERE/(tool+'.cpp'), '-lz', '-o', exe], check=True)
            subprocess.run([exe, source, folder/target], check=True)
    if hashlib.sha256((folder/'menu.bin').read_bytes()).hexdigest() != '7b9a06cb7c691749b1f9dcdf22c08afa96ded5573d8ecf77e58eaa1214162ac8':
        raise ValueError('Menu import failed byte comparison')
    modes = Bank(model, 'v3sS11mode')
    common = Bank(model, 'v3sS00common')
    m = {i: modes.image(i) for i in (6,7,8,9,11,13,15,16,17,18)}
    c = {i: common.image(i) for i in (1,2,3)}
    mode = header(m,c) + b''.join(banner(m, row, flag) for row in ROWS
                                    for flag in [False, True]) + b''.join(digits(c))
    (output/'arcade').mkdir(exist_ok=True)
    (output/'arcade/mode.bin').write_bytes(mode)

    brand = output/'garage/brand'
    brand.mkdir(parents=True,exist_ok=True)
    logos = Bank(model,'v3sS00emblem')
    names = Bank(model,'v3sS04maker')
    cars = Bank(model,'v3sS00minicar')
    # Map the seven badge slots to the Tour manufacturer enumeration.
    order = sorted(range(7), key=(2,4,3,1,5,6,0).__getitem__)
    program = (host.parent.parent/'idas3_main_0C020000.bin').read_bytes()
    table = struct.unpack_from('<35I', program, 2666112)
    if sorted(table) != list(range(35)):
        raise ValueError('Unexpected car menu order')
    (brand/'brands.bin').write_bytes(b''.join(emblem(logos.quad(i)) for i in order))
    (brand/'names.bin').write_bytes(b''.join(wordmark(names.quad(i)) for i in order))
    (brand/'mini.bin').write_bytes(b''.join(miniature(cars.quad(i+8)) for i in table))
    panels(output)

    faces = Bank(model, 'v3sK00rivalface')
    # Reorder arcade battle slots to the opponent IDs used by Tour.
    selectors = [struct.unpack_from('<I',program,0x31b970+32*i)[0] for i in range(31)]
    if sorted(selectors) != list(range(0x30004,0x30023)):
        raise ValueError('Unknown rival table')
    portraits = []
    for i in [*range(14),18,19,20,30,15,16,17,*range(21,30),14]:
        picture, _ = faces.quad(selectors[i] & 0xffff)
        if picture.size != (80,104):
            raise ValueError('Wrong portrait rectangle')
        portraits.append(pack(picture.resize((50,64), SCALE)))
    (output/'build/s30').mkdir(exist_ok=True)
    (output/'build/s30/faces19.bin').write_bytes(b''.join(portraits))


if __name__ == '__main__':
    build(Path(sys.argv[1]), Path(sys.argv[2]))
