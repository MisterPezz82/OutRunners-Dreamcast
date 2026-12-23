/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * aica_pcm.c: the game's sampler (runtime/include/sound/sampler.h) on the Dreamcast's AICA, in place of
 * runtime/src/sampler.c. The sound layer (runtime/src/sound_layer.c, built with SOUND_SAMPLER_PLAYS) plays the
 * sound program's notes on it; each of its 32 voices has an AICA channel of its own:
 *  - the sounds of both screens play from 4-bit ADPCM streams (aica_fixed.bin, one per sample start, made by
 *    tools/dreamcast/make_aica_pcm.py; looping restores the decoder state, PCMS 2);
 *  - a screen's own sounds, of the group of samples its sound set picks, play as 8-bit from a copy of the group
 *    (512 KiB, one for each screen), loaded from pcm.bin when the set changes (rare: game start, race music,
 *    ending).
 * Conversions (see PVR-RENDERER-DESIGN.md "Audio"): level 0.375 dB steps on both; envelope rate = the
 * sampler's speed (0-63) / 2; decay level x 2; pitch x 44642.86/44100. Level glides are stepped once a frame.
 * A sample's 'data' is its place, not a pointer (ASSETS_SAMPLES_ELSEWHERE: game/assets.h).
 */
#include "aica_pcm.h"
#include "page_cache.h"
#include <kos.h>
#include <dc/sound/sound.h>
#include <dc/sound/sfxmgr.h>
#include <dc/spu.h>
#include <dc/g2bus.h>
#include <game/assets.h>
#include <sound/sampler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define CHAN_BASE 0xa0700000u
#define VOICES SAMPLER_VOICES
#define PAGE (512u * 1024u)
#define FIRST_CAR_VOICE 0x1Bu    /* the tyres' and the engines' voices, 1B-1E (sound_layer.c): never music */

typedef struct { uint32_t chip, offset, samples; } stream_entry;

/* what the sound layer set of a voice */
static struct
{
	const sampler_sample *sample;
	uint16_t pitch;
	uint8_t side;              /* sampler_side */
	uint8_t level;             /* where its level goes (0 the loudest, 127) */
	uint8_t wave_speed, vibrato, tremolo;
	bool middle, muted;        /* 2 PLAYERS' music: player 1's in the middle, player 2's not heard */
	bool restart;              /* a new sample under a sounding note: started with it at the next start or frame */
} voices[VOICES];
static uint8_t gain_steps[VOICES];           /* OPTIONS > SOUND's mix: steps of level added, 0x80 on none; 0xff silent */
static bool sides_joined = true;             /* one player: both speakers have both sides */
extern bool sound_note_is_music;             /* (src/sound/midi.c: the note being started) */

static stream_entry *streams;
static int stream_count;
static uint32_t fixed_base;                  /* sound RAM offset of aica_fixed.bin */
static uint32_t window_base[2];              /* the banked windows' page copies */
static int window_page[2] = { -1, -1 };
static uint8_t wanted_page[2] = { 2, 3 };    /* the group each screen's sound set picks (sampler_sets) */
static int chan[VOICES];
static uint32_t reg0[VOICES];                /* each channel's register 0 as last written */
static int playing_window[VOICES];           /* -1 fixed, 0/1 window */
static int tl_now[VOICES];                   /* level as sent (0 loudest, 127), for glides */
static char pcm_path[256];
static bool ready;
volatile uint32_t dc_aica_stats[8];          /* key-ons, unmapped samples, page loads, glide steps,
                                                load failures, sound RAM free, voices sounding, reserved */

static void reg_write(int ch, uint32_t offset, uint32_t value)
{
	g2_write_32(CHAN_BASE + (uint32_t)ch * 0x80u + offset, value);
}

static int load_file(const char *path, uint32_t *offset_out, uint32_t *size_out)
{
	FILE *fp = fopen(path, "rb");
	if (fp) setvbuf(fp, NULL, _IONBF, 0);
	if (!fp) return -1;
	fseek(fp, 0, SEEK_END);
	const long size = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	const uint32_t at = snd_mem_malloc((size_t)size);
	if (!at) { fclose(fp); return -1; }
	static uint8_t chunk[32768] __attribute__((aligned(32)));
	long done = 0;
	while (done < size)
	{
		const size_t n = fread(chunk, 1, sizeof(chunk), fp);
		if (n == 0) { fclose(fp); return -1; }
		spu_memload(at + (uint32_t)done, chunk, (n + 3) & ~3u);
		done += (long)n;
	}
	fclose(fp);
	*offset_out = at;
	*size_out = (uint32_t)size;
	return 0;
}

