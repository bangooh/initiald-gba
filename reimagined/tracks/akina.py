"""Associate Akina signs with source faces and merge the two-sided stacks."""
from collections import defaultdict
import math
import struct


def signs(native, r, center, edges, rows):
    rev = r['id']
    path = center.tolist()
    def m2(a,b):return (a[0]-b[0])**2+(a[2]-b[2])**2
    u=[0.]
    for a,b in zip(path,path[1:]):u.append(u[-1]+math.sqrt(m2(a,b)))
    def data():
        code = r['scene']
        folder = native/'data/original_models/courses'/code/'banks'
        file = folder/(code[2:] + '_pol.idasmesh')
        size = file.stat().st_size
        with file.open('rb') as mesh:
            def unpack(fmt):
                return struct.unpack(fmt, mesh.read(struct.calcsize(fmt)))
            for _ in range(unpack('<12xI')[0]):
                for _ in range(unpack('<12xI96x')[0]):
                    hd = unpack('<28I')
                    nv, ni, extra = hd[1:4]
                    end = mesh.tell() + nv*44 + ni*4 + extra
                    if end > size or ni % 3:
                        raise ValueError(f'Invalid Akina mesh extent in {file}')
                    if ni and hd[21] in mats:
                        v = [unpack('<I8fII') for _ in range(nv)]
                        inds = [unpack('<3I') for _ in range(ni//3)]
                        yield hd[21], v, inds, hd
                    mesh.seek(end)

    buckets=defaultdict(list)
    for j,(x,y,z) in enumerate(path):buckets[x//27,z//27].append(j)
    def coords(p):
     x,y,z=p
     near=(k for i in range(-1,2) for l in range(-1,2) for k in buckets[(x//27+i,z//27+l)])
     j=min(near,key=lambda j:m2(p,path[j])+(p[1]-path[j][1])**2,default=-1)
     if j<0 or m2(p,path[j])+(p[1]-path[j][1])**2>26**2:return
     a,b=path[max(0,j-1)],path[min(j+1,len(path)-1)]
     dx,dz=b[0]-a[0],b[2]-a[2];d=math.hypot(dx,dz);dx,dz=dx/d,dz/d
     x,y,z=tuple(c-q for c,q in zip(p,path[j]))
     return u[j]+dx*x+dz*z,dx*z-dz*x,y,dx,dz
    mats={84,85,86,87,88,89,90,91,92,93,95,118,119,120,121,122,123,124,130}
    def groups(v,ids):
     sets={}
     for tri in ids:
      tri=[tuple(round(c,2) for c in v[i][1:4]) for i in tri]
      found=set(tri)
      for p in tri:
       if p in sets:found.update(sets[p])
      for p in found:sets[p]=found
     pts=defaultdict(list)
     for a in v:
      p=tuple(round(c,2) for c in a[1:4])
      if p in sets:pts[min(sets[p])].append(a)
     yield from pts.values()
    def records():
     for k,v,ids,hd in data():
      for pts in groups(v,ids):
       (ax,bx),(ay,by),(az,bz)=[(round(min(c),2),round(max(c),2)) for c in list(zip(*pts))[1:4]]
       w,h=math.hypot(bx-ax,bz-az),by-ay
       if not (.18<w<3.9 and .12<h<3.6):continue
       p=((ax+bx)/2,ay,(az+bz)/2);q=coords(p)
       if q is None:continue
       at,side,y,dx,dz=q;m=round(at)
       if not 0<=m<=r['gates'][-1]:continue
       rim=edges[m][int(side>0)]/4096
       if (abs(side)<rim-.45 or abs(side)>24 or y>5.5 or y<-.7) and abs(at-(2546 if rev&1 else 5004))>1:continue
       sign=1 if side>0 else -1
       off=sign*round(42+10*max(0,abs(side)-rim))
       index=set(pts);a,b,c=next(tuple(v[j] for j in tri) for tri in ids if all(v[j] in index for j in tri))
       b,c=([x-y for x,y in zip(q,a)] for q in (b,c))
       face=dx*(b[2]*c[3]-b[3]*c[2])+dz*(b[1]*c[2]-b[2]*c[1])
       du=sum((a[7]-.5)*(dx*(a[3]-p[2])-dz*(a[1]-p[0])) for a in pts)
       dv=sum((a[8]+.5)*(a[2]-p[1]-h/2) for a in pts)
       n=sum((a[4]*dx+a[6]*dz) for a in pts)/len(pts)
       yield (m,off,k,round(min(3.8,max(.8,y+h))*10),face>0,at,side,y,h,w,du>0,dv>0,hd[6])

    def audit():
     signs=defaultdict(set);old=defaultdict(list)
     for m,s,k,ht,fr,at,x,y,h,w,du,dv,t in records():
      signs[m,s>0].add((k,fr,round((y+h)*10),s,du,dv))
     for m,s,k,h,z in rows:
      if k in (3,5,6):
       assert not z
       old[m,s>0].append((m,s,k,h))
     out=[]
     for key,seq in sorted(old.items()):
      main=[rec for rec in seq if rec[2] in (5,6)]
      if not main:continue
      tag,side=key;group=signs[key]
      # One source column may contain a regulatory stack, an 84 arrow,
      # a rear board, and a warning facing the opposite direction.
      # A-frame supports can share a station with a taller, separate sign.
      if any(t[0]==130 for t in group):
       frame=[a for a in main if a[2]==5 and a[3]<20]
       assert len(frame)==1
       a=frame[0];out.append((*a,a[1],29,a[3],'130'))
       seq.remove(a);main.remove(a)
       if not main:continue
      primary=min(abs(s) for m,s,k,h in main)
      if any(t[0]==88 and t[2]>55 for t in group):
       assert tag==(2546 if rev&1 else 5004)
       assert {86,87,88,89}.issubset({p[0] for p in group})
       rec=main[0];sgn=1 if side else -1
       # The overhead boards span 1.27..6.27 m on the road-right of k_df.
       s=sgn*round(42+10*(3.77-edges[tag][int(side)]/4096))
       h=100;card=33 if rev&1 else 30;name='89/87/88' if rev&1 else '86/87/86'
      else:
       nearby=[t for t in group if abs(abs(t[3])-primary)<=1]
       ds=[t for t in nearby if 119<=t[0]<=124]
       rs=[t for t in nearby if 87<=t[0]<=93]
       if ds and (not rs or any(t[1] for t in ds)):
        rec=next(a for a in main if a[2]==5)
        # Upper board wins where material 124 occupies a second panel.
        k,front,h,s,du,dv=max(ds,key=lambda t:(t[2],t[1]))
        if not front:
         assert any(t[0]==118 and t[1] for t in nearby)
         card=19;name='118'
        else:
         if du and dv:card={119:14,120:15,121:16,122:17,123:18}[k]
         elif not du and dv:card={119:31,121:32}[k]
         else:
          assert not du and not dv and k==120
          card=20
         name=str(k)+('' if du else '-mirror' if dv else '-alt')
       else:
        rec=next(a for a in main if a[2]==6)
        # Ignore duplicate detail meshes with the same material.
        bymat={t[0]:max(q for q in rs if q[0]==t[0]) for t in rs}
        stack=sorted(bymat.values(),key=lambda t:-t[2])
        k,front,h,s,du,dv=stack[0]
        assert all(t[1]==front for t in stack)
        if not front:assert any(t[0]==86 and t[1] for t in nearby)
        mats=tuple(t[0] if front else 86 for t in stack)
        card={(90,88):21,(90,87):22,(90,88,87):23,(89,88):24,
              (89,93):25,(91,87):26,(86,86):27,(86,86,86):28}[mats]
        name='/'.join(map(str,mats))
       s=rec[1]
      for a in seq:
       if a[2]==3:assert any(t[0]==84 for t in group)
       out.append((*a,s,card,h,name) if a==rec else (*a,0,0,0,'merged'))
     return sorted(out)

    table = audit()
    if len(table) != 246:
        raise ValueError('Unexpected Akina sign count')
    return {tuple(row[:4]): tuple(row[4:7]) for row in table}
