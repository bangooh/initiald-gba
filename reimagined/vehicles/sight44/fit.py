"""From Tour root. Optional angle-calibration table for chase mode. No wheel raster modifications."""
import numpy as np,re,math,argparse,csv
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--out',type=Path,default=Path('.'))
args=p.parse_args()
F=112.8542099
file=Path('coach43/tables.h').read_text().splitlines()
ints=lambda row:np.array(list(map(int,re.findall(r'-?\d+',row))))
offset=np.array([ints(s) for s in file[4:35]])
model=ints(file[1].split('=')[1]);cut=ints(file[37])
axle=np.array([ints(s)[:4] for s in Path('grip21/data.h').read_text().splitlines()[3:38]])[model]/4096
table=np.fromfile('camera39/extents.bin','<i2').reshape(66,2,54,16)[:31,0]/16
mp=np.arange(27)
master=np.minimum(8,(mp+1)//3)
base=np.array([5*i/F for i in range(5)]+[3.6/(g+4.6) for g in [10,5,2,0]])
tan=np.r_[np.linspace(base[:-1],base[1:],3,endpoint=False).T.ravel(),base[-1]+np.arange(3)*(base[-1]-base[-2])/3]
# Vectorised sample dimensions [n, vehicle].
def geometry(x,z):
 x,z=x[:,None],z[:,None]
 d=z+4.6
 frac=np.where(z<=8,12+z*2,20+z)
 iz=np.minimum(35,frac.astype('i4'))
 fz=(frac-iz)[...,None]
 ix=np.minimum(5,(x/1.2).astype('i4'))[...,None]
 fx=x/1.2-ix[...,0]
 cols=np.arange(16)[None,None,:]
 row=np.arange(31)[None,:,None]
 rect=table[row,iz[...,None],cols]*(1-fz)+table[row,iz[...,None]+1,cols]*fz
 xx,yy=np.arange(len(d))[:,None],row[...,0]
 ix=ix[...,0]*2
 l=-(rect[xx,yy,ix+1]*(1-fx)+rect[xx,yy,ix+3]*fx)
 r=-(rect[xx,yy,ix]*(1-fx)+rect[xx,yy,ix+2]*fx)
 top,bot=rect[:,:,14],rect[:,:,15]
 w=r-l;h=bot-top
 f,b,t,tt=axle.T
 # World-space top-down contact points, projected into the source frame.
 Z=(d[...,None]+np.stack([f,b,f,b,b,b],axis=1))
 X=(x[...,None]+np.stack([-t,-tt,t,tt,0*b,0*b],axis=1))
 Y=np.broadcast_to(np.array([1.68,1.68,1.68,1.68,1.68,.85]),Z.shape)
 Z[:,:,-1]-=.82
 u=(F*X/Z-((l+r)*.5)[...,None])/w[...,None]
 v=(F*Y/Z-((top+bot)*.5)[...,None])/h[...,None]
 return u,v,w,h,(l+r)*.5
gap=np.array([10,10,10,10,10,10,5,2,0])[master]
side=base[master]*(gap+4.6)
U,V,*_=geometry(side,gap)
def errors(x,z,q):
 u,v,w,h,c=geometry(x,z)
 a,b=U[q],V[q]
 corr=np.where(w>=36,(offset[:,26+q].T-offset[:,26-q].T)/512,0.)
 a=a+corr[...,None]*(1-2*np.abs(a))
 # Difference vector, scaled in screen units with fixed original body bounds.
 def azim(a,b):
  return np.arctan2((a[...,1]-a[...,0])*w,(b[...,1]-b[...,0])*h)*180/math.pi
 da=np.abs(azim(a,b)-azim(u,v))
 dx=(a-u)*w[...,None]
 dy=(b-v)*h[...,None]
 df=np.hypot(dx[...,0:2],dy[...,0:2]).mean(-1)
 # 4 wheel contact points, rear midpoint, license-plate centre.
 e=((dx*dx+.22*dy*dy)*np.array([1,2,.25,1,1,2])).mean(-1)
 norm=np.abs(np.arctan(tan[q])-np.arctan(x/(z+4.6)))*180/math.pi
 return np.stack([da,df,e,np.broadcast_to(norm[:,None],da.shape)],axis=2)
def fit():
 zs=np.arange(21)/2
 z=np.repeat(zs,27);q=np.tile(mp,len(zs));x=tan[q]*(z+4.6)
 z=np.maximum(z,0); x=np.minimum(x,7.2)
 score=np.zeros((len(x),27))
 for n in range(27):
  e=errors(x,z,np.full(len(z),n))
  a,b,c,d=e.mean(1).T
  score[:,n]=np.sqrt(c)+np.minimum(35,a)*.094+d*.18+.11*np.abs(q-n)**2
  score[(np.abs(n-q)>2)|(q<=3)&(n!=q)|(z==10)&(n!=q)|(x>4.2)&(n!=q),n]=1e7
 matrix=score.reshape(21,27,27)
 def dynamic(sc):
  prev=np.zeros(27)
  steps=[]
  for c in sc:
   tmp=prev[:,None]+.08*(mp[None,:]-mp[:,None]-1)**2
   tmp[(mp[None,:]-mp[:,None]>2)|(mp[None,:]-mp[:,None]<0)]=1e9
   steps.append(tmp.argmin(0))
   prev=tmp.min(0)+c
  i=prev.argmin();out=[]
  for step in steps[::-1]:
   out.append(i);i=step[i]
  return np.array(out[::-1])
 ans=np.tile(mp,(21,1))
 for k in range(19,-1,-1):
  sc=matrix[k]+.23*(mp[None,:]-ans[k+1,:,None])**2
  sc[np.abs(mp[None,:]-ans[k+1,:,None])>1]=1e9
  ans[k]=dynamic(sc)
 return ans
def compare(x,z,m):
 b=geometry(x,z)[4]
 old=(b*16>=cut[:,None,None]).sum(0).astype(int)
 q=np.searchsorted(cut,F*16*x/(4.6+z),side='right')
 new=m[np.minimum(20,np.maximum(0,np.rint(z*2).astype(int))),q]
 stats=[]
 for case in range(3):
  if case==0:
   e=errors(x,z,q)
   for n in np.unique(old):
    t=old==n
    e[t]=errors(x,z,np.full(len(z),n))[t]
  else:e=errors(x,z,[q,new][case-1])
  e=e.reshape(-1,4)
  stats.append(np.r_[e.mean(0),np.percentile(e,95,axis=0)])
 return np.array(stats)
m=fit()
assert m.shape==(21,27) and m.min()==0 and m.max()==26
assert np.all(np.abs(np.diff(m,axis=0))<=1)
assert np.all((np.diff(m,axis=1)>=0)&(np.diff(m,axis=1)<=2))
assert np.max(abs(m-mp))<=2 and not np.any(m[:,0]) and np.array_equal(m[-1],mp)
def store():
 with (args.out/'fit.h').open('w', newline='\n') as f:
  print('// Absolute angle steps about the rear view. Rows 0..10 m every 0.5 m.',file=f)
  print('static const unsigned char aim44[21][27]={',file=f)
  for row in m:print(' {'+','.join(map(str,row))+'},',file=f)
  print('};',file=f)
  print('static inline int aimView44(int view,int gap,int front){',file=f)
  print('    if(front || gap>=40960)return view;',file=f)
  print('    int k=gap<=0?0:(gap+1024)>>11;',file=f)
  print('    int step=aim44[k][view<26?26-view:view-26];',file=f)
  print('    return view<26?26-step:26+step;\n}',file=f)
store()
