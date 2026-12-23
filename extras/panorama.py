"""512 x 80 continuous sunset panorama for a downhill circuit.
One camera period contains two populated valleys separated by a pine spur.
All coordinates and colours are specified in pixels in the native GBA view.
"""
from random import Random
from math import sin, pi, cos
from PIL import Image

W,H = 512,80
def panorama():
    rand=Random(0xAE86D)
    img=Image.new('RGB',(W,H))
    buf=img.load()
    def pal(seq):
        return [tuple(round(round(int(h[k:k+2],16)*31/255)*255/31)
                      for k in (0,2,4)) for h in seq.split()]
    sky=pal('242447 2c2a5d 393473 4b3a82 65418b 804a93 9c4e91 b9548a d85d80 ee7078 f78574 ff9c73 ffb66d ffc773 ffd37b ffe690')
    gold=pal('ff9155 ffb24a ffd45a ffe887 fff7ac fffed6')
    def px(x,y,c):
        if 0<=y<H:buf[x%W,y]=c
    def bar(x,y,count,c):
        for i in range(count):px(x+i,y,c)
    def col(x,y,last,c):
        for i in range(max(y,0), min(last+1,H)):buf[x%W,i]=c
    def distance(x):return abs((x-158+W//2)%W-W//2)
    # Thin, regular one-pixel transitions between the twilight bands.
    for x in range(W):
        warm=cos(2*pi*(x-158)/W)
        for y in range(51):
            g= y*.267 + .65 + (warm+1)*y*.041 + max(0,1-distance(x)/85)*1.0
            t=((x&1)*2+(y&1))*.12+.25
            px(x,y,sky[min(15,int(g+t*.4))])
    for i in range(42):
        x=rand.randrange(W)
        if distance(x)>78:px(x,rand.randrange(1,19),sky[rand.choice((4,6,7))])
    px(367,14,gold[4]); px(366,14,sky[6]);px(367,13,sky[5]);px(367,15,sky[6]);px(368,14,sky[6])

    def cloud(x,y,size,thick,curtain,glint):
        # A tapering silhouette over warm pencil-thin streaks.
        a=rand.uniform(.0,4)
        for i in range(size):
            f=i/float(size)
            e=sin(pi*f)**.625
            h=max(0,round(thick*e*(.65+.14*sin(i*.32+a)+.18*cos(i*.14)+rand.uniform(-.07,.07))))
            base=y+round(.5*sin(i*.07+a)+.4*cos(i*.15+a))
            if h>0:col(x+i,base-h+1,base,sky[curtain])
            if (h>0 and sin(i*.16+a)>.12) or (h==0 and i%9<6):
                px(x+i,base+1,sky[glint])
        bar(x+rand.randint(-8,3),y+2,max(3,size//5),sky[glint])
        bar(x+size+rand.randint(-6,1),y+1,rand.randint(3,10),sky[glint])
    for a in [
            (-42,15,117,9,2,5),(43,17,58,4,4,7),(97,13,26,3,5,7),
            (177,17,69,6,5,8),(221,14,82,8,3,6),(310,11,57,6,2,5),
            (379,12,104,8,2,4),(-17,21,59,4,4,7),(55,24,81,5,6,10),
            (132,22,19,2,7,11),(184,24,92,6,6,10),(164,27,31,3,8,11),
            (256,20,88,5,4,7),(355,22,38,3,5,7),(403,25,56,5,4,7),
            (481,22,63,5,4,7),(27,28,67,4,6,10),(88,29,33,2,8,11),
            (204,29,41,4,7,11),(227,31,69,4,7,10),(377,28,31,3,6,9),
            (428,29,57,6,5,9)]:
        cloud(*a)
    for _ in range(32):
        x=rand.randrange(W)
        y=rand.randrange(24,36)
        if distance(x)<16:continue
        bar(x,y,rand.randint(3,12),sky[10+(distance(x)<118)+(distance(x)<78)+(y>31)])
    # Compact gold disc against a peach halo, one wisp in front.
    for dy in range(-9,10):
        for dx in range(-18,19):
            r=dx*dx+dy*dy
            halo=.29*dx*dx+dy*dy
            x,y=158+dx,35+dy
            if halo<100 and (x+y)%2==0:px(x,y,sky[13])
            if halo<59:px(x,y,gold[2])
            if r<49:px(x,y,gold[3])
            if r<=29:px(x,y,gold[4])
            if r<21:px(x,y,gold[5])
    for args in [(135,31,20,gold[2]),(140,32,11,gold[1]),(162,35,13,gold[2]),(166,36,16,gold[1]),(146,38,11,gold[3])]:
        bar(*args)

    # Distant hills. Each contour loops horizontally; vary lighting as the
    # ridges move away from the low sun.
    far=pal('ca6578 e77d70 9c5278 b95c73 875080 99527b')
    mid=pal('9e4a6b b6556c 73406e 874575 593b70 704175')
    near=pal('613967 754069 483265 593665 3c305f 473369')
    spur=pal('372c55 4a325d 302a51 3b305b 28274c 333055')
    pine=pal('292347 362853 201f3f 33294e 171b36 262343')
    night=pal('171931 1f1f39 10152c 262446')
    def lit(x,p):
        i=0 if distance(x)<72 else 2 if distance(x)<164 else 4
        return p[i],p[i+1]
    def path(keys):
        result=[0]*W
        for (x,y),(u,v) in zip(keys,keys[1:]):
            for k in range(x,u):result[k%W]=round(y+(v-y)*(k-x)/(u-x))
        return result
    def crest(keys,p,ragged,facet):
        base=path(keys)
        for x,y in enumerate(base):
            if rand.random()<ragged:y+=rand.choice([-1,1])
            main,tip=lit(x,p)
            col(x,y,H-1,main)
            # Facets on the sunward side, a two-tone broken-light pattern.
            d=1 if (158-x)%W<256 else -1
            s=(base[(x+6*d)%W]-base[(x-3*d)%W])
            if s>=1 or rand.random()<.11:
                k=rand.randint(0,1)
                col(x,y+k,y+k+min(facet,max(0,round(s*.54+rand.uniform(-1,1)))),tip)
        return base
    crest([(0,30),(19,31),(28,26),(41,33),(53,31),(61,32),(72,25),(79,27),
           (85,32),(99,29),(113,35),(125,31),(136,37),(142,36),(155,39),
           (164,40),(177,37),(188,32),(196,33),(208,29),(214,31),(233,25),
           (253,31),(267,30),(278,27),(289,28),(300,21),(316,25),(327,24),
           (348,32),(366,27),(377,33),(386,32),(400,36),(410,33),(425,38),
           (442,30),(451,31),(463,27),(475,29),(481,33),(496,31),(503,29),(512,30)],far,.1,3)
    crest([(0,31),(14,37),(28,32),(39,35),(54,38),(69,32),(82,36),(98,34),
           (119,39),(128,37),(146,42),(155,41),(162,42),(177,38),(185,37),
           (194,33),(203,35),(212,34),(226,28),(244,34),(257,31),(270,34),
           (283,32),(300,27),(315,28),(321,25),(347,34),(373,32),(389,37),
           (401,39),(417,37),(428,41),(448,34),(462,33),(481,36),(501,32),(512,31)],mid,.13,3)
    townbase=crest([(0,28),(34,36),(56,32),(74,37),(88,35),(111,42),(119,41),
           (125,44),(141,42),(151,46),(164,45),(175,46),(186,42),(199,39),
           (210,34),(222,36),(239,31),(249,34),(267,29),(287,31),(305,27),
           (324,34),(344,35),(356,32),(367,37),(377,36),(398,43),(410,40),
           (426,43),(436,39),(447,41),(463,37),(474,38),(490,33),(512,28)],near,.21,4)
    # Streets and apartment windows along the valley floor.
    town=pal('422b4b 513155 67385e 7a4363 905569 443658 372d53 8e516f 633960')
    lamps=pal('ff965a ffcb74 ffefac f87854 c57973 ab6b72 8e94c1')
    for x0,x1 in [(84,229),(341,472)]:
        for trace in range(4):
            for x in range(x0,x1):
                y=max(43,townbase[x]+rand.choice([0,0,1,2,3]))+trace*3
                if rand.random()<.55:continue
                w=rand.choice([1,2,2,3,4])
                thick=rand.randrange(2,6)
                c=rand.choice(town[0:5] if x<270 else town[5:9])
                for k in range(w):col(x+k,y+1,y+thick,c)
                if rand.random()<.63:px(x,y+2,rand.choice(lamps))
                if w>=3 and rand.random()<.45:px(x+2,y+2,rand.choice(lamps[3:]))
        for x in range(x0,x1,2):
            y=round(53+sin(.13*x))
            if rand.random()<.85:px(x,y,rand.choice(lamps[:5]))
    for x,y,w in [(144,44,3),(151,45,2),(174,42,3),(392,40,3),(396,42,2),(405,41,4),(427,42,2)]:
        for i in range(w):col(x+i,y,50,town[6])
        for k in range(y+1,50,2):
            px(x,k,rand.choice(lamps))
            if w>2:px(x+2,k,rand.choice(lamps[3:]))
    for x in (133,177,390,426):
        for i in range(3):px(x,44+i*3,lamps[1])
    # Blue-violet spurs, then a fringe of pointed evergreens.
    slope=crest([(0,32),(14,35),(28,32),(45,34),(60,38),(67,36),(77,40),
            (94,43),(110,49),(125,52),(137,55),(153,59),(168,58),(183,55),
            (197,49),(210,47),(224,40),(246,35),(266,34),(279,30),(296,29),
            (307,34),(321,31),(341,37),(351,42),(373,47),(388,52),(399,54),
            (407,58),(419,56),(430,53),(449,46),(466,41),(475,42),(492,35),(512,32)],spur,.23,3)
    for i,y in enumerate(slope):
        bottom=y+rand.randrange(4,8)
        top=bottom-rand.randint(2,7)
        c,rim=lit(i,pine)
        col(i,top+1,H-1,c)
        if rand.random()<.38:px(i,top,rim)
    def fir(x,y,h,c,rim):
        top=y-h
        col(x,top,y,c)
        sign=1 if (158-x)%W<256 else -1
        for k in range(2,h):
            spread=max(0,int(k*.20+(1.6 if k%4==0 else 0)-.5))
            left=spread+rand.choice([0,0,0,1])
            right=spread+rand.choice([0,0,1])
            bar(x-left,top+k,left+right+1,c)
            if k%4==0 and k>=4:
                px(x-left,top+k+1,c);px(x+right,top+k+1,c)
                if rand.randrange(4)>0:px(x+(right if sign==1 else -left),top+k,rim)
    for i in range(0,W,3):
        lo=slope[i]+rand.randrange(4,10)
        ht=rand.randint(4,8)
        c,rim=lit(i,pine)
        fir(i,lo,ht,c,rim)
    for i in range(W):
        base=slope[i]+11+rand.randrange(-1,2)
        col(i,base,H-1,night[0])
        if i%3==0:fir(i,base+1,rand.randrange(3,9),night[0],night[3])
    for x,h in [(-3,27),(4,21),(12,29),(19,22),(26,13),(36,22),(39,14),
                (49,15),(52,11),(68,12),(73,9),(83,10),(95,6),(111,6),
                (201,6),(213,8),(222,11),(228,9),(235,13),(243,17),(252,12),
                (260,21),(264,12),(272,20),(281,25),(289,23),(303,29),
                (314,24),(318,17),(326,26),(332,18),(345,15),(356,10),
                (364,8),(374,6),(442,7),(455,9),(462,8),(466,14),(474,10),
                (483,11),(488,17),(496,21),(502,13)]:
        fir(x,60,h,night[2],night[1])
    for x in range(W):
        col(x,round(65+4*sin(x*.067))+rand.randint(-1,1),H-1,night[2])
    return img
