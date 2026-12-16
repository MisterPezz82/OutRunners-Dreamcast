/**
 *    Name:        splash.c
 *    Description: the ChevimanPorts splash after the SEGA presentation: chevimanports.bmp at half its size in the
 *                 middle of the left screen's frame, on black
 *    Version:     0.1.0
 *    Created:     16-12-2026
 *    Modified:    16-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The picture is sunset-port's (console/art/chevimanports.bmp, 288 by 192), as TMNT's port shows it after its
 *    Konami presentation (Sebas). It is not the board's: the port draws it over the frame the board drew (black,
 *    the presentation over) while presentation.c says it is up and how bright, as the CONTROLS page's pictures
 *    are drawn over theirs. The window's port reads it with SDL (an APK's assets, the Switch's romfs) and hands it
 *    over (console_set_splash); the headless reads it here (console_load_splash, sunset-port's read_bmp).
 */
#include "console.h"
#include "console_internal.h"

#include "s32/video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SPLASH_FILE  "chevimanports.bmp"
#define MOST_WIDTH   (2 * S32_VIDEO_MAX_WIDTH)    /* (halved, it fits the widest frame) */
#define MOST_HEIGHT  (2 * S32_VIDEO_HEIGHT)

static struct
{
	uint32_t *pixels;    /* halved, 0x00RRGGBB */
	int width, height;
} splash;

static uint32_t read_le(const uint8_t *bytes, int count)
{
	uint32_t value = 0;

	for (int index = count - 1; index >= 0; index--)
		value = value << 8 | bytes[index];
	return value;
}

/* folder's 'name', an uncompressed 24 or 32-bit BMP no larger than most_width x most_height, as 0x00RRGGBB, its top
   row first (sunset-port's console/draw.c); NULL when it is not there or is something else */
static uint32_t *read_bmp(const char *folder, const char *name, int most_width, int most_height, int *width,
	int *height)
{
	char path[1100];
	uint8_t header[54];
	uint8_t *row = NULL;
	uint32_t *pixels = NULL;
	uint32_t offset;
	int bytes, stride;
	bool bottom_up, whole = false;
	FILE *input;

	snprintf(path, sizeof(path), "%s%s", folder ? folder : "", name);
	if ((input = fopen(path, "rb")) == NULL)
		return NULL;
	if (fread(header, 1, sizeof(header), input) != sizeof(header) || header[0] != 'B' || header[1] != 'M')
		goto done;
	offset = read_le(&header[10], 4);
	*width = (int)read_le(&header[18], 4);
	*height = (int)(int32_t)read_le(&header[22], 4);
	bytes = (int)read_le(&header[28], 2) / 8;
	bottom_up = *height > 0;
	*height = abs(*height);
	if ((bytes != 3 && bytes != 4) || read_le(&header[30], 4) != 0u || *width <= 0 || *width > most_width
		|| *height <= 0 || *height > most_height || fseek(input, (long)offset, SEEK_SET) != 0)
		goto done;
	stride = (*width * bytes + 3) & ~3;
	row = malloc((size_t)stride);
	pixels = malloc((size_t)*width * (size_t)*height * sizeof(*pixels));
	if (!row || !pixels)
		goto done;
	for (int line = 0; line < *height; line++)
	{
		const int y = bottom_up ? *height - 1 - line : line;

		if (fread(row, 1, (size_t)stride, input) != (size_t)stride)
			goto done;
		for (int x = 0; x < *width; x++)
			pixels[y * *width + x] = read_le(&row[x * bytes], 3);
	}
	whole = true;
done:
	fclose(input);
	free(row);
	if (!whole)
	{
		free(pixels);
		return NULL;
	}
	return pixels;
}

bool console_set_splash(const uint32_t *pixels, int width, int height, int pitch)
{
	free(splash.pixels);
	splash.pixels = NULL;
	splash.width = width / 2;
	splash.height = height / 2;
	if (!pixels || width > MOST_WIDTH || height > MOST_HEIGHT || splash.width <= 0 || splash.height <= 0)
		return false;
	splash.pixels = malloc((size_t)splash.width * (size_t)splash.height * sizeof(*splash.pixels));
	if (!splash.pixels)
		return false;
	/* each pixel the four under it averaged (whole, it took the screen: sunset-port's, TMNT's) */
	for (int y = 0; y < splash.height; y++)
		for (int x = 0; x < splash.width; x++)
		{
			const uint32_t *from = &pixels[2 * y * pitch + 2 * x];
			const uint32_t four[4] = { from[0], from[1], from[pitch], from[pitch + 1] };
			uint32_t red = 0, green = 0, blue = 0;

			for (int pixel = 0; pixel < 4; pixel++)
			{
				red += (four[pixel] >> 16) & 0xFFu;
				green += (four[pixel] >> 8) & 0xFFu;
				blue += four[pixel] & 0xFFu;
			}
			splash.pixels[y * splash.width + x] = (red / 4u) << 16 | (green / 4u) << 8 | blue / 4u;
		}
	return true;
}

bool console_load_splash(const char *folder)
{
	int width = 0, height = 0;
	uint32_t *pixels = read_bmp(folder, SPLASH_FILE, MOST_WIDTH, MOST_HEIGHT, &width, &height);
	const bool loaded = pixels && console_set_splash(pixels, width, height, width);

	free(pixels);
	return loaded;
}

bool console_splash_shown(void)
{
	return presentation_splash_brightness() >= 0;
}

void console_draw_splash(uint32_t *frame, int width)
{
	const int brightness = presentation_splash_brightness();
	int left, top;

	if (brightness < 0)
		return;
	for (int y = 0; y < S32_VIDEO_HEIGHT; y++)
		memset(&frame[y * S32_VIDEO_MAX_WIDTH], 0, (size_t)width * sizeof(*frame));
	if (!splash.pixels || splash.width > width || splash.height > S32_VIDEO_HEIGHT)
		return;    /* (none: black) */
	left = (width - splash.width) / 2;
	top = (S32_VIDEO_HEIGHT - splash.height) / 2;
	for (int y = 0; y < splash.height; y++)
		for (int x = 0; x < splash.width; x++)
		{
			const uint32_t pixel = splash.pixels[y * splash.width + x];
			const uint32_t red = ((pixel >> 16) & 0xFFu) * (uint32_t)brightness / 256u;
			const uint32_t green = ((pixel >> 8) & 0xFFu) * (uint32_t)brightness / 256u;
			const uint32_t blue = (pixel & 0xFFu) * (uint32_t)brightness / 256u;

			frame[(top + y) * S32_VIDEO_MAX_WIDTH + left + x] = red << 16 | green << 8 | blue;
		}
}
