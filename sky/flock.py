"""Project the 19-bird Myogi formation and rasterise the thirty GD crow meshes."""
import struct

import numpy as np
from PIL import Image, ImageDraw

from sky.mesh import each


def positions(host, suffix, count):
    path = host/'path'/('k_ez1_crow_'+suffix+'.bin')
    if path.stat().st_size != 8 + 12*count:
        raise ValueError(f'Unexpected point count in {path.name}')
    raw = path.read_bytes()
    if struct.unpack_from('<II', raw) != (count, 3):
        raise ValueError(f'Invalid point header in {path.name}')
    coords = np.frombuffer(raw, '<f4', offset=8).reshape(count, 3)
    if not np.isfinite(coords).all():
        raise ValueError('Non-finite crow formation')
    return coords


def flight(host):
    path = positions(host, 'fly', 900)
    offsets = positions(host, 'grp', 19)
    x, y, z = (np.roll(path, -1, axis=0)-path).T
    # Keep the original float32 rounding between the two multiply-adds.
    horizontal = (x.astype(float)*x + z*z).astype('f')
    total = (y.astype(float)*y + horizontal).astype('f')
    if np.any(horizontal <= 0) or not np.isfinite(total).all():
        raise ValueError('Invalid crow tangent')
    ih, il = 1/np.sqrt(horizontal), 1/np.sqrt(total)
    sx, cx, sy, cy = -y*il, il/ih, ih*x, -z*ih
    frame = np.stack([cy, np.zeros_like(x), sy, sx*sy, cx, -sx*cy,
                      -cx*sy, sx, cx*cy], 1).reshape(900, 3, 3).astype(float)
    origin = np.sum(frame*path[:, None], axis=2).astype('f')
    basis = frame.transpose(0, 2, 1)
    anchor = np.sum(basis*origin[:, None], axis=2).astype('f')
    # The model points opposite to the flight tangent. Turn it half a revolution.
    local = offsets * [-1, 1, -1]
    xyz = np.sum(basis[:, None]*local[None, :, None], axis=3)
    xyz = np.rint((np.float32(xyz+anchor[:, None])-[320, 77, -703])*64)
    if np.abs(xyz).max() > 32767:
        raise ValueError('Crow trajectory exceeds the Q6 coordinate range')
    # Step the course's animation generator back to the pre-race formation.
    seed = 1
    phases = []
    for _ in offsets:
        phases.append((seed >> 16 & 32767) % 30)
        seed = (seed-12345)*0xeeb9eb65 & 0xffffffff
    frames = (np.arange(900)[:, None]+phases[::-1]) % 30
    return np.dstack([xyz, frames]).astype('<i2').tobytes()


def meshes(host):
    table = host/'model/crow/crow_pol.tbl'
    if table.stat().st_size != 30*4:
        raise ValueError('Expected thirty animation phases')
    for batches in each(table):
        if not batches:
            raise ValueError('Empty crow mesh')
        yield np.vstack([v[f] for _, v, f in batches])


def tiles(host):
    atlas = []
    # OBJ palette 3 uses entry 15 for its opaque silhouette.
    for mesh in meshes(host):
        image = Image.new('L', (192, 192))
        draw = ImageDraw.Draw(image)
        for tri in mesh:
            draw.polygon([(96+200*x, 96-200*y) for x, y, _ in tri], fill=255)
        for size in range(1, 7):
            mask = np.zeros((8, 8), 'u1')
            pixels = np.asarray(image.resize((size, size), Image.Resampling.BOX))
            base = 4-size//2
            for x, col in enumerate(pixels.T):
                hit = np.flatnonzero(col >= max(10, col.max()*.54))
                if col.max() and not len(hit):
                    hit = [col.argmax()]
                for y in hit:
                    mask[base+y, base+x] = 15
            if size == 1:
                mask[4, 4] = 15
            if not mask.any():
                raise ValueError('Empty crow silhouette')
            atlas.append(mask[:, ::2]+16*mask[:, 1::2])
    return np.array(atlas, 'u1').tobytes()
