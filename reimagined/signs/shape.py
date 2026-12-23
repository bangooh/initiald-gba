"""Recover the original outline of each selected sign from the mesh."""
from pathlib import Path
import collections,csv,re,struct
import numpy as np
from scipy.spatial import ConvexHull
from .source import batches, charts, choose, faceparts, groups, loadpath, mats, routes

dest=Path('qa64/shape/original')
dest.mkdir(parents=True,exist_ok=True)
station=choose()
paths={r['id']:loadpath(r)for r in routes}
head=Path('sign63/data.h').read_text()
def table(name):
 body=head.split(name+'[]={')[1].split('};')[0]
 return [list(map(int,words.split(',')))for words in re.findall(r'\{([-\d,]+)\}',body)]
S=table('listStation63');P=table('listPanel63')
assert len(S)==len(station)==632
def geometry(xyz,step):
 xz=xyz[:,::2];_,__,V=np.linalg.svd(xz-xz.mean(0),full_matrices=False)
 axis=V[0]*np.sign(np.dot(V[0],[-step[1],step[0]]))
 xy=np.column_stack((xz@axis,-xyz[:,1]))
 xy=(xy-xy.min(0))/np.ptp(xy,axis=0)
 hull=ConvexHull(xy);uv=xy[hull.vertices];n=len(uv)
 diamond=np.array([[0,.5],[.5,0],[.5,1],[1,.5]])
 d=np.max(np.min(np.linalg.norm(uv[:,None]-diamond,axis=2),axis=0))
 radius=np.max(abs(np.linalg.norm(uv-.5,axis=1)-.5))
 shape='other'
 corners=xyz[hull.vertices]
 vec=np.roll(corners,-1,axis=0)-corners
 sides=np.linalg.norm(vec,axis=1)
 sideRatio=float(sides.min()/sides.max())
 vec/=sides[:,None]
 ortho=float(abs((vec*np.roll(vec,1,axis=0)).sum(1)).max())
 tilt=float(abs(vec[:,1]).min())
 if n==4 and d<.10 and sideRatio>.98 and ortho<.03 and tilt>.55:shape='diamond'
 elif n>=8 and radius<.045:shape='round'
 elif hull.volume>.975:shape='rect'
 elif n==4 and ortho<.07:shape='tilted_rect'
 elif n==6 and sideRatio>.99 and abs(ortho-.50)<.01:shape='hexagon'
 elif n==6 and .06<sideRatio<.10 and .65<hull.volume<.70:shape='six_corners'
 return shape,n,round(hull.volume,5),round(float(d),5),round(float(radius),5),round(sideRatio,5),round(ortho,5),round(tilt,5),xy,hull.vertices
blob=Path('sign63/tiles.bin').read_bytes();at=0;tiles={}
while at<len(blob):
 i,t,n=struct.unpack_from('<BHH',blob,at);at+=5
 if t:tiles[i,t]=blob[at:at+n]
 at+=n
def mask(i,t,n):
 if not t:return '',''
 a=np.frombuffer(tiles[i&~1,t],dtype='u1')
 if len(a)!=n*n//2:raise ValueError("Unexpected raster size")
 ink=np.stack([a&15,a>>4],axis=1).reshape(n//8,n//8,8,8).transpose(0,2,1,3).reshape(n,n)>0
 y,x=np.nonzero(ink);ink=ink[y.min():y.max()+1,x.min():x.max()+1]
 h,w=ink.shape;yy,xx=np.mgrid[:h,:w]
 u=abs(2*(xx+.5)/w-1);v=abs(2*(yy+.5)/h-1)
 shape='other'
 if ink.all():shape='square' if h==w else 'rect'
 elif (ink==(u+v<=1+1.e-7)).all():shape='diamond'
 elif (ink==(u*u+v*v<=1.02)).all():shape='round'
 return shape,'-'.join(map(str,ink.sum(1)))
def save(name,rows):
 with (dest/name).open('w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
out=[];corners=[]
for i in range(0,18,2):
 pair={k:v for k,v in station.items() if k[0]//2==i//2}
 if not pair:continue
 code=routes[i]['scene'];parts={}
 for ch,bid,mat,V,f in batches(code,mats[i//2][4]):
    for idx,a,b,faces in groups(V[:,1:4],f):
        cs=charts(V,faces)
        for num,ff in enumerate(cs,int(len(cs)>1)):
            parts[ch,bid,idx,num]=(mat,V,ff,np.array([(a[0]+b[0])/2,a[1],(a[2]+b[2])/2]))
 for (rid,rec),rows in pair.items():
    ix=list(map(int,head.split(f'boardIndex{rid}[]={{')[1].split('};')[0].strip().rstrip(',').split(',')))[rec]
    side,k,count=S[ix];assert len(rows)==count and side==round(np.mean([r['side_m']for r in rows])*256)
    for j,r in enumerate(rows):
        a=tuple(int(r[x])for x in ['chunk','batch','part','chart'])
        mat,V,ff,anchor=parts[a];assert mat==r['material']
        normal=np.array([float(r[x])for x in ['nx','ny','nz']])
        pos,_,__,___,____,tree,edges=paths[rid]
        _,ix=tree.query(anchor)
        step=(pos[min(ix+1,len(pos)-1)]-pos[max(0,ix-1)])[::2]
        ids=next(g[0] for g in faceparts(V,ff,step/np.linalg.norm(step)) if np.allclose(g[7],normal,atol=1e-6))
        assert len(ids)==int(r['vertices']),(rid,rec,a,len(ids),r['vertices'])
        uv=V[ids,7:9]
        assert np.allclose(np.r_[uv.min(0),uv.max(0)],[float(r[x])for x in ['u0','v0','u1','v1']],atol=1e-6)
        shape,n,area,d,rad,sr,ortho,tilt,xy,order=geometry(V[ids,1:4].astype(float),step)
        for num,idx in enumerate(order):
            u,v=uv[idx]
            tx=(float(u)-np.floor((float(r['u0'])+float(r['u1']))*.5))*int(r['tex_w'])
            ty=(float(v)-np.floor((float(r['v0'])+float(r['v1']))*.5))*int(r['tex_h'])
            corners.append(dict(route=rid,record=rec,panel=j,corner=num,x=round(float(xy[idx,0]),5),y=round(float(xy[idx,1]),5),tex_x=round(tx,5),tex_y=round(ty,5)))
        top,bottom,lo,hi,span=P[k+j]
        assert top==round(r['top_m']*64) and bottom==round(r['bottom_m']*64)
        sm,sw=mask(rid,lo,8);lg,lw=mask(rid,hi,16)
        mismatch=shape in ('diamond','round','hexagon','six_corners') and shape!=sm
        if hi:assert sm==lg
        out.append(dict(mismatch=int(mismatch),route=rid,record=rec,metre=r['metre'],panel=j,code=code,material=mat,chunk=a[0],batch=a[1],part=a[2],chart=a[3],face=r['face'],x0=r['x0'],y0=r['y0'],x1=r['x1'],y1=r['y1'],geometry=shape,hull=n,area=area,diamond_error=d,radial_error=rad,side_ratio=sr,orthog_error=ortho,min_tilt=tilt,tile8=lo,shape8=sm,rows8=sw,tile16=hi,shape16=lg,rows16=lw))
 print(code,collections.Counter((o['geometry'],o['shape8']) for o in out if o['code']==code))
assert len(out)==len(P)
save('shapes.csv',out)

save('vertices.csv',corners)
