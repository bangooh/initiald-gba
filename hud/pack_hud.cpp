// Compile Tour tiles from game2d polygons and the small GBA pixel font.
#include "raster.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
using gd::HUD;
using Pixels=vector<uint32_t>;
enum Color {CLEAR,INK,WHITE,SLATE,MAP,GRAY,LIGHT,BLUE,AZURE,CYAN,YELLOW,ORANGE,RED,CRIMSON,FACE,GREEN};
static constexpr unsigned palette[16]={0,0x0c1020,0xffffff,0x2c3549,0x506864,0x8996aa,0xbfcadd,0x1e58b7,
  0x3895eb,0x6be5ff,0xffed40,0xff9219,0xe5351b,0x9d180c,0x1f2630,0x81ff8a};
// 3x5 caps and timing digits. One octal digit encodes one scanline.
static constexpr int digits[]={075557,026227,071747,071717,055711,074717,074757,071122,075757,075717};
static constexpr int letters[]={025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,
 055655,044447,057755,057775,025552,065644,025573,065655,034217,072222,055557,055552,055775,055255,055222,071247};
static int glyph(char c){
    if(c>='0'&&c<='9')return digits[c-'0'];
    if(c>='A'&&c<='Z')return letters[c-'A'];
    switch(c){
        case '-':return 000700;case '+':return 002720;case '.':return 000002;
        case '\'':return 022000;case '"':return 055000;case '/':return 011244;
        case 'k':return 044565;case 'm':return 000775;case 'h':return 044655;
    }
    return 0;
}
struct Canvas {
    unsigned char p[72][112]{};
    void dot(int x,int y,int c){
        if(x<0||x>=112||y<0||y>=72||c<0||c>=16)throw runtime_error("Invalid tile pixel");
        p[y][x]=c;
    }
    void box(int x,int y,int w,int h,int c){
        for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)dot(i,j,c);
    }
    void text(int x,int y,const string& s,int c){
        for(char a:s){
            int mask=glyph(a);
            for(int j=0;j<5;j++)for(int i=0;i<3;i++)if((mask>>(14-j*3-i))&1)
                dot(x+i,y+j,c);
            x+=a==' '?3:4;
        }
    }
    void header(int y,const string& s,bool right=false){
        int width=int(s.size())*4-int(s.find(' ')!=string::npos);
        for(int x=0;x<56;x++){
            int d=right?55-x:x;
            for(int j=0;j<8;j++){
                int c=j==7?INK:d<8?INK:d<16?SLATE:d<34?BLUE:d<42?SLATE:INK;
                if(j==0&&d>=8&&d<42)c=d>15&&d<34?AZURE:BLUE;
                if(d<51-j/3||j==7)dot(x,y+j,c);
            }
        }
        int begin=(56-width)/2+(right?1:-1);
        text(begin+1,y+3,s,INK);text(begin,y+2,s,WHITE);
    }
    void tiles(ostream& o,int x,int y,int w,int h)const{
        if((x|y|w|h)&7)throw runtime_error("Unaligned tile");
        for(int j=y;j<y+h;j+=8)for(int i=x;i<x+w;i+=8)
            for(int a=0;a<8;a++)for(int b=0;b<8;b+=2)
                o.put(char(p[j+a][i+b]|(p[j+a][i+b+1]<<4)));
    }
};
static void word(ostream& o,int n){o.put(char(n&255));o.put(char(n>>8));}
static void paletteAndFont(ostream& o){
    for(unsigned c:palette)word(o,((c>>19)&31)|((c>>6)&992)|((c<<7)&31744));
    // Four pixels wide, including right side bearing, one halfword per row.
    for(int color:{WHITE,RED,CYAN})for(int i=32;i<96;i++){
        int bits=glyph(char(i));
        for(int y=0;y<5;y++){
            int n=0;
            for(int x=0;x<4;x++)n|=((x<3&&(bits&(1<<(14-3*y-x))))?color:INK)<<(4*x);
            word(o,n);
        }
    }
}
static void timers(ostream& o,const HUD& hud){
    Canvas left,right;
    left.header(24,"TOTAL TIME");left.header(40,"SECTION TIME");
    left.box(0,32,52,8,INK);
    for(int j=0;j<4;j++){
        // Future rows are open until the live time covers their digits.
        left.box(0,48+6*j,12,6,INK);
        left.box(0,53+6*j,52,1,INK);
        left.box(0,48+6*j,9,6,SLATE);
        left.text(4,48+6*j,to_string(j+1),ORANGE);
    }
    left.tiles(o,0,24,56,48);
    right.header(1,"RECORD",true);right.header(29,"DIFFERENCE",true);right.header(51,"DRIVER",true);
    const string categories[]={"TOTAL","MODEL","PAST","TOTAL","PAST"};
    const int colors[]={ORANGE,YELLOW,GREEN,ORANGE,GREEN};
    for(int i=0;i<5;i++){
        int y=i<3?10+i*6:38+(i-3)*6;
        right.box(0,y-1,56,7,INK);right.text(0,y,categories[i],colors[i]);
    }
    right.box(2,59,54,8,INK);right.text(35,60,"AE86",CYAN);
    right.box(4,61,4,3,GREEN);right.box(5,60,2,5,GREEN);right.dot(5,61,WHITE);right.dot(7,63,BLUE);
    right.tiles(o,0,0,56,72);
    // Extract the large original remaining-seconds glyphs without any
    // English label quads. Keep their spacing, shading and warning colors.
    for(int sec=0;sec<100;sec++){
        Pixels src(640*480,0);
        hud.seconds(src,sec);
        int x0=640,x1=0,y0=480,y1=0;
        for(int j=0;j<100;j++)for(int i=0;i<160;i++)if(src[j*640+i]>>24>40){
            x0=min(x0,i);x1=max(x1,i);y0=min(y0,j);y1=max(y1,j);
        }
        if(x1<=x0||y1<=y0)throw runtime_error("Missing TIME digits");
        Canvas t;t.header(1,"TIME");
        for(int j=0;j<15;j++)for(int i=0;i<49;i++){
            int r=0,b=0,n=0;
            for(int y=0;y<4;y++)for(int x=0;x<4;x++){
                int sx=(x0+x1+1)/2+((i-24)*4+x-2)*(y1-y0+1)/60;
                int sy=y0+(j*4+y)*(y1-y0+1)/60;
                if(sx<0||sx>=160)continue;
                unsigned c=src[sy*640+sx];
                if((c>>24)<45)continue;
                r+=(c>>16)&255;b+=c&255;n++;
            }
            if(n<4)continue;
            int col=INK;
            if(sec<=5){if(r>90*n)col=b>80*n?YELLOW:r>=220*n?ORANGE:RED;}
            else if(b>75*n)col=r>214*n?WHITE:r>130*n?LIGHT:GRAY;
            t.dot(i+2,j+9,col);
        }
        t.tiles(o,0,0,56,24);
    }
}
static void tach(ostream& o,const HUD& hud,unsigned type){
    const float maximum=type==3?12000.f:(8+type)*1000.f;
    const int thousands=int(maximum/1000);
    for(int i=0;i<=128;i++){
        Pixels src(640*480,0xff1f2630);
        hud.meter(src,type,i,maximum);
        Canvas t;
        for(int y=0;y<48;y++)for(int x=0;x<64;x++){
            double d=hypot(x-35.,y-34.);
            if(d>26.4)continue;
            int red=0,gray=0,bright=0;
            for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++){
                int sx=int(lround(552+(x-35)*2.84))+a,sy=int(lround(391+(y-34)*2.84))+b;
                unsigned c=src[640*sy+sx];int r=(c>>16)&255,g=(c>>8)&255;
                if(r>g+60)red++;
                if(g>130)gray++;
                if(g>200)bright++;
            }
            int v=d>25.6?INK:d>24.7?GRAY:d<=3.5?INK:FACE;
            // Retain the source tick marks. Replace numerals at 3x5 px.
            if(d>21.1&&d<25.5&&gray)v=bright>=2?WHITE:LIGHT;
            if(d>21.1&&red)v=red>=2?RED:CRIMSON;
            if(d<=21.1&&red>1)v=RED;
            t.dot(x,y,v);
        }
        for(int k=0;k<=thousands;k++){
            double phi=(144+252.0*k/thousands)*3.141592653589793/180;
            int x=lround(35+18*cos(phi)),y=lround(34+18*sin(phi));
            if(k<10)t.text(x-1,y-2,to_string(k),WHITE);
            else{
                // The tens column is always 1. Keep this group within five pixels.
                t.box(x-2,y-2,1,5,WHITE);
                t.text(x,y-2,to_string(k-10),WHITE);
            }
        }
        // Keep the needle readable over the small counter numbers.
        double phi=(144+252*i/128.)*3.141592653589793/180;
        for(int j=-5;j<=48;j++){
            int x=lround(35+j*.5*cos(phi)),y=lround(34+j*.5*sin(phi));
            if(y<48)t.dot(x,y,RED);
        }
        t.dot(35,34,ORANGE);
        t.tiles(o,0,0,64,48);
    }
}
// A separate nine-row speed face with a forward cant, and compact gear readout.
static const int speedFace[10][9]={
 {14,27,17,17,17,17,17,27,14},{2,6,14,6,6,6,6,6,6},
 {30,3,3,3,14,24,24,24,31},{30,3,3,3,14,3,3,3,30},
 {17,17,17,17,31,3,3,3,3},{31,24,24,24,30,3,3,3,30},
 {14,24,24,24,30,19,19,19,14},{31,3,3,6,6,12,12,12,12},
 {14,27,17,27,14,27,17,27,14},{14,19,19,19,15,3,3,3,14}};
