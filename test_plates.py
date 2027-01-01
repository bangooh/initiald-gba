"""Asset-free tests for rear plate placement, spelling and narrow projections."""
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

import numpy as np

import plates


class DriverPlateTests(unittest.TestCase):
    @staticmethod
    def stamp(image, x, y, angle):
        width = round(16 - 6 * abs(angle) / 26)
        for i in range(width):
            dx = i - width//2
            start = y - 5 + plates._tilt(angle, dx)
            image[start:start+10, x+dx] = 6 if i in (0, width-1) else 7
            image[start, x+dx] = image[start+9, x+dx] = 6

    def test_tilt_and_extreme_turns(self):
        for angle in range(-26, 27):
            img = np.zeros((80, 128), 'u1')
            x = 64 - 2*angle
            self.stamp(img, x, 45, angle)
            self.assertEqual(plates._centre(img, angle), (x, 45))

    def test_missing_or_ambiguous_plate_fails(self):
        img = np.zeros((80, 128), 'u1')
        with self.assertRaises(ValueError):
            plates._centre(img, 0)
        for x in (20, 95):
            self.stamp(img, x, 47, 0)
        with self.assertRaises(ValueError):
            plates._centre(img, 0)

    def test_decode_and_check_stream_boundary(self):
        # A single short token emits a pair of solid eight-pixel rows.
        art = struct.pack('<3HBB', 3, 1 << 10, 0, 65 << 1, 0)
        out = plates._decode(art, b'', b'', 0, len(art))
        self.assertTrue(np.all(out[:2, :8] == 1))
        self.assertEqual(np.count_nonzero(out), 16)
        with self.assertRaises(ValueError):
            plates._decode(art, b'', b'', 0, len(art)-1)

    @unittest.skipUnless(shutil.which('cc'), 'Host C compiler required')
    def test_driver_overlay(self):
        source = r"""
#include <assert.h>
#include <string.h>
typedef unsigned char u8;
typedef unsigned short u16;
static u8 platePos[1][53][2] = {
    { [0]={12,38}, [26]={64,42}, [52]={115,46} }
};
static const signed char plateTilt[53][11];
// Mirror the four OBJ blocks in ride42/ride.h. A display-order
// framebuffer cannot exercise the plate code's tile-edge strides.
static u8 car[8192];
static u8 *row42(unsigned col, unsigned y) {
    assert(col < 16 && y < 64);
    unsigned sprite = 2*(y/32) + col/8;
    unsigned tile = (y/8 % 4)*8 + col%8;
    return car + 2048*sprite + 64*tile + 8*(y%8);
}
static u8 pixel(unsigned x, unsigned y) {
    return row42(x/8, y)[x%8];
}
#include "engine/player32/driver_plate.h"
int main(void){
    u16 font[64][5] = {0};
    font['A'-32][0] = 0x1121;
    font['B'-32][0] = 0x1122;
    font['N'-32][0] = 0x1212;
    setDriverPlate("BANGO",font);
    drawDriverPlate(0,26);
    const u8 row[] = {3,3,7,7,7,3,7,7,3,7,3};
    for(unsigned i=0;i<sizeof row;i++)assert(pixel(59+i,40)==row[i]);
    // Compare to the independent tiled row lookup, including the seam
    // between the upper and lower sprite pairs at y=32.
    for(int top=0;top<=59;top++){
        memset(car,0,sizeof car);
        platePos[0][26][1]=top+2;
        drawDriverPlate(0,26);
        for(int y=0;y<64;y++)for(int x=0;x<128;x++){
            int expected=x>=59&&x<70&&y>=top&&y<top+5 ?
                driverInk[0][x-59][y-top]:0;
            assert(pixel(x,y)==expected);
        }
    }
    platePos[0][26][1]=42;
    memset(car,0,sizeof car);
    for(int pose=0;pose<=52;pose+=52){
        int x=platePos[0][pose][0], y=platePos[0][pose][1];
        drawDriverPlate(0,pose);
        for(int j=y-2;j<=y+2;j++){
            assert(!pixel(x-5,j) && !pixel(x+4,j));
            assert(pixel(x-2,j)==7 && pixel(x+1,j)==7);
        }
    }
    setDriverPlate("A",font);
    drawDriverPlate(0,26);
    for(int i=59;i<=69;i++)assert(pixel(i,40)==(i==64?3:7));
    const char *symbols="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-. ";
    for(const char *a=symbols;*a;a++)
        for(const char *b=a+1;*b;b++)
            assert(memcmp(condensedLetter(*a),condensedLetter(*b),5));
    return 0;
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/'plate'
            subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-x', 'c', '-',
                            '-I', str(Path(__file__).resolve().parent), '-o', str(exe)],
                           input=source, text=True, check=True)
            subprocess.run([str(exe)], cwd=tmp, check=True)
