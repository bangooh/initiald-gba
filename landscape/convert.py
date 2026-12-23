"""Build the R75 roadside terrain, utility pole and mesh fence tables."""
import argparse
import io
import json
from pathlib import Path
import sys

import numpy as np

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from landscape import terrain, roots


def poles_header(poles):
    text = io.StringIO()
    text.write('// Station in eighth metres, signed lateral in Q8 and top above road in Q6.\n')
    text.write('typedef struct {u16 station; i16 side,top;} Post60;\n')
    for index, group in poles.items():
        text.write('static const Post60 posts%d[]={\n' % index)
        for row in group:
            text.write('{%d,%d,%d},\n' % row)
        text.write('{65535,0,0}};\n')
    return text.getvalue().encode('ascii')


def offsets_header(offsets):
    return ('extern const u8 banks[];\nstatic const unsigned bankOffset[]={' +
            ''.join(f'{n},' for n in offsets) + '};\n').encode('ascii')


def fence_ink():
    # Mask and colour pairs for each 8-pixel strip. Stretch the wire
    # pattern down from the top edge, sampling the slope at pixel centres.
    table = np.zeros((2, 2, 13, 12, 18, 2), dtype='<u4')
    for akagi, post, sl, ht in np.ndindex(table.shape[:4]):
        slope, height = sl-6, ht+1
        for x in range(8):
            end = 18+round(slope*(x+.5)/8)-max(0, slope)
            for y in range(height):
                row = end-height+y
                color = 0
                if (x+y)%4 == 0 or (x-y)%4 == 0:
                    color = 12 if (x+y)&2 else 11
                if y == round(height*(.70 if akagi else .59)) and height >= 5:
                    color = 14
                if akagi and height >= 7 and y == round(height*.38):
                    color = 11
                if y == 0:
                    color = 12 if akagi else (14 if height <= 3 else 15)
                if post and x == 3:
                    color = 8
                if color:
                    table[akagi, post, sl, ht, row, 0] |= 15 << (4*x)
                    table[akagi, post, sl, ht, row, 1] |= color << (4*x)
    return table


def fence_header(wires):
    text = io.StringIO()

    def emit(name, kind, data):
        text.write(f'static const {kind} {name}[] __attribute__((aligned(4)))={{\n')
        flat = data.ravel()
        for start in range(0, len(flat), 16):
            text.write(','.join(map(str, flat[start:start+16])) + ',\n')
        text.write('};\n')

    for i, wire in wires.items():
        emit(f'wire{i}_62', 'u16', wire.view('<u2'))
        near = [int(wire[m:m+48].any()) for m in range(0, len(wire)-48, 8)]
        emit(f'near{i}_62', 'u8', np.array(near))
    emit('meshInk62', 'u32', fence_ink())
    return text.getvalue().encode('ascii')


def save(output, files):
    for name, data in files.items():
        dest = output/name
        if dest.exists() and dest.read_bytes() != data:
            raise FileExistsError(f'Existing output differs: {dest}')
    for name, data in files.items():
        dest = output/name
        dest.parent.mkdir(parents=True, exist_ok=True)
        if not dest.exists():
            with dest.open('xb') as f:
                f.write(data)


def build(host, output):
    routes = json.loads((output/'course.json').read_text())
    scenes = 'k_ez s_nm h_hd k_df s_vh s_uh n_sy k_tu k_df3'.split()
    if len(routes) != 18 or any(r['id'] != i or r['scene'] != scenes[i//2] or
                                r['code'] != scenes[i//2][:4] for i, r in enumerate(routes)):
        raise ValueError('Expected the 18 complete R75 routes')
    banks, offsets, poles, wires = terrain.bake(host, output, routes)
    save(output, {
        'wall61/banks.dat': banks, 'build/world/fine.h': offsets_header(offsets),
        'wall60/posts.h': poles_header(poles), 'build/mesh62.h': fence_header(wires),
        'build/tree58.h': roots.header(host, scenes)
    })


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('hostfs', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    build(args.hostfs, args.output)