static void readouts(ostream& o){
    Canvas face;
    for(int y=0;y<16;y++)for(int x=0;x<64;x++){
        double d=hypot(x-35.,y+14.);
        if(d<26.4)face.dot(x,y,d>25.6?INK:d>24.7?GRAY:FACE);
    }
    for(int j=0;j<15;j++){
        int x=10+(14-j)/6;int dx=j==0||j==14?2:j==1||j==13?1:0;
        face.box(x+dx,j,51-dx*2,1,INK);
        if(j&&j<14)face.box(x+1+dx,j,49-dx*2,1,j==1||j==13?AZURE:SLATE);
        if(j>=2&&j<13)face.box(x+2,j,47,1,INK);
    }
    face.text(36,7,"km/h",CYAN);face.box(52,2,1,11,BLUE);
    for(int speed=0;speed<256;speed++){
        Canvas c=face;
        for(int j=0,n=speed;j<3&&(j==0||n);j++,n/=10)
            for(int y=0;y<9;y++)for(int x=0;x<5;x++)
                if(speedFace[n%10][y]&(16>>x))c.dot(29-7*j+x+(8-y)/4,3+y,y<3?WHITE:CYAN);
        c.tiles(o,0,0,40,16);
    }
    for(int mode=0;mode<3;mode++)for(int gear=1;gear<=6;gear++){
        Canvas c=face;
        c.text(53,2,mode==1?"MT":"AT",CYAN);
        if(mode==2)c.text(48,2,"+",YELLOW);
        c.text(55,8,to_string(gear),WHITE);
        c.tiles(o,40,0,24,16);
    }
}
static void extension(ostream& o,const HUD& hud){
    Pixels src(640*480,0);
    hud.extension(src);
    int x0=640,x1=0,y0=480,y1=0;
    for(int j=0;j<480;j++)for(int i=0;i<640;i++)if(src[j*640+i]>>24>50){
        x0=min(x0,i);x1=max(x1,i);y0=min(y0,j);y1=max(y1,j);
    }
    if(x1<=x0||y1<=y0)throw runtime_error("Missing extension asset");
    // Re-letter the native banner at seven rows. Match its brightest ink
    // at each height and leave a clear column between adjacent letters.
    static const int font[][7]={
        {31,31,4,4,4,4,4}, {31,4,4,4,4,4,31}, {17,27,31,21,17,17,17},
        {31,16,16,30,16,16,31}, {17,17,10,4,10,17,17}, {17,25,25,21,19,19,17},
        {15,16,16,14,1,1,30}, {14,17,17,17,17,17,14}
    };
    const string chars="TIMEXNSO",banner="TIME EXTENSION";
    Canvas c;
    for(int pass=0;pass<2;pass++)for(int j=0;j<7;j++){
        int sy=y0+(2*j+1)*(y1-y0+1)/14,blue=0;
        for(int x=x0;x<=x1;x++){
            unsigned v=src[640*sy+x];
            if((v>>24)>110)blue=max(blue,int(v&255));
        }
        int col=blue>175?WHITE:blue>85?YELLOW:ORANGE;
        int x=6+(6-j)/3;
        for(char a:banner){
            if(a==' '){x+=5;continue;}
            int row=font[chars.find(a)][j];
            for(int k=0;k<5;k++)if(row&(16>>k)){
                if(pass)c.box(x+k,4+j,2,1,col);
                else c.box(x+k-1,3+j,4,4,INK);
            }
            x+=7;
        }
    }
    c.tiles(o,0,0,112,16);
}
int main(int argc,char**argv)try{
    if(argc!=3)throw runtime_error("Usage: pack_hud HOSTFS output.dat");
    HUD hud(string(argv[1])+"/model/game2d/game2d");
    ofstream o(argv[2],ios::binary);
    paletteAndFont(o);timers(o,hud);
    for(unsigned type=0;type<4;type++)tach(o,hud,type);
    readouts(o);extension(o,hud);
    if(!o.flush()||o.tellp()!=32+1920+1344+2016+100*672+4*129*1536+256*320+18*192+896)
        throw runtime_error("HUD bank layout mismatch");
    printf("Packed %ld bytes of HUD tiles\n",long(o.tellp()));return 0;
}catch(const exception& e){fprintf(stderr,"%s\n",e.what());return 1;}
