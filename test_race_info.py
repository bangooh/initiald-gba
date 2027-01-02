"""Check the pause and telemetry labels without a cartridge image."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from reimagined.legend import COURSES

ENGINE = Path(__file__).resolve().parent / 'engine'


@unittest.skipUnless(shutil.which('cc'), 'requires a host C compiler')
class RaceInfoTests(unittest.TestCase):
    def test_mode_route_and_tile_bounds(self):
        menu = (ENGINE / 'race16/menu.h').read_text()
        arcade = (ENGINE / 'arcade/game.h').read_text()
        info = menu[menu.index('static HILL_ROM void raceInfo84'):menu.index('static void hud(')]
        title = arcade[arcade.index('static const char *arcadeTitle('):arcade.index('static const char *opponent19(')]
        self.assertIn('raceInfo84(5,3);', menu)
        self.assertIn('raceInfo84(1,1);', menu)
        routes = []
        for i, name in enumerate(COURSES):
            for direction in (('DOWNHILL', 'UPHILL') if i in (2, 3, 5, 8) else ('FORWARD', 'REVERSE')):
                routes.append('{' + json.dumps(name) + ',' + json.dumps(direction) + '}')
        program = r"""
        #include <assert.h>
        #include <string.h>
        #define HILL_ROM
        enum { STREET, ATTACK, CHALLENGE, QUICK, LINK_VS29 };
        enum { FREE_DRIVE, LIMIT_DRIVE, DUEL };
        enum { WHITE, AMBER };
        static int mode19, stage, timedMode, courseId, left, top;
        static struct { const char *name,*direction; } tour[] = {
        """ + ','.join(routes) + r"""
        };
        #define ACTIVE tour[courseId]
        static char rows[2][21];
        static void label(int x,int y,const char *s,int style){
            assert(style==WHITE || style==AMBER);
            assert(y==top || y==top+1);
            for(;*s;s++,x++){
                assert(*s>=32 && *s<96);
                assert(x>=left && x<left+20);
                assert(top!=1 || y!=1 || x<18); // telemetry progress bar
                assert(!rows[y-top][x-left]);
                rows[y-top][x-left]=*s;
            }
        }
        static void digit(int x,int y,int n,int style){
            label(x,y,(char[]){'0'+n,0},style);
        }
        """ + title + info + r"""
        static void check(int mode,int timer,int section,const char *expected){
            mode19=mode; timedMode=timer; stage=section;
            for(courseId=0;courseId<18;courseId++)for(top=1;top<=3;top+=2){
                memset(rows,0,sizeof rows);
                left=top==1?1:5;
                raceInfo84(left,top);
                if(section) rows[0][8]=' ';
                assert(strcmp(rows[0],expected)==0);
                assert(strcmp(rows[1],ACTIVE.name)==0);
                assert(strcmp(rows[1]+12,ACTIVE.direction)==0);
            }
        }
        int main(void){
            check(STREET,DUEL,0,"LEGEND");
            check(QUICK,DUEL,0,"QUICK BATTLE");
            check(CHALLENGE,DUEL,0,"BUNTA CHALLENGE");
            check(LINK_VS29,DUEL,0,"LINK BATTLE");
            check(ATTACK,LIMIT_DRIVE,0,"TIME ATTACK");
            check(ATTACK,FREE_DRIVE,0,"FREE RUN");
            check(ATTACK,FREE_DRIVE,4,"PRACTICE 4");
        }
        """
        with tempfile.TemporaryDirectory() as temp:
            exe = Path(temp) / 'race_info'
            subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-x', 'c', '-', '-o', str(exe)],
                           input=program, text=True, check=True)
            subprocess.run([str(exe)], check=True, timeout=5)
