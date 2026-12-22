/**
 *    Name:        gl_mixer.c
 *    Description: a screen's frame mixed on the GPU (gl_mixer.h)
 *    Version:     0.1.6
 *    Created:     19-12-2026
 *    Modified:    22-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    One fragment shader of GLSL ES 3.00 (OpenGL ES 3) and 1.30 (OpenGL 3), which read integer textures: what
 *    s32_video_mixing gives goes up to the GPU as it is (the layers' pixels and their empty rows, the sprite
 *    buffer and its marks, the palettes, each sprite group's list of layers), and each pixel of the frame is
 *    worked out as mix_rows works it out, in integers, into the window's texture through a framebuffer of the
 *    mixer's. The layers go up once a frame, whichever screens take them.
 *
 *    The layers s32_video_layers_elsewhere describes are drawn here as well, before the mixing, by a second shader
 *    of the same GLSL: each pixel of a layer as video.c's draw_row and its pixel sources work it out, from the
 *    row's record and runs, the video RAM's words and the tiles' pens, into the layer's slice through the same
 *    framebuffer. The tiles' pens go up once; the video RAM and the rows each frame (about 200 KB, where the
 *    layers' pixels are 1.2 MB).
 *
 *    The sprites s32_video_sprites_place sends here are drawn by a third shader: what the video wrote down
 *    (s32_video_sprite_ops: the buffers erased, the lists' sprites) is done here in the same order, into the
 *    GPU's own sprite buffers, each sprite a rectangle of two triangles whose pixels work out their pen as
 *    draw_sprite_row works it out (the zoom's steps, the words up to an end code, the clips), the sprites of a
 *    list in its order (a GPU writes a draw's triangles in order). A shadow sprite, which clears the top bit of
 *    what is under it, writes a third plane instead (the mixing clears the bit where it is set); the marks go
 *    with the pixels. The sprite ROM's words go up once; the sprites each frame (128 bytes each).
 *
 *    A picture over a frame (OPTIONS > CONTROLS's keys and buttons, which the CPU draws) goes over it here too,
 *    by a fourth shader, after the mixing: its pixels that are not transparent in the frame's, as the CPU puts
 *    them over the video's frame. Nothing is read back for it (issue 78: read back each frame, CONTROLS crawled
 *    on a Raspberry Pi 4), and the picture goes up only when it changes.
 *
 *    Its textures, all arrays of 2D on units 1 to 14 (SDL's renderer draws with unit 0):
 *      layers     R16UI, a frame's size: 0-5 the text to the bitmap, 7 the backdrop, 8 the faded tilemap's look
 *                 before, 9 to 12 the sprite buffers, two a screen (6, the sprites', unused: each screen has its
 *                 own); the CPU's sprite buffer goes up into the screen's first
 *      marks      R8UI, a frame's size: the sprite buffers' marks (as the layers' 9 to 12)
 *      shadows    R8UI, a frame's size: the sprite buffers' pixels a shadow sprite was drawn over last
 *      empty      R16UI, a frame's rows: the layers empty there, a bit each (8 the faded look's)
 *      palettes   R16UI, 128 x 128: 0 and 1 the screens', 2 the faded look's, 3 and 4 the screens' extra ones
 *      extra_set  R8UI, 128 x 128: the entries of the screens' extra palettes that are set
 *      orders     RGBA16UI, 9 x 16: each screen's sprite groups' lists of layers (the palette base; the sprite
 *                 groups it blends with; blend | offsets << 8 | shift << 10; the layer), and in the ninth the list's
 *                 layers alone, 3 bits each, four a word
 *      video_ram  R16UI, 256 x 256: the video RAM's words
 *      tiles      R8UI, 2048 x 2048: the tiles' pens, 128 x 128 tiles of 16 x 16 a slice
 *      records    RGBA32UI, a row of each described layer's records (the layers' slices)
 *      runs       R16UI, 16 x 224: each described layer's rows' runs
 *      sprite_rom R32UI, 2048 x 2048: the sprite ROM's words (four banks of 1M words a slice), then for each word how
 *                 many there are from it to the first that ends a row, itself 0 (a byte for 4 bits a pen, one for 8;
 *                 two words a texel): a sprite's pixel reads it once, not every word before its own in the row
 *      sprite_ram R32UI, 256 x 128: the copies of sprite RAM's words lists took their graphics from
 *      sprites    RGBA32UI, 256 x as many rows as needed: the sprites written down, 32 a row of 8 texels each
 *      overlay    R32UI, a frame's size: the picture over the frame, its pixels 0xAARRGGBB (alpha 0: transparent)
 */
#include "gl_mixer.h"
#include "gl_functions.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIDTH  S32_VIDEO_MAX_WIDTH
#define HEIGHT S32_VIDEO_HEIGHT
#define SCREENS 2    /* (the board's: s32/machine.h's S32_SCREENS) */

#define ATTRIBUTE_CORNER 0    /* (the rectangle's corner, -1 to 1: its only vertex attribute) */

enum { SLICE_FADE = 8, SLICE_SPRITES = 9, SPRITE_BUFFERS = 2 * SCREENS, LAYER_SLICES = SLICE_SPRITES + SPRITE_BUFFERS,
	ROW_SLICES = SLICE_FADE + 1 };
enum { PALETTE_FADE = 2, PALETTE_EXTRA = 3, PALETTE_SLICES = 5 };
enum { UNIT_LAYERS = 1, UNIT_MARKS, UNIT_EMPTY, UNIT_PALETTES, UNIT_EXTRA_SET, UNIT_ORDERS, UNIT_VIDEO_RAM, UNIT_TILES,
	UNIT_RECORDS, UNIT_RUNS, UNIT_SHADOWS, UNIT_SPRITE_ROM, UNIT_SPRITE_RAM, UNIT_SPRITES, UNIT_OVERLAY };
enum { TEXTURE_LAYERS, TEXTURE_MARKS, TEXTURE_EMPTY, TEXTURE_PALETTES, TEXTURE_EXTRA_SET, TEXTURE_ORDERS,
	TEXTURE_VIDEO_RAM, TEXTURE_TILES, TEXTURE_RECORDS, TEXTURE_RUNS, TEXTURE_SHADOWS, TEXTURE_SPRITE_ROM,
	TEXTURE_SPRITE_RAM, TEXTURE_SPRITES, TEXTURE_OVERLAY, TEXTURES };    /* (units 1 to 15: OpenGL ES 3 has 16) */
enum { SPRITE_KINDS = 3 };    /* without marks, with them, shadows (write_kind) */
enum { ORDER_WIDTH = S32_MIX_LAYERS + 1 };
enum { ROM_SIDE = 2048, ROM_SLICE = ROM_SIDE * ROM_SIDE, SPRITES_ACROSS = 32 };
enum { TILES_ACROSS = 128, TILES_SLICE = TILES_ACROSS * TILES_ACROSS, TILES_SIDE = TILES_ACROSS * 16 };

/* ---- the shader ---- */

static const char vertex_source[] =
	"in vec2 corner;\n"
	"void main()\n"
	"{\n"
	"	gl_Position = vec4(corner, 0.0, 1.0);\n"
	"}\n";

/* runtime/src/video.c's top_layer, palette_color_in and mix_rows, a pixel at a time: 'place' is the frame's
   rectangle's corner in the texture (its first row at the texture's row 'place.y': a framebuffer's rows go
   up from its first), 'first' the frame's column at its left */
