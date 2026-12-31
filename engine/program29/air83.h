#ifndef INITIALD_AIR83_H
#define INITIALD_AIR83_H
/* Two peers. Every message fits in the smaller, 16-byte RFU client slot.
 * Only inputs and deterministic game checks travel during the race.
 * This layer owns no registers, clocks, display state or storage.
 */
enum { AIR_HELLO83=1, AIR_READY83=5, AIR_GO83=6, AIR_FINISH83=7,
       AIR_RETURN83=8, AIR_DRIVE83=9, AIR_BYE83=10,
       AIR_ACK83=16, AIR_PORT83=32, AIR_MAGIC83=0xd340 };
typedef struct {
    u16 port,nonce,session;
    u16 phase,have,sent,retry;
    u16 last[8],data[5];
    u16 latched,local[8],remote[8],ours[8],theirs[8];
    unsigned rxMask,sigMask;
} Air83;

static inline void airReset83(Air83 *a,int port,u16 nonce){
    *a=(Air83){0};
    a->port=(u16)port;a->nonce=nonce;
}
static inline void airCopy83(u16 *to,const u16 *from,unsigned count){
    for(unsigned i=0;i<count;++i)to[i]=from[i];
}
static inline u16 airSum83(const u16 *p){
    // CRC-16 over the first seven words, little endian.
    static const u16 table[256]={
        0x0000,0xc0c1,0xc181,0x0140,0xc301,0x03c0,0x0280,0xc241,
        0xc601,0x06c0,0x0780,0xc741,0x0500,0xc5c1,0xc481,0x0440,
        0xcc01,0x0cc0,0x0d80,0xcd41,0x0f00,0xcfc1,0xce81,0x0e40,
        0x0a00,0xcac1,0xcb81,0x0b40,0xc901,0x09c0,0x0880,0xc841,
        0xd801,0x18c0,0x1980,0xd941,0x1b00,0xdbc1,0xda81,0x1a40,
        0x1e00,0xdec1,0xdf81,0x1f40,0xdd01,0x1dc0,0x1c80,0xdc41,
        0x1400,0xd4c1,0xd581,0x1540,0xd701,0x17c0,0x1680,0xd641,
        0xd201,0x12c0,0x1380,0xd341,0x1100,0xd1c1,0xd081,0x1040,
        0xf001,0x30c0,0x3180,0xf141,0x3300,0xf3c1,0xf281,0x3240,
        0x3600,0xf6c1,0xf781,0x3740,0xf501,0x35c0,0x3480,0xf441,
        0x3c00,0xfcc1,0xfd81,0x3d40,0xff01,0x3fc0,0x3e80,0xfe41,
        0xfa01,0x3ac0,0x3b80,0xfb41,0x3900,0xf9c1,0xf881,0x3840,
        0x2800,0xe8c1,0xe981,0x2940,0xeb01,0x2bc0,0x2a80,0xea41,
        0xee01,0x2ec0,0x2f80,0xef41,0x2d00,0xedc1,0xec81,0x2c40,
        0xe401,0x24c0,0x2580,0xe541,0x2700,0xe7c1,0xe681,0x2640,
        0x2200,0xe2c1,0xe381,0x2340,0xe101,0x21c0,0x2080,0xe041,
        0xa001,0x60c0,0x6180,0xa141,0x6300,0xa3c1,0xa281,0x6240,
        0x6600,0xa6c1,0xa781,0x6740,0xa501,0x65c0,0x6480,0xa441,
        0x6c00,0xacc1,0xad81,0x6d40,0xaf01,0x6fc0,0x6e80,0xae41,
        0xaa01,0x6ac0,0x6b80,0xab41,0x6900,0xa9c1,0xa881,0x6840,
        0x7800,0xb8c1,0xb981,0x7940,0xbb01,0x7bc0,0x7a80,0xba41,
        0xbe01,0x7ec0,0x7f80,0xbf41,0x7d00,0xbdc1,0xbc81,0x7c40,
        0xb401,0x74c0,0x7580,0xb541,0x7700,0xb7c1,0xb681,0x7640,
        0x7200,0xb2c1,0xb381,0x7340,0xb101,0x71c0,0x7080,0xb041,
        0x5000,0x90c1,0x9181,0x5140,0x9301,0x53c0,0x5280,0x9241,
        0x9601,0x56c0,0x5780,0x9741,0x5500,0x95c1,0x9481,0x5440,
        0x9c01,0x5cc0,0x5d80,0x9d41,0x5f00,0x9fc1,0x9e81,0x5e40,
        0x5a00,0x9ac1,0x9b81,0x5b40,0x9901,0x59c0,0x5880,0x9841,
        0x8801,0x48c0,0x4980,0x8941,0x4b00,0x8bc1,0x8a81,0x4a40,
        0x4e00,0x8ec1,0x8f81,0x4f40,0x8d01,0x4dc0,0x4c80,0x8c41,
        0x4400,0x84c1,0x8581,0x4540,0x8701,0x47c0,0x4680,0x8641,
        0x8201,0x42c0,0x4380,0x8341,0x4100,0x81c1,0x8081,0x4040,
    };
    unsigned s=0xa083;
    for(unsigned j=0;j<7;++j){
        s^=p[j];
        s=(s>>8)^table[s&255];
        s=(s>>8)^table[s&255];
    }
    return (u16)s;
}
static inline void airSeal83(const Air83 *a,unsigned kind,u16 *p){
    p[0]=(u16)(AIR_MAGIC83|(a->port<<5)|kind);
    p[1]=(kind&15)==AIR_HELLO83?0:a->session;
    p[7]=airSum83(p);
}
static inline int airKind83(const Air83 *a,const u16 *p){
    if(!p||(p[0]&0xffe0)!=(AIR_MAGIC83|((a->port^1)<<5)))return 0;
    int k=p[0]&15;
    if(p[1]!=(k==AIR_HELLO83?0:a->session)||p[7]!=airSum83(p))return 0;
    return k;
}
/* A radio may expose only every second or third transmission. Give
 * both messages a full service interval. Stop repairing immediately
 * when the peer has advanced. This also breaks symmetric old echoes. */
