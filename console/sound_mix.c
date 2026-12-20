/**
 *    Name:        sound_mix.c
 *    Description: OPTIONS > SOUND's MUSIC, EFFECTS and VOICE (issue 57): the samples by what they are, and the gains
 *                 the settings give each of them
 *    Version:     0.2.0
 *    Created:     25-11-2026
 *    Modified:    19-12-2026
 *    Author:      Sebastian Toyos
 *
 *    A player's issue 57: the DJ over the radio's songs. The game's sound is all sampled (the synthesizer's notes are
 *    silent): the songs' drums and instruments, the engines, the tyres, the crashes, the scenery, the DJ and the other
 *    voices. Each voice takes its sound's category as it takes its sample (sound_set_categories:
 *    console_sample_category, by the folder of the WAV it plays, assets_sample_name), and each category its gain
 *    (sound_set_gains: console_sound_gains); 5 each is the game's sound to the bit.
 */
#include "console.h"
#include "console_internal.h"

#include "game/assets.h"
#include "sound/output.h"

#include <string.h>

/* A sound's category, by the folder of the WAV it plays in the group: the songs' drums and instruments MUSIC, the
   speech VOICE, the rest (the engines, the tyres, the effects, the scenery, none) EFFECTS */
uint8_t console_sample_category(unsigned number, unsigned group)
{
	const char *const name = assets_sample_name(number, group);

	if (!name)
		return PCM_EFFECTS;
	if (strncmp(name, "drums/", 6) == 0 || strncmp(name, "instruments/", 12) == 0)
		return PCM_MUSIC;
	if (strncmp(name, "speech/", 7) == 0)
		return PCM_VOICE;
	return PCM_EFFECTS;
}

/* The gains SOUND's settings give each category, its setting over 5 (5 the game's own, 10 twice it, 0 none);
   SOUND_CATEGORIES of 'gains' */
void console_sound_gains(int32_t *gains)
{
	const console_window *settings = &console_window_settings;

	gains[PCM_MUSIC] = settings->music_volume * 256 / 5;
	gains[PCM_EFFECTS] = settings->effects_volume * 256 / 5;
	gains[PCM_VOICE] = settings->voice_volume * 256 / 5;
	gains[3] = 256;    /* (none of the categories: as it is) */
}
