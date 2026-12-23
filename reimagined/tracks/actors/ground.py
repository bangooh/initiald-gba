"""Generate the two small Akina surface samples used by the shared OBJ palette."""
from collections import defaultdict
from pathlib import Path
import struct

import numpy as np
from PIL import Image

from .raster import sample, palette_for, _raster
from .source import native, tex, batches

def _path(folder, suffix):
    raw = (folder / ('k_df_path' + suffix + '.bin')).read_bytes()
    if struct.unpack_from('<2I', raw) != (4089, 3):
        raise ValueError('Unexpected k_df path dimensions')
    return np.frombuffer(raw, '<f4', offset=8).reshape(4089, 3).astype(float)


def distances(center):
    ds=np.linalg.norm(np.diff(center[:,[0,2]],axis=0),axis=1)
    s=np.r_[0.,ds.cumsum()]
    return s-s[160]

def _panels(vertices, faces):
    # A material can contain many separate signs. A circular sign itself
    # spans several triangle strips, joined by coincident vertex positions.
    xyz, ids = np.unique(vertices.astype(float), axis=0, return_inverse=True)
    remaining = ids.reshape(-1)[faces]
    while len(remaining):
        linked = np.zeros(len(xyz), bool)
        linked[remaining[0]] = True
        while True:
            keep = linked[remaining].any(axis=1)
            panel = remaining[keep]
            if linked[panel].all():
                break
            linked[panel] = True
        a,b,c = xyz[panel].transpose(1,0,2)
        yield xyz[linked], np.cross(b-a,c-a).sum(axis=0)
        remaining = remaining[~keep]


class LayoutAxis:
    """Map native XYZ to (station, right, height) in metres.

    The source side paths define the local right vector. A 3-D nearest-point
    projection would move a tall panel uphill relative to the post below it.
    Intersect the horizontal position with the interpolated right vector and
    use elevation only to select between overlapping bends.
    """
    def __init__(self, native):
        folder = Path(native)/'data/courses'
        self.center = _path(folder, '')
        self.arc = distances(self.center)
        lateral = _path(folder, '_r') - _path(folder, '_l')
        lateral[:, 1] = 0
        self.right = lateral / np.linalg.norm(lateral, axis=1)[:, None]

    def _frame(self, j, t):
        a = self.right[j] + t*(self.right[j+1]-self.right[j])
        center = self.center[j] + t*(self.center[j+1]-self.center[j])
        return center, a/np.linalg.norm(a)

    def world(self, m, x, h):
        """Reconstruct native XYZ, including fractions within either end cell."""
        j = min(len(self.arc)-2, max(0, np.searchsorted(self.arc, m)-1))
        t = (m-self.arc[j])/(self.arc[j+1]-self.arc[j])
        origin, axis = self._frame(j, t)
        return origin + x*axis + (0, h, 0)

    def __call__(self, point):
        p = np.asarray(point, dtype=float)
        # A sign change of the horizontal determinant brackets a crossing.
        c, axis = self.center, self.right
        side = (p[0]-c[:, 0])*axis[:, 2] - (p[2]-c[:, 2])*axis[:, 0]
        cells = np.flatnonzero(side[:-1]*side[1:] <= 0)
        if not len(cells):
            raise ValueError(('No Akina cross-section at XYZ', p))
        # Select the local branch in 3-D before refining the station in XZ.
        # Cell lengths are approximately two metres.
        delta = p - .5*(c[cells]+c[cells+1])
        j = cells[np.argmin(np.einsum('ij,ij->i', delta, delta))]
        d = c[j+1]-c[j]
        da = axis[j+1]-axis[j]
        # det(p - c(t), axis(t)) = 0 is quadratic in t. Bisect within the
        # crossing cell so nearly parallel adjacent axes remain well behaved.
        lo, hi = 0., 1.
        for _ in range(32):
            t = .5*(lo+hi)
            value = ((p[0]-c[j,0]-t*d[0])*(axis[j,2]+t*da[2])
                     - (p[2]-c[j,2]-t*d[2])*(axis[j,0]+t*da[0]))
            if value*side[j] <= 0:
                hi = t
            else:
                lo = t
        origin, right = self._frame(j, t)
        m = self.arc[j]+t*(self.arc[j+1]-self.arc[j])
        return float(m), float((p-origin)@right), float(p[1]-origin[1])


