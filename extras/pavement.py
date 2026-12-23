"""One-charblock affine road. Positive texture X is driver's right.
The second half repeats the first, except the painted finish and rumble strips.
"""
from random import Random
from math import sin, pi
from struct import pack
import numpy as np

# Material ramps in groups of eight. Ground is cooler than the last rays on the steel.
_COLORS = """
000000 242b42 2b3249 333c53 39415a 414960 485068 50586f
595f78 636a7c 343850 3a4157 404a63 4a4e66 535970 586174
6a6c7d 828394 9ca1b1 b8bbc4 d4d5d6 eee7da fff4df fffdec
7e594f a66946 d57b36 ee8e35 ffab3f ffb747 ffd568 fff79d
16182a 212439 2a3249 3d435b 515971 606a82 788298 8d94ae
a8acbc babecd d1d5de e8d8ce f9eddf b79492 8e737b 5f525e
0e1326 131a30 162138 192740 1d2e43 223443 293e4c 324a54
3b5056 47585e 605861 524550 3b3443 292538 232138 1d1d32
551f35 893041 ac3440 d33938 f4513a ff7647 ff9846 ffc15d
151826 232636 2b323f 393947 4f4c5c 625866 776774 947980
394961 41415a 414a5a 414968 494a62 495263 4a526b 525a73
6e3f3a 79443f 844844 8f5245 985c4f 995e53 8e5950 a3634c
""".split()

