"""Locate kind-6 assemblies and split their UV charts."""
from .source import batches, charts, dimensions, groups, mats, routes, survey, write
from pathlib import Path

dest=Path("qa63/source")
dest.mkdir(exist_ok=True, parents=True)
rows=[]
for ix in range(9):
 code=routes[ix*2]['scene'];components=[];tex={}
 if ix not in (3,8):
    tex=dimensions(code)
    for ch,bid,mat,V,f in batches(code,mats[ix][4]):
        for idx,a,b,faces in groups(V[:,1:4],f):
            components.append((ch,bid,mat,idx,a,b,V,faces))
 for r in routes[ix*2:ix*2+2]:
    sub=list(survey(r,components,tex));rows+=sub
    print(code,r['id'],len(set(q['record']for q in sub)),len(sub),flush=True)
rows.sort(key=lambda r:(r['route'],r['record'],r['component_rank'],r['face']))
base=[r for r in rows if not r['chart']]
split={(r['route'],r['record'],r['component_rank'])for r in rows if r['chart']}
write(dest,'charts.csv',[r for r in rows if r['chart'] or (r['route'],r['record'],r['component_rank']) not in split])