static const char fragment_source[] =
	"uniform usampler2DArray layers;\n"
	"uniform usampler2DArray marks;\n"
	"uniform usampler2DArray shadows;\n"
	"uniform int sprite_buffer;\n"    /* the sprite buffer's slice (of the marks and the shadows; of the layers +9) */
	"uniform int shadowed;\n"
	"uniform usampler2DArray empty;\n"
	"uniform usampler2DArray palettes;\n"
	"uniform usampler2DArray extra_set;\n"
	"uniform usampler2DArray orders;\n"
	"uniform ivec2 place;\n"
	"uniform int first;\n"
	"uniform int screen;\n"
	"uniform int last_column;\n"
	"uniform ivec2 flips;\n"
	"uniform int group_shift;\n"
	"uniform int group_mask;\n"
	"uniform int shadow_mask;\n"
	"uniform int sprite_bits;\n"
	"uniform int shadow_pen;\n"
	"uniform int blend_factor;\n"
	"uniform ivec3 offsets[3];\n"
	"uniform ivec3 fade;\n"    /* the faded tilemap's layer (-1: none), its look's weight, the parts */
	"uniform int extra_used;\n"
	"uniform int swap_red_blue;\n"
	"out vec4 colour;\n"
	"int x;\n"
	"int y;\n"
	"int sprite_pixel;\n"
	"int group;\n"
	"int empty_here;\n"    /* the layers empty in this row, a bit each, and the group's layers, 3 bits each: read once */
	"int order_here;\n"
	"uvec4 entry_at(int k)\n"
	"{\n"
	"	return texelFetch(orders, ivec3(k, group, screen), 0);\n"
	"}\n"
	"int layer_of(uvec4 entry)\n"
	"{\n"
	"	return int(entry.w & 7u);\n"
	"}\n"
	"int blend_of(uvec4 entry)\n"
	"{\n"
	"	return int(entry.z & 255u);\n"
	"}\n"
	/* a layer's pixel here, the faded tilemap's look before in its place for 'before' */
	"int layer_pixel(int index, bool before)\n"
	"{\n"
	"	int slice = before && index == fade.x ? 8 : index;\n"
	"	if (slice != 7 && ((empty_here >> slice) & 1) != 0)\n"
	"		return 0;\n"
	"	return int(texelFetch(layers, ivec3(x, y, slice), 0).r);\n"
	"}\n"
	/* the first layer down the group's list from 'start' that is not transparent here; the backdrop always is */
	"int top_layer(int start, bool before, out int pixel, inout int shadow)\n"
	"{\n"
	"	pixel = 0;\n"
	"	for (int k = start; k < 8; k++)\n"
	"	{\n"
	"		int index = (order_here >> (3 * k)) & 7;\n"
	"		if (index != 6)\n"
	"		{\n"
	"			pixel = layer_pixel(index, before) & 0x1fff;\n"
	"			if (pixel != 0 || index == 7)\n"
	"				return k;\n"
	"			continue;\n"
	"		}\n"
	"		pixel = sprite_pixel;\n"
	"		shadow = ~sprite_pixel & shadow_mask;\n"
	"		if ((sprite_pixel & 0x7fff) != 0x7fff)\n"
	"		{\n"
	"			pixel = sprite_pixel & sprite_bits;\n"
	"			if ((pixel & 0x7ffe) != shadow_pen)\n"
	"				return k;\n"
	"			shadow = 1;\n"
	"		}\n"
	"	}\n"
	"	return 7;\n"
	"}\n"
	"int palette_index(uvec4 entry, int pixel)\n"
	"{\n"
	"	return (int(entry.x) + ((pixel >> int((entry.z >> 10u) & 3u)) & 0xfff0) + (pixel & 0x0f)) & 0x3fff;\n"
	"}\n"
	"int colour_at(int slice, int index)\n"
	"{\n"
	"	return int(texelFetch(palettes, ivec3(index & 127, index >> 7, slice), 0).r);\n"
	"}\n"
	"ivec3 channels(int value, uvec4 entry)\n"
	"{\n"
	"	return ivec3(value & 31, (value >> 5) & 31, (value >> 10) & 31) + offsets[int((entry.z >> 8u) & 3u)];\n"
	"}\n"
	/* a / parts as C has it: towards 0 */
	"ivec3 divided(ivec3 a, int parts)\n"
	"{\n"
	"	return sign(a) * (abs(a) / parts);\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	ivec2 at = ivec2(gl_FragCoord.xy) - place;\n"
	"	x = first + at.x;\n"
	"	y = at.y;\n"
	"	int sprite_x = flips.x != 0 ? last_column - x : x;\n"
	"	int sprite_y = flips.y != 0 ? 223 - y : y;\n"
	"	sprite_pixel = int(texelFetch(layers, ivec3(sprite_x, sprite_y, 9 + sprite_buffer), 0).r);\n"
	"	if (shadowed != 0 && texelFetch(shadows, ivec3(sprite_x, sprite_y, sprite_buffer), 0).r != 0u)\n"
	"		sprite_pixel &= 0x7fff;\n"
	"	group = (sprite_pixel >> group_shift) & group_mask;\n"
	"	empty_here = int(texelFetch(empty, ivec3(y, 0, 0), 0).r);\n"
	"	uvec4 list = entry_at(8);\n"
	"	order_here = int(list.x) | int(list.y) << 12;\n"
	"	int shadow = 0;\n"
	"	int pixel;\n"
	"	int k = top_layer(0, false, pixel, shadow);\n"
	"	uvec4 top = entry_at(k);\n"
	"	int index = palette_index(top, pixel);\n"
	"	int value = colour_at(screen, index);\n"
	"	int marked = 0;\n"
	"	if (extra_used != 0 && layer_of(top) == 6)\n"
	"		marked = int(texelFetch(marks, ivec3(sprite_x, sprite_y, sprite_buffer), 0).r);\n"
	"	if ((marked & 1) != 0 && texelFetch(extra_set, ivec3(index & 127, index >> 7, screen), 0).r != 0u)\n"
	"		value = colour_at(3 + screen, index);\n"
	"	ivec3 rgb = channels(value, top);\n"
	"	if (fade.x >= 0)\n"
	"	{\n"
	"		int old_pixel;\n"
	"		int old_shadow = 0;\n"
	"		uvec4 old = entry_at(top_layer(0, true, old_pixel, old_shadow));\n"
	"		if (layer_of(old) == fade.x || layer_of(top) == fade.x)\n"
	"		{\n"
	"			int old_value = colour_at(layer_of(old) == fade.x ? 2 : screen, palette_index(old, old_pixel));\n"
	"			rgb = divided(rgb * (fade.z - fade.y) + channels(old_value, old) * fade.y, fade.z);\n"
	"		}\n"
	"	}\n"
	"	if (blend_of(top) != 0)\n"
	"	{\n"
	"		int below;\n"
	"		uvec4 second = entry_at(top_layer(k + 1, false, below, shadow));\n"
	"		if (((blend_of(top) >> layer_of(second)) & 1) != 0\n"
	"			&& (layer_of(second) != 6 || ((int(top.y) >> group) & 1) != 0))\n"
	"			rgb = (rgb * (7 - blend_factor)\n"
	"				+ channels(colour_at(screen, palette_index(second, below)), second) * (blend_factor + 1)) >> 3;\n"
	"	}\n"
	"	if ((marked & 2) != 0)\n"
	"	{\n"
	"		int below;\n"
	"		int ignored = 0;\n"
	"		uvec4 second = entry_at(top_layer(k + 1, false, below, ignored));\n"
	"		rgb = divided(rgb + channels(colour_at(screen, palette_index(second, below)), second), 2);\n"
	"	}\n"
	"	if (shadow != 0)\n"
	"		rgb = rgb >> 1;\n"
	"	rgb = clamp(rgb, 0, 31);\n"
	"	vec3 shown = vec3(rgb * 8) / 255.0;\n"
	"	colour = vec4(swap_red_blue != 0 ? shown.bgr : shown, 1.0);\n"
	"}\n";

/* runtime/src/video.c's draw_row and its pixel sources (zoomed_pixel, scrolled_pixel, text_pixel, bitmap_pixel,
   page_pixel, tile_pen) and draw_backdrop's rows, a pixel at a time, from the row's record and runs in the
   layer's slice (runtime/include/s32/video.h's s32_layer_rows); the frame's first column is its left edge, and
   'right' its last */
static const char layer_source[] =
	"uniform usampler2DArray video_ram;\n"
	"uniform usampler2DArray tiles;\n"
	"uniform usampler2DArray records;\n"
	"uniform usampler2DArray runs;\n"
	"uniform int slice;\n"
	"uniform int right;\n"
	"uniform int side;\n"
	"uniform int tile_count;\n"
	"out uvec4 result;\n"
	"uint word_at(uint index)\n"
	"{\n"
	"	index &= 0xffffu;\n"
	"	return texelFetch(video_ram, ivec3(int(index & 255u), int(index >> 8u), 0), 0).r;\n"
	"}\n"
	/* (the byte at an even address a word's low one) */
	"uint byte_at(uint address)\n"
	"{\n"
	"	uint word = word_at(address >> 1u);\n"
	"	return (address & 1u) != 0u ? word >> 8u : word & 255u;\n"
	"}\n"
	"uint tile_pen(uint tile, uint x, uint y)\n"
	"{\n"
	"	tile %= uint(tile_count);\n"
	"	return texelFetch(tiles, ivec3(int((tile & 127u) * 16u + x), int(((tile >> 7u) & 127u) * 16u + y),\n"
	"		int(tile >> 14u)), 0).r;\n"
	"}\n"
	"uint page_pixel(uint page, uint bank, uint y, uint x)\n"
	"{\n"
	"	uint cell = word_at(page << 9u | (y >> 4u) << 5u | (x >> 4u));\n"
	"	uint tile = bank << 13u | (cell & 0x1fffu);\n"
	"	uint column = (cell & 0x4000u) != 0u ? 15u - (x & 15u) : x & 15u;\n"
	"	uint line = (cell & 0x8000u) != 0u ? 15u - (y & 15u) : y & 15u;\n"
	"	uint pen = tile_pen(tile, column, line);\n"
	"	return pen != 0u ? ((cell >> 4u) & 0x1ffu) << 4u | pen : 0u;\n"
	"}\n"
	"uint text_pixel(uint control, uint y, uint x)\n"
	"{\n"
	"	uint cell = word_at(((control >> 4u) & 0x1fu) << 11u | (y >> 3u) << 6u | (x >> 3u));\n"
	"	uint character = (control & 7u) << 9u | (cell & 0x1ffu);\n"
	"	uint value = byte_at(character * 32u + (y & 7u) * 4u + (x & 7u) / 2u);\n"
	"	uint pen = (x & 1u) != 0u ? value & 15u : value >> 4u;\n"
	"	return pen != 0u ? ((cell >> 9u) & 0x7fu) << 4u | pen : 0u;\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	int x = int(gl_FragCoord.x);\n"
	"	int y = int(gl_FragCoord.y);\n"
	"	uvec4 record = texelFetch(records, ivec3(y, 0, slice), 0);\n"
	"	uint kind = record.w & 15u;\n"
	"	uint pixel = 0u;\n"
	"	if (kind == 4u)\n"
	"		pixel = record.x;\n"
	"	else if (kind == 1u)\n"
	"	{\n"
	"		int column = x - side;\n"
	"		if (side == 0 || (column >= 0 && column < 320))\n"
	"			pixel = record.y != 0u ? text_pixel(record.x, uint(255 - y), uint(511 - column))\n"
	"				: text_pixel(record.x, uint(y), uint(column));\n"
	"	}\n"
	"	else\n"
	"	{\n"
	/* the last run over the column says whether it is drawn: the runs alternate from the record's first; a row of
	   one run (draw_layer marks it) is all as its first */
	"		bool drawn = (record.w & 16u) != 0u;\n"
	"		bool shown = drawn;\n"
	"		if ((record.w & 0x80000000u) == 0u)\n"
	"		{\n"
	"			int from = int(texelFetch(runs, ivec3(0, y, slice), 0).r);\n"
	"			shown = false;\n"
	"			for (int k = 1; k < 16; k++)\n"
	"			{\n"
	"				int to = int(texelFetch(runs, ivec3(k, y, slice), 0).r);\n"
	"				if (x >= from && x < to)\n"
	"					shown = drawn;\n"
	"				if (to > right)\n"
	"					break;\n"
	"				drawn = !drawn;\n"
	"				from = to;\n"
	"			}\n"
	"		}\n"
	"		if (shown && kind == 2u)\n"
	"		{\n"
	"			uint source = (record.x + record.y * uint(x - side)) >> (record.z >> 24u);\n"
	"			uint page = (record.z >> (((source >> 9u) & 1u) * 7u)) & 127u;\n"
	"			pixel = page_pixel(page, (record.z >> 14u) & 3u, (record.z >> 16u) & 255u, source & 511u);\n"
	"		}\n"
	"		else if (shown)\n"
	"		{\n"
	"			uint column = uint(x - side + int(record.y)) & 511u;\n"
	"			uint value;\n"
	"			if ((record.w & 32u) != 0u)\n"
	"			{\n"
	"				value = byte_at(record.x + column) + record.z;\n"
	"				pixel = (value & 255u) != 0u ? value : 0u;\n"
	"			}\n"
	"			else\n"
	"			{\n"
	"				value = ((word_at(record.x + column / 4u) >> (4u * (column & 3u))) & 15u) + record.z;\n"
	"				pixel = (value & 15u) != 0u ? value : 0u;\n"
	"			}\n"
	"		}\n"
	"	}\n"
	"	result = uvec4(pixel & 0xffffu, 0u, 0u, 0u);\n"
	"}\n";

