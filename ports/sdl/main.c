/**
 *    Name:        main.c
 *    Description: the game in a window: SDL2 shows its screens, plays its sound, reads the controls and
 *                 keeps the pace, around the same game and board the headless runs check
 *    Version:     0.1.13
 *    Created:     21-10-2026
 *    Modified:    22-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    Usage: "OutRunners Arcade" or OutRunners [--script FILE [--fast] [--actions FILE]] [--hashes FILE]
 *                    [--video-hashes FILE] [--sound-hashes FILE] [--frame-hashes FILE] [--assets FOLDER] [--game SET]
 *                    [--prepare --game SET] [--cpu-mixer | --cpu-layers | --cpu-sprites | --gpu-check]
 *
 *    The game (src/) and the board (runtime/) run as they are: this file only wraps them. Where the board
 *    has its hooks, the port does its part: when VBLANK starts the video draws both screens and the port
 *    puts them in the window, the left screen beside the right (the console version, OutRunners: the left
 *    one alone, both in 2 PLAYERS); when the board reads the controls the port hands it the keyboard and
 *    the game controllers; when the game finishes a frame the port queues the frame's sound and waits for
 *    the frame's time (60 a second) to pass. What the board keeps with the power off is kept in two files,
 *    beside the executable on Windows and in the user's folder for the game elsewhere (saves_folder):
 *    orunners.eeprom the EEPROM (the settings and their copy), orunners.bookkeeping the part of the sound
 *    board's RAM the game keeps on the battery (the bookkeeping, the ten course records and the credits
 *    among it, its checksum and its copy), each value low byte first as the V70 holds it, so that the files
 *    are the same on a processor of either byte order; the console version's are outrunners.eeprom and
 *    outrunners.bookkeeping.
 *
 *    The game's data is its assets (game/assets.h), out of the player's ROM set: --assets (a pack, or a folder
 *    extract_assets.py wrote), the pack the game made itself in the folder of what it keeps, or a pack
 *    (outrunners.assets) or the folder 'assets' beside the executable, beside the .app on macOS, in the folder
 *    of what the game keeps, or in the current folder. Where there is none, the first run makes the pack out of
 *    the ROM set itself in the folder of what the game keeps (first_run.c, runtime/src/extract.c, in a moment):
 *    orunners.zip or rom/ beside the game or in that folder, or a set dropped on its window. --game SET gives
 *    it the set (orunners.zip, or a folder of its files) to take them out of first, as a launcher or a
 *    shortcut can; --prepare --game SET only takes them out, with no window, saying how far it is on the
 *    standard output ("progress 0.1 Reading the ROM set"), and ends (RecompLauncher's setup step:
 *    recomplauncher.json). Without them the game starts as before.
 *
 *    The game devices (ORUNNERS_HANDHELD) make nothing from the ROM set: their assets pack (outrunners.assets)
 *    comes with the game, made on a computer, and their picture is fixed (fix_window_settings). On Anbernic's
 *    handhelds it is beside the executable, where the game keeps what it writes; on the Switch it is in the
 *    .nro's or the .nsp's romfs, and what the game writes goes to /switch/outrunners/ on the SD card, with
 *    outrunners.log.
 *
 *    --script plays a control script (runtime/include/s32/script.h) instead of the keyboard, to its end,
 *    from a blank EEPROM and sound RAM that it does not keep; --fast runs it without waiting for the frames'
 *    time.
 *    --actions (OutRunners, with --script) plays the console's menu actions as orunners_console_headless's
 *    --actions does (tests/console).
 *    --hashes, --video-hashes and --sound-hashes write for each frame the hashes ports/headless and
 *    tools/core/system32/reference/s32ref write, so a script run in the window compares with the reference
 *    frame by frame; --frame-hashes FILE each frame as the window shows it (the GPU's read back), so a run with
 *    the frames on the GPU compares with one on the CPU.
 *    The frames are mixed on the GPU where SDL's renderer is GL's with OpenGL 3 or OpenGL ES 3 (gl_mixer.c), and
 *    their layers (the text, the tilemaps, the bitmap, the backdrop) and sprites drawn there: --cpu-mixer leaves
 *    them all to the video, as where it cannot, --cpu-layers the layers, --cpu-sprites the sprites; --gpu-check
 *    has both draw them and compares the GPU's frames, read back, with the video's, pixel for pixel, in
 *    outrunners.log.
 *    A game device whose GPU does not keep the frames at 60 a second goes to --cpu-mixer's by itself, once a run,
 *    where its processor is quicker at it (watch_pace); outrunners.log says so.
 *
 *    Controls (the cabinet's player 1; player 2 on the second game controller):
 *      left, right arrows             the wheel (it comes back to the centre when let go)
 *      up arrow, down arrow           gas, brake
 *      Q, A                           shift up, shift down
 *      space                          DJ (the music)      [ ]    << and >> (the song)
 *      5, 6                           coins 1-2           1, 2   starts 1-2
 *      9                              service             F2     test (the operator's menu)
 *      Escape                         quit                F11 or Alt+Enter   full screen
 *      F3                             smooth or sharp pixels
 *    Game controllers: the left stick is the wheel, the right trigger the gas, the left trigger the brake,
 *    the right and left shoulders shift up and down, Y the DJ, the pad's left and right << and >>, Start
 *    the start, Back a coin. A device is a game controller where SDL has a layout for it: its own, or
 *    gamecontrollerdb.txt's in the folder of what the game keeps (SDL's format, a line a device: the
 *    console's SET UP WHEEL writes its layouts there, wheel_setup.c). A racing wheel with force feedback
 *    comes back to the centre on a spring, as the cabinet's did, and shakes while the cabinet's wheel motor
 *    runs (in a crash, off the road); a game controller rumbles then (forces.c): the arcade game's at half
 *    their strength, the console's at OPTIONS > STEERING's CENTRING and VIBRATION.
 */
#include "s32/machine.h"
#include "s32/program.h"
#include "s32/script.h"
#include "s32/video.h"
#include "sound/output.h"
#include "game/assets.h"
#ifndef ORUNNERS_HANDHELD    /* (a device makes nothing from the ROM set: its pack comes with the game) */
#include "first_run.h"
#include "game/extract.h"
#elif defined(ORUNNERS_IOS)  /* (but iOS, whose package carries none: the player's orunners.zip, ios_assets) */
#include "game/extract.h"
#endif
#include "s32/workers.h"
#include "forces.h"
#ifdef ORUNNERS_CONSOLE
#include "console.h"
#include "controls.h"
#endif
#ifdef ORUNNERS_TOUCH
#include "touch.h"
#endif
#if defined(ORUNNERS_CONSOLE) && !defined(ORUNNERS_HANDHELD)
#define WHEEL_SETUP    /* OPTIONS > STEERING's SET UP WHEEL: a computer's (wheel_setup.c, wheel_extras.c) */
#include "wheel_setup.h"
#include "wheel_extras.h"
#endif

#include "port_sdl.h"           /* SDL 3; or its names over a device's own SDL 2 (sdl2_layer.h) */
#ifndef ORUNNERS_SDL2_LAYER
#include <SDL3/SDL_main.h>      /* (the program's start as each platform has it: WinMain, Android's activity) */
#include "gl_present.h"         /* (SMOOTH's and CRT's shader, on SDL 3's GL renderers) */
#endif
#include "gl_mixer.h"           /* (the frames mixed on the GPU: SDL 3's GL renderers, SDL 2's OpenGL ES one) */

#ifdef __SWITCH__
#include <switch.h>        /* romfsInit: the game's own files, its .nro's or .nsp's */
#include <sys/stat.h>
#define SWITCH_FOLDER "sdmc:/switch/outrunners"    /* the game's folder on the SD card */
#endif
#if defined(ORUNNERS_HANDHELD) && !defined(_WIN32) && !defined(__SWITCH__)
#include <unistd.h>        /* fsync: the log on the card as it is written */
#endif
#ifndef ORUNNERS_HANDHELD
#ifdef _WIN32
#include <io.h>            /* _isatty: the log, unless a terminal shows what the game says */
#define STDERR_TERMINAL()  (_isatty(_fileno(stderr)) != 0)
#else
#include <unistd.h>        /* isatty */
#define STDERR_TERMINAL()  (isatty(fileno(stderr)) != 0)
#endif
#endif

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__ANDROID__) && defined(ORUNNERS_CONSOLE)
static void android_multicast_lock(bool wanted);
#endif

/* The console version (console/, OutRunners) shows the left seat's screen alone, both in 2 PLAYERS, and
   plays both sides' sound on both speakers; the arcade one (OutRunners Arcade) both screens, each side's
   sound on its own speaker. Each keeps its own files */
#ifdef ORUNNERS_CONSOLE
#define TITLE               "OutRunners"
#define FILE_NAME           "outrunners"
#else
#define TITLE               "OutRunners Arcade"
#define FILE_NAME           "orunners"
#endif
#define PLAYERS             2
#define WINDOW_SCALE        2
#define QUEUE_FRAMES_MAX    6          /* sound queued beyond this many frames is dropped */
#define WHEEL_LEFT          0x10       /* the wheel's travel, as MAME has it */
#define WHEEL_CENTRE        0x80
#define WHEEL_RIGHT         0xf0
#define WHEEL_TURN          6          /* a frame, while a key holds it */
#define WHEEL_RETURN        8          /* a frame, back to the centre */
#define PEDAL_PRESS         0x20       /* a frame, while a key holds it */
#define PEDAL_LIFT          0x30
#define STICK_DEAD_ZONE     4000
#define BACKUP_RAM_START    0x1f00     /* what the game keeps of the sound board's RAM: 701F00-701FF9 */
#define ASSETS_PACK         "outrunners.assets"    /* the assets in one file (game/assets.h), the devices' */
#ifdef __SWITCH__
#define VIDEO_WORKERS       2          /* the video's rows on cores 1 and 2 (the game's is 0; 3 is the system's) */
#else
#define VIDEO_WORKERS       SDL_min(SDL_GetNumLogicalCPUCores() - 1, 3)    /* up to three more cores (a handheld's four) */
#endif
#ifdef ORUNNERS_HANDHELD_KEYS
#ifndef HANDHELD_MENU_BUTTON
#define HANDHELD_MENU_BUTTON 8         /* the joystick button that leaves the game: the RG40XX H's MENU */
#endif
#endif
#define WHEEL_MOTOR         0x10       /* output port D: the cabinet's wheel motor (forces.c) */
#ifdef ORUNNERS_CONSOLE
#define CENTRING            console_window_settings.centring     /* OPTIONS > STEERING's */
#define VIBRATION           console_window_settings.vibration
#define TYRE_SLIP           console_window_settings.tyre_slip    /* (issue 48) */
#define TYRES_SLIDING(player) console_tyres_sliding(player)
#else
#define CENTRING            50         /* a racing wheel's spring, as the cabinet's: half its strongest */
#define VIBRATION           50
#define TYRE_SLIP           0          /* (the cabinet's: no force of the tyres) */
#define TYRES_SLIDING(player) false
#endif
#if defined(ORUNNERS_HANDHELD)
#define VSYNC               false      /* (a device's screen as its SDL shows it: Anbernic's 2.0.12 has no
                                          SDL_SetRenderVSync) */
#elif defined(ORUNNERS_CONSOLE)
#define VSYNC               console_window_settings.vsync    /* OPTIONS > VIDEO's */
#else
#define VSYNC               true
#endif
#define BACKUP_RAM_SIZE     0xfa

#define USAGE "Usage: orunners [--script FILE [--fast]] [--hashes FILE] [--video-hashes FILE] [--sound-hashes FILE] [--frame-hashes FILE]" \
	" [--assets FILE] [--game SET] [--prepare --game SET] [--cpu-mixer | --cpu-layers | --cpu-sprites | --gpu-check]" \
	" [--actions FILE]"
#define PREPARE_NO_SET      2          /* --prepare's end without --game */
#define PREPARE_NOT_TAKEN   3          /* --prepare's end with a set the assets could not come out of */

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_AudioStream *audio;    /* the sound's stream, on the default device */
#ifndef ORUNNERS_SDL2_LAYER
static SDL_AudioDeviceID audio_device;    /* (the default device, at its own format: open_audio) */
#endif
static SDL_Gamepad *controllers[PLAYERS];
#ifndef ORUNNERS_CONSOLE
static bool smooth;                   /* the arcade's F3: smooth pixels (the console's are OPTIONS > VIDEO's) */
#endif
static uint64_t next_frame;           /* performance counter value the next frame waits for */
static bool vsync_on;                 /* the renderer shows each frame at the screen's refresh (apply_vsync) */
static int screen_paced;              /* VSYNC on a screen at 60 Hz or a multiple of it: the refreshes a frame stays,
                                         whose pace the game takes; 0: the clock paces the frames (wait_for_frame) */
static int64_t refreshes_owed;      /* screen_paced: the time the frames late for their refresh took from the game,
                                       in the performance counter's ticks (wait_for_frame) */
static bool refresh_not_waited;     /* screen_paced: this frame left out, the next one's work at once */
static char eeprom_path[1024];
static char backup_ram_path[1024];
static uint8_t backup_ram_saved[BACKUP_RAM_SIZE];    /* as the board's memory had it when it was saved or loaded */
static s32_script *script;
static bool fast;
static FILE *hashes;
static FILE *video_hashes;
static FILE *sound_hashes;
static FILE *frame_hashes;          /* --frame-hashes: each frame as the window shows it (the GPU's read back) */
static uint64_t shown_hash;
static bool gpu_mixer;              /* the frames mixed on the GPU (gl_mixer.c); the video draws their layers */
static bool cpu_mixer;              /* --cpu-mixer: the video mixes them, as where the GPU cannot */
static bool gpu_layers;             /* the layers drawn on the GPU too (gl_mixer_draws_layers) */
static bool cpu_layers;             /* --cpu-layers: the video draws them */
static bool gpu_sprites;            /* the sprites drawn on the GPU too (gl_mixer_draws_sprites) */
static bool cpu_sprites;            /* --cpu-sprites: the video draws them */
static bool gpu_check;              /* --gpu-check: both mix them, and the GPU's is read back and compared */
static uint64_t gpu_checked, gpu_frames_differing, gpu_pixels_differing;
static bool gpu_mixed[2];           /* a screen's last frame the GPU's, at gpu_places in the texture */
static SDL_Rect gpu_places[2];
static int gpu_firsts[2];           /* the frame's column at the place's left */

/* The wheels and pedals as the keyboard leaves them, frame to frame */
static int wheel[PLAYERS] = { WHEEL_CENTRE, WHEEL_CENTRE };
static int gas[PLAYERS];
static int brake[PLAYERS];

/* ---- files ---- */

/* The EEPROM's 64 words, each low byte first: the file is the same on a processor of either byte order */
static void save_eeprom(void)
{
	uint8_t bytes[S32_EEPROM_WORDS * 2];
	FILE *output;

	if (script || !s32_board.eeprom.dirty)    /* (a script starts from a blank EEPROM: the player's stays) */
		return;
	output = fopen(eeprom_path, "wb");
	if (!output)
		return;
	for (int word = 0; word < S32_EEPROM_WORDS; word++)
	{
		bytes[word * 2] = (uint8_t)s32_board.eeprom.data[word];
		bytes[word * 2 + 1] = (uint8_t)(s32_board.eeprom.data[word] >> 8);
	}
	fwrite(bytes, 1, sizeof(bytes), output);
	fclose(output);
	s32_board.eeprom.dirty = false;
}

static void load_eeprom(void)
{
	FILE *input = fopen(eeprom_path, "rb");
	uint8_t bytes[S32_EEPROM_WORDS * 2];

	if (!input)
		return;
	if (fread(bytes, 1, sizeof(bytes), input) == sizeof(bytes))
		for (int word = 0; word < S32_EEPROM_WORDS; word++)
			s32_board.eeprom.data[word] = (uint16_t)(bytes[word * 2] | bytes[word * 2 + 1] << 8);
	fclose(input);
}

/* The sound board's 8 KB RAM is on the board's battery. The game keeps its bookkeeping in it (the checksum
   at 701F00, the block from 701F02 with the course records at 701F32 and the credits at 701F74, its copy
   from 701F7E: bookkeeping_check, load_course_records); the rest is the sound program's, which clears
   E000-FDFF (700000-701DFF) when it starts, and the game clears 701FFF. MAME keeps none of it. The
   bookkeeping is halfwords (bookkeeping_checksum sums it so: symbols.txt), which the board's memory keeps in the
   host's order; the file has each one low byte first, as the V70 holds it, the same on a processor of either
   byte order */
static void save_backup_ram(void)
{
	const uint8_t *kept = &s32_board.shared_ram[BACKUP_RAM_START];
	uint8_t bytes[BACKUP_RAM_SIZE];
	uint16_t halfword;
	FILE *output;

	if (script || memcmp(kept, backup_ram_saved, BACKUP_RAM_SIZE) == 0)    /* (a script's stays apart too) */
		return;
	output = fopen(backup_ram_path, "wb");
	if (!output)
		return;
	for (int at = 0; at < BACKUP_RAM_SIZE; at += 2)
	{
		memcpy(&halfword, &kept[at], sizeof(halfword));
		bytes[at] = (uint8_t)halfword;
		bytes[at + 1] = (uint8_t)(halfword >> 8);
	}
	if (fwrite(bytes, 1, BACKUP_RAM_SIZE, output) == BACKUP_RAM_SIZE)
		memcpy(backup_ram_saved, kept, BACKUP_RAM_SIZE);
	fclose(output);
}

static void load_backup_ram(void)
{
	FILE *input = fopen(backup_ram_path, "rb");
	uint8_t *kept = &s32_board.shared_ram[BACKUP_RAM_START];
	uint8_t bytes[BACKUP_RAM_SIZE];

	if (!input)
		return;
	if (fread(bytes, 1, sizeof(bytes), input) == sizeof(bytes))
	{
		for (int at = 0; at < BACKUP_RAM_SIZE; at += 2)
		{
			const uint16_t halfword = (uint16_t)(bytes[at] | bytes[at + 1] << 8);
			memcpy(&kept[at], &halfword, sizeof(halfword));
		}
		memcpy(backup_ram_saved, kept, BACKUP_RAM_SIZE);
	}
	fclose(input);
}

/* ---- the picture ---- */

/* The screens the window shows, from the left one: the arcade's two; the console's left one, both in
   2 PLAYERS */
static int screens_shown(void)
{
#ifdef ORUNNERS_CONSOLE
	return console_both_screens() ? 2 : 1;
#else
	return 2;
#endif
}

#ifdef SDL_PLATFORM_IOS
/* ---- iOS and iPadOS (ports/ios, as TMNT's port's) ---- */

static bool ios_background;    /* the app gone to the background (ios_app_events): nothing drawn there */

/* The app's Documents folder, which the Files app shows as the app's own (Info.plist's UIFileSharingEnabled and
   LSSupportsOpeningDocumentsInPlace): where the player puts orunners.zip, and the folder of what the game keeps
   and of its log. HOME is the app's own container on iOS. The caller frees it (SDL_free) */
static char *ios_documents(void)
{
	const char *home = getenv("HOME");
	const size_t length = (home ? strlen(home) : 0) + sizeof("/Documents/");
	char *folder = SDL_malloc(length);

	if (folder)
		snprintf(folder, length, "%s/Documents/", home ? home : "");
	return folder;
}

/* The app going to the background and coming back, as SDL sends them (an event watch: at once, before the frame's
   events are read, as iOS may give the app no more time): from SDL_EVENT_WILL_ENTER_BACKGROUND to
   SDL_EVENT_DID_ENTER_FOREGROUND nothing is drawn (present), an app's GPU work being refused there */
static bool ios_app_events(void *data, SDL_Event *event)
{
	(void)data;
	if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND)
		ios_background = true;
	else if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND)
		ios_background = false;
	return true;
}

/* The width of each of the screen's sides the notch or the Dynamic Island takes in landscape (the window's safe
   area, SDL's: the larger of its left and right), in the renderer's pixels for a screen 'out_width' of them wide:
   the picture stays between them, and WIDE is chosen for the width between them (present). 0 where none is known */
static int ios_side_inset(int out_width)
{
	SDL_Rect safe;
	int points = 0, points_high = 0;

	if (!window || !SDL_GetWindowSize(window, &points, &points_high) || points <= 0
		|| !SDL_GetWindowSafeArea(window, &safe))
		return 0;
	return (int)(SDL_max(safe.x, points - (safe.x + safe.w)) * (double)out_width / points + 0.5);
}
#endif

#ifdef ORUNNERS_TOUCH
#define TABLET_SIDE_INCHES 4.0    /* a tablet's screen (an open Fold's too): its short side at least this long */

static bool tablet;               /* the screen is a tablet's: 2 PLAYERS there, the two screens facing each other */

/* A tablet's screen, by its pixels and their density */
static bool tablet_screen(int width, int height)
{
#ifdef SDL_PLATFORM_IOS
	(void)width;
	(void)height;
	return SDL_IsTablet();    /* (an iPad) */
#else
	/* (Android's density, its dots an inch: SDL 3's content scale is it over 160, and has no SDL_GetDisplayDPI;
	   before the window, the first display's) */
	const float dots = 160.0f
		* SDL_GetDisplayContentScale(window ? SDL_GetDisplayForWindow(window) : SDL_GetPrimaryDisplay());

	if (dots <= 0.0f)
		return false;
	return SDL_min(width, height) / dots >= TABLET_SIDE_INCHES;
#endif
}
#endif

/* 2 PLAYERS on a tablet: the screens facing each other, the second turned for the player across */
static bool screens_facing(void)
{
#ifdef ORUNNERS_TOUCH
	return screens_shown() == 2 && tablet;
#else
	return false;
#endif
}

/* One screen over the other (the console's 2 PLAYERS, VERTICAL, or facing each other) */
static bool screens_stacked(void)
{
#ifdef ORUNNERS_CONSOLE
	return screens_shown() == 2 && (console_window_settings.vertical || screens_facing());
#else
	return false;
#endif
}