def pavement():
    # Reuse whole 8x8 motifs. Avoid per-texel changes to recurring patterns:
    # an affine BG has a hard 256 tile limit and no horizontal flip bit.
    rnd=Random(0x8686)
    def tile(val):
        return np.full((8,8),val,'B')
    def speck(t,count,tones):
        for _ in range(count):
            x,y=rnd.randrange(8),rnd.randrange(8)
            t[y,x]=rnd.choice(tones)
        return t
    tiles={}
    def index(t):
        key=t.tobytes()
        if key not in tiles:
            tiles[key]=len(tiles)
        return tiles[key]
    def pair(t):
        return (index(t[:,::-1]),index(t))
    def put(y,x,ids):
        field[y,63-x],field[y,64+x]=ids

    field=np.empty((128,128),'B')
    # Forest floor. Smaller clusters at the verge catch the light.
    woods=[]
    for k in range(20):
        t=tile(50 if k<8 else 51)
        for b in range(4):
            x,y=rnd.randrange(7),rnd.randrange(7)
            t[y:y+2,x:x+rnd.randint(1,4)]=rnd.choice((49,50,52,52,53,61))
        woods.append(index(speck(t,7,(49,51,52,53,54,60,62))))
    fringe=[]
    for k in range(7):
        t=tile(52)
        for v in range(8):
            t[v,:rnd.randint(1,3)]=49
            t[v,5+rnd.randrange(3):]=51
        for n in range(6):
            x,y=rnd.randrange(2,7),rnd.randrange(7)
            t[y,x:x+2]=rnd.choice([53,54,55,56,57,59])
            t[y+1,x]=50
        fringe.append(pair(t))
    for y in range(64):
        for x in range(128):
            field[y,x]=rnd.choice(woods)
        put(y,8,(rnd.choice(fringe)[0],rnd.choice(fringe)[1]))
    # The repaired surface changes over a few metres. Vary the two lanes
    # independently and stagger the boundary to avoid rapid bright bands.
    # Small aggregate, fresh patches and the middle of each tire path use
    # deliberately close values so distant scanlines stay stable in motion.
    asphalt=[]
    ramps=[(4,3,81,80),(81,4,5,82),(5,4,6,80),(84,82,6,5),(6,84,7,85)]
    for base,dark,light,muted in ramps:
        choices=[]
        for j in range(6):
            t=tile(base)
            x=rnd.randrange(1,6)
            y=rnd.randrange(1,7)
            if j<4:
                t[y-1:y+2,x-1:x+2]=muted
                t[y,x-1:x+3]=light if j==1 else muted
            if j==4:t[y-1:y+1,x-1:x+3]=dark
            speck(t,rnd.randrange(7,15),(dark,dark,light,light,muted))
            choices.append(index(t))
        asphalt.append(choices)
    def tone(y,x):
        # One continuous 51.2 m loop, including at the map boundary.
        v=2*pi*y/64
        blend=.96*sin(4*v+x*.31)+.89*sin(7*v-x*.13)+.41*sin(9*v+x)
        return min(4,max(0,round(2+blend)))
    for y in range(64):
        for x in range(59,69):
            field[y,x]=rnd.choice(asphalt[tone(y,x-64)])

    # Tire scuffs. The tracks are two tiles apart so their curved edges
    # reuse the same tile patterns. Fade their ends into the road surface.
    for start,shift,sign in ((0,-28,1),(16,14,1),(32,-16,-1),(48,26,-1)):
        pixels=np.full((96,96),5,'B')
        for row in range(96):
            u=row/95.
            offset=round(9*sin(pi*u))
            for wheel in (-8,8):
                x=48+shift+sign*offset+wheel
                pixels[row,x-1:x+2]=4
                if .14<u<.83:pixels[row,x]=3
                if row%19 in (4,5):pixels[row,x-1]=5
        for m in range(12):
            for n in (1,2,3,4,7,8,9,10):
                t=pixels[8*m:8*m+8,8*n:8*n+8]
                if (t!=5).any():
                    # Faint tire film next to the rubber, no white outlines.
                    shade=tone(start+m,n-6)
                    t[t==5]=80 if shade<2 else ramps[min(3,shade)][0]
                    for j in (0,2,5,6):
                        k=(j*3+m)%8
                        if t[j,k] in (5,80,84):t[j,k]=4 if j%2 else 82
                    field[start+m,58+n]=index(t)
    # Tar-filled, offset joints, with a narrow weathered edge. Mismatched
    # patch lengths on either side of the centreline prevent a flashing bar.
    seams=[]
    for a,b in [(4,4),(4,5),(5,4),(4,3),(3,4),(4,4)]:
        t=speck(tile(5),12,(4,6,80,81,84))
        for x in range(8):
            y=a if x<rnd.randrange(2,7) else b
            t[:y-1,x]=80
            t[y-1:y+2,x]=[4,3,81]
            if rnd.randrange(3):t[y+2,x]=84
        seams.append(index(t))
    for row,first,last in [(3,65,69),(13,59,63),(26,59,62),(30,65,69),
                           (37,66,69),(46,59,63),(58,60,63),(62,65,68)]:
        field[row,first:last]=[seams[(i+row)%6] for i in range(last-first)]
    # Low white ceramic studs, inboard of each edge stripe. A single pair
    # crossing the frame every 6.4 m gives a distance cue through a slide.
    studs=tile(5)
    studs[1:7,3:7]=[2,2,2,3]
    studs[1,3:6]=17
    studs[2:6,3:6]=[20,21,19]
    studs[5,3:6]=[21,22,21]
    stud_pair=pair(studs)
    for y in range(2,64,8):
        put(y,4,stud_pair)

    center,edge,rail,gutter=[],[],[],[]
    for j in range(8):
        # Distance from centerline increases with x in every motif.
        t=speck(tile(5),6,(4,6,11,12,13))
        t[:,0]=29
        t[:,1]=27
        if j<5:
            t[(3*j)%8,1]=26
            t[(3*j+2)%8,0]=28
        if j==7:
            t[1:7,:3]=[26,25,3]
            t[2:6,:3]=[29,28,26]
            t[4:6,:2]=[31,30]
            t[6,0]=27
        center.append(pair(t))
        t=speck(tile(5),8,(4,6,6,7,11,13))
        t[:,2:5]=21
        t[:,4]=19
        t[:,5:7]=4
        t[:,7]=3
        if j<6:t[j,2]=18
        if j%3==0:t[6,4]=16
        t[(j+3)%8,6]=6
        if j==7:
            t[1:7,5:7]=2
            t[2:6,5:7]=[26,28]
            t[4:6,5:7]=[30,31]
        edge.append(pair(t))
        # Concrete slot with periodic drainage grates and small joints.
        t=tile(34)
        t[:,:]=[37,36,34,33,35,36,34,33]
        t[j,0]=36
        t[(j*3+4)%8,4]=34
        if j==1:t[0,:6]=34
        if j==3:
            t[:,1:6]=35
            t[1::2,1:6]=32
            t[:,3]=34
            t[:,5]=36
        gutter.append(pair(t))
        # Upper and lower lips, stamped steel facets, drop shadow.
        t=tile(49)
        t[:,:]=[36,41,39,37,40,34,48,49]
        t[(j+3)%8,6]=49
        if j==1:t[0:2,:6]=[35,39,38,36,39,33]
        if j==2:
            t[2:6,:6]=[34,37,36,36,39,33]
            t[3:5,1:4]=40
            t[4,2]=43
        if j==3:
            t[:,:6]=[33,34,35,36,35,33]
            t[1:7,:6]=[66,68,69,70,68,66]
            t[2:6,1:5]=[70,30,31,70]
            t[4:6,2:4]=22
        rail.append(pair(t))

    for y in range(64):
        segment=y%8
        put(y,0,center[7 if not segment else rnd.randrange(7)])
        put(y,5,edge[7 if segment==4 else rnd.randrange(7)])
        put(y,6,gutter[3 if segment==3 else 1 if segment in (0,4) else rnd.choice((0,2,4,5,6,7))])
        put(y,7,rail[3 if segment==4 else 2 if segment==0 else 1 if segment==1 else rnd.choice((0,4,5,6,7))])
    field[64:]=field[:64]

    # Red/white concrete strips around the finish.
    for y in range(80,114):
        t=tile(33)
        t[:,:]=([66,68,68,67,66,65,34,33] if y%4<2 else [19,21,21,20,18,16,34,33])
        if y%2==0:t[0,:6]=[65]*6 if y%4<2 else [17]*6
        put(y,6,pair(t))
    for y in (96,97):
        for x in range(58,70):
            t=tile(72 if (x+y)%2 else 22)
            if y==96:t[0,:]=20
            else:t[7,:]=20
            field[y,x]=index(t)
    # Two-tyre-width, weathered anti-skid bars on the downhill approach.
    # The first 16 rows of the upper page are outside the finish paint.
    bars=[]
    for k in range(4):
        t=tile(90+k%2)
        speck(t,16,(89,91,92,90,93,91))
        t[0,:]=88
        t[7,:]=94
        if k==0:t[:,:2]=5
        bars.append(index(t))
    for y in range(64,80,2):
        for x in range(59,63):field[y,x]=bars[x-59]
    # Single transparent sample. The sky scanlines read this exact coordinate.
    special=np.frombuffer(list(tiles)[field[0,0]],'B').copy()
    special[0]=0
    field[0,0]=index(special)
    assert len(tiles)<=256, len(tiles)
    assert len(_COLORS)<=96
    pal=b''.join(pack('<H',sum(round(v*31/255)<<(5*i) for i,v in enumerate(bytes.fromhex(h)))) for h in _COLORS)
    return b''.join(tiles).ljust(16384,b'\0'),field.tobytes(),pal.ljust(192,b'\0')
