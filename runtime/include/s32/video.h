/**
 *    Name:        video.h
 *    Description: Sega System Multi 32 video: draws each frame of the board's two screens from its memories,
 *                 as the hardware does
 *    Version:     0.1.6
 *    Created:     13-10-2026
 *    Modified:    19-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The video chips of the board as a library: the four tilemaps (NBG0-3), the text layer, the bitmap
 *    layer and the backdrop the two screens share, each screen's two sprite frame buffers, mixer and
 *    palette. s32_video_init() hooks it to the board: the sprite list is drawn into the hidden buffers when
 *    the board sends it, and the frames are composed when VBLANK starts, from video RAM, sprite RAM, the
 *    palettes and the mixers as they are then.
 *
 *    A port shows s32_video_frame() of each screen and nothing else of the board's video: 320 or 416 x 224
 *    pixels, 0x00RRGGBB, five bits a channel in the top bits of each byte.
 */
#ifndef S32_VIDEO_H
#define S32_VIDEO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define S32_VIDEO_MAX_WIDTH  536    /* (320 and WIDE's most at each side: S32_VIDEO_WIDE_SIDE_MOST) */
#define S32_VIDEO_HEIGHT     224

/* The board's graphics as the video draws them: every tile's pens by its number (16 rows of 16, a byte a pen)
   and the 32-bit word of sprite graphics at a place of the sprite chips (bank << 20 | offset, in words): the
   game's assets give them (game/assets.h: its tilesets and sprite sheets) */
typedef struct
{
	const uint8_t *const *tile_pens;
	uint32_t tile_count;
	const uint8_t *(*tile_at)(uint32_t tile);
	uint32_t (*sprite_word)(uint32_t place);
	uint32_t sprite_banks;                  /* of 1M words */
} s32_graphics;

/* Hooks the video to s32_board, drawing with 'graphics' (kept by the caller) */
void s32_video_init_graphics(const s32_graphics *graphics);

/* The same from the chips' images, for the tools that read the ROM set (the reference, the scaffold): the
   tile ROM (16x16 tiles, 128 bytes each) and the sprite ROMs (32-bit words, big endian), as game/data.h
   holds them; the video takes the tiles' pens out of the image and reads the sprites' words in it */
void s32_video_init(const uint8_t *tiles, size_t tiles_size, const uint8_t *sprites, size_t sprites_size);

/* What the board calls (s32_video_init sets them): the sprite commands, and the start of VBLANK */
void s32_video_sprites(bool erase, bool draw);
void s32_video_draw_frame(void);

/* The last frame of screen 0 (left) or 1 (right): S32_VIDEO_MAX_WIDTH pixels a row, S32_VIDEO_HEIGHT rows;
   its width is 320 or 416 */
const uint32_t *s32_video_frame(int screen, int *width);

/* The screens a port shows (bit 0 the left, bit 1 the right; both unless it says otherwise, as the headless
   runs and their hashes have them): the video draws those alone, their sprites, the layers their mixers
   take and their mixing, and a screen left out keeps its last frame */
void s32_video_show_screens(int screens);

/* FNV-1a hash of the last frames' visible pixels (red, green, blue bytes), the left screen's then the
   right one's, as tools/core/system32/reference/s32ref writes it */
uint64_t s32_video_frame_hash(void);

/* WIDE (a port's console build): frames wider than the 320 pixels the board shows, the game's picture in the
   middle and 'side' more of it at each side (S32_VIDEO_WIDE_SIDE_16_9 for 16:9's 416, at most
   S32_VIDEO_WIDE_SIDE_MOST for 21:9's 536): the tilemaps and the bitmap go on, the sprites are drawn where
   they are (the game places them well past its edges), the text layer stays where it is (and is clear at
   the sides), the clip windows that cover the screen cover the wider one. 0, the default, the frames are
   the board's */
#define S32_VIDEO_WIDE_SIDE_16_10 32   /* (384 columns: a Steam Deck's 1280 x 800) */
#define S32_VIDEO_WIDE_SIDE_16_9 48
#define S32_VIDEO_WIDE_SIDE_20_9 88
#define S32_VIDEO_WIDE_SIDE_21_9 108  /* (536 columns: an ultrawide monitor's 3440 x 1440) */
#define S32_VIDEO_WIDE_SIDE_MOST S32_VIDEO_WIDE_SIDE_21_9
void s32_video_set_wide_side(int side);

/* This frame's: WIDE's side, else 0 */
int s32_video_side(void);

/* The extra palette (a port's console build): colours of each screen's beside the board's palette, by the
   same indexes and in its format (xBBBBBGGGGGRRRRR), for sprites whose second word has
   S32_SPRITE_EXTRA_PALETTE set (a bit the board does not read): their pixels take the colours set here, and
   the board's where none is. Off, the default, the bit is let alone as the board does */
