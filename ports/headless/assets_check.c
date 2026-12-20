/**
 *    Name:        assets_check.c
 *    Description: the acceptance check of the game's first run (runtime/src/extract.c): the pack it makes out
 *                 of a ROM set compared with the one the game makes of extract_assets.py's folder
 *    Version:     0.2.0
 *    Created:     29-10-2026
 *    Modified:    19-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    Usage: orunners_assets_check ROM FOLDER            the two packs compared
 *           orunners_assets_check --extract ROM PACK     the first run's pack out of the ROM set (its .zip or folder)
 *           orunners_assets_check --pack FOLDER PACK     the pack the game makes of the folder (assets_pack_write),
 *                                                        which tools/extract_layout.py reads
 *    The two packs (game/assets.h's, assets_pack.c's format) are to be the same byte for byte, but their makers'
 *    versions: the folder's 0, the first run's its game_assets_version. Where they differ it says what: a
 *    piece of the programs' data (its address, and where in it), a link or a unit of one, or a part of the media (a
 *    tile, the sprite words, a WAV, the groups' samples, a sound). It ends with 0 when nothing differs, 1 when
 *    something does, 2 when a pack cannot be made.
 */
#include "game/assets.h"
#include "game/extract.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define HEAD_SIZE       16u            /* "ORAP", the pack's version, the tables', the maker's */
#define MAKER_AT        12u
#define TILE_COUNT      0x8000u
#define SOUNDS          0x200u
#define WAV_NAME        128u
#define SHOWN_MOST      12             /* differences listed; the rest are counted */

#define USAGE "Usage: orunners_assets_check ROM FOLDER | --extract ROM PACK | --pack FOLDER PACK\n"

/* A pack's bytes, read in order */
typedef struct
{
	uint8_t *bytes;
	size_t size;
	size_t at;
} pack;

static unsigned long differences;

static int read_pack(const char *path, pack *into)
{
	FILE *input = fopen(path, "rb");
	long size;

	memset(into, 0, sizeof(*into));
	if (!input)
		return 0;
	if (fseek(input, 0, SEEK_END) != 0 || (size = ftell(input)) < (long)HEAD_SIZE || fseek(input, 0, SEEK_SET) != 0
		|| !(into->bytes = malloc((size_t)size)) || fread(into->bytes, 1, (size_t)size, input) != (size_t)size)
	{
		fclose(input);
		free(into->bytes);
		into->bytes = NULL;
		return 0;
	}
	fclose(input);
	into->size = (size_t)size;
	return 1;
}

static int get32(pack *from, uint32_t *value)
{
	const uint8_t *at = from->bytes + from->at;

	if (from->size - from->at < 4)
		return 0;
	*value = at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24;
	from->at += 4;
	return 1;
}

/* 'size' bytes (then their alignment) passed over: their place, NULL past the end */
static const uint8_t *skip(pack *from, size_t size)
{
	const uint8_t *bytes = from->bytes + from->at;
	const size_t aligned = size + (4u - size % 4u) % 4u;

	if (from->size - from->at < aligned)
		return NULL;
	from->at += aligned;
	return bytes;
}

static void differs(const char *what)
{
	if (differences++ < SHOWN_MOST)
		printf("  %s\n", what);
}

/* A number of both packs: whether it is the same (said when not) */
static int same32(pack *first, pack *second, uint32_t *value, const char *what)
{
	uint32_t other;
	char line[256];

	if (!get32(first, value) || !get32(second, &other))
	{
		snprintf(line, sizeof(line), "%s: a pack ends there", what);
		differs(line);
		return 0;
	}
	if (*value != other)
	{
		snprintf(line, sizeof(line), "%s: %X, the first run's %X", what, (unsigned)*value, (unsigned)other);
		differs(line);
		return 0;
	}
	return 1;
}