/* The window's picture, in the game's pixels: its screens side by side, or one over the other */
/* A screen's picture, in the game's pixels: 320, or with the console's WIDE 16:10, 16:9, 20:9 or 21:9 its width
   as console_wide_shown_width has it (what is put against its edge is placed by the same) */
static int screen_width(void)
{
#ifdef ORUNNERS_CONSOLE
	/* (2 PLAYERS: each screen the board's 320, console_wide_side; as wide as WIDE's they sat between black bars,
	   smaller than the window had room for: issue 44) */
	return console_wide_shown_width(screens_shown() == 2 ? WIDE_OFF : console_wide_in_effect());
#else
	return 320;
#endif
}

static void picture_size(int *width, int *height)
{
	*width = (screens_stacked() ? 1 : screens_shown()) * screen_width();
	*height = (screens_stacked() ? 2 : 1) * S32_VIDEO_HEIGHT;
}

#if defined(ORUNNERS_CONSOLE) && ((defined(ORUNNERS_SCREEN_WIDE) && (defined(__ANDROID__) || defined(SDL_PLATFORM_IOS))) \
	|| defined(ORUNNERS_TOUCH_TEST))
/* WIDE as the screen's shape asks, the window the whole screen: Android's (its VIDEO has no WIDE), and the
   touch controls' check on a computer, whose window is the phone's screen. The screen can change its shape
   mid-game, a Fold opened or closed (Sebas): WIDE is chosen again then, the picture's new width from the next
   frame (on_controls_update sees it) */
#define WIDE_BY_SCREEN
#elif defined(ORUNNERS_CONSOLE) && !defined(ORUNNERS_HANDHELD)
/* A computer's OPTIONS > VIDEO > WIDE AUTO (issue 40): WIDE as the shape of the screen the window is on asks,
   chosen again where it changes, a Steam Deck's 16:10 in its hands and 16:9 docked to a TV, as the Simpsons
   port's; the window sized again for it */
#define WIDE_AUTO_BY_SCREEN
#endif

#if defined(WIDE_BY_SCREEN) || defined(WIDE_AUTO_BY_SCREEN)
static int shape_width, shape_height;    /* the screen WIDE was last chosen for */

/* WIDE for a screen of 'width' x 'height' (either way up: its long side across): on a computer 21:9 where it is
   2.3 times as wide as high or more (an ultrawide monitor's 2560 x 1080 or 3440 x 1440, issue 44; a wider one
   has it between black bars); 20:9 where it is twice as wide as high or more, 16:9 from 16:9 on, 16:10 from 3:2
   on; a narrower one's none, the game's 4:3 picture filling it (a 4:3 handheld's: issue 15), but a tablet's
   16:9, the picture at the top and the controls and the route map under it (an open Fold's: Sebas) */
static int wide_for_screen(int width, int height)
{
	const int long_side = SDL_max(width, height), short_side = SDL_min(width, height);

#ifdef WIDE_AUTO_BY_SCREEN
	if (10 * long_side >= 23 * short_side)
		return WIDE_21_9;
#endif
	if (long_side >= 2 * short_side)
		return WIDE_20_9;
#ifdef ORUNNERS_TOUCH
	if (9 * long_side >= 16 * short_side || tablet_screen(width, height))
#else
	if (9 * long_side >= 16 * short_side)
#endif
		return WIDE_16_9;
	return 2 * long_side >= 3 * short_side ? WIDE_16_10 : WIDE_OFF;
}

static const char *wide_name(int wide)
{
	return wide == WIDE_21_9 ? "21:9" : wide == WIDE_20_9 ? "20:9" : wide == WIDE_16_9 ? "16:9" : wide == WIDE_16_10 ? "16:10"
		: "OFF";
}
#endif

#ifdef WIDE_BY_SCREEN
/* The screen's size at a frame, as the renderer has it: WIDE chosen again where it changed (the log says so) */
static void follow_screen(int width, int height)
{
	if (width <= 0 || height <= 0 || (width == shape_width && height == shape_height))
		return;
	shape_width = width;
	shape_height = height;
	console_window_settings.wide = wide_for_screen(width, height);
	fprintf(stderr, "screen %dx%d: WIDE %s\n", width, height, wide_name(console_window_settings.wide));
}
#endif

#ifdef WIDE_AUTO_BY_SCREEN
/* The screen's shape: full screen, the renderer's whole output; in a window, the desktop's mode of the display
   the window is on (the monitor's) */
static void screen_shape(int *width, int *height)
{
	const SDL_DisplayMode *mode;

	*width = *height = 0;
	if (window && !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN)
		&& (mode = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window))) != NULL)
	{
		*width = mode->w;
		*height = mode->h;
		return;
	}
	if (renderer)
		SDL_GetCurrentRenderOutputSize(renderer, width, height);
}

/* WIDE AUTO's chosen again where the screen's shape changed (the log says so); the window sized again for it, as
   for a setting changed (apply_window_settings), where the WIDE in effect changed */
static void follow_screen(void)
{
	const int before = console_wide_in_effect();
	int width, height;

	screen_shape(&width, &height);
	if (width <= 0 || height <= 0 || (width == shape_width && height == shape_height))
		return;
	shape_width = width;
	shape_height = height;
	console_set_screen_wide(wide_for_screen(width, height));
	fprintf(stderr, "screen %dx%d: WIDE AUTO -> %s\n", width, height, wide_name(wide_for_screen(width, height)));
	if (console_wide_in_effect() != before)
		console_window_settings.changed = true;
}
#endif

/* SDL 3 draws with float rectangles: 'rect' as one, in 'out' (NULL stays NULL: the whole) */
static const SDL_FRect *float_rect(const SDL_Rect *rect, SDL_FRect *out)
{
	if (!rect)
		return NULL;
	SDL_RectToFRect(rect, out);
	return out;
}

/* ---- the pixels: sharp, smooth ("sharp bilinear": a whole number of times with sharp pixels into 'scaled',
   then that softened the rest of the way, so only the pixels' edges blend), plain bilinear, or CRT (a
   multiplying overlay on smooth pixels, the size the picture is shown at), as SegaSonic's ---- */

/* CRT's and CRT SOFT's look (issue 82: CRT heavy for some, the lighter one beside it, its three in outrunners.ini:
   crt_soft_scanlines, crt_soft_mask and crt_soft_vignette, each 0 to 100) */
static struct crt_look
{
	double scanline_dark;    /* how much the scanlines' edges darken (their middles keep it all) */
	double mask;             /* the other two channels in a phosphor column */
	double vignette;         /* how much the corners darken */
} crt_looks[2] = { { 0.45, 0.80, 0.18 }, { 0.25, 0.92, 0.10 } };

static SDL_Texture *scaled;
static int scaled_times;
static SDL_Texture *crt_overlay;
static int crt_width, crt_height, crt_rows, crt_soft;

/* How bright a line of a picture of 'height' lines is, its game row's scanline: 1 in the row's middle, less toward its
   edges. By its place among the row's lines, not by where it falls between the row's edges: at a size that is no whole
   number of times the game's (720 or 1080 lines, a window of any size) that place drifts from row to row, and with it
   the scanlines came and went down the picture. A row of two lines (640x448: an Anbernic, an R36S, a Switch's 2
   PLAYERS) has them as far from its middle, as dark as each other, and no scanline showed: the first keeps all its
   light and the second gives up what both did. Under two lines a row there is no room for a scanline: none */
static double scanline(int y, int height, int rows)
{
	const int row = (int)((2 * (int64_t)y + 1) * rows / (2 * (int64_t)height));
	int first = y, end = y + 1;
	double middle;

	if (height < 2 * rows)
		return 1.0;
	while (first > 0 && (2 * (int64_t)first - 1) * rows / (2 * (int64_t)height) == row)
		first--;
	while (end < height && (2 * (int64_t)end + 1) * rows / (2 * (int64_t)height) == row)
		end++;
	middle = sin(3.14159265358979 * (y - first + 0.5) / (end - first));
	if (end - first > 2)
		return middle;
	return y == first ? 1.0 : 2.0 * middle - 1.0;
}

/* For each pixel of the shown picture: its game row's scanline, the column's phosphor (red, green, blue in turn), and
   the vignette toward the edges */
static void make_crt_overlay(int width, int height, int rows, int soft)
{
	const struct crt_look *const look = &crt_looks[soft];
	uint32_t *pixels;
	int pitch = 0;

	if (crt_overlay && crt_width == width && crt_height == height && crt_rows == rows && crt_soft == soft)
		return;
	if (crt_overlay)
		SDL_DestroyTexture(crt_overlay);
	crt_overlay = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
	crt_width = width;
	crt_height = height;
	crt_rows = rows;
	crt_soft = soft;
	if (!crt_overlay || !SDL_LockTexture(crt_overlay, NULL, (void **)&pixels, &pitch))
		return;
	for (int y = 0; y < height; y++)
	{
		const double scan = 1.0 - look->scanline_dark * (1.0 - scanline(y, height, rows));
		const double dy = (2.0 * y / height - 1.0);

		for (int x = 0; x < width; x++)
		{
			const double dx = (2.0 * x / width - 1.0);
			const double light = scan * (1.0 - look->vignette * (dx * dx * dy * dy));
			const int phosphor = x % 3;
			const int red = (int)(255.0 * light * (phosphor == 0 ? 1.0 : look->mask));
			const int green = (int)(255.0 * light * (phosphor == 1 ? 1.0 : look->mask));
			const int blue = (int)(255.0 * light * (phosphor == 2 ? 1.0 : look->mask));

			pixels[y * (pitch / 4) + x] = 0xFF000000u | (uint32_t)red << 16 | (uint32_t)green << 8 | (uint32_t)blue;
		}
	}
	SDL_UnlockTexture(crt_overlay);
	SDL_SetTextureBlendMode(crt_overlay, SDL_BLENDMODE_MOD);
}

/* The pixels the window shows: the console's OPTIONS > VIDEO; the arcade's F3, sharp or smooth */
static int pixels_kind(void)
{
#ifdef ORUNNERS_CONSOLE
	return console_window_settings.pixels;
#else
	return smooth ? 1 : 0;
#endif
}

#ifdef ORUNNERS_CONSOLE
/* ---- the pause ---- */

static bool pause_requested;
static bool pause_shown;            /* the window shows pause_pixels, not the game's frame */
static uint32_t pause_pixels[2][S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];
static int pause_widths[2];
#endif

#ifdef ORUNNERS_TOUCH
/* The route map beside the race (console_side_map_shown): the right screen's frame, its board's columns, in
   the texture's corner the screens leave free */
#define SIDE_MAP_WIDTH 320
#define SIDE_MAP_CAR_HEIGHT 16    /* the car on the map, above its place */

static const SDL_Rect side_map_source = { S32_VIDEO_MAX_WIDTH, S32_VIDEO_HEIGHT, SIDE_MAP_WIDTH, S32_VIDEO_HEIGHT };

static bool draw_on_gpu(const SDL_Rect *place, int first, const s32_mixing *mixing);

static void upload_side_map(void)
{
	int width = 0;
	const uint32_t *pixels = s32_video_frame(1, &width);
	const int first = width > SIDE_MAP_WIDTH ? (width - SIDE_MAP_WIDTH) / 2 : 0;    /* (the middle of a WIDE frame) */
	const s32_mixing *const mixing = s32_video_mixing(1);

	if (gpu_mixer && mixing->mixed && !mixing->black && draw_on_gpu(&side_map_source, first, mixing))
		return;
	SDL_UpdateTexture(texture, &side_map_source, pixels + first, S32_VIDEO_MAX_WIDTH * (int)sizeof(uint32_t));
}

/* And filling the room under the picture, behind the controls (Sebas: none of it black): as large as it
   takes, the part of it shown the one around the car */
static void present_side_map(const SDL_Rect *room)
{
	const double scale = SDL_max((double)room->w / side_map_source.w, (double)room->h / side_map_source.h);
	SDL_Rect part;
	SDL_FRect from, to;
	int car_x, car_y;

	console_side_map_car(&car_x, &car_y);
	part.w = SDL_min(side_map_source.w, (int)lround(room->w / scale));
	part.h = SDL_min(side_map_source.h, (int)lround(room->h / scale));
	part.x = side_map_source.x + SDL_clamp(car_x - part.w / 2, 0, side_map_source.w - part.w);
	part.y = side_map_source.y + SDL_clamp(car_y - SIDE_MAP_CAR_HEIGHT / 2 - part.h / 2, 0, side_map_source.h - part.h);
	SDL_RenderTexture(renderer, texture, float_rect(&part, &from), float_rect(room, &to));
}
#endif

#ifdef ORUNNERS_CONSOLE
/* ---- OPTIONS > FPS: the frames shown a second, at the picture's top right and in a window's title ---- */

#define FPS_GLYPHS "0123456789 FPS"

/* FPS_GLYPHS' letters, 3 x 5 pixels of the game's: a row each, its high bit the left */
static const uint8_t fps_glyphs[][5] = {
	{ 7, 5, 5, 5, 7 }, { 2, 6, 2, 2, 7 }, { 7, 1, 7, 4, 7 }, { 7, 1, 7, 1, 7 }, { 5, 5, 7, 1, 1 },
	{ 7, 4, 7, 1, 7 }, { 7, 4, 7, 5, 7 }, { 7, 1, 2, 2, 2 }, { 7, 5, 7, 5, 7 }, { 7, 5, 7, 1, 7 },
	{ 0, 0, 0, 0, 0 }, { 7, 4, 6, 4, 4 }, { 6, 5, 6, 4, 4 }, { 3, 4, 2, 1, 6 }
};
static int fps_counted = -1;    /* the last half second's frames a second (-1: none counted yet) */

/* A frame shown: the frames a second, each half second; a computer's window says them in its title */
static void count_fps(void)
{
	static uint64_t start;
	static int frames;
	const uint64_t now = SDL_GetPerformanceCounter(), frequency = SDL_GetPerformanceFrequency();

	if (!start)
		start = now;
	if (++frames < 2 || now - start < frequency / 2)
		return;
	fps_counted = (int)lround(frames * (double)frequency / (double)(now - start));
	start = now;
	frames = 0;
#ifndef ORUNNERS_HANDHELD
	static bool titled;

	if (console_window_settings.fps || titled)
	{
		char title[48];

		snprintf(title, sizeof(title), console_window_settings.fps ? TITLE " - %d FPS" : TITLE, fps_counted);
		SDL_SetWindowTitle(window, title);
		titled = console_window_settings.fps;
	}
#endif
}

/* The frames a second at the top right of the picture 'shown', its letters the game's pixels, with a shadow */
static void draw_fps(const SDL_Rect *shown)
{
	SDL_FRect cells[2][14 * 15];
	int count = 0;
	char text[16];
	const int pixel = SDL_max(1, shown->h / S32_VIDEO_HEIGHT);
	int x;

	if (!console_window_settings.fps || fps_counted < 0)
		return;
	snprintf(text, sizeof(text), "%d FPS", SDL_min(fps_counted, 999));
	x = shown->x + shown->w - (4 * (int)strlen(text) + 3) * pixel;
	for (const char *letter = text; *letter; letter++, x += 4 * pixel)
	{
		const uint8_t *rows = fps_glyphs[strchr(FPS_GLYPHS, *letter) - FPS_GLYPHS];

		for (int row = 0; row < 5; row++)
			for (int column = 0; column < 3; column++)
				if (rows[row] & (4 >> column))
				{
					cells[1][count] = (SDL_FRect){ (float)(x + column * pixel), (float)(shown->y + (4 + row) * pixel),
						(float)pixel, (float)pixel };
					cells[0][count] = cells[1][count];
					cells[0][count].x += pixel;
					cells[0][count].y += pixel;
					count++;
				}
	}
	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
	SDL_RenderFillRects(renderer, cells[0], count);
	SDL_SetRenderDrawColor(renderer, 255, 224, 0, 255);
	SDL_RenderFillRects(renderer, cells[1], count);
}
#endif

/* VSYNC: the renderer shows each frame at the screen's refresh, unless the frames run as fast as they can
   (--fast). On a screen within half a percent of 60 Hz or a multiple of it (59.94, 119.88, 120 Hz) each frame
   stays as many refreshes, and the screen paces the game (screen_paced): no frame left out, none shown twice
   more than the others, and the sound follows (sound_follows_screen). On another (75, 144 Hz) the game keeps
   its own pace, 60 frames a second by the clock (wait_for_frame), and the screen shows them as they come. Again
   each second, the window may have gone to another screen */
static void apply_vsync(void)
{
#ifndef ORUNNERS_HANDHELD
	static int interval = -1;
	static float shown_hz;
	const SDL_DisplayMode *const mode = window ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)) : NULL;
	const float hz = mode ? mode->refresh_rate : 0.0f;
	const int refreshes = (int)(hz / S32_FRAME_RATE + 0.5f);
	int wanted = 0, paced = 0;

	if (VSYNC && !fast)
	{
		wanted = 1;
		if (refreshes >= 1 && refreshes <= 4
			&& SDL_fabsf(hz - (float)(refreshes * S32_FRAME_RATE)) <= (float)(refreshes * S32_FRAME_RATE) * 0.005f)
			wanted = paced = refreshes;
	}
	if (!renderer || (wanted == interval && hz == shown_hz))
		return;
	interval = wanted;
	shown_hz = hz;
	if (wanted > 1 && !SDL_SetRenderVSync(renderer, wanted))
	{
		wanted = 1;    /* (the renderer takes no interval but each refresh: the clock paces the frames) */
		paced = 0;
	}
	vsync_on = SDL_SetRenderVSync(renderer, wanted) && wanted != 0;
	screen_paced = vsync_on ? paced : 0;
	refreshes_owed = 0;
	refresh_not_waited = false;
	if (audio && !screen_paced)
		SDL_SetAudioStreamFrequencyRatio(audio, 1.0f);
	if (vsync_on)
		fprintf(stderr, screen_paced ? "vsync: on, the screen at %.2f Hz paces the frames, %d refreshes each\n"
			: "vsync: on, the screen at %.2f Hz, the frames at the clock's pace\n", hz, screen_paced);
	else
		fprintf(stderr, "vsync: off\n");
#endif
}

static uint32_t frames_left_out;    /* VSYNC: the frames not shown, behind the game's pace (frame_behind) */
static uint64_t first_frame_done;   /* the performance counter at the end of the game's first frame */

/* A frame a whole frame's time behind the game's pace (a screen a little slower than 60 a second, 59.94 Hz,
   or the machine busy) is not shown, so that it does not wait for the screen's refresh: the game, and its
   sound, keep their 60 a second, a frame left out now and then. Where the screen paces the game, a frame that
   missed its refresh stayed two: the next one is left out for it, never two in a row (issue 86: a Raspberry Pi 4
   with CRT, a few late each second, ran the whole game at 55 to 58) */
static bool frame_behind(void)
{
	static bool last;
	const int64_t frame_time = (int64_t)(SDL_GetPerformanceFrequency() / S32_FRAME_RATE);
	bool behind = false;

	if (vsync_on && screen_paced)
	{
		behind = !last && refreshes_owed >= frame_time * 3 / 4;
		if (behind)
			refreshes_owed -= frame_time;
		refresh_not_waited = behind;
	}
	else if (vsync_on)
		behind = SDL_GetPerformanceCounter() > next_frame + (uint64_t)frame_time;
	last = behind;
	frames_left_out += behind ? 1u : 0u;
	return behind;
}

/* The picture (its part 'source' of 'texture') in the window, as large as it fits with its proportions; with
   the screens facing each other, each screen on its half, the second turned half round */
