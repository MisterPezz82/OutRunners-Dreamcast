/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * video_stubs.c: what the console calls of the PC's software video (runtime/src/video.c) that the PowerVR's
 * renderer has no part for: the fade between two looks of a tilemap (the change shows at once, as the board's
 * does) and WIDE's sides.
 */
#include <s32/video.h>

void s32_video_fade_tilemap(int screen, int number, int frames)
{
	(void)screen;
	(void)number;
	(void)frames;
}

void s32_video_set_wide_side(int side)
{
	(void)side;
}
