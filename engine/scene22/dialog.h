#ifndef DIALOG22_H
#define DIALOG22_H
#include "scripts.h"
#ifndef SCENE22_STAGE
#define SCENE22_STAGE 0
#endif
#ifndef SCENE22_PACKAGE
#define SCENE22_PACKAGE 0
#endif

// Sources: Native/src/main.cpp, original_legend_return.cpp,
// original_bunta_visit.cpp. Resolve the result kind only after settle19().
static int selectScript22(int after){
    if(mode19==CHALLENGE){
        unsigned track=courseId/2;
        // In Snow, only openings and wins read Akina's level. R20 keeps no
        // independent Snow loss level. The native table itself aliases Akina.
        unsigned level=after?starsAt(slot19):level19;
        if(track==8){track=3;if(after&&rival.win<=0)level=0;}
        return 310+track*48+level+(after?(rival.win>0?16:32):0);
    }
    int lost=loss19(enemy19);
    unsigned mask=1u<<enemy19;
    int col;
    if(!after)col=(cleared19&mask)?2:lost?1:0;
    else if(rival.win>0)col=(twice19&mask)?5:lost?4:3;
    else col=timeUp?9:(cleared19&mask)?8:lost==1?6:7;
    return enemy19*10+col;
}

// Byte-pair decoder, maximum compiled tree depth is checked by generate.py.
typedef struct {
    const u8 *pc;
    int depth,skip,speaker,finished,frames,cheer;
    u8 stack[24],flags[128];
    char phrase[224];
} Talk22;
static int token22(Talk22 *s){
    int v=s->depth?s->stack[--s->depth]:*s->pc++;
    while(v>=96){
        int b=2*(v-96);s->stack[s->depth++]=pairs22[b+1];v=pairs22[b];
    }
    return v;
}
static int starsFor22(int track){
    // Native slots 4/5 are Happogahara/Irohazaka. The menu swaps them.
    return starsAt(track==4?5:track==5?4:track);
}
static int rule22(int cmd,int n,int cheer){
    switch(cmd){
        case 'B':return draft.model==n;
        case 'V':return (cleared19>>n)&1;
        case 'Y':return !((cleared19>>n)&1);
        case 'L':return loss19(n)!=0;
        case 'H':return ((cleared19>>n)&1)||loss19(n);
        case 'F':return !((cleared19>>n)&1)&&!loss19(n);
        case 'T':return SCENE22_STAGE==n;
        case 'O':return SCENE22_STAGE>=n;
        case '[':return SCENE22_PACKAGE==n;
        case 'G':return cheer==n;
        case '(':return draft.paint==n;
        case '@':case '{':{
            unsigned f=groups22[2*n],count=groups22[2*n+1];
            unsigned mask=((1u<<count)-1)<<f;
            return ((cleared19&mask)==mask)==(cmd=='@');
        }
        case '/':return starsFor22(n)>14;
        case '+':return starsFor22(n)<=14;
        case 'Q':case 'Z':{
            int count=0;for(unsigned left=cleared19&0x1fffffffu;left;left&=left-1)count++;
            return cmd=='Q'?count>=n:count==n;
        }
        // The native dialog has optional card/event fields that a new
        // profile leaves at zero. It reads these apart from the star level.
        case 'S':case 'I':case 'A':case '$':case '<':return n==0;
    }
    return 0;
}
static void branch22(Talk22 *s,int cmd,int n){
    if(s->skip){if(cmd==s->skip)s->skip=0;return;}
    if(cmd=='X'){if(n==63)s->flags['B']=1;else if(draft.model==n)s->flags['B']=0;return;}
    if(cmd=='J'){if(n)s->skip='j';return;}
    if((cmd>='a'&&cmd<='z')||cmd=='!'||cmd=='}'||cmd==')'||cmd=='#'||cmd==']'||cmd=='-'||cmd=='>'||cmd=='|')return;
    int slot=cmd=='{'?'@':cmd;
    if(n!=63){if(rule22(cmd,n,s->cheer))s->flags[slot]=1;return;}
    if(!s->flags[slot]){
        int end=cmd>='A'&&cmd<='Z'?cmd+32:cmd=='@'?'!':cmd=='{'?'}':cmd=='('?')':cmd=='$'?'#':
                cmd=='['?']':cmd=='+'?'-':cmd=='<'?'>':'|';
        s->skip=end;
    }
    s->flags[slot]=0;
}
static int phrase22(Talk22 *s){
    int length=0;s->frames=0;
    while(!s->finished){
        int c=token22(s);
        if(!c){s->finished=1;break;}
        if(c==6){
            int cmd=token22(s)*16;cmd+=token22(s);
            int arg=token22(s);branch22(s,cmd,arg);continue;
        }
        if(c==2||c==3){
            int n=token22(s);
            if(!s->skip){
                if(c==2)s->speaker=n;
                else s->frames+=n?5*n:4*length+40;
            }
            continue;
        }
        if(s->skip)continue;
        if(c==1){if(length)break;s->frames=0;continue;}
        char one[2]={(char)c,0};
        const char *val=c==4?carWords22[draft.model]:c==5?draft.name:one;
        while(*val){
            char v=*val++;
            if(v==' '&&(!length||s->phrase[length-1]==' '))continue;
            if(length<(int)sizeof(s->phrase)-1)s->phrase[length++]=v;
        }
    }
    if(length&&s->phrase[length-1]==' ')--length;
    s->phrase[length]=0;
    s->frames=clamp(s->frames+2*length,88,430);
    return length;
}
static const char *speaker22(int slot){
    if(mode19==CHALLENGE)return "BUNTA";
    int first=who22[enemy19*2],count=who22[enemy19*2+1];
    if(!count)return opponent19();
    const char *name=speakers22[first+(slot<count?slot:0)];
    if(name[0]=='E'&&name[1]=='R'&&name[2]=='R')return opponent19();
    return name;
}

