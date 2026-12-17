/* Adapted from GENMDDJ 024f088, see NOTICES. */
typedef struct {
    uint16_t tone_period[3];
    uint16_t tone_counter[3];
    uint16_t noise_lfsr;
    uint16_t noise_counter;
    uint8_t volume[4];
    uint8_t tone_level[3];
    uint8_t noise_control;
    uint8_t noise_level;
    uint8_t noise_polarity;
    uint8_t latched_channel;
    uint8_t latched_volume;
} Psg;
void psg_reset(Psg *);
void psg_write(Psg *, uint8_t);
void psg_step(Psg *, int32_t[4]);
