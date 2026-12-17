#include "internal.h"
#include "tables.h"

unsigned smdj_outputs(const Smdj *p){return p->fm?SMDJ_MAX_OUTPUTS:4;}
Error smdj_set_fm(Smdj *p,unsigned enabled){
    if(!p||p->running||enabled>1)return ARGUMENT;
    if(enabled&&!p->fm){
        /* One OPLL step per 72 clocks; player.c supplies the actual clock
           and integrates the individual channels at the host sample rate. */
        p->fm=OPLL_new(3600000,50000);
        if(!p->fm)return ARGUMENT;
    }else if(!enabled&&p->fm){
        OPLL_delete(p->fm);p->fm=NULL;
    }
    smdj_set_mask(p,~0u);
    return OK;
}
static const uint8_t drumPitch[]={0x20,5,0x50,5,0xc0,1};
static const uint8_t offset[]={0,1,2,2,1};
void fm_reset(Smdj *p){
    State *s=&p->s;
    if(!p->fm){s->nextFm=UINT64_MAX;return;}
    OPLL_reset(p->fm);
    OPLL_resetPatch(p->fm,0);
    s->program=s->preset=NONE;
    s->fmRoute=1;
    for(int i=0;i<3;i++){
        OPLL_writeReg(p->fm,0x16+i,drumPitch[2*i]);
        OPLL_writeReg(p->fm,0x26+i,drumPitch[2*i+1]);
        OPLL_writeReg(p->fm,0x36+i,s->drumVolume[i]=i?255:15);
    }
    OPLL_writeReg(p->fm,14,s->rhythm=0x20);
}
void fm_step(Smdj *p){
    static const uint8_t tap[]={0,1,2,3,9,11,12,13,10};
    OPLL_calc(p->fm);
    for(int i=0;i<9;i++)p->s.fmLevel[i]=p->s.fmRoute?p->fm->ch_out[tap[i]]:0;
    p->s.nextFm+=1080u*p->rate;
}
static void reg(Smdj *p,unsigned addr,uint8_t value){
    write_port(p,240,addr);write_port(p,241,value);
}
static const uint8_t *freq(Smdj *p,unsigned n){
    return (p->pal?fm_note_pal:fm_note_ntsc)+n*2;
}
void fm_pitch(Smdj *p,Lane *l,unsigned n){
    unsigned c=l-p->s.lane;
    const uint8_t *f=freq(p,n);
    reg(p,0x10+c,f[0]);reg(p,0x20+c,f[1]|0x30);
}
static unsigned mapped(Lane *l){return l->note%12%5;}
static void drum_volume(Smdj *p,unsigned drum,unsigned vol){
    unsigned i=offset[drum],shift=drum==2||drum==4?4:0;
    uint8_t *v=p->s.drumVolume+i;
    *v=(*v&~(15<<shift))|((15-vol)<<shift);
    reg(p,0x36+i,*v);
}
static unsigned patch(unsigned v){return (v&15)?v&15:1;}
void fm_volume(Smdj *p,Lane *l,unsigned vol){
    const uint8_t *a=p->data+INS+16*l->inst;
    if(a[0]==4)reg(p,0x30+(l-p->s.lane),((a[11]?0:patch(a[4]))<<4)|(15-vol));
    if(a[0]==5)drum_volume(p,mapped(l),vol);
}
void fm_off(Smdj *p,Lane *l,int drum){
    if(drum)reg(p,14,p->s.rhythm&=~(16>>mapped(l)));
    else {reg(p,0x20+(l-p->s.lane),0);l->pitched=0;}
}
void fm_trigger(Smdj *p,Lane *l,const uint8_t *a){
    State *s=&p->s;
    unsigned c=l-s->lane,hold=a[3]&15;
    const uint8_t *f=freq(p,l->note);
    if(a[0]==4){
        unsigned voice=patch(a[4]);
        if(s->program!=NONE){
            voice=patch(s->program);s->program=NONE;
        }else if(a[11]){
            voice=0;
            if(s->preset!=a[11]){
                s->preset=a[11];
                for(int i=0;i<8;i++)reg(p,i,p->presets[8*(s->preset-1)+i]);
            }
        }
        int num=f[0]+256*(f[1]&1)+(int8_t)l->fine;
        num=num<0?0:num>511?511:num;
        reg(p,0x20+c,0);reg(p,0x30+c,(voice<<4)|(15-l->peak));
        reg(p,0x10+c,num);reg(p,0x20+c,(f[1]&~1)|(num>>8)|0x30);
        l->pitched=1;
    }else{
        l->table=NONE;
        unsigned fixed=a[4]&7,drum=mapped(l);
        if(fixed&&fixed<=5){
            drum=fixed-1;
            reg(p,0x16+offset[drum],f[0]);reg(p,0x26+offset[drum],f[1]);
        }else for(int i=0;i<3;i++){
            reg(p,0x16+i,drumPitch[i*2]);reg(p,0x26+i,drumPitch[i*2+1]);
        }
        drum_volume(p,drum,l->peak);
        reg(p,14,s->rhythm&=~(16>>drum));
        reg(p,14,s->rhythm|=16>>drum);
    }
    l->peak=0;l->pace=2*hold;
    l->stage=hold&&hold!=15?(a[0]==4?FM_HOLD:DRUM_HOLD):IDLE;
}