#ifndef SCENE22_PARSER_ONLY
// Use the existing 7-row menu face with three punctuation glyphs required
// by the English scripts. Reflow within the speech window, never truncate.
static int letter22(int x,int y,int c,int ink){
    static const MenuGlyph extra[]={
        {1,{1,1,1,1,1,0,1},0,{0}},
        {2,{0,0,0,0,0,1,2},0,{0}},
        {5,{25,26,2,4,8,11,19},0,{0}}
    };
    const MenuGlyph *g=c=='!'?extra:c==','?extra+1:c=='%'?extra+2:&menuAlphabet[c-32];
    if(ink>=0)for(int j=0;j<7;j++){
        unsigned bits=g->row[j];
        for(int k=0;k<g->advance;k++)if(bits&(1u<<(g->advance-1-k)))screen[(j+y)*240+k+x]=(u16)ink;
    }
    return g->advance+1;
}
static const char *lines22(const char *p){
    for(int j=0;j<3&&*p;j++){
        const char *q=p,*space=0;int width=0;
        while(*q){
            if(*q==' ')space=q;
            width+=letter22(0,0,*q,-1);if(width>220)break;
            q++;
        }
        if(*q&&space&&space>p)q=space;
        int x=10;while(p<q)x+=letter22(x,107+j*11,*p++,TEXT);
        while(*p==' ')p++;
    }
    return p;
}
static void backdrop22(void){
    int id=backId22[mode19==CHALLENGE?62+courseId/2:2*enemy19+!!rainMode];
    const u16 *palette=backPal22+16*id;
    const u8 *pic=backTiles22+960*id;
    for(int j=0;j<24;j++){
        u16 *dst=screen+(24+3*j)*240;
        for(int i=0;i<40;i++){
            unsigned idx=*pic++;
            u16 a=palette[idx&15],b=palette[idx>>4];
            for(int z=0;z<=480;z+=240){
                dst[z]=dst[z+1]=dst[z+2]=a;
                dst[z+3]=dst[z+4]=dst[z+5]=b;
            }
            dst+=6;
        }
        if(j==11)audioPump(1);
    }
}
static void frame22(int after){
    taHeader(after?(timeUp?"TIME UP":rival.win>0?"YOU WIN":"YOU LOSE"):"VS BATTLE",ACTIVE.caption,after);
    backdrop22();
    face19(enemy19,8,28);
    fillBox(62,29,102,13,INK);fillBox(62,29,3,13,RED);
    int face=textRun(0,0,opponent19(),HEAVY,-1)<=92?HEAVY:SMALL;
    textRun(69,face==SMALL?33:32,opponent19(),face,TEXT);
    fillBox(62,42,63,11,SEA);textRun(69,45,model19(),SMALL,GOLD);
    audioPump(1);
    drawCar20(draft.model,draft.paint,182,60,92);
    fillBox(133,83,103,12,INK);fillBox(233,83,3,12,ICE);
    textRun(138,86,draft.name,SMALL,TEXT);
    rightText(229,86,carsInfo20[draft.model].code,SMALL,ICE);
    keyPrompt(8,146,"START","SKIP",SEA);
    keyPrompt(174,146,"A","NEXT",RED);
}
// Zero on a bypass keeps the preloading deadline and test launch tick unchanged.
static int playDialog22(int after,int pageID,const u8 *script){
    if((mode19!=STREET&&mode19!=CHALLENGE)||(prev&START))return 0;
    Talk22 s;
    s.pc=script;
    s.depth=s.skip=s.speaker=s.finished=0;
    s.cheer=((taSeed*0x41c64e6du+12345u)>>16&32767u)%7;
    for(int i=0;i<128;i++)s.flags[i]=0;
    if(!phrase22(&s))return 0;
#if defined(DUSK_AUDIO) && PRE_BUNTA31
    // Only a visible Bunta opening owns cue 33. Held START and direct
    // starts retain the existing page bypass and loading deadline.
    if(!after && mode19==CHALLENGE && pageID==192)menuAudio(M_BUNTA33);
#endif
    frame22(after);
    int pages=0;
    do{
        const char *p=s.phrase;
        do{
            fillBox(0,96,240,45,NAVY);
            fillBox(0,96,240,1,ICE);
            fillBox(6,91,104,13,s.speaker?SEA:RED);
            textRun(10,94,speaker22(s.speaker),HEAVY,TEXT);
            p=lines22(p);
            taPresent(screen,pageID);pages++;
            int limit=*p?220:s.frames;
            for(int t=0;t<limit;t++){
                blank();int hit=taButtons();
                if(hit&START)return 1;
                if(hit&A)break;
            }
        }while(*p);
    }while(phrase22(&s));
    return pages>0;
}
static int rivalScene22(int after){
    if(mode19!=STREET&&mode19!=CHALLENGE)return 0;
    return playDialog22(after,192+after,story22+start22[selectScript22(after)]);
}
#endif
#endif
