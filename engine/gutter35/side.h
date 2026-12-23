#ifndef GUTTER35_SIDE_H
#define GUTTER35_SIDE_H
// Native +0x0E0 < 0 selects wheels 0/2 (right). Positive on the GBA
// means a right turn. At exactly zero the Native branch uses 1/3.
static inline int inside35(int yaw){return yaw>0?0:1;}
static inline int inGutter35(int front,int rear){
    return (front&240)==32 || (rear&240)==32;
}
#endif
