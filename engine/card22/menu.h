// Confirm a package only when the driver/car choice itself is committed.
static Tune22 forModel22(void){
    if(!draft.used){Tune22 t={0};return t;}
    return activeModel22==draft.model?tuning22:parked22(driverIndex,draft.model);
}
// Read a saved card for the highlighted driver without activating it.
static Tune22 currentLook24(int model){
    Tune22 t={0};
    if((unsigned)model>=35||(unsigned)driverIndex>=5)return t;
    if(page==UI_SAVE){
        u8 row[32];
        int k=latest19(driverIndex,row);
        if(k<0||row[1]!=3)return t;
        volatile const u8 *v=active22(driverIndex,k);
        if(v[16]==model){
            for(unsigned j=0;j<sizeof(t);j++)((u8*)&t)[j]=v[j];
            if(tuneValid22(&t,model))return t;
        }
        return parked22(driverIndex,model);
    }
    if(!draft.used)return t;
    return model==activeModel22?tuning22:parked22(driverIndex,model);
}
static int packagePage22;
static void openTune22(int from){
    packagePage22=0;
    editCourse22=from;
    packagePick22=forModel22().package;
    page=UI_TUNE;
}
static int selectModel22(int used){
    int changed=!used||activeModel22!=draft.model;
    if(changed){
        Tune22 next=forModel22();
        if(used&&activeModel22>=0)park22(driverIndex,activeModel22);
        tuning22=next;
        activeModel22=draft.model;
    }
    if((editCourse22==3||!used)&&packagePick22!=tuning22.package){
        tuneChange22(&tuning22,activeModel22,packagePick22);
        changed=1;
    }
    editCourse22=0;
    return changed;
}
static void courseName22(char *s,int model,int package){
    const char *name=package==tuneCount22(model)-1?"NORMAL":"COURSE A";
    int i=0;
    while(name[i]){s[i]=name[i];i++;}
    if(i==8)s[7]+=package;
    s[i]=0;
}
static void paintPackage22(void){
    int model=draft.model,total=tuneCount22(model),sel=packagePick22;
    Tune22 t=forModel22();
    int changing=t.package!=sel&&(t.level||t.step||t.flags);
    tuneChange22(&t,model,sel);
    char s[16],q[16];
    courseName22(s,model,sel);
    fillBox(6,29,228,107,NAVY);borderBox(6,29,228,107,SEA);
    textRun(14,35,s,HEAVY,GOLD);
    rightText(226,36,carsInfo20[model].code,NORMAL,ICE);
    int x=14;
    for(int j=0;j<total;j++){
        int w=j==total-1?49:17;
        fillBox(x,50,w,12,j==sel?RED:SEA);
        char c[2]={(char)('A'+j),0};
        centerText(x+w/2,53,w==49?"NORMAL":c,SMALL,j==sel?TEXT:ICE);
        x+=w+3;
    }
    // Show the selected course's completed kit. Never apply it to the card.
    Tune22 finished={0};
    finished.package=(u8)sel;
    for(int k=0;k<tuneSteps22(model,sel);k++){
        finished.step=(u8)k;
        tuneOne22(&finished,model,tuneBasic22(model,sel,k));
    }
    centerText(128,36,"PREVIEW",SMALL,ICE);
    drawLook24(model,draft.paint,63,88,99,&finished);
    int n=tuneSteps22(model,sel),pages=(n+2)/3;
    if(packagePage22>=pages)packagePage22=0;
    char counter[]="PARTS   1/1";counter[8]+=packagePage22;counter[10]+=pages-1;
    textRun(121,67,counter,SMALL,ICE);
    for(int j=0;j<3&&3*packagePage22+j<n;j++){
        int step=3*packagePage22+j;
        Offer22 a=tuneBasic22(model,sel,step);
        const char *label=a.name;
        int y=77+j*12;
        if(textRun(0,0,label,SMALL,-1)>106){
            if(a.slot==8)label="ENGINE UPGRADE";
            else if(a.slot==9)label="ACCESSORIES";
            else label="EXTERIOR";
        }
        textRun(121,y,label,SMALL,((t.flags&1)||t.step>step)?GOLD:TEXT);
    }
    fillBox(13,115,214,1,SEA);
    Offer22 next=tuneNext22(&t,model);
    if(changing)centerText(120,121,"RESET PARTS / KEEP ENGINE LEVEL",SMALL,GOLD);
    else if(next.kind){
        writeAmount19(q,(int)next.threshold,0);
        textRun(14,121,"NEXT STEP",SMALL,ICE);
        rightText(197,120,q,HEAVY,GOLD);textRun(202,121,"PTS",SMALL,TEXT);
    }else centerText(120,121,"FULL TUNE",SMALL,GOLD);
}
