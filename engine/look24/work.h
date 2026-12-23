#ifndef LOOK24_WORK_H
#define LOOK24_WORK_H
typedef struct { unsigned n; const u8 *p[11]; } Look24;
typedef struct { Look24 layers; u8 line[144]; } LookWork24;
#endif
