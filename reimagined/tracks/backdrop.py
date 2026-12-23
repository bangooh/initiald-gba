"""Blend the distant forest against foreground tree palettes at the smallest mip."""
import numpy as np
from PIL import Image, ImageOps
from scipy.spatial import cKDTree

from course import lz
from . import ridge


def centered(image, w, h, tree):
    """Move the nearest stem pixel to the centre of the bottom row."""
    pix = np.asarray(image.resize((w, h), Image.Resampling.LANCZOS))
    idx = tree.query(pix[..., :3])[1] + 1
    idx[pix[..., 3] < 92] = 0
    shift = h-1-np.flatnonzero(idx.any(axis=1))[-1]
    if shift:
        idx[shift:] = idx[:-shift].copy()
        idx[:shift] = 0
    last = np.flatnonzero(idx[-1])
    dx = (w-1)//2 - last[np.argmin(np.abs(last-w//2))]
    if dx > 0:
        idx[:, dx:] = idx[:, :-dx].copy()
        idx[:, :dx] = 0
    elif dx < 0:
        idx[:, :dx] = idx[:, -dx:].copy()
        idx[:, dx:] = 0
    return idx


def tree_mean(bank):
    # The horizon and the visible trees share the colour of the three
    # smallest legacy mip slots after final OBJ packing and fog application.
    palette = ridge.unpack_rgb(bank[14432:].view('<u2').reshape(13,16))/8
    means = []
    for tile,group in ((596,0),(639,1),(862,8)):
        start = 32*(tile-512)
        raw = bank[start:start+32]
        idx = np.stack([raw & 15,raw >> 4],-1).ravel()
        means.append(palette[group,idx[idx != 0]].mean(0))
    return np.median(means, axis=0)


def tidy(raw, kind):
    # Compare the surrounding texels in a wrapped 64-pixel-wide strip.
    # A horizontal weight keeps grass and stone ridges intact.
    p = np.stack([raw&15, raw>>4], axis=-1).reshape(-1,8,8,8).transpose(0,2,1,3)
    p = p.reshape(-1,64).astype('i')
    wx, wy, cut = [(3,1,11), (2,2,10), (3,1,12)][kind]
    u = np.roll(p,-1,1) + np.roll(p,1,1)
    v = np.roll(p,-1,0) + np.roll(p,1,0)
    force = wx*u + wy*v + np.roll(u,1,0) + np.roll(u,-1,0) - 12*p
    q = p + np.sign(force)*(np.abs(force)>=cut)
    raw[:] = np.frombuffer(ridge.tiles(q), 'u1')


def bake(actors, haze):
    sprites = np.frombuffer(actors, "u1").reshape(18,14848)
    banks = np.frombuffer(haze,'u1').reshape(18,12512).copy()
    for j, bank in enumerate(banks):
        i = j//2
        for k, (a,b) in enumerate(((8192,8704),(8704,10240),(10240,12288))):
            if k != 2 or i != 4:  # keep Happogahara's thin concrete lattice
                tidy(bank[a:b], k)
        if j in (2,6,10,12,14):
            tint = tree_mean(sprites[j])
            slots = bank[12288:].view('<u2').reshape(7,16)
            c = ridge.unpack_rgb(slots[:,10:13])/8
            delta = np.rint((tint-c)*.20).clip(-2,2)
            delta[:,1] = delta[:,1].clip(-1,1)
            slots[:,10:13] = ridge.pack((c+delta)*8)
    return lz.pack(banks.tobytes(), 12512)
