"""Bind each visible spectator or parked car to its original UVs and geometry."""
import io
from collections import Counter
from .source import *
dest = root/'people'
dest.mkdir(exist_ok=True, parents=True)


def groups(v,f):
    return components(v, f, lambda w,h: 1.35<w<6 and .55<h<2.6)


def billboards(r):
 code=r['scene']; rev=r['id']%2
 b=io.BytesIO(read(code,('scene_day_reverse' if rev else 'scene_day_forward')+'.idasbillboards','Models'))
 def pull(fmt):return struct.unpack(fmt,b.read(struct.calcsize(fmt)))
 _,_,_,n,_=pull('<8s4I');seen=set()
 for a in range(n):
    for j in range(pull('<I')[0]):
        owner,k,x,y,z=pull('<2I3f')
        if (x,y,z) in seen:continue
        seen.add((x,y,z))
        yield np.array([x,y,z]),7 if k%2 else 11,k,owner,a,j
def geo(v,f):
 xyz=v[:,1:4].astype(float)
 return xyz.min(0),xyz.max(0)
def load(ix):
 code=routes[2*ix]['scene'];owners=[list(billboards(r))for r in routes[2*ix:2*ix+2]]
 bkeys=set(k for o in owners for _,_,k,*rest in o)
 people={};park=[];bodies={}
 for ch,bid,mat,V,f in batches(code,range(1000)):
    if ch in bkeys:
        assert ch not in people
        people[ch]=(bid,mat,V,f)
    if mat in cars[ix]:
        for idx,a,b,ff in groups(V[:,1:4],f):
            p=(a+b)*.5;p[1]=a[1]
            park.append((p,10,ch,bid,idx,mat))
            bodies[ch,bid,idx]=V,ff
 return people,bodies,owners,park
def match(r,people,bodies,owners,park):
 i=r['id'];code=r['scene'];pos,u,period,loop,end,t,edges=loadpath(r)
 q={}
 for p,k,ch,v,w,l in owners[i%2]+park:
    radius,j=t.query(p)
    if radius>26:continue
    dx,_,dz=pos[min(j+1,len(pos)-1)]-pos[max(0,j-1)]
    x,y,z=p-pos[j];d=np.hypot(dx,dz);side=(dx*z-dz*x)/d
    meter=u[j]+(dx*x+dz*z)/d;m=round(meter)
    if not 0<=m<=end:continue
    rim=edges[m,int(side>0)]/4096
    if abs(side)<rim-.45 or abs(side)>24 or y>11 or y<-6:continue
    sign=1 if side>0 else -1;offset=sign*round(42+10*max(0,abs(side)-rim))
    if k==10:
        bid,idx,mat=v,w,l;V,f=bodies[ch,bid,idx]
        coords=V[np.unique(f),1:4].astype(float)
    else:
        bid,mat,V,f=people[ch];idx=-1
        coords=V[:,1:4].astype(float)
    lo=coords.min(0);hi=coords.max(0)
    eye=np.array([np.interp(max(0,meter-14),u,col)for col in pos[:,::2].T])
    sight=p[::2]-eye;sight/=np.maximum(1e-9,np.linalg.norm(sight))
    width=np.ptp(coords[:,::2]@np.array([-sight[1],sight[0]]))if k==10 else np.linalg.norm((hi-lo)[::2])
    row=dict(code=code,material=mat,chunk=ch,batch=bid,part=idx,owner=v if k!=10 else -1,group=w if k!=10 else -1,index=l if k!=10 else -1,px=p[0],py=p[1],pz=p[2],side_m=side,raw_m=meter,base_m=y,dx=hi[0]-lo[0],dy=hi[1]-lo[1],dz=hi[2]-lo[2],width=width,vertices=len(coords),faces=len(f),eyeX=eye[0],eyeZ=eye[1],lookX=sight[0],lookZ=sight[1],u0=V[f,7].min(),u1=V[f,7].max(),v0=V[f,8].min(),v1=V[f,8].max())
    while m<=end:
        key=m,sign,k
        if key not in q or abs(offset)<abs(q[key][0]):q[key]=offset,row
        if not loop:break
        m+=round(u[period])
 objects=np.loadtxt(f'build/world/obj{i}.csv',delimiter=',',dtype=int)
 rom=np.fromfile(f'build/world/obj{i}.dat',dtype='<u2,i2,u1,u1,i2')
 for j,(m,dm,k,ht,base) in enumerate(objects):
    if k not in (7,10,11):continue
    side,r0=q[m,1 if dm>0 else -1,k]
    assert side==dm and round(r0['base_m']*10)==base,(i,j,side,dm,base,r0)
    assert tuple(rom[j])==(m,dm,k,ht,0)
    yield dict(route=i,record=j,metre=m,side_dm42=dm,kind=k,ht_dm=ht,base_dm=base,**r0)
def write(name,rows):
 with (dest/name).open('w')as fp:
    o=csv.DictWriter(fp,fieldnames=list(rows[0]));o.writeheader()
    for r in rows:o.writerow({k:round(float(v),6)if isinstance(v,(float,np.floating))else v for k,v in r.items()})
def main():
 allrows=[];verts=[]
 for ix in range(9):
    people,bodies,owners,park=load(ix)
    items=[a for r in routes[ix*2:ix*2+2]for a in match(r,people,bodies,owners,park)]
    pp=[q for q in items if q['kind']!=10];cc=[q for q in items if q['kind']==10]
    code=routes[ix*2]['scene']
    for ch,(bid,mat,V,f)in people.items():
        for vn,v in enumerate(V):
            verts.append(dict(code=code,chunk=ch,mat=mat,vertex=vn,x=v[1],y=v[2],z=v[3],u=v[7],v=v[8]))
    print(code,len(pp),len(set(r['material']for r in pp)),'people,',len(cc),'cars',Counter(q['material']for q in cc),flush=True)
    allrows+=items
    del people,bodies,owners,park
 write('actors.csv',allrows);write('people_uv.csv',verts)
 print(len(allrows),Counter(q['kind']for q in allrows))
if __name__=='__main__':main()
