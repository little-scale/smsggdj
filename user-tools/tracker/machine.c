/* SPDX-License-Identifier: GPL-2.0-only
 * Browser host for the SMS Plus core from little-scale/fm1-smsggdj.
 * One WebAssembly instance per console boot. Input goes to the actual
 * controller ports; no tracker symbol map, CPU hooks or ROM changes.
 */
#include "shared.h"

static uint8 rom_data[131072], ram_data[32768], frame[256*313];
static uint16 palette[256];
static uint32 rgba[256*192];
static float pcm[2048], previous[2], filtered[2];
static int gear;

uint8 *rom_buffer(void) { return rom_data; }
uint8 *save_buffer(void) { return ram_data; }
uint8 *machine_ram(void) { return sms.wram; } /* Integration tests only */
uint32 *pixels(void) { return rgba; }
float *samples(void) { return pcm; }

void boot(int console, int rate) {
    if (rate != 44100 && rate != 48000) __builtin_trap();
    gear = console == 0;
    system_reset_config();
    option.overscan = 0;
    option.sndrate = rate;
    cart.rom = rom_data;
    cart.size = sizeof rom_data;
    cart.pages = sizeof rom_data / 16384;
    cart.mapper = MAPPER_SEGA;
    cart.loaded = 1;
    cart.sram = ram_data;
    sms.console = gear ? CONSOLE_GG : CONSOLE_SMS;
    sms.territory = TERRITORY_EXPORT;
    sms.display = console == 2 ? DISPLAY_PAL : DISPLAY_NTSC;
    sms.device[0] = sms.device[1] = DEVICE_PAD2B;
    sms.use_fm = 1;
    bios.enabled = 0;
    bitmap.width = bitmap.pitch = 256;
    bitmap.height = 192;
    bitmap.data = frame;
    system_poweron();
    sound_set_write_sync(1);
}

int run_frame(unsigned pad) {
    input.pad[0] = pad & 63;
    input.system = gear && (pad & 64) ? INPUT_START : 0;
    if (!gear) z80_set_irq_line(INPUT_LINE_NMI, (pad & 64) ? ASSERT_LINE : CLEAR_LINE);
    system_frame(0);
    render_copy_palette(palette);
    uint32 colors[32];
    for (int i=0; i<32; i++) {
        uint16 v = (palette[i] << 8) | (palette[i] >> 8);
        colors[i] = 0xff000000u | ((v >> 11) * 255 / 31)
            | (((v >> 5) & 63) * 255 / 63 << 8) | ((v & 31) * 255 / 31 << 16);
    }
    int width = gear ? 160 : 256;
    for (int y=0; y<(gear ? 144 : 192); y++)
        for (int x=0; x<width; x++)
            rgba[y*width+x] = colors[frame[y*256+x+(gear?48:0)] & 31];
    for (int i=0; i<snd.sample_count; i++) {
        for (int c=0; c<2; c++) {
            float x = snd.stream[c][i] / 8192.f;
            float y = x - previous[c] + 0.995f * filtered[c];
            previous[c] = x;
            filtered[c] = y;
            pcm[i*2+c] = y > 1 ? 1 : y < -1 ? -1 : y;
        }
    }
    return snd.sample_count;
}
