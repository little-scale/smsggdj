#include "internal.h"
#include "tables.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t song[SMDJ_SIZE];
static void read_song(const char *name){
    FILE *f=fopen(name,"rb");
    assert(f && fread(song,1,sizeof song,f)==sizeof song && fgetc(f)==EOF);
    fclose(f);
}
static void checksum(void){
    unsigned sum=0;
    for(unsigned i=16;i<sizeof song;i++)sum+=song[i];
    song[5]=sum;song[6]=sum>>8;
}
static void parser(Smdj *p){
    read_song("build/sentinel.smdj4");
    assert(song[5]==0x28&&song[6]==0xfd);
    song[15]=99;
    assert(smdj_load_song(p,song,sizeof song)==OK);
    assert(!memcmp(p->data,song+16,6912)&&!memcmp(p->echo,song+7,8));
    assert(smdj_start(p,128,1)==ARGUMENT&&smdj_start(p,0,0)==OK&&p->s.seed==1);
    assert(smdj_render(p,8193,NULL,NULL)==ARGUMENT);
    for(unsigned n=0;n<sizeof song;n++)assert(smdj_load_song(p,song,n)==FORMAT);
    assert(smdj_load_song(p,song,sizeof song+1)==FORMAT);
    song[0]^=1;assert(smdj_load_song(p,song,sizeof song)==FORMAT);song[0]^=1;
    song[5]^=1;assert(smdj_load_song(p,song,sizeof song)==CHECKSUM);song[5]^=1;
    const unsigned bad[][3]={
        {7,3,ECHO},{8,0,ECHO},{10,16,ECHO},{12,2,ECHO},{13,25,ECHO},{14,231,ECHO},
        {16+PH,112,NOTE},{17+PH,16,INSTR},{18+PH,26,COMMAND},{16+CH,52,PHRASE},
        {16+GRID,40,CHAIN},{16+INS,6,INSTR},{25+INS,16,TABLE},{18+TAB,255,COMMAND}
    };
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){
        unsigned index=bad[i][0],old=song[index];
        song[index]=bad[i][1];checksum();
        assert(smdj_load_song(p,song,sizeof song)==bad[i][2]);
        assert(smdj_error_offset(p)==index);
        song[index]=old;checksum();
        assert(p->running&&!memcmp(p->data,song+16,6912)&&!memcmp(p->echo,song+7,8));
    }
    static uint8_t pool[98304];
    memcpy(pool,stock_pool,sizeof pool);
    assert(smdj_load_bank(p,pool,sizeof pool)==OK);
    assert(smdj_load_bank(p,pool,sizeof pool-1)==BANK);
    const unsigned broken[][2]={{0,0},{4,2},{5,65},{8,1},{8,8},{10,128},{10,192},{12,255}};
    for(unsigned i=0;i<sizeof broken/sizeof *broken;i++){
        unsigned index=broken[i][0];pool[index]=broken[i][1];
        assert(smdj_load_bank(p,pool,sizeof pool)==BANK);
        pool[index]=stock_pool[index];
        assert(!memcmp(p->pool,stock_pool,sizeof pool));
    }
}
static void start(Smdj *p,unsigned row){
    checksum();
    assert(smdj_load_song(p,song,sizeof song)==OK&&smdj_start(p,row,1)==OK);
    engine_tick(p);
}
static void phrase(Smdj *p){
    for(int i=0;i<16*6;i++)engine_tick(p);
}
static void sequence(Smdj *p){
    read_song("build/tone.smdj4");
    uint8_t *b=song+16,*g=b+GRID,*a=b+PH;
    g[4]=g[8]=g[4*6]=g[4*127+1]=g[4*4+2]=0;
    start(p,4);
    Lane *l=p->s.lane;
    assert(l[0].row==0&&l[1].row==127&&l[2].row==4&&l[3].row==NONE);
    phrase(p);assert(l[0].row==1&&l[1].row==127);
    phrase(p);assert(l[0].row==2);
    phrase(p);assert(l[0].row==0);
    start(p,2);assert(l[0].row==2);
    start(p,127);assert(l[0].row==6);
    memset(g+1,255,511);g[0]=1;g[4]=0;
    start(p,0);assert(l->phrase==NONE);phrase(p);assert(l->phrase==0);
    g[0]=0;g[4]=NONE;
    a[0]=1;start(p,0);assert(p->s.chip.tone_period[0]==note_table_ntsc[0]);
    a[0]=25;a[2]=18;
    for(unsigned mask=0x55;mask<=0xaa;mask+=0x55){
        a[3]=mask;start(p,0);
        for(int i=0;i<16;i++){
            assert((l->volume>0)==!!(mask&(1<<(i%8))));
            phrase(p);
        }
    }
    a[2]=24;a[3]=0x82;start(p,0);
    for(int i=0;i<16;i++){assert(l->note==(i%4==3?26:24));phrase(p);}
    a[3]=0x18;start(p,0);assert(l->note==16);
    a[2]=23;a[3]=0;start(p,0);assert(p->s.seed==1&&!l->volume);
    a[3]=255;start(p,0);assert(p->s.seed==1&&l->volume);
    a[3]=1;start(p,0);assert(p->s.seed==0xb400&&l->volume);
    a[2]=2;start(p,0);assert(p->s.plays[0]==15);
    a[2]=0;b[INS+9]=0;b[INS+10]=0;b[TAB+2]=2;
    start(p,0);assert(l->table==NONE);
    b[TAB+2]=0;start(p,0);assert(l->tr==1);phrase(p);assert(l->tr==2);
}
static void loop_checks(Smdj *p){
    read_song("build/tone.smdj4");
    uint8_t *g=song+16+GRID;
    /* A two-row and a three-row column must not stop until row six. */
    g[4]=g[1]=g[5]=g[9]=0;
    start(p,0);
    unsigned skip=0,n=smdj_loop_frames(p,1,48000*12,&skip);
    assert(n>48000*9&&n<48000*10&&skip>0);
    assert(smdj_loop_frames(p,2,n,&skip)==0);
    unsigned two=smdj_loop_frames(p,2,48000*22,&skip);
    assert(two>n+48000*9&&two<n+48000*10);
    assert(smdj_set_gain(p,4,50)==ARGUMENT&&smdj_set_gain(p,0,101)==ARGUMENT);
    memset(g,255,512);start(p,0);
    assert(smdj_loop_frames(p,1,48000*12,&skip)==0);
}
static void fm_checks(Smdj *p){
    static uint8_t rom[131072];
    memcpy(rom+32768,stock_pool,98304);
    assert(smdj_load_bank(p,rom,sizeof rom)==BANK);
    memcpy(rom+200,"FMPRST\1\10",8);
    memcpy(rom+208,stock_presets,64);rom[208]^=1;
    assert(smdj_load_bank(p,rom,sizeof rom)==OK);
    assert(p->presets[0]==rom[208]);
    memcpy(rom+320,"FMPRST",6);
    assert(smdj_load_bank(p,rom,sizeof rom)==BANK);
    assert(smdj_set_fm(p,1)==OK&&smdj_outputs(p)==13);
    read_song("build/tone.smdj4");
    uint8_t *b=song+16;
    b[INS]=4;b[INS+11]=9;checksum();
    assert(smdj_load_song(p,song,sizeof song)==INSTR);
    b[INS+11]=1;start(p,0);
    assert(p->fm->reg[0]==rom[208]&&smdj_set_fm(p,0)==ARGUMENT);
    assert(smdj_load_bank(p,stock_pool,98304)==OK);
    start(p,0);assert(p->fm->reg[0]==stock_presets[0]);
    b[INS+11]=0;
}
static void smoke(Smdj *p){
    const unsigned params[]={0,1,15,16,127,128,255};
    for(int type=0;type<6;type++)for(int mode=0;mode<3;mode++)
    for(int cmd=0;cmd<26;cmd++)for(unsigned k=0;k<sizeof params/sizeof *params;k++){
        uint8_t *b=song+16,*row=b+(mode==2?TAB:PH);
        b[INS]=type;b[INS+9]=mode==2?0:255;b[INS+10]=1;
        b[PH]=mode?111:0;b[PH+2]=0;
        row[2]=cmd;row[3]=params[k];
        start(p,0);
        assert(smdj_render(p,1024,NULL,NULL)==OK);
    }
}
int main(void){
    Smdj *p=smdj_create(SMS_NTSC,VIDEO_MATCH,48000);
    assert(p&&!smdj_create(3,0,44100)&&!smdj_create(0,0,44101));
    parser(p);sequence(p);smoke(p);loop_checks(p);fm_checks(p);smoke(p);smdj_destroy(p);
    puts("Loader, bank, row/loop, I/J/Z, hop, TBS and command smoke checks passed.");
}
