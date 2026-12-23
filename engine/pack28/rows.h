#ifndef ROAD_ROWS28_H
#define ROAD_ROWS28_H
#ifdef P28_EDGES
// nl/nr are a function of the magnitude of this segment's width change.
// Keep the stretch used on every scanline in the same record as the widths.
#ifdef ROAD43
typedef struct {short l,r;} Edge;
extern const u16 scale43[];
extern const int origin43[];
_Static_assert(sizeof(Edge)==4,"packed width stride");
#else
typedef struct { short l,r,stretch; } Edge;
_Static_assert(sizeof(Edge)==6,"compressed edge stride");
#endif
extern const u16 edgeNormal28[];
static inline int wallScale28(int slope){
    return edgeNormal28[slope<0?-slope:slope];
}
#else
typedef struct { short l,r,stretch,nl,nr; } Edge;
#endif

#ifdef P28_SURFACE
#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "GBA road tables require little-endian bitfields"
#endif
// Both heights and slopes stay in their original fixed-point units. y and
// bank for adjacent rows can be read as two consecutive aligned words.
#ifdef ROAD43
typedef struct { unsigned int scale:11; unsigned int level:21; } Section;
static inline int bank43(int c){
    int b=(c*3)/2;
    return b>480?480:b< -480?-480:b;
}
static inline int surfaceWorld28(const Section *base,unsigned end,unsigned row){
    (void)end;
    return 4096+base[row].scale;
}
_Static_assert(sizeof(Section)==4,"packed road stride");
#else
typedef struct { signed int bank:10; signed int y:22; } Section;
_Static_assert(sizeof(Section)==4,"compressed surface stride");
static inline int surfaceWorld28(const Section *base,unsigned end,unsigned row){
    // A route has end+2 rows, including the last interpolation guard.
    const u16 *world=(const u16 *)(base+end+2);
    return world[row];
}
#endif
#else
typedef struct { int y; short bank,world; } Section;
#endif
#endif