static void present(SDL_Rect source)
{
	const int kind = pixels_kind();
	SDL_Rect shown[2], from[2];
	SDL_FRect a, b;    /* (a rectangle of those as SDL 3 draws with it) */
	bool shader_drawn = false;
	int pictures = 1;
	int out_width = 0, out_height = 0;
	double scale;
#ifdef ORUNNERS_TOUCH
	SDL_Rect map_room;
	bool map_room_there = false;
#endif

#ifdef SDL_PLATFORM_IOS
	if (ios_background)
		return;    /* (the app in the background: iOS refuses its GPU work there) */
#endif
	SDL_GetCurrentRenderOutputSize(renderer, &out_width, &out_height);
#if defined(WIDE_BY_SCREEN) && defined(SDL_PLATFORM_IOS)
	/* (WIDE for the screen between the sides the notch or the Dynamic Island takes) */
	follow_screen(out_width - 2 * ios_side_inset(out_width), out_height);
#elif defined(WIDE_BY_SCREEN)
	follow_screen(out_width, out_height);    /* (a Fold opened or closed: its WIDE, from the next frame) */
#elif defined(WIDE_AUTO_BY_SCREEN)
	follow_screen();    /* (the window on another monitor, a Steam Deck docked: WIDE AUTO's, from the next frame) */
#endif
	scale = SDL_min((double)out_width / source.w, (double)out_height / source.h);
#ifdef SDL_PLATFORM_IOS
	{
		/* (the picture between the notch's sides: as wide as fits there) */
		const int room = out_width - 2 * ios_side_inset(out_width);

		if (room > 0)
			scale = SDL_min(scale, (double)room / source.w);
	}
#endif
	shown[0].w = (int)(source.w * scale);
	shown[0].h = (int)(source.h * scale);
	shown[0].x = (out_width - shown[0].w) / 2;
	shown[0].y = (out_height - shown[0].h) / 2;
	from[0] = source;
#ifdef ORUNNERS_TOUCH
	/* (each frame, the screen as it is: a Fold opened or closed mid-game changes them all at once) */
	tablet = tablet_screen(out_width, out_height);
	console_offer_two_players(tablet);
	if (screens_facing())
	{
		touch_layout_facing(out_width, out_height, source.w, S32_VIDEO_HEIGHT, shown);
		for (int screen = 0; screen < 2; screen++)
			from[screen] = (SDL_Rect){ source.x, source.y + screen * S32_VIDEO_HEIGHT, source.w, S32_VIDEO_HEIGHT };
		pictures = 2;
		scale = (double)shown[0].w / source.w;
	}
	else
	{
		touch_layout(out_width, out_height, &shown[0]);    /* (a tall screen: the picture at the top, the controls under it) */
		map_room_there = touch_map_room(&map_room);
	}
	console_side_map_wanted(map_room_there);    /* (and between them the route map, from the game's next frame) */
#endif
#ifdef ORUNNERS_CONSOLE
	count_fps();
#endif
	if (frame_behind())
		return;    /* (not shown: nor drawn, CRT's the GPU's longest work) */
	SDL_SetTextureScaleMode(texture, kind == 2 ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);    /* (the bars black: draw_fps leaves its letters' yellow, issue 69) */
	SDL_RenderClear(renderer);
#ifndef ORUNNERS_SDL2_LAYER
	if ((kind == 1 || kind >= 3) && gl_present_open(renderer))
	{
		/* SMOOTH and CRT through the GPU's shader, each pixel at once (gl_present.c) */
		shader_drawn = true;
		for (int picture = 0; picture < pictures; picture++)
		{
			if (kind >= 3)
				make_crt_overlay(shown[picture].w, shown[picture].h, from[picture].h, kind == 4);    /* (once for a size) */
			shader_drawn = gl_present_draw(renderer, texture, &from[picture], &shown[picture], picture == 1,
				kind >= 3 ? GL_PRESENT_CRT : GL_PRESENT_SMOOTH, crt_overlay) && shader_drawn;
		}
	}
#endif
	if (shader_drawn)
		;
	else if (kind == 1 || kind >= 3)
	{
		const int times = SDL_max(1, (int)scale);
		SDL_Rect whole = { 0, 0, source.w * times, source.h * times };

		if (!scaled || scaled_times != times)
		{
			if (scaled)
				SDL_DestroyTexture(scaled);
			scaled = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
				2 * S32_VIDEO_MAX_WIDTH * times, 2 * S32_VIDEO_HEIGHT * times);
			if (scaled)
			{
				SDL_SetTextureScaleMode(scaled, SDL_SCALEMODE_LINEAR);
				SDL_SetTextureBlendMode(scaled, SDL_BLENDMODE_NONE);    /* (the game's pixels have no alpha) */
			}
			scaled_times = times;
		}
		if (scaled)
		{
			SDL_SetRenderTarget(renderer, scaled);
			SDL_RenderTexture(renderer, texture, float_rect(&source, &a), float_rect(&whole, &b));
			SDL_SetRenderTarget(renderer, NULL);
			SDL_RenderClear(renderer);
			for (int picture = 0; picture < pictures; picture++)
			{
				const SDL_Rect part = { (from[picture].x - source.x) * times, (from[picture].y - source.y) * times,
					from[picture].w * times, from[picture].h * times };

				SDL_RenderTextureRotated(renderer, scaled, float_rect(&part, &a), float_rect(&shown[picture], &b),
					picture == 1 ? 180.0 : 0.0, NULL, SDL_FLIP_NONE);
			}
		}
		if (kind >= 3)
			for (int picture = 0; picture < pictures; picture++)
			{
				make_crt_overlay(shown[picture].w, shown[picture].h, from[picture].h, kind == 4);
				if (crt_overlay)
					SDL_RenderTextureRotated(renderer, crt_overlay, NULL, float_rect(&shown[picture], &b),
						picture == 1 ? 180.0 : 0.0, NULL, SDL_FLIP_NONE);
			}
	}
	else
		for (int picture = 0; picture < pictures; picture++)
			SDL_RenderTextureRotated(renderer, texture, float_rect(&from[picture], &a), float_rect(&shown[picture], &b),
				picture == 1 ? 180.0 : 0.0, NULL, SDL_FLIP_NONE);
#ifdef ORUNNERS_TOUCH
	if (map_room_there && console_side_map_shown())
		present_side_map(&map_room);
	{
#ifdef ORUNNERS_TOUCH_TEST
		const bool gears[TOUCH_PLAYERS] = { true, true };    /* (a computer's check: the gears' buttons always, to see them) */
#else
		const bool gears[TOUCH_PLAYERS] = { console_manual_gears(0), console_manual_gears(1) };    /* (the manual transmission's) */
#endif

		touch_draw(renderer, gears);
	}
#endif
#ifdef ORUNNERS_CONSOLE
	draw_fps(&shown[0]);
#endif
	SDL_RenderPresent(renderer);
}

#ifdef ORUNNERS_CONSOLE
/* ---- the CONTROLS page's keys and buttons: Kenney's Input Prompts Pixel (CC0), 16 x 16 tiles, as
   SegaSonic's ---- */

typedef struct
{
	int what;      /* an SDL_Scancode or an SDL_GamepadButton */
	uint8_t row, column, tiles;    /* where in the sheet, and how many tiles wide */
	uint8_t over;  /* a tile of the same row drawn over it (the rest of PlayStation's symbols), or 0 */
} prompt;

static const prompt key_prompts[] = {
	{ SDL_SCANCODE_ESCAPE, 0, 17, 1 }, { SDL_SCANCODE_F1, 0, 18, 1 }, { SDL_SCANCODE_F2, 0, 19, 1 },
	{ SDL_SCANCODE_F3, 0, 20, 1 }, { SDL_SCANCODE_F4, 0, 21, 1 }, { SDL_SCANCODE_F5, 0, 22, 1 },
	{ SDL_SCANCODE_F6, 0, 23, 1 }, { SDL_SCANCODE_F7, 0, 24, 1 }, { SDL_SCANCODE_F8, 0, 25, 1 },
	{ SDL_SCANCODE_F9, 0, 26, 1 }, { SDL_SCANCODE_F10, 0, 27, 1 }, { SDL_SCANCODE_F11, 0, 28, 1 },
	{ SDL_SCANCODE_F12, 0, 29, 1 },
	{ SDL_SCANCODE_1, 1, 17, 1 }, { SDL_SCANCODE_2, 1, 18, 1 }, { SDL_SCANCODE_3, 1, 19, 1 },
	{ SDL_SCANCODE_4, 1, 20, 1 }, { SDL_SCANCODE_5, 1, 21, 1 }, { SDL_SCANCODE_6, 1, 22, 1 },
	{ SDL_SCANCODE_7, 1, 23, 1 }, { SDL_SCANCODE_8, 1, 24, 1 }, { SDL_SCANCODE_9, 1, 25, 1 },
	{ SDL_SCANCODE_0, 1, 26, 1 }, { SDL_SCANCODE_MINUS, 1, 27, 1 }, { SDL_SCANCODE_EQUALS, 1, 29, 1 },
	{ SDL_SCANCODE_BACKSPACE, 1, 32, 2 },
	{ SDL_SCANCODE_Q, 2, 17, 1 }, { SDL_SCANCODE_W, 2, 18, 1 }, { SDL_SCANCODE_E, 2, 19, 1 },
	{ SDL_SCANCODE_R, 2, 20, 1 }, { SDL_SCANCODE_T, 2, 21, 1 }, { SDL_SCANCODE_Y, 2, 22, 1 },
	{ SDL_SCANCODE_U, 2, 23, 1 }, { SDL_SCANCODE_I, 2, 24, 1 }, { SDL_SCANCODE_O, 2, 25, 1 },
	{ SDL_SCANCODE_P, 2, 26, 1 }, { SDL_SCANCODE_LEFTBRACKET, 2, 27, 1 }, { SDL_SCANCODE_RIGHTBRACKET, 2, 28, 1 },
	{ SDL_SCANCODE_BACKSLASH, 2, 31, 1 },
	{ SDL_SCANCODE_A, 3, 18, 1 }, { SDL_SCANCODE_S, 3, 19, 1 }, { SDL_SCANCODE_D, 3, 20, 1 },
	{ SDL_SCANCODE_F, 3, 21, 1 }, { SDL_SCANCODE_G, 3, 22, 1 }, { SDL_SCANCODE_H, 3, 23, 1 },
	{ SDL_SCANCODE_J, 3, 24, 1 }, { SDL_SCANCODE_K, 3, 25, 1 }, { SDL_SCANCODE_L, 3, 26, 1 },
	{ SDL_SCANCODE_APOSTROPHE, 3, 27, 1 }, { SDL_SCANCODE_SEMICOLON, 3, 30, 1 },
	{ SDL_SCANCODE_RETURN, 3, 32, 2 }, { SDL_SCANCODE_KP_ENTER, 3, 32, 2 },
	{ SDL_SCANCODE_Z, 4, 19, 1 }, { SDL_SCANCODE_X, 4, 20, 1 }, { SDL_SCANCODE_C, 4, 21, 1 },
	{ SDL_SCANCODE_V, 4, 22, 1 }, { SDL_SCANCODE_B, 4, 23, 1 }, { SDL_SCANCODE_N, 4, 24, 1 },
	{ SDL_SCANCODE_M, 4, 25, 1 }, { SDL_SCANCODE_COMMA, 4, 26, 1 }, { SDL_SCANCODE_PERIOD, 4, 27, 1 },
	{ SDL_SCANCODE_SLASH, 4, 29, 1 },
	{ SDL_SCANCODE_UP, 4, 30, 1 }, { SDL_SCANCODE_RIGHT, 4, 31, 1 }, { SDL_SCANCODE_DOWN, 4, 32, 1 },
	{ SDL_SCANCODE_LEFT, 4, 33, 1 },
	{ SDL_SCANCODE_LALT, 5, 17, 2 }, { SDL_SCANCODE_RALT, 5, 17, 2 }, { SDL_SCANCODE_TAB, 5, 19, 2 },
	{ SDL_SCANCODE_DELETE, 5, 21, 2 }, { SDL_SCANCODE_END, 5, 23, 2 },
	{ SDL_SCANCODE_LCTRL, 6, 17, 2 }, { SDL_SCANCODE_RCTRL, 6, 17, 2 }, { SDL_SCANCODE_CAPSLOCK, 6, 19, 2 },
	{ SDL_SCANCODE_HOME, 6, 21, 2 }, { SDL_SCANCODE_PAGEUP, 6, 23, 2 }, { SDL_SCANCODE_PAGEDOWN, 6, 25, 2 },
	{ SDL_SCANCODE_SPACE, 6, 32, 2 },
	{ SDL_SCANCODE_LSHIFT, 7, 17, 2 }, { SDL_SCANCODE_RSHIFT, 7, 17, 2 }, { SDL_SCANCODE_INSERT, 7, 19, 2 },
	{ SDL_SCANCODE_PAUSE, 7, 25, 2 },
};

static const prompt button_prompts[] = {
#ifdef __SWITCH__
	/* (a Switch's letters: B at the bottom, A at the right, Y at the left and X at the top, issue 68) */
	{ SDL_GAMEPAD_BUTTON_SOUTH, 0, 5, 1 }, { SDL_GAMEPAD_BUTTON_EAST, 0, 4, 1 },
	{ SDL_GAMEPAD_BUTTON_WEST, 0, 7, 1 }, { SDL_GAMEPAD_BUTTON_NORTH, 0, 6, 1 },
#else
	{ SDL_GAMEPAD_BUTTON_SOUTH, 0, 4, 1 }, { SDL_GAMEPAD_BUTTON_EAST, 0, 5, 1 },
	{ SDL_GAMEPAD_BUTTON_WEST, 0, 6, 1 }, { SDL_GAMEPAD_BUTTON_NORTH, 0, 7, 1 },
#endif
	{ SDL_GAMEPAD_BUTTON_DPAD_UP, 1, 1, 1 }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 1, 2, 1 },
	{ SDL_GAMEPAD_BUTTON_DPAD_DOWN, 1, 3, 1 }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, 1, 4, 1 },
	{ SDL_GAMEPAD_BUTTON_BACK, 18, 4, 1 }, { SDL_GAMEPAD_BUTTON_START, 18, 5, 1 },
	{ SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 18, 7, 1 }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 18, 8, 1 },
	{ CONTROL_LEFT_TRIGGER, 18, 9, 1 }, { CONTROL_RIGHT_TRIGGER, 18, 10, 1 },
	{ SDL_GAMEPAD_BUTTON_LEFT_STICK, 12, 16, 1 }, { SDL_GAMEPAD_BUTTON_RIGHT_STICK, 14, 16, 1 },
	{ CONTROL_LEFT_STICK_UP, 12, 9, 1 }, { CONTROL_LEFT_STICK_DOWN, 12, 11, 1 },
	{ CONTROL_RIGHT_STICK_UP, 14, 9, 1 }, { CONTROL_RIGHT_STICK_RIGHT, 14, 10, 1 },
	{ CONTROL_RIGHT_STICK_DOWN, 14, 11, 1 }, { CONTROL_RIGHT_STICK_LEFT, 14, 12, 1 },
	{ SDL_GAMEPAD_BUTTON_GUIDE, 18, 2, 1 }, { SDL_GAMEPAD_BUTTON_MISC1, 18, 6, 1 },
};

/* A DualShock's or a DualSense's own, where they differ: cross, circle, square and triangle (each its button and
   the tile with the rest of its symbol, as the sheet has them), L1, R1, L2 and R2 */
static const prompt playstation_prompts[] = {
	{ SDL_GAMEPAD_BUTTON_SOUTH, 16, 23, 1, 24 }, { SDL_GAMEPAD_BUTTON_EAST, 16, 19, 1, 20 },
	{ SDL_GAMEPAD_BUTTON_WEST, 16, 21, 1, 22 }, { SDL_GAMEPAD_BUTTON_NORTH, 16, 17, 1, 18 },
	{ SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 18, 19, 1 }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 18, 20, 1 },
	{ CONTROL_LEFT_TRIGGER, 18, 17, 1 }, { CONTROL_RIGHT_TRIGGER, 18, 18, 1 },
};

#define PROMPT_SIZE  16
#define PROMPT_CLEAR 0xFFFF00FFu    /* magenta: the sheet's see-through */

static SDL_Surface *prompt_sheet;    /* input_prompts.bmp beside the executable, as ARGB */
static uint32_t controls_picture[S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];
static uint32_t controls_alone[S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];    /* (CONTROLS's pictures, for the GPU) */

/* The ChevimanPorts splash after the SEGA presentation (console/splash.c), chevimanports.bmp beside the executable,
   read with SDL (an APK's assets, the Switch's romfs) */
static void load_splash(const char *base)
{
	char path[1024];
	SDL_Surface *loaded, *pixels;

	snprintf(path, sizeof(path), "%schevimanports.bmp", base);
	loaded = SDL_LoadBMP(path);
	if (!loaded)
	{
		SDL_Log("No %s: the splash is black", path);
		return;
	}
	pixels = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ARGB8888);
	SDL_DestroySurface(loaded);
	if (!pixels)
		return;
	console_set_splash((const uint32_t *)pixels->pixels, pixels->w, pixels->h, pixels->pitch / 4);
	SDL_DestroySurface(pixels);
}

static void load_prompts(const char *base)
{
	char path[1024];
	SDL_Surface *loaded;

	snprintf(path, sizeof(path), "%sinput_prompts.bmp", base);
	loaded = SDL_LoadBMP(path);
	if (!loaded)
		return;    /* (CONTROLS then shows the names alone) */
	prompt_sheet = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ARGB8888);
	SDL_DestroySurface(loaded);
}

static const prompt *find_prompt(const prompt *list, size_t count, int what)
{
	for (size_t i = 0; i < count; i++)
		if (list[i].what == what)
			return &list[i];
	return NULL;
}

/* One prompt into the picture 'into', its top left at (x, y): its tiles, and the one over them where it has one */
static void draw_prompt(uint32_t *into, const prompt *icon, int x, int y)
{
	const uint32_t *sheet = (const uint32_t *)prompt_sheet->pixels;
	const int pitch = prompt_sheet->pitch / 4;

	for (int layer = 0; layer < (icon->over ? 2 : 1); layer++)
	{
		const int from = layer == 0 ? icon->column : icon->over;

		for (int row = 0; row < PROMPT_SIZE; row++)
			for (int column = 0; column < PROMPT_SIZE * (layer == 0 ? icon->tiles : 1); column++)
			{
				const uint32_t color = sheet[(icon->row * PROMPT_SIZE + row) * pitch + from * PROMPT_SIZE + column];

				if ((color | 0xFF000000u) == PROMPT_CLEAR || y + row < 0 || y + row >= S32_VIDEO_HEIGHT
					|| x + column >= S32_VIDEO_MAX_WIDTH)
					continue;
				into[(y + row) * S32_VIDEO_MAX_WIDTH + x + column] = color | 0xFF000000u;
			}
	}
}

/* The player's game controller's buttons as its own: PlayStation's symbols for a DualShock or a DualSense (SDL's
   type of it), else the letters; with no controller, RecompLauncher's RECOMPLAUNCHER_PAD ("playstation" or
   "xbox", the player's) says which. A handheld's and the Switch's are its own buttons, the letters; a phone's, the
   controller's it has (ORUNNERS_TOUCH) */
static bool playstation_buttons(int player)
{
#if !defined(ORUNNERS_HANDHELD) || defined(ORUNNERS_TOUCH)
	const char *pad = SDL_getenv("RECOMPLAUNCHER_PAD");

	if (player >= 0 && player < PLAYERS && controllers[player])
	{
		const SDL_GamepadType type = SDL_GetGamepadType(controllers[player]);

		return type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
	}
	return pad && strcmp(pad, "playstation") == 0;
#else
	(void)player;
	return false;
#endif
}

/* Each of the shown player's controls' keys and buttons on its line, into the picture 'into' (all of them: one
   that works and is not seen was issue 56's) */
static void draw_controls(uint32_t *into)
{
	const control_binding *bindings = control_bindings[console_controls_player()];
	const bool playstation = playstation_buttons(console_controls_player());

	for (int control = 0; control < CONTROLS; control++)
	{
		const prompt *icon, *first = NULL;
		int shown = 0, x, y;

		if (!console_controls_place(control, &x, &y))
			continue;
		for (int key = 0; key < CONTROL_KEYS && shown < 2; key++)
		{
			icon = find_prompt(key_prompts, SDL_arraysize(key_prompts), bindings[control].keys[key]);
			if (!icon || (first && first->row == icon->row && first->column == icon->column))
				continue;    /* (no picture, or the first key's: Enter and the keypad's) */
			draw_prompt(into, icon, x + (shown++ ? CONSOLE_CONTROLS_SECOND_X : 0), y);
			first = first ? first : icon;
		}
		shown = 0;
		for (int button = 0; button < CONTROL_BUTTONS; button++)
		{
			const int what = bindings[control].buttons[button];

			icon = playstation ? find_prompt(playstation_prompts, SDL_arraysize(playstation_prompts), what) : NULL;
			if (icon || (icon = find_prompt(button_prompts, SDL_arraysize(button_prompts), what)) != NULL)
				draw_prompt(into, icon, x + CONSOLE_CONTROLS_BUTTON_X + shown++ * CONSOLE_CONTROLS_BUTTON_STEP, y);
		}
	}
}

/* The left screen's frame with the controls' keys and buttons over it */
static const uint32_t *with_controls(const uint32_t *pixels)
{
	memcpy(controls_picture, pixels, sizeof(controls_picture));
	draw_controls(controls_picture);
	return controls_picture;
}

/* The controls' keys and buttons alone, the rest transparent (0): what the GPU draws over its frame */
static const uint32_t *controls_only(void)
{
	memset(controls_alone, 0, sizeof(controls_alone));
	draw_controls(controls_alone);
	return controls_alone;
}
#endif

#ifdef ORUNNERS_HANDHELD
/* The sprite buffers where the frames go from the GPU to the CPU or back (watch_pace): the sprites of a frame are
   drawn before it, into one of two buffers, and each side has buffers of its own. The other side's are drawn as well
   (sprites_on_both) until both of its buffers hold what this one's do, each erased and drawn there since: the frame
   that changes sides is the same in every pixel */
static bool sprites_on_both;
static s32_mix_place sprites_place = S32_MIX_HERE;    /* (where the sprites sent now are drawn) */
static bool cpu_sprites_whole[2] = { true, true }, gpu_sprites_whole[2] = { true, true };

/* The board's sprites (s32_board.sprites_due): the buffer shown erased, and then the list drawn into it, the other
   one shown (s32_video_sprites) */
static void on_sprites_due(bool erase, bool draw)
{
	static int shown;

	if (erase)
	{
		cpu_sprites_whole[shown] = true;    /* (the video erases its own always) */
		gpu_sprites_whole[shown] = sprites_place != S32_MIX_HERE;
	}
	if (draw)
	{
		if (sprites_place == S32_MIX_ELSEWHERE)
			cpu_sprites_whole[shown] = false;
		else if (sprites_place == S32_MIX_HERE)
			gpu_sprites_whole[shown] = false;
		shown ^= 1;
	}
	s32_video_sprites(erase, draw);
}
#endif

/* Where the frame about to be drawn is mixed: on the GPU, but for the frames' hashes, which are the video's */
static void choose_mix_place(void)
{
	const bool here = !gpu_mixer || video_hashes;
	const s32_mix_place place = here ? S32_MIX_HERE : (gpu_check ? S32_MIX_BOTH : S32_MIX_ELSEWHERE);
	s32_mix_place sprites = gpu_sprites ? place : S32_MIX_HERE;

#ifdef ORUNNERS_HANDHELD
	if (sprites_on_both)
		sprites = S32_MIX_BOTH;
	sprites_place = sprites;
#endif
	s32_video_mix_place(place);
	s32_video_layers_elsewhere(gpu_layers);
	s32_video_sprites_place(sprites);
}

/* --gpu-check: the frame the GPU mixed into 'place', read back, against the video's */
static void check_gpu_frame(const SDL_Rect *place, int first, const s32_mixing *mixing)
{
	static uint32_t read[S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];
	int width = 0;
	const uint32_t *const video_frame = s32_video_frame(mixing->screen, &width);
	uint64_t differing = 0;

	if (!gl_mixer_read(renderer, texture, place, read, place->w))
	{
		fprintf(stderr, "gpu check: frame %" PRIu32 " not read back\n", mixing->frame);
		return;
	}
	for (int y = 0; y < place->h; y++)
		for (int x = 0; x < place->w; x++)
		{
			const uint32_t expected = video_frame[y * S32_VIDEO_MAX_WIDTH + first + x] & 0xFFFFFFu;
			const uint32_t got = read[y * place->w + x];

			if (got == expected)
				continue;
			if (differing == 0 && gpu_frames_differing < 40)
				fprintf(stderr, "gpu check: frame %" PRIu32 ", screen %d, the first at column %d row %d: %06X, the "
					"GPU's %06X\n", mixing->frame, mixing->screen, first + x, y, (unsigned)expected, (unsigned)got);
			differing++;
		}
	gpu_checked++;
	if (differing)
	{
		gpu_frames_differing++;
		gpu_pixels_differing += differing;
		if (gpu_frames_differing <= 40)
			fprintf(stderr, "gpu check: frame %" PRIu32 ", screen %d: %" PRIu64 " pixels differ\n", mixing->frame,
				mixing->screen, differing);
	}
}

