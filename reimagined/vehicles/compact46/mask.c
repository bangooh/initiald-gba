/* Host only. Union every player body, light and wheel state. */
#include "spin44/test.c"
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
static unsigned char full46[10240];
static void merge46(void){
    for (int i=0;i<10240;++i)full46[i]|=output[i];
}
int main(void){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    FILE *f=fopen("garage/render/player.bin","rb");
    assert(f);
    for (unsigned m=0;m<35;++m)for(unsigned p=0;p<53;++p){
        readbody(f);
        memcpy(full46,body,sizeof body);
        for(int lock=-8;lock<=8;++lock){
            for (int l=0;l<4;++l){
                memcpy(output,body,sizeof body);
                applyBody34(m,p,lock,l,output);
                merge46();
            }
            if(m>=2&&lock)continue;
            SpinPair25 q={0};choose44(m,p,lock,&q);
            if(m<2){
                if(q.front)for(unsigned i=0;i<17;++i){
                    memcpy(output,body,sizeof body); drawSpin25(output,q.front,i); merge46();
                }
                if(q.rear&&!lock)for(unsigned i=0;i<23;++i){
                    memcpy(output,body,sizeof body); drawSpin25(output,q.rear,i); merge46();
                }
            }else if(q.rear)for(unsigned i=0;i<23;++i){
                memcpy(output,body,sizeof body); drawRear44(output,q.rear,i); merge46();
            }
        }
        fwrite(full46,1,sizeof full46,stdout);
    }
    return 0;
}
