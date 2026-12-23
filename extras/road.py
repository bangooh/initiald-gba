"""Map the GD asphalt textures onto the GBA road's 8x8 affine tiles."""
import struct
import numpy as np
from PIL import Image
from course import lz
from graphics import pvr
from .pavement import pavement
from . import palette

CODES = "k_ez s_nm h_hd k_df s_vh s_uh n_sy k_tu k_df3".split()
ASPHALT = (41, 76, 72, 75, 72, 131, 114, 124, 156)
# Per-stage verge tint used by the Tour renderer. Snow has its own ramp.
TINT = ((63,77,41), (64,74,47), (57,69,45), (65,75,45), (48,54,38),
        (94,70,35), (50,69,39), (55,76,40))
RAMP = np.array([3,80,4,81,5,82,84,6,85,7])
WEIGHTS = np.array([1,32,1024])


def asphalt(host, i):
    code = CODES[i]
    stem = host / "model/course" / code / (code[2:] + "_tex")
    table = stem.with_suffix(".tbl").read_bytes()
    w, h, fmt, start = struct.unpack_from("<HHB3xI", table, ASPHALT[i]*16)
    if not all(0 < v <= 1024 and not v & (v-1) for v in (w, h)):
        raise ValueError(f"Bad asphalt texture in {code}")
    data = pvr.unpack(stem.with_suffix(".bin.nz"))
    source = np.frombuffer(data, "<u2", w*h, start)
    x, y = pvr.axes(w, h)
    return pvr.expand(source[y[:,None]+x[None,:]], fmt)[:,:,:3]


def patch(texture, tile_bytes):
    width = texture.shape[1]
    crop = texture[:,width//6:width-width//6]
    image = Image.fromarray(crop).resize((48,40), Image.Resampling.BOX)
    levels = np.array(image).astype(float).mean(2)
    value = (levels-np.median(levels))/max(2,levels.std()*.6)
    tones = np.clip(np.rint(value+4.5),0,9).astype(int)
    patches = RAMP[tones].reshape(5,8,6,8).transpose(0,2,1,3).reshape(30,8,8)
    tiles = np.frombuffer(tile_bytes, "u1").copy().reshape(256,8,8)
    for j, tile in enumerate(tiles):
        mask = np.isin(tile, RAMP)
        if mask.sum() > 20:
            tile[mask] = patches[j%30][mask]
    return tiles.tobytes(), np.median(image, axis=(0,1))


def ground(i, base, median, night):
    factor = np.array([.45,.49,.55] if night else [.92,.94,.96])

    def color(rgb):
        return np.rint(np.clip(rgb*factor,0,255)*31/255).astype(int) @ WEIGHTS

    bank = np.frombuffer(base, "<u2", 96).copy()
    bank[RAMP] = color(median + (np.arange(10)[:,None]-4.5)*3.7)
    if i==8:
        bank[48:64] = color([195,204,211] + (np.arange(16)[:,None]-6)*4)
        bank[24:32] = color([160,175,186] + np.arange(8)[:,None]*5)
    else:
        channels = ((bank[48:64,None] >> [0,5,10]) & 31)*8
        value = channels.mean(1)
        tint = TINT[i] + (value-value.mean())[:,None]*.93
        adjusted = tint * ([.4,.46,.6] if night else [1,1,1])
        bank[48:64] = (np.clip(adjusted,0,255).astype(int)>>3) @ WEIGHTS
    return bank.tobytes()


def generate(host):
    tiles, layout, road = pavement()
    outputs = palette.generate(road)
    maps = bytearray()
    colors = bytearray()
    for i in range(len(CODES)):
        surface, median = patch(asphalt(host,i), tiles)
        maps.extend(surface+layout)
        for n, prefix in enumerate(("game","moon")):
            base = outputs[f"build/race16/{prefix}Colors.dat"]
            colors.extend(ground(i,base,median,n))
    outputs["build/r17/tourRoads.bin"] = lz.pack(bytes(maps),32768)
    outputs["build/world/groundColors.dat"] = bytes(colors)
    return outputs