/* A screen's frame mixed on the GPU into 'place' of the texture, the frame's column 'first' at its left */
static bool draw_on_gpu(const SDL_Rect *place, int first, const s32_mixing *mixing)
{
	if (!gl_mixer_draw(renderer, texture, place, first, mixing))
	{
		fprintf(stderr, "gl: a frame not mixed on the GPU: the CPU mixes them from the next on\n");
		gpu_mixer = false;
		return false;
	}
	if (gpu_check)
		check_gpu_frame(place, first, mixing);
	return true;
}

#ifdef ORUNNERS_CONSOLE
/* A screen's last frame as the window shows it, into 'pixels': the video's, or the GPU's read back from the
   texture (the columns the window shows; the others black) */
static void last_frame(int screen, uint32_t *pixels, int *width)
{
	memcpy(pixels, s32_video_frame(screen, width), S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT * sizeof(uint32_t));
	if (gpu_mixed[screen] && !gpu_check)
	{
		memset(pixels, 0, S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT * sizeof(uint32_t));
		gl_mixer_read(renderer, texture, &gpu_places[screen], pixels + gpu_firsts[screen], S32_VIDEO_MAX_WIDTH);
	}
}
#endif

#ifndef ORUNNERS_SDL2_LAYER
/* The window's renderer: SDL 3's GL one where the frames' mixing and SMOOTH's and CRT's shaders can be (gl_mixer.c,
   gl_present.c), OpenGL's on Windows (SDL's first is Direct3D 11's) and OpenGL ES 3's on the Switch, Android and
   ARM's Linux (SDL's GLES renderer asks for OpenGL ES 2 unless asked for more; where there is no OpenGL ES 3, as on
   a Raspberry Pi 3, SDL's first); elsewhere SDL's first that works, else its software one. SDL_RENDER_DRIVER,
   where it is set, chooses */
static SDL_Renderer *create_renderer(void)
{
#if defined(SDL_PLATFORM_WINDOWS)
	const char *preferred = "opengl";
#elif defined(__SWITCH__) || defined(__ANDROID__) || (defined(__linux__) && (defined(__aarch64__) || defined(__arm__)))
	const char *preferred = "opengles2";
#else
	const char *preferred = NULL;
#endif
	const char *const asked = SDL_GetHint(SDL_HINT_RENDER_DRIVER);
	SDL_Renderer *created = NULL;

	if (asked && *asked)
		preferred = strchr(asked, ',') ? NULL : asked;    /* (a list: SDL's own choosing) */
	if (preferred && strcmp(preferred, "opengles2") == 0)
	{
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
		created = SDL_CreateRenderer(window, preferred);
		if (!created)
			SDL_GL_ResetAttributes();
	}
	else if (preferred)
		created = SDL_CreateRenderer(window, preferred);
	if (!created)
		created = SDL_CreateRenderer(window, NULL);
	if (!created)
		created = SDL_CreateRenderer(window, SDL_SOFTWARE_RENDERER);
	return created;
}
#else
/* The window's renderer: SDL 2's OpenGL ES one, on the OpenGL ES 3 context the window was made for (the frames
   mixed on the GPU, gl_mixer.c), else on its OpenGL ES 2; else SDL's first that works, else its software one */
static SDL_Renderer *create_renderer(void)
{
	SDL_Renderer *created = SDL_CreateRenderer(window, "opengles2");

	if (!created)
	{
		SDL_GL_ResetAttributes();
		created = SDL_CreateRenderer(window, "opengles2");
	}
	if (!created)
		created = SDL_CreateRenderer(window, NULL);
	return created ? created : SDL_CreateRenderer(window, SDL_SOFTWARE_RENDERER);
}
#endif

/* What a screen shows, into the frame's hash (--frame-hashes): its colours row by row, the GPU's read back */
static void hash_shown(bool gpu, const SDL_Rect *place, const uint32_t *pixels)
{
	static uint32_t read[S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];

	if (gpu)
	{
		if (!gl_mixer_read(renderer, texture, place, read, S32_VIDEO_MAX_WIDTH))
			memset(read, 0, sizeof(read));
		pixels = read;
	}
	for (int y = 0; y < place->h; y++)
		for (int x = 0; x < place->w; x++)
		{
			const uint32_t colour = pixels[(size_t)y * S32_VIDEO_MAX_WIDTH + (size_t)x] & 0xffffff;

			for (int shift = 0; shift < 24; shift += 8)
				shown_hash = (shown_hash ^ ((colour >> shift) & 0xff)) * 0x100000001b3ull;
		}
}

/* The frames drawn into the window */
static void show_screens(void)
{
	SDL_Rect source = { 0, 0, 0, 0 };
	const int shown = screens_shown();
	const bool stacked = screens_stacked();

	shown_hash = 0xcbf29ce484222325ull;
	/* each screen into the texture: the left one at its top left, the right one beside it or under it; with
	   WIDE 16:9 a frame of 416 pixels loses 9 at each side (20:9's 496 are shown whole), one of 320 sits between
	   black bars. A frame the GPU mixes goes into its place there, and the CPU's pictures over a frame (OPTIONS >
	   CONTROLS's) are put over it read back */
	for (int screen = 0; screen < 2; screen++)
	{
		static uint32_t bars[S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];    /* (black) */
		int width = 0;
		const uint32_t *pixels = screen < shown ? s32_video_frame(screen, &width) : NULL;
		bool gpu = false;    /* (the frame mixed on the GPU, into the texture) */
		bool gpu_done = false;    /* (... already, and what goes over it drawn there) */
		const s32_mixing *const mixing = s32_video_mixing(screen);

		gpu_mixed[screen] = false;
		if (screen >= shown)
			continue;
		gpu = gpu_mixer && mixing->mixed && !mixing->black;
#ifdef ORUNNERS_CONSOLE
		if (pause_shown)
		{
			pixels = pause_pixels[screen];    /* (the pause's picture) */
			width = pause_widths[screen];
			gpu = false;
		}
#endif
#ifdef ORUNNERS_CONSOLE
		const int cell = screen_width();
#else
		const int cell = width;    /* (the arcade: the board's frame as it is, 320 or 416) */
#endif
		SDL_Rect place;
		int first = 0;

		place.x = stacked ? 0 : screen * cell;
		place.y = stacked ? screen * S32_VIDEO_HEIGHT : 0;
		place.w = cell;
		place.h = S32_VIDEO_HEIGHT;
		if (width > cell)
			first = (width - cell) / 2;    /* (the middle of a wider frame) */
		else if (width < cell)
		{
			SDL_UpdateTexture(texture, &place, bars, S32_VIDEO_MAX_WIDTH * (int)sizeof(uint32_t));
			place.x += (cell - width) / 2;
			place.w = width;
		}

#ifdef ORUNNERS_CONSOLE
		int ignored_x, ignored_y;

		if (screen == 0 && console_splash_shown())
		{
			console_draw_splash(controls_picture, width);    /* (the ChevimanPorts splash, over the black) */
			pixels = controls_picture;
			gpu = false;
		}
		else if (screen == 0 && prompt_sheet && console_controls_place(0, &ignored_x, &ignored_y))
		{
			static uint32_t read_back[S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];

			/* OPTIONS > CONTROLS: the keys' and buttons' pictures over the frame; over the GPU's, drawn there, with
			   nothing read back (issue 78: read back each frame, the page crawled on a Raspberry Pi 4); where the
			   GPU cannot, its frame read back and the pictures put over it here */
			if (gpu && draw_on_gpu(&place, first, mixing))
			{
				static bool said;

				if (gl_mixer_overlay(renderer, texture, &place, controls_only() + first, S32_VIDEO_MAX_WIDTH))
					gpu_done = true;
				else if (gl_mixer_read(renderer, texture, &place, read_back + first, S32_VIDEO_MAX_WIDTH))
					pixels = read_back;
				if (!said)
					fprintf(stderr, gpu_done ? "gl: CONTROLS's pictures drawn over the frame on the GPU\n"
						: "gl: CONTROLS's pictures put over the frame read back\n");
				said = true;
			}
			if (!gpu_done)
			{
				pixels = with_controls(pixels);
				gpu = false;
			}
		}
#endif
		if (gpu && !gpu_done)
			gpu = draw_on_gpu(&place, first, mixing);
		gpu_mixed[screen] = gpu;
		gpu_places[screen] = place;
		gpu_firsts[screen] = first;
		if (!gpu)
			SDL_UpdateTexture(texture, &place, pixels + first, S32_VIDEO_MAX_WIDTH * (int)sizeof(uint32_t));
		if (frame_hashes)
			hash_shown(gpu, &place, pixels + first);
		source.w = stacked ? cell : source.w + cell;
		source.h = stacked ? source.h + S32_VIDEO_HEIGHT : S32_VIDEO_HEIGHT;
	}
#ifdef ORUNNERS_TOUCH
	if (console_side_map_shown())
		upload_side_map();
#endif
	if (frame_hashes)
		fprintf(frame_hashes, "%" PRIu64 " %016" PRIx64 "\n", program_frames(), shown_hash);
	present(source);
}

#ifdef ORUNNERS_HANDHELD
static uint64_t pace_video, pace_showing;    /* a handheld's log: the frames' time drawing them, showing them */
#ifdef ORUNNERS_FRAMESKIP
static uint32_t frames_skipped;    /* the frames not drawn, behind the game's pace */
#endif
#endif

#ifdef ORUNNERS_PACE_TEST
/* watch_pace's check on a computer: SLOW_CPU, the milliseconds a frame the CPU mixes takes at least (SLOW_GPU,
   in gl_mixer.c, the times the GPU mixes each) */
static void test_cpu_load(uint64_t start)
{
	const char *const asked = SDL_getenv("SLOW_CPU");
	const uint64_t least = asked ? SDL_strtoul(asked, NULL, 10) * SDL_GetPerformanceFrequency() / 1000 : 0;

	while (!gpu_mixer && SDL_GetPerformanceCounter() - start < least)
		;
}
#endif

static void on_frame_shown(void)
{
	/* the video draws the screens the window shows alone (both where the frames' hashes are written, or the
	   right one is the route map beside the race) */
#ifdef ORUNNERS_TOUCH
	s32_video_show_screens(screens_shown() == 2 || video_hashes || console_side_map_shown() ? 3 : 1);
#else
	s32_video_show_screens(screens_shown() == 2 || video_hashes ? 3 : 1);
#endif
#ifdef ORUNNERS_HANDHELD
	const uint64_t start = SDL_GetPerformanceCounter();
	uint64_t drawn;
#ifdef ORUNNERS_FRAMESKIP
	/* a slower handheld (the R36S's RK3326): a frame already past its time is not drawn, so that the game and
	   its sound keep their 60 a second; never more than ORUNNERS_FRAMESKIP frames in a row */
	static int skipped_in_row;

	if (start > next_frame + SDL_GetPerformanceFrequency() / S32_FRAME_RATE && skipped_in_row < ORUNNERS_FRAMESKIP)
	{
		skipped_in_row++;
		frames_skipped++;
		return;
	}
	skipped_in_row = 0;
#endif

	choose_mix_place();
	s32_video_draw_frame();
#ifdef ORUNNERS_PACE_TEST
	test_cpu_load(start);
#endif
	drawn = SDL_GetPerformanceCounter();
	show_screens();
	pace_video += drawn - start;
	pace_showing += SDL_GetPerformanceCounter() - drawn;
#else
	choose_mix_place();
	s32_video_draw_frame();
	show_screens();
#endif
}

static void toggle_full_screen(void)
{
	const bool full = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0;

#ifdef __SWITCH__
	/* (the Switch's screen is its window, never full screen: devkitPro's SDL has its desktop's mode at 1920 x 1080
	   whatever the screen, and the picture would be made for that, its top left corner alone shown; a USB
	   keyboard's F11 or Alt+Enter leaves it as it is, as TMNT's and The Simpsons' ports found) */
	(void)full;
	return;
#endif
	SDL_SetWindowFullscreen(window, full);    /* (SDL 3's full screen is the desktop's mode, as SDL 2's FULLSCREEN_DESKTOP) */
#ifdef ORUNNERS_CONSOLE
	console_window_settings.full_screen = full;
	console_window_settings.changed = true;
#endif
}

static void toggle_smooth(void)
{
#ifdef ORUNNERS_CONSOLE
	console_window_settings.pixels = (console_window_settings.pixels + 1) % PIXELS_KINDS;
	console_window_settings.changed = true;
#else
	smooth = !smooth;
#endif
}

#ifdef ORUNNERS_CONSOLE
/* ---- the console's window settings (OPTIONS > VIDEO, VOLUME), kept in outrunners.ini ---- */

static char settings_path[1024];
static int window_width, window_height;    /* the picture the window was last sized for */

static const char *const pixel_names[PIXELS_KINDS] = { "sharp", "smooth", "bilinear", "crt", "crt_soft" };

static bool settings_unsaved;    /* OPTIONS changed them since the file was written */

static void save_window_settings(void)
{
	const console_window *settings = &console_window_settings;
	FILE *output;

	if (script || !settings_unsaved)
		return;
	settings_unsaved = false;
	output = fopen(settings_path, "w");
	if (!output)
		return;
	fprintf(output, "window_scale=%d\nfull_screen=%d\npixels=%s\ncrt_soft_scanlines=%d\ncrt_soft_mask=%d\n"
		"crt_soft_vignette=%d\nwide=%d\nvsync=%d\ntwo_players=%s\nvolume=%d\n"
		"music_volume=%d\neffects_volume=%d\nvoice_volume=%d\n"
		"name=%s\nfps=%d\ndead_zone=%d\nsensitivity=%d\nwheel_rotation=%d\nsteering_speed=%d\ncentring=%d\n"
		"vibration=%d\ntyre_slip=%d\nphone_vibration=%d\nboth_radios=%d\nall_songs=%d\nroom_code=%d\n",
		settings->window_scale, settings->full_screen, pixel_names[settings->pixels],
		(int)lround(crt_looks[1].scanline_dark * 100), (int)lround(crt_looks[1].mask * 100),
		(int)lround(crt_looks[1].vignette * 100), settings->wide, settings->vsync,
		settings->vertical ? "vertical" : "horizontal", settings->volume, settings->music_volume,
		settings->effects_volume, settings->voice_volume, settings->name, settings->fps,
		settings->dead_zone, settings->sensitivity, settings->wheel_rotation, settings->steering_speed,
		settings->centring, settings->vibration, settings->tyre_slip, settings->phone_vibration, settings->both_radios,
		settings->all_songs, settings->room_code);
	fclose(output);
}

/* A line of outrunners.ini as the game writes it, "wide=4", from one with spaces before it or around its '=',
   "wide = 4", as another program may write it (RecompLauncher's settings: recomplauncher.json) */
static void tidy_setting(char *line)
{
	const size_t lead = strspn(line, " \t");
	char *equals, *to, *from;

	memmove(line, line + lead, strlen(line + lead) + 1);
	if ((equals = strchr(line, '=')) == NULL)
		return;
	for (to = equals; to > line && (to[-1] == ' ' || to[-1] == '\t'); to--)
		;
	for (from = equals + 1; *from == ' ' || *from == '\t'; from++)
		;
	*to++ = '=';
	memmove(to, from, strlen(from) + 1);
}

static void load_window_settings(void)
{
	console_window *settings = &console_window_settings;
	char line[128], text[32];
	int number;
	FILE *input = fopen(settings_path, "r");

	if (!input)
		return;
	while (fgets(line, sizeof(line), input))
	{
		tidy_setting(line);
		if (sscanf(line, "window_scale=%d", &number) == 1 && number >= 1 && number <= 6)
			settings->window_scale = number;
		else if (sscanf(line, "full_screen=%d", &number) == 1)
			settings->full_screen = number != 0;
		else if (sscanf(line, "wide=%d", &number) == 1 && number >= 0 && number < WIDE_KINDS)
			settings->wide = number;    /* (0 off, 1 16:9, 2 20:9, 3 16:10, 4 AUTO, 5 21:9) */
		else if (sscanf(line, "vsync=%d", &number) == 1)
			settings->vsync = number != 0;
		else if (sscanf(line, "volume=%d", &number) == 1 && number >= 0 && number <= 10)
			settings->volume = number;
		else if (sscanf(line, "music_volume=%d", &number) == 1 && number >= 0 && number <= 10)
			settings->music_volume = number;
		else if (sscanf(line, "effects_volume=%d", &number) == 1 && number >= 0 && number <= 10)
			settings->effects_volume = number;
		else if (sscanf(line, "voice_volume=%d", &number) == 1 && number >= 0 && number <= 10)
			settings->voice_volume = number;
		else if (sscanf(line, "fps=%d", &number) == 1)
			settings->fps = number != 0;
		else if (sscanf(line, "both_radios=%d", &number) == 1)
			settings->both_radios = number != 0;
		else if (sscanf(line, "all_songs=%d", &number) == 1)
			settings->all_songs = number != 0;    /* (SOUND's MUSIC BUTTON: 1 ALL SONGS, 0 ARCADE) */
		else if (sscanf(line, "room_code=%d", &number) == 1)
			settings->room_code = number != 0;    /* (NETWORK's ROOM CODE, issue 33) */
		else if (sscanf(line, "dead_zone=%d", &number) == 1 && number >= 0 && number <= DEAD_ZONE_MOST)
			settings->dead_zone = number / DEAD_ZONE_STEP * DEAD_ZONE_STEP;
		else if (sscanf(line, "sensitivity=%d", &number) == 1 && number >= 1 && number <= STEERING_LEVELS)
			settings->sensitivity = number;
		else if (sscanf(line, "steering_speed=%d", &number) == 1 && number >= 1 && number <= STEERING_SPEED_INSTANT)
			settings->steering_speed = number;
		else if (sscanf(line, "centring=%d", &number) == 1 && number >= 0 && number <= 100)
			settings->centring = number / FORCE_STEP * FORCE_STEP;
		else if (sscanf(line, "phone_vibration=%d", &number) == 1)
			settings->phone_vibration = number != 0;
		else if (sscanf(line, "vibration=%d", &number) == 1 && number >= 0 && number <= 100)
			settings->vibration = number / FORCE_STEP * FORCE_STEP;
		else if (sscanf(line, "tyre_slip=%d", &number) == 1 && number >= 0 && number <= 100)
			settings->tyre_slip = number / FORCE_STEP * FORCE_STEP;
		else if (sscanf(line, "wheel_rotation=%d", &number) == 1)
		{
			for (int rotation = 0; rotation < WHEEL_ROTATIONS; rotation++)
				if (console_wheel_rotations[rotation] == number)
					settings->wheel_rotation = number;
		}
		else if (sscanf(line, "crt_soft_scanlines=%d", &number) == 1)
			crt_looks[1].scanline_dark = SDL_clamp(number, 0, 100) / 100.0;
		else if (sscanf(line, "crt_soft_mask=%d", &number) == 1)
			crt_looks[1].mask = SDL_clamp(number, 0, 100) / 100.0;
		else if (sscanf(line, "crt_soft_vignette=%d", &number) == 1)
			crt_looks[1].vignette = SDL_clamp(number, 0, 100) / 100.0;
		else if (sscanf(line, "pixels=%31s", text) == 1)
		{
			for (int kind = 0; kind < PIXELS_KINDS; kind++)
				if (strcmp(text, pixel_names[kind]) == 0)
					settings->pixels = kind;
		}
		else if (sscanf(line, "two_players=%31s", text) == 1)
			settings->vertical = strcmp(text, "vertical") == 0;
		else if (strncmp(line, "name=", 5) == 0 && line[5] != '\n' && line[5] != '\r' && line[5] != '\0')
		{
			/* (NETWORK > NAME: the font's letters, as many as it takes) */
			size_t length = strcspn(line + 5, "\r\n");

			snprintf(settings->name, sizeof(settings->name), "%.*s", (int)length, line + 5);
		}
	}
	fclose(input);
}

#ifdef ORUNNERS_HANDHELD
/* A game device's picture, fixed whatever outrunners.ini says, but for its pixels (OPTIONS > VIDEO has PIXELS alone
   there, console/menu.c: issue 87): the whole screen; WIDE where the screen is wide (ORUNNERS_SCREEN_WIDE: the Switch's 16:9;
   a phone's by its screen's shape, wide_for_screen, as the screen is now: a Fold's opened or closed), else the
   game's 4:3 picture as large as it fits (a handheld's 640 x 480); 2 PLAYERS side by side */
static void fix_window_settings(void)
{
	console_window_settings.full_screen = true;
#if defined(ORUNNERS_SCREEN_WIDE) && (defined(__ANDROID__) || defined(SDL_PLATFORM_IOS))
	{
		/* (the screen as the renderer has it, once there is one; before it, the display's mode) */
		const SDL_DisplayMode *mode;
		int width = 0, height = 0;

		if (renderer)
			SDL_GetCurrentRenderOutputSize(renderer, &width, &height);
		else if ((mode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay())) != NULL)
		{
			width = mode->w;
			height = mode->h;
		}
		console_window_settings.wide = width > 0 && height > 0 ? wide_for_screen(width, height) : WIDE_16_9;
	}
#elif defined(ORUNNERS_SCREEN_WIDE)
	console_window_settings.wide = WIDE_16_9;
#else
	console_window_settings.wide = WIDE_OFF;
#endif
	console_window_settings.vertical = false;
}
#endif

/* The window as the settings say: full screen or not, and out of it the picture times window_scale (the
   largest whole scale under it at which it fits the screen). A game device's window is its screen */
