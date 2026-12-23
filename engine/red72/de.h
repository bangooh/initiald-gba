// Tour R72 adapter for DRED06. Keep the transport ABI and polling leaf.
typedef unsigned char B;
typedef unsigned short H;
typedef unsigned int U;
typedef volatile B V;
#define M16(x) (*(volatile H*)(x))
#define M32(x) (*(volatile U*)(x))
#define IO(x) M16(0x04000000u+(x))
#define BUS ((V*)0x0e000000u)
extern volatile U status72,device72;
#define STATUS status72
#define DEVICE device72
#define NOC __attribute__((noinline))
#define FAR __attribute__((long_call))
#define KSIZE 192
typedef union { U u[KSIZE/4]; B b[KSIZE]; } Kernel;
#define ACTIVE ((Kernel *)0x03002300u)
typedef struct { U magic,version,len,gen,hash; } Header;
typedef union { U words[1024]; B b[4096]; Header h; } Page;
typedef struct { U vector; H ie,ime,ctl,reload,wait; } Saved;
#define ONE ((B(*)(V*))(ACTIVE->b+1))
#define COPY ((void(*)(V*,B*,U))(ACTIVE->b+5))
#define COMPARE ((U(*)(V*,const B*,U))(ACTIVE->b+25))
#define FNV ((U(*)(const volatile B*,U,U))(ACTIVE->b+57))
#define IRQR 92
#define TICKS (M32((U)ACTIVE->b+KSIZE-8))
#define CHAIN (M32((U)ACTIVE->b+KSIZE-4))
extern const U kimage[];
extern void FAR select_bank(U b);
extern int FAR start_io(Saved *s);
extern void FAR end_io(Saved *s);
extern int FAR store_sector(U s,const B*buf);