int dc_aica_pcm_start(const char *folder)
{
	char path[256];
	uint32_t size;

	if (snd_init() < 0) return -1;
	spu_master_mixer(15, 1);
	snprintf(path, sizeof(path), "%s/aica_fixed.bin", folder);
	if (load_file(path, &fixed_base, &size) != 0) return -2;
	snprintf(path, sizeof(path), "%s/aica_index.bin", folder);
	FILE *fp = fopen(path, "rb");
	if (fp) setvbuf(fp, NULL, _IONBF, 0);
	if (!fp) return -3;
	fseek(fp, 0, SEEK_END);
	stream_count = (int)(ftell(fp) / 12);
	fseek(fp, 0, SEEK_SET);
	streams = malloc((size_t)stream_count * sizeof(stream_entry));
	if (!streams || fread(streams, 12, (size_t)stream_count, fp) != (size_t)stream_count) { fclose(fp); return -4; }
	fclose(fp);
	window_base[0] = snd_mem_malloc(PAGE);
	window_base[1] = snd_mem_malloc(PAGE);
	if (!window_base[0] || !window_base[1]) return -5;
	for (int v = 0; v < VOICES; v++)
	{
		chan[v] = snd_sfx_chn_alloc();
		if (chan[v] < 0) return -6;
		reg0[v] = 0;
		playing_window[v] = -1;
		if (gain_steps[v] == 0) gain_steps[v] = 0x80;
		voices[v].side = SAMPLER_NO_SIDE;
	}
	snprintf(pcm_path, sizeof(pcm_path), "%s/pcm.bin", folder);
	dc_aica_stats[5] = 0;    /* (sound RAM left after loading: 548384 bytes; slot now the slowest window copy) */
	ready = true;
	return 0;
}

static void key_off(int v, bool immediate)
{
	const int ch = chan[v];
	if (immediate)
		reg_write(ch, 0x14, 0x1f);    /* release at once */
	reg0[v] = (reg0[v] & ~0x4000u);
	reg_write(ch, 0x00, reg0[v] | 0x8000u);
}

/* The group of samples a screen's sound set picks, copied to sound RAM a 32 KiB piece a frame (a whole
   512 KiB page at once stalled the game for seconds): true once it is all there. Notes on a window still
   loading are left silent. */
static dc_page_cache *pcm_pages;    /* pcm.bin, 32 KiB pages read by a loader thread */
static int window_loading[2] = { -1, -1 };
static uint32_t window_done[2];

/* (for the overlay: the window's page, or 9 while one is loading) */
int dc_aica_window_state(int window) { return window_page[window] >= 0 ? window_page[window] : 9; }

static bool ensure_page(int window)
{
	const int page = wanted_page[window];
	if (window_page[window] == page)
		return true;
	if (window_loading[window] != page)
	{
		/* (notes playing from the page being replaced stop) */
		for (int v = 0; v < VOICES; v++)
			if (playing_window[v] == window && (reg0[v] & 0x4000u))
				key_off(v, true);
		window_page[window] = -1;
		window_loading[window] = page;
		window_done[window] = 0;
	}
	if (!pcm_pages)
	{
		pcm_pages = dc_cache_open_assoc(pcm_path, 32768, 4, 4);
		if (!pcm_pages || dc_cache_start_loader(pcm_pages, 2) != 0) { dc_aica_stats[4]++; return false; }
	}
	/* the next piece, when the loader has it (asked for otherwise): the game never waits for the disc */
	while (window_done[window] < PAGE)
	{
		const uint32_t done = window_done[window];
		int pending = 0;
		const uint64_t t0 = timer_us_gettime64();
		const uint8_t *piece = dc_cache_span_nowait(pcm_pages, (uint32_t)page * PAGE + done, 32768, &pending);
		if (!piece) { if (!pending) dc_aica_stats[4]++; return false; }
		spu_memload(window_base[window] + done, (void *)piece, 32768);
		const uint32_t us = (uint32_t)(timer_us_gettime64() - t0);
		if (us > dc_aica_stats[5]) dc_aica_stats[5] = us;    /* (for the capture: the slowest piece's copy) */
		window_done[window] = done + 32768;
		/* (the next piece asked for at once, so the disc keeps reading) */
	}
	if (window_done[window] < PAGE)
		return false;
	window_page[window] = page;
	window_loading[window] = -1;
	dc_aica_stats[2]++;
	return true;
}

