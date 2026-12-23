#ifndef STEP43_H
#define STEP43_H
// ARM7TDMI. Shift a complete 8-pixel-wide column with two register
// bursts per tile. r0 points at row 0 (down) or row cut-1 (up).
// The partial tile at the foot is never allowed to touch the shadow.
static FAST __attribute__((naked)) void step43(Scan42 *start,int signedHeight,Scan42 *carry){
    __asm__ volatile(
    "push {r4-r11,lr}\n"
    "mov r12,r2\n"
    "cmp r1,#0\n"
    "blt 4f\n"
    // Down: remember the starting address of the second OBJ row.
    "add lr,r0,#2048\n"
    "mov r2,#0\nmov r3,#0\n"
    "1: cmp r1,#8\nblt 2f\n"
    "ldmia r0,{r4-r11}\n stmia r0!,{r2-r9}\n"
    "mov r2,r10\n mov r3,r11\n"
    "ldmia r0,{r4-r11}\n stmia r0!,{r2-r9}\n"
    "mov r2,r10\n mov r3,r11\n"
    "add r0,r0,#448\n cmp r0,lr\n addeq r0,r0,#2048\n"
    "sub r1,r1,#8\n b 1b\n"
    "2: cmp r1,#0\nbeq 3f\n"
    "ldmia r0,{r4,r5}\n stmia r0!,{r2,r3}\n"
    "mov r2,r4\n mov r3,r5\n"
    "sub r1,r1,#1\n b 2b\n"
    "3: stmia r12,{r2,r3}\n pop {r4-r11,pc}\n"
    // Up: walk the partial tail backwards and end at the last row of
    // the previous tile. Carry precedes the following row in OBJ memory.
    "4: rsb r1,r1,#0\n ldmia r2,{r12,lr}\n add r0,r0,#8\n"
    "5: tst r1,#7\n beq 6f\n"
    "ldmdb r0,{r4,r5}\n stmdb r0!,{r12,lr}\n"
    "mov r12,r4\n mov lr,r5\n sub r1,r1,#1\n"
    "tst r1,#7\n bne 5b\n b 7f\n"
    "6: ldmdb r0,{r4-r11}\n stmdb r0!,{r6-r11,r12,lr}\n"
    "mov r12,r4\n mov lr,r5\n"
    "ldmdb r0,{r4-r11}\n stmdb r0!,{r6-r11,r12,lr}\n"
    "mov r12,r4\n mov lr,r5\n sub r1,r1,#8\n"
    "7: cmp r1,#32\n subeq r0,r0,#2048\n sub r0,r0,#448\n"
    "cmp r1,#0\n bne 6b\n pop {r4-r11,pc}\n");
}
static __attribute__((noinline)) void shift42(int col,int cut,int amount,int restore){
    Scan42 *saved=ride42.saved[col];
    if((amount<0)^restore){
        Scan42 *last=row42(col,cut-1);
        if(mag(amount)==2)step43(last,-cut,restore?saved+1:last);
        step43(last,-cut,restore?saved:last);
    }else{
        Scan42 *p=row42(col,0);
        step43(p,cut,saved);
        if(mag(amount)==2)step43(p,cut,saved+1);
    }
}
#endif
