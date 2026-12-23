// Independent byte-rANS streams. Verify the serialized data in a separate
// forward pass before it can be linked. No external dependencies.
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;
typedef uint32_t u32;
typedef struct {unsigned offset,length,param;} Clip;
#include "build/title_v3/audio/bank.h"
enum { INPUT=17530400, CAP=20000000, N=7, R=11, M=1<<R, L=1<<23, BLOCK=256 };
static u8 raw[INPUT],sym[INPUT],cx[INPUT],out[CAP],stack[3000000];
static u32 tally[N][256],freq[N][256],start[N][256],score[16][2],fx[24],pack;
static void wr(unsigned p,u32 w){for(int i=0;i<4;i++)out[p+i]=w>>(8*i);}
static u32 rd(unsigned p){u32 w=0;for(int i=0;i<4;i++)w|=(u32)out[p+i]<<(8*i);return w;}
static void table(int t){
    unsigned n=0,total=0;
    for(int c=0;c<256;c++)n+=tally[t][c];
    for(int c=0;c<256;c++){
        u32 f=(uint64_t)tally[t][c]*M/n;
        total+=(freq[t][c]=f?f:!!tally[t][c]);
    }
    while(total!=M){
        int best=-1,sign=total<M?1:-1; int64_t value=INT64_MIN;
        for(int c=0;c<256;c++)if(sign==1||freq[t][c]>1){
            int64_t v=((int64_t)tally[t][c]*M-(int64_t)freq[t][c]*n)*sign;
            if(v>value){value=v;best=c;}
        }
        assert(best>=0);freq[t][best]+=sign;total+=sign;
    }
    unsigned j=0;
    for(int c=0;c<256;c++){
        start[t][c]=j;assert(freq[t][c]<M);
        for(unsigned i=0;i<freq[t][c];i++)wr(((t*M)+j++)*4,((u32)c<<24)|(i<<12)|freq[t][c]);
    }
    assert(j==M);
}
static unsigned emit(unsigned a,unsigned b){
    u32 x=L;unsigned k=0;
    for(int h=b-1;h>=(int)a;h--){
        int c=sym[h],t=cx[h];u32 y=freq[t][c];assert(y);
        while(x>=((L>>R)*256u)*y){stack[k++]=x;x>>=8;}
        x=(x/y)*M+x%y+start[t][c];
    }
    pack=(pack+3)&~3u;assert(pack+k+4<CAP);
    unsigned base=pack;wr(pack,x);pack+=4;
    while(k)out[pack++]=stack[--k];
    return base;
}
static void check(unsigned p,unsigned a,unsigned b,int pcm){
    u32 x=rd(p);p+=4;
    int last=0,delta=0;
    for(unsigned i=a;i<b;i++){
        int j=(i-a)%24;
        int t=pcm?6:j==0?4:j==1?5:j==2?0:last>>6;
        u32 e=rd(4*(t*M+(x&(M-1))));
        x=(x>>R)*(e&4095)+((e>>12)&4095);
        while(x<L)x=(x<<8)|out[p++];
        int c=e>>24;
        if(pcm||j==1)c=delta=(delta+c)&255;
        assert(c==raw[i]);last=c;
    }
    assert(x==L);
}
static void song(int id,int side,int action){
    Clip s=scores[id];unsigned a=s.offset+24*(side?s.param:0);
    unsigned b=s.offset+24*(side?s.length:s.param);
    if(a==b)return;
    if(!action){
        int prev=0;
        for(unsigned i=a;i<b;i+=24){
            sym[i+1]=raw[i+1]-prev;prev=raw[i+1];cx[i]=4;cx[i+1]=5;
            for(unsigned j=3;j<24;j++)cx[i+j]=raw[i+j-1]>>6;
        }
    }else if(action==1)score[id][side]=emit(a,b);
    else check(rd(4*(N*M+id*2+side)),a,b,0);
}
int main(void){
    FILE *f=fopen("build/title_v3/audio/audio.bin","rb");
    assert(f&&fread(raw,1,INPUT,f)==INPUT&&fgetc(f)==EOF);fclose(f);memcpy(sym,raw,INPUT);
    for(int id=0;id<16;id++)for(int b=0;b<2;b++)song(id,b,0);
    unsigned blocks=0;
    for(int id=0;id<12;id++){
        unsigned a=samples[id].offset,b=samples[id+1].offset;
        fx[id]=blocks;
        if(id==1)continue;
        for(unsigned i=a;i<b;i++){
            cx[i]=6;if((i-a)%BLOCK)sym[i]=raw[i]-raw[i-1];else ++blocks;
        }
    }
    fx[12]=blocks;assert(blocks<2048);
    for(unsigned i=0;i<samples[12].offset;i++)++tally[cx[i]][sym[i]];
    for(int t=0;t<N;t++)table(t);
    pack=4*(N*M+32+24+blocks);
    for(int id=0;id<16;id++){
        for(int b=0;b<2;b++)song(id,b,1);
        if(!scores[id].param)score[id][0]=score[id][1];
        for(int b=0;b<2;b++)wr(4*(N*M+2*id+b),score[id][b]);
    }
    for(int id=0;id<24;id++)wr(4*(N*M+32+id),fx[id]);
    for(int id=0;id<12;id++){
        unsigned a=samples[id].offset,b=samples[id+1].offset;
        for(unsigned h=fx[id];h<fx[id+1];h++,a+=BLOCK)wr(4*(N*M+56+h),emit(a,a+BLOCK<b?a+BLOCK:b));
    }
    for(int id=0;id<16;id++)for(int b=0;b<2;b++)song(id,b,2);
    for(int id=0;id<12;id++){
        unsigned a=samples[id].offset,b=samples[id+1].offset;
        for(unsigned h=rd(4*(N*M+32+id));h<fx[id+1];h++,a+=BLOCK)
            check(rd(4*(N*M+56+h)),a,a+BLOCK<b?a+BLOCK:b,1);
    }
    // Keep SELECT uncompressed during the tight race loading transition.
    wr(4*(N*M+32+22),pack);
    memcpy(out+pack,raw+samples[1].offset,samples[2].offset-samples[1].offset);
    assert(!memcmp(out+rd(4*(N*M+32+22)),raw+samples[1].offset,samples[2].offset-samples[1].offset));
    pack+=samples[2].offset-samples[1].offset;
    wr(4*(N*M+32+23),pack);
    // The R21 engine uses the model-specific continuous PCM banks.
    // This offset remains an end marker. R18's AE86-only tail is not read.
    printf("Verified %u retained input bytes (%u independent PCM blocks), skipped %u obsolete bytes\n",samples[12].offset,blocks,INPUT-samples[12].offset);
    f=fopen("build/r18/audio.dat","wb");assert(f&&fwrite(out,1,pack,f)==pack&&!fclose(f));
    return 0;
}
