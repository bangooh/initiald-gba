"""Local geometry and texture readers shared by the roadside atlas passes."""
import csv
import json
import os
import struct
from pathlib import Path
import collections
from collections import defaultdict
import numpy as np
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

from ..contacts import mats, cars
from ..native import course_textures

native = Path(os.environ['TOUR_NATIVE'])
routes = json.loads(Path('course.json').read_text())
codes = [r['scene'] for r in routes[::2]]
root = Path('build/actors')
W = root/'trees'
W.mkdir(parents=True, exist_ok=True)

def read(code, suffix, kind):
    folder = 'original_assets' if kind == 'Textures' else 'original_models'
    return (native/'data'/folder/'courses'/code/suffix).read_bytes()


def raw(code, suffix):
    return read(code, suffix, 'Models')


def tex(code):
    return course_textures(native, code)


def texbank(code, allowed):
    return {k:v for k,v in tex(code).items() if k in allowed}


def batches(code,materials=range(65536)):
 a=read(code,'banks/'+code[2:]+'_pol.idasmesh','Models');o=16
 for chunk in range(struct.unpack_from('<I',a,12)[0]):
    n=struct.unpack_from('<I',a,o+12)[0];o+=112
    for batch in range(n):
        z=struct.unpack_from('<28I',a,o);o+=112
        nv,ni,b=z[1:4]
        if z[21] in materials and ni:
            yield chunk,batch,z[21],np.frombuffer(a,'<f4',11*nv,o).reshape(-1,11),np.frombuffer(a,'<u4',ni,o+44*nv).reshape(-1,3)
        o+=44*nv+4*ni+b
 assert o==len(a)
def components(v,f,keep):
 # Same weld precision as world.py and same connected-component order.
 pts,j=np.unique(np.round(v,2),axis=0,return_inverse=True);j=j.ravel()[f]
 g=coo_matrix((np.ones(j.size),(j.ravel(),np.roll(j,1,axis=1).ravel())),shape=(len(pts),)*2)
 n,L=connected_components(g,directed=False)
 lo=np.full((n,3),np.inf);hi=-lo
 np.minimum.at(lo,L,pts);np.maximum.at(hi,L,pts)
 lab=L[j[:,0]]
 for idx,(a,b)in enumerate(zip(lo,hi)):
    dx,h,dz=b-a;w=np.hypot(dx,dz)
    if keep(w,h):
        yield idx,a,b,f[lab==idx]
def charts(V,faces):
 # Split UV seams, keeping any triangles joined by a common xyz+uv vertex.
 keys=V[faces.ravel()][:,[1,2,3,7,8]]
 _,ids=np.unique(np.round(keys,5),axis=0,return_inverse=True)
 ids=ids.reshape(-1,3)
 roots=list(range(int(ids.max())+1))
 def root(x):
    while roots[x]!=x:x=roots[x]
    return x
 for a,b,c in ids:
    roots[root(b)]=root(a);roots[root(c)]=root(a)
 labels=np.array([root(i)for i in ids[:,0]])
 return [faces[labels==i]for i in np.unique(labels)]

def axis(a,b,size):
 base=np.floor(.5*(a+b));a-=base;b-=base
 return int(np.floor(a*size+1e-4)),int(np.ceil(b*size-1e-4))
def loadpath(r):
 i=r['id']
 pos=np.fromfile(native/'data/courses'/(r['code']+'_path.bin'),'<f4',offset=8).reshape(-1,3).astype(float)
 if i%2:pos=pos[::-1]
 period=len(pos)-1;a=np.arange(r['start'],r['start']+r['goal']+1)
 loop=r['goal']>period
 if loop:a%=period
 pos=pos[a];u=np.r_[0,np.linalg.norm(np.diff(pos[:,::2],axis=0),axis=1).cumsum()]
 end=r['gates'][-1];assert round(u[-1])==end
 t=cKDTree(pos[:period if loop else len(pos)])
 edges=np.fromfile('build/space43/path%dp2.bin'%(i if i<16 else i-10),'<i2').reshape(-1,2)
 return pos,u,period,loop,end,t,edges

def objects(c,rev):
 a=raw(c,'scene_day_'+('reverse'if rev else'forward')+'.idasobjects')
 _,_,_,cnt,sel,trans=struct.unpack_from('<8s5I',a);o=28
 out=[]
 for i in range(cnt):
    n=struct.unpack_from('<I',a,o+100)[0];o+=104
    for j in range(n):
        k,x,y,z,ry,rx,s=struct.unpack_from('<I3f2If',a,o);o+=44
        out.append((i,j,k,x,y,z,ry&65535,rx&65535,s))
 ds=collections.defaultdict(set)
 for j in range(sel):
    n=struct.unpack_from('<I',a,o+4)[0];o+=8
    for _ in range(n):
        i,b=struct.unpack_from('<II',a,o);o+=28;ds[i].add(b)
 assert o+8*trans==len(a)
 return out,ds


def save(f, rows):
    with (W/f).open('w', newline='') as z:
        w = csv.DictWriter(z, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)
