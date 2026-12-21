# Dreamcast changes to carry over (merge onto upstream, December 2026)

Every change the Dreamcast port made to files it shares with upstream, found by comparing each file with the closest upstream version of it (closest-upstream.txt; the hunks are in patches/). The port's own files (dreamcast-owned-files.txt) are kept whole.

Status: [ ] to do, [x] carried over and checked, [-] not needed any more (with the reason).

| Status | File | What it is | Lines |
|---|---|---|---|
| [ ] | `console/console.h` | console_prompt_sprites; OPTIONS > SCREEN position (screen_x/y); console_ghost_export/import for the VMU | 11 |
| [ ] | `console/draw.c` | console_prompt_sprites (SAVE GHOST question over a stopped frame) | 16 |
| [ ] | `console/ghost.c` | ORUNNERS_NO_GHOST and ORUNNERS_GHOST_PACKED (packed TIME ATTACK ghost in little memory); ghost export/import for VMU | 629 |
| [ ] | `console/menu.c` | OPTIONS > SCREEN page (ORUNNERS_SCREEN_POSITION); Dreamcast menu entries | 60 |
| [ ] | `runtime/include/s32/video.h` | graphics.tile_at callback; s32_video_extra_at/used/colour (extra palette kept by drawlist.c) | 6 |
| [ ] | `runtime/include/sound/chips.h` | sound_chips_pcm_observer / sound_chips_multipcm (MultiPCM on the AICA) | 6 |
| [ ] | `runtime/include/sound/support.h` | Z80 timing gate (faster sound board) | 37 |
| [ ] | `runtime/src/assets.c` | aligned_alloc for disc DMA; unbuffered whole-file reads | 22 |
| [ ] | `runtime/src/assets_media.c` | S32_PCM_CENSUS development aid | 25 |
| [ ] | `runtime/src/assets_pack.c` | aligned_alloc; unbuffered pack read | 7 |
| [ ] | `runtime/src/game.c` | world_project_at_frame_end switch (saves ~0.5 ms a frame on DC) | 10 |
| [ ] | `runtime/src/inflate.c` | FAST_BITS table decode (faster graphics unpack) | 51 |
| [ ] | `runtime/src/sound.c` | S32_PCM_CENSUS bank logging (dev aid) | 10 |
| [ ] | `runtime/src/sound_chips.c` | no 64-bit division; PCM observer calls; cycle gate | 69 |
| [ ] | `runtime/src/sound_cpu.c` | no 64-bit division; block gate; faster sound CPU loop | 114 |
| [ ] | `runtime/src/video.c` | S32_RENDER_CENSUS (dev aid); extra palette elsewhere; tile_at | 169 |
| [ ] | `src/projection.c` | 64-entry cache of handler look-ups (projection cost) | 14 |
| [ ] | `src/sound/midi.c` | sound_seats_split (2 PLAYERS one song in the middle) | 9 |
| [ ] | `src/sound/sound.h` | sound_seats_split declaration | 2 |

Dreamcast-owned paths (kept whole): ports/dreamcast/, tools/dreamcast/, docs/dreamcast/, README.md, plus the release behaviour listed in README (0.2 to 0.5.2): 240p, flicker filter off in 1P, OPTIONS > SCREEN, VMU saves and ghosts, SOUND volumes on the AICA, 2 PLAYERS, GDEMU/DreamPSU notes.