/* A sprite's rectangle: its corners (x and y from -1 to 1) and its number in the sprites' texture; its words
   (s32/video.h's S32_SPRITE_*) handed to its pixels */
static const char sprite_vertex_source[] =
	"in vec3 corner;\n"
	"uniform usampler2DArray sprites;\n"
	"flat out uvec4 r0, r1, r2, r3, r4, r5, r6, r7;\n"
	"void main()\n"
	"{\n"
	"	int number = int(corner.z);\n"
	"	ivec3 at = ivec3((number & 31) * 8, number >> 5, 0);\n"
	"	r0 = texelFetch(sprites, at, 0);\n"
	"	r1 = texelFetch(sprites, at + ivec3(1, 0, 0), 0);\n"
	"	r2 = texelFetch(sprites, at + ivec3(2, 0, 0), 0);\n"
	"	r3 = texelFetch(sprites, at + ivec3(3, 0, 0), 0);\n"
	"	r4 = texelFetch(sprites, at + ivec3(4, 0, 0), 0);\n"
	"	r5 = texelFetch(sprites, at + ivec3(5, 0, 0), 0);\n"
	"	r6 = texelFetch(sprites, at + ivec3(6, 0, 0), 0);\n"
	"	r7 = texelFetch(sprites, at + ivec3(7, 0, 0), 0);\n"
	"	gl_Position = vec4(corner.xy, 0.0, 1.0);\n"
	"}\n";

/* runtime/src/video.c's draw_sprite_row and put_sprite_pixel, a pixel at a time: the pixel's column and row in the
   sprite, the pen the zoom's steps take there, the words before it read for an end code, then the pen's pixel
   into the buffer, its marks and its shadow (the draw buffers a sprite does not write left out). The words:
   r0 x, x_end, y, y_end; r1 the zooms, the address, the bank; r2 the source's width, the flags, the end pen, the
   colour; r3 the transparent bits, the marks, the inside clip's left and right; r4 its top and bottom, the outside
   one's left and right; r5 its top and bottom, then the table's 16 entries to r7.y, two a word */
static const char sprite_source[] =
	"#ifdef GL_ES\n"
	"#define OUTPUT(n) layout(location = n) out\n"
	"#else\n"
	"#define OUTPUT(n) out\n"
	"#endif\n"
	"uniform usampler2DArray sprite_rom;\n"
	"uniform usampler2DArray sprite_ram;\n"
	"uniform int ram_slice;\n"
	"uniform int ends_slice;\n"
	"flat in uvec4 r0, r1, r2, r3, r4, r5, r6, r7;\n"
	"OUTPUT(0) uvec4 pixel_out;\n"
	"OUTPUT(1) uvec4 marks_out;\n"
	"OUTPUT(2) uvec4 shadow_out;\n"
	"int signed_word(uint value)\n"
	"{\n"
	"	return value >= 0x80000000u ? -int(~value) - 1 : int(value);\n"
	"}\n"
	"uint graphics(bool from_ram, uint bank, uint index)\n"
	"{\n"
	"	if (from_ram)\n"
	"	{\n"
	"		index &= 0x7fffu;\n"
	"		return texelFetch(sprite_ram, ivec3(int(index & 255u), int(index >> 8u), ram_slice), 0).r;\n"
	"	}\n"
	"	uint place = (bank << 20u) | (index & 0xfffffu);\n"
	"	return texelFetch(sprite_rom, ivec3(int(place & 2047u), int((place >> 11u) & 2047u), int(place >> 22u)), 0).r;\n"
	"}\n"
	/* a ROM word's count to the first that ends a row (upload_sprite_rom) */
	"uint words_to_end(uint bank, uint index, bool bits8)\n"
	"{\n"
	"	uint place = (bank << 20u) | (index & 0xfffffu);\n"
	"	uint half_place = place >> 1u;\n"
	"	uint counts = texelFetch(sprite_rom, ivec3(int(half_place & 2047u), int((half_place >> 11u) & 2047u),\n"
	"		ends_slice + int(half_place >> 22u)), 0).r;\n"
	"	return (counts >> ((place & 1u) * 16u + (bits8 ? 8u : 0u))) & 255u;\n"
	"}\n"
	"uint table_entry(uint entry)\n"
	"{\n"
	"	uint word_number = entry >> 1u;\n"
	"	uvec4 words = word_number < 2u ? uvec4(r5.zw, 0u, 0u) : (word_number < 6u ? r6 : uvec4(r7.xy, 0u, 0u));\n"
	"	uint place = word_number < 2u ? word_number : (word_number < 6u ? word_number - 2u : word_number - 6u);\n"
	"	uint word = place == 0u ? words.x : (place == 1u ? words.y : (place == 2u ? words.z : words.w));\n"
	"	return (word >> (16u * (entry & 1u))) & 0xffffu;\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	int x = int(gl_FragCoord.x);\n"
	"	int y = int(gl_FragCoord.y);\n"
	"	uint flags = r2.y;\n"
	"	bool leftwards = (flags & 1u) != 0u;\n"
	"	bool upwards = (flags & 2u) != 0u;\n"
	"	bool bits8 = (flags & 4u) != 0u;\n"
	"	bool indirect = (flags & 8u) != 0u;\n"
	"	bool from_ram = (flags & 32u) != 0u;\n"
	"	int first_x = signed_word(r0.x);\n"
	"	int first_y = signed_word(r0.z);\n"
	"	if (x < signed_word(r3.z) || x > signed_word(r3.w) || y < signed_word(r4.x) || y > signed_word(r4.y))\n"
	"		discard;\n"
	"	if (y >= signed_word(r5.x) && y <= signed_word(r5.y) && x >= signed_word(r4.z) && x <= signed_word(r4.w))\n"
	"		discard;\n"
	"	int column = leftwards ? first_x - x : x - first_x;\n"
	"	int row = upwards ? first_y - y : y - first_y;\n"
	"	int columns = leftwards ? first_x - signed_word(r0.y) : signed_word(r0.y) - first_x;\n"
	"	int rows = upwards ? first_y - signed_word(r0.w) : signed_word(r0.w) - first_y;\n"
	"	if (column < 0 || column >= columns || row < 0 || row >= rows)\n"
	"		discard;\n"
	/* the zooms' steps, 16.16, up to the pixel: column * x_zoom >> 16 in 32 bits */
	"	uint steps_across = uint(column) * (r1.x >> 16u) + ((uint(column) * (r1.x & 0xffffu)) >> 16u);\n"
	"	uint steps_down = uint(row) * (r1.y >> 16u) + ((uint(row) * (r1.y & 0xffffu)) >> 16u);\n"
	"	uint address = r1.z + r2.x * steps_down;\n"
	"	uint bits = bits8 ? 8u : 4u;\n"
	"	uint pens = 32u / bits;\n"
	"	uint pen_mask = (1u << bits) - 1u;\n"
	"	uint word_number = steps_across / pens;\n"
	"	uint index = steps_across % pens;\n"
	"	uint end_pen = r2.z;\n"
	"	if (end_pen != 0u && word_number != 0u)\n"
	"	{\n"
	"		if (!from_ram)\n"
	"		{\n"
	"			if (words_to_end(r1.w, address, bits8) < word_number)\n"
	"				discard;\n"
	"		}\n"
	"		else\n"
	"			for (uint before = 0u; before < word_number; before++)\n"
	"				if ((graphics(from_ram, r1.w, address + before) & pen_mask) == pen_mask)\n"
	"					discard;\n"
	"	}\n"
	"	uint word = graphics(from_ram, r1.w, address + word_number);\n"
	"	uint pen = (word >> (32u - bits * (index + 1u))) & pen_mask;\n"
	"	if (pen == ((index == 0u || index == pens - 1u) ? end_pen : 0u))\n"
	"		discard;\n"
	"	uint pixel;\n"
	"	if (!indirect)\n"
	"	{\n"
	"		if (pen == 0u)\n"
	"			discard;\n"
	"		pixel = r2.w | pen;\n"
	"	}\n"
	"	else\n"
	"	{\n"
	"		pixel = bits8 ? table_entry(pen >> 4u) | (pen & 15u) : table_entry(pen);\n"
	"		if ((pixel & r3.x) == r3.x)\n"
	"			discard;\n"
	"	}\n"
	"	pixel_out = uvec4(pixel & 0xffffu, 0u, 0u, 0u);\n"
	"	marks_out = uvec4(r3.y, 0u, 0u, 0u);\n"
	"	shadow_out = uvec4((flags & 16u) != 0u ? 1u : 0u, 0u, 0u, 0u);\n"
	"}\n";

/* A picture over the frame: its pixels (0xAARRGGBB, the frame's first row at the texture's row 'place.y', as the
   mixer's) where they are not transparent (alpha 0), the frame left as it is under those that are */
static const char overlay_source[] =
	"uniform usampler2DArray overlay;\n"
	"uniform ivec2 place;\n"
	"uniform int swap_red_blue;\n"
	"out vec4 colour;\n"
	"void main()\n"
	"{\n"
	"	uint pixel = texelFetch(overlay, ivec3(ivec2(gl_FragCoord.xy) - place, 0), 0).r;\n"
	"	if ((pixel >> 24u) == 0u)\n"
	"		discard;\n"
	"	vec3 shown = vec3((uvec3(pixel) >> uvec3(16u, 8u, 0u)) & 255u) / 255.0;\n"
	"	colour = vec4(swap_red_blue != 0 ? shown.bgr : shown, 1.0);\n"
	"}\n";

static const GLfloat rectangle_corners[] = { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };

