// The small labels and the main face are drawn separately at native resolution.
// Rows run from top to bottom. No tile grid, smoothing or host fonts are needed.
typedef struct {u8 advance, row[7], smallWidth, small[5];} MenuGlyph;
static const MenuGlyph menuAlphabet[96]={
#define GL(ch,unit,wide,narrow,tiny) [ch-32]={unit,wide,narrow,tiny}
#define ROW(...) {__VA_ARGS__}
GL('&',5,ROW(12,18,20,8,21,18,13),4,ROW(6,8,5,10,7)),
GL(39,1,ROW(1,1,1,0,0,0,0),1,ROW(1,1,0,0,0)),
GL('A',5,ROW(14,27,17,17,31,17,17),4,ROW(6,9,15,9,9)),
GL('B',5,ROW(30,17,17,30,17,17,30),4,ROW(14,9,14,9,14)),
GL('C',5,ROW(15,16,16,16,16,16,15),4,ROW(7,8,8,8,7)),
GL('D',5,ROW(28,18,17,17,17,18,28),4,ROW(14,9,9,9,14)),
GL('E',4,ROW(15,8,8,14,8,8,15),4,ROW(15,8,14,8,15)),
GL('F',4,ROW(15,8,8,14,8,8,8),4,ROW(15,8,14,8,8)),
GL('G',5,ROW(15,16,16,23,17,17,15),4,ROW(7,8,11,9,7)),
GL('H',5,ROW(17,17,17,31,17,17,17),4,ROW(9,9,15,9,9)),
GL('I',3,ROW(7,2,2,2,2,2,7),1,ROW(1,1,1,1,1)),
GL('J',4,ROW(7,1,1,1,1,9,6),3,ROW(1,1,1,5,2)),
GL('K',5,ROW(17,18,20,24,20,18,17),4,ROW(9,10,12,10,9)),
GL('L',4,ROW(8,8,8,8,8,8,15),3,ROW(4,4,4,4,7)),
GL('M',5,ROW(17,27,27,21,17,17,17),5,ROW(17,27,21,17,17)),
GL('N',5,ROW(17,25,25,21,19,19,17),4,ROW(9,13,11,9,9)),
GL('O',5,ROW(14,17,17,17,17,17,14),4,ROW(6,9,9,9,6)),
GL('P',5,ROW(30,17,17,17,30,16,16),4,ROW(14,9,14,8,8)),
GL('Q',5,ROW(14,17,17,17,21,18,13),4,ROW(6,9,9,10,5)),
GL('R',5,ROW(30,17,17,30,20,18,17),4,ROW(14,9,14,10,9)),
GL('S',5,ROW(15,16,16,14,1,1,30),4,ROW(7,8,6,1,14)),
GL('T',5,ROW(31,4,4,4,4,4,4),3,ROW(7,2,2,2,2)),
GL('U',5,ROW(17,17,17,17,17,17,14),4,ROW(9,9,9,9,6)),
GL('V',5,ROW(17,17,17,17,10,10,4),5,ROW(17,17,17,10,4)),
GL('W',5,ROW(17,17,17,21,21,27,17),5,ROW(17,17,21,21,10)),
GL('X',5,ROW(17,17,10,4,10,17,17),5,ROW(17,10,4,10,17)),
GL('Y',5,ROW(17,17,10,4,4,4,4),3,ROW(5,5,2,2,2)),
GL('Z',5,ROW(31,1,2,4,8,16,31),4,ROW(15,1,6,8,15)),
GL('0',5,ROW(14,17,19,21,25,17,14),3,ROW(7,5,5,5,7)),
GL('1',4,ROW(2,6,2,2,2,2,7),3,ROW(2,6,2,2,7)),
GL('2',5,ROW(30,1,1,14,16,16,31),3,ROW(6,1,2,4,7)),
GL('3',5,ROW(30,1,1,14,1,1,30),3,ROW(6,1,2,1,6)),
GL('4',5,ROW(2,6,10,18,31,2,2),3,ROW(5,5,7,1,1)),
GL('5',5,ROW(31,16,16,30,1,1,30),3,ROW(7,4,6,1,6)),
GL('6',5,ROW(14,16,16,30,17,17,14),3,ROW(3,4,7,5,7)),
GL('7',5,ROW(31,1,2,4,8,8,8),3,ROW(7,1,2,2,2)),
GL('8',5,ROW(14,17,17,14,17,17,14),3,ROW(7,5,7,5,7)),
GL('9',5,ROW(14,17,17,15,1,1,14),3,ROW(7,5,7,1,6)),
GL(' ',3,ROW(0),2,ROW(0)),
GL('.',1,ROW(0,0,0,0,0,0,1),1,ROW(0,0,0,0,1)),
GL(':',1,ROW(0,1,0,0,0,1,0),1,ROW(0,1,0,1,0)),
GL('/',4,ROW(1,1,2,2,4,4,8),3,ROW(1,1,2,4,4)),
GL('-',4,ROW(0,0,0,15,0,0,0),3,ROW(0,0,7,0,0)),
GL('+',5,ROW(0,4,4,31,4,4,0),3,ROW(0,2,7,2,0)),
GL('?',5,ROW(14,17,1,2,4,0,4),3,ROW(6,1,2,0,2)),
GL('<',4,ROW(1,2,4,8,4,2,1),3,ROW(1,2,4,2,1)),
GL('>',4,ROW(8,4,2,1,2,4,8),3,ROW(4,2,1,2,4))
#undef GL
#undef ROW
};
enum {SMALL, NORMAL, HEAVY, DISPLAY_FACE};
// Keep one ARM implementation for the menu and overlays.
#if defined(__arm__) && !defined(TOUR_LARGE_MENU37)
__attribute__((noinline))
#endif
static int textRun(int x,int y,const char *s,int face,int ink){
    int start=x;
    int k=face==DISPLAY_FACE?2:1,thick=face==HEAVY,sz=face==SMALL?5:7;
    while(*s){
        int c=(unsigned char)*s++ - 32;
        const MenuGlyph *g=&menuAlphabet[(unsigned)c<96?c:0];
        int w=face==SMALL?g->smallWidth:g->advance;
        if(ink>=0) for(int r=0;r<sz;r++){
            unsigned bits=face==SMALL?g->small[r]:g->row[r];
            int yy=y+r*k,xx=x+(k==2?(6-r)/2:0);
            for(int i=0;i<w;i++)if(bits&(1u<<(w-i-1))){
                for(int dy=0;dy<k;dy++){
                    int pos=(yy+dy)*240+xx+i*k;
                    if((unsigned)(yy+dy)<160 && (unsigned)(xx+i*k)<239){
                        screen[pos]=(u16)ink;
                        if(k==2||thick)screen[pos+1]=(u16)ink;
                    }
                }
            }
        }
        x+=(w+1)*k+thick;
    }
    return x-start-k;
}
// Keep one ARM implementation for the menu and overlays.
#if defined(__arm__) && !defined(TOUR_LARGE_MENU37)
__attribute__((noinline))
#endif
static void centerText(int x,int y,const char *s,int face,int ink){
    int w=textRun(0,0,s,face,-1);
    textRun(x-(w>>1),y,s,face,ink);
}
// Keep one ARM implementation for the menu and overlays.
#if defined(__arm__) && !defined(TOUR_LARGE_MENU37)
__attribute__((noinline))
#endif
static void rightText(int x,int y,const char *s,int face,int ink){
    textRun(x-textRun(0,0,s,face,-1),y,s,face,ink);
}
