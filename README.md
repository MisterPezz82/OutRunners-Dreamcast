# OutRunners for Dreamcast

A native **Sega Dreamcast** port of **OutRunners** (Sega, arcade, 1992). It runs the game's own logic and
uses its own PowerVR renderer and AICA sound.

It's built on [cheviman/outrunners-port](https://github.com/cheviman/outrunners-port), the native port of
the verified C decompilation of the arcade game. All the game code comes from there; this repository adds the
Dreamcast port. Upstream's own README is kept at [docs/UPSTREAM_README.md](docs/UPSTREAM_README.md).

> ### Bring your own ROM
> **This repository contains no Sega data**: no graphics, sound, music or program tables from the arcade ROMs.
> You build the disc yourself from your own, legally owned ROM set, and the disc you make is for your own use.
> Please don't share disc images.

## Status

**Version 0.6.0.** Download it from [Releases](https://github.com/MisterPezz82/OutRunners-Dreamcast/releases).
Played on a Dreamcast with GDEMU during development.

New in 0.6.0, brought up to the PC version 2.0.5 ([cheviman](https://github.com/cheviman/outrunners-port)), whose
arcade program is now completely decompiled, sound board included:
- **Faster.** The arcade's sound processor is no longer emulated: its program is native code now, and the
  Dreamcast's sound chip plays the notes. In an emulator, the same one-player race takes about 40% less work a
  frame than 0.5.2 (4.8 ms against 7.9). It loads about 2.5 seconds slower.
- **FULL and REVERSE:** the scenery at a change of stage fades instead of cutting.
- **The first lap after QUIT GAME or RESTART** starts at 0; it started some 10 seconds on.
- **OPTIONS > SOUND > MUSIC BUTTON:** Y is the cabinet's radio button again (the song, the station, back to the
  song). ALL SONGS is 0.5's way round every song and the station.
- **OPTIONS > STEERING > TYRE SLIP:** a vibration pack shakes lightly while your tyres slide.
- **Saved to the VMU:** MUSIC BUTTON, TYRE SLIP and 2P MUSIC, with the other options.

New in 0.5.2: **the picture's place on a TV.** The 240p picture sits 10 lines higher (it was low on CRTs), and
**OPTIONS > SCREEN** moves it left, right, up or down (16 steps each way, CENTRE to reset) to suit your TV; the
setting is saved to the VMU with the others.

New in 0.5.1: **a sharp picture at 240p.** On RGB/SCART, S-Video and composite the picture was blurred: the
PowerVR's flicker filter, meant for 480i, was blending each line with its neighbours. It is now off in 1 player
(2 PLAYERS, at 480i, keeps it). VGA was not affected.

New in 0.5, brought up to the PC version 1.4.0 ([cheviman](https://github.com/cheviman/outrunners-port)):
- **OPTIONS > SOUND:** MUSIC, EFFECTS and VOICE volumes set apart, so the DJ can be turned down under the
  songs. On the Dreamcast this is done on its own sound chip, at no cost to the game.
- **The radio's MUSIC button** goes round the songs and the station, as on the PC.
- **REVERSE** starts at AUSTRALIA without the people over the water.
- **The northern lights** are see-through.
- **The decompiled game's latest code** (its variables, state and code tables reorganised). Its extra cost
  on the Dreamcast was cut back to about a quarter of a millisecond a frame.

New in 0.4, mostly speed:
- **A reworked renderer.** Most background tile planes are drawn cell by cell from a store of the tiles'
  16-colour graphics in video memory, with the PowerVR colouring them from its palette memory, so a change of
  a stage's colours costs nothing.
- **Less work each frame.** The background planes only look at cells that changed or just came into view, and
  the text layer skips unchanged rows.
- **The sound board's program runs about a third faster.**
- **Cheaper sprites.** Sprites find their textures and palette slots far more cheaply, and the palette memory
  is shared better, so far fewer sprites need full-colour textures.
- **Result:** in one player, a race now leaves roughly half of every frame spare. On a real Dreamcast, one
  player runs much better than in 0.3.
- **Fixes:**
  - the garbage at the road's edges where a stage's colours change is about 95% gone;
  - 2 PLAYERS: a slowdown when memory ran short, and items at the end of a busy frame not being drawn;
  - no more noise on the route map as it appears.
- **From the PC version** ([cheviman](https://github.com/cheviman/outrunners-port)):
  - Jingle Bell on the radio;
  - REVERSE's and FULL's backgrounds and road in the game's own colours, and REVERSE's finish;
  - QUIT GAME stops the race's sound;
  - the route map's land under the sea and landmarks;
  - OPTIONS > 2P MUSIC;
  - the decompiled game's latest code.

Known issues:
- **Dropped frames:** the busiest stretches can still drop a frame to keep the game and its music at full
  speed. It happens more often in 2 PLAYERS, which also draws large scenery at half resolution.
- **Ghost lines:** a VMU ghost can take a slightly rounder line than the original run through hard corners or
  crashes.
- **Sound:** vibrato and tremolo are the Dreamcast sound chip's nearest, not exact.
- **No NETWORK mode.**
- **DreamPSU:** on a Dreamcast fitted with a DreamPSU replacement power supply, the music can be garbled or
  missing, voices and effects drop out, and forks can lead to the wrong stage. Reproduced on a PAL console: the
  same disc and GDEMU work correctly with the original Dreamcast PSU. The port runs the console at full load and
  streams from the disc throughout, which looks to be more than that supply copes with. Use the stock PSU or
  another replacement ([#2](https://github.com/MisterPezz82/OutRunners-Dreamcast/issues/2)).

## Making the disc

You need:
- your OutRunners ROM set as MAME names it: **`orunners.zip`** (the World set);
- **Windows 10 or 11** (the release package includes everything else), or **Linux/WSL** with `python3`, a C
  compiler and [mkdcdisc](https://gitlab.com/simulant/mkdcdisc) 0.0.4 or later.

Using the release package
([Releases](https://github.com/MisterPezz82/OutRunners-Dreamcast/releases), `OutRunners-DC-0.6.0.zip`):
- **Windows:** drag `orunners.zip` onto `make_disc.bat`, or run it and choose the zip.
- **Linux/WSL:** `./make_disc.sh /path/to/orunners.zip`

It takes two or three minutes. It checks and extracts your ROM set, converts the data for the Dreamcast, and
builds `output/OutRunners.cdi`. That file works with GDEMU, MODE, emulators (Flycast, Redream) or a CD-R. For
GDEMU, copy it into a new numbered folder on the SD card.

## Picture

| Cable | Output |
|---|---|
| VGA box or cable | **480p**: the arcade's 320 × 224 picture at exactly twice its size, each pixel and line doubled by the video hardware. Sharp, with no scaling shimmer or blur. |
| RGB/SCART, S-Video, composite | **240p at 60 Hz**, progressive, like the arcade board's own picture, on PAL consoles too (at 50 Hz the game would run slow). Your TV must accept 60 Hz. |
| 2 PLAYERS (any cable) | Two 320 × 224 races side by side in a 640 × 480 picture with black bars: **480p** on VGA, **480i** on the other cables (in this mode only). The screen goes black for a moment as the mode changes. |

## Menus

Press Start on the title screen:

| Menu | What's in it |
|---|---|
| **ARCADE** | The arcade game, one player, free play |
| **2 PLAYERS** | Both players in one race, side by side. Shown when a second controller is plugged in. |
| **& KNUCKLES** | CLASSIC (the arcade game with a little more time; a second player can join with Start), TIME ATTACK (no time limit, racing your fastest run as a see-through ghost car), FULL (all the stages in one race), REVERSE (from a goal back to the start) |
| **OPTIONS** | DIFFICULTY, TIME, SCREEN (the picture's place on a TV), SOUND (VOLUME, MUSIC, EFFECTS, VOICE, MUSIC BUTTON), SOUND TEST, STEERING (the stick's dead zone and sensitivity, the D-pad's steering speed, vibration, tyre slip, an input test), FPS, 2P MUSIC (in 2 PLAYERS, player 1's radio alone or both) |

In a race, Start pauses the game: CONTINUE, RESTART or QUIT GAME. DIFFICULTY sets the traffic and rivals, and
TIME sets the seconds each stage gives you. If the arcade game is too hard to finish, turn TIME down too.

## 2 PLAYERS

- **Picture:** the two races are shown side by side, each at the arcade's own 320 × 224.
- **Controller:** the second player uses the controller in port B (or the next port with one), with the same
  controls.
- **Sound:** player 1's music plays from both speakers (OPTIONS > 2P MUSIC chooses player 1's radio alone or
  both). Each player's engine and effects come from their own side: player 1 on the left, player 2 on the
  right.
- **Detail:** large scenery is drawn at half resolution in this mode, so that two races fit in each frame.

## Time Attack ghosts

TIME ATTACK records each run and races your fastest one again as a see-through car. After a run faster than any
before, the game asks **SAVE GHOST**:
- **SAVE TO VMU** keeps it on the VMU, in a file called `ORGHOST` (about 23 blocks for a five-minute run). A
  saved ghost is loaded when the game starts.
- **DO NOT SAVE** keeps it only until the console is switched off.

To fit on a VMU, the run is stored as the car's position once a second, with the moments in between filled in
on a smooth curve. That's why the ghost can take a slightly rounder line than you did through a hard corner or a
crash. Playing 2 PLAYERS clears the ghost from memory because it needs the room, so TIME ATTACK reads the saved
one from the VMU again.

## Controls (standard controller, port A)

| Dreamcast | In the game | In the menus |
|---|---|---|
| Analogue stick | Steer (small centre dead zone) | Move |
| D-pad left / right | Steer: the wheel turns while held, at the speed set in OPTIONS > STEERING | Move |
| R trigger (analogue) | Accelerate | |
| L trigger (analogue) | Brake | |
| A / B | Gear shift | A picks a line, B goes back |
| Start | Start; pause a race | Pick a line |
| Y | The radio's MUSIC button (OPTIONS > SOUND > MUSIC BUTTON) | |
| D-pad up / down | Previous / next music (every car can play all ten songs; the hidden Jingle Bell is on the way round, between Last Wave and Magical Sound Shower) | Move |
| A + B + X + Y + Start | Soft reset: ends the game and goes back to the title | |

The game runs on **free play**, so there's no coin button. A vibration pack shakes when the cabinet's wheel
motor would, for example in a crash or off the road. A second controller has the same controls for player 2.

**Changes since 0.1:** Start now opens the menu and pauses a race, A and B work the menus, the D-pad turns the
wheel gradually instead of snapping to full lock, and X no longer inserts a coin.

## Saving

Course records, the game's settings, the OPTIONS menu's settings and its bookkeeping are saved to the first
VMU found, in a file called `ORUNNERS` (about 2 blocks), and loaded when the game starts. Records and settings
are saved within ten seconds of a change; the rest is saved at most every five minutes. A Time Attack ghost you
choose to save goes in a second file, `ORGHOST`.

## Sound

The arcade board serves two cabinets and sends each seat's sound to one speaker. Here both sides go to both
speakers in one-player games, so the music and effects are centred. For 2 PLAYERS, see above.

The arcade draws the mist at **Niagara Falls** on two frames out of four, which an arcade monitor blended into a
haze. On a modern screen that flickers (it does in the PC version too), so here it is drawn half see-through
every frame instead. Cars are never affected.

## Getting it onto a Dreamcast

The PC port runs the arcade game's logic and draws every frame in software, which a modern computer does
without effort. A Dreamcast has a 200 MHz processor, 16 MB of memory and 8 MB of video memory, and the game's
graphics and sound alone are more than the whole console holds. Most of this port is the work of fitting it in
and keeping it at 60 frames a second:

- **The picture isn't drawn in software.** Most of the arcade board's tile planes are drawn cell by cell from
  a store of the tiles' 16-colour graphics in video memory, with the PowerVR colouring them from its palette
  memory, so a change of colours costs nothing. The sky and ground, whose lines scroll one by one, are kept as
  textures, and only the cells that change are redone. Sprites are PowerVR textures, built, cached and thrown
  out as the scenery goes by; 16-colour ones share palettes, so one drawing serves every colour.
- **The data streams.** The graphics and samples stay compressed on the disc and are read in small pieces in
  the background while you play, so the race never waits for the disc.
- **The sound board is native.** The arcade sound board's program runs as ordinary code, with no processor to
  emulate, and the Dreamcast's sound chip plays its samples directly.
- **Every frame has a budget.** A frame's work is budgeted in microseconds. Whatever can't be prepared in time
  waits a frame, far scenery first; the player's car and the road never wait.

The emulators were the other half of the trouble. A build that ran perfectly in Flycast crashed, dropped
sprites, lost its music or showed warped textures on a real console, each time for a reason the emulator
hides:
- the real processor traps on unaligned memory access;
- the real video chip is still drawing one frame while the next is being prepared;
- it interpolates texture coordinates less exactly;
- the real disc and sound hardware are far slower to feed.

Each of those was found from videos of a console and fixed one at a time. If something looks right in an
emulator and wrong on your Dreamcast, that's a bug worth reporting.

## Building from source

You need a [KallistiOS](https://github.com/KallistiOS/KallistiOS) toolchain (an SH4 cross-compiler and KOS).
Clone with the submodules (`lan` and `tools/core` are upstream's own repositories):

```bash
git clone --recurse-submodules https://github.com/MisterPezz82/OutRunners-Dreamcast.git
cd OutRunners-Dreamcast
source /opt/toolchains/dc/kos/environ.sh
cd ports/dreamcast
make runtime-check game-check prototype      # -> build/outrunners-prototype.elf
```

The disc builder (`make_disc.py`, with its `.bat` / `.sh` wrappers) is in `ports/dreamcast/dist/`. The
host-side tools (asset packing, the AICA ADPCM encoder, draw-list checks, Flycast test scripts) are in
`tools/dreamcast/`. The renderer's design notes are in
[docs/dreamcast/PVR-RENDERER-DESIGN.md](docs/dreamcast/PVR-RENDERER-DESIGN.md).

## Where things are

| Path | What's there |
|---|---|
| `ports/dreamcast/` | The port: KallistiOS start-up and tasks, PowerVR renderer (`pvr/`), AICA PCM sound, input, VMU saves, streamed media and the page cache, the disc builder (`dist/`) |
| `tools/dreamcast/` | Host tools and tests for the port |
| `runtime/`, `console/` | Upstream's runtime and console layer, with small changes for the Dreamcast |
| `docs/dreamcast/` | Renderer design and controls |

## Yes, AI helped (a lot)

Full disclosure: this port was built with heavy help from AI coding tools: OpenAI's Codex as project
manager, a local Qwen model (via Ollama) doing bounded implementation tasks, and Anthropic's Claude for
debugging, reviews and write-ups. Call it artisanal, hand-tested slop. 🤖🏎️

The slop got checked, though:
- **Builds:** every change was built and reviewed.
- **Emulator:** behaviour was checked in Flycast.
- **Real hardware:** the console-only bugs (unaligned accesses, the video chip's timing, texture
  interpolation) were found from videos of a real Dreamcast and fixed one by one. Test builds are played on a real
  Dreamcast with GDEMU.

If you find a bug, it's probably the robots. Report it anyway.

## Licence and credits

- **Dreamcast port:** Pezz82. The OutRunners C reconstruction and the PC version are by Sebastian Toyos
  (cheviman).
- **Game code and port:** BSD 3-Clause, see [LICENSE](LICENSE). The upstream project is © Sebastian Toyos
  ([cheviman](https://github.com/cheviman)). Third-party licences inside the tree (for example
  `ports/sdl2/prompts/License.txt`) are unchanged.
- **Upstream:** [cheviman/outrunners-port](https://github.com/cheviman/outrunners-port),
  [arcade-decomp](https://github.com/cheviman/arcade-decomp) and
  [arcade-lan](https://github.com/cheviman/arcade-lan). This port wouldn't exist without them.
- **Other projects:** [KallistiOS](https://github.com/KallistiOS/KallistiOS) and
  [mkdcdisc](https://gitlab.com/simulant/mkdcdisc) are separate projects under their own licences.
  [Flycast](https://github.com/flyinghead/flycast) was used for testing.
- **OutRunners** is © SEGA. This is an unofficial fan project and isn't affiliated with or endorsed by SEGA.