static void apply_window_settings(void)
{
	int width, height;

#ifdef ORUNNERS_HANDHELD
	fix_window_settings();
	picture_size(&width, &height);
#else
	const console_window *settings = &console_window_settings;
	const bool full = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;

	picture_size(&width, &height);
	if (full != settings->full_screen)
		SDL_SetWindowFullscreen(window, settings->full_screen);
#ifndef ORUNNERS_TOUCH_TEST    /* (the touch controls' check: the window is a phone's screen, the shape it is given) */
	if (!settings->full_screen && (width != window_width || height != window_height || settings->changed))
	{
		SDL_Rect usable;
		const SDL_DisplayID display = SDL_GetDisplayForWindow(window);
		int scale = settings->window_scale;

		if (SDL_GetDisplayUsableBounds(display ? display : SDL_GetPrimaryDisplay(), &usable))
			while (scale > 1 && (width * scale > usable.w - 64 || height * scale > usable.h - 64))
				scale--;
		SDL_SetWindowSize(window, width * scale, height * scale);
		SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
	}
#endif
#endif
	window_width = width;
	window_height = height;
	apply_vsync();    /* (VIDEO's VSYNC) */
}

/* The menus' actions: the arrows, Enter (START too), Escape or Backspace; each game controller's pad or
   left stick, A, B and Start. PAUSE_BIT, with them: what pauses a race and goes on from the pause (Escape,
   Enter, a game controller's Start; not B, the brake) */
#define PAUSE_BIT (1u << 31)

static uint32_t actions_held;
static bool actions_taken;    /* a key or button just bound on CONTROLS: it is no action this frame */

/* The menus' OK and back on a game controller: the button at the bottom and the one at the right, as an Xbox
   controller's A and B; on a Switch its own A, at the right, and B, at the bottom (issue 68) */
#ifdef __SWITCH__
#define MENU_ACCEPT_BUTTON SDL_GAMEPAD_BUTTON_EAST
#define MENU_BACK_BUTTON   SDL_GAMEPAD_BUTTON_SOUTH
#else
#define MENU_ACCEPT_BUTTON SDL_GAMEPAD_BUTTON_SOUTH
#define MENU_BACK_BUTTON   SDL_GAMEPAD_BUTTON_EAST
#endif

static uint32_t read_actions(const bool *keys)
{
	uint32_t held = 0;

	if (keys[SDL_SCANCODE_UP])
		held |= ACTION_BIT(ACTION_UP);
	if (keys[SDL_SCANCODE_DOWN])
		held |= ACTION_BIT(ACTION_DOWN);
	if (keys[SDL_SCANCODE_LEFT])
		held |= ACTION_BIT(ACTION_LEFT);
	if (keys[SDL_SCANCODE_RIGHT])
		held |= ACTION_BIT(ACTION_RIGHT);
	if (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER])
		held |= ACTION_BIT(ACTION_ACCEPT) | ACTION_BIT(ACTION_START);
	if (keys[SDL_SCANCODE_ESCAPE] || keys[SDL_SCANCODE_BACKSPACE])
		held |= ACTION_BIT(ACTION_BACK);
	if (keys[SDL_SCANCODE_ESCAPE] || keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER])
		held |= PAUSE_BIT;
#ifdef __ANDROID__
	if (keys[SDL_SCANCODE_AC_BACK])
		held |= ACTION_BIT(ACTION_BACK);    /* (Android's back: the menus' back, never the end of the game) */
#endif
#ifdef ORUNNERS_TOUCH
	{
		const uint32_t touched = touch_actions();

		held |= touched | ((touched & ACTION_BIT(ACTION_START)) ? PAUSE_BIT : 0);    /* (START pauses a race) */
	}
#endif
	for (int player = 0; player < PLAYERS; player++)
	{
		SDL_Gamepad *pad = controllers[player];
		int stick_x, stick_y;

		if (!pad)
			continue;
		stick_x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
		stick_y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
		if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP) || stick_y < -16000)
			held |= ACTION_BIT(ACTION_UP);
		if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) || stick_y > 16000)
			held |= ACTION_BIT(ACTION_DOWN);
		if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) || stick_x < -16000)
			held |= ACTION_BIT(ACTION_LEFT);
		if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || stick_x > 16000)
			held |= ACTION_BIT(ACTION_RIGHT);
		if (SDL_GetGamepadButton(pad, MENU_ACCEPT_BUTTON))
			held |= ACTION_BIT(ACTION_ACCEPT);
		if (SDL_GetGamepadButton(pad, MENU_BACK_BUTTON))
			held |= ACTION_BIT(ACTION_BACK);
		if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START))
			held |= ACTION_BIT(ACTION_START) | PAUSE_BIT;
#ifdef WHEEL_SETUP
		if (wheel_extras_is_wheel(SDL_GetJoystickGUID(SDL_GetGamepadJoystick(pad)))
			&& wheel_extras_button(WHEEL_EXTRA_START))
			held |= ACTION_BIT(ACTION_START) | PAUSE_BIT;    /* (its START on a device of its own) */
#endif
	}
	return held;
}

/* The button, trigger or stick's way pressed on game controller 'which' for the control CONTROLS waits for, when it is
   the shown player's. With no controller of the shown player's plugged in, another's leaves the control as it was, as
   Escape does: a Switch or a handheld has no keys, and PLAYER 2 with one controller would wait for ever (issue 72) */
static void bind_button(SDL_JoystickID which, SDL_GamepadButton button)
{
	const int player = console_controls_player();

	if (player >= PLAYERS)
		return;
	if (controllers[player] && SDL_GetJoystickID(SDL_GetGamepadJoystick(controllers[player])) == which)
		controls_bind_button(player, console_controls_waiting(), button);
	else if (controllers[player])
		return;
	console_controls_bound();
	actions_taken = true;
}
#endif

#ifdef WHEEL_SETUP
/* The player whose game controller the joystick 'id' is, or -1 */
static int controller_player(SDL_JoystickID id)
{
	for (int player = 0; player < PLAYERS; player++)
		if (controllers[player] && SDL_GetJoystickID(SDL_GetGamepadJoystick(controllers[player])) == id)
			return player;
	return -1;
}

/* SET UP WHEEL made the joystick 'id' a game controller: player 1's from now on, as INPUT TEST shows it next
   (the controller that was theirs the next free player's, closed where there is none) */
static void wheel_set_up(SDL_JoystickID id)
{
	const int player = controller_player(id);
	SDL_Gamepad *first = controllers[0];

	if (player == 0)
		return;
	if (player > 0)
	{
		controllers[0] = controllers[player];
		controllers[player] = first;
		return;
	}
	{
		SDL_Gamepad *wheel = SDL_OpenGamepad(id);    /* (SDL 3 opens a device by its id: none there, none opened) */
		int free_player = 1;

		if (!wheel)
			return;
		while (free_player < PLAYERS && controllers[free_player])
			free_player++;
		if (free_player < PLAYERS)
			controllers[free_player] = first;
		else if (first)
		{
			forces_release(first);
			SDL_CloseGamepad(first);
		}
		controllers[0] = wheel;
	}
}
#endif

/* ---- the controls ---- */

#ifndef ORUNNERS_HANDHELD
/* The mouse's pointer, hidden over the game once it has stood still for two seconds, from the start too; moving it
   shows it again (issue 60: a Raspberry Pi's, under Batocera, sat in the middle of the screen with no mouse to move
   it; TMNT's port does the same) */
#define POINTER_SHOWN_MS  2000u
static Uint64 pointer_moved;

static void pointer_event(const SDL_Event *event)
{
	if (event->type != SDL_EVENT_MOUSE_MOTION && event->type != SDL_EVENT_MOUSE_BUTTON_DOWN && event->type != SDL_EVENT_MOUSE_WHEEL)
		return;
	pointer_moved = SDL_GetTicks();
	if (!SDL_CursorVisible())
		SDL_ShowCursor();
}

static void pointer_frame(void)
{
	if (SDL_GetTicks() - pointer_moved >= POINTER_SHOWN_MS && SDL_CursorVisible())
		SDL_HideCursor();
}
#else
#define pointer_event(event)
#define pointer_frame()
#endif

static void read_events(void)
{
	SDL_Event event;

	pointer_frame();
	while (SDL_PollEvent(&event))
	{
		pointer_event(&event);
#ifdef ORUNNERS_TOUCH
		touch_event(&event);
#endif
		switch (event.type)
		{
			case SDL_EVENT_QUIT:
				program_stop();    /* (back to main, which saves: the game runs on a task's stack, which a
				                      longjmp to main's does not leave on Windows) */
				return;
#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS)
			case SDL_EVENT_WILL_ENTER_BACKGROUND:
				/* (Android or iOS may end the game there: what it keeps is written; a race waits, paused) */
				save_eeprom();
				save_backup_ram();
				save_window_settings();
				if (console_can_pause())
					pause_requested = true;
				break;
#endif
#ifdef ORUNNERS_HANDHELD_KEYS
			case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
				if (event.jbutton.button == HANDHELD_MENU_BUTTON)
				{
					program_stop();    /* (MENU leaves the game, as the firmware's other games) */
					return;
				}
				break;
#endif
			case SDL_EVENT_KEY_DOWN:
				if (event.key.repeat)
					break;
#ifdef WHEEL_SETUP
				if (console_wheel_setup_step() >= 0 && event.key.key == SDLK_ESCAPE)
				{
					/* SET UP WHEEL watches the devices: Escape leaves it, the layout as it was */
					console_wheel_setup_cancel();
					actions_taken = true;
					break;
				}
#endif
#ifdef ORUNNERS_CONSOLE
				if (console_controls_waiting() >= 0)
				{
					/* CONTROLS waits for a key: this one (Escape, or Android's back, leaves the control as it was) */
					if (event.key.key != SDLK_ESCAPE && event.key.scancode != SDL_SCANCODE_AC_BACK)
						controls_bind_key(console_controls_player(), console_controls_waiting(),
							event.key.scancode);
					console_controls_bound();
					actions_taken = true;
					break;
				}
#endif
#ifndef ORUNNERS_CONSOLE    /* (the console's Escape is the menus' back; its menu's EXIT quits) */
				if (event.key.key == SDLK_ESCAPE)
				{
					program_stop();
					return;
				}
#endif
#ifdef ORUNNERS_HANDHELD_KEYS
				if (event.key.key == SDLK_VOLUMEUP || event.key.key == SDLK_VOLUMEDOWN)
				{
					/* the volume keys turn OPTIONS' VOLUME, a step a press, kept when the game ends */
					const int volume = console_window_settings.volume + (event.key.key == SDLK_VOLUMEUP ? 1 : -1);

					console_window_settings.volume = volume < 0 ? 0 : (volume > 10 ? 10 : volume);
					console_window_settings.changed = true;    /* (kept) */
				}
#endif
				if (event.key.key == SDLK_F11
					|| (event.key.key == SDLK_RETURN && (event.key.mod & SDL_KMOD_ALT)))
					toggle_full_screen();
				if (event.key.key == SDLK_F3)
					toggle_smooth();
				break;
#if defined(ORUNNERS_CONSOLE) && defined(ORUNNERS_TOUCH)
			case SDL_EVENT_FINGER_DOWN:
				/* ... or a finger, which leaves the control as it was: a phone may have neither key nor button */
				if (console_controls_waiting() >= 0)
				{
					console_controls_bound();
					actions_taken = true;
				}
				break;
#endif
#ifdef ORUNNERS_CONSOLE
			case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
				/* ... or a button of the game controller plugged in for that player */
				if (console_controls_waiting() >= 0)
					bind_button(event.gbutton.which, (SDL_GamepadButton)event.gbutton.button);
				break;
			case SDL_EVENT_GAMEPAD_AXIS_MOTION:
				/* ... or one of its triggers, or a stick's way, pressed halfway */
				if (console_controls_waiting() >= 0)
				{
					const SDL_GamepadButton moved = controls_axis_button(
						(SDL_GamepadAxis)event.gaxis.axis, event.gaxis.value);

					if (moved != SDL_GAMEPAD_BUTTON_INVALID)
						bind_button(event.gaxis.which, moved);
				}
				break;
#endif
			case SDL_EVENT_GAMEPAD_ADDED:
#ifdef WHEEL_SETUP
				if (controller_player(event.gdevice.which) >= 0)
					break;    /* (a wheel SET UP WHEEL opened already) */
				if (wheel_extras_is_part(SDL_GetJoystickGUIDForID(event.gdevice.which)))
					break;    /* (the set up wheel's pedals or shifter: its player's, no player's game controller) */
#endif
				for (int player = 0; player < PLAYERS; player++)
					if (!controllers[player])
					{
						controllers[player] = SDL_OpenGamepad(event.gdevice.which);
#ifdef WHEEL_SETUP
						if (player > 0 && controllers[player]
							&& wheel_extras_is_wheel(SDL_GetJoystickGUIDForID(event.gdevice.which)))
						{
							/* (the wheel set up with its pedals or shifter apart: player 1's, as SET UP WHEEL
							   made it, whatever device came first; its forces with it) */
							SDL_Gamepad *first = controllers[0];

							controllers[0] = controllers[player];
							controllers[player] = first;
						}
#endif
						break;
					}
				break;
#ifdef WHEEL_SETUP
			case SDL_EVENT_JOYSTICK_ADDED:
				wheel_setup_device_added(event.jdevice.which);
				wheel_extras_device_added(event.jdevice.which);
				break;
			case SDL_EVENT_JOYSTICK_REMOVED:
				wheel_setup_device_removed(event.jdevice.which);
				wheel_extras_device_removed(event.jdevice.which);
				break;
#endif
			case SDL_EVENT_GAMEPAD_REMOVED:
				for (int player = 0; player < PLAYERS; player++)
					if (controllers[player]
						&& SDL_GetJoystickID(SDL_GetGamepadJoystick(controllers[player])) == event.gdevice.which)
					{
						forces_release(controllers[player]);
						SDL_CloseGamepad(controllers[player]);
						controllers[player] = NULL;
					}
				break;
			default:
				break;
		}
	}
}

static int clamp(int value, int low, int high)
{
	return value < low ? low : (value > high ? high : value);
}

/* the keyboard's wheel: turned while a key holds it, back to the centre when let go; the console's at
   OPTIONS > STEERING's SPEED (STEERING_NORMAL: WHEEL_TURN and WHEEL_RETURN), or with its INSTANT all the way
   at once and at the centre at once (issue 45) */
static int steer(int position, bool left, bool right)
{
#ifdef ORUNNERS_CONSOLE
	const int turn = WHEEL_TURN + console_window_settings.steering_speed - STEERING_NORMAL;
#else
	const int turn = WHEEL_TURN;
#endif
	const int back = WHEEL_RETURN * turn / WHEEL_TURN;

#ifdef ORUNNERS_CONSOLE
	if (console_window_settings.steering_speed == STEERING_SPEED_INSTANT)
		return left == right ? WHEEL_CENTRE : (right ? WHEEL_RIGHT : WHEEL_LEFT);
#endif
	if (left != right)
		return clamp(position + (right ? turn : -turn), WHEEL_LEFT, WHEEL_RIGHT);
	if (position < WHEEL_CENTRE)
		return position + back > WHEEL_CENTRE ? WHEEL_CENTRE : position + back;
	return position - back < WHEEL_CENTRE ? WHEEL_CENTRE : position - back;
}

/* A stick's travel as the wheel's, past its dead zone (false inside it). The console's from the dead zone's
   edge out, as OPTIONS > STEERING's DEAD ZONE and SENSITIVITY have it: under STEERING_NORMAL softer about the
   centre, over it sharper (issue 1: twitchy on some controllers); a racing wheel's all the way at the game's
   rotation of its own, WHEEL ROTATION's (issue 16), its dead zone in that part */
static bool stick_wheel(int stick, int *position)
{
	const int travel = stick < 0 ? -stick : stick;
#ifdef ORUNNERS_CONSOLE
	static const double curves[STEERING_LEVELS] = { 2.2, 1.9, 1.6, 1.3, 1.0, 0.85, 0.72, 0.6, 0.5 };
#ifdef ORUNNERS_HANDHELD
	const double reach = 32767.0;    /* (a device's: no WHEEL ROTATION, its sticks' travel the game's wheel's) */
#else
	const double reach = 32767.0 * WHEEL_ROTATION_GAME / console_window_settings.wheel_rotation;
#endif
	const int dead = (int)(console_window_settings.dead_zone * reach / 100);
	double out;

	if (travel <= dead || travel == 0)
		return false;
	out = SDL_min(1.0, pow((travel - dead) / (reach - dead), curves[console_window_settings.sensitivity - 1]));
	*position = WHEEL_CENTRE + (int)lround((stick < 0 ? -out : out) * (WHEEL_RIGHT - WHEEL_CENTRE));
	return true;
#else
	if (travel <= STICK_DEAD_ZONE)
		return false;
	*position = clamp(WHEEL_CENTRE + stick * (WHEEL_RIGHT - WHEEL_CENTRE) / 32767, WHEEL_LEFT, WHEEL_RIGHT);
	return true;
#endif
}

static int press(int position, bool held)
{
	return clamp(position + (held ? PEDAL_PRESS : -PEDAL_LIFT), 0, 0xff);
}

/* a trigger's travel (of 32767) as a pedal's */
static int trigger_pedal(int travel)
{
	return travel * 0xff / 32767;
}

/* the state of every control once a frame, where the board reads them (VBLANK) */
#ifdef ORUNNERS_CONSOLE
/* True while one of the player's keys or controller's buttons for 'control' is held, or a finger on the
   player's touch controls (Android's); the pedals' triggers press them as far as they go (trigger_pedal) */
static bool holds_buttons(int player, SDL_Gamepad *pad, int control)
{
#ifdef ORUNNERS_TOUCH
	if (player < TOUCH_PLAYERS && touch_holds(player, control))
		return true;
#endif
	return controls_holds(player, pad, control);
}

/* ... or one of the control's triggers or sticks' ways pressed at all */
static bool holds(int player, SDL_Gamepad *pad, int control)
{
	return holds_buttons(player, pad, control) || controls_axis_travel(player, pad, control) > AXIS_PRESSED;
}
#endif

#ifdef ORUNNERS_CONSOLE
/* --actions (with --script): the console's menu actions, a line each, as orunners_console_headless takes them: the
   frame, then up, down, left, right, accept, back or start ('#' starts a comment) */
#define MAX_SCRIPTED_ACTIONS 4096

static struct
{
	uint64_t frame;
	uint32_t action;
} scripted_actions[MAX_SCRIPTED_ACTIONS];
static size_t scripted_action_count;

static bool load_scripted_actions(const char *path)
{
	static const char *const names[ACTIONS] = { "up", "down", "left", "right", "accept", "back", "start" };
	char line[256], name[32];
	unsigned long long frame;
	FILE *input = fopen(path, "r");

	if (!input)
		return false;
	while (fgets(line, sizeof(line), input) && scripted_action_count < MAX_SCRIPTED_ACTIONS)
	{
		int action;

		if (line[0] == '#' || sscanf(line, "%llu %31s", &frame, name) != 2)
			continue;
		for (action = 0; action < ACTIONS && strcmp(name, names[action]) != 0; action++)
			;
		if (action == ACTIONS)
		{
			fclose(input);
			return false;
		}
		scripted_actions[scripted_action_count].frame = frame;
		scripted_actions[scripted_action_count].action = ACTION_BIT(action);
		scripted_action_count++;
	}
	fclose(input);
	return true;
}
#endif