#define S32_SPRITE_EXTRA_PALETTE 0x0080
void s32_video_use_extra_palette(bool used);
void s32_video_extra_colour(int screen, uint32_t index, uint16_t colour);
/* The colour set for the index, for a port's own renderer: false where none is. (With
   S32_VIDEO_EXTRA_ELSEWHERE the three are the port's own: the Dreamcast's drawlist.c, which keeps the
   software video's buffers out of its memory) */
bool s32_video_extra_at(int screen, uint32_t index, uint16_t *colour);
bool s32_video_extra_used(void);

/* Ghosts (a port's console build, with the extra palette on): sprites whose colour word (the eighth) has
   S32_SPRITE_GHOST set, a bit the board does not read, are drawn see-through: each pixel half its own colour
   and half the colour of what is under it */
#define S32_SPRITE_GHOST 0x8000

/* A tilemap's look faded out (a port's console build: a route's change of background, where no page of the
   game's joins the two): tilemap 'number' (NBG0 or NBG1) as 'screen' shows it now, its pages, its tile bank
   and the screen's palette, drawn at the tilemap's scroll under what it shows on the next 'frames' frames
   and weighed out from frames / (frames + 1) of each pixel's colour down. One at a time: a new one takes the
   place of one going on. The arcade never calls it */
void s32_video_fade_tilemap(int screen, int number, int frames);

/* A port's own sprites over the frame shown (the console's pause, in the game's letters): 'list' is entries
   as sprite RAM holds them (16 bytes each, 16-bit words in its order, an end command last), drawn over the
   game's in the sprites shown, for s32_video_draw_frame to mix; s32_video_overlay_end puts the game's back
   as they were */
void s32_video_overlay_sprites(const uint8_t *list, size_t size);
void s32_video_overlay_end(void);

/* Mixing elsewhere (a port that mixes the frames on its GPU: ports/sdl/gl_mixer.c): s32_video_draw_frame draws
   the layers and each screen's sprites as before, works out what each screen's mixer takes and gives it in
   s32_video_mixing until the next frame is drawn; S32_MIX_ELSEWHERE leaves the frames (s32_video_frame) as they
   were, S32_MIX_BOTH mixes them too (a port checking its mixing against the video's). S32_MIX_HERE, the default,
   mixes them and gives nothing */
typedef enum s32_mix_place
{
	S32_MIX_HERE,
	S32_MIX_ELSEWHERE,
	S32_MIX_BOTH
} s32_mix_place;
void s32_video_mix_place(s32_mix_place place);

/* The layers elsewhere too: with the mix elsewhere (or both), the text, the tilemaps, the bitmap, the backdrop and
   the faded tilemap's look are not drawn but described row by row (s32_mixing's rows), for a GPU to draw them
   from the video RAM and the tiles' pens; with the mix both, drawn as well. Off by default */
void s32_video_layers_elsewhere(bool elsewhere);

#define S32_MIX_LAYERS   8    /* the mixer's layers in its order: text, NBG0-3, the bitmap, the sprites, the backdrop */
#define S32_MIX_SPRITES  6
#define S32_MIX_BACKDROP 7

/* A layer in a screen's mixing */
typedef struct s32_mix_layer
{
	uint16_t palette_base;
	uint16_t sprite_blend;      /* the sprite groups this layer blends with, a bit each */
	uint8_t blend;              /* the layers this one blends with, a bit each */
	uint8_t index;              /* its layer, 0-7 */
	uint8_t priority;           /* the register's priority << 3 | the layer's own rank */
	uint8_t shift;              /* of the pixel, before the palette base is added */
	uint8_t offsets;            /* colour offsets 0 or 1, or none (2) */
} s32_mix_layer;

/* A layer's rows as s32_video_layers_elsewhere describes them: each row's record and, for a tilemap and the
   bitmap, its runs (the columns, from the left edge to one past the right, where its clip windows turn it on
   and off, the first run drawn when the record says so; the runs end with the first past the last column).
   The records: [3] the kind, | 16 the first run drawn, | 32 the bitmap's 8 bits a pixel; then
     S32_ROWS_TEXT      [0] its register 0x5C, [1] the screen flipped
     S32_ROWS_TILEMAP   [0] the source column at the left edge, [1] its step a pixel (a zoomed tilemap's in
                        12.20, its 'shift' 20), [2] the row's pages | bank << 14 | its line in them << 16 | shift << 24
                        (each page 7 bits: the left one's, then the right one's)
     S32_ROWS_BITMAP    [0] the row in video RAM (bytes with 8 bits a pixel, words with 4), [1] its scroll,
                        [2] its colour
     S32_ROWS_BACKDROP  [0] the colour
   A row's pixels are the layer's as video.c draws them; 'empty' the rows whose runs go back over themselves
   and draw nothing (else 0: the rows where all is transparent read as they are) */
