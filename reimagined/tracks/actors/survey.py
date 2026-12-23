"""Project the visible structure, arrow and post faces from each course."""
import hashlib
from .source import *
dest = root/'road'
dest.mkdir(exist_ok=True, parents=True)

def groups(v,f):
    return components(v, f, lambda w,h: (.18<w<3.9 and .12<h<3.6) or (3<h<14 and 4<w<30))


def export(file,rs):
 if not rs:return
 with (dest/file).open('w',newline='')as f:
    w=csv.DictWriter(f,list(rs[0]));w.writeheader()
    for row in rs:w.writerow({k:round(float(v),7)if isinstance(v,(float,np.floating))else v for k,v in row.items()})
def source(ix):
 code=routes[ix*2]['scene'];tags={}
 for mat in sum([mats[ix][j]for j in [2,5,6]],[]):
    k=next(i for i,mm in enumerate(mats[ix])if mat in mm)
    if k in [2,5,6]and mat not in cars[ix]:tags[mat]={2:3,5:4,6:2}[k]
 tex=texbank(code,tags)
 components=[]
 for ch,bid,mat,V,ff in batches(code,tags):
    kind=tags[mat]
    for idx,a,b,f in groups(V[:,1:4],ff):
        dx,h,dz=b-a;w=np.hypot(dx,dz)
        p=(a+b)*.5;p[1]=a[1]
        if not(3<h<14 and 4<w<30 if kind==2 else .18<w<3.9 and .12<h<3.6):continue
        q,tri=np.unique(f.ravel(),return_inverse=True)
        components.append((kind,ch,bid,mat,idx,p,w,h,V[q,1:9].copy(),tri.reshape(-1,3)))
 return code,components,tex
def candidates(i,components):
 pos,u,period,loop,end,t,edges=loadpath(routes[i])
 rows=[]
 for index,(kind,ch,bid,mat,idx,p,width,h,v,tri) in enumerate(components):
    radius,j=t.query(p)
    if radius>26:continue
    dx,_,dz=pos[min(j+1,len(pos)-1)]-pos[max(0,j-1)]
    x,y,z=p-pos[j];d=np.hypot(dx,dz);side=(dx*z-dz*x)/d
    dist=u[j]+(dx*x+dz*z)/d;m=round(dist)
    if not 0<=m<=end:continue
    rim=edges[m,int(side>0)]/4096
    if abs(side)<rim-.45 or abs(side)>24 or y>11 or y< -6:continue
    if kind==2:
        if abs(side)<rim+1:continue
        height=min(h,8)
    else:
        if y<-.7 or y>5.5:continue
        height=np.clip(y+h,.8,3.8)
    offset=(1 if side>0 else -1)*round(42+10*max(0,abs(side)-rim))
    while m<=end:
        rows.append((m,offset,kind,round(height*10),index,dist,side,y,dx/d,dz/d))
        if not loop:break
        m+=round(u[period]);dist+=u[period]
 keep={};last={}
 for a in sorted(rows,key=lambda a:(a[0],abs(a[1]))):
    m,s,k,h=a[:4];tag=(s>0,k)
    if m-last.get(tag,-100)<[0,0,13,2,3][k]:continue
    last[tag]=m
    key=(m,s,k,h)
    assert key not in keep
    keep[key]=a
 return pos,u,keep
