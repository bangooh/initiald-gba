"""Palette generation for Tour's procedural day and night artwork."""
import numpy as np
from PIL import Image

from .lettering import rgb565, rgb, letters
from .objects import objects
from .night import _scenes
from .panoramas import panoramas


def _shades(strip):
    """Keep tiny illuminated windows and clouds alongside the dominant sky colors."""
    pixels=np.asarray(strip)
    rgb,index,count=np.unique(pixels.reshape(-1,3),axis=0,return_inverse=True,return_counts=True)
    if len(rgb)<=15:
        return strip
    tones=rgb.astype('i')
    keep=[count.argmax()]
    # Temper the influence of area, so even a single bright light can win.
    weights=count**.75
    # Only the selected colours are ever queried. Retain the first colour
    # on a tie, exactly as argmin on the ordered palette would do.
    closest=np.full(len(rgb),keep[0],dtype=int)
    minimum=np.full(len(rgb),3*255**2+1,dtype='i')
    while True:
        d=((tones-tones[keep[-1]])**2).sum(axis=1)
        closer=d<minimum
        closest[closer]=keep[-1]
        minimum[closer]=d[closer]
        if len(keep)==15:
            break
        keep.append((minimum*weights).argmax())
    closest=rgb[closest]
    return Image.fromarray(closest[index].reshape(pixels.shape))


def dark(p,kind):
    # Base material palette under scattered moonlight. Brighter values
    # keep the raised edge studs and reflector plates visible at a distance.
    native=np.frombuffer(p,'<u2')
    old=np.stack([native&31,native>>5&31,native>>10&31],axis=1).astype(float)
    keys=np.arange(len(old))
    if kind=='road':
        out=old*[.61,.64,.66]
        out[(keys>=16)&(keys<24)]=old[(keys>=16)&(keys<24)]*[.57,.61,.68]
        out[(keys>=24)&(keys<32)]=old[(keys>=24)&(keys<32)]*[.72,.66,.48]
        out[[22,23,30,31]]=old[[22,23,30,31]]*.96
        out[88:96]=old[88:96]*[.65,.59,.55]
    else:
        out=old*[.57,.63,.74]
        # Cool white panels and dark tinted rear glass. Keep taillamps,
        # reflectors and the cabin's specular highlights distinct.
        out[:48]=old[:48]*[.74,.81,.91]
        out[16:24]=old[16:24]*[.39,.46,.52]
        out[24:32]=old[24:32]*[.95,.76,.5]
        out[40:44]=old[40:44]*[.19,.24,.35]
        for bank in (3,4,11):
            q=slice(16*bank,16*(bank+1))
            lum=old[q]@[.20,.62,.18]
            out[q]=lum[:,None]*np.array([.48,.55,.46])+old[q]*[.07,.10,.045]
        for bank in (5,6,7,8,9,10,14,15):
            q=slice(16*bank,16*(bank+1))
            arr=old[q]
            sun=((arr[:,0]>17)&(arr[:,1]>9))
            out[q][sun]=arr[sun]*[.97,.94,.84]
        out[13*16:14*16]=old[13*16:14*16]*[.49,.55,.65]
        out[209:213]=[(6,7,7),(16,17,17),(22,23,23),(28,29,28)]
        out[217:220]=[(4,5,4),(11,12,10),(7,9,7)]
    q=np.clip(np.rint(out),0,31).astype('<u2')
    return (q[:,0]|q[:,1]<<5|q[:,2]<<10).astype('<u2').tobytes()


# 0 transparent. Cool shaded metal, glass, tires, incandescent light.
CAR_PALETTE = [
'000000','0b0e1b','161c2b','222b3a','354057','505e74','8794a6','cfdbe2',
'f5f7ed','fffbed','e7ede8','c3d1d6','a2b4bf','7a8a9e','56677f','2b374e',
'11192c','162842','213e5b','305472','427494','6197ae','96c4ce','bddddc',
'fffef1','ffe9ab','ffd053','ee8525','b74b28','fc454d','b42139','631932',
'4a5166','202736','6d7787','c8ad82','f5deaf','38404e','903b33','f68275',
'2a3344','1c2431','30394b','121621','fbf0d8','ecdbc5','b4c8cf','cedee3'
]


def bands(images, ranges, day):
    entries = bytearray()
    for lo, hi in ranges:
        strip = Image.fromarray(np.concatenate([np.asarray(im)[lo:hi] for im in images]))
        reduced = _shades(strip) if day else strip
        q = reduced.quantize(15, dither=Image.Dither.NONE)
        palette = (q.getpalette() + [0]*45)[:45]
        entries.extend(rgb565([(0,0,0)] + list(zip(palette[::3],palette[1::3],palette[2::3]))))
    return bytes(entries)


def generate(road):
    font, header, hud = letters()
    tiles, object_colors, shapes = objects()
    header += f"#define OBJBYTES {len(tiles)}\n"
    header += "typedef struct {u8 w,h; u16 attr;} Shape;\nstatic const Shape shapes[][5]={\n"
    for group in shapes:
        header += "{" + ",".join("{%d,%d,%d}" % shape for shape in group) + "},\n"
    header += "};\n"
    colors = rgb565(list(map(rgb, CAR_PALETTE))) + object_colors
    day = bands(panoramas(), [(n,n+8) for n in range(0,64,8)], True)
    moon = bands(_scenes(), [(0,16)]+[(n,n+8) for n in range(16,64,8)], False)
    lights = rgb565([(round(i*9.2),round(i*9.25),round(i*8.65)) for i in range(16)])
    return {
        "build/race16/letters.dat": font,
        "build/race16/assets.h": header.encode("ascii"),
        "build/race16/trees.dat": tiles,
        "build/race16/gameColors.dat": rgb565([rgb("191d30")]) + road[2:] + day + hud + colors,
        "build/race16/moonColors.dat": dark(road, "road") + moon + lights + hud + dark(colors, "obj"),
    }
