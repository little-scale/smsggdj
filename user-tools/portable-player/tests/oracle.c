/* Test-only libretro host. Uses v0.48 symbols for readback, no RAM injection
   except for installing an exported cart image before the first frame. */
#include <libretro.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
static int frame, pal, fm;
static bool env(unsigned id,void *data){
    if(id==RETRO_ENVIRONMENT_SET_PIXEL_FORMAT) return true;
    if(id!=RETRO_ENVIRONMENT_GET_VARIABLE) return false;
    struct retro_variable *v=data;
    v->value=NULL;
    if(!strcmp(v->key,"genesis_plus_gx_region_detect")) v->value=pal?"pal":"ntsc-u";
    if(!strcmp(v->key,"genesis_plus_gx_psg_preamp")) v->value="100";
    if(fm&&!strcmp(v->key,"genesis_plus_gx_ym2413")) v->value="enabled";
    if(fm&&!strcmp(v->key,"genesis_plus_gx_fm_preamp")) v->value="100";
    if(!strcmp(v->key,"genesis_plus_gx_audio_filter")) v->value="disabled";
    return v->value!=NULL;
}
static void video(const void *p,unsigned w,unsigned h,size_t s){}
static void poll(void){}
static int16_t pad(unsigned port,unsigned dev,unsigned idx,unsigned key){
    if(port||dev!=RETRO_DEVICE_JOYPAD) return 0;
    int t=frame-220;
    switch(key){
    case RETRO_DEVICE_ID_JOYPAD_A: return (t>=0&&t<6)||(t>=20&&t<26)||(t>=72&&t<78)||(t>=88&&t<94);
    case RETRO_DEVICE_ID_JOYPAD_DOWN: return (t>=2&&t<5)||(t>=32&&t<35);
    case RETRO_DEVICE_ID_JOYPAD_B: return (t>=22&&t<25)||(t>=42&&t<45)||(t>=61&&t<64)||(t>=90&&t<93);
    case RETRO_DEVICE_ID_JOYPAD_UP: return t>=74&&t<77;
    default:return 0;
    }
}
static size_t audio(const int16_t *p,size_t n){
    if(frame>=310) fwrite(p,4,n,stdout);
    return n;
}
static void sample(int16_t l,int16_t r){int16_t p[]={l,r};audio(p,1);}
static void readfile(const char *path,void *p,size_t n){
    FILE *f=fopen(path,"rb");assert(f && fread(p,1,n,f)==n && fgetc(f)==EOF);fclose(f);
}
int main(int argc,char **argv){
    assert(argc==7);
    fm=atoi(argv[6]);
    static unsigned char rom[131072], song[6928];
    readfile(argv[1],rom,sizeof rom); readfile(argv[3],song,sizeof song);
    pal=atoi(argv[4]);
    retro_set_environment(env); retro_set_video_refresh(video);
    retro_set_input_poll(poll);retro_set_input_state(pad);
    retro_set_audio_sample_batch(audio);retro_set_audio_sample(sample);
    retro_init();
    struct retro_game_info game={argv[1],rom,sizeof rom,NULL};
    assert(retro_load_game(&game));
    struct retro_system_av_info av;retro_get_system_av_info(&av);
    fprintf(stderr,"profile %.10f %.0f\n",av.timing.fps,av.timing.sample_rate);
    assert(retro_get_region()==(unsigned)pal && av.timing.sample_rate==44100);
    assert(retro_get_memory_size(0)>=16384);
    unsigned char *cart=retro_get_memory_data(0);
    readfile(argv[2],cart,16384);
    /* Match VIDEO explicitly: AUTO can select PAL even on an NTSC core. */
    unsigned char cfg[]={'C','F',0,0,pal?1:2,fm,(pal?1:2)+fm};
    memcpy(cart+0x3f60,cfg,sizeof cfg);
    unsigned char *r=retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
    for(frame=0;frame<310+atoi(argv[5]);frame++){
        fprintf(stderr,"frame %d\n",frame);
        if(frame==310)fprintf(stderr,"start seed=%d\n",r[0x1f01]+256*r[0x1f02]);
        retro_run();
        if(frame==312) assert(r[0x1b00]);
        if(frame>=220 && frame<=315 && frame%5==0)
            fprintf(stderr,"state %d screen=%d slots=%d menu=%d action=%d play=%d bankCount=%d pal=%d fm=%d seed=%d\n",
                frame,r[0x1d39],r[0x1d50],r[0x1d4e],r[0x1d4f],r[0x1b00],r[0x1f63],r[0x1f00],r[0x1f0d],r[0x1c81]+256*r[0x1c82]);
        if(frame==305){
            for(int k=0;k<6912;k++) if(r[k]!=song[k+16]){
                fprintf(stderr,"payload mismatch %x: %d expected %d\n",k,r[k],song[k+16]);break;
            }
            assert(!memcmp(r,song+16,6912) && !memcmp(r+0x1b6c,song+7,8));
            assert(r[0x1f63]==64 && r[0x1f00]==pal && r[0x1f0d]==fm && !r[0x1b00]);
        }
    }
    assert(r[0x1b00]);retro_unload_game();retro_deinit();
}