static void on_controls_update(void)
{
	const bool *keys;
	s32_inputs *input = &s32_board.input;
	bool shift_up[PLAYERS] = { false }, shift_down[PLAYERS] = { false };
	bool music[PLAYERS] = { false }, previous[PLAYERS] = { false }, next[PLAYERS] = { false };
	bool coin[PLAYERS] = { false }, start[PLAYERS] = { false };
	int wheels[PLAYERS], gases[PLAYERS], brakes[PLAYERS];

	read_events();
#ifdef ORUNNERS_CONSOLE
	{
		/* OPTIONS > SOUND's MUSIC, EFFECTS and VOICE as they are now (issue 57) */
		int32_t gains[SOUND_CATEGORIES];

		console_sound_gains(gains);
		sound_set_gains(gains);
	}
#endif
	if (script)
	{
		s32_script_apply(script, s32_board.frame);
#ifdef ORUNNERS_CONSOLE
		for (size_t index = 0; index < scripted_action_count; index++)
			if (scripted_actions[index].frame == s32_board.frame)
				console_actions(scripted_actions[index].action);
#endif
		return;
	}
#ifdef WHEEL_SETUP
	{
		/* SET UP WHEEL: the devices watched for the control it waits for; the wheel set up, player 1's */
		const SDL_JoystickID set_up = wheel_setup_frame();

		if (set_up != 0)    /* (SDL 3's no joystick is 0) */
			wheel_set_up(set_up);
	}
#endif
	keys = SDL_GetKeyboardState(NULL);
#ifdef ORUNNERS_CONSOLE
	{
		/* the menus' actions newly pressed; EXIT; the settings OPTIONS changed */
		const uint32_t held = read_actions(keys);

		console_set_sides();    /* (before VBLANK's sprites and the frame) */

		if (console_can_pause() && (held & ~actions_held & PAUSE_BIT))
			pause_requested = true;    /* (run_pause, once the frame is done) */
		else if (!actions_taken)
			console_actions(held & ~actions_held & ~PAUSE_BIT);
		actions_taken = false;
		actions_held = held;
		if (console_controls_defaults())
			controls_defaults(console_controls_player());
		if (console_quit_requested())
		{
			program_stop();
			return;
		}
		if (console_window_settings.changed)
		{
			apply_window_settings();
			settings_unsaved = true;    /* (written as the game is left: a write to the disk can hold a frame) */
			console_window_settings.changed = false;
		}
		else
		{
			int width, height;

			picture_size(&width, &height);
			if (width != window_width || height != window_height)
				apply_window_settings();    /* (2 PLAYERS: the window takes both screens, and back) */
		}
	}
#endif
#ifdef ORUNNERS_CONSOLE
	/* each seat's keys and game controller buttons, as OPTIONS > CONTROLS binds them (controls.c); player 1's
	   fingers on the touch controls too */
	for (int player = 0; player < PLAYERS; player++)
	{
		SDL_Gamepad *pad = controllers[player];

		wheel[player] = steer(wheel[player], holds(player, pad, CONTROL_STEER_LEFT),
			holds(player, pad, CONTROL_STEER_RIGHT));
		gas[player] = press(gas[player], holds_buttons(player, pad, CONTROL_GAS));
		brake[player] = press(brake[player], holds_buttons(player, pad, CONTROL_BRAKE));
		shift_up[player] = holds(player, pad, CONTROL_SHIFT_UP);
		shift_down[player] = holds(player, pad, CONTROL_SHIFT_DOWN);
		music[player] = holds(player, pad, CONTROL_MUSIC);
		previous[player] = holds(player, pad, CONTROL_SONG_BACK);
		next[player] = holds(player, pad, CONTROL_SONG_NEXT);
		start[player] = holds(player, pad, CONTROL_START);
	}
#else
	wheel[0] = steer(wheel[0], keys[SDL_SCANCODE_LEFT], keys[SDL_SCANCODE_RIGHT]);
	gas[0] = press(gas[0], keys[SDL_SCANCODE_UP]);
	brake[0] = press(brake[0], keys[SDL_SCANCODE_DOWN]);
	shift_up[0] = keys[SDL_SCANCODE_Q] != 0;
	shift_down[0] = keys[SDL_SCANCODE_A] != 0;
	music[0] = keys[SDL_SCANCODE_SPACE] != 0;
	previous[0] = keys[SDL_SCANCODE_LEFTBRACKET] != 0;
	next[0] = keys[SDL_SCANCODE_RIGHTBRACKET] != 0;
#endif
	for (int player = 0; player < PLAYERS; player++)
	{
		SDL_Gamepad *pad = controllers[player];

#ifndef ORUNNERS_CONSOLE
		coin[player] = keys[SDL_SCANCODE_5 + player] != 0;
		start[player] = keys[SDL_SCANCODE_1 + player] != 0;
#endif
		wheels[player] = wheel[player];
		gases[player] = gas[player];
		brakes[player] = brake[player];
#ifdef ORUNNERS_TOUCH
		if (player < TOUCH_PLAYERS && touch_wheel(player) != 0)    /* (the touch wheel, as far as it turns) */
			wheels[player] = clamp(WHEEL_CENTRE + touch_wheel(player) * (WHEEL_RIGHT - WHEEL_CENTRE) / TOUCH_WHEEL_FULL,
				WHEEL_LEFT, WHEEL_RIGHT);
#endif
		if (!pad)
			continue;
		/* the controller's stick and triggers, where they are moved, over the keyboard's (the console's
		   triggers, the pedals' that CONTROLS gives them) */
		{
			const int stick = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
#ifdef ORUNNERS_CONSOLE
			const int pad_gas = trigger_pedal(controls_axis_travel(player, pad, CONTROL_GAS));
			const int pad_brake = trigger_pedal(controls_axis_travel(player, pad, CONTROL_BRAKE));
#else
			const int pad_gas = trigger_pedal(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
			const int pad_brake = trigger_pedal(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
#endif

			stick_wheel(stick, &wheels[player]);
			if (pad_gas > gases[player])
				gases[player] = pad_gas;
			if (pad_brake > brakes[player])
				brakes[player] = pad_brake;
		}
#ifdef WHEEL_SETUP
		if (wheel_extras_is_wheel(SDL_GetJoystickGUID(SDL_GetGamepadJoystick(pad))))
		{
			/* the set up wheel's pedals and shifter on devices of their own (wheel_extras.c), as its own
			   triggers and buttons would be */
			const int extra_gas = trigger_pedal(wheel_extras_pedal(WHEEL_EXTRA_GAS));
			const int extra_brake = trigger_pedal(wheel_extras_pedal(WHEEL_EXTRA_BRAKE));

			if (extra_gas > gases[player])
				gases[player] = extra_gas;
			if (extra_brake > brakes[player])
				brakes[player] = extra_brake;
			shift_up[player] |= wheel_extras_button(WHEEL_EXTRA_SHIFT_UP);
			shift_down[player] |= wheel_extras_button(WHEEL_EXTRA_SHIFT_DOWN);
			start[player] |= wheel_extras_button(WHEEL_EXTRA_START);
		}
#endif
#ifndef ORUNNERS_CONSOLE    /* (the console's buttons are its bindings') */
		shift_up[player] |= SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) != 0;
		shift_down[player] |= SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) != 0;
		music[player] |= SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_NORTH) != 0;
		previous[player] |= SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) != 0;
		next[player] |= SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) != 0;
		start[player] |= SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START) != 0;
		coin[player] |= SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK) != 0;
#endif
	}

#ifdef ORUNNERS_CONSOLE
	/* the console: no coins, no operator's switches; a seat whose screen is not shown is let alone */
	for (int player = 0; player < PLAYERS; player++)
	{
		coin[player] = false;
		if (player >= screens_shown())
		{
			shift_up[player] = shift_down[player] = music[player] = previous[player] = next[player] = false;
			start[player] = start[player] && player == 1 && console_right_seat_joins();    /* (CLASSIC's challenger) */
			wheels[player] = WHEEL_CENTRE;
			gases[player] = brakes[player] = 0;
		}
		if (console_can_pause())
			start[player] = false;    /* (in a race START pauses) */
		console_radio_buttons(player, &music[player], &previous[player], &next[player]);    /* (MUSIC round it all) */
	}
#endif
	/* each player's 315-5296 (chip 0 player 1, chip 1 player 2); its ports are active low: a cleared bit
	   is a pressed button */
	for (int player = 0; player < PLAYERS; player++)
	{
		input->port_a[player] = (uint8_t)(0xff & ~(shift_up[player] ? 0x01 : 0) & ~(shift_down[player] ? 0x02 : 0));
		input->port_b[player] = (uint8_t)(0xff & ~(music[player] ? 0x01 : 0) & ~(previous[player] ? 0x02 : 0)
			& ~(next[player] ? 0x04 : 0));
		input->port_e[player] = (uint8_t)(0xff & ~(coin[player] ? 0x04 : 0) & ~(start[player] ? 0x10 : 0));
	}
#ifndef ORUNNERS_CONSOLE
	if (keys[SDL_SCANCODE_9])
		input->port_e[0] &= (uint8_t)~0x01;
	if (keys[SDL_SCANCODE_F2])
		input->port_e[0] &= (uint8_t)~0x02;
#endif
	input->analog[0] = (uint8_t)wheels[0];
	input->analog[1] = (uint8_t)gases[0];
	input->analog[2] = (uint8_t)brakes[0];
	input->analog[3] = (uint8_t)wheels[1];
	input->analog[6] = (uint8_t)gases[1];
	input->analog[7] = (uint8_t)brakes[1];
}

/* ---- the frame ---- */

#ifdef ORUNNERS_CONSOLE
/* The pause's picture: the frame it stopped at in grey, the words of the sprite list 'list' ('size' bytes:
   PAUSE and its lines, or the network's WAIT) in colour over it in the game's letters. The frame is drawn
   again as the board stands, then with the words' sprites over it (s32_video_overlay_sprites): the pixels that
   change are the words' */
static void make_words_picture(const uint32_t frozen[2][S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT], const uint8_t *list,
	size_t size)
{
	static uint32_t plain[2][S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];
	int width;

	s32_video_mix_place(S32_MIX_HERE);    /* (the words found by the video's frames; the next frame's chosen again) */
	s32_video_draw_frame();
	for (int screen = 0; screen < 2; screen++)
		memcpy(plain[screen], s32_video_frame(screen, &width), sizeof(plain[screen]));
	s32_video_overlay_sprites(list, size);
	s32_video_draw_frame();
	for (int screen = 0; screen < 2; screen++)
	{
		const uint32_t *with_words = s32_video_frame(screen, &width);

		for (size_t index = 0; index < S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT; index++)
		{
			const uint32_t colour = frozen[screen][index];
			const uint32_t level = ((((colour >> 16) & 0xFF) * 77 + ((colour >> 8) & 0xFF) * 150 + (colour & 0xFF) * 29)
				>> 8) * 3 / 5;

			pause_pixels[screen][index] = with_words[index] != plain[screen][index] ? with_words[index]
				: 0xFF000000u | (level << 16) | (level << 8) | level;
		}
	}
	s32_video_overlay_end();
}

static void make_pause_picture(const uint32_t frozen[2][S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT], int choice)
{
	static uint8_t list[0x1000];

	make_words_picture(frozen, list, console_pause_sprites(list, sizeof(list), choice));
}

static void wait_for_frame(void);

/* A network race waiting for a device unheard (console_network_waiting): the game held, its sound too, the
   picture in grey under WAIT, the network's frames running until it goes on, at the game's pace (which the
   network counts its time in) */
static void run_network_wait(void)
{
	static uint32_t frozen[2][S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];
	static uint8_t list[0x400];

	forces_hold();
	if (audio)
		SDL_PauseAudioStreamDevice(audio);
	for (int screen = 0; screen < 2; screen++)
		last_frame(screen, frozen[screen], &pause_widths[screen]);
	make_words_picture(frozen, list, console_network_wait_sprites(list, sizeof(list)));
	pause_shown = true;
	while (console_network_waiting())
	{
		read_events();    /* (closing the window ends the game there: program_stop) */
		show_screens();
		wait_for_frame();    /* (60 a second, as the game's frames) */
		console_network_frame();
	}
	pause_shown = false;
	if (audio)
		SDL_ResumeAudioStreamDevice(audio);
	next_frame = SDL_GetPerformanceCounter();
}

/* The game stopped, its sound too, the picture in grey under PAUSE: Escape, Enter or a game controller's
   Start goes on, as CONTINUE does; RESTART starts the same game again (console_restart_game), QUIT GAME ends
   the games being played (console_quit_game) */
static void run_pause(void)
{
	static uint32_t frozen[2][S32_VIDEO_MAX_WIDTH * S32_VIDEO_HEIGHT];
	uint32_t held = actions_held;
	int choice = CONSOLE_PAUSE_CONTINUE;

	pause_requested = false;
	forces_hold();
	if (audio)
		SDL_PauseAudioStreamDevice(audio);
	for (int screen = 0; screen < 2; screen++)
		last_frame(screen, frozen[screen], &pause_widths[screen]);
	make_pause_picture(frozen, choice);
	pause_shown = true;
	show_screens();
	for (;;)
	{
		uint32_t now, pressed;

		read_events();    /* (closing the window ends the game there: program_stop) */
		now = read_actions(SDL_GetKeyboardState(NULL));
		pressed = now & ~held;
		held = now;
		if (pressed & (ACTION_BIT(ACTION_UP) | ACTION_BIT(ACTION_DOWN)))
		{
			/* the next line up or down, round; RESTART where it is offered */
			const int step = (pressed & ACTION_BIT(ACTION_UP)) ? CONSOLE_PAUSE_ITEMS - 1 : 1;

			do
				choice = (choice + step) % CONSOLE_PAUSE_ITEMS;
			while (choice == CONSOLE_PAUSE_RESTART && !console_can_restart());
			make_pause_picture(frozen, choice);
		}
		if (pressed & ACTION_BIT(ACTION_ACCEPT))
		{
			if (choice == CONSOLE_PAUSE_RESTART)
				console_restart_game();
			else if (choice == CONSOLE_PAUSE_QUIT)
				console_quit_game();
			break;
		}
		if (pressed & (PAUSE_BIT | ACTION_BIT(ACTION_BACK)))
			break;
		show_screens();    /* (the line chosen, a window resized or put full screen meanwhile) */
		wait_for_frame();    /* (60 a second, as the game's frames) */
		console_network_frame();    /* (a network race goes on: this device is still heard) */
	}
	pause_shown = false;
	actions_held = held;    /* (the key let go in the race is no action) */
	if (audio)
		SDL_ResumeAudioStreamDevice(audio);
	next_frame = SDL_GetPerformanceCounter();
}
#endif

static void wait_for_frame(void)
{
	const uint64_t frequency = SDL_GetPerformanceFrequency();
	uint64_t now = SDL_GetPerformanceCounter();

	/* the screen paces the frames, and this one was left out for one that missed its refresh (frame_behind): the
	   next at once, for the refresh this one would have had */
	if (screen_paced && refresh_not_waited)
	{
		refresh_not_waited = false;
		return;
	}
	/* the screen paces the frames (apply_vsync): its refresh held this one at SDL_RenderPresent. Not when the
	   frame came in less than half its time (the swap chain filling up, a window the system does not show): the
	   clock waits for it then */
	if (screen_paced && now - next_frame >= frequency / (S32_FRAME_RATE * 2))
	{
		/* a frame that missed its refresh waits for the next one, half the pace: the time it took is owed to the
		   game (frame_behind; not a stop of a quarter of a second, a window moved), and a machine that misses them
		   (8 of the last 120 frames) gets the clock's pace back, its late frames left out */
		static uint32_t frames, late;
		const uint64_t taken = now - next_frame;

		late += taken > frequency * 3 / (S32_FRAME_RATE * 2) ? 1u : 0u;
		if (taken > frequency / 4)
			refreshes_owed = 0;
		else if (taken > frequency * 5 / (S32_FRAME_RATE * 4))
			refreshes_owed += (int64_t)(taken - frequency / S32_FRAME_RATE);
		if (++frames == 120)
			frames = late = 0;
		else if (late == 8)
		{
			screen_paced = 0;
			refreshes_owed = 0;
#ifndef ORUNNERS_HANDHELD
			if (audio)
				SDL_SetAudioStreamFrequencyRatio(audio, 1.0f);    /* (sound_follows_screen's back to the clock) */
#endif
			fprintf(stderr, "vsync: frames late for the screen's refresh, the frames at the clock's pace\n");
		}
		next_frame = now;
		return;
	}
	next_frame += frequency / S32_FRAME_RATE;
	if (now > next_frame + frequency / 4)
		next_frame = now;    /* far behind (the window was moved, the machine was busy): start over */
	while ((now = SDL_GetPerformanceCounter()) < next_frame)
	{
		const uint64_t left = (next_frame - now) * 1000 / frequency;
		if (left > 2)
			SDL_Delay((Uint32)(left - 1));
	}
}

#ifdef ORUNNERS_HANDHELD
/* ---- a handheld's log (stderr: the launcher's outrunners.log): what SDL found, the frames' pace ---- */

/* Handhelds' own buttons as SDL's game controller has them, where SDL does not know them: Anbernic's H700
   consoles show theirs as a joystick, "ANBERNIC-keys", numbered as Anbernic's SDL 2.0.12 numbers them (as
   SegaSonic's port found them on the RG40XX H: the d-pad a hat, the sticks four axes, MENU button 8) */
static const char *const device_mappings[] = {
	"19000000010000000100000000010000,ANBERNIC-keys,a:b0,b:b1,x:b3,y:b2,leftshoulder:b4,rightshoulder:b10,"
	"lefttrigger:b5,righttrigger:b11,back:b6,start:b7,guide:b8,dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,"
	"leftx:a0,lefty:a1,rightx:a2,righty:a3,leftstick:b9,rightstick:b12,platform:Linux,",
};

/* The mappings as a hint before SDL starts: the game controllers it finds then are opened as such */
static void add_device_mappings(void)
{
	static char mappings[2048];

	mappings[0] = '\0';
	for (size_t mapping = 0; mapping < SDL_arraysize(device_mappings); mapping++)
	{
		SDL_strlcat(mappings, device_mappings[mapping], sizeof(mappings));
		SDL_strlcat(mappings, "\n", sizeof(mappings));
	}
	SDL_SetHint(SDL_HINT_GAMECONTROLLERCONFIG, mappings);
}

/* The log on the card as it is written: a handheld is often left with its reset button */
static void log_written(void)
{
	fflush(stderr);
#if !defined(_WIN32) && !defined(__SWITCH__)
	fsync(fileno(stderr));
#endif
}

