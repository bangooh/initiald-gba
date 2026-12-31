"""Retain original plate assignments and bind small Myogi arrows to the same mast."""
from pathlib import Path
import csv,re,json,collections,math
base=Path('qa69/original');out=Path('sign63')
data=(base/'data.h').read_text()
def get(name):
 return data.split(name+'[]={')[1].split('};')[0]
def rows(name):
 return [list(map(int,l.split(','))) for l in re.findall(r'\{([^}]+)\}',get(name))]
def load(name):return list(csv.DictReader(open('build/actors/road/'+name+'.csv')))
stations=rows('listStation63')
panels=rows('listPanel63')
mini=list(map(int,re.findall(r'\d+',(base/'tiny64.h').read_text().split('[]={')[1])))
assert len(panels)==len(mini)
def values(q):return [int(q[k])for k in ['top','bottom','small','large','span','tiny']]
changes=load('apply6')+load('extra6');assert len(changes)==196
for q in changes:
 j=int(q['globalPanel']);a=values(q)
 assert panels[j][2:4]+[mini[j]]==[int(q[k]) for k in ('oldSmall','oldLarge','oldTiny')]
 panels[j]=a[:-1];mini[j]=a[-1]
stacks=[[panels[j]+[mini[j]]for j in range(i,i+n)]for x,i,n in stations]
restored=collections.defaultdict(list)
for q in load('stacks6'):restored[int(q['station'])].append(values(q))
for k,v in restored.items():
 assert len(stacks[k])==2 and len(v)==3
 stacks[k]=v
assert len(restored)==6
def key(r):return int(r['route']),int(r['record'])
survey={key(r):r for r in load('mapping')};art={key(r):json.loads(r['shapes'])for r in load('map')}
index=[list(map(int,re.findall(r'\d+',get('boardIndex'+str(i)))))for i in range(2)]
added=[]
for q in load('supplementary'):
 a,b=key(q);t=index[a][int(q['stackRecord'])];row=survey[a,b];w,h,attr=art[a,b][0]
 assert (w,h)==(16,8)and attr in (0x6400+683,0x6400+685)
 tile=attr&1023
 top,bot,span=[round(float(row[s])*64)for s in ('top_m','bottom_m','width_m')]
 assert stacks[t][-1][1]>=top and top>bot and 23<span<30
 stacks[t].append([top,bot,0x6400+687+(tile-683)//2,attr,span,0])
 added.append(t)
assert len(set(added))==96
P=[];L=[];M=[]
for (x,i,n),s in zip(stations,stacks):
 L.append([x,len(P),len(s)])
 for p in s:P.append(p[:-1]);M.append(p[-1])
assert len(P)==sum(a[2] for a in stations)+102==2206 # 12 unreferenced kind 5 back panels excluded
for name,arr in [('listStation63',L),('listPanel63',P)]:
 data=data.replace(get(name),'\n'+''.join('{'+','.join(map(str,v))+'},\n'for v in arr))
(out/'data.h').write_text(data, newline='\n')
(out/'tiny64.h').write_text('// Derived from source atlas coordinates in qa70/panels.py\nstatic const u16 mini64[]={\n'+''.join(','.join(map(str,M[j:j+24]))+',\n'for j in range(0,len(M),24))+'};\n', newline='\n')
print('panels',len(P),'restored',len(restored),'supplementary',len(added))
