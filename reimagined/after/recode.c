// Host only. Reuse the parent S31 encoder, predictor and byte verifier.
// Both the intro and the loop are independently seekable. Retain any
// subsection whose exact residuals the production seed table cannot encode.
#define main space31_original_bank
#include "../../packing/seed31.c"
#undef main
static u8 packed[MAX];
static int convert(const u8 *p,unsigned packedBytes,unsigned n){
    assert(n&&n<=MAX&&n%24==0&&packedBytes>=4);
    unsigned x=rd32(p),cursor=4;
    int carry=0,loud=0,possible=1;
    for(unsigned i=0;i<n;i+=24){
        for(int j=0;j<24;j++){
            unsigned t=j==0?4:j==1?5:j==2?0:(audio[i+j-1]>>6);
            u32 e=table[t*M+(x&(M-1))];
            x=(x>>R)*(e&4095)+((e>>12)&4095);
            while(x<LOW){
                assert(cursor<packedBytes);
                x=(x<<8)|p[cursor++];
            }
            int v=e>>24;
            symbols[i+j]=(u8)(v-(j==0?carry:0));
            if(j==0&&!freq[EXTRA][symbols[i]])possible=0;
            if(j==1)v=loud=(v+loud)&255;
            audio[i+j]=(u8)v;
        }
        carry=final_sample(audio+i);
    }
    assert(x==LOW && packedBytes-cursor<4);
    if(possible){
        unsigned at=encode(n);
        unsigned bytes=sizeof(lifo)-at;
        if(((bytes+3u)&~3u)<packedBytes){
            verify(at,n);
            assert(fwrite(lifo+at,1,bytes,dst)==bytes);
            while(bytes++&3u)putc(0,dst);
            return 1;
        }
    }
    assert(fwrite(p,1,packedBytes,dst)==packedBytes);
    return 0;
}
int main(int argc,char **argv){
    assert(argc==7);
    FILE *lut=fopen(argv[1],"rb"),*in=fopen(argv[2],"rb");
    assert(lut&&in&&fread(table,1,sizeof(table),lut)==sizeof(table));
    fclose(lut);
    for(unsigned t=0;t<=EXTRA;t++)if(t!=7){
        for(unsigned i=0;i<M;i++){
            u32 e=table[t*M+i],v=e>>24;
            if(!(e&0xfff000)){freq[t][v]=e&4095;base[t][v]=i;}
        }
    }
    unsigned length=fread(packed,1,sizeof(packed),in);
    assert(feof(in)&&length%4==0);fclose(in);
    unsigned words=(unsigned)atoi(argv[3])*4u;
    unsigned intro=(unsigned)atoi(argv[4]),total=(unsigned)atoi(argv[5]);
    assert(words<length&&intro<total&&total<=MAX/24);
    dst=fopen(argv[6],"wb");assert(dst);
    int head=convert(packed,words,intro*24);
    long split=ftell(dst);
    int loop=convert(packed+words,length-words,(total-intro)*24);
    assert(!ferror(dst)&&fclose(dst)==0&&split>0&&split%4==0);
    printf("%d %ld\n",head+2*loop,split/4);
    return 0;
}
