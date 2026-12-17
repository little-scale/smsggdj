#include "internal.h"
#include "tables.h"
#include <string.h>

static int clamp(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static int note(int v){return clamp((int8_t)v,0,110);}
static int period(Smdj *p,int n){return (p->pal?note_table_pal:note_table_ntsc)[n];}
static int cell(Smdj *p,int c,int r){return p->data[GRID+4*r+c];}
static int top(Smdj *p,int c,int r){
    while(r>0&&cell(p,c,r-1)!=NONE) --r;
    return r;
}
static int start_row(Smdj *p,int c,int r){
    if(cell(p,c,r)!=NONE) return r;
    for(int i=r-1;i>=0;--i) if(cell(p,c,i)!=NONE) return top(p,c,i);
    for(int i=r+1;i<128;++i) if(cell(p,c,i)!=NONE) return i;
    return NONE;
}
/* col_start_pop scans up, then col_next_pop searches down from zero.
   A failed cnp_l iteration (including col_cell) costs 174 Z80 cycles.
   Estimate setup and lane work separately from the repeating tick. */
unsigned startup_clocks(Smdj *p,unsigned row){
    unsigned cycles=11000,active=0;
    for(int c=0;c<4;c++){
        int r=row;
        while(r>=0&&cell(p,c,r)==NONE) {cycles+=164;r--;}
        if(r<0){
            r=0;
            while(r<128&&cell(p,c,r)==NONE){cycles+=174;r++;}
        }
        if(r<128)active++;
    }
    /* KIT/WAV engage during the lane scan, before the other tracks and
       the end-of-tick PSG flush. Don't charge them for later lanes. */
    if(active>1)for(unsigned c=0;c<4;c++){
        int r=start_row(p,c,row);
        if(r==NONE)continue;
        unsigned ph=p->data[CH+32*cell(p,c,r)];
        if(ph==NONE)continue;
        const uint8_t *a=p->data+PH+64*ph;
        unsigned type=p->data[INS+16*(a[1]==NONE?0:a[1])];
        if(a[0]&&(type==2||type==3))return (cycles+2500+3500*c)*15;
    }
    return (cycles+active*3500)*15;
}
/* Estimate the time spent before a replacement trigger. The old sample
   keeps feeding while the Z80 scans the earlier lanes of the next row. */
unsigned row_work(Smdj *p){
    for(unsigned c=0;c<4;c++){
        Lane *l=&p->s.lane[c];
        if(l->phrase==NONE||l->line>=15)continue;
        const uint8_t *a=p->data+PH+64*l->phrase+4*(l->line+1);
        unsigned type=p->data[INS+16*(a[1]==NONE?l->inst:a[1])];
        /* DI stops the old IRQ feeder before the new latch is written.
           PAL's longer VBlank loop also defers the scan behind one IRQ. */
        if(a[0]&&type==2)return 9320+1600*c+(p->machine==GAME_GEAR?220:p->pal?540:0);
    }
    return 10000;
}
void engine_init(Smdj *p,unsigned row,unsigned seed){
    State *s=&p->s;
    s->seed=seed;s->wait=s->gate=1;
    memcpy(s->grooves,p->data+GR,256);
    memset(s->plays,255,sizeof s->plays);
    for(int i=0;i<64;i++) s->echo[i].att=15;
    for(int c=0;c<4;c++){
        Lane *l=&s->lane[c];
        l->row=start_row(p,c,row);
        l->line=l->step=l->chain=l->phrase=l->note=l->table=NONE;
        l->stage=IDLE;
        s->shadow.att[c]=15;
        /* Stopped frame_render has visited the zero-initialised note slots. */
        if(c<3) s->shadow.tone[c]=period(p,0);
    }
    s->shadow.noise=4;s->shadow.pan=255;s->sent=s->shadow;
}
static void advance(Smdj *p,int c,Lane *l){
    if(l->step!=NONE){
        const uint8_t *a=p->data+CH+32*l->chain;
        if(++l->step<16&&a[2*l->step]!=NONE){
            l->phrase=a[2*l->step];l->transpose=a[2*l->step+1];return;
        }
        if(l->row<127&&cell(p,c,l->row+1)!=NONE) l->row++;
        else l->row=top(p,c,l->row);
    }
    l->chain=cell(p,c,l->row);
    const uint8_t *a=p->data+CH+32*l->chain;
    l->phrase=a[0];l->transpose=a[1];l->step=a[0]==NONE?15:0;
}
static void trigger(Smdj *p,Lane *l,unsigned table,unsigned wave){
    const uint8_t *a=p->data+INS+16*l->inst;
    l->peak=a[1]&15;l->env=a[2];l->pace=1;l->stage=ATK;l->volume=0;
    l->sweep=a[5];l->vib=a[6];l->trem=a[7];l->fine=a[13];
    l->note=note(l->raw+a[8]);
    l->vphase=l->tphase=l->arp=l->arpstep=l->delay=l->slide=l->interval=0;
    l->pitch=l->bend=l->pitched=0;
    if(table==NONE) table=a[9];
    l->speed=a[10];l->tick=1;
    if(l->speed||l->table!=table) l->tr=0;
    l->table=table<16?table:NONE;
    if(a[0]==1){
        p->s.shadow.noise=a[4]&7;
        l->pitched=(a[4]&3)==3;
    }else if(a[0]==2||a[0]==3){
        dac_start(p,l,(unsigned)(l-p->s.lane),wave);
        l->note=l->table=NONE;l->env=0;
        if(a[0]==2) l->stage=IDLE;
    }else if(a[0]>3){
        if(p->fm)fm_trigger(p,l,a);
        else {l->stage=IDLE;l->note=l->table=NONE;}
    }
}
static void command(Smdj *p,int c,Lane *l,int id,int v){
    State *s=&p->s;
    switch(id){
    case 1:
        if(v){l->stage=KILL;l->pace=v;}
        else {
            l->volume=l->pitched=0;l->stage=IDLE;l->table=NONE;
            if(p->fm)fm_off(p,l,0);
            if(s->dac.mode==1&&s->dac.owner==c)dac_stop(p);
        }
        l->peak=0;
        break;
    case 3:
        l->table=v<16?v:NONE;
        if(v<16){l->tr=0;l->tick=1;}else l->pitch=0;
        break;
    case 4:l->arp=v;l->arpstep=0;break;
    case 5:l->env=v;break;
    case 6:l->fine=v;break;
    case 8:s->shadow.noise=v&7;l->pitched=(v&3)==3;break;
    case 9:l->sweep=v;break;
    case 11:l->vib=v;break;
    case 13:l->trem=v;break;
    case 16:
        if(v&15){
            l->retrigger=l->interval=v&15;
            l->fade=v>>4;l->repeatPeak=l->peak;
        }
        break;
    case 17:
        s->shadow.pan=(s->shadow.pan&~(17<<c))|(((v&240?16:0)|(v&15?1:0))<<c);
        break;
    case 19:if(v<4)dac_speed(p,v);break;
    case 21:
        l->peak=clamp(v,0,15);
        if(p->fm)fm_volume(p,l,l->peak);
        break;
    case 25:s->gate=v!=0;break;
    }
}
static void step(Smdj *p,int c){
    State *s=&p->s;Lane *l=&s->lane[c];
    if(l->row==NONE) return;
    l->line=(l->line+1)&15;
    for(int hops=0;hops<16;hops++){
        if(!l->line) advance(p,c,l);
        if(l->phrase==NONE) return;
        if(!l->line) s->plays[l->phrase]++;
        int play=s->plays[l->phrase];
        const uint8_t *a=p->data+PH+l->phrase*64+l->line*4;
        int id=a[2],v=a[3];
        if(a[1]!=NONE) l->inst=a[1];
        if(a[0]){
            int n=note(a[0]-1+(p->data[INS+16*l->inst]==2?0:l->transpose));
            if(id==18&&!(v&(1<<(play&7)))) return;
            if(id==23&&v!=255){
                if(!v)return;
                s->seed=(s->seed>>1)^((s->seed&1)?0xb400:0);
                if((s->seed&255)>=v)return;
            }
            if(id==24&&(v&(16<<(play&3)))) n=note(n+((v+8)&15)-8);
            l->raw=n;
            if(id==22)s->program=v;
            if(id==14&&v) l->delay=v;
            else {
                int old=l->note;
                trigger(p,l,id==3?v:NONE,id==20?v&7:NONE);
                if(id==15&&v&&old!=NONE){
                    l->bend=period(p,old)-period(p,n);l->slide=v;
                }
            }
        }
        if(id==2){if(hops<15)l->line=0;continue;}
        if(id==7){s->groove=v&15;s->pos=0;}
        else if(id==12) s->wait=v?v:1;
        else if(id==10&&v){
            uint8_t *g=s->grooves+16*s->groove;
            g[0]=g[1]=clamp((uint8_t)((p->pal?750:900)/v),1,15);g[2]=0;
        }else if(id!=3) command(p,c,l,id,v);
        return;
    }
}

static const uint8_t *table_row(Smdj *p,Lane *l){
    for(int i=0;i<16&&l->table<16;i++){
        const uint8_t *r=p->data+TAB+l->table*64+4*l->tr;
        if(r[2]!=2) return r;
        l->tr=r[3]&15;
    }
    l->table=NONE;
    return NULL;
}
static void table_step(Smdj *p,int c,Lane *l){
    if(l->table==NONE||!l->tick||--l->tick)return;
    l->tick=l->speed;
    const uint8_t *r=table_row(p,l);
    if(!r)return;
    if(r[0]<16&&l->stage<DECAY) l->volume=l->peak=r[0];
    if(p->fm&&p->data[INS+16*l->inst]==4){
        if(r[0]<16)fm_volume(p,l,r[0]);
        if(r[1]!=l->pitch)fm_pitch(p,l,note(l->note+r[1]));
    }
    l->pitch=r[1];command(p,c,l,r[2],r[3]);
    l->tr=(l->tr+1)&15;
    table_row(p,l);
}
static void envelope(Smdj *p,Lane *l){
    int atk=l->env>>4,dec=l->env&15;
    switch(l->stage){
    case ATK:{
        if(atk && --l->pace) return;
        if(atk && ++l->volume<l->peak){l->pace=atk;return;}
        l->volume=l->peak;l->peak=0;
        int hold=p->data[INS+l->inst*16+3]&15;
        if(hold){l->stage=HOLD;l->pace=hold==15?255:hold*2;return;}
        break;
    }
    case HOLD:if(l->pace==255||--l->pace)return;break;
    case DECAY:
        if(dec&&--l->pace)return;
        l->pace=dec;
        l->volume=clamp(l->volume-(dec?1:4),0,15);
        if(!l->volume)l->stage=IDLE;
        return;
    case KILL:if(!--l->pace){l->volume=0;l->stage=IDLE;}return;
    default:return;
    }
    l->stage=DECAY;l->pace=dec?dec:1;l->peak=0;
}
static int mod(uint8_t *phase,int v,const uint8_t *table){
    if(!(v&15))return 0;
    *phase+=(v>>4)*4;
    return (int8_t)table[32*(v&15)+(*phase>>3)];
}
static int pitch(Smdj *p,Lane *l){
    int arp=l->arpstep==1?l->arp>>4:l->arpstep==2?l->arp&15:0;
    int n=note(l->note+l->pitch+arp);
    l->bend-=clamp(l->bend,-l->slide,l->slide);
    l->bend+=(int8_t)l->sweep;
    int v=period(p,n)+l->bend+mod(&l->vphase,l->vib,vib_tables)+(int8_t)-l->fine;
    return clamp((int16_t)v,1,1023);
}
static void effects(Smdj *p,int c){
    State *s=&p->s;Lane *l=&s->lane[c];
    if(l->delay&&!--l->delay)trigger(p,l,NONE,NONE);
    if(l->interval&&!--l->retrigger){
        unsigned interval=l->interval;
        trigger(p,l,NONE,NONE);
        l->retrigger=l->interval=interval;
        if(p->data[INS+16*l->inst]<2)
            l->peak=l->repeatPeak=clamp(l->repeatPeak-l->fade,0,15);
    }
    table_step(p,c,l);
    if(l->arp){
        l->arpstep=(l->arpstep+1)%3;
        if(p->fm&&p->data[INS+16*l->inst]==4&&l->stage!=IDLE)
            fm_pitch(p,l,note(l->note+(l->arpstep==1?l->arp>>4:l->arpstep==2?l->arp&15:0)));
    }
    int last=l->stage;
    if((last==FM_HOLD||last==DRUM_HOLD)&&!--l->pace){
        fm_off(p,l,last==DRUM_HOLD);l->stage=IDLE;
    }
    envelope(p,l);
    if(s->dac.mode==1&&s->dac.owner==c&&last!=IDLE&&l->stage==IDLE)dac_stop(p);
    int owned=s->dac.mode&&s->dac.host==c;
    if(!owned&&c<3&&l->note!=NONE)s->shadow.tone[c]=pitch(p,l);
    if(c==3&&l->pitched&&s->dac.mode&&s->dac.host==2)
        s->shadow.noise=(s->shadow.noise&4)|2;
    else if(c==3&&l->pitched){
        s->shadow.noise|=3;
        if(l->note!=NONE){s->shadow.tone[2]=pitch(p,l);s->shadow.att[2]=15;}
    }
    if(!owned)s->shadow.att[c]=15-clamp(l->volume-mod(&l->tphase,l->trem,trem_tables),0,15);
    if(s->dac.mode==2&&s->dac.owner==c&&!l->volume)dac_stop(p);
}
static void echo(Smdj *p){
    State *s=&p->s;Registers *r=&s->shadow;
    const uint8_t *e=p->echo;
    s->echo[s->head]=(Tap){r->tone[0],r->att[0],s->lane[0].note};
    if(s->gate&&e[0]){
        if(e[5])r->pan|=0x66;
        for(int c=1;c<=e[0];c++)if(r->att[c]==15){
            if(s->dac.mode&&s->dac.host==c)continue;
            unsigned g=s->grooves[16*s->groove];
            int ticks=clamp((g?g:6)*e[c],0,63);
            Tap t=s->echo[(s->head+64-ticks)&63];
            r->tone[c]=e[5+c]&&t.note!=NONE?period(p,note(t.note+e[5+c])):t.period;
            r->att[c]=clamp(t.att+e[2+c],0,15);
            if(e[5])r->pan&=c==1?0xfd:0xbf;
        }
    }
    s->head=(s->head+1)&63;
}
static void flush(Smdj *p){
    Registers *r=&p->s.shadow,*last=&p->s.sent;
    for(int c=0;c<3;c++)if(r->tone[c]!=last->tone[c]){
        write_port(p,127,128+32*c+(r->tone[c]&15));
        write_port(p,127,r->tone[c]>>4);
    }
    for(int c=0;c<4;c++)if(r->att[c]!=last->att[c])write_port(p,127,144+32*c+r->att[c]);
    if(r->noise!=last->noise)write_port(p,127,224+r->noise);
    if(p->machine==GAME_GEAR&&r->pan!=last->pan)write_port(p,6,r->pan);
    *last=*r;
}
void engine_tick(Smdj *p){
    State *s=&p->s;
    if(!--s->wait){
        const uint8_t *g=s->grooves+s->groove*16;
        s->wait=g[s->pos]?g[s->pos]:6;
        if(++s->pos==16||!g[s->pos])s->pos=0;
        for(int c=0;c<4;c++)step(p,c);
    }
    for(int c=0;c<4;c++)effects(p,c);
    echo(p);flush(p);
}
