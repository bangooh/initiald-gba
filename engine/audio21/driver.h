// R22. Predecoded source control points at 32 rpm spacing for both pedal
// states. PCM is mono signed 8-bit. Q14 steps already include the GBA timer.
#ifdef S30_PCM
#include "../build/s30/loops.h"
#else
#include "../sound22/loops.h"
#endif
typedef struct {u8 id,gain;u16 step;} EnginePoint21;
#include "../sound22/lookup.h"
extern const pcm8 engineSamples21[];
static struct {
    int secondary;
    unsigned pos,step;
    int mainGain,secondaryGain;
} layer21;
static void chooseEngine21(unsigned model,int rpm,int load){
    int index=(clamp(rpm,800,12000)-800+16)>>5;
    EnginePoint21 p[2];
    readEngine22(model,load,index,p);
    int a=p[0].id,b=p[1].id;
    int old=music.engine,other=old<0?-1:layer21.secondary;
    // A crossing of levels may swap the slots. Preserve the phase of
    // both surviving voices and restart only genuinely new loops.
    unsigned x=music.enginePos,y=layer21.pos;
    music.enginePos=a==old?x:a==other?y:0;
    layer21.pos=b==old?x:b==other?y:0;
    music.engine=a;music.rate=p[0].step;layer21.mainGain=p[0].gain;
    layer21.secondary=b;layer21.step=p[1].step;layer21.secondaryGain=p[1].gain;
}