static const stream_entry *find_stream(uint32_t chip)
{
	int lo = 0, hi = stream_count;
	while (lo < hi)
	{
		const int mid = (lo + hi) / 2;
		if (streams[mid].chip == chip) return &streams[mid];
		if (streams[mid].chip < chip) lo = mid + 1; else hi = mid;
	}
	return NULL;
}

/* A pitch (sound/sampler.h: the octave in its high 4 bits, the step in the 10 below them) plays
   2^(octave - 1) * (1024 + step) / 1024 samples a sample at 10 MHz / 224; the AICA 2^OCT * (1024 + FNS) / 1024
   at 44100 Hz. In whole numbers: 44642.86 / 44100 is 66343 / 65536 */
static uint32_t pitch_reg(uint16_t pitch)
{
	int octave = ((int16_t)pitch >> 12) - 1;
	uint32_t rate = (1024u + ((pitch >> 2) & 0x3ffu)) * 66343u;    /* (1024 is 1 << 26) */
	if (rate >= 1u << 27) { rate >>= 1; octave++; }
	uint32_t fns = ((rate + 0x8000u) >> 16) - 1024u;
	if (fns > 1023u) fns = 1023u;
	if (octave < -8) octave = -8;
	return ((uint32_t)octave & 0xfu) << 11 | fns;
}

/* The sampler's envelope speed (0-63: envelope_speed in runtime/src/sampler.c) as an AICA 5-bit rate */
static uint32_t rate_reg(int v, int value)
{
	if (value == 0) return 0;
	if (value == 0xf) return 0x1f;
	const uint16_t pitch = voices[v].pitch;
	const int scaling = voices[v].sample->key_scaling;
	const int faster = scaling == 0xf ? 0 : (((int16_t)pitch >> 12) + scaling) * 2 + ((pitch >> 11) & 1);
	int r = 4 * value + faster;
	r = r < 0 ? 0 : (r > 0x3f ? 0x3f : r);
	return (uint32_t)(r >> 1);
}

/* The vibrato and tremolo as the AICA's LFO: both waves are triangles; the speed (0.17-7.1 Hz) to the AICA's
   nearest (LFOF), the pitch depth (3.4-79 cents) to the nearest PLFOS (7-55 cents), the amplitude depth
   (0.4-24 dB) as ALFOS (the same steps). (About half the notes a race plays use them.) */
static uint32_t lfo_reg(int v)
{
	static const uint8_t lfof[8] = { 0, 14, 17, 18, 19, 20, 20, 21 };
	static const uint8_t plfos[8] = { 0, 1, 1, 1, 2, 2, 3, 4 };
	const uint32_t vib = voices[v].vibrato, trem = voices[v].tremolo;
	if (!vib && !trem) return 0;
	return (uint32_t)lfof[voices[v].wave_speed] << 10 | 2u << 8 | (uint32_t)plfos[vib] << 5 | 2u << 3 | trem;
}

/* The board is two cabinets with one sound board: each cabinet's sounds come from one side, so with one
   player a race's music would come from one speaker. As on the PC (sampler_join_sides) both sides go to both
   speakers: every voice is centred. 2 PLAYERS: each seat's sounds wholly on its own speaker (the AICA's
   DIPAN 1F the left alone, 0F the right alone, as KOS's AICA_PAN), the music in the middle */
static uint32_t pan_reg(int v)
{
	if (sides_joined || voices[v].middle || voices[v].side == SAMPLER_NO_SIDE) return 0;
	return voices[v].side == SAMPLER_LEFT ? 0x1f : 0x0f;
}

/* OPTIONS > VOLUME (0-10, 5 the game's own) as steps of the AICA's level (0.375 dB each: the PC port's
   volume / 5 of the mix), and the pause's silence */
static int volume_steps;
static bool volume_mute, paused_mute;

static void send_level(int v)
{
	int level = tl_now[v] + volume_steps + (int)gain_steps[v] - 0x80;
	level = level < 0 ? 0 : (level > 0xff ? 0xff : level);
	if (gain_steps[v] == 0xff || voices[v].side == SAMPLER_NO_SIDE || voices[v].muted || volume_mute || paused_mute)
		level = 0xff;
	reg_write(chan[v], 0x28, (uint32_t)level << 8 | 0x24);    /* TL, filter off (as KOS's driver sets it) */
}

