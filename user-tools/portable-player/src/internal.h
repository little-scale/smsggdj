#ifndef INTERNAL_H
#define INTERNAL_H
#include "smdj.h"
#include "psg.h"
#include "../vendor/emu2413/emu2413.h"
enum {PH=256, CH=0xe00, GRID=0x1300, INS=0x1500, TAB=0x1600, GR=0x1a00, NONE=255};
enum {ATK,HOLD,DECAY,KILL,IDLE,FM_HOLD,DRUM_HOLD};
typedef struct {
    uint8_t row,chain,step,phrase,line,inst,transpose,note;
    uint8_t stage,pace,volume,peak,env,pitched;
    uint8_t sweep,vib,trem,vphase,tphase,fine,arp,arpstep;
    uint8_t delay,raw,slide,retrigger,interval,fade,repeatPeak;
    uint8_t table,tr,tick,speed,pitch;
    int16_t bend;
} Lane;
typedef struct {uint16_t tone[3]; uint8_t att[4],noise,pan;} Registers;
typedef struct {uint16_t period; uint8_t att,note;} Tap;
typedef struct {
    uint8_t mode,owner,host,speed,hold,low,byte,wave,replacing;
    unsigned pos,end,slot,pendingSpeed,delay;
    uint16_t phase,inc;
    uint64_t next,started;
} Dac;
typedef struct {
    Lane lane[4];
    Registers shadow,sent;
    uint8_t grooves[256],groove,pos,wait,plays[52],gate,head;
    Tap echo[64];
    uint16_t seed;
    Psg chip;
    Dac dac;
    uint8_t pan;
    int32_t level[4],dc[8];
    uint64_t time,nextChip,nextFrame;
    uint64_t frameBase;
    uint64_t nextFm;
    int16_t fmLevel[9];
    uint8_t rhythm,drumVolume[3],preset,program,fmRoute;
} State;
struct Smdj {
    uint8_t data[6912],echo[8];
    const uint8_t *pool;
    uint8_t *custom;
    OPLL *fm;
    uint8_t presets[64];
    uint8_t gain[SMDJ_MAX_OUTPUTS];
    unsigned row,seed;
    unsigned machine,pal,rate,hz,frameClocks,mask,loaded,running,warnings,offset;
    Observer observer;
    uint64_t (*replay)(Smdj *,void *);
    void *user;
    State s;
};
void engine_init(Smdj *,unsigned,unsigned);
unsigned startup_clocks(Smdj *,unsigned);
unsigned row_work(Smdj *);
void dac_speed(Smdj *,unsigned);
void reset_chip(Smdj *);
extern const uint8_t stock_pool[];
void dac_start(Smdj *,Lane *,unsigned,unsigned);
void dac_stop(Smdj *);
void dac_feed(Smdj *);
void engine_tick(Smdj *);
void fm_reset(Smdj *);
void fm_step(Smdj *);
void fm_trigger(Smdj *,Lane *,const uint8_t *);
void fm_volume(Smdj *,Lane *,unsigned);
void fm_pitch(Smdj *,Lane *,unsigned);
void fm_off(Smdj *,Lane *,int);
void write_port(Smdj *,unsigned,unsigned);
void mix_frame(Smdj *,int16_t *,int16_t *);
#endif
