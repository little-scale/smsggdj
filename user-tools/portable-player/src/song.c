#include "internal.h"
#include <string.h>
const char *smdj_error(unsigned code){
    static const char *const msg[]={
        "OK","Open a current SMSGGDJ .smdj4 song exported by the Save Tool.",
        "Song checksum mismatch.","Invalid echo setting.","Invalid chain reference.",
        "Invalid phrase reference.","Note outside 1–111.","Invalid instrument.",
        "Invalid table reference.","Invalid command.","Invalid player argument.",
        "Invalid sample pool or SMSGGDJ ROM."
    };
    return msg[code<=BANK?code:ARGUMENT];
}
unsigned smdj_error_offset(const Smdj *p){return p->offset;}
unsigned smdj_warnings(const Smdj *p){return p->warnings;}
static Error bad(Smdj *p,Error code,unsigned offset){
    p->offset=offset;
    return code;
}
Error smdj_load_song(Smdj *p,const uint8_t *file,size_t size){
    if(!p) return ARGUMENT;
    if(!file||size!=SMDJ_SIZE||memcmp(file,"SMDJ4",5)) return bad(p,FORMAT,0);
    const uint8_t *b=file+16,*e=file+7;
    unsigned sum=0,w=0;
    for(unsigned i=0;i<6912;i++) sum+=b[i];
    if((sum&65535)!=(unsigned)(file[5]+256*file[6])) return bad(p,CHECKSUM,5);
    for(unsigned i=0;i<8;i++){
        unsigned v=e[i];
        if((i==0&&v>2)||(i>0&&i<5&&v>15)||(i>0&&i<=e[0]&&!v)||
           (i==5&&v>1)||(i>=6&&v>24&&v<232))
            return bad(p,ECHO,7+i);
    }
    for(unsigned i=PH;i<CH;i+=4){
        if(b[i]>111) return bad(p,NOTE,16+i);
        if(b[i+1]!=NONE&&b[i+1]>=16) return bad(p,INSTR,17+i);
        if(b[i+2]>25) return bad(p,COMMAND,18+i);
    }
    for(unsigned i=CH;i<GRID;i+=2)
        if(b[i]!=NONE&&b[i]>=52) return bad(p,PHRASE,16+i);
    for(unsigned i=GRID;i<INS;i++)
        if(b[i]!=NONE&&b[i]>=40) return bad(p,CHAIN,16+i);
    for(unsigned i=INS;i<TAB;i+=16){
        if(b[i]>5) return bad(p,INSTR,16+i);
        if(b[i+9]!=NONE&&b[i+9]>=16) return bad(p,TABLE,25+i);
        if(b[i]==4&&b[i+11]>8) return bad(p,INSTR,27+i);
    }
    for(unsigned i=TAB;i<GR;i+=4)
        if(b[i+2]>25) return bad(p,COMMAND,18+i);
    /* Only warn for reachable instrument selections; unused pool presets
       should not turn a fully playable song into an unsupported one. */
    for(unsigned i=GRID;i<INS;i++) if(b[i]!=NONE){
        const uint8_t *chain=b+CH+32*b[i];
        for(int j=0;j<32 && chain[j]!=NONE;j+=2){
            const uint8_t *ph=b+PH+chain[j]*64;
            for(int k=0;k<64;k+=4){
                unsigned inst=ph[k+1],cmd=ph[k+2];
                if(inst==NONE && ph[k]) inst=0;
                if(inst!=NONE){
                    const uint8_t *a=b+INS+16*inst;
                    if(a[0]==2) w|=WARN_KIT;
                    if(a[0]==3) w|=WARN_WAVE;
                    if(a[0]>=4) w|=WARN_FM;
                    if(a[9]!=NONE) w|=WARN_TABLE;
                }
                if(cmd==3) w|=WARN_TABLE;
                if(cmd==22) w|=WARN_EFFECT;
            }
        }
    }
    memcpy(p->data,b,6912);memcpy(p->echo,e,8);
    p->warnings=w;p->loaded=1;p->running=0;p->offset=0;
    return OK;
}
