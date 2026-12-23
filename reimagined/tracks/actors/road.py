"""Reduce UV-sampled surfaces to the previously allocated 4bpp OBJ banks."""
from pathlib import Path
import sys,json,csv,collections,struct,hashlib
import numpy as np
from PIL import Image,ImageDraw
A=O=Path('build/actors/road')
O.mkdir(parents=True,exist_ok=True)
def rows(file):return list(csv.DictReader((A/file).open()))
def save(file,a):
 with (O/file).open('w',newline='')as stream:
    w=csv.DictWriter(stream,list(a[0]));w.writeheader();w.writerows(a)
R=rows('mapping.csv')
backs={(r['route'],r['record']):r for r in rows('backings.csv')}
posts={int(r['bank']):int(r['material']) for r in rows('supplement.csv')if r['role']=='support_sample'}

def key(r):return r['route'],r['record']
def surface(r):
 idx=r['index'];rear=backs.get(key(r),{}).get('rearVisible')=='1'
 if rear:
    mat=int(backs[key(r)]['reverse']);v=bank['b'+idx];faces=np.arange(6).reshape(2,3)
 else:
    mat=int(r['material']);v=bank['v'+idx];faces=bank['f'+idx]
 x,y,z,_,_,_,u,vv=v.astype(float).T
 dx,dz=float(r['viewX']),float(r['viewZ'])
 X=z*dx-x*dz
 Z=z*dz+x*dx
 q=np.column_stack([X-X.min(),y.max()-y,Z-Z.min(),u,vv])
 if mat==95:
    a,b,c=q[faces,:2].transpose(1,0,2)
    edge=b-a;edge2=c-a
    sides=(edge[:,0]*edge2[:,1]-edge[:,1]*edge2[:,0])<0
    fp=faces[sides].ravel()
    if (u[fp]-u[fp].mean())@X[fp]<=0:sides=~sides
    faces=faces[sides]
    assert len(faces)==2
    assert (u[faces.ravel()]-u[faces.ravel()].mean())@X[faces.ravel()]>0
 return mat,q,faces
def assign(r):
 b=int(r['route'])&~1;kind=int(r['kind']);mat=int(r['material'])
 src,q,f=surface(r);x,y,z,u,v=q.T;rev=(src!=mat)
 flip=0;lo=0;hi=0;tag='';face='front' if not rev else 'back'
 if kind==2:
    if b==4:hi=100
    tag='record'+r['route']+'_'+r['record']
    dims=[(16,16),(8,8)]
 elif kind==3:
    if b==0:
        hi=round(10*float(r['top_m']));lo=hi-2
        dims=[(16,8)]
    elif b in (4,10):
        dims=[(16,16),(8,8)]
    elif b==14 and mat==31 and float(r['u0'])<-.25:
        tag='rotated'
        dims=[(8,16),(8,8)]
        flip=int((v-v.mean())@x<0)
    else:
        dims=[(8,16),(8,8)]
        if not rev and mat in (83,131,31):flip=int((u-u.mean())@x<0)
 elif kind==4:
    dims=[(8,16),(8,8)]
    if mat==21:
        tag='cone';face='component'
    else:
        tag=('amber' if (u.mean()>.5 if b==12 else v.mean()%1>.5)else 'silver')
        face='reflector'
 if not tag:tag='plate'
 return (kind,mat,src,tag),flip,lo,hi,dims,face