static struct
{
	bool tried;
	bool ready;
	bool swap_red_blue;    /* (SDL's GLES 2 keeps an ARGB texture's bytes as RGBA, its own shader swapping them) */
	GLuint program;
	GLuint framebuffer;
	GLuint textures[TEXTURES];
	GLuint checked;        /* the window's texture the framebuffer was found complete with */
	bool layers_up;
	uint32_t layers_frame; /* the frame whose layers are up */
	GLint place, first, screen, last_column, flips, group_shift, group_mask, shadow_mask, sprite_bits, shadow_pen,
		blend_factor, offsets, fade, extra_used, swap;
	bool draws_layers;     /* the layers' shader built, and the tiles' texture within GL's sizes */
	GLuint layer_program;
	GLint slice, right, side, tile_count;
	bool slices_checked;   /* the framebuffer found complete with a layer's slice */
	const uint8_t *const *tile_pens;    /* the pens up, and how many tiles */
	uint32_t tiles_up;
	bool draws_sprites;    /* the sprites' shader built */
	GLuint sprite_program, sprite_framebuffer;
	GLint ram_slice, ends_slice;
	int rom_slices;        /* the sprite ROM's slices of words, before those of its rows' ends */
	uint16_t empty_rows[HEIGHT];        /* the layers empty in each row, a bit each */
	void (GL_API *colour_mask)(GLuint number, GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha);
	bool sprites_checked;  /* the sprites' framebuffer found complete */
	uint32_t (*sprite_word)(uint32_t place);    /* the sprite ROM up, and its banks */
	uint32_t sprite_banks;
	const uint8_t *const *sprite_tiles;         /* (the graphics the ROM went up with) */
	int sprite_rows;       /* the sprites' texture's rows, and the copies of sprite RAM's slices */
	int ram_slices;
	GLfloat *corners;      /* the sprites' rectangles, 6 corners of x, y and the sprite's number each */
	size_t corner_room;
	GLint sprite_buffer, shadowed;
	GLuint overlay_program;    /* the pictures over the frame's shader (0: not built) */
	GLint overlay_place, overlay_swap;
} gl;

static GLuint compile(GLenum kind, const char *version, const char *source, const char *what)
{
	const GLchar *const parts[2] = { version, source };
	const GLuint shader = glCreateShader(kind);
	GLint compiled = 0;

	glShaderSource(shader, 2, parts, NULL);
	glCompileShader(shader);
	glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
	if (!compiled)
	{
		char log[2048] = "";

		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		fprintf(stderr, "gl: the %s's %s shader does not build: %s\n", what, kind == GL_VERTEX_SHADER ? "vertex" : "fragment",
			log);
		glDeleteShader(shader);
		return 0;
	}
	return shader;
}

/* OpenGL 3's glBindFragDataLocation (GLSL 1.30 has no layout for a fragment shader's outputs; OpenGL ES 3's
   GLSL has, and no such function) */
static void (GL_API *bind_frag_data_location)(GLuint program, GLuint number, const GLchar *name);

/* What masks one of a framebuffer's attachments (OpenGL 3's glColorMaski; in OpenGL ES 3 an extension's), or NULL */
static void (GL_API *colour_mask_function(bool es))(GLuint, GLboolean, GLboolean, GLboolean, GLboolean)
{
	const char *const extensions = es ? (const char *)glGetString(GL_EXTENSIONS) : NULL;
	const char *name = es ? NULL : "glColorMaski";
	void (GL_API *function)(GLuint, GLboolean, GLboolean, GLboolean, GLboolean) = NULL;

	if (extensions && strstr(extensions, "GL_OES_draw_buffers_indexed"))
		name = "glColorMaskiOES";
	else if (extensions && strstr(extensions, "GL_EXT_draw_buffers_indexed"))
		name = "glColorMaskiEXT";
	if (name)
		*(void **)&function = (void *)SDL_GL_GetProcAddress(name);
	return function;
}

/* A program of 'vertex_text' and 'fragment_text', or 0; the fragment shader's 'outputs' (NULL-ended) numbered
   from 0 on OpenGL */
static GLuint build(const char *version, const char *vertex_text, const char *fragment_text, const char *const *outputs,
	const char *what)
{
	const GLuint vertex = compile(GL_VERTEX_SHADER, version, vertex_text, what);
	const GLuint fragment = vertex ? compile(GL_FRAGMENT_SHADER, version, fragment_text, what) : 0;
	GLuint program;
	GLint linked = 0;

	if (!fragment)
	{
		if (vertex)
			glDeleteShader(vertex);
		return 0;
	}
	program = glCreateProgram();
	glAttachShader(program, vertex);
	glAttachShader(program, fragment);
	glBindAttribLocation(program, ATTRIBUTE_CORNER, "corner");
	for (GLuint number = 0; outputs && outputs[number] && bind_frag_data_location; number++)
		bind_frag_data_location(program, number, outputs[number]);
	glLinkProgram(program);
	glDeleteShader(vertex);
	glDeleteShader(fragment);
	glGetProgramiv(program, GL_LINK_STATUS, &linked);
	if (!linked)
	{
		char log[2048] = "";

		glGetProgramInfoLog(program, sizeof(log), NULL, log);
		fprintf(stderr, "gl: the %s's shader does not link: %s\n", what, log);
		return 0;
	}
	return program;
}

static GLuint make_array(int unit, GLint format, GLenum layout, GLenum type, int width, int height, int depth)
{
	GLuint texture = 0;

	glGenTextures(1, &texture);
	glActiveTexture(GL_TEXTURE0 + (GLenum)unit);
	glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 0);
	glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, format, width, height, depth, 0, layout, type, NULL);
	return texture;
}

static const char *const sprite_outputs[] = { "pixel_out", "marks_out", "shadow_out", NULL };

bool gl_mixer_open(SDL_Renderer *renderer)
{
	static const char es_version[] =
		"#version 300 es\n"
		"precision highp float;\n"
		"precision highp int;\n"
		"precision highp usampler2DArray;\n";
	const char *const name = SDL_GetRendererName(renderer);
	const bool es = name && strcmp(name, "opengles2") == 0;
	const char *const version = es ? es_version : "#version 130\n";
	GLint program = 0, active = 0, most_size = 0, most_slices = 0;

	if (gl.tried)
		return gl.ready;
	gl.tried = true;
	if (!name || (!es && strcmp(name, "opengl") != 0))
	{
		fprintf(stderr, "gl: the frames mixed by the CPU (the renderer %s)\n", name ? name : "none");
		return false;
	}
	if (!gl_load_functions_3())
	{
		fprintf(stderr, "gl: the frames mixed by the CPU (the renderer's GL lacks OpenGL 3's functions)\n");
		return false;
	}
	SDL_FlushRenderer(renderer);    /* (its context the current one) */
	gl.program = build(version, vertex_source, fragment_source, NULL, "mixer");
	if (!gl.program)
	{
		fprintf(stderr, "gl: the frames mixed by the CPU (%s)\n", (const char *)glGetString(GL_VERSION));
		return false;
	}
	gl.place = glGetUniformLocation(gl.program, "place");
	gl.first = glGetUniformLocation(gl.program, "first");
	gl.screen = glGetUniformLocation(gl.program, "screen");
	gl.last_column = glGetUniformLocation(gl.program, "last_column");
	gl.flips = glGetUniformLocation(gl.program, "flips");
	gl.group_shift = glGetUniformLocation(gl.program, "group_shift");
	gl.group_mask = glGetUniformLocation(gl.program, "group_mask");
	gl.shadow_mask = glGetUniformLocation(gl.program, "shadow_mask");
	gl.sprite_bits = glGetUniformLocation(gl.program, "sprite_bits");
	gl.shadow_pen = glGetUniformLocation(gl.program, "shadow_pen");
	gl.blend_factor = glGetUniformLocation(gl.program, "blend_factor");
	gl.offsets = glGetUniformLocation(gl.program, "offsets");
	gl.fade = glGetUniformLocation(gl.program, "fade");
	gl.extra_used = glGetUniformLocation(gl.program, "extra_used");
	gl.swap = glGetUniformLocation(gl.program, "swap_red_blue");

	glGetIntegerv(GL_CURRENT_PROGRAM, &program);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
	glUseProgram(gl.program);
	glUniform1i(glGetUniformLocation(gl.program, "layers"), UNIT_LAYERS);
	glUniform1i(glGetUniformLocation(gl.program, "marks"), UNIT_MARKS);
	glUniform1i(glGetUniformLocation(gl.program, "empty"), UNIT_EMPTY);
	glUniform1i(glGetUniformLocation(gl.program, "palettes"), UNIT_PALETTES);
	glUniform1i(glGetUniformLocation(gl.program, "extra_set"), UNIT_EXTRA_SET);
	glUniform1i(glGetUniformLocation(gl.program, "orders"), UNIT_ORDERS);
	glUniform1i(glGetUniformLocation(gl.program, "shadows"), UNIT_SHADOWS);
	gl.sprite_buffer = glGetUniformLocation(gl.program, "sprite_buffer");
	gl.shadowed = glGetUniformLocation(gl.program, "shadowed");
	gl.textures[TEXTURE_LAYERS] = make_array(UNIT_LAYERS, GL_R16UI, GL_RED_INTEGER, GL_UNSIGNED_SHORT, WIDTH, HEIGHT,
		LAYER_SLICES);
	gl.textures[TEXTURE_MARKS] = make_array(UNIT_MARKS, GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, WIDTH, HEIGHT,
		SPRITE_BUFFERS);
	gl.textures[TEXTURE_SHADOWS] = make_array(UNIT_SHADOWS, GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, WIDTH, HEIGHT,
		SPRITE_BUFFERS);
	gl.textures[TEXTURE_EMPTY] = make_array(UNIT_EMPTY, GL_R16UI, GL_RED_INTEGER, GL_UNSIGNED_SHORT, HEIGHT, 1, 1);
	gl.textures[TEXTURE_PALETTES] = make_array(UNIT_PALETTES, GL_R16UI, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 128, 128,
		PALETTE_SLICES);
	gl.textures[TEXTURE_EXTRA_SET] = make_array(UNIT_EXTRA_SET, GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, 128, 128,
		SCREENS);
	gl.textures[TEXTURE_ORDERS] = make_array(UNIT_ORDERS, GL_RGBA16UI, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT, ORDER_WIDTH, 16,
		SCREENS);

	/* the layers' shader, and its textures but the tiles' (made with the first frame's tiles) */
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &most_size);
	glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &most_slices);
	gl.layer_program = most_size >= TILES_SIDE ? build(version, vertex_source, layer_source, NULL, "layers' drawing") : 0;
	if (gl.layer_program)
	{
		gl.slice = glGetUniformLocation(gl.layer_program, "slice");
		gl.right = glGetUniformLocation(gl.layer_program, "right");
		gl.side = glGetUniformLocation(gl.layer_program, "side");
		gl.tile_count = glGetUniformLocation(gl.layer_program, "tile_count");
		glUseProgram(gl.layer_program);
		glUniform1i(glGetUniformLocation(gl.layer_program, "video_ram"), UNIT_VIDEO_RAM);
		glUniform1i(glGetUniformLocation(gl.layer_program, "tiles"), UNIT_TILES);
		glUniform1i(glGetUniformLocation(gl.layer_program, "records"), UNIT_RECORDS);
		glUniform1i(glGetUniformLocation(gl.layer_program, "runs"), UNIT_RUNS);
		gl.textures[TEXTURE_VIDEO_RAM] = make_array(UNIT_VIDEO_RAM, GL_R16UI, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 256, 256, 1);
		gl.textures[TEXTURE_RECORDS] = make_array(UNIT_RECORDS, GL_RGBA32UI, GL_RGBA_INTEGER, GL_UNSIGNED_INT, HEIGHT, 1,
			ROW_SLICES);
		gl.textures[TEXTURE_RUNS] = make_array(UNIT_RUNS, GL_R16UI, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 16, HEIGHT,
			ROW_SLICES);
		gl.draws_layers = most_slices >= 2;    /* (the tiles' 0x8000, two slices) */
	}
	else
		fprintf(stderr, "gl: the layers drawn by the CPU (the most a texture's side: %d)\n", most_size);

	/* the sprites' shader, and its textures but the ROM's (made with the first frame's graphics) */
	if (!es)
		*(void **)&bind_frag_data_location = (void *)SDL_GL_GetProcAddress("glBindFragDataLocation");
	gl.sprite_program = most_size >= ROM_SIDE && (es || bind_frag_data_location)
		? build(version, sprite_vertex_source, sprite_source, sprite_outputs, "sprites' drawing") : 0;
	if (gl.sprite_program)
	{
		gl.ram_slice = glGetUniformLocation(gl.sprite_program, "ram_slice");
		gl.ends_slice = glGetUniformLocation(gl.sprite_program, "ends_slice");
		gl.colour_mask = colour_mask_function(es);
		glUseProgram(gl.sprite_program);
		glUniform1i(glGetUniformLocation(gl.sprite_program, "sprite_rom"), UNIT_SPRITE_ROM);
		glUniform1i(glGetUniformLocation(gl.sprite_program, "sprite_ram"), UNIT_SPRITE_RAM);
		glUniform1i(glGetUniformLocation(gl.sprite_program, "sprites"), UNIT_SPRITES);
		gl.textures[TEXTURE_SPRITE_RAM] = make_array(UNIT_SPRITE_RAM, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, 256, 128, 1);
		gl.ram_slices = 1;
		gl.textures[TEXTURE_SPRITES] = make_array(UNIT_SPRITES, GL_RGBA32UI, GL_RGBA_INTEGER, GL_UNSIGNED_INT,
			SPRITES_ACROSS * 8, 64, 1);
		gl.sprite_rows = 64;
		glGenFramebuffers(1, &gl.sprite_framebuffer);
		gl.draws_sprites = true;
	}
	else
		fprintf(stderr, "gl: the sprites drawn by the CPU (the most a texture's side: %d)\n", most_size);

	/* the pictures over the frame's shader, and its texture */
	gl.overlay_program = build(version, vertex_source, overlay_source, NULL, "pictures over the frame");
	if (gl.overlay_program)
	{
		gl.overlay_place = glGetUniformLocation(gl.overlay_program, "place");
		gl.overlay_swap = glGetUniformLocation(gl.overlay_program, "swap_red_blue");
		glUseProgram(gl.overlay_program);
		glUniform1i(glGetUniformLocation(gl.overlay_program, "overlay"), UNIT_OVERLAY);
		gl.textures[TEXTURE_OVERLAY] = make_array(UNIT_OVERLAY, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, WIDTH, HEIGHT, 1);
	}
	glGenFramebuffers(1, &gl.framebuffer);
	glActiveTexture((GLenum)active);
	glUseProgram((GLuint)program);
	gl.swap_red_blue = es;
	gl.ready = true;
	fprintf(stderr, "gl: the frames mixed on the GPU (%s, %s)\n", name, (const char *)glGetString(GL_VERSION));
	return true;
}