/* The programs' data of both packs, region by region: whether they could be walked together */
static int compare_data(pack *first, pack *second)
{
	for (int region = 0; region < 2; region++)
	{
		const char *whose = region ? "the sound program's" : "the program's";
		uint32_t count;
		char what[256];

		snprintf(what, sizeof(what), "%s pieces", whose);
		if (!same32(first, second, &count, what))
			return 0;
		for (uint32_t index = 0; index < count; index++)
		{
			uint32_t address, size, links, units;
			const uint8_t *one, *other;

			snprintf(what, sizeof(what), "%s piece %u's address", whose, (unsigned)index);
			if (!same32(first, second, &address, what))
				return 0;
			snprintf(what, sizeof(what), "%s piece %06X's size", whose, (unsigned)address);
			if (!same32(first, second, &size, what))
				return 0;
			if (!(one = skip(first, size)) || !(other = skip(second, size)))
			{
				snprintf(what, sizeof(what), "%s piece %06X: a pack ends in it", whose, (unsigned)address);
				differs(what);
				return 0;
			}
			for (uint32_t at = 0; at < size; at++)
				if (one[at] != other[at])
				{
					snprintf(what, sizeof(what), "%s piece %06X+%X: %02X, the first run's %02X", whose, (unsigned)address,
					         (unsigned)at, one[at], other[at]);
					differs(what);
				}
			snprintf(what, sizeof(what), "%s piece %06X's links", whose, (unsigned)address);
			if (!same32(first, second, &links, what))
				return 0;
			for (uint32_t link = 0; link < links; link++)
				for (int field = 0; field < 4; field++)
				{
					static const char *const fields[] = { "place", "kind", "of what", "value" };
					uint32_t value;

					snprintf(what, sizeof(what), "%s piece %06X's link %u's %s", whose, (unsigned)address, (unsigned)link,
					         fields[field]);
					if (!same32(first, second, &value, what) && field == 0)
						return 0;
				}
			snprintf(what, sizeof(what), "%s piece %06X's units, whether it has them", whose, (unsigned)address);
			if (!same32(first, second, &units, what))
				return 0;
			if (units && (!(one = skip(first, size)) || !(other = skip(second, size))))
			{
				snprintf(what, sizeof(what), "%s piece %06X: a pack ends in its units", whose, (unsigned)address);
				differs(what);
				return 0;
			}
			for (uint32_t at = 0; units && at < size; at++)
				if (one[at] != other[at])
				{
					snprintf(what, sizeof(what), "%s piece %06X+%X's unit: %02X, the first run's %02X", whose,
					         (unsigned)address, (unsigned)at, one[at], other[at]);
					differs(what);
				}
		}
	}
	return 1;
}

/* The sound program's names of both packs: whether they could be walked together */
static int compare_names(pack *first, pack *second)
{
	uint32_t count;

	if (!same32(first, second, &count, "the sound program's names"))
		return 0;
	for (uint32_t name = 0; name < count; name++)
	{
		uint32_t address, length;
		const uint8_t *one, *other;
		char what[256];

		snprintf(what, sizeof(what), "the sound program's name %u's address", (unsigned)name);
		if (!same32(first, second, &address, what))
			return 0;
		snprintf(what, sizeof(what), "the sound program's name at %06X: its length", (unsigned)address);
		if (!same32(first, second, &length, what))
			return 0;
		if (!(one = skip(first, length)) || !(other = skip(second, length)))
			return 0;
		if (memcmp(one, other, length) != 0)
		{
			snprintf(what, sizeof(what), "the sound program's name at %06X: %.64s, the first run's %.64s", (unsigned)address,
			         (const char *)one, (const char *)other);
			differs(what);
		}
	}
	return 1;
}

/* The media of both packs: the first place they differ, named by the first pack's parts */
static void compare_media(pack *first, pack *second)
{
	const size_t start = first->at;
	size_t at = 0;
	const size_t size = first->size - first->at, other = second->size - second->at;
	pack walk = *first;
	uint32_t count;
	char what[256];

	while (at < size && at < other && first->bytes[start + at] == second->bytes[second->at + at])
		at++;
	if (at == size && size == other)
		return;
	/* (what is there: the first pack's parts walked up to it) */
	snprintf(what, sizeof(what), "the media, %zu bytes in: the first pack's end", at);
	if (skip(&walk, TILE_COUNT / 8u) && walk.at - start > at)
		snprintf(what, sizeof(what), "the media: which tiles there are");
	else
	{
		uint32_t tile = 0;
		int found = 0;

		for (; tile < TILE_COUNT && !found; tile++)
			if ((first->bytes[start + tile / 8u] >> (tile % 8u)) & 1u)
			{
				if (!skip(&walk, 256))
					break;
				if (walk.at - start > at)
				{
					snprintf(what, sizeof(what), "the media: tile %04X's pens", (unsigned)tile);
					found = 1;
				}
			}
		if (!found && get32(&walk, &count))
		{
			for (uint32_t block = 0; block < count && !found; block++)
			{
				uint32_t word, words;

				if (!get32(&walk, &word) || !get32(&walk, &words) || !skip(&walk, (size_t)words * 4u))
					break;
				if (walk.at - start > at)
				{
					snprintf(what, sizeof(what), "the media: the sprite words from %06X, %u of them (%zu bytes into the media)",
					         (unsigned)word, (unsigned)words, at);
					found = 1;
				}
			}
			if (!found && get32(&walk, &count))
			{
				for (uint32_t wav = 0; wav < count && !found; wav++)
				{
					const uint8_t *name = skip(&walk, WAV_NAME);
					uint32_t length;

					if (!name || !get32(&walk, &length) || !skip(&walk, length))
						break;
					if (walk.at - start > at)
					{
						snprintf(what, sizeof(what), "the media: the WAV %.128s", (const char *)name);
						found = 1;
					}
				}
				if (!found && get32(&walk, &count) && skip(&walk, (size_t)count * 8u) && walk.at - start > at)
				{
					snprintf(what, sizeof(what), "the media: where the groups have the samples");
					found = 1;
				}
				if (!found)
					snprintf(what, sizeof(what), "the media: sound %03X", (unsigned)((at - (walk.at - start)) / 24u));
			}
		}
	}
	differs(what);
}

