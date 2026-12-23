"""Original 4bpp roadside art. All tiers are hand drawn at their final resolution."""
from PIL import Image, ImageDraw
import numpy as np

# The route board and transmission mast share cool zinc, white and signal red.
# The cabin gets its own set of stone, fir, timber and incandescent shades.
HIGHWAY = ('000000 10132b 232446 41516f 778ba4 b8c4d5 fffbee 0b2864 '
           '124694 1158be 1574d7 5cbcef a6263e df353d ff613b ffad73')
TIMBER = ('000000 111129 21172c 44243a 6d3441 924441 c55b3c f1813e '
          'ffb75e fff091 fffbd6 393750 595475 8a7c89 1c303b 35515b')


def _canvas(w,h):
    im=Image.new('L',(w,h),0)
    return im,ImageDraw.Draw(im)


def _rows(d,x,y,rows,ink):
    for j,row in enumerate(rows):
        for i,c in enumerate(row):
            if c=='#':
                d.point((x+i,y+j),ink)


def _board():
    im,d=_canvas(64,32)
    for x in (9,54):
        d.rectangle((x-2,16,x+2,31),1)
        d.rectangle((x-1,21,x+1,30),3)
        d.line((x-1,22,x-1,30),5)
        d.line((x,22,x,29),4)
        d.rectangle((x-3,30,x+3,31),2)
        d.line((x-2,30,x+1,30),4)
    d.rounded_rectangle((0,0,63,21),radius=2,fill=1)
    d.rounded_rectangle((1,1,62,20),radius=2,fill=5)
    d.rounded_rectangle((2,2,61,19),radius=1,fill=9)
    d.line((2,2,60,2),10)
    d.line((2,19,61,19),8)
    d.line((3,1,59,1),6)
    d.polygon([(9,4),(15,10),(15,12),(11,9),(11,17),
               (8,17),(8,9),(4,12),(4,10)],6)
    shield=[(20,4),(27,4),(31,11),(27,17),(20,17),(16,11)]
    d.polygon(shield,8,outline=6)
    for x in (19,24):
        _rows(d,x,7,('###.','...#','...#','.##.','...#','...#','###.'),6)
    # 伊香保 in a 9×10 face, with romanization beneath.
    for x,glyph in zip((32,42,52),(
        ('..#.#####','..#...#.#','.#....#.#','.#.######','##....#.#','.#..#####','.#....#..','.#...#...','.#..#....','.#.#.....'),
        ('...#####.','###.#....','#########','..#.#.#..','##..#..##','.#######.','.#.....#.','.#######.','.#.....#.','.#######.'),
        ('..#.#####','..#.#...#','.#..#...#','.#..#####','##....#..','.#.######','.#...###.','.#..#.#.#','.#.#..#..','.#....#..'))):
        _rows(d,x,3,glyph,6)
    for x,glyph in zip((33,38,44,50,56),(
        ('###','.#.','.#.','.#.','###'),
        ('#..#','#.#.','##..','#.#.','#..#'),
        ('.##.','#..#','####','#..#','#..#'),
        ('#..#','#..#','####','#..#','#..#'),
        ('.##.','#..#','#..#','#..#','.##.'))):
        _rows(d,x,14,glyph,6)
    return im


def _small_board():
    im,d=_canvas(32,16)
    for x in (4,27):
        d.rectangle((x,9,x+1,15),2)
        d.line((x,10,x,15),5)
    d.rectangle((0,0,31,11),1)
    d.rectangle((1,0,30,10),5)
    d.rectangle((2,1,29,9),9)
    d.polygon([(6,2),(9,5),(9,6),(7,5),(7,8),(5,8),(5,5),(3,6),(3,5)],6)
    for x in (11,15):
        _rows(d,x,3,('###','..#','.##','..#','###'),6)
    # Tiny destination strokes.
    for x in (20,23,26):
        d.line((x,3,x+1,3),6)
        d.line((x,4,x,5),5)
        d.line((x,7,x+1,7),11)
    return im


def _far_board():
    im,d=_canvas(16,8)
    d.rectangle((0,0,15,5),8)
    d.rectangle((1,0,14,4),10)
    _rows(d,2,0,('.#.', '###', '.#.', '.#.'),6)
    for x in (7,10,13):
        d.line((x,1,x,2),6)
        d.line((x-1,3,x,3),5)
    for x in (2,13):d.line((x,6,x,7),5)
    return im


