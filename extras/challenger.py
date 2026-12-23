"""Convert the GD interrupt02 mesh and its flash layer to a 4bpp tile bank."""
import math
import struct
import numpy as np
from graphics import pvr

FOCAL_X = 120 * 1.8106600046157837
FOCAL_Y = 80 * 2.4142134189605713
SCALE = .0258883499
DEPTH = .15000000596046448
WIDTH, HEIGHT, SAMPLES = 192, 32, 4


def project(x, y, z, u, v):
    ratio = SCALE / (DEPTH-z)
    return (120 + FOCAL_X * (x-3.1999998092651367+.6)*ratio,
            80 - FOCAL_Y * (y+2.3999998569488525-1.8)*ratio, u, 1+v)


def parts(folder):
    data = pvr.unpack(folder/"interrupt02_pol.bin.nz")
    offsets = struct.unpack("<3I", (folder/"interrupt02_pol.tbl").read_bytes())
    raw = pvr.unpack(folder/"interrupt02_tex.bin.nz")
    table = (folder/"interrupt02_tex.tbl").read_bytes()
    part = 0
    # The third chunk is the separate "accepting challengers" badge.
    for start, end in zip(offsets, offsets[1:]):
        pos = start+96
        while pos < end:
            index, = struct.unpack_from("<I",data,pos+36)
            fmt, count = struct.unpack_from("<II",data,pos+88)
            pos += 96
            if fmt != 10 or count*24+pos > end or index != part or part >= 4:
                raise ValueError("Unexpected interrupt02 mesh")
            w, h, fmt, where = struct.unpack_from("<HHB3xI",table,index*16)
            if w != (256 if index < 2 else 512) or h != 64:
                raise ValueError("Unexpected interrupt02 texture")
            xs, ys = pvr.axes(w,h)
            source = np.frombuffer(raw,"<u2",w*h,where)
            image = pvr.expand(source[ys[:,None]+xs[None,:]],fmt)
            vertices, faces, strip = [], [], []
            for j in range(count):
                tag, *vertex = struct.unpack_from("<I5f",data,pos)
                pos += 24
                vertices.append(project(*vertex))
                strip.append(j)
                if len(strip)>=3:
                    if tag>>29 & 3 == 2:
                        faces.append((strip[0],j-1,j))
                    else:
                        faces.append((j-2,j-1,j) if len(strip)%2 else (j-1,j-2,j))
                if tag>>31:
                    strip.clear()
            yield index, image, vertices, faces
            part += 1
    if part != 4:
        raise ValueError("Incomplete interrupt02 mesh")


def sample(image,u,v):
    h,w = image.shape[:2]
    x = np.clip(np.where(u>1,2-u,u)*w-.5,0,w-1)
    y = np.clip(v*h-.5,0,h-1)
    out = np.zeros((len(u),4))
    for i in range(4):
        dx,dy = i&1,i>>1
        weight = (x%1 if dx else 1-x%1)*(y%1 if dy else 1-y%1)
        tx = np.minimum(x.astype(int)+dx,w-1)
        ty = np.minimum(y.astype(int)+dy,h-1)
        out += image[ty,tx]*weight[:,None]
    return out


def paint(host):
    n = SAMPLES
    buffer = np.zeros((HEIGHT*n*WIDTH*n,7))
    offset = np.arange(len(buffer))
    y = 56+((offset//(WIDTH*n))+.5)/n
    for index, image, vertices, faces in parts(host/"model/interrupt"):
        if not index:
            x = vertices[0][0]+(offset%(WIDTH*n)+.5)/n
        used = np.zeros(len(buffer), dtype=bool)
        for ia,ib,ic in faces:
            a,b,c = vertices[ia],vertices[ib],vertices[ic]
            bx,by = b[0]-a[0],b[1]-a[1]
            cx,cy = c[0]-a[0],c[1]-a[1]
            det = bx*cy-by*cx
            if not det:
                continue
            s = (cy*(x-a[0])-cx*(y-a[1]))/det
            t = (bx*(y-a[1])-by*(x-a[0]))/det
            r = 1-s-t
            hit = (r>=0)&(s>=0)&(t>=0)&~used
            used |= hit
            def interpolate(k):
                return a[k]*r[hit]+b[k]*s[hit]+c[k]*t[hit]
            rgba = sample(image,interpolate(2),interpolate(3))
            alpha = rgba[:,3:4]/255
            if index != 3:
                buffer[hit,:3] += (rgba[:,:3]-buffer[hit,:3])*alpha
                buffer[hit,6] += (1-buffer[hit,6])*alpha[:,0]
            buffer[hit,3:6] += (rgba[:,:3]-buffer[hit,3:6])*alpha
    sums = np.zeros((HEIGHT,WIDTH,7))
    grid = buffer.reshape(HEIGHT,n,WIDTH,n,7)
    for i in range(n*n):
        sums += grid[:,i//n,:,i%n,:]
    visible = sums[:,:,6] >= n*n*.5
    colors = np.clip(sums[visible,:6]/sums[visible,6:7],0,255)
    return visible, colors


def cluster(colors):
    # One shared tile index between the base and the flash palette.
    def distances(p):
        dif = (colors-p)**2 * [1.1,1.1,1,.35,.35,.35]
        return dif.sum(1)

    palette = colors[:1].copy()
    for size in range(1,16):
        if size > 1:
            error = np.minimum.reduce([distances(p) for p in palette])
            palette = np.vstack([palette,colors[error.argmax()]])
        for _ in range(15):
            ids = np.argmin([distances(p) for p in palette],axis=0)
            for i in range(size):
                points = colors[ids==i]
                if len(points):
                    palette[i] = points.mean(0)
    return np.argmin([distances(p) for p in palette],axis=0)+1, palette


def generate(host):
    visible, colors = paint(host)
    labels, palette = cluster(colors)
    packed = np.floor(palette*31/255+.5).astype(int).reshape(15,2,3) @ [1,32,1024]
    indices = np.zeros((HEIGHT,WIDTH),int)
    indices[visible] = labels
    tiles = indices.reshape(4,8,24,8).transpose(0,2,1,3).reshape(-1,8)
    words = tiles @ (1 << (4*np.arange(8)))
    # The 40-frame entrance follows a cubic-decay cosine with a 25-frame
    # period. Round the projected position to a GBA pixel once per frame.
    span = FOCAL_X * SCALE / (DEPTH-.0001)
    shifts = [round(span*8*(1-i/40)**3*math.cos(2*math.pi*i/25)) for i in range(40)]
    lines = ["/* 24 x 4 GBA BG tiles. Place at (24,56). Index 0 transparent. */"]

    def emit(kind,name,values,bits):
        lines.append(f"static const {kind} {name}[{len(values)}]={{")
        for i in range(0,len(values),8):
            lines.append("".join((f"0x{v:0{bits}x}," if bits else f"{v},") for v in values[i:i+8]))
        lines.append("};")

    emit("unsigned short","bannerPal53",[0,*packed[:,0]],4)
    emit("unsigned short","bannerFlash53",[0,*packed[:,1]],4)
    emit("short","bannerX53",shifts,0)
    emit("unsigned int","bannerTiles53",words,8)
    return ("\n".join(lines)+"\n").encode("ascii")
