/* One volume-register stream shared by all four lanes. Audio data only:
 * no ROM code or SRAM is mapped by the player. */
#include "internal.h"
#include "tables.h"
#include <stdlib.h>
#include <string.h>
#define POOL 98304
static unsigned word(const uint8_t *b){return b[0]+256u*b[1];}
Error smdj_load_bank(Smdj *p,const uint8_t *data,size_t len){
    if(!p||!data||(len!=POOL&&len!=131072))return BANK;
    const uint8_t *b=data+len-POOL;
    if(memcmp(b,"SMPL",4)||b[4]!=1||b[5]>64||!word(b+6))return BANK;
    for(unsigned i=0;i<b[5];i++){
        const uint8_t *e=b+8+10*i;
        unsigned start=word(e+1),size=word(e+3);
        if(!size)continue;
        if(e[0]<2||e[0]>7||start<0x8000||start+size>0xc000||
           (e[0]==2&&start<0x8000+648))return BANK;
    }
    const uint8_t *patch=stock_presets;
    if(len==131072){
        const uint8_t *marker=NULL;
        for(size_t i=0;i+6<=32768;i++)if(!memcmp(data+i,"FMPRST",6)){
            if(marker||i+112>32768||data[i+6]!=1||data[i+7]!=8)return BANK;
            marker=data+i;
        }
        if(!marker)return BANK;
        patch=marker+8;
    }
    uint8_t *copy=malloc(POOL);
    if(!copy)return BANK;
    memcpy(copy,b,POOL);
    memcpy(p->presets,patch,64);
    free(p->custom);p->custom=copy;p->pool=copy;p->running=0;
    return OK;
}
void dac_stop(Smdj *p){
    Dac *d=&p->s.dac;
    if(d->mode)write_port(p,127,0x9f+32*d->host);
    d->mode=0;d->next=UINT64_MAX;
}
/* A frame starts at VBlank. The Z80 runs a software feeder there and
 * uses a two-line VDP interrupt through the active 192 lines. Account for
 * the longer paths through smp_feed_any consuming early active slots. */
static unsigned vb_cycles(const Dac *d){
    if(d->mode==2)return 458;
    if(d->speed==1)return 490;
    if(d->speed==2)return 507;
    if(d->speed==3)return d->hold?(d->low?552:588):436;
    return d->low?462:498;
}
static void schedule(Smdj *p,int trigger){
    Dac *d=&p->s.dac;
    const uint64_t tick=15u*p->rate,now=p->s.time/tick;
    const unsigned frame=p->frameClocks/15,blank=frame-192*228;
    uint64_t base=now/frame*frame;
    /* Allow for wav_copybuf relative to the KIT startup estimate.
       When armed mid-display, the pending IRQ runs immediately after EI. */
    unsigned phase=now-base;
    if(trigger&&d->mode==2)phase+=32*92+(p->machine==GAME_GEAR?72:0);
    const unsigned budget=p->pal?59:34;
    if(!trigger&&!phase)d->slot=0;
    if(!trigger&&d->slot<budget){
        d->slot++;
        unsigned cycles=vb_cycles(d);
        if(!phase&&d->mode==1&&d->speed==3)cycles-=15;
        d->next=p->s.time+tick*cycles;
        return;
    }
    unsigned next=blank+456;
    if(!trigger&&d->slot==budget&&phase>blank){
        /* PAL 1x can have a line IRQ pending after the software loop.
           The shorter low-nibble handler can squeeze in a second write. */
        if(d->mode==1&&!d->speed&&phase+190<blank+912&&phase>blank+456){
            d->slot++;
            d->next=(base+blank+3*456-32)*tick;
            return;
        }
        phase+=228;
    }
    if(!trigger&&d->mode==1&&phase==blank+3*456-32){
        d->next=p->s.time+237*tick;
        return;
    }
    if(trigger&&d->mode==2&&phase>=next){
        d->slot=budget+1;
        d->next=(base+phase+455)*tick;
        return;
    }
    if(!trigger&&d->mode==2&&d->slot>budget&&phase%456>420)
        phase+=40; /* pending handler still busy at the next edge */
    if(phase>=next){
        next+=((phase-next)/456+1)*456;
        if(trigger&&next-phase<(d->replacing?370u:240u))next+=456;
    }
    if(next>frame){
        d->slot=1;
        d->next=(base+frame+vb_cycles(d))*tick;
    }else{
        d->slot=budget+1;
        d->next=(base+next)*tick;
    }
}
void dac_speed(Smdj *p,unsigned v){
    Dac *d=&p->s.dac;
    if(d->mode!=1)return;
    /* S is dispatched after smp_play re-enables line interrupts. During
       active display its return path and command scan can be preempted. */
    uint64_t frame=(uint64_t)p->frameClocks*p->rate;
    if(d->started==p->s.time&&p->s.time%frame>=frame-(uint64_t)192*3420*p->rate){
        d->pendingSpeed=v;
        /* Return/dispatch costs ~600 T-states, plus the pending line
           interrupt. Estimate remaining IRQ opportunities from scan phase. */
        unsigned phase=(unsigned)(p->s.time/(15u*p->rate)+d->owner*190)%456;
        d->delay=1+(600+phase)/220;
    }else{
        d->delay=0;d->speed=v;d->hold=0;
    }
}
void dac_start(Smdj *p,Lane *l,unsigned c,unsigned override){
    State *s=&p->s;
    const uint8_t *a=p->data+INS+16*l->inst;
    Dac d={0};
    d.replacing=s->dac.mode!=0;
    d.owner=c;
    if(a[0]==2){
        unsigned slot=8*(a[2]&7)+(l->note&7);
        if(slot>=p->pool[5])return;
        const uint8_t *e=p->pool+8+10*slot;
        if(!word(e+3))return;
        d.host=c==3?2:c;
        d.pos=(e[0]-2)*16384+word(e+1)-0x8000;
        d.end=d.pos+word(e+3);
        d.speed=a[4]<4?a[4]:0;d.mode=1;
    }else{
        d.host=2;d.mode=2;
        d.wave=(override==NONE?a[4]:override)&7;
        d.inc=(p->pal?winc_table_pal:winc_table_ntsc)[l->note];
    }
    dac_stop(p);
    write_port(p,127,0x81+32*d.host);write_port(p,127,0);
    s->sent.tone[d.host]=s->shadow.tone[d.host]=1;
    d.started=s->time;
    s->dac=d;
    schedule(p,1);
}
void dac_feed(Smdj *p){
    Dac *d=&p->s.dac;
    static const uint8_t logcode[]={0,0,1,1,1,2,2,3,3,4,5,6,7,9,12,15};
    unsigned v=0;
    if(d->mode==2){
        d->phase+=d->inc;
        v=logcode[p->data[32*d->wave+((d->phase>>8)&31)]&15];
    }else{
        if(d->speed==3&&(d->hold^=1))goto next;
        if(d->speed==1||d->speed==2){
            if(d->pos>=d->end){dac_stop(p);return;}
            /* In v0.48 the phase bit in C' also reaches the fast OR C. */
            v=(p->pool[d->pos]>>4)|d->low;d->pos+=d->speed;
        }else if(d->low){
            v=d->byte&15;d->low=0;
        }else{
            if(d->pos>=d->end){dac_stop(p);return;}
            d->byte=p->pool[d->pos++];v=d->byte>>4;d->low=1;
        }
    }
    write_port(p,127,0x90+32*d->host+v);
next:
    if(d->delay&&!--d->delay){d->speed=d->pendingSpeed;d->hold=0;}
    schedule(p,0);
}
