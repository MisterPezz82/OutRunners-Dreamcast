/**
 *    Name:        gl_mixer.h
 *    Description: a screen's frame mixed on the GPU, into the window's texture
 *    Version:     0.1.3
 *    Created:     19-12-2026
 *    Modified:    20-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The board's mixer (runtime/src/video.c's mix_rows) as a shader in SDL 3's own GL renderer ("opengl" with
 *    OpenGL 3, "opengles2" with an OpenGL ES 3 context): the video draws the sprites, and leaves each screen's
 *    mixing to it (s32_video_mix_place, s32_video_mixing), and the layers too where it is asked to
 *    (s32_video_layers_elsewhere), and the sprites (s32_video_sprites_place). Its frame is the video's, pixel for
 *    pixel. On the handhelds' SDL 2 (ORUNNERS_SDL2_LAYER) the same, on its OpenGL ES renderer. Where there is no
 *    such GL (Metal, OpenGL ES 2), gl_mixer_open says so and the video mixes the frames.
 */
#ifndef ORUNNERS_GL_MIXER_H
#define ORUNNERS_GL_MIXER_H

#include "port_sdl.h"    /* (SDL 3, or SDL 3's names over SDL 2: a handheld's, ORUNNERS_SDL2_LAYER) */

#include <stdbool.h>
#include <stdint.h>

#include "s32/video.h"

/* Builds the shader on the renderer's GL, once; false where it cannot (the reason in the log) */
bool gl_mixer_open(SDL_Renderer *renderer);

/* Whether it draws the layers the video describes (s32_video_layers_elsewhere) */
bool gl_mixer_draws_layers(void);

/* Whether it draws the sprites the video writes down (s32_video_sprites_place) */
bool gl_mixer_draws_sprites(void);

/* Mixes a screen's frame ('mixing', of the frame the video drew last) into 'place' of 'texture' (one of the
   renderer's, ARGB8888), the frame's column 'first' at its left */
bool gl_mixer_draw(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Rect *place, int first,
	const s32_mixing *mixing);

/* Draws a picture over 'place' of 'texture' (a frame mixed there): 'pixels' ('row' pixels a row, 0xAARRGGBB) where
   they are not transparent (alpha 0), as the CPU puts a picture over the video's frame; nothing read back, the
   picture sent up only when it changed. False where it cannot (the caller then reads the frame back) */
bool gl_mixer_overlay(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Rect *place, const uint32_t *pixels,
	int row);

/* Reads 'place' of 'texture' back into 'pixels' ('row' pixels a row), as the video's frames are: 0x00RRGGBB */
bool gl_mixer_read(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Rect *place, uint32_t *pixels, int row);

#endif