enum { S32_ROWS_TEXT = 1, S32_ROWS_TILEMAP, S32_ROWS_BITMAP, S32_ROWS_BACKDROP };

/* The sprites elsewhere: with S32_MIX_ELSEWHERE the sprite list is not drawn into the sprite buffers but written
   down, sprite by sprite, for a GPU to draw (s32_video_sprite_ops); with S32_MIX_BOTH drawn as well. The buffers
   are still erased here, and a port's sprites over the frame (s32_video_overlay_sprites) drawn here. HERE, the
   default, draws them */
void s32_video_sprites_place(s32_mix_place place);

/* A sprite written down: 32 words, as draw_sprite works them out ('x' and 'y' its first pixel, 'x_end' and
   'y_end' one past its last, in its direction; the clip it is drawn inside and the one it leaves alone, as
   draw_sprite_list has them; 'address' its first row's first word, in its bank or in a copy of sprite RAM) */
enum
{
	S32_SPRITE_X, S32_SPRITE_X_END, S32_SPRITE_Y, S32_SPRITE_Y_END, S32_SPRITE_X_ZOOM, S32_SPRITE_Y_ZOOM,
	S32_SPRITE_ADDRESS, S32_SPRITE_BANK, S32_SPRITE_SOURCE_WIDTH, S32_SPRITE_FLAGS, S32_SPRITE_END_PEN, S32_SPRITE_COLOUR,
	S32_SPRITE_TRANSPARENT, S32_SPRITE_EXTRA, S32_SPRITE_INSIDE /* 4: left, right, top, bottom */,
	S32_SPRITE_OUTSIDE = S32_SPRITE_INSIDE + 4 /* 4 */, S32_SPRITE_TABLE = S32_SPRITE_OUTSIDE + 4 /* 8: two entries a word */,
	S32_SPRITE_WORDS = 32
};
/* its flags */
#define S32_SPRITE_LEFTWARDS 0x01    /* drawn from right to left */
#define S32_SPRITE_UPWARDS   0x02
#define S32_SPRITE_BITS8     0x04
#define S32_SPRITE_INDIRECT  0x08    /* its pens through its table */
#define S32_SPRITE_SHADOW    0x10    /* clears the top bit of the pixels it covers */
#define S32_SPRITE_FROM_RAM  0x20    /* its graphics in sprite RAM (the copy its list's draw took) */
#define S32_SPRITE_MARKS     0x40    /* writes its marks (the extra palette on) */

/* What happened to a screen's sprite buffer: filled with 'fill' (erased, 0xffff; 0 when the video was set up),
   its marks with 0 too when 'marks', or the list drawn into it: the sprites 'first' to 'first' + 'count' - 1 of
   s32_sprite_ops, in order, with the copy of sprite RAM 'ram' (-1: none taken) */
typedef enum s32_sprite_op_kind { S32_SPRITES_NONE, S32_SPRITES_ERASE, S32_SPRITES_DRAW } s32_sprite_op_kind;

typedef struct s32_sprite_op
{
	s32_sprite_op_kind kind;
	int screen;
	int buffer;
	bool marks;
	uint16_t fill;
	uint32_t first;
	uint32_t count;
	int ram;
} s32_sprite_op;

/* What was done to the sprite buffers since s32_video_sprite_ops_done, in order (an erase leaves out what came
   before it to the same buffer: those ops' kind NONE); the copies of sprite RAM are its graphics' words
   (S32_SPRITE_RAM_SIZE / 4 each, as draw_sprite reads them) */
typedef struct s32_sprite_ops
{
	const s32_sprite_op *ops;
	size_t op_count;
	const uint32_t (*sprites)[S32_SPRITE_WORDS];
	const uint32_t (*rams)[0x8000];
} s32_sprite_ops;

const s32_sprite_ops *s32_video_sprite_ops(void);
void s32_video_sprite_ops_done(void);

typedef struct s32_layer_rows
{
	uint32_t records[S32_VIDEO_HEIGHT][4];
	uint16_t runs[S32_VIDEO_HEIGHT][16];
	bool empty[S32_VIDEO_HEIGHT];
} s32_layer_rows;

/* What a screen's mixer takes. Each pixel shows the first layer down its sprite group's list that is not
   transparent there, its colour from the palette; then come the faded tilemap's look before, blending with the
   layer under it, the extra palette and ghosts, the shadow and the colour offsets, as runtime/src/video.c's
   mix_rows has them */
