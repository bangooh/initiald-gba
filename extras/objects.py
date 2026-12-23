"""Emit contiguous GBA 4bpp OBJ tiles and distance variants for Dusk Run."""
import numpy as np
from .lettering import tiled, rgb565
from .scenery import sprites, canvas, cutting
from .landmarks import landmarks


def _smoke(n):
    """Layer light scallops over a soft underside, with holes for the road."""
    im,d=canvas(n,n)
    if n==16:
        d.ellipse((2,6,13,13),16)
        d.ellipse((0,5,7,11),15)
        d.ellipse((4,2,11,10),14)
        d.ellipse((8,5,14,11),14)
        d.ellipse((1,5,6,9),13)
        d.ellipse((5,2,10,6),13)
        d.ellipse((10,5,13,8),13)
        d.line((6,2,9,2),12)
        d.line((2,5,4,5),12)
        d.line((11,5,12,5),12)
        d.line((4,8,6,8),14)
        d.line((8,11,10,11),15)
        d.point((2,3),14)
        d.point((13,2),15)
        d.point((15,9),14)
        d.point((1,13),15)
    else:
        d.ellipse((1,3,6,6),15)
        d.ellipse((0,2,3,5),14)
        d.ellipse((2,1,5,4),13)
        d.ellipse((4,2,7,5),14)
        d.line((2,1,4,1),12)
        d.line((0,3,1,3),13)
        d.point((5,2),13)
    for y in range(n):
        for x in range(n):
            # Stipple grows denser on the trailing, shadowed side.
            if (x+y)%2==1 and (y>=n*5//8 or (x+2*y)%4<2):
                d.point((x,y),0)
    return im


# At 8 pixels, a single high-contrast pixel carries the meaning of a sign.
# Hold the outline, light and posts in position as the next tier comes in.
_DISTANT={
    2: (15,10,12,1,28),
    3: (1,27,28,16),
    4: (1,27,28,17,13,15),
    5: (36,12,48,16),
    6: (16,1,12,14),
    7: (12,50,35,33,1,16,14),
}
_PATTERNS={
    2: ("....11..","...123..","...14...","...14...","...14...","...14...","...54...","...44..."),
    3: ("11111111","21112222","22111222","22211122","22111222","21112222","14111141",".4....4."),
    4: ("...11...","...22...","...33...","...44...","...56...","...56...","...56...","...11..."),
    5: ("..1111..",".122221.",".123321.",".123321.",".122221.","..1111..","...44...","...44..."),
    6: ("1223322.",".1332233",".1223322","..133223","..122332","..1.....","...1....","...1...."),
    7: ("1111....","1221....","12113334","12217174","11111714",".6..3334",".6..3554",".6..5445"),
}


def _shrink(im,kind,h):
    """Average opaque texels only, retaining brightly lit metal and thin poles."""
    s=im.height//h
    w=im.width//s
    if kind==9:
        return np.asarray(_smoke(h).convert('RGBA'))
    if h==8 and kind in _PATTERNS:
        tiny,_=canvas(8,8)
        tiny.putdata([0 if p=='.' else _DISTANT[kind][int(p)-1] for row in _PATTERNS[kind] for p in row])
        return np.asarray(tiny.convert('RGBA'))
    if s==1 or (kind in (5,6,7) and h==16):
        # Keep the 40, checkerboard, and P crisp on 16-pixel signs.
        return np.asarray(im.resize((w,h),0).convert('RGBA'))
    a=np.asarray(im.convert('RGBA')).reshape(h,s,w,s,4)
    mask=a[...,3:]>0
    count=mask.sum((1,3))
    rgb=(a[...,:3]*mask).sum((1,3))//np.maximum(count,1)
    alpha=255*(count*3>=s*s)
    if kind in (1,2,4):
        # The pole/trunk is on the center seam. It may cover less than
        # one third of each of the two middle samples in the far tier.
        alpha[count*6>=s*s]=255
    if kind==2:
        rgb[0:h//4]=np.maximum(rgb[0:h//4],a[:h//4,:,:,:,:3].max((1,3))*.83)
    margins=(max(8,w)-w)//2
    return np.pad(np.concatenate([rgb,alpha],axis=2).astype('B'),
                  ((0,0),(margins,margins),(0,0)))


def _bank(frames):
    """Use a bank per object. Spend spare colors on downsampled shades."""
    visible=[a[a[...,3]!=0,:3].astype('i') for a in frames]
    colors,freq=np.unique(visible[0],axis=0,return_counts=True)
    palette=list(colors[np.argsort(-freq,kind='stable')[:15]])
    if len(palette)<15:
        shades,pop=np.unique(np.concatenate(visible[1:]),axis=0,return_counts=True)
        # Use the largest total reduction in repeated color error first.
        while len(palette)<15:
            delta=shades[:,None]-np.array(palette)
            loss=(delta**2).sum(axis=2).min(axis=1)*pop
            if loss.max()<100:break
            palette.append(shades[loss.argmax()])
    data=[]
    for frame in frames:
        delta=frame[:,:,:3,None].astype('i')-np.array(palette).T
        indices=1+(delta**2).sum(axis=2).argmin(axis=2)
        data.append(np.where(frame[...,3],indices,0).astype('B'))
    return rgb565([(0,0,0)]+palette).ljust(32,b'\0'),data


def objects():
    """Return tile bytes, palette banks 3..15, and (width,height,attr2) tiers."""
    tiles=bytearray()
    palettes=bytearray()
    table=[]
    def add(bank,indexed):
        rows=[]
        for pixels in indexed:
            h,w=pixels.shape
            tile=512+len(tiles)//32
            rows.append((w,h,(bank<<12)|tile))
            tiles.extend(tiled(pixels,4))
        table.append(rows)
    for kind,im in enumerate(sprites()+[_smoke(16)]):
        tiers=[]
        h=im.height
        while h>=8:
            tiers.append(_shrink(im,kind,h))
            h//=2
        palette,indexed=_bank(tiers)
        palettes.extend(palette)
        add(kind+3,indexed)
    assert len(palettes)==320
    palettes.extend(rgb565([(0,0,0),(41,45,59),(115,124,136),(148,154,168),(226,227,223),(73,82,96),(162,61,32),(245,114,37),(255,215,111),(36,45,61),(84,94,103),(62,73,84)]))
    # Leave the entire moving guardrail bank in place. Additional roadside
    # art shares two new banks and leaves at least 20 dynamic rail slots.
    palettes.extend(bytes(352-len(palettes)))
    colors,groups=landmarks()
    palettes.extend(rgb565(colors))
    for bank,indexed in groups:
        add(bank,indexed)
    im=cutting()
    # Reuse the rail palette for the extra rock face tiles.
    native=np.frombuffer(palettes[320:352],'<u2').astype(int)
    rgb=np.stack([native&31,(native>>5)&31,native>>10],axis=1)*8
    faces=[]
    for h in (32,16,8):
        rgba=_shrink(im,13,h).astype(int)
        pix=1+((rgba[:,:,None,:3]-rgb[None,None,1:12])**2).sum(3).argmin(2)
        pix[rgba[:,:,3]==0]=0
        faces.append(pix.astype('B'))
    add(13,faces)
    assert len(tiles)<=16384-15*128 and len(palettes)==416
    return bytes(tiles),bytes(palettes),table
