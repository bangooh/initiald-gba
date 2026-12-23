// Build-time type. The title is still a single 240x160 BGR555 frame.
// Layout follows the original adv_newtitle 001 texture (bottom to top in VRAM).
static void type74(vector<Color>& dst){
    struct Glyph {char letter;int w;unsigned char bits[7];};
    // Compact face from letters.h, with a 7x7 copyright mark and comma.
    static constexpr Glyph face[]={
        {' ',2,{}},{'A',4,{6,9,15,9,9}},{'C',4,{7,8,8,8,7}},
        {'D',4,{14,9,9,9,14}},{'E',3,{7,4,6,4,7}},{'G',4,{7,8,11,9,7}},
        {'H',4,{9,9,15,9,9}},{'I',1,{1,1,1,1,1}},{'K',4,{9,10,12,10,9}},
        {'L',3,{4,4,4,4,7}},{'N',4,{9,13,11,9,9}},{'O',4,{6,9,9,9,6}},
        {'R',4,{14,9,14,10,9}},{'S',4,{7,8,6,1,14}},{'T',3,{7,2,2,2,2}},
        {'U',4,{9,9,9,9,6}},{'V',5,{17,17,10,10,4}},{'/',4,{1,1,2,4,8}},
        {'0',3,{7,5,5,5,7}},{'2',3,{6,1,2,4,7}},{'4',3,{5,5,7,1,1}},
        {'.',1,{0,0,0,0,1}},{',',2,{0,0,0,0,1,2}},
        {'v',5,{0,17,17,10,4}},{'8',3,{7,5,7,5,7}},
        {'@',7,{28,34,93,81,93,34,28}}
    };
    auto glyph=[](char c)->const Glyph&{
        for(const auto& g:face)if(g.letter==c)return g;
        throw runtime_error("Missing title glyph");
    };
    auto dot=[&](int x,int y,Color color){
        if(x<0||x>=240||y<0||y>=160)throw runtime_error("Title type outside LCD");
        dst[y*240+x]=color;
    };
    auto footer=[&](int y,const string& s,bool left=false){
        int width=-1;
        for(char c:s)width+=glyph(c).w+1;
        for(int pass=0;pass<2;pass++){
            int x=left?3:237-width;
            for(char c:s){
                const auto& g=glyph(c);
                for(int j=0;j<7;j++)for(int i=0;i<g.w;i++){
                    if(!(g.bits[j]&(1<<(g.w-i-1))))continue;
                    const int xx=x+i,yy=y+j-(c=='@');
                    if(pass)dot(xx,yy,{.94,.96,1.,1.});
                    else for(int u=-1;u<=1;u++)for(int v=-1;v<=1;v++)dot(xx+u,yy+v,{0,0,0,1});
                }
                x+=g.w+1;
            }
        }
    };
    footer(138,"@ SHUICHI SHIGENO/KODANSHA");
    footer(145,"ALL RIGHTS RESERVED.");
    footer(152,"@ SEGA ROSSO/SEGA, 2004");
    footer(152,"v 0.8.0",true);
    // Keep the italic, bold lettering inside the black ribbon.
    static constexpr unsigned char version[][5]={
        {51,51,51,30,12},{63,48,62,48,63},{62,51,62,54,51},{31,48,30,3,62},
        {63,12,12,12,63},{30,51,51,51,30},{51,59,63,55,51}
    };
    for(int c=0;c<7;c++)for(int j=0;j<5;j++)for(int i=0;i<6;i++)
        if(version[c][j]&(32>>i))dot(90+7*c+i+(4-j)/2,98+j,{.86,.87,.9,1.});
}
