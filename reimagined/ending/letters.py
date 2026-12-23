import numpy as np
from story.ending import glyphs
from .recognize import staff_lines


def render(src,old,pal,photos):
    font=glyphs()
    img=np.zeros_like(old)
    # Preserve original trademarks, including their transparent margins.
    for y0,y1 in ((1292,1323),(1417,1452)):
        img[y0:y1]=old[y0:y1]
    file=np.fromfile(src/'staff.bgra','u1').reshape(4674,640,4)[:,:,:3]
    mask=(file>45).any(2)
    lines=np.flatnonzero(np.diff(np.r_[False,mask.any(1),False])).reshape(-1,2)
    sources=[(u,v) for u,v in lines if not(3880<=u<3965 or 4250<=u<4350)]
    words=staff_lines(file, sources)
    assert len(sources)==len(words),(len(sources),len(words))
    # Only recycle a slot unused by all original photos and logos.
    title=min(set(range(32,256))-set(photos.ravel())-set(img.ravel()))
    pal[title]=31|(12<<5)|(10<<10)
    positions=[]
    def put(text,y,x,ink,limit):
        w=sum(font[c][0]+1 for c in text)-1
        if x is None:x=(176-w)//2
        assert 0<=x and x+w<=limit and y>=0 and y+7<=1558,(text,x,w,y)
        assert not img[y:y+7].any(),(text,y)
        positions.append((y,x,w,text))
        for c in text:
            width,*bits=font[c]
            assert len(bits)==7 and max(bits)<1<<width
            for r,b in enumerate(bits):
                for i in range(width):
                    if b&(1<<(width-1-i)):img[y+r,x+i]=ink
            x+=width+1
    last=-9
    for (u,v),(y,kind,text) in zip(sources,words):
        assert abs(y-u)<6,(u,y,text)
        left=int(np.where(mask[u:v])[1].min())
        red=int(file[u:v,:,0].max())<64
        x=7 if left<90 else 12 if left<104 else 16
        base=max(last+8,int((u+1)//3)-1)
        if u>4600:
            if u<4636:
                a,b=text.split(' All ')
                put(a,1457,None,31,176)
                put('All '+b,1466,None,31,176)
            else:put(text,1475,None,31,176)
        elif u>3800:
            put(text,base,None,title,176)
        else:
            put(text,base,x,title if red else 31,134)
        last=base
    # End the scroll with the GBA acknowledgments, after the original notices.
    for y,role,label in [(1490,"Special Thanks to","Team MUPUNG"),
                         (1514,"Very Special Thanks to","Camilla, Marie Stella"),
                         (1538,"GBA Port by","Bangoo")]:
        put(role,y,None,title,176)
        put(label,y+10,None,31,176)
    # One dark pixel at lower right separates letters from the moving road.
    for z in (img[:1200],img[1453:]):
        edge=(z[:-1,:-1]>0)&(z[1:,1:]==0)
        z[1:,1:][edge]=1
    print(len(words),'staff lines,',len(positions),'display rows, heading RGB555',hex(int(pal[title])))
    return img
