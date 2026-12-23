# OutRunners on the R36S (ArkOS)

The console version of the game (`OutRunners`) on the R36S and its RK3326 kin running ArkOS (Ubuntu 19.10,
aarch64, glibc 2.30, SDL 2.30 with KMSDRM), as a port in `ports` with PortMaster's controls. It is the
Anbernic build ([ports/anbernic](../anbernic/README.md)) with what this handheld asks for:

- **glibc 2.30**: the Anbernic build asks for glibc 2.34, which ArkOS does not have
  (`GLIBC_2.34' not found`); `zig_aarch64.cmake` here builds against 2.30.
- **The buttons from PortMaster**: the launcher takes PortMaster's `control.txt`, gives SDL its mapping of the
  handheld ("GO-Super Gamepad") and starts `gptokeyb`. **SELECT + START leave the game**: Anbernic's MENU is
  joystick button 8, which on the R36S is the d-pad's up, so it is left out (`HANDHELD_MENU_BUTTON=255`).
- **Every frame drawn, the picture on the GPU** (2.0): the frames are mixed and their layers and sprites drawn by
  OpenGL ES 3 shaders on the Mali-G31, as on the other ports, so the RK3326's cores run the game and the sound
  board alone. Up to 1.4 the picture was drawn on the CPU (about 20 ms a frame with it), and a frame already past
  its time was not drawn (`ORUNNERS_FRAMESKIP=2`), which 2.0 no longer does. Where the GPU does not keep 60 frames a
  second, the game tries the CPU's picture for two seconds, once a run, and stays with the quicker of the two;
  `outrunners.log` says which.
- **Built for the Cortex-A35** (`-mcpu=cortex_a35`, Zig's name for it).

1.4 on an R36S (ArkOS 07312025, PortMaster 2026.06.23) ran at 60 frames a second, a quarter or so of the
frames not drawn in a race, with the sound whole. 2.0 on the GPU, every frame drawn, is not yet tried on one.

## Installing it (for players)

The release's package, `outrunners-VERSION-r36s.zip`, has the game without its assets in the folder `r36s`
and beside it **OutRunners R36S**, the tool (for Windows, macOS and Linux) that makes the folder `ports` of it
with your ROM set, as OutRunners Anbernic makes `PORTS` ([ports/anbernic](../anbernic/README.md)):

1. Start OutRunners R36S where it was unpacked, drop `orunners.zip` on its window and choose the card's
   `EASYROMS` partition as the output folder: `OutRunners.sh` and the folder `outrunners` (the game, the
   controls' pictures and the assets pack of your ROM set) go into its `ports`, and the other ports there
   stay as they are. Or from a command line: `OutRunners R36S --rom orunners.zip --out E:/`.
2. PortMaster must be installed (ArkOS has it). Start **Ports > OutRunners**.

The folder `outrunners` has the game's data in it: it is yours alone, never share it.

What the game says goes to `outrunners/outrunners.log`: PortMaster's device, the mapping, whether the frames are
drawn on the GPU (`gl: ...`), and every 300 frames the frames a second and a frame's time (its video, showing it).

## Building

As the Anbernic build, with this toolchain and `ORUNNERS_R36S`:

```bash
cmake -S . -B build/r36s -G Ninja -DCMAKE_TOOLCHAIN_FILE=ports/r36s/zig_aarch64.cmake -DORUNNERS_ANBERNIC=ON -DORUNNERS_R36S=ON -DCMAKE_BUILD_TYPE=Release -DORUNNERS_REFERENCE_TOOLS=OFF
cmake --build build/r36s --target OutRunners
```

It makes `build/bin/r36s/`: `OutRunners.sh` and `outrunners/OutRunners` (and `input_prompts.bmp`, `chevimanports.bmp`).
OutRunners R36S is built with the computer's games (`build/bin/OutRunners R36S`): OutRunners Anbernic's
sources (`ports/anbernic/maker`) with `ORUNNERS_R36S_MAKER`. Beside it, it finds this build in
`build/bin/r36s` and writes `build/bin/ports`:

```bash
"build/bin/OutRunners R36S" --rom rom/orunners.zip
```
