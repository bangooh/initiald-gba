#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "../garage/wheels25/test.c"
#define FAST __attribute__((noinline))
#include "rear.h"
extern const u32 truenoArt[];
#include "../garage/turn22/turn.h"
#define LAMP34_PORTABLE
#include "../lamp34/lamp.h"
static unsigned char body[10240],output[10240];
static void readbody(FILE *f){
    memset(body,0,sizeof body);
    for(;;){
        uint16_t a[2];
        assert(fread(a,2,2,f)==2);
        if(!a[1])break;
        assert(a[0]+4*a[1]<=10240);
        assert(fread(body+a[0],4,a[1],f)==a[1]);
    }
}
