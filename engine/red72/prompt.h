// Raster DMA is stopped. Borrow the bottom 12 display rows and restore them.
static u16 strip72[12*240];
static void notice72(const char *s,int ink){
    volatile u16 *v=(volatile u16*)VR(148*480);
    for(int j=0;j<240*12;j++)v[j]=j<240?ink:INK;
    int x=120-(textRun(0,0,s,NORMAL,-1)>>1);
    for(;*s;s++){
        const MenuGlyph *g=menuAlphabet+*s-32;
        for(int y=0;y<7;y++)for(int i=0;i<g->advance;i++)
            if((g->row[y]>>(g->advance-1-i))&1)
                v[240*(y+3)+x+i]=ink;
        x+=g->advance+1;
    }
}
static __attribute__((noinline)) void sync72(int boot){
    if(offline72||(!boot&&!dirty72))return;
    if(boot && red72io(0))return;
    u16 screenMode=DISPLAY,blend=REG(0x50),bg=REG(0xc);
    u16 wh=REG(0x40),wv=REG(0x44),wi=REG(0x48),wo=REG(0x4a);
    u16 coeff[4];for(int i=0;i<4;i++)coeff[i]=REG(0x20+2*i);
    if(!boot)videoBlank();
    u16 ctl=REG(0x102);REG(0x102)=0;
    volatile u16 *v=(volatile u16*)VR(148*480);
    for(int j=0;j<240*12;j++)strip72[j]=v[j];
    REG(0x50)=0;
    if(screenMode!=0x403){
        REG(0xc)=0;REG(0x20)=REG(0x26)=256;REG(0x22)=REG(0x24)=0;
        REG(0x28)=REG(0x2a)=REG(0x2c)=REG(0x2e)=0;
        REG(0x40)=240;REG(0x44)=148*256+160;REG(0x48)=4;REG(0x4a)=0;
        DISPLAY=0x2403;
    }
    int failed=boot;
    for(;;){
        if(!failed){
            notice72(boot?"CHECKING FLASH128":"SAVING   KEEP POWER ON",GOLD);
            if(red72io(!boot))break;
        }
        unsigned n=status72;
        char msg[]="SAVE 0000000000  A RETRY  B NO SAVE";
        for(int i=14;i>=5;i--){msg[i]='0'+n%10;n/=10;}
        for(int i=5;i<14&&msg[i]=='0';i++)msg[i]=' ';
        notice72(msg,RED);
        while((~REG(0x130))&(A|B))videoBlank();
        do{videoBlank();}while(!((~REG(0x130))&(A|B)));
        int cancel=(~REG(0x130))&B;
        while((~REG(0x130))&(A|B))videoBlank();
        if(cancel){
            offline72=1;
            if(boot)for(int j=0;j<32768;j++)mirror72[j]=255;
            break;
        }
        failed=0;
    }
    videoBlank();
    for(int j=0;j<240*12;j++)v[j]=strip72[j];
    if(screenMode!=0x403){
        REG(0xc)=bg;
        for(int i=0;i<4;i++)REG(0x20+2*i)=coeff[i];
        REG(0x40)=wh;REG(0x44)=wv;REG(0x48)=wi;REG(0x4a)=wo;
    }
    REG(0x50)=blend;DISPLAY=screenMode;REG(0x102)=ctl;
}
