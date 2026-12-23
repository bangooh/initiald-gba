"""Resize the four authored record banners using the time-attack HUD palette."""
import struct
from PIL import Image
import numpy as np
import json


def generate(host, palette_bytes):
    if len(palette_bytes) != 24:
        raise ValueError("Missing time-attack palette")
    palette = np.array([[(p >> k & 31)*255//31 for k in (0,5,10)]
                        for p in struct.unpack("<12H", palette_bytes)])
    folder = host / "hud/game2d_ta"
    chunks = json.loads((folder / 'manifest.json').read_bytes())['chunks']
    lines = ["// game2d_ta, chunks 20, 21, 23, 22. BG0 palette 15, 4 bpp."]
    for i, chunk in enumerate((20,21,23,22)):
        tid, = chunks[chunk]['texture_indices']
        with Image.open(folder / 'textures' / f'texture_{tid:03d}.png') as texture:
            image = texture.convert('RGBA').transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        if image.size not in ((512,64),(512,32)):
            raise ValueError("Wrong dimensions for time-attack banner")
        _, top, _, bottom = image.getbbox()
        size = (176,16) if i==0 else (224,12)
        art = image.crop((0,top,image.width,bottom)).resize(size,Image.Resampling.LANCZOS)
        if i:
            row = Image.new("RGBA",(224,16))
            row.paste(art,(0,1))
            art = row
        rgba = np.asarray(art)
        distances = np.square(rgba[:,:,None,:3]-palette).sum(axis=3)
        alpha = rgba[:,:,3]
        labels = np.where(alpha<76,0,np.where(alpha<126,4,4+distances.argmin(2)))
        rows = labels.reshape(2,8,-1,8).transpose(0,2,1,3).reshape(-1,8)
        rows = rows @ (1 << (4*np.arange(8)))
        lines.append(f"static const unsigned banner26_{i}[]={{")
        lines.extend(",".join(map(hex,group))+"," for group in rows.reshape(-1,8))
        lines.append("};")
    return ("\n".join(lines)+"\n").encode("ascii")
