// Native maker/car IDs remain independent of presentation order.
#ifdef S31_PANEL
#define garageIcon31(...) panelIcon31(screen,__VA_ARGS__)
#else
#define garageIcon31 menuIcon20
extern const u16 makerArt20[7][29*52],wordArt20[7][18*126],thumb20[35][24*48];
#endif
static int makeIndex20;
static u8 lastPaint20[35],lastModel20[7];
static int cyclePick(int current,int delta,int count);
static void initGarage20(void){
    for(int i=0;i<35;i++)lastPaint20[i]=0;
    for(int i=0;i<7;i++)lastModel20[i]=0;
    int model=draft.model,maker=makerOf20[model];
    for(int i=0;i<7;i++)if(makerOrder20[i]==maker)makeIndex20=i;
    for(int i=0;i<makerCounts20[maker];i++)if(roster20[maker][i]==model)lastModel20[maker]=i;
    lastPaint20[model]=draft.paint;
}
static void moveMake20(int delta){
    makeIndex20=cyclePick(makeIndex20,delta,7);
    int maker=makerOrder20[makeIndex20];
    draft.model=roster20[maker][lastModel20[maker]];
    draft.paint=lastPaint20[draft.model];
}
static void moveCar20(int hit){
    int maker=makerOf20[draft.model];
    int h=!!(hit&RIGHT)-!!(hit&LEFT),v=!!(hit&UP)-!!(hit&DOWN);
    lastModel20[maker]=cyclePick(lastModel20[maker],h,makerCounts20[maker]);
    draft.model=roster20[maker][lastModel20[maker]];
    draft.paint=cyclePick(lastPaint20[draft.model],v,carsInfo20[draft.model].colors);
    lastPaint20[draft.model]=draft.paint;
}
static void menuIcon20(const u16 *art,int w,int h,int cx,int cy,int width,int height){
    int dx=(w<<16)/width,dy=(h<<16)/height;
    for(int j=0,v=dy/2;j<height;j++,v+=dy){
        const u16 *src=art+(v>>16)*w;
        u16 *dst=screen+(cy-height/2+j)*240+cx-width/2;
        for(int i=0,u=dx/2;i<width;i++,u+=dx)if(src[u>>16]<32768)dst[i]=src[u>>16];
    }
}
static int fitFace20(const char *s,int width){
    return textRun(0,0,s,HEAVY,-1)<=width?HEAVY:textRun(0,0,s,NORMAL,-1)<=width?NORMAL:SMALL;
}
static void modelLabel20(int cx,int y,int model,int width){
    const char *t=carsInfo20[model].name;
    int face=fitFace20(t,width);
    centerText(cx,y+(face==SMALL),t,face,TEXT);
}
static void garageKeys20(int carPage){
    fillBox(0,142,240,18,INK);fillBox(0,142,240,1,ICE);
    keyPrompt(5,147,"L/R",carPage?"CAR":"MAKE",SEA);
    if(carPage)keyPrompt(62,147,"U/D","COLOR",SEA);
    else keyPrompt(62,147,"SELECT","VIEW",SEA);
    keyPrompt(136,147,"A","OK",RED);keyPrompt(184,147,"B","BACK",EDGE);
}
static void makerPage20(void){
    int maker=makerOf20[draft.model],count=makerCounts20[maker];
    fillBox(0,24,240,118,NAVY);
    for(int i=-3;i<=3;i++){
        int id=makerOrder20[(makeIndex20+7+i)%7];
        int x=120+i*32+(i>0?8:i<0?-8:0);
        if(!i){
            fillBox(x-23,25,46,31,RED);
            borderBox(x-23,25,46,31,GOLD);
            fillBox(x-21,27,42,27,RGB5(7,12,20));
        }else fillBox(x-15,29,30,24,SHADE);
        garageIcon31(makerArt20[id],52,29,x,41,i?28:40,i?16:23);
    }
    audioPump(1);
    fillBox(0,58,240,18,SEA);
    fillBox(0,58,132,18,32767);
    garageIcon31(wordArt20[maker],126,18,66,67,126,18);
    char n[]="0 MODELS";n[0]+=count;
    centerText(186,64,count==1?"1 MODEL":n,HEAVY,TEXT);
    fillBox(130,79,105,60,SHADE);
    // Five rows per column leave room for the nine-car Nissan catalogue.
    for(int i=0;i<count;i++){
        int id=roster20[maker][i],x=133+(i/5)*50,y=82+(i%5)*11;
        int pick=id==draft.model;
        if(pick)fillBox(x,y-1,49,10,SEA);
        textRun(x+4,y+1,carsInfo20[id].code,NORMAL,pick?GOLD:ICE);
    }
    drawCar20(draft.model,draft.paint,65,104,102);
    modelLabel20(65,132,draft.model,124);
    garageKeys20(0);
}
static void vehiclePage20(void){
    int model=draft.model, maker=makerOf20[model],count=makerCounts20[maker];
    const Car20 *info=&carsInfo20[model];
    int pick=lastModel20[maker],visible=count>4?4:count;
    int first=clamp(pick-1,0,count-visible);
    fillBox(0,24,240,118,NAVY);
    fillBox(0,24,240,30,INK);
    garageIcon31(makerArt20[maker],52,29,21,39,37,21);
    for(int i=0;i<visible;i++){
        int active=first+i==pick,x=43+i*49;
        fillBox(x,25,48,28,active?SEA:SHADE);
        if(active)borderBox(x,25,48,28,GOLD);
        garageIcon31(thumb20[roster20[maker][first+i]],48,24,x+24,39,active?46:34,active?23:17);
    }
    audioPump(1);
    fillBox(0,54,240,1,SEA);
    fillBox(0,55,152,72,RGB5(5,8,13));
    for(int j=0;j<13;j++)fillBox(0,56+j*5,152,1,RGB5(5+j/4,8+j/4,14+j/5));
    drawCar20(model,draft.paint,75,91,134);
    char pos[]="1 / 1";pos[0]+=pick;pos[4]+=count-1;
    textRun(157,60,info->code,HEAVY,TEXT);
    textRun(157,73,info->drive,HEAVY,ICE);
    rightText(209,74,pos,SMALL,MUTED);
    fillBox(157,86,53,1,SEA);
    textRun(157,94,"BODY COLOR",SMALL,ICE);
    textRun(157,105,paintName20(model,draft.paint),HEAVY,GOLD);
    for(int j=0;j<(int)info->colors;j++){
        int y=91+((int)info->colors-1-2*j)*4;
        fillBox(220,y-3,13,6,paintSwatch20(model,j));
        if(j==draft.paint){
            borderBox(218,y-4,17,8,GOLD);
            textRun(212,y-2,">",SMALL,GOLD);
        }else borderBox(219,y-4,15,8,EDGE);
    }
    fillBox(0,127,240,15,SEA);
    textRun(7,131,"<",HEAVY,GOLD);rightText(233,131,">",HEAVY,GOLD);
    modelLabel20(120,131,model,196);
    garageKeys20(1);
}
