"""Orthographic cutouts from Akina's static parking and roadside meshes."""
import numpy as np


def _raster(batches, tex, yaw, pitch, *, grade=True):
    # All pieces share one camera and depth buffer. Projection is computed in
    # float64 because the source towns are thousands of metres from origin.
    a, b = np.deg2rad([yaw, pitch])
    s,c = np.sin(a), np.cos(a)
    u,v = np.sin(b), np.cos(b)
    view = np.array(((c, s*u, s*v), (0.,-v,u), (-s, c*u, c*v)))
    if not batches:
        raise ValueError("Missing static roadside mesh in Akina df_pol")
    verts = np.vstack([xyz for _,xyz,_,_ in batches])
    origin = verts.mean(axis=0, dtype=np.float64)
    pts = (verts-origin)@view
    lo,hi = pts.min(axis=0),pts.max(axis=0)
    scale = min(62/(hi[0]-lo[0]),31/(hi[1]-lo[1]))
    offset = np.array((32-(hi[0]+lo[0])*.5*scale,32-hi[1]*scale,0.))
    ss = 4
    depth = np.full((32*ss,64*ss), -np.inf)
    rgb = np.zeros((*depth.shape,3),dtype=np.float64)
    for idx,xyz,uv,tri in batches:
        surf = tex[idx]
        h,w = surf.shape[:2]
        p = (((xyz-origin)@view)*scale+offset)*ss
        for ids in tri:
            pos = p[ids]
            x0,y0,z0 = pos[0]
            x1,y1,z1 = pos[1]-pos[0]
            x2,y2,z2 = pos[2]-pos[0]
            area = x1*y2-x2*y1
            if abs(area)<1e-5:
                continue
            xmin,ymin = np.maximum(np.floor(pos[:,:2].min(axis=0)).astype(int),0)
            xmax,ymax = np.minimum(np.ceil(pos[:,:2].max(axis=0)).astype(int),[64*ss,32*ss])
            y,x = np.ogrid[ymin:ymax,xmin:xmax]
            x = x+0.5-x0
            y = y+0.5-y0
            l = (x*y2-y*x2)/area
            r = (y*x1-x*y1)/area
            z = z0+l*z1+r*z2
            roi = depth[ymin:ymax,xmin:xmax]
            j,i = np.nonzero((l>=-1e-7)&(r>=-1e-7)&(l+r<=1.0000001)&(z>=roi))
            if not len(j):
                continue
            q = uv[ids].astype(float)
            st = q[0]+l[j,i,None]*(q[1]-q[0])+r[j,i,None]*(q[2]-q[0])
            # Address wrapped native V in the bank's upright row order.
            x = np.floor(st[:,0]*w).astype(int)%w
            y = h-1-np.floor(st[:,1]*h).astype(int)%h
            sample = surf[y,x]
            take = sample[:,3]>=128
            j,i = j[take],i[take]
            roi[j,i] = z[j,i]
            normal = np.cross(pos[1]-pos[0],pos[2]-pos[0])
            normal *= np.sign(normal[2])/np.linalg.norm(normal)
            shade = .68+.35*max(0.,normal@[-.55,-.65,.52])
            rgb[j+ymin,i+xmin] = sample[take,:3]*shade
    coverage = np.isfinite(depth).reshape(32,ss,64,ss).sum(axis=(1,3))
    avg = rgb.reshape(32,ss,64,ss,3).sum(axis=(1,3))/np.maximum(1,coverage[:,:,None])
    frame = np.zeros((32,64,4),np.uint8)
    opaque = coverage>=6
    # Recover local contrast before the shared 4bpp palette is chosen.
    color = avg[opaque]
    if grade:
        color += .25*(color-color.mean(axis=1,keepdims=True))
        color = color*1.2-12
    frame[opaque,:3] = np.clip(np.rint(color),0,255)
    frame[opaque,3] = 255
    return frame


def sample(src, w, h, cutoff=72):
    """Area fetch with premultiplied alpha. Black outside leaves stays transparent."""
    def weights(d, s):
        left = np.arange(d)[:,None] * s
        start = np.arange(s) * d
        return np.maximum(0,np.minimum(left+s,start+d)-np.maximum(left,start)) / s
    a = src.astype(float)
    a[:,:,:3] *= a[:,:,3:] / 255
    x = weights(w,a.shape[1])
    y = weights(h,a.shape[0])
    b = np.stack([y@c@x.T for c in a.transpose(2,0,1)],axis=2)
    b[:,:,:3] *= 255/np.maximum(1,b[:,:,3:])
    b[:,:,3] = 255*(b[:,:,3]>=cutoff)
    return b


def palette_for(canvases):
    """Weighted 15-colour fit in the actual 5-bit/channel display space."""
    rgb = np.vstack([a[a[:,:,3]>0,:3] for a in canvases])
    colors, weight = np.unique(np.clip(np.rint(rgb/8),0,31).astype(int), axis=0,return_counts=True)
    ramp = [colors[np.argmax(weight)]]
    d = np.full(len(colors),65536)
    for _ in range(14):
        d = np.minimum(d,((colors-ramp[-1])**2).sum(1))
        ramp.append(colors[np.argmax(d*d*weight)])
    ramp = np.array(ramp)
    for _ in range(6):
        group = ((colors[:,None,:]-ramp)**2).sum(2).argmin(1)
        for k in range(len(ramp)):
            mask = group==k
            if mask.any():
                ramp[k] = np.rint(np.average(colors[mask],axis=0,weights=weight[mask]))
    return ramp
