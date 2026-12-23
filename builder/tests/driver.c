#include "../src/builder.h"
#include "../src/embedded.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int onprogress(enum Stage stage, unsigned p,void *ctx) {
    unsigned *info=ctx;
    if (p<info[0] || p>100 || stage>STAGE_DONE) abort();
    info[0]=p;
    return p<info[1];
}
int main(int argc, char **argv) {
    if (argc!=5) return 64;
    unsigned info[2]={0,(unsigned)atoi(argv[4])};
    int rc=strcmp(argv[2],"embedded")==0 ?
        builder_run_memory(argv[1],embedded_package,embedded_package_size,argv[3],onprogress,info):
        builder_run(argv[1],argv[2],argv[3],onprogress,info);
    if (!rc && info[0]!=100) abort();
    fprintf(stderr,"%u %s\n",info[0],builder_message(rc));
    return rc;
}
