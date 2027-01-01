// One lane per submitted request. Each is either a parked vehicle or foliage.
static u8 pendingCar71[116];
// Compact cards keep 32 source rows and have a legal 64-row double-size
// box. Share one affine matrix per distinct magnification and orientation.
typedef struct {u8 slot,rate;} Stretch70;
typedef struct {u8 n,rate; i16 x,y;} Loan70;
static Stretch70 stretch70[116];
static Loan70 undo70[30];
static int stretchCount70,loanCount70;
static HILL_ROM void tall70(int type,int x,int foot,int height,int flip){
    const Shape *s=signShapes[type];
    int w=s->w,thin=w==16;
    if(x<=-w || x>=240+w || items>=116)return;
    int target=height>64?64:height;
    int r=(target*w)>>6;
    if(x<=-r||x>=240+r)return;
    if(height>64 && foot>(horizon+10+hillDrop)){
        int projected=foot-(height-64);
        foot=projected<(horizon+10+hillDrop)?(horizon+10+hillDrop):projected;
    }
    // Matrix zero is a placeholder until all other users have submitted.
    Stretch70 *q=stretch70+stretchCount70++;
    pendingCar71[stretchCount70-1]=type-TREE_FIRST70;
    q->slot=items;q->rate=target+(flip<<7);
    Obj *o=obj+items++;
    o->a=((foot-(target+64)/2)&255)|768|(thin?0x8000:0);
    o->b=((x-w-flip)&511)|0x8000;
    o->c=s->attr;
}
static void restore70(void){
    for(int i=0;i<loanCount70;i++){
        Loan70 *q=undo70+i;Obj *m=obj+4*q->n;m[0].d=q->x;m[3].d=q->y;
    }
    loanCount70=stretchCount70=0;
}