/* The state of GL's the mixer changes, as it was */
typedef struct gl_state
{
	GLint program, active, buffer, viewport[4], draw_framebuffer, read_framebuffer;
	GLint unpack_row, unpack_alignment, pack_row, pack_alignment;
	GLboolean scissor, blend;
	GLint enabled, size, type, normalized, stride, attribute_buffer;
	void *pointer;
	uint32_t others;    /* (the other vertex attributes' arrays that were on, 1 to 31: one bit each) */
} gl_state;

static void keep_state(gl_state *state)
{
	glGetIntegerv(GL_CURRENT_PROGRAM, &state->program);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &state->active);
	glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &state->buffer);
	glGetIntegerv(GL_VIEWPORT, state->viewport);
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &state->draw_framebuffer);
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &state->read_framebuffer);
	glGetIntegerv(GL_UNPACK_ROW_LENGTH, &state->unpack_row);
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &state->unpack_alignment);
	glGetIntegerv(GL_PACK_ROW_LENGTH, &state->pack_row);
	glGetIntegerv(GL_PACK_ALIGNMENT, &state->pack_alignment);
	state->scissor = glIsEnabled(GL_SCISSOR_TEST);
	state->blend = glIsEnabled(GL_BLEND);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &state->enabled);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_SIZE, &state->size);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_TYPE, &state->type);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &state->normalized);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &state->stride);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &state->attribute_buffer);
	glGetVertexAttribPointerv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_POINTER, &state->pointer);
	/* The renderer's own vertex attributes' arrays go off while this draws (SDL's for OpenGL ES leaves its colour's
	   and its texture's corner's on, in its buffer of a few vertices): this draws only from ATTRIBUTE_CORNER, and a
	   GPU's driver reads every array that is on for every vertex drawn, past that buffer's end with the sprites'
	   thousands (NVIDIA's for OpenGL ES read it on the processor, and the game ended when the memory after it was
	   not there). They are put back as they were. */
	state->others = 0;
	{
		GLint most = 0;

		glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &most);
		for (GLint index = 1; index < most && index < 32; index++)
		{
			GLint on = 0;

			glGetVertexAttribiv((GLuint)index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &on);
			if (on)
			{
				state->others |= (uint32_t)1 << index;
				glDisableVertexAttribArray((GLuint)index);
			}
		}
	}
}

static void put_state_back(const gl_state *state)
{
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)state->draw_framebuffer);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)state->read_framebuffer);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, state->unpack_row);
	glPixelStorei(GL_UNPACK_ALIGNMENT, state->unpack_alignment);
	glPixelStorei(GL_PACK_ROW_LENGTH, state->pack_row);
	glPixelStorei(GL_PACK_ALIGNMENT, state->pack_alignment);
	glActiveTexture((GLenum)state->active);
	glBindBuffer(GL_ARRAY_BUFFER, (GLuint)state->attribute_buffer);
	glVertexAttribPointer(ATTRIBUTE_CORNER, state->size, (GLenum)state->type, (GLboolean)state->normalized,
		state->stride, state->pointer);
	if (!state->enabled)
		glDisableVertexAttribArray(ATTRIBUTE_CORNER);
	for (GLuint index = 1; index < 32; index++)
		if (state->others & (uint32_t)1 << index)
			glEnableVertexAttribArray(index);
	glBindBuffer(GL_ARRAY_BUFFER, (GLuint)state->buffer);
	if (state->scissor)
		glEnable(GL_SCISSOR_TEST);
	if (state->blend)
		glEnable(GL_BLEND);
	glViewport(state->viewport[0], state->viewport[1], state->viewport[2], state->viewport[3]);
	glUseProgram((GLuint)state->program);
}

/* The window's texture's GL number: a 2D texture (not a rectangle's), or 0 */
#ifdef ORUNNERS_SDL2_LAYER
/* (SDL 2 has no texture's properties: the texture bound by SDL, its number read, and let go) */
static GLuint texture_number(SDL_Texture *texture)
{
	GLint number = 0;

	if (SDL_GL_BindTexture(texture, NULL, NULL) != 0)
		return 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &number);
	SDL_GL_UnbindTexture(texture);
	return (GLuint)number;
}
#else
static GLuint texture_number(SDL_Texture *texture)
{
	const SDL_PropertiesID properties = SDL_GetTextureProperties(texture);
	const bool es = gl.swap_red_blue;
	const Sint64 number = SDL_GetNumberProperty(properties,
		es ? SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER : SDL_PROP_TEXTURE_OPENGL_TEXTURE_NUMBER, 0);
	const Sint64 target = SDL_GetNumberProperty(properties,
		es ? SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_TARGET_NUMBER : SDL_PROP_TEXTURE_OPENGL_TEXTURE_TARGET_NUMBER, 0);

	return target == GL_TEXTURE_2D ? (GLuint)number : 0;
}
#endif

/* The mixer's framebuffer drawing into the window's texture */
static bool attach(GLuint number)
{
	glBindFramebuffer(GL_FRAMEBUFFER, gl.framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, number, 0);
	if (gl.checked != number)
	{
		const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);

		if (status != GL_FRAMEBUFFER_COMPLETE)
		{
			fprintf(stderr, "gl: the mixer cannot draw into the window's texture (0x%04X)\n", status);
			return false;
		}
		gl.checked = number;
	}
	return true;
}

static void upload(int texture, int y, int slice, int width, int height, GLenum layout, GLenum type, int row,
	const void *pixels)
{
	glActiveTexture(GL_TEXTURE0 + (GLenum)(UNIT_LAYERS + texture));
	glBindTexture(GL_TEXTURE_2D_ARRAY, gl.textures[texture]);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, row);
	glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, y, slice, width, height, 1, layout, type, pixels);
}

/* The tiles' pens up, the first time and when the game's graphics change: TILES_ACROSS x TILES_ACROSS tiles a
   slice, in rows */
