/* SPDX-License-Identifier: BSD-3-Clause */
#ifndef DC_AICA_PCM_H
#define DC_AICA_PCM_H
#include <stdint.h>
#include <stdbool.h>
/* The game's sampler (sound/sampler.h) on the AICA: what the sound layer plays its notes on */
int dc_aica_pcm_start(const char *folder);    /* after the media is open */
void dc_aica_pcm_frame(void);                 /* once a frame */
extern volatile uint32_t dc_aica_stats[8];
/* OPTIONS > VOLUME, 0-10 (5 the game's own); the pause: every voice silent until it ends */
void dc_aica_set_volume(int volume);
void dc_aica_pause(bool paused);

#endif
