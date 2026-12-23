#ifndef TOUR_RECORD34_H
#define TOUR_RECORD34_H
// Local cabinet result display. Forward path of original_net_password.cpp,
// with Native's fresh card profile, offset 1160 == 0. No SRAM or I/O.
#include "tables.h"
static int glyph34(unsigned ch){
    if(ch>='A'&&ch<='Z')return 162+ch-'A';
    if(ch>='1'&&ch<='9')return 188+ch-'1';
    if(ch=='0')return 197;
    if(ch=='-')return 202;
    if(ch==' ')return 220;
    return -1;
}
static u32 checksum34(const u8 *bytes){
    u32 value=0x57377534u;
    for(unsigned i=0;i<7;i++)value+=(bytes[i]*13u+71u*i+1u)*0x19660du+0x3c6ef35fu;
    return value;
}
static u32 permute34(u32 value,const u8 *table,u32 key){
    u32 out=0;
    for(unsigned i=0;i<32;i++)if(value&(1u<<(31-i)))out|=1u<<(31-table[i]);
    out^=key;
    return (out&0xffff0000u)|(substitution34[(out>>8)&255]<<8)|substitution34[out&255];
}
static __attribute__((noinline)) int record34(u8 out[14],unsigned condition,
        unsigned weather,unsigned dark,unsigned ticks,unsigned model,unsigned mt,const char *driver){
    if(condition>=18||weather>1||dark>1||!ticks||model>=35||mt>1||!driver||!*driver)return 0;
    u8 name[7]={221,221,221,221,221,0,0};
    for(unsigned i=0;driver[i];i++){
        // A saved eight-letter legacy name must not silently become five.
        if(i==5)return 0;
        int g=glyph34((unsigned char)driver[i]);
        if(g<0)return 0;
        name[i]=g==202?55:g;
    }
    const unsigned course=condition>>1;
    u32 a=(course==8?128u:course<<5)|(model&31);
    u32 b=((baseTimes34[weather*10+course]-ticks)&0xfffffu)<<5;
    b|=(course==8?0u:dark<<2)|((condition&1)<<3)|(weather<<4)|(mt<<1)|(model>>5);
    const u32 key=checksum34(name)&0xfffffu;
    const u8 bytes[7]={(u8)(b>>24),(u8)(b>>16),(u8)(b>>8),(u8)b,(u8)a,0,0};
    a|=(checksum34(bytes)<<18)&0xfc0000u;
    for(unsigned round=0;round<14;round++){
        const u32 aa=(a&0xffffce74u)|(b&0x318bu),bb=(b&0xffffce74u)|(a&0x318bu);
        a=permute34(aa,permutationA34,key);b=permute34(bb,permutationB34,key);
        a=((a&0x7fffff)<<1)|((a>>23)&1);
        b=((b&0xffffff)<<1)|((b>>24)&1);
    }
    u8 digits[14];
    for(int i=6;i>=0;i--){digits[i]=a%12;a/=12;digits[i+7]=b%12;b/=12;}
    for(unsigned i=0;i<14;i++)out[i]=symbols34[digits[order34[i]]];
    return 1;
}
#endif