static bool upload_tiles(const s32_mixing *mixing)
{
	const uint32_t count = mixing->tile_count;
	const int slices = (int)((count + TILES_SLICE - 1) / TILES_SLICE);
	GLint most = 0;
	uint8_t *pens;

	if (gl.tile_pens == mixing->tile_pens && gl.tiles_up == count)
		return true;
	glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &most);
	if (!mixing->tile_pens || slices < 1 || slices > most || !(pens = malloc((size_t)TILES_SIDE * TILES_SIDE)))
	{
		fprintf(stderr, "gl: the tiles' pens cannot go up (%u tiles)\n", (unsigned)count);
		return false;
	}
	if (!gl.textures[TEXTURE_TILES])
		gl.textures[TEXTURE_TILES] = make_array(UNIT_TILES, GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, TILES_SIDE,
			TILES_SIDE, slices);
	else
	{
		glActiveTexture(GL_TEXTURE0 + UNIT_TILES);
		glBindTexture(GL_TEXTURE_2D_ARRAY, gl.textures[TEXTURE_TILES]);
		glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R8UI, TILES_SIDE, TILES_SIDE, slices, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE,
			NULL);
	}
	for (int slice = 0; slice < slices; slice++)
	{
		memset(pens, 0, (size_t)TILES_SIDE * TILES_SIDE);
		for (uint32_t index = 0; index < TILES_SLICE && (uint32_t)slice * TILES_SLICE + index < count; index++)
		{
			const uint8_t *const tile = mixing->tile_pens[(uint32_t)slice * TILES_SLICE + index];

			if (tile)
				for (int row = 0; row < 16; row++)
					memcpy(&pens[((size_t)(index / TILES_ACROSS) * 16 + (size_t)row) * TILES_SIDE + (index % TILES_ACROSS) * 16],
						&tile[row * 16], 16);
		}
		upload(TEXTURE_TILES, 0, slice, TILES_SIDE, TILES_SIDE, GL_RED_INTEGER, GL_UNSIGNED_BYTE, 0, pens);
	}
	free(pens);
	gl.tile_pens = mixing->tile_pens;
	gl.tiles_up = count;
	return true;
}

static void bind_textures(void)
{
	for (int texture_index = 0; texture_index < TEXTURES; texture_index++)
	{
		glActiveTexture(GL_TEXTURE0 + (GLenum)(UNIT_LAYERS + texture_index));
		glBindTexture(GL_TEXTURE_2D_ARRAY, gl.textures[texture_index]);
	}
}

/* The layers' shader ready for the frame's layers (their textures bound) */
static void begin_layers(const s32_mixing *mixing)
{
	bind_textures();
	glUseProgram(gl.layer_program);
	glUniform1i(gl.right, mixing->width - 1);
	glUniform1i(gl.side, mixing->side);
	glUniform1i(gl.tile_count, (GLint)mixing->tile_count);
}

/* A layer's empty rows into every layer's (they go up with the mixing) */
static void keep_empty_rows(int slice, const bool *empty)
{
	for (int y = 0; y < HEIGHT; y++)
		gl.empty_rows[y] = (uint16_t)((gl.empty_rows[y] & ~(1u << slice)) | (empty[y] ? 1u << slice : 0u));
}

/* A described layer drawn into its slice of the layers, its rows up first: those of one run over the whole row
   marked (bit 31 of the record's last word), so that no pixel of theirs reads the runs */
static bool draw_layer(int slice, const s32_layer_rows *rows, const s32_mixing *mixing)
{
	static uint32_t records[HEIGHT][4];

	memcpy(records, rows->records, sizeof(records));
	for (int y = 0; y < HEIGHT; y++)
		if (rows->runs[y][0] == 0 && rows->runs[y][1] >= mixing->width)
			records[y][3] |= 0x80000000u;
	upload(TEXTURE_RECORDS, 0, slice, HEIGHT, 1, GL_RGBA_INTEGER, GL_UNSIGNED_INT, 0, records);
	upload(TEXTURE_RUNS, 0, slice, 16, HEIGHT, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 0, rows->runs);
	keep_empty_rows(slice, rows->empty);
	glBindFramebuffer(GL_FRAMEBUFFER, gl.framebuffer);
	glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, gl.textures[TEXTURE_LAYERS], 0, slice);
	if (!gl.slices_checked)
	{
		const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);

		if (status != GL_FRAMEBUFFER_COMPLETE)
		{
			fprintf(stderr, "gl: the layers cannot be drawn into their texture (0x%04X)\n", status);
			return false;
		}
		gl.slices_checked = true;
	}
	glUniform1i(gl.slice, slice);
	glViewport(0, 0, mixing->width, HEIGHT);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	return true;
}

/* For each of a slice's words (its banks', 1M each), how many there are from it to the first whose last pen is all
   ones, itself 0 and 255 at the most (a sprite's row takes 63), round the bank as the sprites' addresses go: 4 bits
   a pen in the low byte, 8 in the high; two words a texel */
static void count_row_ends(const uint32_t *words, uint32_t *ends)
{
	enum { BANK = 1 << 20, MOST = 255 };

	for (int first = 0; first < ROM_SLICE; first += BANK)
	{
		const uint32_t *const bank = &words[first];
		uint32_t to_4 = MOST, to_8 = MOST;

		/* (from the bank's first words, which follow its last) */
		for (int index = BANK + MOST - 1; index >= 0; index--)
		{
			const uint32_t word = bank[index & (BANK - 1)];

			to_4 = (word & 0x0f) == 0x0f ? 0 : (to_4 < MOST ? to_4 + 1 : MOST);
			to_8 = (word & 0xff) == 0xff ? 0 : (to_8 < MOST ? to_8 + 1 : MOST);
			if (index >= BANK)
				continue;
			if (index & 1)
				ends[(first + index) / 2] = (to_4 | to_8 << 8) << 16;
			else
				ends[(first + index) / 2] |= to_4 | to_8 << 8;
		}
	}
}

/* The sprite ROM's words up, the first time and when the game's graphics change: ROM_SIDE x ROM_SIDE words a
   slice, four banks of 1M words; then their rows' ends, half a slice for each */
static bool upload_sprite_rom(const s32_mixing *mixing)
{
	const uint32_t banks = mixing->sprite_banks ? mixing->sprite_banks : 1;
	const uint32_t words = banks << 20;
	const int rom_slices = (int)((words + ROM_SLICE - 1) / ROM_SLICE);
	const int slices = rom_slices + (rom_slices + 1) / 2;
	GLint most = 0;
	uint32_t *slice_words;    /* (a slice's words, then their rows' ends) */

	if (gl.sprite_word == mixing->sprite_word && gl.sprite_banks == banks && gl.sprite_tiles == mixing->tile_pens)
		return true;
	glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &most);
	if (!mixing->sprite_word || slices > most || !(slice_words = malloc((size_t)ROM_SLICE * 3 / 2 * sizeof(uint32_t))))
	{
		fprintf(stderr, "gl: the sprite ROM cannot go up (%u banks)\n", (unsigned)banks);
		return false;
	}
	if (!gl.textures[TEXTURE_SPRITE_ROM])
		gl.textures[TEXTURE_SPRITE_ROM] = make_array(UNIT_SPRITE_ROM, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, ROM_SIDE,
			ROM_SIDE, slices);
	else
	{
		glActiveTexture(GL_TEXTURE0 + UNIT_SPRITE_ROM);
		glBindTexture(GL_TEXTURE_2D_ARRAY, gl.textures[TEXTURE_SPRITE_ROM]);
		glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R32UI, ROM_SIDE, ROM_SIDE, slices, 0, GL_RED_INTEGER, GL_UNSIGNED_INT, NULL);
	}
	for (int slice = 0; slice < rom_slices; slice++)
	{
		for (uint32_t index = 0; index < ROM_SLICE; index++)
		{
			const uint32_t place = (uint32_t)slice * ROM_SLICE + index;

			slice_words[index] = place < words ? mixing->sprite_word(place) : 0;
		}
		upload(TEXTURE_SPRITE_ROM, 0, slice, ROM_SIDE, ROM_SIDE, GL_RED_INTEGER, GL_UNSIGNED_INT, 0, slice_words);
		count_row_ends(slice_words, &slice_words[ROM_SLICE]);
		upload(TEXTURE_SPRITE_ROM, (slice & 1) * (ROM_SIDE / 2), rom_slices + slice / 2, ROM_SIDE, ROM_SIDE / 2,
			GL_RED_INTEGER, GL_UNSIGNED_INT, 0, &slice_words[ROM_SLICE]);
	}
	free(slice_words);
	gl.rom_slices = rom_slices;
	gl.sprite_word = mixing->sprite_word;
	gl.sprite_banks = banks;
	gl.sprite_tiles = mixing->tile_pens;
	return true;
}

/* A sprite buffer's three planes (the pixels, the marks, the shadows) the sprites' framebuffer's */
static bool attach_sprite_buffer(int buffer)
{
	glBindFramebuffer(GL_FRAMEBUFFER, gl.sprite_framebuffer);
	glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, gl.textures[TEXTURE_LAYERS], 0, SLICE_SPRITES + buffer);
	glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, gl.textures[TEXTURE_MARKS], 0, buffer);
	glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, gl.textures[TEXTURE_SHADOWS], 0, buffer);
	if (!gl.sprites_checked)
	{
		const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);

		if (status != GL_FRAMEBUFFER_COMPLETE)
		{
			fprintf(stderr, "gl: the sprites cannot be drawn into their buffers (0x%04X)\n", status);
			return false;
		}
		gl.sprites_checked = true;
	}
	return true;
}

/* The sprites written down up to the GPU: their words, 32 sprites a row of the texture, and the copies of sprite
   RAM */
