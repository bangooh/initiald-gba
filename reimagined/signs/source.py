"""Project the surviving kind-5 and kind-6 boards onto each course mesh."""
from collections import defaultdict
from functools import lru_cache
from pathlib import Path
import csv
import numpy as np
from ..tracks.actors.source import axis, batches, charts, components, loadpath, mats, routes, tex


def groups(v,f):
    return components(v, f, lambda w,h: .18<w<3.9 and .12<h<3.6)


@lru_cache(maxsize=1)
def textures(code):
    return tex(code)


def pixels(code, material):
    return textures(code)[material]


def dimensions(code):
    return {i: image.shape[:2][::-1] for i, image in textures(code).items()}


def faceparts(V,faces,unit):
 tri=V[faces,1:4]
 norm=V[faces,4:7].mean(axis=1).astype(float)
 geom=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
 geom/=np.maximum(1e-8,np.linalg.norm(geom,axis=1))[:,None]
 norm=np.where((np.linalg.norm(norm,axis=1)>.25)[:,None],norm,geom)
 norm/=np.maximum(np.linalg.norm(norm,axis=1),1e-9)[:,None]
 dot=norm[:,::2]@unit
 for label,sel in [('front',dot<0),('back',dot>=0)]:
    if not np.any(sel):continue
    chosen=np.unique(faces[sel])
    vv=V[chosen];uv=vv[:,7:9].astype(float);xyz=vv[:,1:4].astype(float)
    right=xyz[:,2]*unit[0]-xyz[:,0]*unit[1]
    u,v=uv.T
    flipx=int((u-u.mean())@right<0)
    flipy=int((v-v.mean())@xyz[:,1]>0)
    yield chosen,label,dot[sel].mean(),uv.min(0),uv.max(0),flipx,flipy,norm[sel].mean(axis=0),len(chosen),geom[sel,::2].mean(axis=0)@unit,geom[sel].mean(0)
def survey(r,components,tex,kind=6,describe=None):
 i=r['id'];code=r['scene'];pos,u,period,loop,end,t,edges=loadpath(r)
 objs=np.fromfile(f'build/world/obj{i}.dat',dtype='<u2,i2,u1,u1,i2')
 entries=[(j,int(o[0]),int(o[1]),int(o[3])) for j,o in enumerate(objs) if o[2]==kind]
 candidates=defaultdict(list)
 for ch,bid,mat,idx,a,b,V,f in components:
    p=(a+b)*.5;p[1]=a[1];width=np.linalg.norm((b-a)[::2]);h=b[1]-a[1]
    radius,j=t.query(p)
    if radius>26:continue
    dx,_,dz=pos[min(j+1,len(pos)-1)]-pos[max(0,j-1)]
    x,y,z=p-pos[j];d=np.hypot(dx,dz);side=(dx*z-dz*x)/d
    meter=u[j]+(dx*x+dz*z)/d;m=round(meter)
    if not 0<=m<=end:continue
    rim=edges[m,int(side>0)]/4096
    if abs(side)<rim-.45 or abs(side)>24 or y>5.5 or y<-.7:continue
    sign=1 if side>0 else -1;offset=sign*round(42+10*max(0,abs(side)-rim))
    tall=round(np.clip(y+h,.8,3.8)*10)
    tw,th=tex[mat]
    parts=[]
    eye=np.array([np.interp(max(0,meter-12),u,col)for col in pos[:,::2].T])
    sight=p[::2]-eye;sight/=np.maximum(1e-9,np.linalg.norm(sight))
    cs=charts(V,f)
    for chart,ff in enumerate([f]+(cs if len(cs)>1 else [])):
      for chosen,face,dot,lo,hi,fx,fy,normal,nv,wind,gn in faceparts(V,ff,np.array([dx,dz])/d):
        if chart:
            xyz=np.round(V[ff.ravel(),1:4],2).astype(float)
            a,b=xyz.min(0),xyz.max(0)
            p=(a+b)*.5;p[1]=a[1];width=np.linalg.norm((b-a)[::2]);h=b[1]-a[1]
            x,y,z=p-pos[j];side=(dx*z-dz*x)/d
        x0,x1=axis(lo[0],hi[0],tw);y0,y1=axis(lo[1],hi[1],th)
        dot12=normal[::2]@sight;view12='front' if dot12<0 else 'back'
        flipx12=fx^int(view12!=face)
        details = describe(code,mat,V[chosen],gn,sight) if describe else {}
        parts.append(dict(code=code,material=mat,chunk=ch,batch=bid,part=idx,face=face,dot=dot,width_m=width,bottom_m=y,top_m=y+h,side_m=side,tex_w=tw,tex_h=th,x0=x0,y0=y0,x1=x1,y1=y1,flipx=fx,flipy=fy,vertices=nv,wind=wind,raw_m=meter,px=p[0],py=p[1],pz=p[2],u0=lo[0],v0=lo[1],u1=hi[0],v1=hi[1],view12=view12,dot12=dot12,flipx12=flipx12,nx=normal[0],ny=normal[1],nz=normal[2],chart=chart,**details))
    while m<=end:
        candidates[m,sign].append((offset,tall,parts))
        if not loop:break
        m+=round(u[period])
 for rec,m,side,ht in entries:
    c=candidates[m,1 if side>0 else -1]
    assert c,(i,rec,m,'no matches')
    c.sort(key=lambda x:abs(x[0]))
    assert c[0][:2]==(side,ht),(i,rec,m,side,ht,[a[:2]for a in c])
    for k,(s,h,parts)in enumerate(c):
        for group in parts:
            yield dict(route=i,record=rec,metre=m,side_dm42=side,old_dm=ht,**group,chosen=int(k==0),component_rank=k)
def write(dest,name,rows):
 tmp=dest/(name+'.tmp')
 with tmp.open('w')as fp:
    writer=csv.DictWriter(fp,fieldnames=list(rows[0]));writer.writeheader()
    for row in rows:writer.writerow({k:round(float(v),6) if isinstance(v,(float,np.floating))else v for k,v in row.items()})
 tmp.replace(dest/name)


def choose():
 groups=defaultdict(list)
 for v in csv.DictReader(open('qa63/source/charts.csv')):
    for k in ['width_m','side_m','dot','bottom_m','top_m','raw_m']:v[k]=float(v[k])
    for k in ['route','record','material','chunk','x0','y0','x1','y1','flipx','flipy','metre']:v[k]=int(v[k])
    v["face"]=v["view12"];v["dot"]=float(v["dot12"]);v["flipx"]=int(v["flipx12"])
    groups[v['route'],v['record']].append(v)
 out={}
 for key,lines in sorted(groups.items()):
    # Keep the near LOD for a matched assembly. Reject overlapping fronts
    # and duplicate backs on exactly the same plane.
    order=sorted(lines,key=lambda r:(r['face']!='front',r['chunk'],-r['top_m'],r['batch']))
    saved=[]
    for r in order:
        h=r['top_m']-r['bottom_m']
        if h<.1 or r['top_m']<=.2 or r['top_m']>9:continue
        if any(min(r['top_m'],o['top_m'])-max(r['bottom_m'],o['bottom_m'])>.35*min(h,o['top_m']-o['bottom_m']) for o in saved):continue
        saved.append(r)
    out[key]=sorted(saved,key=lambda r:-r['top_m'])[:6]
 return out
def sprite(r):
 return tuple(r[k]for k in ('code','material','x0','y0','x1','y1','flipx','flipy'))