void dc_aica_set_volume(int volume)
{
	static const int8_t steps[11] = { 0, 37, 21, 12, 5, 0, -4, -8, -11, -14, -16 };
	volume = volume < 0 ? 0 : (volume > 10 ? 10 : volume);
	volume_steps = steps[volume];
	volume_mute = volume == 0;
	if (ready) for (int v = 0; v < VOICES; v++) send_level(v);
}

void dc_aica_pause(bool paused)
{
	paused_mute = paused;
	if (ready) for (int v = 0; v < VOICES; v++) send_level(v);
}

static void key_on(int v)
{
	const int ch = chan[v];
	const sampler_sample *sample = voices[v].sample;
	uint32_t sa, format;

	voices[v].restart = false;
	if (!sample) return;
	const uint32_t place = (uint32_t)(uintptr_t)sample->data & ASSETS_SAMPLE_PLACE;
	if ((uint32_t)(uintptr_t)sample->data & ASSETS_SAMPLE_BOTH)
	{
		const stream_entry *e = find_stream(place);
		if (!e) { dc_aica_stats[1]++; return; }
		sa = fixed_base + e->offset;
		format = 2;                       /* ADPCM */
		playing_window[v] = -1;
	}
	else
	{
		/* (the group's copy: the voice's screen's first, as both screens may have picked it) */
		const int page = (int)(place / PAGE), own = voices[v].side == SAMPLER_RIGHT;
		const int window = wanted_page[own] == page ? own : (wanted_page[!own] == page ? !own : -1);
		if (window < 0 || !ensure_page(window)) { dc_aica_stats[1]++; return; }    /* (still loading: silent) */
		sa = window_base[window] + place % PAGE;
		format = 1;                       /* 8-bit */
		playing_window[v] = window;
	}
	const uint32_t end = sample->length > 0xffff ? 0xffff : sample->length;
	const uint32_t loop = sample->loop < end ? sample->loop : 0;
	key_off(v, true);
	reg_write(ch, 0x04, sa & 0xffff);
	reg_write(ch, 0x08, loop);
	reg_write(ch, 0x0c, end);
	reg_write(ch, 0x10, rate_reg(v, sample->fade) << 11 | rate_reg(v, sample->decay) << 6 | rate_reg(v, sample->attack));
	reg_write(ch, 0x14, 0xfu << 10 | (uint32_t)(sample->sustain * 2) << 5 | rate_reg(v, sample->release));
	reg_write(ch, 0x18, pitch_reg(voices[v].pitch));
	reg_write(ch, 0x1c, lfo_reg(v));
	reg_write(ch, 0x20, 0);
	reg_write(ch, 0x24, 0xfu << 8 | pan_reg(v));
	tl_now[v] = voices[v].level;
	send_level(v);
	reg0[v] = 0x4000u | 0x0200u | format << 7 | (sa >> 16 & 0x7f);    /* key on, loop, format, address */
	reg_write(ch, 0x00, reg0[v] | 0x8000u);
	dc_aica_stats[0]++;
}

/* ---- what the sound layer sets (sound/sampler.h) ---- */

void sampler_set_side(unsigned v, sampler_side side)
{
	const bool music = !sides_joined && v < FIRST_CAR_VOICE && sound_note_is_music;

	voices[v].side = (uint8_t)side;
	voices[v].middle = music && side == SAMPLER_LEFT;
	voices[v].muted = music && side == SAMPLER_RIGHT;
	if (!ready) return;
	reg_write(chan[v], 0x24, 0xfu << 8 | pan_reg((int)v));
	send_level((int)v);
}

void sampler_set_pitch(unsigned v, uint16_t pitch)
{
	voices[v].pitch = pitch;
	if (ready) reg_write(chan[v], 0x18, pitch_reg(pitch));
}

void sampler_set_sample(unsigned v, const sampler_sample *sample)
{
	voices[v].sample = sample;
	if (!sample) return;
	sampler_vibrato(v, sample->vibrato);
	sampler_tremolo(v, sample->tremolo);
	/* (a sounding note starts again with it: at sampler_start, which a new note calls next, or at the frame's
	   end, the engine's change of sample) */
	voices[v].restart = ready && (reg0[v] & 0x4000u) != 0;
}