static bool upload_sprites(const s32_sprite_ops *ops, size_t sprite_count, size_t ram_count)
{
	const int rows = (int)((sprite_count + SPRITES_ACROSS - 1) / SPRITES_ACROSS);
	const int full_rows = (int)(sprite_count / SPRITES_ACROSS);
	const int left = (int)(sprite_count % SPRITES_ACROSS);

	if (rows > gl.sprite_rows)
	{
		GLint most = 0;
		int grown = gl.sprite_rows;

		glGetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
		while (grown < rows)
			grown *= 2;
		if (grown > most)
			grown = most;
		if (rows > grown)
		{
			fprintf(stderr, "gl: %u sprites, more than the GPU's texture can hold\n", (unsigned)sprite_count);
			return false;
		}
		glActiveTexture(GL_TEXTURE0 + UNIT_SPRITES);
		glBindTexture(GL_TEXTURE_2D_ARRAY, gl.textures[TEXTURE_SPRITES]);
		glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA32UI, SPRITES_ACROSS * 8, grown, 1, 0, GL_RGBA_INTEGER, GL_UNSIGNED_INT,
			NULL);
		gl.sprite_rows = grown;
	}
	if (full_rows)
		upload(TEXTURE_SPRITES, 0, 0, SPRITES_ACROSS * 8, full_rows, GL_RGBA_INTEGER, GL_UNSIGNED_INT, 0, ops->sprites);
	if (left)
		upload(TEXTURE_SPRITES, full_rows, 0, left * 8, 1, GL_RGBA_INTEGER, GL_UNSIGNED_INT, 0,
			ops->sprites[(size_t)full_rows * SPRITES_ACROSS]);
	if (ram_count)
	{
		if ((int)ram_count > gl.ram_slices)
		{
			GLint most = 0;

			glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &most);
			if ((GLint)ram_count > most)
			{
				fprintf(stderr, "gl: %u copies of sprite RAM, more than the GPU's texture can hold\n", (unsigned)ram_count);
				return false;
			}
			glActiveTexture(GL_TEXTURE0 + UNIT_SPRITE_RAM);
			glBindTexture(GL_TEXTURE_2D_ARRAY, gl.textures[TEXTURE_SPRITE_RAM]);
			glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R32UI, 256, 128, (GLsizei)ram_count, 0, GL_RED_INTEGER, GL_UNSIGNED_INT,
				NULL);
			gl.ram_slices = (int)ram_count;
		}
		for (size_t ram = 0; ram < ram_count; ram++)
			upload(TEXTURE_SPRITE_RAM, 0, (int)ram, 256, 128, GL_RED_INTEGER, GL_UNSIGNED_INT, 0, ops->rams[ram]);
	}
	return true;
}

/* A sprite's rectangle as its pixels are drawn (its columns and rows within the inside clip and the buffer), as
   two triangles' corners into 'into'; false when it draws none */
static bool sprite_corners(const uint32_t *sprite, uint32_t number, GLfloat *into)
{
	const bool leftwards = (sprite[S32_SPRITE_FLAGS] & S32_SPRITE_LEFTWARDS) != 0;
	const bool upwards = (sprite[S32_SPRITE_FLAGS] & S32_SPRITE_UPWARDS) != 0;
	const int x = (int)sprite[S32_SPRITE_X], x_end = (int)sprite[S32_SPRITE_X_END];
	const int y = (int)sprite[S32_SPRITE_Y], y_end = (int)sprite[S32_SPRITE_Y_END];
	int left = leftwards ? x_end + 1 : x, right = leftwards ? x : x_end - 1;
	int top = upwards ? y_end + 1 : y, bottom = upwards ? y : y_end - 1;
	const int inside_left = (int)sprite[S32_SPRITE_INSIDE], inside_right = (int)sprite[S32_SPRITE_INSIDE + 1];
	const int inside_top = (int)sprite[S32_SPRITE_INSIDE + 2], inside_bottom = (int)sprite[S32_SPRITE_INSIDE + 3];

	if (left < inside_left)
		left = inside_left;
	if (left < 0)
		left = 0;
	if (right > inside_right)
		right = inside_right;
	if (right > WIDTH - 1)
		right = WIDTH - 1;
	if (top < inside_top)
		top = inside_top;
	if (top < 0)
		top = 0;
	if (bottom > inside_bottom)
		bottom = inside_bottom;
	if (bottom > HEIGHT - 1)
		bottom = HEIGHT - 1;
	if (left > right || top > bottom)
		return false;
	{
		const GLfloat x0 = 2.0f * (GLfloat)left / WIDTH - 1.0f, x1 = 2.0f * (GLfloat)(right + 1) / WIDTH - 1.0f;
		const GLfloat y0 = 2.0f * (GLfloat)top / HEIGHT - 1.0f, y1 = 2.0f * (GLfloat)(bottom + 1) / HEIGHT - 1.0f;
		const GLfloat corners[6][2] = { { x0, y0 }, { x1, y0 }, { x0, y1 }, { x1, y0 }, { x1, y1 }, { x0, y1 } };

		for (int corner = 0; corner < 6; corner++)
		{
			into[corner * 3] = corners[corner][0];
			into[corner * 3 + 1] = corners[corner][1];
			into[corner * 3 + 2] = (GLfloat)number;
		}
	}
	return true;
}

/* What the sprites drawn next write: their pixels (not a shadow's), their marks (where there are any), their shadow.
   The attachments left out are masked, the draw buffers as they were: a GPU that draws by tiles (a Raspberry Pi's, a
   phone's) keeps its tiles, where other draw buffers have it write them all out and read them back (issue 86: a
   menu's page, darkened by a shadow over all the screen, did so twice a frame). Where OpenGL ES cannot mask one
   alone, the draw buffers change */
static void write_kind(int kind)
{
	static const GLenum kinds[SPRITE_KINDS][3] = {
		{ GL_COLOR_ATTACHMENT0, GL_NONE, GL_COLOR_ATTACHMENT2 },    /* without marks */
		{ GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 },
		{ GL_NONE, GL_NONE, GL_COLOR_ATTACHMENT2 }                  /* shadows */
	};

	if (!gl.colour_mask)
	{
		glDrawBuffers(3, kinds[kind]);
		return;
	}
	for (GLuint number = 0; number < 2; number++)
	{
		const GLboolean written = kinds[kind][number] != GL_NONE;

		gl.colour_mask(number, written, written, written, written);
	}
}

/* What the video wrote down for the sprite buffers, done on the GPU in its order: the erases cleared, the lists'
   sprites drawn, a run of them of one kind (with marks or not, shadows) a draw */
static bool draw_sprite_ops(const s32_mixing *mixing)
{
	static const GLenum all[3] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };
	const s32_sprite_ops *const ops = s32_video_sprite_ops();
	size_t sprite_count = 0;
	size_t ram_count = 0;
	bool any_drawn = false;

	if (ops->op_count == 0)
		return true;
	for (size_t index = 0; index < ops->op_count; index++)
		if (ops->ops[index].kind == S32_SPRITES_DRAW)
		{
			const s32_sprite_op *const op = &ops->ops[index];

			if (op->first + op->count > sprite_count)
				sprite_count = op->first + op->count;
			if (op->ram >= 0 && (size_t)op->ram + 1 > ram_count)
				ram_count = (size_t)op->ram + 1;
			any_drawn = any_drawn || op->count > 0;
		}
	if (any_drawn && (!upload_sprite_rom(mixing) || !upload_sprites(ops, sprite_count, ram_count)))
		return false;
	if (sprite_count * 18 > gl.corner_room)
	{
		GLfloat *const grown = realloc(gl.corners, sprite_count * 18 * sizeof(GLfloat));

		if (!grown)
			return false;
		gl.corners = grown;
		gl.corner_room = sprite_count * 18;
	}
	bind_textures();
	glUseProgram(gl.sprite_program);
	glViewport(0, 0, WIDTH, HEIGHT);
	glVertexAttribPointer(ATTRIBUTE_CORNER, 3, GL_FLOAT, GL_FALSE, 0, gl.corners);
	for (size_t index = 0; index < ops->op_count; index++)
	{
		const s32_sprite_op *const op = &ops->ops[index];
		const int buffer = op->screen * 2 + op->buffer;

		if (op->kind == S32_SPRITES_NONE)
			continue;
		if (!attach_sprite_buffer(buffer))
			return false;
		glDrawBuffers(3, all);
		if (op->kind == S32_SPRITES_ERASE)
		{
			const GLuint fill[4] = { op->fill, 0, 0, 0 };
			const GLuint none[4] = { 0, 0, 0, 0 };

			glClearBufferuiv(GL_COLOR, 0, fill);
			glClearBufferuiv(GL_COLOR, 2, none);
			if (op->marks)
				glClearBufferuiv(GL_COLOR, 1, none);
			continue;
		}
		glUniform1i(gl.ram_slice, op->ram >= 0 ? op->ram : 0);
		glUniform1i(gl.ends_slice, gl.rom_slices);
		{
			GLsizei corners = 0;
			GLint run_start = 0;
			int run_kind = -1;

			for (uint32_t sprite = 0; sprite <= op->count; sprite++)
			{
				const uint32_t *const words = sprite < op->count ? ops->sprites[op->first + sprite] : NULL;
				const int kind = !words ? -1 : (words[S32_SPRITE_FLAGS] & S32_SPRITE_SHADOW) ? 2
					: (words[S32_SPRITE_FLAGS] & S32_SPRITE_MARKS) ? 1 : 0;

				if (words && !sprite_corners(words, op->first + sprite, &gl.corners[(size_t)corners * 3]))
					continue;
				if (kind != run_kind || !words)
				{
					if (run_kind >= 0 && corners > run_start)
					{
						write_kind(run_kind);
						glDrawArrays(GL_TRIANGLES, run_start, corners - run_start);
					}
					run_kind = kind;
					run_start = corners;
				}
				corners += 6;
			}
			if (gl.colour_mask)
				write_kind(1);    /* (nothing masked: the erases, and what SDL draws) */
		}
	}
	glVertexAttribPointer(ATTRIBUTE_CORNER, 2, GL_FLOAT, GL_FALSE, 0, rectangle_corners);
	s32_video_sprite_ops_done();
	return true;
}

/* What the screen's mixing takes, up to the GPU: the layers once a frame (drawn here, those described), the rest
   each screen's; false when the layers described cannot be drawn */
