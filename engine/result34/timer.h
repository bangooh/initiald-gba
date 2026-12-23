#ifndef TOUR_TIMER34_H
#define TOUR_TIMER34_H
// One VBlank per OriginalTimeAttackVisit::Password owner tick.
// 16 ticks in, 16 out, then 4 black frames. The early confirm is ignored.
enum { CARD_TIME34=2479 };
typedef struct {int age,exit;} Visit34;
static inline int seconds34(const Visit34 *v){
    return v->age<CARD_TIME34?(CARD_TIME34-v->age)/80:0;
}
static inline int dim34(const Visit34 *v){
    int n=v->exit?v->exit-1:15-v->age;
    return n<0?0:n>15?16:(n*16+7)/15;
}
static inline int step34(Visit34 *v,int hit,int held){
    ++v->age;
    if(v->exit){
        if(++v->exit>20)return A;
    }else if(hit&B)return B; // retain the GBA history action
    else if(v->age>=17&&((hit&A)||(held&START)||v->age>=CARD_TIME34))v->exit=1;
    return 0;
}
#endif