typedef struct s32_mixing
{
	bool mixed;                 /* worked out for the last frame drawn (else the screen's frame is as it was) */
	bool black;                 /* the screen off (its I/O chip's CNT1): its frame black, nothing else here */
	int screen;                 /* 0 the left, 1 the right */
	uint32_t frame;             /* the frames drawn: the screens of one share their layers */
	int width;                  /* the frame's columns: 320, 416 or WIDE's */
	int side;                   /* WIDE's columns at each side of the board's 320, or 0 */
	int drawn;                  /* the layers drawn this frame, a bit each (text to the bitmap) */
	const uint16_t *layers[S32_MIX_LAYERS];    /* each layer's pixels, S32_VIDEO_MAX_WIDTH a row, the sprites'
	                                              the screen's sprite buffer shown */
	const bool *empty[S32_MIX_LAYERS];         /* its rows all transparent, their pixels not read (NULL for the
	                                              sprites and the backdrop) */
	const uint16_t *palette;    /* the screen's: S32_PALETTE_ENTRIES, xBBBBBGGGGGRRRRR */
	const uint8_t *extra_marks; /* the sprite buffer's pixels' marks, S32_VIDEO_MAX_WIDTH a row (1: its colour from
	                               the extra palette where one is set, 2: a ghost); NULL with the extra palette off */
	const uint16_t *extra_palette;
	const bool *extra_set;
	int fade_index;             /* the faded tilemap's layer (s32_video_fade_tilemap), or -1 */
	int fade_weight;            /* its look before weighs this many parts of fade_parts */
	int fade_parts;
	const uint16_t *fade_pixels;    /* that look, as a layer, and the palette it had */
	const bool *fade_empty;
	const uint16_t *fade_palette;
	int blend_factor;
	int group_shift;            /* a sprite pixel's group: (pixel >> group_shift) & group_mask */
	int group_mask;
	int shadow_mask;
	int sprite_bits;
	int shadow_pen;
	int sprite_flips;           /* the sprite buffer read flipped: bit 0 across, bit 1 up and down */
	int offsets[3][3];          /* colour offsets 0 and 1 (2: none), red, green and blue */
	s32_mix_layer orders[16][8];    /* each sprite group's layers from the top down; the backdrop ends them */
	/* with the layers elsewhere (s32_video_layers_elsewhere): the layers described, else NULL (drawn here, their
	   pixels in 'layers'), and what they are drawn from */
	const s32_layer_rows *rows[S32_MIX_LAYERS];
	const s32_layer_rows *fade_rows;
	const uint8_t *video_ram;           /* S32_VIDEO_RAM_SIZE: 16-bit words in the host's order */
	const uint8_t *const *tile_pens;    /* s32_graphics' */
	uint32_t tile_count;
	/* with the sprites elsewhere (s32_video_sprites_place): the sprite buffer shown (its pixels in 'layers' not
	   drawn), and the sprite ROM's words */
	bool sprites_elsewhere;
	int sprite_buffer;
	uint32_t (*sprite_word)(uint32_t place);
	uint32_t sprite_banks;
} s32_mixing;

const s32_mixing *s32_video_mixing(int screen);

/* For tools that look at what the sprites are drawn with (the asset extractor's census): called for every
   sprite the list draws, before it is drawn, with the screen it goes to, its graphics' place in the sprite
   ROM (32-bit words, bank << 20 | offset), its size in words and rows, whether it is 8 bits a pen, whether it
   is opaque (it draws the end code, all ones at a word's edges, and goes on past it), and the pixel each pen
   puts in the sprite buffer (16 or 256 of them). NULL, the default, calls nothing. */
typedef void (*s32_sprite_observer)(int screen, uint32_t address, int words, int rows, bool bits8, bool opaque,
	const uint16_t *pixels);
extern s32_sprite_observer s32_video_sprite_observer;

/* The color (RGB555) a pixel of a screen's sprite buffer shows with its mixer's registers as they are now:
   its group's palette, without blending, shadow or color offsets */
uint16_t s32_video_sprite_pixel_color(int screen, uint16_t pixel);

/* Likewise for the tilemaps: called, when a frame is drawn, for every cell of the pages each tilemap
   (NBG0-3: 0-3) that is on shows, with its tile (bank << 13 | number) and color (the cell's 9 bits). NULL,
   the default, calls nothing. */
typedef void (*s32_tile_observer)(int tilemap, uint32_t tile, uint16_t color);
extern s32_tile_observer s32_video_tile_observer;

/* The color (RGB555) pen 'pen' of a tile drawn with color 'color' shows on tilemap 'tilemap' (0-3) of a
   screen, with its mixer's registers as they are now, without blending or color offsets */
uint16_t s32_video_tile_pen_color(int screen, int tilemap, uint16_t color, int pen);

#ifdef __cplusplus
}
#endif

#endif
