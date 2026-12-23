// Offline Akina sign packer. Input = original mip0 RGBA texture bytes.
// No image library or run-time renderer changes. Each panel and its support
// share one 4bpp OBJ. Source U wraps, V is in [-1,0] and wraps through 0.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
typedef struct {uint8_t r,g,b,a;} Pixel;
static Pixel src[131][32*64],pal[2][16];
static uint8_t gfx[1024][32],mark[1024];
static int tile,bank,w,h;
static void begin(int num,int p,int width,int height){
    tile=num;bank=p;w=width;h=height;
    for(int i=num;i<num+w*h/64;i++){assert(!mark[i]);mark[i]=1;}
}
static void dot(int x,int y,int ink){
    assert(x>=0&&x<w&&y>=0&&y<h&&ink<16);
    uint8_t *q=&gfx[tile+(y/8)*(w/8)+x/8][y%8*4+x%8/2];
    *q=(*q&(x&1?15:240))|(ink<<(x&1?4:0));
}
static int closest(int r,int g,int b,int lo,int hi){
    int which=lo,min=1000000;
    for(int i=lo;i<=hi;i++){
        Pixel p=pal[bank][i];
        int d=(p.r-r)*(p.r-r)+2*(p.g-g)*(p.g-g)+(p.b-b)*(p.b-b);
        if(d<min){which=i;min=d;}
    }
    return which;
}
static int sample(int id,int x,int y,int size,int rotate,int alt){
    int red=0,green=0,blue=0,n=0;
    for(int j=0;j<4;j++)for(int i=0;i<4;i++){
        double a=(x+(i+.5)/4)/size-.5,b=(y+(j+.5)/4)/size-.5;
        double u=a,v=-b;
        if(rotate){
            u=a+b;v=a-b;
            if(alt){u=-a-b;v=-a+b;}
        }
        if(fabs(u)>.5||fabs(v)>.5)continue;
        const int texw=id==130?64:32;
        int sx=(int)((.5+u)*texw),sy=(int)((.5+v)*32);
        Pixel p=src[id][(sy&31)*texw+(sx&(texw-1))];
        red+=p.r;green+=p.g;blue+=p.b;n++;
    }
    if(!n)return 0;
    if(id==86||id==118)return closest(red/n,green/n,blue/n,1,4);
    // Retain the black pictogram under the 4bpp quantization.
    if(id>=119&&id<=123&&red/n<pal[0][9].r-21)return 5;
    return closest(red/n,green/n,blue/n,5,15);
}
static void stem(int x,int from){
    for(int y=from;y<h;y++){
        dot(x,y,3);
        if(h>=16)dot(x-1,y,2);
    }
}
static void diamond(int num,int size,int id,int alt){
    int d=size==32?12:size==16?6:4;
    begin(num,0,size>16?16:8,size);
    stem(w/2,d/2);
    for(int y=0;y<d;y++)for(int x=0;x<d;x++){
        if(abs(2*x+1-d)+abs(2*y+1-d)>d)continue;
        dot(x+(w-d)/2,y,sample(id,x,y,d,1,alt));
    }
}
static void disc(int id,int left,int top,int d,int mirror){
    for(int y=0;y<d;y++)for(int x=0;x<d;x++){
        int a=x*2+1-d,b=y*2+1-d;
        if(a*a+b*b>d*d)continue;
        int sx=mirror?d-1-x:x;
        int ink=sample(id,sx,y,d,0,0);
        if((id==87||id==88||id==89||id==90||id==93)
           && a*a+b*b>=(d-2)*(d-2))ink=12;
        // At 8 px a direct average leaves fewer than 4 px for both
        // numerals. Rehint the original blue 30/40 lettering at this mip.
        if((id==89||id==90)&&d==8&&sx>=1&&sx<=6&&y>=2&&y<=6){
            int stroke;
            if(sx>=4) stroke=sx==4||sx==6||y==2||y==6; // 0
            else if(id==89) stroke=sx==2||(sx==1&&y%2==0); // 3
            else stroke=(sx==1&&y<=4)||(sx==2&&y>=4); // 4
            ink=stroke?5:10;
        }
        dot(left+x,top+y,ink);
    }
}
static void stack(int num,int size,int a,int b,int c){
    begin(num,1,8,size);
    stem(4,1);
    if(size==32){
        disc(a,0,0,8,0);
        disc(b,1,9,6,0);
        if(c)disc(c,1,16,6,0);
        for(int x=2;x<6;x++)dot(x,8,a==86?2:x==2||x==5?12:4);
    }else if(size==16){
        disc(a,2,0,4,0);
        disc(b,2,4,4,0);
        if(c)disc(c,2,8,4,0);
    }else{
        disc(a,3,0,2,0);
        disc(b,3,2,2,0);
    }
}
// Akina overhead assembly. Six texels per metre at native size.
// The beam and the lower plate keep separate anchors. Bake the driving
// orientation into each plate so matrix 0 never reflects a speed limit.
static void arm(int num,int size,int reverse){
    int x=7;
    if(size==32){
        begin(num,1,32,8);
        for(int u=reverse?3:4;u<=28;u++)dot(u,4,2);
        for(int i=0;i<4;i++){dot(reverse?8-i:24+i,4+i,3);dot(reverse?7-i:25+i,4+i,2);}
        disc(reverse?89:86,reverse?25:1,1,6,0);
        disc(87,reverse?18:8,1,6,0);
        begin(reverse?734:732,1,8,16);
        disc(reverse?88:86,1,1,6,0);
        if(!reverse){
            begin(724,1,8,32);
            for(int y=0;y<32;y++)dot(4,y,3);
        }
        return;
    }
    begin(num,1,8,size);
    if(size==16){
        stem(x,5);
        for(int i=0;i<w;i++){dot(i,4,2);if(i>=2&&i<=5)dot(i,5,3);}
        disc(reverse?89:86,0,3,2,reverse);
        disc(87,2,3,2,reverse);
        disc(reverse?88:86,6,6,2,reverse);
    }else{
        stem(5,3);for(int i=2;i<=5;i++)dot(i,2,2);
    }
}
// Material 130 occurs on thin crossed supports, not circular speed signs.
// 0.56 m span, 0.96 m leg height, bar at 0.48 m. No longitudinal rails.
static void frame(int num,int size){
    begin(num,0,8,size);
    for(int y=0;y<size;y++){
        int delta=((size==16?3:1)*y+size/2)/size;
        int ink=sample(130,y,1,size,0,0);
        dot(3-delta,y,ink);dot(4+delta,y,ink);
        if(size==16&&delta){dot(4-delta,y,6);dot(3+delta,y,6);}
    }
    for(int i=2;i<6;i++)dot(i,size/2,11);
}
static void palette(int snow){
    static const int colors[2][16]={
        {0,0x484448,0x787880,0xb8b8bc,0xf0ecf0,0x241806,0x4c2e08,0x684408,
           0x845008,0xa06008,0xbc7400,0xd88808,0xe89c10,0xf4b418,0xf8c830,0xffdc70},
        {0,0x484448,0x808088,0xc0c0c4,0xf0ecf0,0x183880,0x3064b0,0x7094c4,
           0xacc0e0,0xd0d8ec,0xfffcf8,0x9c180c,0xc02414,0xe04c38,0xf09078,0xf8bcb0}
    };
    for(int p=0;p<2;p++)for(int i=1;i<16;i++){
        int c=colors[p][i],r=c>>16,g=(c>>8)&255,b=c&255;
        if(snow){
            r=(r*6+235*3)/9;g=(g*6+240*3)/9;b=(b*6+255*3)/9;
        }
        pal[p][i]=(Pixel){r,g,b,255};
    }
}
int main(int argc,char **argv){
    assert(argc==4);
    int ids[]={86,87,88,89,90,91,93,118,119,120,121,122,123,130};
    for(unsigned j=0;j<sizeof(ids)/sizeof(*ids);j++){
        int id=ids[j],width=id==130?64:32;
        char name[1024];snprintf(name,sizeof name,"%s/%s-%d-%d.rgba",argv[1],argv[2],id,width);
        FILE *f=fopen(name,"rb");assert(f);
        assert(fread(src[id],4,32*width,f)==(size_t)(32*width));
        assert(fgetc(f)==EOF);fclose(f);
    }
    palette(!strcmp(argv[2],"k_df3"));
    for(int i=0;i<5;i++)diamond(640+8*i,32,119+i,0);
    diamond(680,16,119,0);diamond(682,8,119,0);
    diamond(704,32,118,0);diamond(712,32,120,1);
    arm(720,32,0);arm(728,32,1);
    stack(736,32,90,88,0);stack(740,32,90,87,0);
    stack(744,32,90,88,87);stack(748,32,89,88,0);
    diamond(752,16,118,0);diamond(754,8,118,0);
    frame(755,16);
    stack(931,32,89,93,0);stack(935,32,91,87,0);
    stack(939,32,86,86,0);stack(943,32,86,86,86);
    frame(947,8);
    stack(948,16,90,88,0);stack(950,16,90,88,87);
    stack(952,16,86,86,0);stack(954,16,86,86,86);
    stack(956,8,90,88,0);stack(957,8,86,86,0);
    arm(958,16,0);arm(960,16,1);arm(962,8,0);
    FILE *f=fopen(argv[3],"wb");assert(f);
    for(int i=0;i<1024;i++){
        assert(mark[i]==((640<=i&&i<683)||(704<=i&&i<757)||(931<=i&&i<963)));
        if(mark[i])assert(fwrite(gfx[i],1,32,f)==32);
    }
    for(int night=0;night<2;night++)for(int p=0;p<2;p++)for(int i=1;i<=15;i++){
        Pixel c=pal[p][i];
        // As in atlas.py, preserve reflector brightness at night.
        int r=night?(c.r*74+50)/100+3:c.r;
        int g=night?(c.g*75+50)/100+3:c.g;
        int b=night?(c.b*82+50)/100+3:c.b;
        unsigned color=(r>>3)|((g>>3)<<5)|((b>>3)<<10);
        fputc(color&255,f);fputc(color>>8,f);
    }
    assert(!ferror(f)&&!fclose(f));
}
