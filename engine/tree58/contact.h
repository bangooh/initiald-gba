// R58. The projected road edge + original lateral clearance already give
// the rail-relative X in place(). Anchor by the last opaque trunk pixel.
// Read the BG1 silhouette committed to the display, never the pending cut.
#include "../build/tree58.h"
static inline int edge58(const u8 *map,const u8 *line,int u){
    unsigned j=(unsigned)u>>3;
    int a=line[j],b=line[j+1];
    return map[((15*a+b+7)<<3)+(u&7)];
}
// Cache only the last displayed trunk for each nearby landmark. The exact
// record, view and immediately preceding display frame must all match.
// A wrapped frame counter can at most disable the filter for one frame.
static u32 rootsSeen58[128];
static inline int treeFoot58(int kind,int flip,int x,int base,int height,int record){
    unsigned t=kind-TREE_FIRST70;
    int h=height>64?64:height;
    const signed char *stem=root70+(t*2+flip)*130+2*h;
    int u=clamp(x+stem[0]+(pan&7),0,247);
    const u8 *map=seam58+frontView*(65*128);
    // The road can descend one more line after BG1 scroll saturates.
    int road=horizon+4+(hillTop>3+HILL_DROP),ground=edge58(map,support,u);
    int wall=edge58(map,wall58,u);
    int root=base+stem[1];
    if(ground>road)ground=road;
    // A trunk well below the shoulder is already occluded by BG2. Pulling
    // it onto a passing strip of rock would reveal an entire nearby tree.
    u32 stamp=(((unsigned)record>>7 | (unsigned)frontView<<7)<<24)
            | ((unsigned)(u16)frame<<8);
    u32 *slot=rootsSeen58+(record&127),last=*slot;
    int seen=(last&~255u)==stamp-256;
    int prev=seen?(int)(last&255):root;
    // R61 bumper view: a new trunk below the road stays occluded until its
    // uncorrected contact rises above the road or it was already visible.
    // Keep a tree on the crest until the wall recedes. A moving camera
    // must not release it into the wall as its uncorrected foot drops.
    if(wall<road && root>wall && (root<road+(frontView?0:8) || prev<road))root=wall;
    // R64. Round the grass contact depth to the nearest pixel. A trunk
    // approaching its 64 px cap already needs the full four pixels of
    // contact before crossing a steep cell near the edge of the screen.
    // Never extend through stone or past the start of the road surface.
    int soil=ground+((h+8)>>4);
    if(soil>road)soil=road;
    if(soil>wall)soil=wall;
    if(root<soil)root=soil;
    if(seen)root=clamp(root,prev-6,prev+4);
    if(root<ground)root=ground;
    // If the shoulder concealed the trunk, let the rock pass first.
    // A one-pixel margin prevents a change in road Y from re-arming it.
    if(root<road && prev>=road-1 && root>wall+7)root=road;
    *slot=stamp|root;
    return root-stem[1];
}
