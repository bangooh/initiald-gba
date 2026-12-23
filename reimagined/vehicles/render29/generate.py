"""Build the peer OBJ atlas from the same stock sprites used by the driver."""
from pathlib import Path
import argparse,math,struct,re,csv

HERE=Path(__file__).resolve().parent
ANGLES=(-20,-13,-8,-5,-2,0,2,5,8,13,20)
# Each 4bpp scenery palette ignores its index zero. The 8bpp car can
# address these individual slots without changing any scenery colours.
REMAP=bytes.maketrans(bytes([*range(8,16),29,30,39]),bytes(range(48,209,16)))
FONT=('75557','26227','71747','71717','55711','74717','74757','71111','75757','75717')
def check(ok,msg):
    if not ok:raise ValueError(msg)

def layer(f,offset,canvas):
    f.seek(offset)
    while True:
        where,n=struct.unpack('<HH',f.read(4))
        if not n:return
        check(where+4*n<=len(canvas),'invalid player span')
        canvas[where:where+4*n]=f.read(4*n)

def untile(canvas):
    # top = four 64x32 wide 8bpp sprites, feet = four 32x16 sprites
    rows=[bytearray(128) for _ in range(80)]
    start=0
    for y0,w,h in ((0,64,32),(32,64,32),(64,32,16)):
        for x0 in range(0,128,w):
            for ty in range(y0,y0+h,8):
                for tx in range(x0,x0+w,8):
                    for j in range(8):
                        rows[ty+j][tx:tx+8]=canvas[start:start+8]
                        start+=8
    check(start==len(canvas) and max(canvas)<48,'unexpected player OBJ layout')
    return rows

class Player:
    def __init__(self,base):
        self.base=base
        self.offsets=[list(map(int,r.split(','))) for r in re.findall(r'\{([0-9,]+)\}',(base/'player.h').read_text())]
        check(len(self.offsets)==35 and all(len(r)==53 for r in self.offsets),'expected all 53 player views')
    def source(self,model,angle,lights):
        pose=26+angle
        canvas=bytearray(10240)
        with (self.base/'player.bin').open('rb') as f:
            layer(f,self.offsets[model][pose],canvas)
        if model==0 and lights!=1:
            with (self.base/'trueno.bin').open('rb') as f:
                f.seek(72*(53*lights+pose))
                layer(f,4*struct.unpack('<I',f.read(4))[0],canvas)
        return untile(canvas)

def plate(img,angle):
    # Same centre and tilt as garage/render/make.py add_plate. Read both
    # original digits directly from the straight-on, 16x10 stock plate.
    width=round(16-6*abs(angle)/26)
    tilt=[round(math.sin(math.pi*angle/128)*(dx-width//2)*.55) for dx in range(width)]
    for y in range(60,14,-1):
        for x in range(8,121-width):
            if img[y+tilt[0]][x]!=6 or img[y+tilt[-1]][x+width-1]!=6:continue
            if not all(img[y+t][x+k]==img[y+9+t][x+k]==6 for k,t in enumerate(tilt)):continue
            digits=[]
            if not angle:
                for col in (4,9):
                    bits=''.join(str(sum(4>>dx for dx in range(3) if img[y+dy+3][x+col+dx]==3)) for dy in range(5))
                    digits.append(FONT.index(bits))
            return x+width//2,y+5,digits
    raise ValueError('source plate missing')
