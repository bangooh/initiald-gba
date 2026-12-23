"""Use every selected source material in its own course bank, with shared OBJ palettes.
Pack large levels first. Dry and wet preserve the same silhouettes.
"""
import numpy as np, csv,collections,itertools,struct
from pathlib import Path
from PIL import Image
from scipy.spatial import cKDTree
from ..ridge import fog_table, fog_words
from .source import native
def mip(im,w,h):
 a=np.asarray(im.resize((w,h),Image.Resampling.LANCZOS)).copy()
 # Centre the stem under every mip. Only copy existing source texels for
 # subpixel coverage, preserving transparency outside the source silhouette.
 mask=a[:,:,3]>=92;last=np.where(mask)[0].max()
 xx=np.flatnonzero(mask[last]);dx=int(np.rint((w-1)/2-np.median(xx)));dy=h-1-last
 dx=min(w//8,max(-w//8,dx))
 a=np.roll(a,(dy,dx),axis=(0,1))
 if dy:a[:dy]=0
 if dx>0:a[:,:dx]=0
 if dx<0:a[:,dx:]=0
 mask=a[:,:,3]>=92;adds=0
 # X=0 is the only central texel always sampled by both affine signs.
 # Keep a one-texel stem there when a thin off-centre stem would vanish.
 for i in range(1,1+h//3):
    candidates=np.flatnonzero(mask[-i])
    if mask[-i,w//2]:continue
    if i>max(2,h//16) and len(candidates)>=3:continue
    if not len(candidates):a[-i,w//2]=a[-i+1,w//2]
    else:a[-i,w//2]=a[-i,candidates[np.argmin(abs(candidates-w//2))]]
    adds+=int(not mask[-i,w//2]);mask[-i,w//2]=True
 return a[:,:,:3],mask,dx,dy,adds
def allocate(free,shapes):
 requests=[(w*h//64,k,w,h)for k,levels in shapes.items()for w,h in levels]
 out={}
 blocks=[]
 for _,g in itertools.groupby(enumerate(sorted(free)),lambda a:a[1]-a[0]):
  q=[v for j,v in g];blocks.append((len(q),q[0]))
 for size,k,w,h in sorted(requests,reverse=True):
  choices=[a for a in blocks if a[0]>=size]
  if not choices:return
  length,start=min(choices);blocks.remove((length,start));blocks.append((length-size,start+size))
  out[k,w,h]=start
 return out
def plan(counts,thin,free):
 def levels(k,maxh):
  return [(h//2 if k in thin and h>8 else h,h)for h in (64,32,16,8)if h<=maxh]
 shapes={k:levels(k,32)for k in counts}
 if not allocate(free,shapes):
  for k in sorted(counts,key=counts.get):
   if k not in thin:
    thin.add(k);shapes[k]=levels(k,32)
    if allocate(free,shapes):break
 assert allocate(free,shapes)
 for k in sorted(counts,key=lambda k:-counts[k]/(1 if k in thin else 1.65)):
  trial={**shapes,k:levels(k,64)}
  if allocate(free,trial):shapes=trial
 return shapes,allocate(free,shapes)
def build(P,D,actors,rain,locked,protected,colors,wet,load):
 words=fog_words(native)
 inputs=load(P/'trees/family.csv')
 orig={(int(r['route']),int(r['record'])):int(r['previousKind']) for r in load(P/'trees/classified.csv')}
 keymap={};sh=[];audit=[];treeattr=[];stats=[]
 for i in range(0,18,2):
  by=collections.defaultdict(list)
  for r in inputs:
   a,b,f=map(int,[r['route'],r['record'],r['family']])
   if a&~1!=i:continue
   if f<0:keymap[a,b]=(f,0);continue
   by[f].append((a,b,int(r['flip'])))
  counts={k:len(rows)for k,rows in by.items()}
  thin={k for k,rows in by.items() if 2*sum(orig[a,b]==1 for a,b,_ in rows)>=len(rows)}
  free={t for t in range(512,963)if all(t not in protected[j]and(j,t)not in locked for j in (i,i+1))}
  shapes,slots=plan(counts,thin,free)
  pals=[p for p in (3,4,11) if(i,p)not in colors]
  assert len(pals)>=2
  pics={};tints={}
  for k,levels in shapes.items():
   buf=(P/f'trees/art/{i}_{k}.rgba').read_bytes()
   im=Image.frombytes('RGBA',(64,64),buf)
   for w,h in levels:
    rgb,mask,*_=mip(im,w,h)
    assert mask.any()and mask[-1].any()
    pics[k,w,h]=rgb,mask
   tints[k]=rgb[mask].mean(0)
  # Cluster by colour to preserve e.g. autumn leaves and dark evergreens.
  seeds=[max(counts,key=counts.get)]
  while len(seeds)<len(pals):
   seeds.append(max(set(by)-set(seeds),key=lambda k:min(np.linalg.norm(tints[k]-tints[j]) for j in seeds)*counts[k]**.2))
  group={k:pals[seeds.index(k)] if k in seeds else pals[np.argmin([np.linalg.norm(tints[k]-tints[j])for j in seeds])]for k in by}
  for j in (i,i+1):
   sky,values=fog_table(words,j//2,j%2)
   lit={}
   for (k,w,h),(rgb,mask) in pics.items():
    d={64:14,32:25,16:48,8:76}[h]
    f=np.interp(d,[0,12,30,60,100,150,230,360,640],[0,*values])
    if j&1:rgb=rgb*np.array([.39,.45,.56])+3
    lit[k,w,h]=np.rint((1-f)*rgb+f*sky).clip(0,255).astype('u1')[mask]
   for p in pals:
    colors[j,p]='trees'
    cc=np.concatenate([val for (k,w,h),val in lit.items() if group[k]==p])
    pal=Image.fromarray(cc[None]).quantize(15,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).getpalette()
    pal=np.rint(np.array(pal,dtype=float).reshape(-1,3)[:15]/8).clip(0,31).astype(int)
    c=np.pad(pal@np.array([1,32,1024]),(0,15-len(pal))).astype('<u2').tobytes()
    a=j*14848+14432+(p-3)*32+2;b=j*832+416+(p-3)*32+2
    actors[a:a+30]=c
    if j<16:rain[b:b+30]=wet(j,p,c)
    nearest=cKDTree(pal*8)
    for (k,w,h),pixels in lit.items():
     if group[k]!=p:continue
     ix=np.zeros((h,w),'u1');ix[pics[k,w,h][1]]=nearest.query(pixels)[1]+1
     arr=ix.reshape(h//8,8,w//8,8).transpose(0,2,1,3).reshape(-1,2)
     z=(arr[:,0]|(arr[:,1]<<4)).tobytes();tile=slots[k,w,h]
     for t in range(tile,tile+len(z)//32):
      assert t in free and (j,t)not in locked
      locked[j,t]='trees'
     a=j*14848+(tile-512)*32;actors[a:a+len(z)]=z
  for k,levels in shapes.items():
   idx=len(sh)
   for a,b,flip in by[k]:
    assert (a,b)not in keymap
    keymap[a,b]=idx,flip
   shapeset=[(w,h,(group[k]<<12)|0xc00|slots[k,w,h]) for w,h in levels]
   sh.append(shapeset)
   for w,h,attr in shapeset:audit.append([i,k,idx,counts[k],w,h,attr&1023,attr>>12,attr,levels[0][1]])
  stats.append([i,len(by),sum(counts.values()),sum(counts[k]for k in by if shapes[k][0][1]==64),len(free),sum(w*h//64 for k,w,h in slots)])
 assert len(keymap)==17641
 for name,hdr,rows in [('levels','bank family idx count width height tile pal attr maxHeight',audit),('forest','bank families records full64 freeTiles usedTiles',stats)]:
  with (D/(name+'.csv')).open('w')as f:
   w=csv.writer(f);w.writerow(hdr.split());w.writerows(rows)
 return keymap,sh
