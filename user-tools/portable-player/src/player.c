#include "internal.h"
#include "tables.h"
#include <stdlib.h>
#include <string.h>

Smdj *smdj_create(unsigned machine,unsigned video,unsigned rate){
    if(machine>GAME_GEAR||video>VIDEO_NTSC||
       (rate!=44100&&rate!=48000&&rate!=96000)) return NULL;
    Smdj *p=calloc(1,sizeof *p);
    if(!p) return NULL;
    p->machine=machine;p->rate=rate;p->mask=15;p->pool=stock_pool;
    memcpy(p->presets,stock_presets,64);
    memset(p->gain,100,sizeof p->gain);
    p->hz=machine==SMS_PAL?53203424:53693175;
    p->frameClocks=3420*(machine==SMS_PAL?313:262);
    p->pal=video==VIDEO_MATCH?machine==SMS_PAL:video==VIDEO_PAL;
    return p;
}
void smdj_destroy(Smdj *p){
    if(!p)return;
    if(p->fm)OPLL_delete(p->fm);
    free(p->custom);free(p);
}
void smdj_observe(Smdj *p,Observer fn,void *user){p->observer=fn;p->user=user;}
void smdj_set_mask(Smdj *p,unsigned mask){p->mask=mask&((1u<<smdj_outputs(p))-1);}
Error smdj_set_gain(Smdj *p,unsigned output,unsigned percent){
    if(!p||output>=smdj_outputs(p)||percent>100)return ARGUMENT;
    p->gain[output]=percent;
    return OK;
}
void write_port(Smdj *p,unsigned port,unsigned value){
    if(port==127) psg_write(&p->s.chip,value);
    if(p->fm&&(port==240||port==241))OPLL_writeIO(p->fm,port&1,value);
    if(port==242)p->s.fmRoute=value&1;
    if(port==6 && p->machine==GAME_GEAR) p->s.pan=value;
    if(p->observer) p->observer(p->user,p->s.time/p->rate,port,value);
}
void reset_chip(Smdj *p){
    memset(&p->s,0,sizeof p->s);
    fm_reset(p);
    psg_reset(&p->s.chip);p->s.pan=255;
    p->s.dac.next=UINT64_MAX;
    psg_write(&p->s.chip,0xe4);
    /* The stopped tracker has already flushed note 0 on each tone. This
       matters when the very first note does not dirty its period shadow. */
    unsigned initial=(p->pal?note_table_pal:note_table_ntsc)[0];
    for(unsigned c=0;c<3;c++){
        psg_write(&p->s.chip,128+32*c+(initial&15));
        psg_write(&p->s.chip,initial>>4);
    }
}
Error smdj_start(Smdj *p,unsigned row,unsigned seed){
    if(!p||!p->loaded||row>=128||seed>65535) return ARGUMENT;
    p->row=row;p->seed=seed;
    reset_chip(p);
    engine_init(p,row,seed?seed:1);
    p->s.nextFrame=(uint64_t)startup_clocks(p,row)*p->rate;
    p->running=1;
    return OK;
}
uint32_t smdj_position(const Smdj *p,unsigned c){
    if(!p||!p->running||c>=4) return UINT32_MAX;
    const Lane *l=&p->s.lane[c];
    return l->row|((uint32_t)l->step<<8)|((uint32_t)l->phrase<<16)|((uint32_t)l->line<<24);
}

static void next_tick(Smdj *p){
    State *s=&p->s;
    uint64_t frame=(uint64_t)p->frameClocks*p->rate;
    int first=!s->frameBase;
    if(first)s->frameBase=s->time/frame*frame;
    engine_tick(p);
    /* The main loop runs after the VBlank feeder, and takes
       longer on row boundaries than on envelope-only ticks. */
    /* A long column scan can cross VBlank. If we armed the
       DAC during blanking, the pending tick can run immediately. */
    int catchup=first&&s->frameBase&&s->dac.mode&&
        s->time-s->frameBase<frame-(uint64_t)192*3420*p->rate;
    if(!catchup)s->frameBase+=frame;
    /* A late first FM write plus patch, key-on and the PSG
       flush can cross the next VBlank before the loop waits. */
    if(first&&p->fm&&s->time+(uint64_t)9000*15*p->rate>=s->frameBase&&
        s->time<s->frameBase)s->frameBase+=frame;
    unsigned work=s->wait==1?10000:5600;
    if(s->dac.mode&&!catchup){
        if(s->dac.mode==2){
            work+=(p->pal?59:34)*458+1070+(p->machine==GAME_GEAR?210:0);
        }else{
            if(s->wait==1)work=row_work(p);
            work+=(p->pal?59:34)*480;
        }
    }
    if(catchup)work=(unsigned)((s->time-s->frameBase)/(15*p->rate))+6000;
    s->nextFrame=s->frameBase+(uint64_t)work*15*p->rate;
    if(s->nextFrame<=s->time)s->nextFrame+=frame;
}