static void log_device(void)
{
	const int linked = SDL_GetVersion();
	const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
	int count = 0;
	SDL_JoystickID *joysticks = SDL_GetJoysticks(&count);

	fprintf(stderr, "SDL %d.%d.%d, video %s, audio %s\n", SDL_VERSIONNUM_MAJOR(linked), SDL_VERSIONNUM_MINOR(linked),
		SDL_VERSIONNUM_MICRO(linked), SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "none",
		SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none");
	if (mode)
		fprintf(stderr, "screen %dx%d at %.2f Hz\n", mode->w, mode->h, mode->refresh_rate);
	for (int joystick = 0; joystick < count; joystick++)
	{
		const char *name = SDL_GetJoystickNameForID(joysticks[joystick]);

		fprintf(stderr, "controller %d: %s%s\n", joystick, name ? name : "(no name)",
			SDL_IsGamepad(joysticks[joystick]) ? "" : " (a joystick: no mapping)");
	}
	SDL_free(joysticks);
	log_written();
}

/* The frames' pace goes to the log only where it is asked for: with --pace, or a file pace.txt beside the log
   (a line every 300 frames is a write to the card while the game runs, which can hold a frame) */
static bool pace_logged;

static void pace_asked(const char *folder)
{
	char path[1100];
	FILE *probe;

	snprintf(path, sizeof(path), "%s%space.txt", folder ? folder : "", folder ? "/" : "");
	if ((probe = fopen(path, "rb")) != NULL)
	{
		fclose(probe);
		pace_logged = true;
	}
}

/* Every 300 frames, the frames a second and the time a frame's work takes */
static void log_pace(bool work_done)
{
	static uint64_t pace_start, pace_work, pace_most, frame_start;
	static int pace_frames;
	uint64_t now, frequency;

	if (!pace_logged)
		return;
	now = SDL_GetPerformanceCounter();
	frequency = SDL_GetPerformanceFrequency();
	if (!work_done)
	{
		frame_start = now;
		return;
	}
	if (!pace_start)
		pace_start = now;
	if (frame_start)
	{
		pace_work += now - frame_start;
		if (now - frame_start > pace_most)
			pace_most = now - frame_start;
	}
	if (++pace_frames == 300)
	{
		const double per_frame = 1000.0 / (double)frequency / pace_frames;

		fprintf(stderr, "%.1f frames a second; a frame takes %.1f ms (its video %.1f, showing it %.1f), at most %.1f\n",
			pace_frames * (double)frequency / (double)(now - pace_start), (double)pace_work * per_frame,
			(double)pace_video * per_frame, (double)pace_showing * per_frame, 1000.0 * (double)pace_most / (double)frequency);
#ifdef ORUNNERS_FRAMESKIP
		fprintf(stderr, "  %u of 300 frames not drawn; sound queued %u bytes\n", frames_skipped,
			audio ? (unsigned)SDL_GetAudioStreamQueued(audio) : 0u);
		frames_skipped = 0;
#endif
		fflush(stderr);    /* (not to the card at once: a write to it would hold a frame) */
		pace_start = now;
		pace_frames = 0;
		pace_work = pace_most = 0;
		pace_video = pace_showing = 0;
	}
}
#endif

#ifdef ORUNNERS_HANDHELD
/* ---- a device whose GPU is slower than its processor: the frames mixed by the CPU (issue 81) ---- */

#define WATCH_FRAMES 40     /* the frames a measure takes */
#define WATCH_SLOW 6        /* the measures in a row under the pace that say the GPU does not keep it: four seconds at 60
                               a second, so that a hitch, a second of them even, is not taken for it */
#define WATCH_COMPARED 3    /* the measures of the CPU's frames: two seconds */
#define WATCH_FROM 300      /* the first frames, not measured: the shaders made, the graphics sent up */
#define WATCH_SETTLE 30     /* the first ones on the CPU, not measured: the GPU's last, the cores' speed going up */

typedef enum { WATCH_GPU, WATCH_TO_CPU, WATCH_CPU, WATCH_TO_GPU, WATCH_DONE } watch_step;

/* A frame's time ('taken', its wait for the pace in it) into the measure under way: true when the measure is done,
   the frames' mean in 'mean'. With the wait, a late frame the next ones make up for is no loss of pace: at 60 a
   second the mean is a frame's time however uneven they are, and longer only where the machine does not keep up */
static bool measure_pace(uint64_t taken, uint64_t *mean)
{
	static uint64_t sum;
	static int count;

	sum += taken;
	if (++count < WATCH_FRAMES)
		return false;
	*mean = sum / WATCH_FRAMES;
	sum = 0;
	count = 0;
	return true;
}

/* The middle one of some measures (which it puts in order): a hitch in one of them does not count */
static uint64_t middle_measure(uint64_t *means, int count)
{
	for (int index = 1; index < count; index++)
		for (int at = index; at > 0 && means[at] < means[at - 1]; at--)
		{
			const uint64_t longer = means[at - 1];

			means[at - 1] = means[at];
			means[at] = longer;
		}
	return means[count / 2];
}

/* Each frame's end: where the GPU mixes the frames and WATCH_SLOW measures in a row are under 60 a second (by 3 in
   100), the CPU mixes them, as with --cpu-mixer, and is measured the same; it goes on with them if it keeps the pace or
   is quicker than the GPU was (by 5 in 100), else the GPU has them back. Once a run: it is not looked at again */
static void watch_pace(void)
{
	static watch_step step;
	static uint64_t last, gpu_time;
	static uint64_t means[WATCH_SLOW];
	static uint32_t frames;
	static int measured;
	const uint64_t frequency = SDL_GetPerformanceFrequency();
	const uint64_t kept = frequency * 103 / (S32_FRAME_RATE * 100);    /* (a frame's time and 3 in 100 more) */
	const uint64_t now = SDL_GetPerformanceCounter();
	const uint64_t taken = now - last;
	const bool stopped = last == 0 || taken > frequency / 4;    /* (the pause, the app in the background, a load) */
	uint64_t mean = 0;

	if (step == WATCH_DONE)
		return;
	last = now;
	switch (step)
	{
		case WATCH_GPU:
			if (!gpu_mixer || gpu_check || video_hashes)
			{
				step = WATCH_DONE;    /* (the CPU's already, or a check that wants them where they are) */
				break;
			}
			if (++frames <= WATCH_FROM || stopped || !(gpu_mixed[0] || gpu_mixed[1]) || !measure_pace(taken, &mean))
				break;    /* (a black screen or the splash is no work of the GPU's mixer) */
			if (mean <= kept)
				measured = 0;
			else
				means[measured++] = mean;
			if (measured < WATCH_SLOW)
				break;
			gpu_time = middle_measure(means, measured);
			sprites_on_both = gpu_sprites;
			step = WATCH_TO_CPU;
			break;
		case WATCH_TO_CPU:
			if (!gpu_mixer)
			{
				sprites_on_both = false;    /* (the GPU failed meanwhile: draw_on_gpu said so) */
				step = WATCH_DONE;
				break;
			}
			if (sprites_on_both && !(cpu_sprites_whole[0] && cpu_sprites_whole[1]))
				break;
			sprites_on_both = false;
			gpu_mixer = false;
			s32_video_sprite_ops_done();    /* (what the GPU did not take: it starts from an erase if it comes back) */
			fprintf(stderr, "gl: %.1f frames a second with the GPU mixing them: the CPU mixes them, to compare (frame %"
				PRIu64 ")\n", (double)frequency / (double)gpu_time, program_frames());
			log_written();
			frames = 0;
			measured = 0;
			next_frame = SDL_GetPerformanceCounter();    /* (at its own pace, not after the GPU's lost time) */
			step = WATCH_CPU;
			break;
		case WATCH_CPU:
			/* (a frame described is a black one: s32_video_mixing) */
			if (++frames <= WATCH_SETTLE || stopped || s32_video_mixing(0)->mixed || !measure_pace(taken, &mean))
				break;
			means[measured++] = mean;
			if (measured < WATCH_COMPARED)
				break;
			mean = middle_measure(means, measured);
			if (mean <= kept || mean < gpu_time * 95 / 100)
			{
				fprintf(stderr, "gl: %.1f frames a second with the CPU mixing them, %.1f with the GPU: the CPU mixes them "
					"from here on, as with --cpu-mixer\n", (double)frequency / (double)mean,
					(double)frequency / (double)gpu_time);
				step = WATCH_DONE;
			}
			else
			{
				fprintf(stderr, "gl: %.1f frames a second with the CPU mixing them, %.1f with the GPU: the GPU mixes them "
					"from here on\n", (double)frequency / (double)mean, (double)frequency / (double)gpu_time);
				sprites_on_both = gpu_sprites;
				step = WATCH_TO_GPU;
			}
			log_written();
			break;
		case WATCH_TO_GPU:
			if (sprites_on_both && !(gpu_sprites_whole[0] && gpu_sprites_whole[1]))
				break;
			sprites_on_both = false;
			gpu_mixer = true;
			step = WATCH_DONE;
			break;
		case WATCH_DONE:
			break;
	}
}
#endif

#ifndef ORUNNERS_HANDHELD
/* The screen paces the frames (apply_vsync): the sound plays at the pace they give it, a little faster or slower
   as its queue grows or shrinks around 3 frames (by half a percent at most, which no ear hears: 59.94 Hz takes a
   tenth of one), so that the device neither runs out of it nor falls behind */
static void sound_follows_screen(void)
{
	static float queued;    /* (the queue, smoothed: the device takes it by blocks) */
	const float wanted = (float)(sound_mix_rate() / S32_FRAME_RATE * 4u * 3u);
	float ratio;

	queued += ((float)SDL_GetAudioStreamQueued(audio) - queued) / 32.0f;
	ratio = 1.0f + 0.005f * (queued - wanted) / wanted;
	SDL_SetAudioStreamFrequencyRatio(audio, ratio < 0.995f ? 0.995f : (ratio > 1.005f ? 1.005f : ratio));
}
#endif

static void on_frame_done(void)
{
#ifdef ORUNNERS_HANDHELD
	log_pace(true);
#endif
	const uint64_t frame = program_frames() - 1;
	size_t count;
	const int16_t *mix;

	if (frame == 0)
		first_frame_done = SDL_GetPerformanceCounter();    /* (the pace VSYNC's log gives) */

	/* (in the headless runs' order: the board's hashes, then the sound) */
	if (hashes)
		fprintf(hashes, "%" PRIu64 " %016" PRIx64 "\n", frame, program_state_hash());
	if (video_hashes)
		fprintf(video_hashes, "%" PRIu64 " %016" PRIx64 "\n", frame, s32_video_frame_hash());

	/* the sound up to the frame's end, then the samples that start before it */
	if (s32_board.time_passes)
		s32_board.time_passes(s32_board.cycles);
	sound_end_frame(s32_board.cycles);
	mix = sound_frame_mix(&count);
#ifdef ORUNNERS_CONSOLE
	if (console_window_settings.volume != 5 && mix)
	{
		/* VOLUME: 0-10, 5 the game's own */
		static int16_t loud[4096];

		if (count * 2 > sizeof(loud) / sizeof(loud[0]))
			count = sizeof(loud) / sizeof(loud[0]) / 2;
		for (size_t index = 0; index < count * 2; index++)
		{
			const int value = mix[index] * console_window_settings.volume / 5;

			loud[index] = (int16_t)(value > 32767 ? 32767 : (value < -32768 ? -32768 : value));
		}
		mix = loud;
	}
#endif
	if (audio && !fast
		&& (unsigned)SDL_GetAudioStreamQueued(audio) < sound_mix_rate() / S32_FRAME_RATE * 4 * QUEUE_FRAMES_MAX)
		SDL_PutAudioStreamData(audio, mix, (int)(count * 2 * sizeof(int16_t)));
#ifndef ORUNNERS_HANDHELD
	if (audio && screen_paced && !fast)
		sound_follows_screen();
	if (frame % S32_FRAME_RATE == 0)
		apply_vsync();    /* (the window on another screen) */
#endif
	if (sound_hashes)
		fprintf(sound_hashes, "%" PRIu64 " %016" PRIx64 "\n", frame, sound_frame_hash());
	if (script && s32_script_frames(script) && program_frames() >= s32_script_frames(script))
		program_stop();

	/* the controllers' forces: a racing wheel's spring, the cabinet's wheel motor as each seat's output port D has
	   it, and the console's tyres sliding (forces.c) */
	for (int player = 0; player < PLAYERS; player++)
		forces_frame(player, controllers[player], CENTRING, VIBRATION,
			(s32_board.outputs[player][0] & WHEEL_MOTOR) != 0, TYRE_SLIP, TYRES_SLIDING(player));
#ifdef ORUNNERS_TOUCH
	{
		/* the phone itself, for the players on its touch controls (no game controller of theirs): STEERING's
		   PHONE VIBRATION */
		bool motor = false, sliding = false;

		for (int player = 0; player < TOUCH_PLAYERS && player < PLAYERS; player++)
			if (!controllers[player])
			{
				motor = motor || (s32_board.outputs[player][0] & WHEEL_MOTOR) != 0;
				sliding = sliding || TYRES_SLIDING(player);    /* (and TYRE SLIP's, issue 48) */
			}
		forces_device(console_window_settings.phone_vibration ? VIBRATION : 0, motor,
			console_window_settings.phone_vibration ? TYRE_SLIP : 0, sliding);
	}
#endif

#ifdef ORUNNERS_CONSOLE
	console_network_frame();
#ifdef __ANDROID__
	android_multicast_lock(console_network_open());
#endif
	if (console_network_waiting())
		run_network_wait();
	if (pause_requested)
		run_pause();
#endif
	if (!fast)
		wait_for_frame();
#ifdef ORUNNERS_HANDHELD
	log_pace(false);
	if (!fast)
		watch_pace();
#endif
}

static void on_irq_changed(bool asserted)
{
	program_irq_line(asserted);
}

static void on_log(const char *message)
{
	(void)message;
}

/* A window with what went wrong: the port has no console */
static int fail(const char *what, const char *detail)
{
	char message[1200];

	snprintf(message, sizeof(message), "%s\n%s", what, detail);
	fprintf(stderr, "%s\n", message);
	fflush(stderr);    /* (in the log before the window, which waits for its OK) */
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, message, NULL);
	return 1;
}

static FILE *open_hashes(const char *path)
{
	return path ? fopen(path, "w") : NULL;
}

/* SDL's base path (the executable's folder, an .app's Resources), as a copy the caller frees with SDL_free: SDL 3's
   own is SDL's, not to be freed */
static char *base_copy(void)
{
	const char *base = SDL_GetBasePath();

	return base ? SDL_strdup(base) : NULL;
}

#ifndef ORUNNERS_HANDHELD
static char *saves_folder(void);

/* --prepare --game SET (RecompLauncher's setup step, recomplauncher.json's prepare): the assets out of the ROM
   set SET into the pack the first run makes, with no window and before SDL starts, how far it
   is on the standard output as the launcher reads it; 0 when they came out, PREPARE_NO_SET without --game,
   PREPARE_NOT_TAKEN with a set they did not come out of (what was wrong, said) */
static int prepare(int argc, char **argv)
{
	const char *set = NULL, *failed;
	char *base, *saves, pack[1100];

	for (int index = 1; index < argc; index++)
		if (strcmp(argv[index], "--game") == 0 && index + 1 < argc)
			set = argv[++index];
	if (!set)
	{
		printf("--prepare takes the ROM set with --game (orunners.zip)\n");
		return PREPARE_NO_SET;
	}
	base = base_copy();
	saves = saves_folder();
	snprintf(pack, sizeof(pack), "%s" ASSETS_PACK, saves ? saves : (base ? base : ""));
	printf("progress 0.1 Reading the ROM set\n");
	fflush(stdout);
	failed = game_assets_extract(set, pack);
	SDL_free(base);
	SDL_free(saves);
	if (failed)
	{
		printf("The graphics and sounds did not come out of the ROM set: %s\n", failed);
		fflush(stdout);
		return PREPARE_NOT_TAKEN;
	}
	printf("progress 1 The graphics and sounds taken out\n");
	fflush(stdout);
	return 0;
}
#endif

static int app_folder(const char *base, char *folder, size_t size);

/* Where the game keeps what it writes (the EEPROM, the sound RAM's bookkeeping): beside the executable on
   Windows; elsewhere the user's own folder for the game (SDL_GetPrefPath: ~/.local/share/OutRunners,
   ~/Library/Application Support/OutRunners), as the executable's may not be written (an .app, /usr/bin),
   but beside the game (beside the .app on macOS) where a file portable.txt is there, as on Windows (a
   launcher's saves and mods follow it). The caller frees it (SDL_free) */
static char *saves_folder(void)
{
#ifdef __SWITCH__
	mkdir(SWITCH_FOLDER, 0777);
	return SDL_strdup(SWITCH_FOLDER "/");
#elif defined(__ANDROID__)
	return SDL_GetPrefPath("", "OutRunners");    /* (the app's own folder, its internal storage) */
#elif defined(SDL_PLATFORM_IOS)
	return ios_documents();    /* (the app's Documents, the Files app's: the player can see and keep them) */
#elif defined(_WIN32) || defined(ORUNNERS_HANDHELD)
	return base_copy();    /* (a handheld's: the game's folder on its card) */
#else
	char *base = base_copy(), beside_app[1024], probe[1100];
	const char *folder = base && app_folder(base, beside_app, sizeof(beside_app)) ? beside_app : base;
	FILE *portable;

	snprintf(probe, sizeof(probe), "%sportable.txt", folder ? folder : "");
	if (folder && (portable = fopen(probe, "rb")) != NULL)
	{
		char *kept = SDL_strdup(folder);

		fclose(portable);
		SDL_free(base);
		return kept;
	}
	SDL_free(base);
	return SDL_GetPrefPath("", "OutRunners");
#endif
}

#ifndef ORUNNERS_HANDHELD
#define LOGS_KEPT 3    /* FILE_NAME.log, .1.log and .2.log: this run's and the two before */

/* What the game says (stderr) into FILE_NAME.log in the folder of what it keeps, the runs before beside it
   (FILE_NAME.1.log, .2.log), for a player to send (RecompLauncher's crash reports take it: recomplauncher.json's
   folder 'logs'); left on a terminal where the game was started from one */
static void start_log(void)
{
	char *folder, path[1100], older[1100], when[32];
	const time_t now = time(NULL);

	if (STDERR_TERMINAL() || (folder = saves_folder()) == NULL)
		return;
	for (int run = LOGS_KEPT - 1; run > 0; run--)
	{
		if (run == 1)
			snprintf(path, sizeof(path), "%s" FILE_NAME ".log", folder);
		else
			snprintf(path, sizeof(path), "%s" FILE_NAME ".%d.log", folder, run - 1);
		snprintf(older, sizeof(older), "%s" FILE_NAME ".%d.log", folder, run);
		remove(older);
		rename(path, older);
	}
	snprintf(path, sizeof(path), "%s" FILE_NAME ".log", folder);
	SDL_free(folder);
	if (!freopen(path, "w", stderr))
		return;
	setvbuf(stderr, NULL, _IONBF, 0);    /* (all of it, if the game ends badly) */
	strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", localtime(&now));
#ifdef ORUNNERS_VERSION
	fprintf(stderr, "%s %s, %s\n", TITLE, ORUNNERS_VERSION, when);
#else
	fprintf(stderr, "%s, %s\n", TITLE, when);
#endif
}
#endif

#ifndef ORUNNERS_HANDHELD
/* gamecontrollerdb.txt in the folder of what the game keeps: game controller layouts in SDL's format, a line
   a device, which SDL reads as it starts (where SDL_GAMECONTROLLERCONFIG_FILE names no other): a player's
   own, SDL's community's, and SET UP WHEEL's, which writes its own there */
#define MAPPINGS_FILE "gamecontrollerdb.txt"
#define EXTRAS_FILE   "wheel_devices.txt"    /* SET UP WHEEL's controls on other devices (wheel_extras.c) */

static void read_mappings_file(void)
{
	char *saves = saves_folder();
	char path[1024];

	snprintf(path, sizeof(path), "%s" MAPPINGS_FILE, saves ? saves : "");
	SDL_SetHint(SDL_HINT_GAMECONTROLLERCONFIG_FILE, path);
#ifdef WHEEL_SETUP
	wheel_setup_open(path);
	snprintf(path, sizeof(path), "%s" EXTRAS_FILE, saves ? saves : "");
	wheel_extras_open(path);
#endif
	SDL_free(saves);
}
#endif

/* On macOS, the folder the .app is in (the game's base is the .app's Resources folder: where the player sees
   the game is beside the .app); 0 elsewhere */
#ifndef ORUNNERS_HANDHELD
/* A folder of assets a first run of the game's before 2.0 made (its version.txt; extract_assets.py's have none):
   the first run makes a pack now, and the folder is left as it is */
static bool first_run_folder(const char *folder)
{
	char path[1200];
	FILE *file;

	snprintf(path, sizeof(path), "%s/version.txt", folder);
	if ((file = fopen(path, "rb")) == NULL)
		return false;
	fclose(file);
	return true;
}
#endif

#ifdef ORUNNERS_IOS
/* iOS's assets, which its package does not carry: the pack 'pack' made out of the player's orunners.zip in the
   app's Documents ('documents' with its separator), as a computer's first run makes it, with no window. NULL,
   or what the player is to do */
static const char *ios_assets(const char *documents, const char *pack)
{
	static char problem[600];
	char source[1100];
	const char *failed;
	FILE *probe;

	snprintf(source, sizeof(source), "%sorunners.zip", documents);
	if ((probe = fopen(source, "rb")) == NULL)
		return "No ROM set: put orunners.zip (MAME's orunners set, World) in this game's folder, in the Files app: "
			"On My iPhone (On My iPad) > OutRunners. From a computer: Finder (or the Apple Devices app on Windows), "
			"the device, Files, OutRunners. Then start the game again: its first start takes the assets out of it "
			"(some seconds).";
	fclose(probe);
	fprintf(stderr, "The assets out of %s into %s\n", source, pack);
	if ((failed = game_assets_extract(source, pack)) == NULL)
		return NULL;
	snprintf(problem, sizeof(problem), "The assets did not come out of %s: %s", source, failed);
	return problem;
}
#endif

static int app_folder(const char *base, char *folder, size_t size)
{
#ifdef SDL_PLATFORM_APPLE
	static const char inside[] = ".app/Contents/Resources/";
	const size_t length = base ? strlen(base) : 0, tail = sizeof(inside) - 1;
	size_t end;

	if (length < tail || length >= size || strcmp(base + length - tail, inside) != 0)
		return 0;
	for (end = length - tail; end > 0 && base[end - 1] != '/'; end--)
		;    /* (back over the .app's name) */
	memcpy(folder, base, end);
	folder[end] = '\0';
	return end > 0;
#else
	(void)base;
	(void)folder;
	(void)size;
	return 0;
#endif
}

#if defined(__ANDROID__) && defined(ORUNNERS_CONSOLE)
#include <jni.h>

/* NETWORK on Android: Wi-Fi's multicast lock while the network is open (rooms looked for, a room, its races).
   Without it some phones drop the datagrams sent to every device (the rooms' beacons), so no room is found
   but by its address (issue 34). WifiManager.createMulticastLock through SDL's activity, not counted, taken
   once and let go once; CHANGE_WIFI_MULTICAST_STATE in the manifest. A phone that refuses it plays on as
   before */
static jobject multicast_lock;

static bool java_failed(JNIEnv *env)
{
	if (!(*env)->ExceptionCheck(env))
		return false;
	(*env)->ExceptionClear(env);
	return true;
}

static void android_multicast_lock(bool wanted)
{
	JNIEnv *env;
	jobject activity, context = NULL, wifi = NULL, lock = NULL, tag = NULL, service = NULL;
	jclass kind;

	if (wanted == (multicast_lock != NULL) || (env = (JNIEnv *)SDL_GetAndroidJNIEnv()) == NULL)
		return;
	if (!wanted)
	{
		kind = (*env)->GetObjectClass(env, multicast_lock);
		(*env)->CallVoidMethod(env, multicast_lock, (*env)->GetMethodID(env, kind, "release", "()V"));
		java_failed(env);
		(*env)->DeleteLocalRef(env, kind);
		(*env)->DeleteGlobalRef(env, multicast_lock);
		multicast_lock = NULL;
		return;
	}
	if ((activity = (jobject)SDL_GetAndroidActivity()) == NULL)
		return;
	kind = (*env)->GetObjectClass(env, activity);
	context = (*env)->CallObjectMethod(env, activity,
		(*env)->GetMethodID(env, kind, "getApplicationContext", "()Landroid/content/Context;"));
	(*env)->DeleteLocalRef(env, kind);
	if (!java_failed(env) && context)
	{
		kind = (*env)->GetObjectClass(env, context);
		service = (*env)->NewStringUTF(env, "wifi");
		wifi = (*env)->CallObjectMethod(env, context,
			(*env)->GetMethodID(env, kind, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;"), service);
		(*env)->DeleteLocalRef(env, kind);
	}
	if (!java_failed(env) && wifi)
	{
		kind = (*env)->GetObjectClass(env, wifi);
		tag = (*env)->NewStringUTF(env, "OutRunners NETWORK");
		lock = (*env)->CallObjectMethod(env, wifi, (*env)->GetMethodID(env, kind, "createMulticastLock",
			"(Ljava/lang/String;)Landroid/net/wifi/WifiManager$MulticastLock;"), tag);
		(*env)->DeleteLocalRef(env, kind);
	}
	if (!java_failed(env) && lock)
	{
		kind = (*env)->GetObjectClass(env, lock);
		(*env)->CallVoidMethod(env, lock, (*env)->GetMethodID(env, kind, "setReferenceCounted", "(Z)V"), JNI_FALSE);
		if (!java_failed(env))
			(*env)->CallVoidMethod(env, lock, (*env)->GetMethodID(env, kind, "acquire", "()V"));
		if (!java_failed(env))
			multicast_lock = (*env)->NewGlobalRef(env, lock);
		(*env)->DeleteLocalRef(env, kind);
	}
	if (lock)
		(*env)->DeleteLocalRef(env, lock);
	if (tag)
		(*env)->DeleteLocalRef(env, tag);
	if (wifi)
		(*env)->DeleteLocalRef(env, wifi);
	if (service)
		(*env)->DeleteLocalRef(env, service);
	if (context)
		(*env)->DeleteLocalRef(env, context);
	(*env)->DeleteLocalRef(env, activity);
}
#endif

#ifdef __ANDROID__
static const char android_pack_missing[] = "missing";

/* The pack in the APK's assets, read whole: what the game loads points into it, so it is kept for as long as
   the game runs. NULL, android_pack_missing, or what is wrong with it */
static const char *load_android_pack(void)
{
	SDL_IOStream *packed = SDL_IOFromFile(ASSETS_PACK, "rb");
	const Sint64 size = packed ? SDL_GetIOSize(packed) : -1;
	uint8_t *bytes = size > 0 ? malloc((size_t)size) : NULL;
	size_t got = 0;
	const char *problem;

	if (!packed)
		return android_pack_missing;
	while (bytes && got < (size_t)size)
	{
		/* (its bytes as the asset manager hands them: maybe fewer than asked for at a time) */
		const size_t now = SDL_ReadIO(packed, bytes + got, (size_t)size - got);

		if (now == 0)
			break;
		got += now;
	}
	SDL_CloseIO(packed);
	if (!bytes || got != (size_t)size)
	{
		free(bytes);
		return "the pack cannot be read whole";
	}
	if ((problem = assets_load_pack_bytes(bytes, (size_t)size)) != NULL)
		free(bytes);
	return problem;
}
#endif

/* the sound's stream, from the mix's format to the default device's own (issue 76: SDL 3's stream opened with
   the device, SDL_OpenAudioDeviceStream, opens the device at the mix's 55555 Hz, which the system's sound took
   to the HDMI at 88200 Hz, and a TV that does not take that rate was silent); SDL 2's layer as before */
static SDL_AudioStream *open_audio(const SDL_AudioSpec *wanted)
{
#ifdef ORUNNERS_SDL2_LAYER
	return SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, wanted, NULL, NULL);
#else
	SDL_AudioStream *stream;
	SDL_AudioSpec device_spec;
	int device_frames;

	audio_device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);    /* (at the device's format) */
	if (!audio_device)
		return NULL;
	stream = SDL_CreateAudioStream(wanted, NULL);    /* (its output the device's, once bound) */
	if (!stream || !SDL_BindAudioStream(audio_device, stream))
	{
		if (stream)
			SDL_DestroyAudioStream(stream);
		SDL_CloseAudioDevice(audio_device);
		audio_device = 0;
		return NULL;
	}
	SDL_PauseAudioDevice(audio_device);    /* (as SDL_OpenAudioDeviceStream's: resumed once the cushion is in) */
#ifndef ORUNNERS_HANDHELD
	if (SDL_GetAudioDeviceFormat(audio_device, &device_spec, &device_frames))
		fprintf(stderr, "audio device: %d Hz, %d channels, %d sample frames\n", device_spec.freq, device_spec.channels,
			device_frames);
#else
	(void)device_spec;
	(void)device_frames;
#endif
	return stream;
#endif
}

