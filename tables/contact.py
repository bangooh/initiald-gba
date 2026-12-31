"""Gutter contact geometry and oil patches from GD collision meshes."""
from bisect import bisect
import json
from math import hypot,dist
from pathlib import Path
from struct import unpack_from,iter_unpack
import sys
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from course.mesh import unpack


def collision(base, code, rev):
    if hasattr(base, 'collision'):
        return base.collision(code, rev)
    return unpack(base/'binary'/f'{code}_colli_{rev}.bin.nz')


def mesh(host, courses, rev):
    coll=collision(host,'k_df',rev)
    h=np.frombuffer(coll,'<u4',count=12).astype(int)
    assert tuple(h[:2])==(0x52434c31,1)
    t=np.frombuffer(coll,'<i2',count=h[6]*8,offset=h[7]).reshape(-1,8).astype(int)
    v=np.frombuffer(coll,'<f4',count=h[4]*8,offset=h[5]).reshape(-1,8)[:,:3].astype(float)
    g=(t[:,7]>=0)&((t[:,7]&240)==32)
    assert np.count_nonzero(g)==2298 and np.all((t[g,7]&255)==32)
    # RCL edge j joins vertex j-1 to j. Ignore interior triangle seams.
    ne=t[:,3:6]
    i,j=np.nonzero(g[:,None]&((ne<0)|~g[ne.clip(min=0)]))
    p=np.fromfile(host/'path/k_df_path.bin','<f4',offset=8).reshape(-1,3).astype(float)
    row=courses[6+rev]
    start,size=row['start'],row['goal']
    if rev:p=p[::-1]
    p=p[start:start+size+1]
    # Same horizontal arc length as tour.py, same native-cell tangents as collision.py.
    u=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p[:,[0,2]],axis=0),axis=1))]
    f=np.gradient(p,axis=0)
    f[:,1]=0
    f/=np.linalg.norm(f,axis=1)[:,None]
    return v[t[i,(j-1)%3]],v[t[i,j]],p,u,f,v[t[g,:3]]


def frames(p,u,f,q):
    c=np.stack([np.interp(q,u,t) for t in p.T],1)
    n=np.stack([np.interp(q,u,t) for t in f.T],1)
    n/=np.linalg.norm(n,axis=1)[:,None]
    return c,n


def sample(a,b,p,u,f,q):
    c,n=frames(p,u,f,q)
    out=np.zeros((len(q),2,2))
    for i,(cc,vv) in enumerate(zip(c,n)):
        aa=a@vv-cc@vv
        bb=b@vv-cc@vv
        k=(aa>0)!=(bb>0)
        h=a[k]+(b[k]-a[k])*(aa[k]/(aa[k]-bb[k]))[:,None]-cc
        # Avoid unrelated switchbacks above/below this section.
        x=h[abs(h[:,1])<3.]@[-vv[2],0.,vv[0]]
        for j,xi in enumerate((-x,x)):
            ends=np.sort(xi[(xi>0)&(xi<10)])
            if len(ends):
                assert len(ends)==2 and ends[-1]<8, (q[i],ends)
                out[i,j]=ends
    return out


def breakpoints(y,eps=3):
    """Simplify both boundaries together in Q12. Never bridge gaps."""
    q=np.rint(y*4096).astype(np.int64)
    out=[]
    def split(i,j):
        if j-i>1:
            if j-i>128:
                split(i,i+128)
                split(i+128,j)
                return
            err=(q[i+1:j]-q[i])*(j-i)-(q[j]-q[i])*np.arange(1,j-i)[:,None]
            err=np.max(abs(err),axis=1)
            k=np.argmax(err)
            if err[k]>eps*(j-i):
                split(i,i+1+k)
                split(i+1+k,j)
                return
        out.append(i)
    runs=np.flatnonzero(np.diff(np.r_[False,q[:,0]!=0,False])).reshape(-1,2)
    for i,j in runs:
        if j-i>1:split(i,j-1)
        out.extend([j-1,j])
    return np.array(out)


