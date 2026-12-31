"""Bake record-specific sprite IDs without adding an extra per-frame record lookup.
The original placement lists and sign indices are immutable. Only copies in build/objects70 are packed.
"""
from pathlib import Path
import struct,json,csv,re,collections
import numpy as np
B=Path('build');D=B/'objects70';D.mkdir(exist_ok=True)
P=B/'actors'
def load(fname):
 with fname.open() as f:return list(csv.DictReader(f))
def parse(f):
 b=f.read_bytes();o=0
 while o<len(b):
  bank,t,n=struct.unpack_from('<BHH',b,o);o+=5
  assert bank<18 and n>0 and o+n<=len(b)
  yield bank,t,b[o:o+n];o+=n
 assert o==len(b)
def slots(t,d):
 assert len(d)%32==0 and 512<=t<963 and t+len(d)//32<=963
 return range(t,t+len(d)//32)
protected={i:set(range(863,868)) for i in range(18)}
for i in range(18):
 if i in (6,7,16,17):protected[i].update([*range(640,683),*range(704,757),*range(931,963)])
 else:protected[i].update([*range(736,745),962])
 if i in (12,13):protected[i].update([*range(765,773),775,776,*range(918,926),928])
actors=bytearray((P/'initial.dat').read_bytes());rain=bytearray((P/'wet.dat').read_bytes())
for f in ['tiles.bin','tiny64.bin']:
 for i,t,d in parse(Path('sign63')/f):
  if not t:
   a=i*14848+14432+6*32
   b=i*832+416+6*32
   assert len(d)==32
   actors[a:a+32]=rain[b:b+32]=d
  else:
   for j in [i,i+1]:
    protected[j].update(slots(t,d))
    a=j*14848+(t-512)*32
    actors[a:a+len(d)]=d
assert len(actors)==18*14848 and len(rain)==16*832
from ..ridge import fog_table, fog_words
from .source import native
words=fog_words(native)
def wet(i,p,b):
 # Preserve the rainpack 18 m foliage fog. Other OBJ slots have no tint.
 if p not in (3,4,11) or (p==11 and i in (0,1,2,3,8,9)):return b
 fog,q=fog_table(words,i//2,i%2,True)
 t=np.interp(18,[0,12,30,60,100,150,230,360,640],[0]+list(map(float,q)))
 c=(np.frombuffer(b,'<u2').astype('i4')[:,None]>>[0,5,10]&31)*8.
 return (np.rint((c*(1-t)+fog*t)/8).clip(0,31).astype(int)@np.array([1,32,1024])).astype('<u2').tobytes()
locked={};colors={};recs={};origin={};swaps={}
for group,allowed in [('trees',(0,1,8)),('road',(2,3,4)),('people',(7,10,11))]:
 root=P/group
 for row in load(root/('family.csv' if group=='trees'else 'map.csv')):
  key=int(row['route']),int(row['record'])
  assert key not in recs
  recs[key]=row;origin[key]=group,allowed
 if group=='trees':continue
 entries=list(parse(root/'tiles.bin'))
 # Accept per-bank records or just the even bank for a common silhouette.
 odd={i for i,t,d in entries if t and i&1}
 for i,t,d in entries:
  if not t:
   p=d[0]; assert len(d)==33 and p in (3,4,5,6,7,10,11,14,15) and (i,p)not in colors,(i,p,len(d))
   colors[i,p]=group
   a=i*14848+14432+(p-3)*32+2;b=i*832+416+(p-3)*32+2
   actors[a:a+30]=d[3:]
   if i<16:rain[b:b+30]=wet(i,p,d[3:])
  else:
   for k in ([i] if i&1 or i+1 in odd else [i,i+1]):
    for s in slots(t,d):
     assert s not in protected[k] and (k,s)not in locked,(group,k,s,locked.get((k,s)))
     locked[k,s]=group
    a=k*14848+(t-512)*32;actors[a:a+len(d)]=d
for row in load(P/'people/swap.csv'):
 key=int(row['route']),int(row['record'])
 assert key[0] in (2,3)and key not in swaps
 swaps[key]=row
def shapes(row):return tuple(tuple(map(int,q))for q in json.loads(row['shapes']))
def check(sh,i,g):
 assert len(sh)<=4
 for w,h,a in sh:
  assert (w,h) in [(8,8),(16,16),(32,32),(64,64),(16,8),(32,8),(32,16),(64,32),(8,16),(8,32),(16,32),(32,64)]
  for b in (i&~1,i|1):
   assert colors[b,a>>12]==g
   for t in range(a&1023,(a&1023)+w*h//64):assert locked.get((b,t))==g,(b,t,g)
# Supplementary 16x8 Myogi arrow plates. The small level uses the same UVs.
for i in (0,1):
 for j,t in enumerate((683,685)):
  addr=i*14848+(t-512)*32
  src=np.frombuffer(actors[addr:addr+64],'u1').reshape(2,8,4)
  pixels=np.stack([src&15,src>>4],axis=-1).reshape(2,8,8).transpose(1,0,2).reshape(8,16)
  small=np.zeros((8,8),'u1')
  small[3:5]=pixels[2:6:2,1::2]
  assert small.any()
  tile=687+j
  assert tile not in protected[i] and (i,tile)not in locked
  locked[i,tile]='road'
  addr=i*14848+(tile-512)*32
  actors[addr:addr+32]=(small[:,::2]|(small[:,1::2]<<4)).tobytes()
from .forest import build
forest,forestShapes=build(P,D,actors,rain,locked,protected,colors,wet,load)
rows=(P/'shapes.h').read_text().split('};')[0]
cards=[];altlist=[];new=[];log=[];shbase=34
for i in range(18):
 out=[]
 for j,(m,s,k,h,z)in enumerate(struct.iter_unpack('<HhBBh',(B/f'world/obj{i}.dat').read_bytes())):
  key=i,j;old=k
  flip=int(k>=31 or (k<14 and k!=5 and s>0))
  if k in (5,6)or 14<=k<=33:
   group='sign'
   assert key not in recs
  else:
   r=recs.pop(key);group,allowed=origin[key];assert k in allowed
   flip=int(r['flip']) if group!='trees' else 0
   if group=='trees':
    idx,flip=forest[key]
    if idx<0:
     group=r['reason'];h=flip=0;k=0
    else:k=256+idx
   elif i<2 and old==3:
    group='attached';h=flip=0
   else:
    sh=shapes(r);check(sh,i,group)
    if sh:
     lo,hi=float(r['lo']),float(r['hi'])
     if lo!=hi:
      z=round(lo*6.4);h=max(1,round(hi-lo))
     if key in swaps:
      a=swaps.pop(key);assert int(a['flip'])==flip and (float(a['lo']),float(a['hi']))==(lo,hi)
      alt=shapes(a);check(alt,i,group);pair=sh,alt
      if pair not in altlist:altlist.append(pair)
      k=-1-altlist.index(pair)
     else:
      if sh not in cards:cards.append(sh)
      k=shbase+cards.index(sh)
    else:k=9;h=0;flip=0;z=0;group+='_merged'
  assert 0<=h<128
  out.append([m,s,k,h|(flip<<7),z]);log.append([i,j,m,s,old,group,out[-1]])
 new.append(out)
assert not recs and not swaps
border=shbase+len(cards)
cards.extend(a for a,b in altlist);cards.extend(b for a,b in altlist)
firstTree=shbase+len(cards);cards.extend(forestShapes)
assert shbase+len(cards)<=256
for levels in cards:rows+='{'+','.join('{%d,%d,%d}'%s for s in levels)+'},\n'
rows+='};\nenum { WEATHER_FIRST70=%d, WEATHER_STEP70=%d, TREE_FIRST70=%d };\n'%(border,len(altlist),firstTree)
(D/'cards.h').write_text(rows, newline='\n')
for i,records in enumerate(new):
 buf=bytearray()
 for obj in records:
  if obj[2]<0:obj[2]=border-1-obj[2]
  if obj[2]>=256:obj[2]+=firstTree-256
  buf+=struct.pack('<HhBBh',*obj)
 (D/f'obj{i}.dat').write_bytes(buf)
with (D/'assigned.csv').open('w')as f:
 w=csv.writer(f);w.writerow('route record metre side originalKind category sprite flip heightDM riseQ6'.split())
 for *head,(_,_,k,h,z) in log:w.writerow(head+[k,h>>7,h&127,z])
with (D/'slots.csv').open('w')as f:
 w=csv.writer(f);w.writerow(['bank','slot','category'])
 for (i,t),group in sorted(locked.items()):w.writerow([i,t,group])
 for (i,p),group in sorted(colors.items()):w.writerow([i,'p'+str(p),group])
(B/'actors60.dat').write_bytes(actors);(B/'rain63.bin').write_bytes(rain)

from course import lz
from ..backdrop import bake
(B/'r17/world_actors.bin').write_bytes(lz.pack(bytes(actors),14848))
(B/'r17/world_back.bin').write_bytes(bake(actors,(B/'world/haze.dat').read_bytes()))