def derive(v,f,eye,p,tangent):
 dx,dz=(p[::2]-eye);d=np.hypot(dx,dz);unit=np.array([dx/d,dz/d])
 xyz=v[:,:3].astype(float);uv=v[:,6:8].astype(float)
 right=xyz[:,2]*unit[0]-xyz[:,0]*unit[1];depth=xyz[:,::2]@unit
 X=right-(right.min()+right.max())*.5;Y=xyz[:,1].max()-xyz[:,1];Z=depth-depth.min()
 normals=v[f,3:6].mean(1).astype(float)
 geom=np.cross(xyz[f[:,1]]-xyz[f[:,0]],xyz[f[:,2]]-xyz[f[:,0]])
 gweight=np.linalg.norm(geom,axis=1);wind=geom[:,::2]@unit;normal=normals[:,::2]@unit
 flip=int((uv[:,0]-uv[:,0].mean())@right<0)
 vflip=int((uv[:,1]-uv[:,1].mean())@Y<0)
 return dict(viewX=unit[0],viewZ=unit[1],projectedW=np.ptp(X),projectedH=np.ptp(Y),projectedD=np.ptp(Z),d12=d,
             u0=uv[:,0].min(),v0=uv[:,1].min(),u1=uv[:,0].max(),v1=uv[:,1].max(),uleft=flip,vup=vflip,
             front12=int((wind<0).sum()),rear12=int((wind>0).sum()),net12=wind.sum()/max(gweight.sum(),1e-9),
             geoFrontArea=-wind[wind<0].sum()*.5,geoBackArea=wind[wind>0].sum()*.5,
             litFront=int((normal<0).sum()),litRear=int((normal>0).sum()),nx=normals[:,0].mean(),nz=normals[:,2].mean(),tangentX=tangent[0],tangentZ=tangent[1])
def audit():
 mapping=[];overlap=[];summ=[];unused=[];matsUsed=[]
 for ix in range(9):
    code,components,tex=source(ix);pack={};unique={};existing=set()
    for i in (ix*2,ix*2+1):
        pos,u,cands=candidates(i,components)
        objs=np.fromfile(f'build/world/obj{i}.dat','<u2,i2,u1,u1,i2')
        near=[(j,*map(int,list(o)[:4]))for j,o in enumerate(objs)if o[2]in(5,6)or o[2]>=14]
        counts=collections.Counter()
        for j,o in enumerate(objs):
            m,s,k,h=map(int,list(o)[:4])
            if k not in (2,3,4):continue
            key=(m,s,k,h)
            *_,index,dist,side,y,tx,tz=cands.pop(key)
            kind,ch,bid,mat,idx,p,width,ah,v,tri=components[index]
            assert kind==k
            eye=np.array([np.interp(max(0,dist-12),u,col)for col in pos[:,::2].T])
            desc=derive(v,tri,eye,p,[tx,tz])
            t=tex[mat];th,tw=t.shape[:2]
            if index not in unique:
                unique[index]=len(unique)
                pack[f'v{index}']=v;pack[f'f{index}']=tri.astype('<u2');pack[f't{mat}']=t
                existing.add(mat)
            rec=dict(route=i,record=j,metre=m,side=s,kind=k,height=h,scene=code,material=mat,chunk=ch,batch=bid,part=idx,index=index,
                     X=p[0],Y=p[1],Z=p[2],station_m=dist,side_m=side,top_m=y+ah,bottom_m=y,width_m=width,height_m=ah,
                     vertices=len(v),faces=len(tri),tex_w=tw,tex_h=th,**desc)
            mapping.append(rec);counts[k,mat]+=1
            for ji,mm,ss,kk,hh in near:
                if abs(m-mm)>2 or s*ss<0 or abs(s-ss)>10:continue
                overlap.append(dict(route=i,record=j,metre=m,side=s,kind=k,height=h,material=mat,otherRecord=ji,otherMetre=mm,otherSide=ss,
                                    otherKind=kk,otherHeight=hh,deltaMetre=m-mm,deltaSide=(s-ss)*.1))
        for k,a in cands.items():
            unused.append(dict(route=i,metre=k[0],side=k[1],kind=k[2],height=k[3],material=components[a[4]][3]))
        print(i,code,counts,'unused',len(cands),flush=True)
        for (kind,mat),n in sorted(counts.items()):
            summ.append(dict(route=i,scene=code,kind=kind,material=mat,records=n))
    np.savez_compressed(dest/f'bank{ix*2}.npz',**pack)
    for mat in sorted(existing):
        t=tex[mat]
        matsUsed.append(dict(scene=code,material=mat,width=t.shape[1],height=t.shape[0],sha256=hashlib.sha256(t).hexdigest()))
 export('mapping.csv',mapping);export('overlaps.csv',overlap);export('unused.csv',unused)
 export('summary.csv',summ);export('materials.csv',matsUsed)
 assert len(mapping)==2666
if __name__=='__main__':audit()