# Group all native signs by their poles to distinguish a single sign from
# the same face mounted in a stack. Only these standalone signs contribute
# to the common reflector palette.
FRONTS = set(range(81, 135)) - {85, 86, 99, 112, 116, 117, 118, 130}
MATERIAL = {3:83, 26:119, 32:120, 33:121, 34:122, 35:123}


def _collect(native, mesh):
    projector = LayoutAxis(native)
    center = projector.center
    groups = []
    posts = defaultdict(list)

    def position(p):
        i = int(np.argmin(((center-p)**2).sum(1)))
        if not 160 <= i <= 3936:
            return
        m,x,h = projector(p)
        axis = projector.world(m,1,0)-projector.world(m,0,0)
        return m,x,h,axis,i

    for ci,chunk in enumerate(mesh[:30]):
        for t,v,uv,tris in chunk:
            if t not in FRONTS and t not in (27,155):
                continue
            if t in FRONTS:
                us = defaultdict(list)
                for xyz,u in zip(v,uv[:,0]):
                    us[tuple(xyz)].append(float(u))
            for panel,n in _panels(v,tris):
                high = np.ptp(panel[:,1])
                if t in (27,155):
                    if high < .48:
                        continue
                    low = panel[panel[:,1] < panel[:,1].min()+.1]
                    if np.linalg.norm(np.ptp(low[:,[0,2]],axis=0))>.6:
                        continue
                    foot = low.mean(0)
                    pos = position(foot)
                    if pos is not None:
                        posts[ci,t].append((foot,high,pos))
                    continue
                p = (panel.min(0)+panel.max(0))*.5
                pos = position(p)
                if pos is None:
                    continue
                m,x,h,axis,i = pos
                if n@(center[i+1]-center[i-1]) <= 0 or not 0 <= round(m) <= 7552:
                    continue
                u = np.array([np.mean(us[tuple(q)]) for q in panel])
                flip = int(((panel-p)@axis)@(u-u.mean())<0)
                w = np.linalg.norm(np.ptp(panel[:,[0,2]],axis=0))
                face = dict(ci=ci,t=t,p=p,m=m,x=x,h=h,w=w,d=high,flip=flip)
                # A sloping road can put the six panels of one pole across
                # two integer metre bins. Group in world XZ before rounding.
                for group in groups:
                    delta = group[0]['p']-p
                    if delta[0]**2+delta[2]**2 < .16**2:
                        group.append(face)
                        break
                else:
                    groups.append([face])

    for group in groups:
        a = group[0]
        if len(group) != 1 or a['t'] not in MATERIAL.values():
            continue
        support = 27 if a['t']==83 else 155
        poles = []
        for foot,_,pos in posts[a['ci'],support]:
            gap = np.linalg.norm((foot-a['p'])[[0,2]])
            if gap <= max(.23,a['w']*.55):
                poles.append((gap,pos))
        if not poles:
            raise ValueError(('Missing sign support',a['m'],a['t']))
        poles.sort(key=lambda q:q[0])
        yield a, [pos[1] for _,pos in poles]


def _face(tex,t,w,h):
    if 119<=t<=123:
        y,x = (np.indices((h,w))+.5)/np.array([h,w])[:,None,None]-.5
        v = np.floor((.5+y-x)*32).astype(int)
        u = np.floor((.5+x+y)*32).astype(int)
        a = tex[t][v.clip(0,31),u.clip(0,31)].astype(float)
        a[(u<0)|(v<0)|(u>=32)|(v>=32),3]=0
    else:
        a = sample(tex[t],w,h)
    a[:,:,:3]=np.clip((a[:,:,:3]-110)*1.22+115,0,255)
    return a