def _lodge():
    im,d=_canvas(32,32)
    # Stone foundation with offset blocks and two front steps.
    d.rectangle((2,26,29,31),1)
    for y in (27,29):
        for x in range(3-(y==29),27,4):
            d.rectangle((x,y,x+2,y+1),11)
            d.line((x,y,x+2,y),12 if (x+y)%3 else 13)
    d.rectangle((10,28,19,31),1)
    d.line((12,28,17,28),13)
    d.line((11,30,18,30),12)
    # Deep left gable, lower wing and chimney.
    d.rectangle((3,13,28,26),2)
    d.rectangle((21,3,24,10),2)
    d.rectangle((21,3,22,9),5)
    d.rectangle((20,2,25,3),1)
    d.line((20,2,24,2),12)
    d.polygon([(10,5),(24,5),(31,15),(31,16),(10,16)],1)
    d.polygon([(10,5),(23,5),(30,14),(10,14)],5)
    for y in range(5,14,2):
        d.line((12,y,23+(y-5)*3//4,y),6 if y>6 else 7)
    d.line((17,14,30,14),7)
    d.line((23,16,30,16),4)
    # Timber siding, corner beams and lintel.
    for y in range(17,26,2):
        d.line((3,y,27,y),4)
        d.line((4,y+1,27,y+1),3)
    for x in (3,10,18,26):
        d.rectangle((x,16,x+1,26),2)
        d.line((x,17,x,25),5)
    for x in (5,20):
        d.rectangle((x-1,17,x+5,24),1)
        d.rectangle((x,18,x+4,22),8)
        d.rectangle((x,18,x+4,21),9)
        d.line((x,18,x+4,18),10)
        d.line((x+2,18,x+2,22),4)
        d.line((x,20,x+4,20),5)
        d.line((x-1,24,x+5,24),6)
    d.rectangle((12,16,17,27),1)
    d.rectangle((13,17,16,26),5)
    d.rectangle((13,17,16,21),7)
    d.rectangle((14,18,15,20),9)
    d.line((16,23,16,24),8)
    # Attic face and deep overhanging tiled roof, sunset rim on the left.
    d.polygon([(1,15),(12,2),(23,15)],2)
    d.polygon([(4,14),(12,4),(20,14)],4)
    for y in (10,12,14):d.line((14-y//2,y,10+y//2,y),3)
    d.rectangle((9,8,15,14),2)
    d.rectangle((10,9,14,12),8)
    d.line((10,10,14,10),9)
    d.line((12,9,12,13),4)
    d.line((2,15,23,15),1)
    d.line((4,14,20,14),6)
    for a,b,ink in ((0,4,1),(0,3,5),(0,2,6),(0,1,7)):
        d.line([(a,12+b),(12,b),(24,12+b)],ink)
    d.line((0,12,12,0),8)
    d.line((13,1,24,12),7)
    for x in (1,5,9):
        d.line((x,14-x,x+1,15-x),7)
        d.line((24-x,14-x,23-x,15-x),4)
    d.line((0,14,3,14),5)
    d.line((22,14,25,14),5)
    return im


def _small_lodge():
    im,d=_canvas(16,16)
    d.rectangle((1,7,14,15),2)
    d.rectangle((11,1,12,5),3)
    d.polygon([(7,3),(12,3),(15,7),(15,8),(7,8)],5)
    d.line((8,5,13,5),6)
    d.line((9,7,15,7),7)
    d.polygon([(0,7),(6,0),(12,7)],4)
    d.line([(0,8),(6,2),(12,8)],1)
    d.line([(0,7),(6,1),(12,7)],7)
    d.line((0,6,6,0),8)
    d.rectangle((5,4,7,6),8)
    d.line((6,4,6,6),4)
    d.line((2,7,10,7),5)
    for x in (2,6,10):
        d.rectangle((x,9,x+2,11),8)
        d.line((x,9,x+2,9),9)
        d.line((x+1,10,x+1,11),5)
    d.line((2,12,13,12),4)
    d.rectangle((1,14,14,14),12)
    for x in (3,7,11):d.point((x,14),11)
    d.rectangle((6,12,8,14),3)
    return im


def _far_lodge():
    im,d=_canvas(8,8)
    d.rectangle((0,4,7,7),2)
    d.polygon([(0,4),(2,1),(5,1),(7,4)],6)
    d.line((0,3,3,0),8)
    d.point((3,2),9)
    for x in (1,4,6):d.line((x,5,x,6),9)
    d.line((0,7,7,7),12)
    return im


def _mast():
    im,d=_canvas(16,32)
    # The graduated red/ivory bands continue through the lattice braces.
    for y,x,z,tone,shadow in ((0,7,6,14,12),(5,6,5,6,4),(10,5,5,14,12),
                              (15,5,4,6,4),(20,4,3,14,12),(25,3,1,6,4)):
        d.line((x,y,15-z,y+5),shadow)
        d.line((15-x,y,z,y+5),shadow)
        d.line((x,y,z,y+5),tone)
        d.line((15-x,y,15-z,y+5),tone)
        d.line((z,y+5,15-z,y+5),shadow)
    for y,x,c in ((5,2,14),(11,1,6),(17,0,14)):
        d.line((x,y,15-x,y),c)
        d.line((x,y+1,15-x,y+1),12 if c==14 else 3)
        d.line((x,y,6,y-2),c)
        d.line((15-x,y,9,y-2),c)
        for anchor in (x+1,14-x):
            d.line((anchor,y+1,anchor,y+4),3)
            d.line((anchor-1,y+2,anchor+1,y+2),5)
            d.point((anchor,y+3),6)
    for x in (0,12):
        d.rectangle((x,30,x+3,31),2)
        d.line((x,30,x+3,30),3)
    d.line((7,0,8,0),15)
    return im


def _small_mast():
    im,d=_canvas(8,16)
    d.rectangle((3,0,4,10),14)
    for y in (3,6,9):
        d.line((0,y,7,y),6 if y==6 else 14)
        d.line((3,y-1,4,y-1),6)
        for x in (0,7):d.point((x,y+1),5)
    d.line((3,10,1,15),5)
    d.line((4,10,6,15),5)
    d.line((3,11,5,14),13)
    d.line((4,11,2,14),14)
    return im


def _far_mast():
    im,d=_canvas(8,8)
    d.rectangle((3,0,4,5),14)
    d.line((2,2,5,2),6)
    d.line((2,4,5,4),6)
    d.line((3,5,2,7),5)
    d.line((4,5,5,7),5)
    return im


def landmarks():
    """Return banks 14 and 15, then per-type (bank, indexed tiers)."""
    colors=[tuple(bytes.fromhex(c)) for bank in (HIGHWAY,TIMBER) for c in bank.split()]
    art=[(14,(_board,_small_board,_far_board)),
         (15,(_lodge,_small_lodge,_far_lodge)),
         (14,(_mast,_small_mast,_far_mast))]
    return colors,[(bank,[np.asarray(make()) for make in tiers]) for bank,tiers in art]
