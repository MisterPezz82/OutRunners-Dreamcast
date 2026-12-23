/**
 *    Name:        assets_pack.c
 *    Description: the game's assets as one file, the pack: written from the assets loaded, and loaded in
 *                 their place (game/assets.h)
 *    Version:     0.2.0
 *    Created:     30-10-2026
 *    Modified:    19-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    Format (little endian, its parts 4-byte aligned): "ORAP", u32 the pack's version, u32 the tables'
 *    version (pack_tables_version: the game's tables, their names and addresses, which a build of another
 *    layout reads elsewhere, and the functions, record kinds and arrays its links count on), u32 its maker's
 *    (the first run's version of the assets, game/extract.h's game_assets_version, or 0 when written from the
 *    assets loaded); then the programs' data (assets.c: the V70's pieces, then the sound program's, each its
 *    address, size, bytes and links) and the media (assets_media.c: which tiles there are and their pens, the
 *    sprite blocks and their words, the samples, where each group has them and the 512 sounds). It is made on
 *    the player's computer from the player's ROM set, as the assets are, and never shared: by the first run
 *    itself (runtime/src/extract.c, the same bytes), or from the assets' folder.
 */
#include "game/assets.h"
#include "game/support.h"

#include "assets_internal.h"

#include <stdio.h>
#include <stdlib.h>
#if defined(_WIN32)
#define aligned_alloc(alignment, size) malloc(size)    /* (the alignment is for the Dreamcast's disc DMA; Windows
                                                         has no aligned_alloc that free() takes) */
#endif
#include <string.h>

#define PACK_MAGIC      "ORAP"
#define PACK_VERSION    2u    /* (2: the samples as the sampler plays them and the data's links, 2.0) */

/* ---- the parts' bytes ---- */

int pack_put32(FILE *output, uint32_t value)
{
	const uint8_t bytes[4] = { (uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16), (uint8_t)(value >> 24) };

	return fwrite(bytes, 1, 4, output) == 4;
}

int pack_put_bytes(FILE *output, const void *bytes, size_t size)
{
	static const uint8_t zeros[4] = { 0 };
	const size_t padding = (4u - size % 4u) % 4u;

	return fwrite(bytes, 1, size, output) == size && fwrite(zeros, 1, padding, output) == padding;
}

int pack_get32(pack_reader *reader, uint32_t *value)
{
	if (reader->end - reader->at < 4)
		return 0;
	*value = reader->at[0] | (uint32_t)reader->at[1] << 8 | (uint32_t)reader->at[2] << 16 | (uint32_t)reader->at[3] << 24;
	reader->at += 4;
	return 1;
}

const uint8_t *pack_get_bytes(pack_reader *reader, size_t size)
{
	const uint8_t *bytes = reader->at;
	const size_t aligned = size + (4u - size % 4u) % 4u;

	if ((size_t)(reader->end - reader->at) < aligned)
		return NULL;
	reader->at += aligned;
	return bytes;
}

/* ---- the pack ---- */

static uint32_t expected_maker;    /* (assets_pack_expect's) */

static uint32_t hash_text(uint32_t hash, const char *text)
{
	for (size_t letter = 0; text[letter]; letter++)
		hash = (hash ^ (uint8_t)text[letter]) * 16777619u;
	return (hash ^ 0u) * 16777619u;
}

static uint32_t hash_number(uint32_t hash, uint32_t number)
{
	for (int byte = 0; byte < 4; byte++)
		hash = (hash ^ (uint8_t)(number >> (8 * byte))) * 16777619u;
	return hash;
}

/* The game's tables, their names and addresses, and what the links' values count on: how many functions
   there are, the record kinds (their names, sizes and members) and the arrays' names (FNV-1a): what a pack is
   made for */