int main(int argc, char **argv)
{
	SDL_AudioSpec wanted;
	const char *script_path = NULL;
	const char *hashes_path = NULL, *video_hashes_path = NULL, *sound_hashes_path = NULL, *frame_hashes_path = NULL;
	const char *assets_path = NULL;
	char *base, *saves;
#ifndef ORUNNERS_HANDHELD
	const char *set_path = NULL;    /* --game: the ROM set the first run takes the assets out of first */

	for (int index = 1; index < argc; index++)
		if (strcmp(argv[index], "--prepare") == 0)
			return prepare(argc, argv);    /* (no window, no SDL: the assets alone) */
	start_log();
#endif

#ifdef __SWITCH__
	romfsInit();
	/* (what the game says, failures included, goes to outrunners.log in its folder: the Switch has no console
	   and SDL no message boxes there) */
	mkdir(SWITCH_FOLDER, 0777);
	freopen(SWITCH_FOLDER "/outrunners.log", "w", stderr);
	setvbuf(stderr, NULL, _IONBF, 0);    /* (all of it, if the game ends badly: newlib's file is buffered) */
	fprintf(stderr, "OutRunners: starting\n");
#endif
#ifdef __ANDROID__
	/* (what the game says goes to outrunners.log in the app's folder on the storage, Android/data/<the
	   app>/files: stderr goes nowhere there) */
	if (SDL_GetAndroidExternalStoragePath())
	{
		char log_path[1024];

		snprintf(log_path, sizeof(log_path), "%s/outrunners.log", SDL_GetAndroidExternalStoragePath());
		freopen(log_path, "w", stderr);
	}
	fprintf(stderr, "OutRunners: starting\n");
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");    /* (back is the menus' back, never the end) */
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");          /* (fingers are the touch controls, not the mouse) */
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif
#ifdef SDL_PLATFORM_IOS
	{
		/* (an app's standard error reaches no one: the log in its Documents, where the player puts the ROM set and
		   the Files app shows it) */
		char *documents = ios_documents();
		char log_path[1100];

		snprintf(log_path, sizeof(log_path), "%soutrunners.log", documents ? documents : "");
		if (!freopen(log_path, "w", stderr))
			log_path[0] = '\0';
		else
			setvbuf(stderr, NULL, _IONBF, 0);    /* (all of it, a failure's message too, before its window waits) */
		SDL_free(documents);
	}
	fprintf(stderr, "OutRunners: starting\n");
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");          /* (fingers are the touch controls, not the mouse) */
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
	SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");     /* (dimmed, and a first swipe from the bottom only shows it) */
	SDL_SetHint(SDL_HINT_AUDIO_CATEGORY, "playback");       /* (AVAudioSession's playback: heard with the ringer off) */
#endif
#ifdef ORUNNERS_TOUCH_TEST
	SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "1");    /* (a computer's check of the touch controls: the mouse a finger) */
#endif
#ifdef ORUNNERS_HANDHELD
	add_device_mappings();
#else
	read_mappings_file();
#endif
#if defined(SDL_PLATFORM_LINUX) && !defined(SDL_PLATFORM_ANDROID) && !defined(ORUNNERS_HANDHELD)
	/* (a Switch controller, or one in Switch mode, through the kernel's driver (hid_nintendo) and evdev, not SDL's
	   own HIDAPI driver: on Batocera its hidraw and the kernel's driver fought over it and no button reached the
	   game, issue 65; SDL_JOYSTICK_HIDAPI_SWITCH=1 in the environment still picks SDL's) */
	SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_SWITCH, "0");
#endif
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD))
		return fail("SDL could not start.", SDL_GetError());
	forces_start();    /* (a racing wheel's forces, where the system has SDL's haptic part) */
#ifdef SDL_PLATFORM_IOS
	SDL_AddEventWatch(ios_app_events, NULL);    /* (the background, as it comes: nothing drawn there) */
	SDL_DisableScreenSaver();                   /* (no dimming nor locking while a game controller plays) */
#endif
#ifdef ORUNNERS_HANDHELD
	log_device();
#if defined(__SWITCH__)
	pace_asked(SWITCH_FOLDER);
#elif defined(__ANDROID__)
	pace_asked(SDL_GetAndroidExternalStoragePath());
#else
	pace_asked(NULL);    /* (the game's folder: its launcher starts it there) */
#endif
#endif
	/* the video's layers, sprites and mixing a band of rows on each core beside the game's (the same frames
	   as on one: runtime/src/workers.c) */
	s32_workers_start(VIDEO_WORKERS);
	fprintf(stderr, "video: %d threads beside the game's\n", s32_workers_count());
	for (int index = 1; index < argc; index++)
	{
		if (strcmp(argv[index], "--script") == 0 && index + 1 < argc)
			script_path = argv[++index];
		else if (strcmp(argv[index], "--hashes") == 0 && index + 1 < argc)
			hashes_path = argv[++index];
		else if (strcmp(argv[index], "--video-hashes") == 0 && index + 1 < argc)
			video_hashes_path = argv[++index];
		else if (strcmp(argv[index], "--sound-hashes") == 0 && index + 1 < argc)
			sound_hashes_path = argv[++index];
		else if (strcmp(argv[index], "--frame-hashes") == 0 && index + 1 < argc)
			frame_hashes_path = argv[++index];
#ifdef ORUNNERS_HANDHELD
		else if (strcmp(argv[index], "--pace") == 0)
			pace_logged = true;
#endif
		else if (strcmp(argv[index], "--fast") == 0)
			fast = true;
		else if (strcmp(argv[index], "--cpu-mixer") == 0)
			cpu_mixer = true;
		else if (strcmp(argv[index], "--cpu-layers") == 0)
			cpu_layers = true;
		else if (strcmp(argv[index], "--cpu-sprites") == 0)
			cpu_sprites = true;
		else if (strcmp(argv[index], "--gpu-check") == 0)
			gpu_check = true;
#ifdef ORUNNERS_CONSOLE
		else if (strcmp(argv[index], "--actions") == 0 && index + 1 < argc)
		{
			if (!load_scripted_actions(argv[++index]))
				return fail("The actions file cannot be read.", argv[index]);
		}
#endif
		else if (strcmp(argv[index], "--assets") == 0 && index + 1 < argc)
			assets_path = argv[++index];
#ifndef ORUNNERS_HANDHELD
		else if (strcmp(argv[index], "--game") == 0 && index + 1 < argc)
			set_path = argv[++index];
#endif
		else
			return fail("Unknown option.", USAGE);
	}
	if (script_path)
	{
		char error[256];

		script = s32_script_load(script_path, error, sizeof(error));
		if (!script)
			return fail("The control script cannot be read.", error);
	}
	fast = fast && script;
	hashes = open_hashes(hashes_path);
	video_hashes = open_hashes(video_hashes_path);
	sound_hashes = open_hashes(sound_hashes_path);
	frame_hashes = open_hashes(frame_hashes_path);
	if ((hashes_path && !hashes) || (video_hashes_path && !video_hashes) || (sound_hashes_path && !sound_hashes))
		return fail("A hash file cannot be written.", hashes_path && !hashes ? hashes_path
			: (video_hashes_path && !video_hashes ? video_hashes_path : sound_hashes_path));
	if (frame_hashes_path && !frame_hashes)
		return fail("A hash file cannot be written.", frame_hashes_path);

#ifdef __SWITCH__
	base = SDL_strdup("romfs:/");    /* (what comes with the game: the pack and the pictures) */
#elif defined(__ANDROID__)
	base = SDL_strdup("");           /* (the APK's assets, which SDL's files read by a relative path) */
#else
	base = base_copy();
#endif
	saves = saves_folder();
	snprintf(eeprom_path, sizeof(eeprom_path), "%s" FILE_NAME ".eeprom", saves ? saves : "");
	snprintf(backup_ram_path, sizeof(backup_ram_path), "%s" FILE_NAME ".bookkeeping", saves ? saves : "");
#ifdef ORUNNERS_CONSOLE
	snprintf(settings_path, sizeof(settings_path), "%s" FILE_NAME ".ini", saves ? saves : "");
	load_window_settings();
#ifdef ORUNNERS_HANDHELD
	fix_window_settings();
#else
	{
		/* RecompLauncher's Big Picture mode (a controller, the couch, a Steam Deck): full screen, whatever
		   outrunners.ini says, without writing it there (but where OPTIONS changes the settings) */
		const char *mode = SDL_getenv("RECOMPLAUNCHER_MODE");

		if (mode && strcmp(mode, "bigpicture") == 0)
			console_window_settings.full_screen = true;
	}
#endif
	{
		char controls_path[1024];

		snprintf(controls_path, sizeof(controls_path), "%scontrols.ini", saves ? saves : "");
		controls_open(controls_path);
		console_ghost_folder(saves ? saves : "");
		load_prompts(base ? base : "");    /* (the pictures come with the game, beside it) */
		load_splash(base ? base : "");
	}
#endif
#ifdef __ANDROID__
	{
		/* the pack in the APK's assets (stored, not packed: android.cmake), read whole */
		const char *problem = load_android_pack();

		if (problem)
			return fail(problem == android_pack_missing ? "The game's assets are missing." : "The game's assets cannot be read.",
				problem == android_pack_missing ? ASSETS_PACK : problem);
	}
#else
	{
		/* the game's assets: --assets (a pack or a folder), else the pack the game made itself (its first run's,
		   or one written from a folder) in the folder of what it keeps; else a pack beside the executable,
		   beside the .app on macOS, in the folder of what the game keeps or in the current folder, or there a
		   folder extract_assets.py wrote; with none, the first run's pack, in the folder of what the game keeps */
		char beside_app[1024], folder[1100], layout[1200], own_pack[1100];
		const char *places[4];
		const char *found = assets_path;
		const char *problem;
		size_t count = 0;
		bool pack = false;
		bool loaded = false;

#if !defined(ORUNNERS_HANDHELD) || defined(ORUNNERS_IOS)
		/* (a pack the first run of another build made, after an update, is refused: issue 37, "of another
		   version of the game", for good; a device's comes with the game) */
		assets_pack_expect(game_assets_version());
#endif
		snprintf(own_pack, sizeof(own_pack), "%s" ASSETS_PACK, saves ? saves : (base ? base : ""));
#if !defined(ORUNNERS_HANDHELD) || defined(ORUNNERS_IOS)
		if (!found)
		{
			FILE *probe = fopen(own_pack, "rb");

			/* (one of another build is removed, and made again below) */
			if (probe)
			{
				fclose(probe);
				if ((problem = assets_load_pack(own_pack)) == NULL)
				{
					found = own_pack;
					pack = true;
					loaded = true;
				}
				else
				{
					fprintf(stderr, "%s: %s: made again\n", own_pack, problem);
					remove(own_pack);
				}
			}
		}
#endif

		places[count++] = base ? base : "";
		if (app_folder(base, beside_app, sizeof(beside_app)))
			places[count++] = beside_app;
		if (saves)
			places[count++] = saves;
		places[count++] = "";
		for (size_t place = 0; place < count && !found; place++)
		{
			FILE *probe;

			/* (the pack the devices take, where a player put one) */
			snprintf(folder, sizeof(folder), "%s" ASSETS_PACK, places[place]);
			if ((probe = fopen(folder, "rb")) != NULL)
			{
				fclose(probe);
				found = folder;
				pack = true;
				break;
			}
#ifndef ORUNNERS_HANDHELD
			snprintf(folder, sizeof(folder), "%sassets", places[place]);
			snprintf(layout, sizeof(layout), "%s/data/layout.json", folder);
			if ((probe = fopen(layout, "rb")) != NULL && !first_run_folder(folder))
				found = folder;    /* (extract_assets.py's: the one of an earlier build's first run is left) */
			if (probe)
				fclose(probe);
#endif
		}
#ifdef ORUNNERS_HANDHELD
		(void)layout;
#ifdef ORUNNERS_IOS
		if (!found)
		{
			/* (iOS's package carries none: the game makes it out of the player's orunners.zip, ios_assets) */
			const char *missing = ios_assets(saves ? saves : "", own_pack);

			if (missing)
				return fail("The game's assets are missing.", missing);
			found = own_pack;
			pack = true;
		}
#endif
		if (!found)
			return fail("The game's assets are missing.", ASSETS_PACK);
#else
		if (!found)
		{
			if (!first_run(TITLE, base, saves, own_pack, set_path))
			{
				/* (the window closed before a ROM set came) */
				SDL_free(base);
				SDL_free(saves);
				SDL_Quit();
				return 0;
			}
			found = own_pack;
			pack = true;
		}
#endif
		if (!loaded && (problem = pack || (assets_path && strstr(assets_path, ".assets")) ? assets_load_pack(found) : assets_load(found)) != NULL)
			return fail("The game's assets cannot be read.", problem);
#if defined(ORUNNERS_CONSOLE) && !defined(ORUNNERS_HANDHELD)
		if (!pack && !(assets_path && strstr(assets_path, ".assets")))
		{
			/* the pack the devices take (Anbernic's handhelds: beside their game), beside the folder, once */
			FILE *probe;

			if ((probe = fopen(own_pack, "rb")) != NULL)
				fclose(probe);
			else if ((problem = assets_pack_write(own_pack)) != NULL)
				fprintf(stderr, "%s: %s\n", own_pack, problem);
		}
#endif
	}
#endif
	SDL_free(base);
	SDL_free(saves);

#ifdef __SWITCH__
	/* (the Switch's screen, 1280 x 720; docked, the system shows it at the TV's size. OPENGL: devkitPro's SDL 3
	   loads EGL only for a window that asks for it, and its Switch window is an EGL surface always; without it
	   SDL_CreateWindow fails, "EGL not initialized", as TMNT's port found on SDL 3) */
	window = SDL_CreateWindow(TITLE, 1280, 720, SDL_WINDOW_OPENGL);
#elif defined(SDL_PLATFORM_IOS)
	/* (the whole screen at its own pixels (HIGH_PIXEL_DENSITY), the status bar hidden (BORDERLESS)) */
	window = SDL_CreateWindow(TITLE, 1280, 720, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_BORDERLESS
		| SDL_WINDOW_HIGH_PIXEL_DENSITY);
#elif defined(ORUNNERS_HANDHELD) && defined(ORUNNERS_SDL2_LAYER)
	/* (SDL 3's full screen: the desktop's mode. OPENGL, and OpenGL ES 3 asked first: SDL 2's OpenGL ES renderer keeps
	   the context the window asked for, and its EGL surface is chosen for that one; the frames mixed on the GPU need
	   OpenGL ES 3. Where the system has none, the window as before, its renderer on OpenGL ES 2) */
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	window = SDL_CreateWindow(TITLE, 640, 480, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_OPENGL);
	if (!window)
	{
		SDL_GL_ResetAttributes();
		window = SDL_CreateWindow(TITLE, 640, 480, SDL_WINDOW_FULLSCREEN);
	}
#elif defined(ORUNNERS_PACE_TEST)
	window = SDL_CreateWindow(TITLE, 1280, 720, 0);    /* (a device's game in a computer's window) */
#elif defined(ORUNNERS_HANDHELD)
	window = SDL_CreateWindow(TITLE, 640, 480, SDL_WINDOW_FULLSCREEN);    /* (SDL 3's full screen: the desktop's mode) */
#else
	window = SDL_CreateWindow(TITLE, screens_shown() * 320 * WINDOW_SCALE, S32_VIDEO_HEIGHT * WINDOW_SCALE,
		SDL_WINDOW_RESIZABLE);
#endif
#ifdef ORUNNERS_CONSOLE
#ifdef WIDE_AUTO_BY_SCREEN
	if (window)
		follow_screen();    /* (WIDE AUTO's before the window is sized: the first frame at its width) */
#endif
	if (window)
		apply_window_settings();
#endif
	renderer = window ? create_renderer() : NULL;
	texture = renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
		2 * S32_VIDEO_MAX_WIDTH, 2 * S32_VIDEO_HEIGHT) : NULL;    /* (room for two screens, either way) */
	if (!texture)
		return fail("The window could not be opened.", SDL_GetError());
	SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
	SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);    /* (SDL 3 blends a texture with alpha unless told) */
	apply_vsync();
#ifndef ORUNNERS_HANDHELD
	{
		/* (the log: which SDL, and what it draws the window and plays the sound with) */
		const int linked = SDL_GetVersion();

		fprintf(stderr, "SDL %d.%d.%d, renderer %s, video %s, audio %s\n", SDL_VERSIONNUM_MAJOR(linked),
			SDL_VERSIONNUM_MINOR(linked), SDL_VERSIONNUM_MICRO(linked), SDL_GetRendererName(renderer),
			SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "none",
			SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none");
	}
#endif
#ifdef __SWITCH__
	/* The Switch's frames mixed by the CPU, as up to 1.4.5: its GPU, through devkitPro's Mesa, took 2.0.1's shaders
	   at 99% and the game well under 60 frames a second (issue 81) */
	cpu_mixer = true;
#endif
	gpu_mixer = !cpu_mixer && gl_mixer_open(renderer);
	gpu_layers = gpu_mixer && !cpu_layers && gl_mixer_draws_layers();
	gpu_sprites = gpu_mixer && !cpu_sprites && gl_mixer_draws_sprites();
	gpu_check = gpu_check && gpu_mixer;
	if (gpu_mixer)
		fprintf(stderr, "gl: the layers drawn %s, the sprites %s\n", gpu_layers ? "on the GPU" : "by the CPU",
			gpu_sprites ? "on the GPU" : "by the CPU");
#ifdef ORUNNERS_TOUCH
#ifdef SDL_PLATFORM_IOS
	touch_open(renderer, SDL_GetBasePath() ? SDL_GetBasePath() : "");    /* (iOS's letters: in the app's bundle) */
#else
	touch_open(renderer, "");    /* (their letters come with the game: Android's in the APK's assets) */
#endif
#endif

	/* the mix at the sampler's rate into a stream on the default device, which SDL takes to the device's; the
	   device asked for 1024 samples at a time, as on SDL 2 */
	SDL_zero(wanted);
	wanted.freq = (int)sound_mix_rate();
	wanted.format = SDL_AUDIO_S16;
	wanted.channels = 2;
	SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "1024");
	audio = open_audio(&wanted);
#ifdef ORUNNERS_FRAMESKIP
	if (audio)
	{
		/* a cushion of silence: a late frame on a slower handheld does not leave the device without sound */
		static int16_t silence[2 * 1024 * 4];
		const Uint32 cushion = sound_mix_rate() / S32_FRAME_RATE * 4 * 3;    /* (3 frames) */

		SDL_PutAudioStreamData(audio, silence, (int)(cushion < sizeof(silence) ? cushion : (Uint32)sizeof(silence)));
	}
#endif
	if (audio)
		SDL_ResumeAudioStreamDevice(audio);    /* (a stream's device starts paused) */

	/* the board, the video, the sound and the game, as the headless runs set them up */
	s32_board.irq_changed = on_irq_changed;
	s32_board.controls_update = on_controls_update;
	s32_board.log = on_log;
	s32_board.frame_timing = true;
	s32_board.program_at = data_byte_at;
	s32_init(NULL);
	s32_video_init_graphics(assets_graphics());
	s32_board.frame_shown = on_frame_shown;
#ifdef ORUNNERS_HANDHELD
	s32_board.sprites_due = on_sprites_due;
#endif
	game_sound_open();
#ifdef ORUNNERS_CONSOLE
	sound_join_sides(true);
	sound_set_categories(console_sample_category);    /* (SOUND's MUSIC, EFFECTS and VOICE) */
	console_attach();
#endif
	if (!script)
	{
		load_eeprom();
		load_backup_ram();
	}
	program_reset();
	program_frame_done = on_frame_done;
	next_frame = SDL_GetPerformanceCounter();

	program_run();

	/* what the game keeps stays in memory while it runs and is written here, as it is left (and where Android
	   sends it to the background): a write to the disk can take long enough to hold the picture and the sound */
	save_eeprom();
	save_backup_ram();
#ifdef ORUNNERS_CONSOLE
	save_window_settings();
#endif
	if (hashes)
		fclose(hashes);
	if (video_hashes)
		fclose(video_hashes);
	if (sound_hashes)
		fclose(sound_hashes);
	if (frame_hashes)
		fclose(frame_hashes);
	if (audio)
		SDL_DestroyAudioStream(audio);
#ifndef ORUNNERS_SDL2_LAYER
	if (audio_device)
		SDL_CloseAudioDevice(audio_device);
#endif
	if (vsync_on && program_frames() > 1)
		fprintf(stderr, "vsync: %u of %" PRIu64 " frames left out, behind the game's pace; %.3f frames a second\n",
			frames_left_out, program_frames(), (double)(program_frames() - 1) * (double)SDL_GetPerformanceFrequency()
			/ (double)(SDL_GetPerformanceCounter() - first_frame_done));
	if (gpu_check)
		fprintf(stderr, "gpu check: %" PRIu64 " frames compared, %" PRIu64 " differ, %" PRIu64 " pixels\n", gpu_checked,
			gpu_frames_differing, gpu_pixels_differing);
	forces_stop();
	SDL_Quit();
#ifdef __SWITCH__
	romfsExit();
#endif
#ifdef __ANDROID__
	exit(0);    /* (the app's process ends with the game: Android would start the next one in it, as this one left it) */
#endif
	return 0;
}
