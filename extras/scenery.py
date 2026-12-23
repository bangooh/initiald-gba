"""Roadside sprite tiles for a mountain pass at dusk. All pivots are bottom center."""
from random import Random
from PIL import Image, ImageDraw

# GBA-friendly shared palette. Index zero is reserved for transparency.
_HEX = '''
000000 0c0e23 16152e 222042 302b54 474067 654871 945376
d27677 fca473 ffce87 fff0b0 fffae8 e3e2df b6bfd3 8e9db9
677994 46546d 35445f 25314d 14233b 173047 214055 315564
4e6a72 74857c fff492 ffd24a ffa927 f1762b bc4a33 782638
41172d 6b1c35 9c2634 d53536 f55237 ff7351 ffa54d e57955
b94847 8e3849 622b43 412439 302033 4e3240 755043 98634c
1a3766 1c5092 2077bf 47a7db 94e9ff 473a64 31375c 304867
'''.split()
def _component(v):
    n=round(31*v/255)
    return (n<<3)|(n>>2)
_PALETTE=[_component(c) for item in _HEX for c in bytes.fromhex(item)]
_PALETTE += [0]*(768-len(_PALETTE))

def canvas(w,h):
    im=Image.new('P',(w,h),0)
    im.putpalette(_PALETTE)
    im.info['transparency']=0
    return im, ImageDraw.Draw(im)