void sampler_swap_sample(unsigned v, const sampler_sample *sample)
{
	voices[v].sample = sample;
}

/* The screens' sound sets: the groups' copies follow them (ensure_page: the notes on a group that leaves stop) */
void sampler_sets(uint8_t screen_1, uint8_t screen_2)
{
	wanted_page[0] = screen_1;
	wanted_page[1] = screen_2;
	if (!ready) return;
	(void)ensure_page(0);
	(void)ensure_page(1);
}

void sampler_glide_level(unsigned v, uint8_t level)
{
	voices[v].level = level;    /* (stepped each frame) */
}

void sampler_set_level(unsigned v, uint8_t level)
{
	voices[v].level = level;
	tl_now[v] = level;
	if (ready) send_level((int)v);
}

/* (heard from the voice's next start) */
void sampler_vibrato(unsigned v, uint8_t speed_and_depth)
{
	voices[v].wave_speed = (speed_and_depth >> 3) & 7;
	voices[v].vibrato = speed_and_depth & 7;
}

void sampler_tremolo(unsigned v, uint8_t depth)
{
	voices[v].tremolo = depth & 7;
}

void sampler_start(unsigned v)
{
	if (ready) key_on((int)v);
}

void sampler_stop(unsigned v)
{
	voices[v].restart = false;
	if (ready && (reg0[v] & 0x4000u))
		key_off((int)v, !voices[v].sample || voices[v].sample->release == 0xf);
}

void sampler_set_gain(unsigned v, int32_t gain)
{
	/* (the gain as attenuation in the level's 0.375 dB steps: 512, twice, -16; 128, half, +16; 0 silent. The mix
	   has a few gains alone: each worked out once) */
	static struct { int32_t gain; uint8_t steps; } known[8] = { { 256, 0x80 } };
	static unsigned next = 1;
	uint8_t steps = 0;
	unsigned at = 0;

	while (at < 8 && (known[at].steps == 0 || known[at].gain != gain)) at++;
	if (at < 8)
		steps = known[at].steps;
	else
	{
		int most = gain <= 0 ? 0xff : 0x80 + (int)lroundf(-20.0f * log10f((float)gain / 256.0f) / 0.375f);
		if (gain > 0) most = most < 1 ? 1 : (most > 0xfe ? 0xfe : most);
		steps = (uint8_t)most;
		known[next].gain = gain;
		known[next].steps = steps;
		next = next == 7 ? 1 : next + 1;
	}
	if (gain_steps[v] == steps) return;
	gain_steps[v] = steps;
	if (ready) send_level((int)v);
}

void sampler_join_sides(bool joined)
{
	if (sides_joined == joined) return;
	sides_joined = joined;
	for (int v = 0; v < VOICES; v++)
	{
		if (joined) voices[v].middle = voices[v].muted = false;
		if (!ready) continue;
		reg_write(chan[v], 0x24, 0xfu << 8 | pan_reg(v));
		send_level(v);
	}
}

void sampler_render(int32_t *samples, size_t count)
{
	memset(samples, 0, count * 2 * sizeof(*samples));    /* (the AICA sounds by itself) */
}

void dc_aica_pcm_frame(void)
{
	if (!ready) return;
	int sounding = 0;
	for (int v = 0; v < VOICES; v++)
	{
		if (voices[v].restart) key_on(v);
		sounding += (reg0[v] & 0x4000u) != 0;
		const int dest = voices[v].level;
		int t = tl_now[v];
		if (t == dest) continue;
		/* the sampler glides the full 128 steps in 78.2 ms up to louder, twice that down: per 1/60 s */
		t = dest < t ? (t - 27 < dest ? dest : t - 27) : (t + 14 > dest ? dest : t + 14);
		tl_now[v] = t;
		send_level(v);
		dc_aica_stats[3]++;
	}
	dc_aica_stats[6] = (uint32_t)sounding;
	/* (finished pieces into the cache each frame: one nobody asks for again would hold the loader) */
	if (pcm_pages) dc_cache_pump(pcm_pages);
	(void)ensure_page(0);
	(void)ensure_page(1);
	/* (for the capture: pieces loaded, and window 0's progress in 32 KiB pieces with its page) */
	dc_aica_stats[7] = (uint32_t)dc_cache_pages_loaded(pcm_pages) | (window_done[0] >> 15) << 16 | (uint32_t)(window_loading[0] & 15) << 24;
}
