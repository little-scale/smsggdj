#include <stdint.h>
static inline void le16(uint8_t *p,unsigned v){p[0]=v;p[1]=v>>8;}
static inline void le32(uint8_t *p,unsigned v){le16(p,v);le16(p+2,v>>16);}
static inline void header(uint8_t *p,unsigned rate,unsigned frames){
    memcpy(p,"RIFF....WAVEfmt ",16);
    le32(p+4,frames*4+36);le32(p+16,16);le16(p+20,1);le16(p+22,2);
    le32(p+24,rate);le32(p+28,rate*4);le16(p+32,4);le16(p+34,16);
    memcpy(p+36,"data",4);le32(p+40,frames*4);
}