def _fir(d,x,y,base,width,seed,far=False):
    """Build each fir from drooping boughs, with a strip of warm light to the west."""
    rng=Random(seed)
    height=base-y
    bark=1 if not far else 3
    shade,mid,edge,lit,glint=(3,54,5,6,7) if far else (1,20,21,23,8)
    d.rectangle((x-1,y+4,x+1,base),bark)
    d.line((x-1,y+5,x-1,base-1),45 if not far else 5)
    d.line((x-3,base,x+3,base),bark)
    d.line((x-2,base-1,x+1,base-1),bark)
    d.line((x,y,x,y+7),mid)
    # An irregular deep center stops pinholes from opening at lower scales.
    d.polygon([(x,y+2),(x+width*2//3,base-11),(x+2,base-7),
               (x-width*2//3,base-10)],shade)
    count=max(5,height//5)
    for level in range(count):
        t=level/max(1,count-1)
        h=y+4+round((height-14)*t)
        for side in (-1,1):
            w=max(2,int(width*(.17+.83*t**.78)*rng.uniform(.80,1.06)))
            top=h-4-rng.randrange(2)
            fall=rng.randrange(2,5)
            tip=x+side*w
            d.polygon([(x,top),(tip-side,h+fall-2),(tip+side,h+fall),
                       (x+side*w//2,h+2),(x,h+4)],shade)
            d.polygon([(x,top),(tip-side,h+fall-1),(x+side*w//3,h+1),(x,h+2)],mid)
            # Separate masses of needles and little shadow notches.
            for j in range(1,w+1,2):
                px=x+j*side
                py=top+1+(4+fall)*j//w
                drop=rng.randrange(2,5)
                d.line((px,py,px+side,py+drop-1),shade)
                tone=edge if side<0 or rng.randrange(4)==0 else mid
                d.line((px-side,py-1,px,py+1),tone)
                if side<0 and j>=w//3:
                    d.line((px,py-1,px-2,py),lit if rng.randrange(3) else 5)
            if side<0:
                d.line((tip,h+fall-1,tip+1,h+fall-2),glint if level%3==0 else 6)
                if level%4==1:
                    d.line((tip+2,h+fall-3,tip+4,h+fall-4),7)
            if level%3==0:
                d.line((x,h,x+side*max(1,w//3),h+2),shade)
    d.point((x,y),8)
    d.point((x-1,y+2),7)

def forest():
    im,d=canvas(64,64)
    for i,(x,y) in enumerate(((4,17),(16,10),(27,5),(36,12),(52,8),(62,16))):
        _fir(d,x,y,58,10,38+i,True)
    d.polygon([(0,54),(15,50),(45,48),(63,53),(63,60),(0,60)],2)
    for i,(x,y,b,w) in enumerate(((6,11,61,11),(34,16,61,11),(59,12,60,9),
                                   (20,1,63,16),(46,4,63,14))):
        _fir(d,x,y,b,w,94+i)
    rng=Random(51)
    for x in range(0,64,2):
        y=rng.randrange(57,62)
        d.line((x,62,x+1,y),1)
        d.point((x+1,y),22)
    return im

def fir():
    im,d=canvas(32,64)
    _fir(d,16,1,63,15,50)
    return im

def lamp():
    im,d=canvas(32,64)
    # Slip base with retaining bands and hazard tape.
    d.rectangle((14,10,17,62),1)
    d.line((15,10,15,60),15)
    d.line((16,10,16,60),17)
    d.rectangle((13,49,18,63),1)
    d.rectangle((14,49,17,61),18)
    d.line((14,49,14,61),16)
    for y in (52,57):
        d.polygon([(14,y),(17,y-2),(17,y),(14,y+2)],28)
    d.rectangle((12,62,19,63),2)
    d.rectangle((14,28,17,29),18)
    d.line((15,28,16,28),13)
    # Curved cantilever and shallow amber luminaire.
    d.polygon([(14,12),(14,8),(18,4),(24,4),(24,6),(20,6),(17,10),(17,12)],1)
    d.line([(15,11),(15,8),(18,5),(23,5)],15)
    d.line([(17,13),(23,7)],17)
    d.polygon([(21,5),(23,3),(28,3),(31,5),(31,7),(20,7)],2)
    d.line((23,4,28,4),16)
    d.line((21,6,30,6),29)
    d.rectangle((21,7,30,9),10)
    d.rectangle((22,7,29,8),12)
    d.line((23,10,28,10),28)
    for x,y in ((19,8),(22,11),(30,10),(26,12),(31,8)):
        d.point((x,y),10)
    return im

def _post(d,x,top,bottom):
    d.rectangle((x-2,top,x+1,bottom),2)
    d.rectangle((x-1,top,x,bottom-1),16)
    d.line((x-1,top+3,x-1,bottom-2),14)
    d.rectangle((x-3,bottom-1,x+2,bottom),3)

def chevron():
    im,d=canvas(32,32)
    for x in (7,25):_post(d,x,19,31)
    d.rounded_rectangle((0,2,31,24),radius=2,fill=1)
    d.rectangle((1,3,30,22),28)
    d.rectangle((2,4,29,21),27)
    d.line((2,4,29,4),10)
    d.line((2,5,2,20),10)
    d.polygon([(6,5),(16,5),(26,13),(16,21),(6,21),(16,13)],1)
    for x in (3,28):
        for y in (6,19):d.point((x,y),30)
    return im

def reflector():
    im,d=canvas(16,32)
    d.rectangle((2,30,13,31),2)
    d.rounded_rectangle((4,3,11,30),radius=2,fill=1)
    d.rectangle((5,5,10,29),15)
    d.rectangle((5,4,8,28),13)
    d.line((5,6,5,27),12)
    d.rectangle((4,9,11,16),18)
    d.rectangle((4,4,11,11),2)
    d.ellipse((3,2,12,11),1)
    d.ellipse((4,3,11,10),29)
    d.ellipse((5,4,10,9),28)
    d.rectangle((5,4,9,6),27)
    d.rectangle((6,4,8,5),11)
    d.line((5,27,10,27),17)
    return im

def limit():
    im,d=canvas(32,32)
    _post(d,16,20,31)
    d.ellipse((3,0,28,25),2)
    d.ellipse((4,1,27,24),34)
    d.ellipse((4,1,26,23),36)
    d.arc((5,2,26,23),175,281,37,width=1)
    d.ellipse((7,4,24,21),12)
    # Two-pixel strokes survive both sampling phases at half scale.
    d.rectangle((9,8,10,13),48)
    d.rectangle((9,12,14,13),48)
    d.rectangle((13,8,14,17),48)
    d.rounded_rectangle((17,8,22,17),radius=1,fill=48)
    d.rectangle((19,10,20,15),12)
    return im

def finish():
    im,d=canvas(32,32)
    # Lean the staff left, keeping the foot aligned to the roadside.
    for y in range(1,31):
        x=2+y*3//8
        d.line((x-1,y,x+2,y),2)
        d.point((x,y),14)
        d.point((x+1,y),16)
    d.rectangle((12,30,19,31),2)
    d.rectangle((0,0,4,2),27)
    waves=(0,0,-1,-1,-1,-1,-1,-1,0,0,0,0,0,0,0,-1,-1,-1,-1,-1,0)
    for y in range(2,21):
        for u,wave in enumerate(waves):
            x=5+u+min(y*3//8,6)
            v=y-wave-4
            if not -1<=v<=16: continue
            fill=1 if (u//5+v//4)%2 else (14 if 8<=u<=12 else 12)
            if v in (-1,16) or u==20:fill=1
            d.point((x,y),fill)
    return im

def vending():
    im,d=canvas(32,32)
    _post(d,9,16,31)
    d.rounded_rectangle((0,0,17,17),2,fill=1)
    d.rectangle((1,1,16,16),12)
    d.rectangle((2,2,15,15),49)
    d.rectangle((3,3,14,14),50)
    d.rectangle((6,4,8,13),12)
    d.rounded_rectangle((7,4,12,10),2,fill=12)
    d.rectangle((9,6,10,8),49)
    d.rectangle((14,10,31,31),1)
    d.rectangle((15,11,28,29),35)
    d.rectangle((29,11,30,29),33)
    d.line((15,11,28,11),37)
    d.rectangle((16,13,27,20),31)
    for y in (14,17):
        d.rectangle((17,y,26,y+1),12)
        for j,c in enumerate((50,36,28,51,36)):
            d.point((17+j*2,y+1),c)
        d.line((17,y+2,26,y+2),15)
    d.rectangle((24,21,27,23),2)
    d.line((25,22,26,22),11)
    d.rectangle((17,25,26,28),33)
    d.rectangle((18,26,25,27),2)
    d.line((16,30,17,30),17)
    d.line((26,30,27,30),17)
    return im

def maple():
    im,d=canvas(64,64)
    rng=Random(180)
    d.polygon([(25,63),(30,58),(31,46),(19,31),(31,40),(33,28),(36,42),
               (50,29),(37,47),(35,58),(40,63)],1)
    d.line([(27,62),(32,56),(32,45),(22,32)],45,width=2)
    d.line([(30,59),(33,53),(33,47)],46)
    d.line([(34,47),(43,37)],43,width=2)
    d.line((22,63,42,63),1)
    for x,y,r in ((12,33,11),(27,32,14),(49,31,13),(34,25,14),(20,21,13),
                   (46,16,12),(30,13,12),(12,28,8),(37,29,10),(22,37,8)):
        d.ellipse((x-r,y-r+2,x+r,y+r),43)
        for j in range(99):
            dx,dy=rng.randint(-r,r),rng.randint(-r,r)
            if dx*dx+dy*dy>r*r: continue
            n=dx+2*dy
            col=43 if n>r else 42 if n>0 else 41 if n>-r else 40
            if n<-r*1.4:col=39
            if n<-r*1.85:col=37
            xx,yy=x+dx,y+dy
            w=rng.randint(1,3)
            d.rectangle((xx-1,yy,xx+w,yy+2),col)
            d.line((xx,yy-1,xx+w-1,yy-1),col)
            if j%4==0 and n<0:
                d.line((xx-1,yy-1,xx+1,yy-1),38 if n<-r else 36)
    for j in range(360):
        x,y=rng.randrange(1,62),rng.randrange(2,44)
        if im.getpixel((x,y)) in (39,40,41,42,43):
            d.line((x,y,x+1,y),rng.choice((17,18,19,22,23,24,25,43)))
    for j in range(26):
        x=rng.randrange(5,57)
        y=rng.randrange(43,63)
        d.line((x,y,x+1,y),rng.choice((31,39,40,42)))
    return im

def cutting():
    im,d=canvas(32,32)
    rng=Random(1643)
    for y in range(32):
        start=max(0,23-y-3+rng.randrange(4))
        d.line((start,y,31,y),19)
        for x in range(start,32):
            n=(x+2*y+int(3*((x//7)%2)))%11
            k=(x-y)%7
            v=20 if n<2 or k==0 else 18 if n>6 else 17
            if y>26 or rng.randrange(9)==0:v=rng.choice([22,23,24,21])
            if n==3 and k>2 and rng.randrange(3)==1:v=16
            d.point((x,y),v)
    return im

def sprites():
    """Indexed sprite bank in renderer order. The same palette applies to every tile."""
    return [f() for f in (forest,fir,lamp,chevron,reflector,limit,finish,vending,maple)]
