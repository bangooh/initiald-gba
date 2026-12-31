// Exact signed truncation for common geometry divisions. Fall back to
// the regular compiler helper if either shifted operand would overflow.
static __attribute__((noinline)) int ratioW5(int x,int y){
#if defined(__arm__) && !defined(__thumb__)
    unsigned a=x<0?0u-(unsigned)x:(unsigned)x,b=y<0?0u-(unsigned)y:(unsigned)y,q=0;
    if(b<131072u && (a>>16)<b){
        __asm__ volatile(
            ".irp k,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0\n"
            "cmp %0,%2,lsl #\\k\n subhs %0,%0,%2,lsl #\\k\n adc %1,%1,%1\n .endr"
            : "+&r"(a),"+&r"(q) : "r"(b) : "cc");
        return (x^y)<0?-(int)q:(int)q;
    }
#endif
    return x/y;
}
#ifndef DUEL_CONTACT_23
#define DUEL_CONTACT_23
// Planar reduction of original_body_contact.cpp with both cars on the same
// road plane. Coordinates Q12, sin/cos Q15. Only called for overlapping pairs.
typedef struct {int x,z;} Point23;
typedef struct {int x,z,n;} Sum23;
static inline int rot23(int a,int b,int x,int z){
    int t=a*x+b*z;
    return (t+16384-(t<0))>>15;
}
static inline void append23(Sum23 *out,int x,int z,int n){
    out->x+=x*n;out->z+=z*n;out->n+=n;
}
// Horizontal edge clipped to -axis and +axis. Vertical pairs have equal Y.
// Test integer intervals before computing the orthogonal coordinate.
static void edge23(Sum23 *out,int a,int b,int u,int v,int w,int l,int zFace){
    if(a==b)return;
    if(a>b){int k=a;a=b;b=k;k=u;u=v;v=k;}
    for(int wall=-w;wall<=w;wall+=2*w){
        if(wall<a||wall>b)continue;
        int side=u+ratioW5((wall-a)*(v-u),b-a);
        if(mag(side)<=l)append23(out,zFace?side:wall,zFace?wall:side,1);
    }
}
// Collect the four horizontal edges of the moving box in fixed-box space.
// Each clipped point occurs twice. A corner inside contributes once via
// the vertical edge and again via each outgoing edge tangent to the Y face.
static Sum23 collect23(int x,int z,int sn,int cs,int w,int l,int fw,int fl){
    Point23 q[4];Sum23 result={0,0,0};
    int cx=rot23(w,0,cs,0),sx=rot23(w,0,sn,0);
    int cz=rot23(l,0,cs,0),sz=rot23(l,0,sn,0);
    for(int i=0;i<4;i++){
        int xx=x+((i&2)?-cx:cx)+((i&1)?-sz:sz);
        int zz=z+((i&1)?-cz:cz)+((i&2)?sx:-sx);
        q[i].x=xx;q[i].z=zz;
        if(mag(xx)<=fw&&mag(zz)<=fl)append23(&result,xx,zz,3-!!(i&2)-(i&1));
    }
    for(int i=0;i<4;i++){
        Point23 a=q[i<2?2*i:i-2],b=q[i<2?2*i+1:i];
        if((a.x>fw&&b.x>fw)||(a.x< -fw&&b.x< -fw)||
           (a.z>fl&&b.z>fl)||(a.z< -fl&&b.z< -fl))continue;
        edge23(&result,a.x,b.x,a.z,b.z,fw,fl,0);
        edge23(&result,a.z,b.z,a.x,b.x,fl,fw,1);
    }
    return result;
}
// 0C0220 projects from the centroid toward the other actor, trying X before Z.
// The original deliberately uses the other car's half extents for this step.
static Point23 face23(int x,int z,int dx,int dz,int w,int l){
    Point23 p={x,z};
    if(dx){
        int u=dx<0?-w:w;
        int v=z+ratioW5((u-x)*dz,dx);
        if(mag(v)<=l){p.x=u;p.z=v;return p;}
    }
    if(dz){
        int v=dz<0?-l:l;
        int u=x+ratioW5((v-z)*dx,dz);
        if(mag(u)<=w){p.x=u;p.z=v;}
    }
    return p;
}
static int body23(int dx,int dz,int sn,int cs,int w,int l,int rw,int rl,
                  int *outX,int *outZ){
    int xLimit,zLimit;
    if(!overlap22(dx,dz,sn,cs,w,l,rw,rl,&xLimit,&zLimit))return 0;
    int ux=rot23(cs,-sn,dx,dz),uz=rot23(sn,cs,dx,dz);
    Sum23 p=collect23(ux,uz,-sn,cs,rw,rl,w,l);
    Sum23 r=collect23(-dx,-dz,sn,cs,w,l,rw,rl);
    int n=p.n+r.n;
    if(!n)return 0;
    int x =ratioW5(mul(cs,p.x,15)+mul(sn,p.z,15)+r.x+r.n*dx,n);
    int z =ratioW5(mul(-sn,p.x,15)+mul(cs,p.z,15)+r.z+r.n*dz,n);
    Point23 a=face23(rot23(cs,-sn,x,z),rot23(sn,cs,x,z),ux,uz,rw,rl);
    Point23 b=face23(x-dx,z-dz,-dx,-dz,w,l);
    *outX=dx+b.x-rot23(cs,sn,a.x,a.z);
    *outZ=dz+b.z-rot23(-sn,cs,a.x,a.z);
    return 1;
}
// 1578C4..157A06, scaled in metres per simulation tick, independent of speed.
static inline int response23(int active,int penetration,int residual){
    int next=active?mul(penetration,36045,16):residual/2;
    return clamp(next,-8192,8192);
}
#endif
