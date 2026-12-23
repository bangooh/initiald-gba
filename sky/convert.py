"""Generate R75 distance profiles, ridge maps, placement indices and crow animation."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

import numpy as np

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from sky import flock, ridge
from sky.contacts import Terrain, scenery, contacts
from sky.mesh import models
from sky.profile import profile


def codes(data, dictionary):
    words = [dictionary.setdefault(data[i:i+4], len(dictionary)) for i in range(0, len(data), 4)]
    if len(dictionary) > 65536:
        raise ValueError('Sky dictionary does not fit in 16 bits')
    return np.asarray(words, '<u2').tobytes()


def build(host, output):
    host = host.resolve()
    program = (host.parent.parent/'idas3_main_0C020000.bin').read_bytes()
    if hashlib.sha256(program).hexdigest() != (
            'efda831f1212db54cc2e4ba53424fe390f91b2daabb07e93c1e389c3736d0335'):
        raise ValueError('Unsupported GDS-0033 program revision')
    routes = json.loads((output/'course.json').read_text())
    scenes = 'k_ez s_nm h_hd k_df s_vh s_uh n_sy k_tu k_df3'.split()
    if len(routes) != 18 or any(r['id'] != j or r['scene'] != scenes[j//2]
                                or r['code'] != scenes[j//2][:4]
                                for j, r in enumerate(routes)):
        raise ValueError('Run the R75 course conversion first')
    files = {'world/flight.bin': flock.flight(host), 'world/flockTiles.bin': flock.tiles(host)}
    dictionary = {}
    tiles = []
    ridge_art = []
    haze = []
    for i, scene in enumerate(scenes):
        groups = list(models(host, scene))
        mesh, objects = scenery(host, scene, i, groups)
        land = Terrain(i, host, scene, groups)
        pair = routes[2*i:2*i+2]
        for row in pair:
            j = row['id']
            roots, crowns, index = contacts(host, output, row, objects, land)
            files[f'world/index{j}.dat'] = index
            values = profile(host, row, mesh, roots, crowns)
            files[f'r17/world_view{j}.bin'] = codes(values.tobytes(), dictionary)
            if j % 2 == 0:
                table, art, fogged = ridge.bake(host, program, pair, groups, mesh, crowns)
                tiles.append(table)
                ridge_art.append(art)
                haze.append(fogged)
        print(f'{scene}: {len(dictionary)} skyline blocks', flush=True)
    files['r17/skyDict.bin'] = b''.join(dictionary)
    files['world/ridgetiles.dat'] = b''.join(tiles)
    # Unlinked intermediates. The final world_back requires an additional
    # colour calibration against the repacked OBJ tree palettes.
    files['world/ridgeart.dat'] = b''.join(ridge_art)
    files['world/haze.dat'] = b''.join(haze)
    for name, data in files.items():
        dest = output/'build'/name
        if dest.exists() and dest.read_bytes() != data:
            raise FileExistsError(f'Existing output differs: {dest}')
    for name, data in files.items():
        dest = output/'build'/name
        dest.parent.mkdir(parents=True, exist_ok=True)
        if not dest.exists():
            with dest.open('xb') as f:
                f.write(data)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('hostfs', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    build(args.hostfs, args.output)
