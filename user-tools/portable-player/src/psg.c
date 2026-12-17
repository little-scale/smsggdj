/* Adapted from GENMDDJ 024f088, src/sn76489.c. See NOTICES.
 * Unipolar taps preserve changes in average level at period 1. The divider
 * still runs; DC rejection happens downstream of the time integration. */
#include "internal.h"

/* 2 dB per step, derived as round(32767 * 10^(-level/10)). */
static const int32_t volume_table[16] = {
    32767, 26028, 20675, 16422,
    13045, 10362,  8231,  6538,
     5193,  4125,  3277,  2603,
     2067,  1642,  1304,     0
};

static uint16_t tone_reload(uint16_t period) {
    /* The Sega integrated PSG treats zero as divider 1. The
     * discrete SN76489 variant instead behaves like divider 0x400. */
    return period != 0u ? period : 1u;
}

static uint16_t noise_reload(const Psg *psg) {
    uint8_t rate = (uint8_t)(psg->noise_control & 3u);
    /* This is the noise generator's edge divider. The LFSR shifts on every
     * positive edge, giving full shift rates /512, /1024 and /2048. */
    return rate < 3u ? (uint16_t)(16u << rate) : 0u;
}

static void shift_noise(Psg *psg) {
    uint16_t feedback;
    if ((psg->noise_control & 4u) != 0u) {
        /* Genesis/Sega white noise: feedback is bit 0 XOR bit 3. */
        feedback = (uint16_t)((psg->noise_lfsr ^ (psg->noise_lfsr >> 3)) & 1u);
    } else {
        /* Periodic noise recirculates the outgoing bit. */
        feedback = (uint16_t)(psg->noise_lfsr & 1u);
    }
    psg->noise_lfsr = (uint16_t)((psg->noise_lfsr >> 1) | (feedback << 15));
    psg->noise_level = (uint8_t)(psg->noise_lfsr & 1u);
}

static void write_tone(Psg *psg, uint8_t channel,
                       uint8_t value, int latched_byte) {
    uint16_t period = psg->tone_period[channel];
    if (latched_byte) {
        period = (uint16_t)((period & 0x03f0u) | (value & 0x0fu));
    } else {
        period = (uint16_t)((period & 0x000fu) |
                            ((uint16_t)(value & 0x3fu) << 4));
    }
    psg->tone_period[channel] = (uint16_t)(period & 0x03ffu);
}

static void write_noise(Psg *psg, uint8_t value) {
    psg->noise_control = (uint8_t)(value & 7u);
    psg->noise_lfsr = 0x8000u;
    psg->noise_level = 0u;
    /* Fixed-rate control writes preserve the running divider phase. Pitched
     * mode synchronises its next edge to tone channel 3. Neither resets the
     * noise divider polarity. */
    if ((psg->noise_control & 3u) == 3u) {
        psg->noise_counter = psg->tone_counter[2];
    }
}

void psg_reset(Psg *psg) {
    size_t channel;
    if (psg == NULL) {
        return;
    }
    *psg = (Psg){0};
    for (channel = 0; channel < 4u; ++channel) {
        psg->volume[channel] = 15u;
    }
    psg->tone_level[0] = 0u;
    psg->tone_level[1] = 0u;
    psg->tone_level[2] = 0u;
    psg->noise_lfsr = 0x8000u;
    psg->latched_channel = 1u;
    psg->latched_volume = 1u;
}

void psg_write(Psg *psg, uint8_t value) {
    uint8_t channel;
    if (psg == NULL) {
        return;
    }

    if ((value & 0x80u) != 0u) {
        psg->latched_channel = (uint8_t)((value >> 5) & 3u);
        psg->latched_volume = (uint8_t)((value >> 4) & 1u);
        channel = psg->latched_channel;
        if (psg->latched_volume != 0u) {
            psg->volume[channel] = (uint8_t)(value & 0x0fu);
        } else if (channel < 3u) {
            write_tone(psg, channel, value, 1);
        } else {
            write_noise(psg, value);
        }
        return;
    }

    channel = psg->latched_channel;
    if (psg->latched_volume != 0u) {
        psg->volume[channel] = (uint8_t)(value & 0x0fu);
    } else if (channel < 3u) {
        write_tone(psg, channel, value, 0);
    } else {
        write_noise(psg, value);
    }
}

void psg_output(const Psg *psg, int32_t channels[4]) {
    size_t channel;
    if (psg == NULL || channels == NULL) {
        return;
    }
    for (channel = 0; channel < 3u; ++channel) {
        int32_t amplitude = volume_table[psg->volume[channel]];
        channels[channel] = psg->tone_level[channel] != 0u ? amplitude : 0;
    }
    {
        int32_t amplitude = volume_table[psg->volume[3]];
        channels[3] = psg->noise_level != 0u ? amplitude : 0;
    }
}

void psg_step(Psg *psg, int32_t channels[4]) {
    size_t channel;
    if (psg == NULL || channels == NULL) {
        return;
    }

    for (channel = 0; channel < 3u; ++channel) {
        if (psg->tone_counter[channel] > 1u) {
            --psg->tone_counter[channel];
        } else {
            psg->tone_counter[channel] = tone_reload(psg->tone_period[channel]);
            psg->tone_level[channel] ^= 1u;
        }
    }

    if (psg->noise_counter > 1u) {
        --psg->noise_counter;
    } else {
        uint16_t reload = noise_reload(psg);
        if ((psg->noise_control & 3u) == 3u) {
            reload = tone_reload(psg->tone_period[2]);
        }
        psg->noise_counter = reload;
        psg->noise_polarity ^= 1u;
        if (psg->noise_polarity != 0u) {
            shift_noise(psg);
        }
    }
    psg_output(psg, channels);
}