def _canvas(uses,tex,metal,w,h):
    # Use the median height for a material shared by several signs.
    a,poles = sorted(uses,key=lambda it:it[0]['h'])[len(uses)//2]
    scale = h/(a['h']+.5*a['d'])
    canvas = np.zeros((h,w,4))
    for x in poles:
        offset = (x-a['x'])*(-1 if a['flip'] else 1)
        start = int(np.clip(round(w*.5+offset*scale)-1,0,w-2))
        canvas[max(1,round(.4*a['d']*scale)):,start:start+2] = metal[[0,2]]
    bw = int(np.clip(round(a['w']*scale),2,w))
    bh = int(np.clip(round(a['d']*scale),1,h))
    x = round(.5*(w-bw))
    ink = _face(tex,a['t'],bw,bh)
    region = canvas[:bh,x:x+bw]
    region[:] = np.where(ink[:,:,3:]>0,ink,region)
    return canvas


def mirror(mesh, textures):
    parts = [b for b in mesh[4] if b[0] in (12, 13, 14)]
    points = np.vstack([v for _, v, _, _ in parts])
    pivot = (points.min(0)+points.max(0))*.5
    center = _path(native/'data/courses','')
    i = int(np.sum((center-pivot)**2,axis=1).argmin())
    x,z = (center[i+1]-center[i-1])[::2]
    yaw = np.degrees(np.arctan2(-x-.90*z, -z+.90*x))
    rgba = _raster(parts,textures,yaw,3)
    mid = round(float(np.flatnonzero(rgba[-1,:,3]).mean()))
    return rgba[:, mid-8:mid+8]


def palette_samples():
    bank = {m: t[::-1] for m,t in tex('k_df').items()}
    mesh = [[] for _ in range(30)]
    for ch, _, m, v, f in batches('k_df'):
        if ch < len(mesh):
            mesh[ch].append((m,v[:,1:4],v[:,7:9],f))
    assemblies = defaultdict(list)
    for face, posts in _collect(native, mesh):
        assemblies[face['t']].append((face, posts))
    entries = {}
    metal = np.array([[52,65,76,255],[181,189,188,255],[229,222,191,255],[88,93,96,255]])
    for k, material in MATERIAL.items():
        art = _canvas(assemblies[material],bank,metal,8 if k==3 else 16,32)
        entries[k] = [art, sample(art, 8, 16, 36)]
        if k==3:
            rod = np.zeros((32,8,4))
            rod[:,3:5] = metal[[0,2]]
            entries[k].append(rod)
    for k, m in ((4,60),(44,58)):
        post = np.zeros((16,8,4))
        post[2:,2:6] = metal
        post[5:8,2:6,:3] = 25
        post[:5,1:7] = sample(bank[m], 6, 5)
        levels = entries[k] = [sample(post, 8,16,46)]
        for h,ink in ((8,8),(8,5),(16,12)):
            pad = np.zeros((h,8,4))
            w = (ink+1)//2
            left = (8-w)//2
            pad[h-ink:,left:left+w] = sample(levels[0],w,ink,46)
            levels.append(pad)
    entries[67] = [sample(mirror(mesh,bank),16,32,44)]
    palette = palette_for([layer for k in sorted(entries) for layer in entries[k]])
    for k in (3,44):
        frame = entries[k][0]
        tones = np.clip(np.rint(frame[:,:,:3]/8),0,31).astype(int)
        idx = ((tones[:,:,None]-palette)**2).sum(3).argmin(2)
        alpha = frame[:,:,3]>0
        surface = np.zeros(frame.shape,'u1')
        surface[alpha,:3] = palette[idx[alpha]]*8
        surface[alpha,3] = 255
        image = Image.new('RGBA',(32,64))
        image.paste(Image.fromarray(surface).resize((24,64)),(4,0))
        yield image