/* The two packs compared: 0 the same, 1 not */
static int compare(const char *folder_pack, const char *first_run_pack)
{
	pack first, second;
	uint32_t maker;

	if (!read_pack(folder_pack, &first) || !read_pack(first_run_pack, &second))
	{
		fprintf(stderr, "The packs cannot be read\n");
		free(first.bytes);
		return 2;
	}
	printf("the folder's pack:    %s (%zu bytes)\nthe first run's pack: %s (%zu bytes)\n", folder_pack, first.size,
	       first_run_pack, second.size);
	if (memcmp(first.bytes, second.bytes, MAKER_AT) != 0)
		differs("the head: another pack's version, or another version of the game's tables");
	maker = second.bytes[12] | (uint32_t)second.bytes[13] << 8 | (uint32_t)second.bytes[14] << 16 | (uint32_t)second.bytes[15] << 24;
	if (maker != game_assets_version())
		differs("the head: the first run's pack is not of this build's assets");
	first.at = second.at = HEAD_SIZE;
	if (compare_data(&first, &second) && compare_names(&first, &second))
		compare_media(&first, &second);
	if (differences > SHOWN_MOST)
		printf("  ... %lu differences in all\n", differences);
	printf(differences ? "they differ\n" : "the same\n");
	free(first.bytes);
	free(second.bytes);
	return differences ? 1 : 0;
}

/* The pack the game makes of 'folder', into 'path' */
static const char *folder_pack(const char *folder, const char *path)
{
	const char *problem = assets_load(folder);

	return problem ? problem : assets_pack_write(path);
}

int main(int argc, char **argv)
{
	const clock_t start = clock();
	const char *problem;

	if (argc == 4 && strcmp(argv[1], "--extract") == 0)
	{
		if ((problem = game_assets_extract(argv[2], argv[3])) != NULL)
		{
			fprintf(stderr, "%s\n", problem);
			return 2;
		}
		printf("%s: the assets out of %s (%.1f s)\n", argv[3], argv[2], (double)(clock() - start) / CLOCKS_PER_SEC);
		return 0;
	}
	if (argc == 4 && strcmp(argv[1], "--pack") == 0)
	{
		if ((problem = folder_pack(argv[2], argv[3])) != NULL)
		{
			fprintf(stderr, "%s: %s\n", argv[2], problem);
			return 2;
		}
		printf("%s: the pack of %s\n", argv[3], argv[2]);
		return 0;
	}
	if (argc == 3 && argv[1][0] != '-')
	{
		char made[1100], made_first[1100];
		int result;

		/* (beside the folder: no file of another's in the way) */
		snprintf(made, sizeof(made), "%s.check-folder.assets", argv[2]);
		snprintf(made_first, sizeof(made_first), "%s.check-first-run.assets", argv[2]);
		if ((problem = game_assets_extract(argv[1], made_first)) != NULL)
		{
			fprintf(stderr, "%s: %s\n", argv[1], problem);
			return 2;
		}
		printf("the first run: %.1f s\n", (double)(clock() - start) / CLOCKS_PER_SEC);
		if ((problem = folder_pack(argv[2], made)) != NULL)
		{
			fprintf(stderr, "%s: %s\n", argv[2], problem);
			remove(made_first);
			return 2;
		}
		result = compare(made, made_first);
		remove(made);
		remove(made_first);
		return result;
	}
	fprintf(stderr, USAGE);
	return 2;
}