unsigned smdj_loop_frames(Smdj *p,unsigned loops,unsigned limit,unsigned *skip){
    if(!p||!p->running||!skip||!loops||p->replay)return 0;
    Observer old=p->observer;
    p->observer=NULL;
    smdj_start(p,p->row,p->seed);
    State *s=&p->s;
    *skip=(unsigned)(s->nextFrame/p->hz);
    unsigned result=0;
    uint32_t start[4]={0};
    int seen=0;
    /* Follow the actual sequencer (including H, groove and tempo changes).
       A loop requires all lanes to return together, not the shortest one.
       Skip the chip mixer during this bounded dry run. */
    while(s->nextFrame/p->hz<=(uint64_t)limit+*skip){
        while(s->dac.next<s->nextFrame){
            s->time=s->dac.next;
            dac_feed(p);
        }
        s->time=s->nextFrame;
        int row=s->wait==1;
        next_tick(p);
        if(!row)continue;
        int active=0,same=1;
        for(unsigned c=0;c<4;c++){
            uint32_t pos=smdj_position(p,c);
            if((pos&255)==NONE)continue;
            active=1;
            if(!seen)start[c]=pos;
            if(start[c]!=pos)same=0;
        }
        if(!active)break;
        if(seen&&same&&!--loops){result=(unsigned)(s->time/p->hz-*skip);break;}
        seen=1;
    }
    smdj_start(p,p->row,p->seed);
    p->observer=old;
    return result;
}

/* Exact box integration in master clocks * sample rate. One output interval
 * is hz units; each chip step is 240*rate. No drift across host buffers.
 * A trace source replaces the sequencer for isolated chip comparisons. */
void mix_frame(Smdj *p,int16_t *mix,int16_t *stems){
    State *s=&p->s;
    uint64_t end=s->time+p->hz;
    int64_t area[8]={0},fmArea[9]={0};
    while(s->time<end){
        if(s->time==s->nextFrame){
            if(p->replay) {
                s->nextFrame=p->replay(p,p->user);
            } else {
                next_tick(p);
            }
        }
        if(s->time==s->dac.next)dac_feed(p);
        if(s->time==s->nextFm)fm_step(p);
        if(s->time==s->nextChip){
            psg_step(&s->chip,s->level);
            s->nextChip+=240u*p->rate;
        }
        uint64_t to=s->nextChip<end?s->nextChip:end;
        if(s->nextFrame<to) to=s->nextFrame;
        if(s->dac.next<to)to=s->dac.next;
        if(p->fm){
            if(s->nextFm<to)to=s->nextFm;
            for(int i=0;i<9;i++)fmArea[i]+=s->fmLevel[i]*(int64_t)(to-s->time);
        }
        for(unsigned c=0;c<4;c++){
            int64_t a=(int64_t)s->level[c]*(int64_t)(to-s->time);
            if(s->pan&(16u<<c)) area[2*c]+=a;
            if(s->pan&(1u<<c)) area[2*c+1]+=a;
        }
        s->time=to;
    }
    int sum[2]={0};
    for(unsigned i=0;i<8;i++){
        /* Unipolar 0..2800; DC blocker per physical stereo tap, ~14 Hz.
           Fixed point Q16, stepped after resampling, not between DAC writes. */
        int x=(int)((area[i]*65536/p->hz)*2800/32767);
        int delta=x-s->dc[i];
        s->dc[i]+=(int)((int64_t)delta*86/p->rate);
        int v=delta/65536;
        if(stems) stems[i]=(int16_t)v;
        if(p->mask&(1u<<(i/2))) sum[i%2]+=v*p->gain[i/2]/100;
    }
    if(p->fm)for(int i=0;i<9;i++){
        int v=(int)(fmArea[i]*2/p->hz);
        if(stems)stems[8+2*i]=stems[9+2*i]=(int16_t)v;
        if(p->mask&(16u<<i)){v=v*p->gain[4+i]/100;sum[0]+=v;sum[1]+=v;}
    }
    if(mix) for(int i=0;i<2;i++)
        mix[i]=(int16_t)(sum[i]<-32768?-32768:sum[i]>32767?32767:sum[i]);
}
Error smdj_render(Smdj *p,unsigned frames,int16_t *mix,int16_t *stems){
    if(!p||!p->running||frames>SMDJ_MAX_BLOCK) return ARGUMENT;
    for(unsigned i=0;i<frames;i++)
        mix_frame(p,mix?mix+i*2:NULL,stems?stems+i*2*smdj_outputs(p):NULL);
    return OK;
}