static uint32_t pack_tables_version(void)
{
	uint32_t hash = 2166136261u;

	for (size_t index = 0; index < game_table_count; index++)
		hash = hash_number(hash_text(hash, game_tables[index].name), game_tables[index].address);
	hash = hash_number(hash, (uint32_t)game_function_count);
	for (size_t kind = 0; kind < game_record_kind_count; kind++)
	{
		hash = hash_number(hash_text(hash, game_record_kinds[kind].name), game_record_kinds[kind].size);
		for (size_t member = 0; member < game_record_kinds[kind].member_count; member++)
			hash = hash_number(hash_number(hash, game_record_kinds[kind].members[member].offset),
			                   (uint32_t)game_record_kinds[kind].members[member].what);
	}
	for (size_t array = 0; array < asset_array_count; array++)
		hash = hash_text(hash, asset_array_names[array] ? asset_array_names[array] : "");
	return hash;
}

int assets_pack_put_head(FILE *output, uint32_t maker)
{
	return fwrite(PACK_MAGIC, 1, 4, output) == 4 && pack_put32(output, PACK_VERSION)
		&& pack_put32(output, pack_tables_version()) && pack_put32(output, maker);
}

void assets_pack_expect(uint32_t maker)
{
	expected_maker = maker;
}

#ifndef ASSETS_SAMPLES_ELSEWHERE    /* (a port with its media elsewhere has no whole pack to write) */
const char *assets_pack_write(const char *path)
{
	FILE *output = fopen(path, "wb");
	int written;

	if (!output)
		return "the assets pack cannot be written";
	written = assets_pack_put_head(output, 0u) && assets_pack_write_data(output) && assets_pack_write_media(output);
	if (fclose(output) != 0 || !written)
	{
		remove(path);
		return "the assets pack cannot be written";
	}
	return NULL;
}
#endif

static const char *load_pack(pack_reader reader, const uint8_t *bytes, size_t size)
{
	uint32_t version, tables, maker;

	assets_problem[0] = 0;
	if (size < 16 || memcmp(bytes, PACK_MAGIC, 4) != 0)
		return "the assets pack is not one";
	reader.at += 4;
	if (!pack_get32(&reader, &version) || version != PACK_VERSION || !pack_get32(&reader, &tables)
		|| tables != pack_tables_version() || !pack_get32(&reader, &maker)
		|| (maker != 0u && expected_maker != 0u && maker != expected_maker))
		return "the assets pack is of another version of the game";
	if (!assets_pack_read_data(&reader) || !assets_pack_read_media(&reader))
		return assets_problem[0] ? assets_problem : "the assets pack is cut short";
	return assets_finish();
}

const char *assets_load_pack_bytes(const uint8_t *bytes, size_t size)
{
	const pack_reader reader = { .at = bytes, .end = bytes + size };

	return load_pack(reader, bytes, size);
}

/* A whole file into memory of its own, or NULL */
static uint8_t *read_whole(const char *path, size_t *length)
{
	FILE *input = fopen(path, "rb");
	long size;
	uint8_t *bytes = NULL;

	if (!input)
		return NULL;
	setvbuf(input, NULL, _IONBF, 0);    /* (one read for the whole pack, not one a buffer) */
	if (fseek(input, 0, SEEK_END) == 0 && (size = ftell(input)) > 0 && fseek(input, 0, SEEK_SET) == 0
		&& (bytes = aligned_alloc(32, ((size_t)size + 31) & ~(size_t)31)) != NULL)
	{
		*length = (size_t)size;
		if (fread(bytes, 1, (size_t)size, input) != (size_t)size)
		{
			free(bytes);
			bytes = NULL;
		}
	}
	fclose(input);
	return bytes;
}

const char *assets_load_pack(const char *path)
{
	size_t size;
	uint8_t *const bytes = read_whole(path, &size);    /* (kept: the assets point into them) */

	if (!bytes)
		return "the assets pack cannot be read";
#ifdef ASSETS_LAYOUT_APART
	{
		char beside[256];
		const char *const dot = strrchr(path, '.');
		size_t layout_size;
		uint8_t *layout;
		const char *failed;

		snprintf(beside, sizeof(beside), "%.*s.layout", (int)(dot ? (size_t)(dot - path) : strlen(path)), path);
		if (!(layout = read_whole(beside, &layout_size)))
			return "the assets' layout cannot be read";
		failed = load_pack((pack_reader){ bytes, bytes + size, layout, layout + layout_size }, bytes, size);
		assets_layout_done();
		free(layout);
		return failed;
	}
#else
	return assets_load_pack_bytes(bytes, size);
#endif
}
