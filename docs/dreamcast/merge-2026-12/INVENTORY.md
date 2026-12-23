# Dreamcast changes to carry over (merge onto upstream, December 2026)

Every change the Dreamcast port made to files it shares with upstream, found by comparing each file with the closest upstream version of it (closest-upstream.txt; the hunks are in patches/). The port's own files (dreamcast-owned-files.txt) are kept whole.

Status: [ ] to do, [x] carried over and checked, [-] not needed any more (with the reason).

| Status | File | What it is | Lines |
|---|---|---|---|
| [x] | `console/console.h` | console_prompt_sprites; OPTIONS > SCREEN position (screen_x/y); console_ghost_export/import for the VMU | 11 |
| [x] | `console/draw.c` | console_prompt_sprites (SAVE GHOST question over a stopped frame) | 16 |
| [x] | `console/ghost.c` | ORUNNERS_NO_GHOST and ORUNNERS_GHOST_PACKED (packed TIME ATTACK ghost in little memory); ghost export/import for VMU; **the packed ghost drawn as upstream's own, frame for frame; the VMU copy read back** | 629 |
| [x] | `console/menu.c` | OPTIONS > SCREEN page (ORUNNERS_SCREEN_POSITION); Dreamcast menu entries; **SCREEN in the place of VIDEO, which every device now has** | 60 |
| [x] | `runtime/include/s32/video.h` | graphics.tile_at callback; s32_video_extra_at/used/colour (extra palette kept by drawlist.c) | 6 |
| [-] | `runtime/include/sound/chips.h` | sound_chips_pcm_observer / sound_chips_multipcm (MultiPCM on the AICA): **no chip is emulated: aica_pcm.c is the sound layer's sampler** | 6 |
| [-] | `runtime/include/sound/support.h` | Z80 timing gate (faster sound board): **no Z80 timing any more** | 37 |
| [x] | `runtime/src/assets.c` | aligned_alloc for disc DMA; unbuffered whole-file reads | 22 |
| [-] | `runtime/src/assets_media.c` | S32_PCM_CENSUS development aid: **a development aid of the old sample ROM** | 25 |
| [x] | `runtime/src/assets_pack.c` | aligned_alloc; unbuffered pack read | 7 |
| [x] | `runtime/src/game.c` | world_project_at_frame_end switch (saves ~0.5 ms a frame on DC); **as game_hash_at_frame_end: there is no projection, and the state's hash took its place** | 10 |
| [x] | `runtime/src/inflate.c` | FAST_BITS table decode (faster graphics unpack) | 51 |
| [-] | `runtime/src/sound.c` | S32_PCM_CENSUS bank logging (dev aid): **a development aid; the file is gone** | 10 |
| [-] | `runtime/src/sound_chips.c` | no 64-bit division; PCM observer calls; cycle gate: **the file is gone** | 69 |
| [-] | `runtime/src/sound_cpu.c` | no 64-bit division; block gate; faster sound CPU loop: **the file is gone: the sound program is C** | 114 |
| [x] | `runtime/src/video.c` | S32_RENDER_CENSUS (dev aid); extra palette elsewhere; tile_at | 169 |
| [-] | `src/projection.c` | 64-entry cache of handler look-ups (projection cost): **the file is gone** | 14 |
| [x] | `src/sound/midi.c` | sound_seats_split (2 PLAYERS one song in the middle); **as sound_note_is_music, which aica_pcm.c reads: one song in the middle, the effects at the sides** | 9 |
| [x] | `src/sound/sound.h` | sound_seats_split declaration | 2 |
| [x] | `ports/headless/main.c` | the drawlist check and the loading screen's pictures (DL_CHECK), S32_RENDER_CENSUS | 27 |
| [x] | `.gitignore` | the Dreamcast's build products | 6 |

(The last two were found by a second pass over every file of the 0.5.2 tree, not only runtime/, src/ and console/.)

Dreamcast-owned paths (kept whole): ports/dreamcast/, tools/dreamcast/, docs/dreamcast/, README.md, plus the release behaviour listed in README (0.2 to 0.5.2): 240p, flicker filter off in 1P, OPTIONS > SCREEN, VMU saves and ghosts, SOUND volumes on the AICA, 2 PLAYERS, GDEMU/DreamPSU notes.

## New with the merge

- aica_pcm.c: the AICA is the game's sampler (sound/sampler.h); SOUND_SAMPLER_PLAYS in sound_layer.c.
- VIDEO_LAYER_ON_BOARD: the video layer's memories are the board's; nothing is copied each frame.
- Memory: ASSETS_SAMPLES_ELSEWHERE, ASSETS_LAYOUT_APART (core.layout), S32_MEMORIES_GIVEN, ORUNNERS_ROUTES_SMALL, the main
  PowerVR list in parts, task stacks of 48 KiB, the game's code at -O2. Free in a race (Flycast): 515 KiB; the largest free
  block 544 KiB (0.5.2: 434).
- The loader's native records found by an index (assets.c run_chains).

## Checked

- Host, this configuration as a 32-bit program against outrunners-port main (after 2.0.5), every frame's picture the same:
  the menus 3,000 frames, 2 PLAYERS 14,000, FULL 40,000, REVERSE 30,000, CLASSIC, TIME ATTACK and two arcade routes 20,000 each.
- Flycast, the same scripted race as 0.5.2: about 4.8 ms of work a frame against 7.9.
- Not yet on a console.
