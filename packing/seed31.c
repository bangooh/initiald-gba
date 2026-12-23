// Lossless seed recoding. The original R18 rANS tables and FX bytes stay intact.
// cc -std=c11 -O2 -I/path/to/Tour seed31.c -o seed31
// ./seed31 .../build/title_v3/audio/audio.bin .../build/r18/audio.dat [output.bin]
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;
typedef uint32_t u32;
typedef struct { unsigned offset,length,param; } Clip;
#include "build/title_v3/audio/bank.h"
enum { R=11, M=1<<R, LOW=1<<23, TABLES=7, EXTRA=8, INDEX=TABLES*M, MAX=2000000 };
static u32 table[(EXTRA+1)*M],freq[EXTRA+1][256],base[EXTRA+1][256],tally[256];
static u8 audio[MAX],lifo[MAX*2],symbols[MAX];
static unsigned ns,body,verified;
static FILE *raw,*legacy,*dst;
static u32 rd32(const u8 *p){return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static void wr32(u8 *p,u32 v){for(int k=0;k<4;k++)p[k]=v>>(k*8);}
static int advance(int pred,int q,int step){return pred-(pred>>3)+q*step;}
static int residual(int v,int j){return (((v>>(j*4))&15)^8)-8;}
static int final_sample(const u8 *p){
    int pred=(int8_t)p[0]*16;
    for(int k=2;k<24;k++)for(int j=0;j<2;j++)pred=advance(pred,residual(p[k],j),p[1]);
    return (pred+8)>>4;
}
static void maketable(void){
    unsigned sum=0,n=0;
    for(int c=0;c<256;c++)n+=tally[c];
    for(int c=0;c<256;c++){
        u32 f=(uint64_t)tally[c]*M/n;
        sum+=(freq[EXTRA][c]=f?f:!!tally[c]);
    }
    while(sum!=M){
        int best=-1,s=sum<M?1:-1;int64_t value=INT64_MIN;
        for(int c=0;c<256;c++)if(s==1||freq[EXTRA][c]>1){
            int64_t v=((int64_t)tally[c]*M-(int64_t)freq[EXTRA][c]*n)*s;
            if(v>value){value=v;best=c;}
        }
        assert(best>=0);freq[EXTRA][best]+=s;sum+=s;
    }
    int j=0;
    for(int c=0;c<256;c++){
        base[EXTRA][c]=j;
        unsigned f=freq[EXTRA][c];
        for(unsigned i=0;i<f;i++)table[EXTRA*M+j++]=((u32)c<<24)|(i<<12)|f;
    }
    assert(j==M);
}
static u32 encode(unsigned n){
    u32 x=LOW;
    unsigned cursor=sizeof(lifo);
    for(int i=n-1;i>=0;i--){
        int j=i%24;
        int key=j==0?EXTRA:j==1?5:j==2?0:(symbols[i-1]>>6);
        int c=symbols[i];
        unsigned f=freq[key][c];
        assert(f>0&&cursor>10);
        while(x>=(f<<20)){lifo[--cursor]=x;x>>=8;}
        x=(x/f)*M+x%f+base[key][c];
    }
    cursor-=4;
    wr32(lifo+cursor,x);
    return cursor;
}
static void verify(unsigned cursor,unsigned n){
    u32 x=rd32(lifo+cursor);cursor+=4;
    int seed=0,step=0;
    for(unsigned i=0;i<n;i+=24){
        u8 decoded[24];
        for(unsigned j=0;j<24;j++){
            int key=j==0?EXTRA:j==1?5:j==2?0:(decoded[j-1]>>6);
            u32 entry=table[key*M+(x&(M-1))];
            x=(x>>R)*(entry&4095)+((entry>>12)&4095);
            while(x<LOW){assert(cursor<sizeof(lifo));x=(x<<8)|lifo[cursor++];}
            int v=entry>>24;
            if(j==0)v=(v+seed)&255;
            if(j==1)v=step=(v+step)&255;
            decoded[j]=v;
        }
        assert(memcmp(audio+i,decoded,24)==0);
        seed=final_sample(decoded);
        verified++;
    }
    assert(cursor==sizeof(lifo)&&x==LOW);
}
static void track(int key,int pass){
    Clip c=scores[key>>1];
    unsigned lo=(key&1)?c.param:0,hi=(key&1)?c.length:c.param;
    if(lo==hi)return;
    unsigned n=(hi-lo)*24;
    assert(n<MAX);
    assert(!fseek(raw,c.offset+lo*24,SEEK_SET));
    assert(fread(audio,1,n,raw)==n);
    int seed=0,step=0;
    memcpy(symbols,audio,n);
    for(unsigned i=0;i<n;i+=24){
        symbols[i]=audio[i]-seed;
        symbols[i+1]=audio[i+1]-step;
        seed=final_sample(audio+i);
        step=audio[i+1];
        if(!pass)tally[symbols[i]]++;
    }
    if(!pass)return;
    unsigned cursor=encode(n);
    verify(cursor,n);
    unsigned bytes=sizeof(lifo)-cursor;
    while(body&3){if(dst)fputc(0,dst);body++;}
    table[INDEX+key]=body;
    if(dst)assert(fwrite(lifo+cursor,1,bytes,dst)==bytes);
    body+=bytes;
    ns++;
}
int main(int argc,char**argv){
    assert(argc==3||argc==4);
    assert(*(const u8*)&(const u32){1}==1); /* R18 bank is little endian. */
    raw=fopen(argv[1],"rb");legacy=fopen(argv[2],"rb");
    assert(raw&&legacy);
    assert(fread(table,4,EXTRA*M,legacy)==EXTRA*M);
    u32 effect=table[INDEX+56];
    assert(effect>EXTRA*M*4 && effect<15574077);
    u32 oldSize=table[INDEX+55];
    assert(!fseek(legacy,0,SEEK_END)&&(unsigned)ftell(legacy)==oldSize);
    u32 blocks=table[INDEX+44];
    assert(blocks&&INDEX+56+blocks<=EXTRA*M);
    memset(table+INDEX+56+blocks,0,(EXTRA*M-INDEX-56-blocks)*4);
    for(unsigned t=0;t<TABLES;t++)for(unsigned i=0;i<M;i++){
        u32 e=table[t*M+i],c=e>>24;
        if(!(e&0xfff000)){freq[t][c]=e&4095;base[t][c]=i;}
    }
    for(int key=0;key<32;key++)track(key,0);
    maketable();
    body=sizeof(table);
    if(argc==4){
        dst=fopen(argv[3],"wb");assert(dst);
        assert(!fseek(dst,body,SEEK_SET));
    }
    for(int key=0;key<32;key++)track(key,1);
    for(int i=0;i<16;i++)if(!scores[i].param)table[INDEX+2*i]=table[INDEX+2*i+1];
    while(body&3){if(dst)fputc(0,dst);body++;}
    assert(verified*24==samples[0].offset);
    printf("R31 %u independent sequences, %u packets = %u raw B and %u samples match.\n",ns,verified,verified*24,verified*44);
    int shift=(int)body-(int)effect;
    for(unsigned i=0;i<blocks;i++)table[INDEX+56+i]+=shift;
    table[INDEX+54]+=shift;
    table[INDEX+55]+=shift;
    unsigned tail=oldSize-effect;
    assert(tail<MAX&&!fseek(legacy,effect,SEEK_SET)&&fread(audio,1,tail,legacy)==tail);
    if(dst){
        assert(fwrite(audio,1,tail,dst)==tail);
        assert(!fseek(dst,0,SEEK_SET)&&fwrite(table,1,sizeof(table),dst)==sizeof(table));
        fclose(dst);
    }
    printf("Preserved %u FX blocks; %u contiguous FX bytes, new seed LUT at table %u. R18 %u -> R31 %u, saves %d.\n",blocks,tail,EXTRA,oldSize,table[INDEX+55],-shift);
}
