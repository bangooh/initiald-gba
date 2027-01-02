"""Exercise both camera banks without importing any game data."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

import numpy as np

import rom
from course import lighting
from reimagined.tracks import routes


class HeadlightTests(unittest.TestCase):
    def test_fan_and_cutoff(self):
        self.assertEqual(lighting.FAN_ANGLE_DEG, 54)
        field = lighting._field
        self.assertGreater(field(.69, 3, 0), field(0., 3, 0))
        self.assertEqual(field(4., 5, 0), 0)
        self.assertGreater(field(4., 10, 0), 0)
        self.assertEqual(field(0., 10, 0), 15)
        self.assertGreater(field(0., 20, 0), field(4., 20, 0))
        self.assertEqual(field(0., 22, 0), 0)

    def test_opposite_steering_mirrors_the_beam(self):
        x = np.linspace(-16, 16, 129)
        distance = np.arange(2, 23)[:, None]
        for yaw in (0, 20, 45, 64):
            left = lighting._field(x, distance, yaw)
            right = lighting._field(x, distance, -yaw)
            np.testing.assert_array_equal(left, right[:, ::-1])

    @unittest.skipUnless(shutil.which('cc'), 'Host C compiler required')
    def test_hill_window_uses_both_projected_shoulders(self):
        header = (Path(__file__).parent / 'engine/race16/lamps.h').read_text()
        draw = header[header.index('static FAST void headlamps'):header.index('enum { SKY_BG1')]
        harness = """
#include <assert.h>
#include <stdint.h>
typedef uint32_t u32;
typedef uint16_t u16;
typedef int16_t i16;
#define FAST
#define R22_PROJECT_RAILS
enum { VERGE_TOP=0, HILL_UP=20 };
static int bank,horizon,hillTop,lampLine,verge[2][96];
static int visualX[161],visualScale[161];
static i16 hillRow[124],beamRows27[96][3];
static u32 lighting[2][161];
static u16 beamWindow[2][161];
static struct { int x; } car;
static void aim11(void){}
static void scrollSky33(unsigned n){}
static void clearTailW5(int y){beamWindow[bank][y]=0;}
""" + draw + """
int main(void){
    for(bank=0;bank<2;bank++){
        horizon=bank?80:68;
        hillTop=bank?3:-4;
        int y=horizon+1+hillTop, i=HILL_UP+hillTop;
        for(int n=0;n<4;n++){
            int r=8+2*n, row=horizon+1+r;
            hillRow[i+n]=r<<8;
            beamRows27[r][0]=1;
            beamRows27[r][1]=38; // Nominal half-width at 8 pixels/m.
            visualScale[row]=8<<8;
            visualX[row]=80<<8;
            int j=row-64;
            verge[0][j]=(43-32*n)*256;
            verge[1][j]=(144+60*n)*256;
            if(n==3)verge[0][j]=241<<8;
        }
        hillRow[i+4]=41<<8;
        beamWindow[bank][y+4]=1;
        headlamps(0,0);
        assert(lampLine==y);
        const u16 *win=beamWindow[bank]+y;
        assert(win[0]==((43<<8)|144)); // A wider right lane extends past x=118.
        assert(win[1]==((11<<8)|204));
        assert(win[2]==240);
        assert(win[3]==0 && win[4]==0);
    }
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / 'lamps'
            subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-x', 'c', '-',
                            '-o', str(exe)], input=harness, text=True, check=True)
            subprocess.run([str(exe)], cwd=tmp, check=True)

    def test_packed_rear_and_bumper_banks(self):
        rows = [r for r in rom.manifest('r75.csv') if r['symbol'].startswith('beam')]
        self.assertEqual(len(rows), 5)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for subdir in ('race16', 'p23'):
                (root/'build'/subdir).mkdir(parents=True)
            routes.lighting.headlights(root/'build', routes.intern)
            for item in rom.check(root, rows)['files']:
                self.assertEqual(item['status'], 'match', item['path'])