def akina(host,courses):
    a,b,p,u,f,t=mesh(host,courses,0)
    a1,b1,p1,u1,f1,t1=mesh(host,courses,1)
    # Share one atlas only after proving the native gutter geometry and the
    # overlapping path cells agree. Reverse begins one cell before the goal.
    for left,right in ((t,t1),(a,a1),(b,b1),(p[:-1],p1[-2::-1])):
        assert np.array_equal(left,right)
    assert round(u[-1])==round(u1[-1])==7552
    fine=sample(a,b,p,u,f,np.arange(round(u[-1])*8+1)/8)
    rev_station=int(round(u[-2]*4096))
    nodes=[]
    indexes=[]
    for side in range(2):
        y=fine[:,side]
        b=np.r_[0,breakpoints(y),len(y)-1]
        assert np.all(np.diff(b)>0) and not np.any(y[[0,-1]])
        q=np.rint(y[b]*4096).astype(int)
        assert np.max(np.diff(b)[(q[:-1,0]>0)&(q[1:,0]>0)])<=128
        indexes.append(np.searchsorted(b,np.arange(0,len(y)+128,128),side='right')-1+len(nodes))
        nodes.extend(zip(b,*q.T))
    def nums(values):
        return '\n'.join('    '+','.join(map(str,values[i:i+16]))+',' for i in range(0,len(values),16))
    s=f'''// Generated from the two native Akina RCL1 collision meshes.
#define GUTTER_END24 {(len(fine)-1)*512}u
#define GUTTER_REVERSE24 {rev_station}
#define GUTTER_MIN24 {min(a for _,a,_ in nodes if a)}
#define GUTTER_MAX24 {max(b for _,_,b in nodes)}
static const GutterNode24 gutterNodes24[]={{
'''
    s+=nums(['{%d,%d,%d}'%n for n in nodes])+'\n};\n'
    s+=f'static const unsigned short gutterIndex24[2][{len(indexes[0])}]={{\n'
    for ix in indexes:s+='  {\n'+nums(ix)+'\n  },\n'
    s+='};\nstatic const unsigned short gutterInv24[129]={\n'+nums([0]+[(32768+i//2)//i for i in range(1,129)])+'\n};\n'
    print('Generated',len(nodes),'nodes',len(nodes)*6+4*len(indexes[0])+258,'bytes')
    return s


def road(base,courses,rev):
    raw=(base/'path/k_tu_path.bin').read_bytes()
    pts=list(iter_unpack('<3f',raw[8:]))
    assert unpack_from('<II',raw)==(len(pts),3)
    row=courses[14+rev]
    j,n=row['start'],row['goal']
    p=(pts[::-1] if rev else pts)[j:j+n+1]
    u=[0.]
    for a,b in zip(p,p[1:]):u.append(u[-1]+hypot(b[0]-a[0],b[2]-a[2]))
    def direction(i):
        a,b=p[i-1],p[i+1]
        x,z=b[0]-a[0],b[2]-a[2]
        r=hypot(x,z)
        return x/r,z/r
    def frame(s):
        i=bisect(u,s)-1
        t=(s-u[i])/(u[i+1]-u[i])
        x,y,z=[a+(b-a)*t for a,b in zip(p[i],p[i+1])]
        ax,az=[a+(b-a)*t for a,b in zip(direction(i),direction(i+1))]
        r=hypot(ax,az)
        return x,z,ax/r,az/r
    def project(v):
        i=min(range(len(p)),key=lambda j:dist(v,p[j]))
        assert 2<=i<len(p)-2 and abs(p[i][1]-v[1])<3.
        lo,hi=u[i-1],u[i+1]
        for _ in range(38):
            m=(lo+hi)*.5
            x,z,dx,dz=frame(m)
            t=(v[0]-x)*dx+(v[2]-z)*dz
            if t<0:hi=m
            else:lo=m
        x,z,dx,dz=frame(m)
        across=(v[2]-z)*dx-(v[0]-x)*dz
        assert abs(t)<1e-6
        return round(m*4096),round(across*4096)*(1 if rev else -1)
    # original_data.cpp::originalCollisionFile deliberately reverses k_tu.
    raw=collision(base,'k_tu',1-rev)
    h=unpack_from('<12I',raw)
    assert h[:2]==(0x52434c31,1)
    triangles=[]
    for t in iter_unpack('<8h',raw[h[7]:h[7]+16*h[6]]):
        if t[7]==24:triangles.append([unpack_from('<3f',raw,h[5]+32*i) for i in t[:3]])
    vertices={v:project(v) for tri in triangles for v in tri}
    xz=sorted(vertices.values())
    center=[s for s,x in xz if x==0]
    edge=[(s,x) for s,x in xz if x]
    assert len(triangles)==30 and len(center)==len(edge)==16
    # Exactly 15 adjacent cells. Their inner edge is the centreline.
    assert all(16000<x<17500 for s,x in edge)
    for j in range(15):
        quad={(center[j],0),(center[j+1],0),edge[j],edge[j+1]}
        assert sum(all(vertices[v] in quad for v in tri) for tri in triangles)==2
        assert abs(edge[j][0]-edge[0][0]-8192*j)<128
    return center,edge,frame,triangles
def tsuchi(base,courses):
    out='// Generated by gutter35/mapping.py. Four-byte metre Q12 stations and Q12 widths.\n'
    out+='static const Strip35 strip35[2]={\n'
    for rev in (0,1):
        center,edge,frame,tri=road(base,courses,rev)
        print('condition',14+rev,'inner',center[0]/4096,center[-1]/4096,'outer',edge[0][0]/4096,edge[-1][0]/4096)
        out+='    {%d,%d,{\n'%(center[0],center[-1])
        for i in range(0,16,4):out+='        '+','.join('{%d,%d}'%v for v in edge[i:i+4])+',\n'
        out+='    }},\n'
    return out+'};\n'


def build(host, output):
    courses = json.loads((output/'course.json').read_text())
    for routine, path in ((akina, 'fixed24/gutter_data24.h'), (tsuchi, 'gutter35/strip.h')):
        file = output / path
        file.parent.mkdir(exist_ok=True)
        file.write_text(routine(host, courses), newline='\n')