static bool upload_mixing(const s32_mixing *mixing)
{
	const int screen = mixing->screen;
	const int width = mixing->width;
	static uint16_t orders[16][ORDER_WIDTH][4];

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	if (!gl.layers_up || gl.layers_frame != mixing->frame)
	{
		bool described = false;

		for (int index = 0; index < S32_MIX_LAYERS; index++)
		{
			if (index == S32_MIX_SPRITES || (index != S32_MIX_BACKDROP && !((mixing->drawn >> index) & 1)))
				continue;    /* (a layer not drawn is in no list) */
			if (mixing->rows[index])
			{
				described = true;
				continue;
			}
			upload(TEXTURE_LAYERS, 0, index, width, HEIGHT, GL_RED_INTEGER, GL_UNSIGNED_SHORT, WIDTH,
				mixing->layers[index]);
			if (mixing->empty[index])
				keep_empty_rows(index, mixing->empty[index]);
		}
		gl.layers_up = false;
		if (described)
		{
			if (!gl.draws_layers || !upload_tiles(mixing))
				return false;
			upload(TEXTURE_VIDEO_RAM, 0, 0, 256, 256, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 0, mixing->video_ram);
			begin_layers(mixing);
			for (int index = 0; index < S32_MIX_LAYERS; index++)
				if (mixing->rows[index] && !draw_layer(index, mixing->rows[index], mixing))
					return false;
		}
		gl.layers_up = true;
		gl.layers_frame = mixing->frame;
	}
	if (mixing->fade_index >= 0)
	{
		if (mixing->fade_rows)
		{
			begin_layers(mixing);
			if (!draw_layer(SLICE_FADE, mixing->fade_rows, mixing))
				return false;
		}
		else
		{
			upload(TEXTURE_LAYERS, 0, SLICE_FADE, width, HEIGHT, GL_RED_INTEGER, GL_UNSIGNED_SHORT, WIDTH,
				mixing->fade_pixels);
			keep_empty_rows(SLICE_FADE, mixing->fade_empty);
		}
		upload(TEXTURE_PALETTES, 0, PALETTE_FADE, 128, 128, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 0, mixing->fade_palette);
	}
	if (mixing->sprites_elsewhere)
	{
		if (!gl.draws_sprites || !draw_sprite_ops(mixing))
			return false;
	}
	else
		upload(TEXTURE_LAYERS, 0, SLICE_SPRITES + 2 * screen, width, HEIGHT, GL_RED_INTEGER, GL_UNSIGNED_SHORT, WIDTH,
			mixing->layers[S32_MIX_SPRITES]);
	upload(TEXTURE_PALETTES, 0, screen, 128, 128, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 0, mixing->palette);
	if (mixing->extra_marks)
	{
		if (!mixing->sprites_elsewhere)
			upload(TEXTURE_MARKS, 0, 2 * screen, width, HEIGHT, GL_RED_INTEGER, GL_UNSIGNED_BYTE, WIDTH, mixing->extra_marks);
		upload(TEXTURE_PALETTES, 0, PALETTE_EXTRA + screen, 128, 128, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 0,
			mixing->extra_palette);
		upload(TEXTURE_EXTRA_SET, 0, screen, 128, 128, GL_RED_INTEGER, GL_UNSIGNED_BYTE, 0, mixing->extra_set);
	}
	upload(TEXTURE_EMPTY, 0, 0, HEIGHT, 1, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 0, gl.empty_rows);
	for (int group = 0; group < 16; group++)
	{
		uint32_t list = 0;

		for (int k = 0; k < 8; k++)
		{
			const s32_mix_layer *layer = &mixing->orders[group][k];

			orders[group][k][0] = layer->palette_base;
			orders[group][k][1] = layer->sprite_blend;
			orders[group][k][2] = (uint16_t)(layer->blend | (layer->offsets & 3) << 8 | (layer->shift & 3) << 10);
			orders[group][k][3] = layer->index;
			list |= (uint32_t)(layer->index & 7) << (3 * k);
		}
		orders[group][8][0] = (uint16_t)(list & 0xfff);
		orders[group][8][1] = (uint16_t)(list >> 12);
	}
	upload(TEXTURE_ORDERS, 0, screen, ORDER_WIDTH, 16, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT, 0, orders);
	return true;
}

bool gl_mixer_draws_layers(void)
{
	return gl.ready && gl.draws_layers;
}

bool gl_mixer_draws_sprites(void)
{
	return gl.ready && gl.draws_sprites;
}

bool gl_mixer_draw(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Rect *place, int first,
	const s32_mixing *mixing)
{
	GLuint number;
	gl_state state;

	if (!gl.ready || !mixing->mixed || mixing->black || place->w <= 0 || place->h != HEIGHT || first < 0
		|| first + place->w > mixing->width)
		return false;
	SDL_FlushRenderer(renderer);
	number = texture_number(texture);
	if (!number)
		return false;
	keep_state(&state);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_BLEND);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glVertexAttribPointer(ATTRIBUTE_CORNER, 2, GL_FLOAT, GL_FALSE, 0, rectangle_corners);
	glEnableVertexAttribArray(ATTRIBUTE_CORNER);
	if (!upload_mixing(mixing) || !attach(number))
	{
		put_state_back(&state);
		return false;
	}
	bind_textures();
	glUseProgram(gl.program);
	glUniform2i(gl.place, place->x, place->y);
	glUniform1i(gl.first, first);
	glUniform1i(gl.screen, mixing->screen);
	glUniform1i(gl.last_column, mixing->width - 1);
	glUniform2i(gl.flips, mixing->sprite_flips & 1, (mixing->sprite_flips >> 1) & 1);
	glUniform1i(gl.group_shift, mixing->group_shift);
	glUniform1i(gl.group_mask, mixing->group_mask);
	glUniform1i(gl.shadow_mask, mixing->shadow_mask);
	glUniform1i(gl.sprite_bits, mixing->sprite_bits);
	glUniform1i(gl.shadow_pen, mixing->shadow_pen);
	glUniform1i(gl.blend_factor, mixing->blend_factor);
	glUniform3iv(gl.offsets, 3, &mixing->offsets[0][0]);
	glUniform3i(gl.fade, mixing->fade_index, mixing->fade_weight, mixing->fade_parts);
	glUniform1i(gl.extra_used, mixing->extra_marks != NULL);
	glUniform1i(gl.sprite_buffer, 2 * mixing->screen + (mixing->sprites_elsewhere ? mixing->sprite_buffer : 0));
	glUniform1i(gl.shadowed, mixing->sprites_elsewhere);
	glUniform1i(gl.swap, gl.swap_red_blue);
	glViewport(place->x, place->y, place->w, place->h);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
#ifdef ORUNNERS_PACE_TEST
	{
		/* (main.c's watch_pace checked on a computer: a slow GPU, the frame mixed SLOW_GPU times more from the frame
		   SLOW_GPU_FROM to the frame SLOW_GPU_TO, the same pixels each time) */
		const char *const asked = SDL_getenv("SLOW_GPU"), *const from = SDL_getenv("SLOW_GPU_FROM");
		const char *const to = SDL_getenv("SLOW_GPU_TO");
		const bool slow = asked && (!from || mixing->frame >= SDL_strtoul(from, NULL, 10))
			&& (!to || mixing->frame <= SDL_strtoul(to, NULL, 10));

		for (unsigned long again = slow ? SDL_strtoul(asked, NULL, 10) : 0; again > 0; again--)
			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	}
#endif
	put_state_back(&state);
	return true;
}

bool gl_mixer_read(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Rect *place, uint32_t *pixels, int row)
{
	static uint8_t bytes[WIDTH * HEIGHT * 4];
	GLuint number;
	gl_state state;

	if (!gl.ready || place->w <= 0 || place->h <= 0 || place->w > WIDTH || place->h > HEIGHT)
		return false;
	SDL_FlushRenderer(renderer);
	number = texture_number(texture);
	if (!number)
		return false;
	keep_state(&state);
	if (!attach(number))
	{
		put_state_back(&state);
		return false;
	}
	glPixelStorei(GL_PACK_ROW_LENGTH, 0);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(place->x, place->y, place->w, place->h, GL_RGBA, GL_UNSIGNED_BYTE, bytes);
	put_state_back(&state);
	for (int y = 0; y < place->h; y++)
		for (int x = 0; x < place->w; x++)
		{
			const uint8_t *const at = &bytes[((size_t)y * (size_t)place->w + (size_t)x) * 4];
			const uint32_t red = gl.swap_red_blue ? at[2] : at[0];
			const uint32_t blue = gl.swap_red_blue ? at[0] : at[2];

			pixels[(size_t)y * (size_t)row + (size_t)x] = red << 16 | (uint32_t)at[1] << 8 | blue;
		}
	return true;
}

bool gl_mixer_overlay(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Rect *place, const uint32_t *pixels,
	int row)
{
	static uint32_t up[WIDTH * HEIGHT];    /* (the picture in the texture, 'up_width' pixels a row) */
	static int up_width;
	bool same = place->w == up_width;
	GLuint number;
	gl_state state;

	if (!gl.ready || !gl.overlay_program || place->w <= 0 || place->w > WIDTH || place->h != HEIGHT)
		return false;
	for (int y = 0; y < HEIGHT && same; y++)
		same = memcmp(&up[y * place->w], &pixels[(size_t)y * (size_t)row], (size_t)place->w * sizeof(*up)) == 0;
	SDL_FlushRenderer(renderer);
	number = texture_number(texture);
	if (!number)
		return false;
	keep_state(&state);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_BLEND);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glVertexAttribPointer(ATTRIBUTE_CORNER, 2, GL_FLOAT, GL_FALSE, 0, rectangle_corners);
	glEnableVertexAttribArray(ATTRIBUTE_CORNER);
	if (!attach(number))
	{
		put_state_back(&state);
		return false;
	}
	glActiveTexture(GL_TEXTURE0 + UNIT_OVERLAY);
	glBindTexture(GL_TEXTURE_2D_ARRAY, gl.textures[TEXTURE_OVERLAY]);
	if (!same)
	{
		/* (up again only when it changed: a page of CONTROLS stays the same for many frames) */
		for (int y = 0; y < HEIGHT; y++)
			memcpy(&up[y * place->w], &pixels[(size_t)y * (size_t)row], (size_t)place->w * sizeof(*up));
		up_width = place->w;
		glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, place->w, HEIGHT, 1, GL_RED_INTEGER, GL_UNSIGNED_INT, up);
	}
	glUseProgram(gl.overlay_program);
	glUniform2i(gl.overlay_place, place->x, place->y);
	glUniform1i(gl.overlay_swap, gl.swap_red_blue);
	glViewport(place->x, place->y, place->w, place->h);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	put_state_back(&state);
	return true;
}
