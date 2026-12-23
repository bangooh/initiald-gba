#ifndef TOUR_RED72_CARD_H
#define TOUR_RED72_CARD_H
extern unsigned char mirror72[32768];
extern volatile unsigned status72,device72,gen72,pages72,attempts72;
extern volatile int bank72;
extern volatile unsigned char dirty72,offline72;
extern int red72io(int writing);
#define DRIVER_SRAM ((volatile unsigned char*)mirror72)
#define TOUCH72() (dirty72=1)
#endif
