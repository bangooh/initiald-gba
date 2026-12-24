// Keep the same centre, bottom and flip when a close vehicle has to use
// its original non-affine sprite. No matrix writes or second OBJ needed.
static void nativeCar71(Obj *o,int rate,int request){
    hold71[pendingCar71[request]]=stamp71()+64;
    int big=(o->b&0x8000)!=0;
    int bottom=((rate&127)>>(big?2:3))+((rate&127)<64);
    o->a=0x4000|((o->a+bottom)&255);
    o->b=(o->b&0x8000)|((o->b+(big?16:8)+(rate>>7))&511)|((rate&128)?4096:0);
}
static __attribute__((noinline)) void commit70(void){
    unsigned used=usedMatrices68()|0x80000001u;
    int avail=1,pressure=-1;
    for(int i=0;i<stretchCount70;++i){
        Stretch70 *q=stretch70+i;Obj *o=obj+q->slot;int rate=q->rate;
        if(o->a&0x4000){
            // Use the existing conservative 16-line bound once, after
            // HUD and trees. Avoid starving later sprites on busy rows.
            if(pressure<0)pressure=available68(0) < (frontView?920:1100)-1210;
            if(pressure){nativeCar71(o,rate,i);continue;}
        }
        int id=0;
        while(id<loanCount70 && undo70[id].rate!=rate)++id;
        if(id==loanCount70){
            while(avail<31 && (used&(1u<<avail)))++avail;
            if(avail==31){
                if(o->a&0x4000){nativeCar71(o,rate,i);continue;}
                // A regular 32-row image keeps its visible bottom fixed.
                int thin=o->a&0x8000;
                o->a=((o->a+((rate&127)>>1)+((rate&127)<64))&255)|thin;
                o->b=0x8000|((o->b+(thin?8:16)+(rate>>7))&511)|((rate&128)?4096:0);
                continue;
            }
            Loan70 *l=undo70+loanCount70++;
            Obj *m=obj+4*avail;
            l->n=avail++;l->rate=rate;l->x=m[0].d;l->y=m[3].d;
            int z=inverse70[rate&127];m[0].d=rate&128?-z:z;m[3].d=z;
        }
        o->b|=undo70[id].n<<9;
    }
}
