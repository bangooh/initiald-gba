#ifndef TOUR_DRIVER_PLATE_H
#define TOUR_DRIVER_PLATE_H

// Cache the three letters once per driver. Each projection keeps a blank
// column between characters, even at full lock on a ten-pixel plate.
static u8 driverInk[4][11][5];
static const char *condensedLetter(unsigned c){
    // Two-bit rows, with bit 1 on the left. Used only at sharp angles.
    static const char alpha[26][5]={
        "12333","23232","12221","23332","32323","32322","12233",
        "33233","31113","11132","32332","22223","33323","23331",
        "13332","33222","13331","33232","32123","32222","33332",
        "33321","32333","33133","33111","31123"
    };
    static const char digits[10][5]={
        "33333","13113","31223","31313","23311",
        "32313","22333","31111","33213","33313"
    };
    if(c>='A'&&c<='Z')return alpha[c-'A'];
    if(c>='0'&&c<='9')return digits[c-'0'];
    return c=='-'?"00300":c=='.'?"00002":"00000";
}

static void setDriverPlate(const char *name,const u16 font[64][5]){
    unsigned count=0;
    while(count<3&&name[count])count++;
    for(int k=0;k<4;k++){
        int limit=(11-k)/2;
        for(int i=0;i<11;i++)for(int y=0;y<5;y++)driverInk[k][i][y]=7;
        // At foreshortened widths, compress the outside letters first.
        int x=5-(count==3?limit:count==2?3:1);
        for(unsigned j=0;j<count;j++){
            unsigned c=(u8)name[j];
            if(c<32||c>95)c=' ';
            static const u8 thinFrom[3]={2,3,1};
            int thin=count==3 && k>=thinFrom[j];
            const char *rows=condensedLetter(c);
            for(int y=0;y<5;y++){
                unsigned bits=font[c-32][y];
                for(int i=0;i<3-thin;i++){
                    int on=thin?((rows[y]-'0')&(2>>i)):((bits>>(4*i))&2);
                    if(on)driverInk[k][x+i][y]=3;
                }
            }
            x+=4-thin;
        }
    }
}

static __attribute__((noinline)) void drawDriverPlate(unsigned model,unsigned pose){
    const u8 *centre=platePos[model][pose];
    int angle=pose>26?(int)pose-26:26-(int)pose;
    int k=(angle>=16)+(angle>=20)+(angle>=24);
    int start=5-(11-k)/2;
    for(int i=start;i<start+11-k;i++){
        unsigned x=centre[0]+i-5,y=centre[1]+plateTilt[pose][i]-2;
        const u8 *ink=driverInk[k][i];
        // All five samples stay in one tile column; move the pointer
        // by a tile stride only when the glyph crosses a tile edge.
        u8 *p=(u8*)row42(x>>3,y)+(x&7);
        int jump=(y&24)==24?2496:448;
        p[0]=ink[0];
        if((y&7)==7)p+=jump;
        p[8]=ink[1];
        if((y&7)==6)p+=jump;
        p[16]=ink[2];
        if((y&7)==5)p+=jump;
        p[24]=ink[3];
        if((y&7)==4)p+=jump;
        p[32]=ink[4];
    }
}
#endif
