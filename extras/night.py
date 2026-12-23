"""Night panoramas. The lower BG1 map rows and palette bank 13 belong to the lamps."""
from math import cos, pi, sin
from random import Random

from PIL import Image

W, H = 512, 64


def _ink(r, g, b):
    """Work in native 5-bit channels so low-light contours stay distinct."""
    return tuple(round(i*255/31) for i in (r, g, b))


def _path(points):
    assert points[0][0] == 0 and points[-1] == (W, points[0][1])
    return [round(y+(z-y)*(i-x)/(u-x))
            for (x,y),(u,z) in zip(points, points[1:]) for i in range(x,u)]


class _Strip:
    def __init__(self, seed, base=None):
        self.im = base.copy() if base else Image.new("RGB", (W,H))
        self.p = self.im.load()
        self.rng = Random(seed)

    def line(self,x,y,length,colour):
        if 0 <= y < H:
            for i in range(length):
                self.p[(x+i)%W,y] = colour

    def ridge(self,points,shade,rim,rough=.15):
        rng = self.rng
        path = _path(points)
        for x,base in enumerate(path):
            facing = 1 if (145-x)%W < W//2 else -1
            slope = path[(x+facing*5)%W] - path[(x-facing*4)%W]
            width = min(5,round(.8*slope+rng.uniform(-1.5,.8)))
            y = base + (rng.choice((-1,1)) if rng.random()<rough else 0)
            for j in range(y,H):
                self.p[x,j] = rim if j-y<width else shade
        return path

    def trees(self,base,maxheight,colour,edge):
        rng = self.rng
        for x in range(0,W,max(1,maxheight//4)):
            height = rng.randint(maxheight//3,maxheight)
            y = base[x]-height
            for j in range(height+1):
                w = (j + (2 if j%3==0 else 0))//5
                self.line(x-w,y+j,2*w+1,colour)
                if w and j%3==0 and rng.random()<.5:
                    self.line(x+w,y+j,1,edge)

def _sky():
    s = _Strip(0xA6AE)
    rng = s.rng
    # Cold blue at the zenith, faint lilac haze down by the valley lights.
    colours = [_ink(*rgb) for rgb in (
        (1,1,3),(1,2,4),(1,2,5),(2,2,6),(2,3,7),(3,4,8),
        (3,4,9),(4,5,10),(5,5,11),(6,6,12),(7,7,13),(8,7,14))]
    for x in range(W):
        for y in range(H):
            glow = .5+.5*cos((x-138)*4*pi/W)
            dither = ((x&1)+2*(y&1))*.08
            g = min(11,int(y*.236+glow*y*.04+dither))
            s.p[x,y] = colours[g]
    for i in range(102):
        x,y = rng.randrange(W),rng.randrange(1,27)
        if abs(x-146)>11:
            s.p[x,y] = rng.choice([_ink(6,7,13), _ink(8,9,15),_ink(12,14,20)])
    for x,y,length in [(464,16,91),(27,25,85),(67,20,46),(162,23,69),(214,18,87),
                       (312,15,54),(350,24,71),(393,22,80),(497,29,57)]:
        phase = rng.random()*6
        for i in range(length):
            k = y+round(.65*sin(.1*i+phase))
            dy = round(sin(i*pi/length)*(.8+.7*sin(.18*i)+.9*cos(.07*i+phase)))
            if dy>0:
                for j in range(dy):
                    s.line(x+i,k-j,1,colours[max(2,k//4-1)])
            if i%16<11:
                s.line(x+i,k+1,1,colours[min(9,k//4+1)])
    # The halo falls away into a band of thin, wind-torn cloud.
    for x in range(W):
        for y in range(34):
            d=((x-148)**2+(y-17)**2)**.5
            v=int(3.2*max(0,1-d/30)**2)
            c=colours[min(11,int(.22*y+v+.55*cos((x-148)*4*pi/W)+rng.random()*.45))]
            if sum(s.p[x,y])<265: s.p[x,y]=c
            if d<7:s.p[x,y]=_ink(8,11,17)
            if d<4.3:s.p[x,y]=_ink(20,23,28) if d>3.5 else _ink(27,28,31)
            if y in (18,19,20) and 134<x<170 and (x+y*3)%29<19 and d>=4.3:
                s.p[x,y]=_ink(5,7,12)
    # The caldera rim and the lower wooded spur overlap across two saddles.
    s.ridge([(0,26),(16,22),(32,23),(45,17),(54,18),(79,27),(89,25),
       (110,31),(131,29),(152,35),(175,30),(187,29),(198,22),(207,23),
       (230,11),(239,14),(256,21),(272,23),(284,19),(303,27),(326,23),
       (353,33),(370,29),(388,32),(415,25),(427,26),(459,17),(467,21),
       (485,20),(512,26)],_ink(3,5,9),_ink(5,7,12),.23)
    rim=s.ridge([(0,31),(20,31),(37,24),(56,32),(70,30),(103,39),
       (117,36),(149,42),(172,35),(186,37),(211,28),(239,24),(260,30),
       (280,24),(294,34),(313,31),(338,37),(365,35),(389,42),(416,36),
       (427,37),(449,31),(465,30),(482,24),(512,31)],_ink(2,3,6),_ink(3,4,8))
    s.trees(rim,3,_ink(2,3,6),_ink(3,4,8))
    # Broken cloud cover on the upper slopes.
    for x in range(W):
        y0=round(9+3*sin(x*.059)+1.6*cos(x*.16))
        for y in range(y0,y0+8):
            if y<19 and abs(x-148)>8 and rng.random()<.85:
                s.p[x,y]=_ink(2,3,5) if y-y0<6 else _ink(3,4,6)
    return s.im


def _scenes():
    sky=_sky()
    upper,middle,lower=[_Strip(918+i,sky) for i in range(3)]
    for index,scene in enumerate((upper,middle,lower)):
        for centre in (142,385):
            for layer in range(5+index):
                for dx in range(-68,69):
                    x=centre+dx
                    y=round(41+2.5*layer-.066*abs(dx)+1.6*sin(x*.095+layer*.82))
                    if scene.rng.random()<(.12+.055*index+.12*cos(dx*.23)**2):
                        scene.line(x,y,1,scene.rng.choice([_ink(11,9,7),_ink(17,12,7),_ink(23,17,9),_ink(9,12,16)]))
            for k in range(5+index*2):
                x=centre+scene.rng.randrange(-56,56)
                y=scene.rng.randrange(44,54)-index
                for j in range(scene.rng.randrange(2,6)):
                    scene.line(x,y-2*j,4,_ink(2,3,5))
                    scene.line(x+1,y-2*j,2,_ink(13,10,7) if j%3 else _ink(7,9,13))
    for i,scene in enumerate((upper,middle,lower)):
        # Two valley openings, three increasingly low foreground ridges.
        h = (0,4,9)[i]
        trees = scene.ridge([(0,32),(17,37),(34,32),(60,42),(76,40),(102,48+h),
                 (131,54+h),(154,57+h),(184,53+h),(214,44+h),(229,42),(252,36),
                 (273,35),(285,33),(312,43),(330,42+h),(352,48+h),(376,54+h),
                 (398,56+h),(420,53+h),(439,45+h),(459,39),(473,40),(485,34),
                 (500,36),(512,32)],_ink(1,2,5),_ink(2,3,6),.3)
        scene.trees(trees,5,_ink(1,2,5),_ink(2,3,6))
        low = [y+8 for y in trees]
        for x,y in enumerate(low):
            for j in range(y,H):
                scene.p[x,j]=_ink(1,1,3)
        scene.trees(low,12,_ink(1,1,3),_ink(2,2,4))
        for x in (0,16,47,62,223,251,271,294,321,449,475,492):
            height = scene.rng.randint(12,23)
            for dy in range(height+1):
                r = (dy+(3 if dy%4==0 else 0))//5
                scene.line(x-r,low[x]-height+dy,2*r+1,_ink(1,1,2))
    return upper.im,middle.im,lower.im
