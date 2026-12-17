#ifndef SMDJ_H
#define SMDJ_H
#include <stdint.h>
#include <stddef.h>
#define SMDJ_SIZE 6928
#define SMDJ_MAX_BLOCK 8192
#define SMDJ_MAX_OUTPUTS 13
typedef struct Smdj Smdj;
typedef enum {SMS_NTSC, SMS_PAL, GAME_GEAR} Machine;
typedef enum {VIDEO_MATCH, VIDEO_PAL, VIDEO_NTSC} Video;
typedef enum {OK, FORMAT, CHECKSUM, ECHO, CHAIN, PHRASE, NOTE, INSTR, TABLE, COMMAND, ARGUMENT, BANK} Error;
enum {WARN_KIT=1, WARN_WAVE=2, WARN_FM=4, WARN_TABLE=8, WARN_EFFECT=16};
typedef void (*Observer)(void *,uint64_t master,unsigned port,unsigned value);
/* Each instance owns its validated song. Observer callbacks must not re-enter. */
Smdj *smdj_create(unsigned machine,unsigned video,unsigned rate);
void smdj_destroy(Smdj *);
/* Before start only. FM off: four stereo stems; on: thirteen. */
Error smdj_set_fm(Smdj *,unsigned enabled);
unsigned smdj_outputs(const Smdj *);
Error smdj_load_song(Smdj *,const uint8_t *,size_t length);
Error smdj_load_bank(Smdj *,const uint8_t *,size_t length);
const char *smdj_error(unsigned code);
unsigned smdj_error_offset(const Smdj *);
unsigned smdj_warnings(const Smdj *);
void smdj_observe(Smdj *,Observer,void *);
void smdj_set_mask(Smdj *,unsigned);
/* Per-output percentage, 0..100. Raw stems are unaffected. */
Error smdj_set_gain(Smdj *,unsigned output,unsigned percent);
/* Measure arrangement cycles within limit PCM frames. Returns length
   excluding startup; 0 if none. Restarts from the same row/seed and
   sets *skip to the first tick. */
unsigned smdj_loop_frames(Smdj *,unsigned loops,unsigned limit,unsigned *skip);
Error smdj_start(Smdj *,unsigned row,unsigned seed);
/* Stereo PCM16 mix and optional interleaved stereo pairs in output order:
   T1 T2 T3 NO, then (FM on only) F1 F2 F3 F4 BD SD TT TC HH.
   Allocate frames * 2 * smdj_outputs(p) int16_t elements for stems.
   NULL sinks still advance the synthesizer. Restart + discard = exact seek. */
Error smdj_render(Smdj *,unsigned frames,int16_t *mix,int16_t *stems);
/* Packed lane position: song row, chain step, phrase, phrase step (low first). */
uint32_t smdj_position(const Smdj *,unsigned lane);
#endif
