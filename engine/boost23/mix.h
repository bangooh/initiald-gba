// Data past BOOST_END23 is a copy of the loop head as long as the longest
// possible 264-sample block. This preserves the attack once per key-on.
static inline void boostMix23(i16 *mix){
    if(!boost23.step)return;
    unsigned p=addLoop(mix,boostPCM23,0x7fffffffu,boost23.pos,boost23.step,boost23.gain);
    if(p>=BOOST_END23*UNIT)p-=BOOST_LOOP23*UNIT;
    boost23.pos=p;
}