def structure(r,W,H):
 ii=r['index']
 geom=[(int(k.split('_')[-1]),v.reshape(-1,8).astype(float))for k,v in context.items()if k.startswith('c'+ii+'_')]
 dx,dz=float(r['viewX']),float(r['viewZ'])
 P=[];T=[];M=[]
 for mat,v in geom:
    x,y,z,_,_,_,u,vv=v.T
    P.append(np.c_[z*dx-x*dz,-y,z*dz+x*dx,u,vv]);M.extend([mat]*(len(v)//3))
 points=np.vstack(P)
 q=points.copy();q[:,:3]-=q[:,:3].min(0)
 q[:,:2]*=np.array([W,H])/np.ptp(q[:,:2],axis=0)
 tri=points[:,:3].reshape(-1,3,3)
 normal=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
 normal/=np.maximum(1.e-8,np.linalg.norm(normal,axis=1)[:,None])
 gain=.76+.24*abs(normal@np.array([.34,.53,.77]))
 if b==4:gain[:]=1.
 ta=[(context['t'+str(m)],g)for m,g in zip(M,gain)]
 return raster(ta,q,np.arange(len(points)).reshape(-1,3),W,H)
def raster(texture,points,F,W,H):
 yy,xx=np.indices((H,W));grid=np.c_[xx.ravel()+.5,yy.ravel()+.5,np.ones(H*W)]
 zbuf=np.full(W*H,np.inf);out=np.zeros((W*H,4),np.uint8)
 for nth,f in enumerate(F):
    tex,gain=texture[nth] if isinstance(texture,list) else (texture,1.)
    q=points[f]
    m=np.c_[q[:,:2],np.ones(3)]
    if abs(np.linalg.det(m))<1.e-8:continue
    coeff=grid@np.linalg.inv(m)
    z=coeff@q[:,2]
    pick=np.flatnonzero(np.all(coeff>=-1.e-6,axis=1)&(z<zbuf))
    if not len(pick):continue
    uv=coeff[pick]@q[:,3:5]
    h,w=tex.shape[:2]
    iu,iv=(np.floor(uv*[w,h]).astype(int)%[w,h]).T
    color=tex[iv,iu].copy()
    color[:,:3]=(color[:,:3]*gain).clip(0,255)
    ok=color[:,3]>24
    out[pick[ok]]=color[ok];zbuf[pick[ok]]=z[pick[ok]]
 return out.reshape(H,W,4)
def draw(r,c,w,h):
 kind,mat,src,tag=c
 sel,q,f=surface(r);assert sel==src
 flip=assign(r)[1]
 b=int(r['route'])&~1
 if flip:q[:,0]=np.ptp(q[:,0])-q[:,0]
 SS=8
 W,H=w*SS,h*SS
 if kind==2:
    ww=W;hh=H
 elif kind==4:
    ww=SS*(6 if h==16 else 5)
    hh=SS*(7 if h==16 else 5)
    if b==2:ww=SS*(4 if h==16 else 3);hh=SS*(5 if h==16 else 3)
    if tag=='cone':ww=SS*(6 if h==16 else 4);hh=H
 elif b==0:
    ww=W;hh=6*SS
 elif b==4:
    ww=W;hh=round(H*.40)
 elif b==10:
    ww=W;hh=round(H*.53)
 elif mat==84:
    ww=W;hh=3*SS if h==16 else 2*SS
 elif tag=='rotated':
    ww=6*SS if h==16 else 4*SS;hh=4*SS if h==16 else 3*SS
 else:
    ratio=.42 if b==8 else .34 if b in(6,16)else .29
    hh=max(3*SS,round(H*ratio));ww=SS*(max(2,round(hh/SS*.72)))
 top=(H-hh)//2 if b==0 else 0
 left=(W-ww)//2
 q[:,0]=q[:,0]/np.ptp(q[:,0])*ww+left
 q[:,1]=q[:,1]/np.ptp(q[:,1])*hh+top
 img=structure(r,W,H) if kind==2 else raster(bank[f't{src}'],q,f,W,H)
 if top==0 and hh<H:
    support=bank[f't{posts[b]}']
    p=np.zeros_like(img)
    n=2 if b==4 else 1
    colw=2*SS
    sy,sx=support.shape[:2]
    for j in range(n):
        center=W//2 if n==1 else W//4*(1+2*j)
        strip=support[(np.arange(H)*sy//H)[:,None],(np.arange(colw)*sx//colw)[None,:]]
        strip=strip[::-1].copy()
        strip[:,:,3]=255
        p[hh//2:,center-colw//2:center+colw//2]=strip[hh//2:]
    img=np.where((img[:,:,3]==0)[:,:,None],p,img)
 def avg(y):return y.reshape(h,SS,w,SS,-1).mean((1,3))
 a=img[:,:,3:4].astype(float)/255
 alpha=avg(a)
 color=avg(img[:,:,:3]*a)/np.maximum(alpha,.01)
 arr=np.concatenate([np.rint(color),255*(alpha>.33)],axis=2).astype('u1')
 if kind==2 and b==4:
    for row in range(h*3//4,h):
        seen=np.flatnonzero(arr[row,:,3])
        if len(seen):
            src=seen[np.argmin(abs(seen-w//2))]
            for x in (w//2-1,w//2):
                if not arr[row,x,3]:arr[row,x]=arr[row,src]
 if tag=='cone':
    for row in range(h*3//4,h):
        support=np.flatnonzero(arr[row,:,3])
        if len(support):baseColor=arr[row,support[0]].copy()
        arr[row,w//2-2:w//2+2]=baseColor
 if not arr[:,:,3].any():raise ValueError((c,r['record']))
 return arr
def palette(images):
 px=np.concatenate([im[im[:,:,3]>0,:3]for im in images])
 x,n=np.unique(px.astype(float),axis=0,return_counts=True)
 weight=n**.6
 chosen=[x[n.argmax()]]
 for _ in range(14):
    d=((x[:,None,:]-chosen)**2).sum(2).min(1)
    chosen.append(x[(d*weight).argmax()])
 p=np.array(chosen)
 for _ in range(12):
    groups=((x[:,None,:]-p)**2).sum(2).argmin(1)
    for j in range(15):
        mask=groups==j
        if np.any(mask): p[j]=np.average(x[mask],axis=0,weights=weight[mask])
 return np.vstack([[0,0,0],p])
def colors(p,b,kind,night):
 gain=[1,1,1] if not night else [.75,.75,.83]if kind!=2 else [.57,.64,.75]
 cols=np.rint(p*gain*31/255).clip(0,31).astype(int)
 native=cols@np.array([1,32,1024])
 native[0]=0  # Transparent entry, never written to the palette bank.
 return native
def pack(im,p):
 idx=1+((im[:,:,None,:3]-p[None,None,1:])**2).sum(3).argmin(2)
 idx[im[:,:,3]==0]=0
 h,w=idx.shape
 q=idx.reshape(h//8,8,w//8,8).transpose(0,2,1,3).reshape(-1,8)
 data=(q[:,0::2]|q[:,1::2]<<4).astype('u1').tobytes()
 return data,idx
def rec(b,tile,d):
 return struct.pack('<BHH',b,tile,len(d))+d
out=bytearray();records=[];notes=[];art=[];variants=[]
for b in range(0,18,2):
 bank=dict(np.load(A/f'mesh{b}.npz'))
 context=dict(np.load(A/f'context{b}.npz')) if b in (4,12) else {}
 sel=[r for r in R if int(r['route'])&~1==b]
 groups=collections.defaultdict(list)
 loc={2:640,3:683,4:704}
 slots={}
 for r in sel:
    tag,flip,lo,hi,dims,face=assign(r)
    groups[tag].append(r)
 for kind in (2,3,4):
    images={};examples={}
    for c,rr in groups.items():
        if c[0]!=kind:continue
        typical=sorted(rr,key=lambda r:float(r['projectedW']))[len(rr)//2]
        if kind==3 and b==4:typical=max(rr,key=lambda r:float(r['projectedW']))
        examples[c]=typical
        dims=assign(typical)[4]
        images[c]=[draw(typical,c,*q)for q in dims]
    if not images:continue
    p=palette(sum(images.values(),[]))
    for c,imgs in images.items():
        shapes=[]
        for im in imgs:
            h,w=im.shape[:2];data,idx=pack(im,p)
            t=loc[kind]
            attr=((kind+3)<<12)|((2 if kind==2 else 1)<<10)|t
            shapes.append([w,h,attr])
            for v in [b,b+1]:out+=rec(v,t,data)
            loc[kind]+=len(data)//32
            art.append((b,c,t,idx,p))
        slots[c]=shapes
        q=examples[c]
        variants.append(dict(bank=b,kind=kind,material=c[1],sampleMaterial=c[2],tag=c[3],representativeRoute=q['route'],representativeRecord=q['record'],records=len(groups[c]),palette=kind+3,shapes=json.dumps(shapes)))
    for night in (0,1):
        data=struct.pack('<B16H',kind+3,*colors(p,b,kind,night))
        out+=rec(b+night,0,data)
 print('bank',b,'next',loc,flush=True)
 assert loc[2]<=683 and loc[3]<=704 and loc[4]<=715
 for r in sel:
    c,flip,lo,hi,dims,face=assign(r)
    shapes=json.dumps(slots[c],separators=(',',':'))
    row=dict(route=r['route'],record=r['record'],flip=flip,lo=lo,hi=hi,shapes=shapes)
    records.append(row)
    notes.append(dict(**row,kind=c[0],material=c[1],sampleMaterial=c[2],tag=c[3],surface=face))
save('map.csv',records);save('choices.csv',notes);save('variants.csv',variants)
(O/'tiles.bin').write_bytes(out)
