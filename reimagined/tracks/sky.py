"""Generate R75 distance profiles, ridge maps, placement indices and crow animation."""
import numpy as np
from . import flock, ridge
from .contacts import Terrain, scenery, contacts
from .native import models
from .profile import profile


def codes(data, dictionary):
    words = [dictionary.setdefault(data[i:i+4], len(dictionary)) for i in range(0, len(data), 4)]
    if len(dictionary) > 65536:
        raise ValueError('Sky dictionary does not fit in 16 bits')
    return np.asarray(words, '<u2').tobytes()


def build(host, output, routes):
    fog = ridge.fog_words(host)
    scenes = [r['scene'] for r in routes[::2]]
    files = {'world/flight.bin': flock.flight(host), 'world/flockTiles.bin': flock.tiles(host)}
    dictionary = {}
    tiles = []
    ridge_art = []
    haze = []
    for i, scene in enumerate(scenes):
        groups = list(models(host, scene))
        mesh, objects = scenery(i, groups)
        land = Terrain(i, host, scene, groups)
        pair = routes[2*i:2*i+2]
        for row in pair:
            j = row['id']
            roots, crowns, index = contacts(host, output, row, objects, land)
            files[f'world/index{j}.dat'] = index
            values = profile(host, row, mesh, roots, crowns)
            files[f'r17/world_view{j}.bin'] = codes(values.tobytes(), dictionary)
            if j % 2 == 0:
                table, art, fogged = ridge.bake(host, fog, pair, groups, mesh, crowns)
                tiles.append(table)
                ridge_art.append(art)
                haze.append(fogged)
        del groups, mesh, objects, land
        print(f'{scene}: {len(dictionary)} skyline blocks', flush=True)
    files['r17/skyDict.bin'] = b''.join(dictionary)
    files['world/ridgetiles.dat'] = b''.join(tiles)
    # Preserve diffuse and fog-tinted versions for weather palette generation.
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
