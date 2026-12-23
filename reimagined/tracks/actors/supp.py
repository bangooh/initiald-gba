import sys,csv
from pathlib import Path
O=Path('build/actors/road')
def rows(n):return list(csv.DictReader((O/n).open()))
def key(o):return int(o['route']),int(o['record'])
allmap={key(r):r for r in rows('mapping.csv')}
g=list(csv.DictReader(open('qa63/results/boards.csv')))
paired=[]
for o in rows('overlaps.csv'):
 i,j=key(o)
 if i>1:continue
 a=allmap[i,j]
 panels=[p for p in g if int(p['route'])==i and int(p['record'])==int(o['otherRecord'])]
 low=min(panels,key=lambda r:int(r['bottomQ6']))
 delta=abs(float(a['side_m'])-int(low['sideQ8'])/256)
 vertical=int(low['bottomQ6'])/64-float(a['top_m'])
 assert int(o['otherKind'])==6 and delta<.019 and 0<vertical<.221
 paired.append(dict(route=i,record=j,stackRecord=o['otherRecord'],panels=len(panels),lateral_m=round(delta,5),gap_m=round(vertical,5)))
assert len(paired)==96
with (O/'supplementary.csv').open('w',newline='')as f:
 w=csv.DictWriter(f,list(paired[0]));w.writeheader();w.writerows(paired)
