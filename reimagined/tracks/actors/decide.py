"""Resolve slot changes from in-bank R64 tiles before R70 merges."""
from pathlib import Path
import csv,sys,collections
D=Path('build/actors/road')
def rows(n):return list(csv.DictReader((D/n).open()))
def save(n,rr):
 with (D/n).open('w',newline='')as f:
    w=csv.DictWriter(f,list(rr[0]));w.writeheader();w.writerows(rr)
R=rows('facing6.csv');choices={(r['route'],r['record']):r for r in rows('choices.csv')}
parent={(r['route'],r['stackRecord']):choices[r['route'],r['record']]for r in rows('supplementary.csv')}
M=list(csv.DictReader(open('qa63/results/boards.csv')))
assert len(R)==len(M)==1345
decided=[];uncertain=[];extra=[]
for q in R:
 i,j,k,gid,m,x,y=map(int,[q[k]for k in ('route','record','panel','globalPanel','material','x0','y0')])
 dots=[float(q['geom'+str(v)])for v in (6,8,12,16,24)]
 ux,vy=float(q['ux']),float(q['vy'])
 face=q['winding'];front=face=='front'
 signCross=min(dots)<=0<=max(dots)
 edge=abs(dots[2])<.20 or signCross
 old=tuple(int(q[v])for v in ('small','large','tiny'))
 common=dict(route=i,record=j,station=int(q['station']),panel=k,globalPanel=gid,mat=m,x0=x,y0=y,oldSmall=old[0],oldLarge=old[1],oldTiny=old[2])
 if edge:
    uncertain.append(dict(**common,reason='crossing' if signCross else 'grazing',geom6=dots[0],geom12=dots[2],geom24=dots[4]))
    continue
 new=None
 if i<2:
    assert m==63 and front==(ux>0)and abs(ux)>.99 and vy>.99
    p=parent[str(i),str(j)]
    assert p['surface']==face
    slot=[(0,32),(32,0),(0,0)].index((x,y))
    new=(680+slot,660+slot*4,933)if front else (712+slot,640+slot*4,951)
    tag='Myogi'
 elif i in (14,15) and m in (40,19):
    assert front==(ux>0)and abs(ux)>.98 and vy>.98
    if q['old']!=face or front and int(q['oldFlipX'])==1:
        new=((713,660,951)if front else (712,656,951)) if m==40 else ((923,640,938)if front else (924,644,951))
        tag='route71'if m==40 else 'speed40'
 elif i in(14,15) and m==52 and front and int(q['oldFlipX']) and ux>.5 and vy>.5:
    new=(776,652,938);tag='rotated_warning'
 elif i in (4,5)and m==88 and (x,y)==(192,0) and int(q['x1'])==208 and front and ux>.7 and vy>.7 and (q['old']!='front' or int(q['oldFlipX'])):
    new=(775,732,951);tag='route23'
 elif i in (4,5)and m==88 and (x,y)==(160,0) and int(q['x1'])==192 and front and ux<-.9 and vy>.9 and not int(q['oldFlipX']):
    new=(925,0,951);tag='chevron'
 if new:
    assert any(int(t['route'])//2==i//2 and t['material']==q['material'] and t['x0']==q['x0'] and t['y0']==q['y0']and
               t['x1']==q['x1'] and t['y1']==q['y1'] and tuple(map(int,[t['small'],t['large'],t['tiny']]))==new and t['old']==face for t in R)
    flags='flip'if tag=='chevron'else 'face'if q['old']!=face else 'flip' if front and int(q['oldFlipX']) else 'aspect' if new!=old else 'same'
    target=extra if tag=='chevron'else decided
    target.append(dict(**common,small=new[0],large=new[1],tiny=new[2],top=q['top'],bottom=q['bottom'],span=q['span'],action=flags,tag=tag,newFace=face,geom6=dots[0],geom12=dots[2],geom24=dots[4],ux=ux,vy=vy))
assert len(extra)==1 and extra[0]['globalPanel']==609
save('extra6.csv',extra)
save('apply6.csv',[r for r in decided if r['action']!='same'])
save('myogi6.csv',[r for r in decided if r['tag']=='Myogi'])
save('grazing6.csv',uncertain)
print(collections.Counter((r['tag'],r['action'])for r in decided))
print('uncertain',len(uncertain),collections.Counter(q['reason']for q in uncertain))
