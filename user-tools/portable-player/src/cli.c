#define _POSIX_C_SOURCE 200809L
#include "internal.h"
#include <stdio.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include "wav.h"

static void fail(const char *msg){fprintf(stderr,"%s\n",msg);exit(1);}
static double number(const char *arg,double max,int integer){
    char *end;
    double v=strtod(arg,&end);
    if(end==arg||*end||!isfinite(v)||v<0||v>max||(integer&&v!=(unsigned)v))
        fail("Invalid numeric option");
    return v;
}
static FILE *output(const char *path){
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0644);
    FILE *f=fd<0?NULL:fdopen(fd,"wb");
    if(!f){perror(path);fail("Cannot create output. Choose a new take.");}
    return f;
}
static void put(FILE *f,const void *data,size_t n){
    if(fwrite(data,1,n,f)!=n) fail("Output write failed");
}
typedef struct {uint64_t stamp;unsigned port,value;} Event;
typedef struct {Event *items;size_t count,index;} Replay;
static uint64_t replay_next(Smdj *p,void *user){
    Replay *r=user;
    while(r->index<r->count){
        Event e=r->items[r->index];
        if(e.stamp>p->s.time) return e.stamp;
        write_port(p,e.port,e.value);r->index++;
    }
    return UINT64_MAX;
}
static void read_trace(FILE *f,Replay *r,unsigned rate,int fm){
    char line[192];
    if(!fgets(line,sizeof line,f)||strncmp(line,"frame,master,port,value",23)) fail("Missing trace header");
    while(fgets(line,sizeof line,f)){
        Event e;
        if(sscanf(line,"%*u,%" SCNu64 ",%u,%u",&e.stamp,&e.port,&e.value)!=3||
           e.stamp>=UINT64_MAX/rate||e.value>255||(e.port!=127&&e.port!=6&&!(fm&&e.port>=240&&e.port<=242)))
            fail("Invalid sound trace record");
        e.stamp*=rate;
        if(r->count&&e.stamp<r->items[r->count-1].stamp) fail("Unsorted trace");
        if(r->count>=4000000) fail("Trace too long");
        if(r->count%4096==0){
            r->items=realloc(r->items,(r->count+4096)*sizeof e);
            if(!r->items) fail("Trace allocation failed");
        }
        r->items[r->count++]=e;
    }
    if(ferror(f)) fail("Trace read failed");
}
typedef struct {FILE *file;unsigned clocks;} Trace;
static void observe(void *user,uint64_t t,unsigned port,unsigned value){
    Trace *tr=user;
    if(fprintf(tr->file,"%" PRIu64 ",%" PRIu64 ",%u,%u\n",t/tr->clocks,t,port,value)<0)
        fail("Trace write failed");
}
static uint32_t bank_crc(const uint8_t *data){
    uint32_t crc=UINT32_MAX;
    for(unsigned i=0;i<98304;i++){
        crc^=data[i];
        for(int j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}
int main(int argc,char **argv){
    unsigned rate=48000,row=0,mask=8191,machine=0,video=0,seed=1;
    double secs=30,seek=0;
    const char *input=NULL,*out=NULL,*dir=NULL,*csv=NULL,*bank=NULL;
    int validate=0,replay=0,pal=0,fm=0;
    for(int i=1;i<argc;i++){
        const char *a=argv[i];
        if(!strcmp(a,"--validate")){validate=1;continue;}
        if(!strcmp(a,"--pal")){pal=1;continue;}
        if(!strcmp(a,"--replay")){replay=1;continue;}
        if(a[0]!='-'&&!input){input=a;continue;}
        if(++i>=argc) fail("Missing option value or unexpected argument");
        const char *v=argv[i];
        if(!strcmp(a,"--system")){
            if(!strcmp(v,"gg")) machine=GAME_GEAR;
            else if(!strcmp(v,"sms")) machine=SMS_NTSC;
            else fail("Use --system sms or gg");
        }else if(!strcmp(a,"--video")){
            if(!strcmp(v,"ntsc")) video=VIDEO_NTSC;
            else if(!strcmp(v,"pal")) video=VIDEO_PAL;
            else if(!strcmp(v,"match")) video=VIDEO_MATCH;
            else fail("Use --video match, ntsc or pal");
        }else if(!strcmp(a,"--fm")){
            if(!strcmp(v,"on"))fm=1;
            else if(strcmp(v,"off")) fail("Use --fm on or off");
        }else if(!strcmp(a,"--row")) row=number(v,127,1);
        else if(!strcmp(a,"--mask")) mask=number(v,8191,1);
        else if(!strcmp(a,"--rate")) rate=number(v,96000,1);
        else if(!strcmp(a,"--seed")) seed=number(v,65535,1);
        else if(!strcmp(a,"--seconds")) secs=number(v,86400,0);
        else if(!strcmp(a,"--start")) seek=number(v,86400,0);
        else if(!strcmp(a,"--out")) out=v;
        else if(!strcmp(a,"--rom")||!strcmp(a,"--bank")) bank=v;
        else if(!strcmp(a,"--trace")) csv=v;
        else if(!strcmp(a,"--stems")) dir=v;
        else fail("Unknown option or extra input");
    }
    if(!input||(!validate&&!out&&!dir&&!csv)||(csv&&replay))
        fail("Usage: smdj-player [--validate | --out new.wav] [--system sms|gg] [--pal] [--fm on|off] [--seconds N] [--stems new-dir] [--trace new.csv] song.smdj4  (or --replay trace.csv)");
    if(pal&&machine==GAME_GEAR) fail("Game Gear hardware is NTSC. Use --video pal to force PAL tables.");
    if(pal) machine=SMS_PAL;
    Smdj *p=smdj_create(machine,video,rate);
    if(!p) fail("Choose 44100, 48000 or 96000 Hz");
    if(smdj_set_fm(p,fm))fail("Cannot initialise FM");
    unsigned outputs=smdj_outputs(p);
    mask&=(1u<<outputs)-1;
    if(bank){
        uint8_t data[131073];
        FILE *b=fopen(bank,"rb");if(!b) fail("Cannot open bank");
        size_t len=fread(data,1,sizeof data,b);
        if(ferror(b)||smdj_load_bank(p,data,len))fail(smdj_error(BANK));
        fclose(b);
    }
    FILE *f=fopen(input,"rb");if(!f){perror(input);return 1;}
    Replay events={0};
    if(replay){
        read_trace(f,&events,rate,fm);
        reset_chip(p);p->running=1;p->replay=replay_next;p->user=&events;
    }else{
        uint8_t data[SMDJ_SIZE+1];
        size_t size=fread(data,1,sizeof data,f);
        if(ferror(f)) fail("Read failed");
        Error e=smdj_load_song(p,data,size);
        if(e){fprintf(stderr,"%s (byte %u)\n",smdj_error(e),p->offset);return 1;}
        if(smdj_start(p,row,seed)) fail("Start failed");
    }
    fclose(f);
    printf("{\"machine\":\"%s\",\"clock\":%u,\"video\":\"%s\",\"fm\":%s,"
           "\"rate\":%u,\"seed\":%u,\"row\":%u,\"mask\":%u,\"warnings\":%u,\"replay\":%d,"
           "\"mix\":\"linear-dc14\",\"bank\":\"%s\",\"poolCRC32\":\"%08" PRIx32 "\"}\n",
        machine==GAME_GEAR?"gg":"sms",p->hz,p->pal?"pal":"ntsc",fm?"true":"false",rate,seed?seed:1,
        row,mask,p->warnings,replay,bank?"local":"stock",bank_crc(p->pool));
    if(p->warnings) fprintf(stderr,"Preview:%s%s%s%s%s\n",p->warnings&1?" KIT timing approximate;":"",p->warnings&2?" WAV timing approximate;":"",p->warnings&4?(fm?" FM preview;":" FM/drums silent;"):"",p->warnings&8?" tables experimental;":"",!fm&&(p->warnings&16)?" FM commands skipped;":"");
    if(validate){smdj_destroy(p);free(events.items);return 0;}
    if(secs*rate<1||secs*rate>(UINT32_MAX-36)/4) fail("Duration outside WAV range");
    unsigned frames=(unsigned)(secs*rate+0.5);
    FILE *files[1+SMDJ_MAX_OUTPUTS]={0};
    Trace tr={NULL,p->frameClocks};
    if(dir && mkdir(dir,0755)) fail("Use a new stems directory");
    if(out) files[0]=output(out);
    if(csv){tr.file=output(csv);fputs("frame,master,port,value\n",tr.file);smdj_observe(p,observe,&tr);}
    uint8_t bytes[4096];
    header(bytes,rate,frames);
    for(unsigned j=0;j<=outputs;j++){
        if(dir&&j){
            char path[4096];
            if(snprintf(path,sizeof path,"%s/%s.wav",dir,((const char*[]){"","T1","T2","T3","NO","F1","F2","F3","F4","BD","SD","TT","TC","HH"})[j])>=(int)sizeof path)
                fail("Path too long");
            files[j]=output(path);
        }
        if(files[j])put(files[j],bytes,44);
    }
    smdj_set_mask(p,mask);
    for(uint64_t left=(uint64_t)(seek*rate+0.5);left;){
        unsigned n=left>8192?8192:(unsigned)left;
        smdj_render(p,n,NULL,NULL);left-=n;
    }
    int16_t mix[2048],stems[2048*SMDJ_MAX_OUTPUTS];
    while(frames){
        unsigned n=frames>1024?1024:frames;
        smdj_render(p,n,mix,dir?stems:NULL);
        for(unsigned j=0;j<=outputs;j++) if(files[j]){
            for(unsigned k=0;k<2*n;k++)
                le16(bytes+2*k,j?stems[(k/2)*2*outputs+(j-1)*2+k%2]:mix[k]);
            put(files[j],bytes,4*n);
        }
        frames-=n;
    }
    for(unsigned j=0;j<=outputs;j++) if(files[j]&&fclose(files[j])) fail("WAV close failed");
    if(tr.file&&fclose(tr.file)) fail("Trace close failed");
    smdj_destroy(p);free(events.items);return 0;
}
