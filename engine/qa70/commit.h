// Keep the same centre, bottom and flip when a close vehicle has to use
// its original non-affine sprite. No matrix writes or second OBJ needed.
static void nativeCar71(Obj *o,int rate,int request){
    hold71[pendingCar71[request]]=stamp71()+64;
    int big=(o->b&0x8000)!=0;
    int bottom=((rate&127)>>(big?2:3))+((rate&127)<64);
    o->a=0x4000|((o->a+bottom)&255);
    o->b=(o->b&0x8000)|((o->b+(big?16:8)+(rate>>7))&511)|((rate&128)?4096:0);
}
// Plan all requests before writing OAM. Preserve every usable resident
// texture, independently of landmark order. When overloaded the old
// native card stays readable even if a later request loses its matrix.
static HILL_ROM void plan10(unsigned used){
    u8 codes[8];unsigned n=0;
    unsigned free=~used;
    int safe=1;
    for(int j=0;j<stretchCount70;j++){
        if(!free)safe=0;
        free&=free-1;
        if(obj[stretch70[j].slot].a&0x4000)continue;
        unsigned code=leafKey9[pendingCar71[j]],i=0;
        while(i<n && codes[i]!=code)++i;
        if(i==n){
            if(n==8){safe=0;break;}
            codes[n++]=code;
        }
    }
    if(!n)return;
    unsigned busy=forest9.busy;
    unsigned z=busy-((busy>>1)&0x55);
    z=(z&0x33)+((z>>2)&0x33);
    if(!safe || n+((z+(z>>4))&15)>8)busy|=forest9.fallback;
    forest9.busy=busy;
    unsigned active=0,avail=255^busy;
    // Only existing dynamic occupants require a lookup.
    for(unsigned live=forest9.stored&avail,port=0;live;live>>=1,++port){
        if(!(live&1))continue;
        unsigned code=forest9.resident[port];
        for(unsigned j=0;j<n;j++)if(codes[j]==code){
            forest9.want[port]=code;active|=1u<<port;codes[j]=255;break;
        }
    }
    forest9.dirty=active;
    avail&=~active;
    int port=0;
    for(unsigned j=0;j<n && avail;j++){
        if(codes[j]==255)continue;
        while(!(avail&(1u<<port)))++port;
        forest9.want[port]=codes[j];active|=1u<<port;avail&=avail-1;
    }
    forest9.dirty^=active;
    forest9.active=active;
}
static HILL_ROM void commit70(void){
    unsigned used=usedMatrices68()|0x80000001u;
    if(stretchCount70==1){
        if(!(obj[stretch70[0].slot].a&0x4000)){
            // One tree and no parked vehicles. Matrix zero and 31
            // are reserved. A single request needs no reuse search.
            if(used!=~0u){
                int id=1;
                while(used&(1u<<id))++id;
                Obj *o=obj+stretch70[0].slot,*m=obj+4*id;
                unsigned rate=stretch70[0].rate;
                unsigned z=inverse70[rate&127],thin=o->a&0x8000;
                forest9.want[0]=leafKey9[pendingCar71[0]];forest9.active=1;
                forest9.dirty=forest9.want[0]!=forest9.resident[0];
                undo70[0].n=id;undo70[0].x=m[0].d;undo70[0].y=m[3].d;
                loanCount70=1;
                int x=thin?z*2:z;
                m[0].d=(rate&128)?-x:x;m[3].d=z*2;
                o->a=thin?(0x8100|(o->a&255)):(0x8300|((o->a-32)&255));
                o->b|=0x4000|(id<<9);
                o->c=(o->c&0xfc00)|512;
                return;
            }
            forest9.busy|=forest9.fallback;
        }
    }else plan10(used);
    int avail=1,pressure=-1;
    for(int i=0;i<stretchCount70;++i){
        Stretch70 *q=stretch70+i;Obj *o=obj+q->slot;int rate=q->rate;
        if(o->a&0x4000){
            // Use the existing conservative 16-line bound once, after
            // HUD and trees. Avoid starving later sprites on busy rows.
            if(pressure<0)pressure=available68(0) < (frontView?920:1100)-1210;
            if(pressure){nativeCar71(o,rate,i);continue;}
        }
        // Every approved close-up has the same centre and transparent
        // mask as the ordinary image. Goals 34..64 give disjoint keys.
        int port=-1,thin=0;
        if(!(o->a&0x4000)){
            thin=(o->a>>15)&1;
            unsigned texture=leafKey9[pendingCar71[i]];
            for(unsigned mask=forest9.active,j=0;mask;mask>>=1,++j)
                if((mask&1) && forest9.want[j]==texture){port=(int)j;break;}
        }
        int key=rate+(port<0?0:thin?63:32);
        int id=0;
        while(id<loanCount70 && undo70[id].rate!=key)++id;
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
            l->n=avail++;l->rate=key;l->x=m[0].d;l->y=m[3].d;
            int z=inverse70[rate&127];
            int x=port>=0 && thin ? z*2:z;
            m[0].d=rate&128?-x:x;m[3].d=port>=0?z*2:z;
        }
        if(port>=0){
            // Narrow trees double both axes. Regular trees only gain
            // vertical detail, so keep their 64-pixel wide affine box.
            o->a=thin?(0x8100|(o->a&255)):(0x8300|((o->a-32)&255));
            o->b|=0x4000;
            o->c=(o->c&0xfc00)|tiles10[port];
        }
        o->b|=undo70[id].n<<9;
    }
}