static inline int airRepair83(Air83 *a,u16 *out){
    unsigned step=a->retry;
    if(!step)return 0;
    a->retry=step>=7?0:step+1;
    if(step>3)return 0;
    airCopy83(out,a->last,8);
    return 1;
}
static inline void airCtrlTx83(Air83 *a,unsigned phase,const u16 *payload,u16 *out){
    if(a->phase!=phase){
        a->phase=(u16)phase;
        a->have=a->sent=a->retry=0;
    }
    if(airRepair83(a,out))return;
    airCopy83(out+2,payload,5);
    airSeal83(a,phase|(a->have?AIR_ACK83:0),out);
    if(a->have)a->sent=1;
}
static inline int airCtrlRx83(Air83 *a,unsigned phase,const u16 *in,u16 *peer){
    unsigned k=(unsigned)airKind83(a,in);
    if(!k)return 0;
    if(k==AIR_BYE83)return -1;
    if(k!=phase){
        // A peer which missed our last acknowledgement is still sending
        // the old proposal. Service both before requesting another repair.
        if(k==(a->last[0]&15) && !a->have && !a->retry)a->retry=1;
        return 0;
    }
    a->retry=0;
    if(a->have){
        for(int j=0;j<5;j++)if(a->data[j]!=in[2+j])return -1;
    }else{
        airCopy83(a->data,in+2,5);
        a->have=1;
    }
    if(!(in[0]&AIR_ACK83)||!a->sent)return 0;
    airCopy83(peer,a->data,5);
    if(phase==AIR_HELLO83){
        u16 host=a->port?peer[0]:a->nonce,guest=a->port?a->nonce:peer[0];
        a->session=(u16)((host*137u+guest*17u+0x8345u)|1);
    }
    return 1;
}
/* Caller retains its acknowledged payload for recovery after transition.
 * Recreate it even if a previous phase was retransmitted on this frame. */
static inline void airSave83(Air83 *a,unsigned phase,const u16 *payload){
    airCopy83(a->last+2,payload,5);
    airSeal83(a,phase|AIR_ACK83,a->last);
}
static inline void airRun83(Air83 *a){
    a->rxMask=a->sigMask=a->retry=0;
    a->latched=0xffff;
}
static inline unsigned airKeys83(unsigned k){
    if((k&12)==12)return 64;
    return (k&3)|((k>>2)&12)|((k>>4)&48);
}
static inline u16 airUnpack83(unsigned b){
    return b==64?12:(u16)((b&3)|((b&12)<<2)|((b&48)<<4));
}
/* A six-input sliding window covers [n-3,n+2]. The other GBA can
 * commit at most n+2 from that packet, leaving a maximum skew of 3.
 * A local toggle stays local, even when a packet needs to be resent. */
static inline void airDriveTx83(Air83 *a,u16 serial,u16 sig,u16 keys,u16 *out){
    unsigned n=serial;
    if(a->latched!=serial){
        if(!n)a->local[0]=a->local[1]=keys;
        a->local[(n+2)&7]=keys;
        a->latched=serial;
        a->ours[n&7]=sig;
    }
    if(airRepair83(a,out))return;
    out[2]=serial;out[3]=sig;
    for(unsigned i=0;i<3;i++){
        unsigned j=n+2*i;
        unsigned x=j<3?0:airKeys83(a->local[(j-3)&7]);
        unsigned y=j<2?0:airKeys83(a->local[(j-2)&7]);
        out[4+i]=(u16)(x|(y<<8));
    }
    airSeal83(a,AIR_DRIVE83,out);
}
static inline int airDriveRx83(Air83 *a,u16 serial,const u16 *in,u16 *pair,u16 *pending){
    unsigned n=serial,bit=1u<<(n&7);
    int k=airKind83(a,in);
    if(k==AIR_BYE83)return -1;
    if(!n && k==AIR_GO83 && !a->retry)a->retry=1;
    if(k==AIR_DRIVE83){
        a->retry=0;
        int delta=(int)in[2]-(int)n;
        if(delta>=-3 && delta<=3){
            unsigned pos=in[2]&7,flag=1u<<pos;
            if(delta<=0){
                if(in[3]!=a->ours[pos])return -1;
            }else{
                if((a->sigMask&flag)&&a->theirs[pos]!=in[3])return -1;
                a->theirs[pos]=in[3];a->sigMask|=flag;
            }
            for(int i=0;i<6;++i){
                int offset=delta+i-3;
                if(offset<0)continue;
                unsigned b=(in[4+i/2]>>(8*(i&1)))&255;
                if(b>64)return -1;
                unsigned idx=(n+(unsigned)offset)&7,mask=1u<<idx;
                u16 keys=airUnpack83(b);
                if((a->rxMask&mask)&&a->remote[idx]!=keys)return -1;
                a->remote[idx]=keys;
                a->rxMask|=mask;
            }
        }
    }
    if((a->sigMask&bit) && a->theirs[n&7]!=a->ours[n&7])return -1;
    if(!(a->rxMask&bit))return 0;
    *pending=a->local[n&7];
    pair[a->port]=airUnpack83(airKeys83(*pending));
    pair[a->port^1]=a->remote[n&7];
    a->rxMask&=~bit;a->sigMask&=~bit;
    return 1;
}
#endif

