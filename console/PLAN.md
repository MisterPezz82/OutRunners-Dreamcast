# The console build: what it will change, and in what order

The port builds two games from the same decompiled program, as segasonic-port does:

- **OutRunners Arcade**: the decompiled game as it is, the same frame by frame as the reference (both
  cabinet screens side by side, coins, the test mode).
- **OutRunners**: the console version, the arcade game made for playing at home. The game's functions
  `console/replaced.txt` lists get the console's own versions (`console/*.c`, `ORUNNERS_CONSOLE`); their
  definitions in `src/` are written as `CONSOLE_ORIGINAL(name)`, which is `original_name` in the console
  build and the game's own name in the arcade one, so the arcade build runs the same program.

What changes the decompilation (src/, symbols.txt, tools/, runtime/) is done in outrunners-decomp and
merged here; this repository adds console/, the ports and their documents.

## What the game has to build on

- **Two seats, two screens.** Seat 1 is the left screen (screen block 208000, I/O chip 1, the window's
  left picture, the keyboard's player); seat 2 the right one (218000). Each runs its own frames, at 30 a
  second, swapping tasks every VBLANK; they share video RAM (seat 1 draws on NBG0 and NBG2, seat 2 on NBG1
  and NBG3) and the text layer. Both screens are 320 x 224 (video control bit 15 clear).
- **A one player game** takes the seat whose start is pressed; the other screen waits for challengers
  (game mode 7, link.c) for the entry time, then goes back to the title. **Two players** on one cabinet:
  the second start in the entry time joins the same race (race_entries_update); the first car past a fork
  takes everyone that way.
- **Sound**: each seat's requests go to their own command byte and their own copy of the MIDI handler;
  seat 1's notes are panned to the left speaker only, seat 2's to the right (pans 7 and 9, nothing on the
  other side). The two seats share the MultiPCM's 24 voices: a hidden seat that plays can take voices from
  the one shown.
- **Coins**: with free play (coin setting 26, `free_play` FF) coins are not counted and every seat's
  prompt is TURN THE IGNITION KEY with its key; the credit line says FREE PLAY. There is no PRESS START.
- **No debug mode**, used or unused. What there is: the test mode's settings (below); `flip_screen` (in
  the EEPROM, no test mode item); the staff credits code in the car presentation (shift down twice, up
  twice, left, right, left, right, brake, gas); unused, a kanji text viewer on the bitmap layer, a timing
  counter on the text layer, and the FBI and EPA notices unpacked at boot and never shown.
- **The test mode's settings**: GAME ASSIGNMENTS: difficulty 1-8 (the traffic), time difficulty -5..+5
  seconds by stage (PRE-STAGE, STAGE 1-4, FINAL STAGE; the program reads them one stage early and never
  the last), steering wheel reaction (the wheel's motor), advertise sound; COIN ASSIGNMENTS; NETWORK
  ASSIGNMENTS: stand alone, master or slave, cabinet 0-3, ISDN; volume (the six analog controls' range);
  SOUND (the 122 sounds); BOOKKEEPING; BACKUP DATA CLEAR.
- **Pictures**: the title (two scrolling tilemaps, the logo, its oval board, SEGA and (C) SEGA 1992 as
  sprites); the ranking's course panoramas across both screens; the route map's world map (two zoomable
  tilemaps); the car presentation's checked backdrop; car select's frames and turntable; the name entry's
  certificate; the WELCOME OUTRUNNERS letter. Nothing shows at boot but the cabinet's LCD (SEGA
  Enterprises).
- **The map**: 31 stages (0 the pre-stage, then levels of 2, 4, 6 and 8 stages, then the ten goals 15-1E,
  Australia to Kenya); each fork has two branches, by the side of the road (fork_next_stages). Everything
  that loads a stage reads the screen's first_stage: the demo races already start on any stage, a game
  always on 0 (the checkpoint count, the goal test, the route map and the start time assume it).
- **The link**: up to four cabinets (cabinet 0-3, master and slaves), 8 players, through the link board
  (EPR-15033); the board model has it with no other cabinet on the line (runtime/src/machine.c, MAME's
  simulation).

## The guidelines (Sebas, 29-10-2026)

1. **The build.** console/ and console/replaced.txt; the core's decompiler (arcade-decomp) writes
   CONSOLE_ORIGINAL for a game's console list beside BOARD_ORIGINAL for the board's (nothing changes where
   a game has no list); `OutRunners` and `OutRunners Arcade` (windows, .apps), a headless console build
   for scripted checks with `--actions` (the console's actions, for screenshots and checks); an icon of our
   own (tools/make_icon.py), nothing of the game's in the executables. As SegaSonic NSP and SegaSonic APK
   do, the Switch's and Android's makers take a picture of the player's own as the icon (icon.jpg beside
   them, 256 x 256): Sebas's is the arcade flyer's art, which stays out of the repository (Sega's).
2. **One screen.** The console shows seat 1's screen, the left one, and not the right one, whose task
   still runs (the program runs both seats). 2 PLAYERS shows both, side by side or one over the other (an
   option: HORIZONTAL, VERTICAL).
3. **One sound.** Both speakers get what is heard (the mix of the chips' outputs, runtime/src/sound_chips.c,
   after the hashes): in one player games the seat shown, in 2 PLAYERS both; the hidden seat kept silent at
   its source, so that it takes no voices.
4. **No coins.** Free play always, ARCADE too: no INSERT COIN and no credit line; the ignition key prompt
   stays, as the game's own start prompt.
5. **The SEGA presentation.** Before the title, a screen of its own: the title's SEGA (the sprite
   `title/title_pictures` row `sega_logo`, 64 x 16, 4 bits), large with the board's sprite zoom, its
   letters dark; cars race across it, as the title's logo cars race across the logo, and the letters
   light up as they pass, with the sound of an engine starting (sound 21, as a game starts); then, once
   its roar is over, the game's own voice of SEGA's (the test mode's sound 107: sound 58 of sound set A,
   the sound program back on its set 0 after it), and the title.
6. **The title's menu**, over the title (the logo and the palm beach), where INSERT COIN was:
   - ARCADE: the arcade game, one player, free play.
   - 2 PLAYERS: both seats, head to head (the game's own two player race), the second screen shown.
   - DELUXE, the modes of our own:
     - TIME ATTACK: a course or a route against the clock, best times kept.
     - FULL: every course, level by level: the pre-stage, then the 2 of the first level, the 4 of the
       second, the 6, the 8 and the 10 goals, 31 in all (stage 0 to 1E, the map's order), in one race:
       whichever branch the player takes at a fork leads to the next course, and the goals fork to the
       next one as well, as REVERSE's do, but the last.
     - REVERSE: the route from the hardest stages to the easiest. The goal it starts at is picked as
       SegaSonic's STAGE SELECT picks a level: on the route map (the game's own, its world map and its
       routes), each goal a marker, and the route shown from the top down, from the goal to the
       pre-stage; each fork leads back a level (first_stage for the start). The courses run as they
       are, not mirrored.
   - OPTIONS (Sebas):
     - CONTROLS: the buttons: each action's keys and game controller buttons, with Kenney's icons, kept
       in a file.
     - DIFFICULTY: the test mode's 1-8 (the traffic).
     - TIME: the test mode's seconds by stage (-5..+5: PRE-STAGE, STAGE 1-4, FINAL STAGE).
     - SOUND TEST: the game's sounds and songs.
     - VIDEO: WINDOW, FULL SCREEN, PIXELS, WIDE, the 2 PLAYERS layout.
     - VOLUME, as SegaSonic's.
     - BACK.
   - EXIT.
   OPTIONS over the title's opening: the palm beach in the dusk, dark, with the cars going by. DELUXE's
   pages over the ranking's course panoramas or the route map's world map.
7. **Video.** PIXELS as in SegaSonic: sharp, smooth (sharp bilinear), plain bilinear, and CRT (scanlines,
   a phosphor mask, a little vignette). WIDE: a 16:9 picture as SegaSonic's: the board's 416 pixel mode,
   the game drawing 48 more pixels at each side (the road, the tilemaps, the sprites the game leaves out
   past the edges).
8. **Kenney** (CC0): the letters of the window's own messages (Kenney Mini, as SegaSonic's
   ports/sdl2/font) and the controls' icons (Input Prompts Pixel, ports/sdl2/prompts) in CONTROLS.
9. **The ports**: the same as SegaSonic's: Windows, Linux and macOS from the CI with a package each; the
   Nintendo Switch (an .nsp made on the player's computer by OutRunners NSP), Android (an APK made by
   OutRunners APK, touch controls) and Anbernic's H700 handhelds. Of the devices, only the Switch has
   2 PLAYERS, side by side only; WIDE on the Switch and Android, not on Anbernic's handhelds (4:3).
   Android's touch controls, as few as the race needs (Sebas): the wheel, gas and brake; the gear
   buttons only with the manual transmission chosen in the car select (none with the automatic); the
   music (the radio) a small oval button at the bottom.
10. **Network**: up to 8 players, each on a device of their own: the game's own link of four cabinets.

## Done (29-10-2026)

- The build: CONSOLE_ORIGINAL in the core (arcade-decomp, its console-original branch), console/, `OutRunners`
  and `OutRunners Arcade`, orunners_console_headless with `--actions` (tests/console/). The arcade build is
  the same as the reference in the scenarios.
- One screen (the left seat's; both in 2 PLAYERS), one sound (sound_chips_join_sides; the right seat's
  requests dropped while it is not in a game), free play (load_settings), no credits line, no coin or
  operator's switches.
- The SEGA presentation (presentation.c): the title's SEGA four times its size on black, dark under a
  shadow that the three cars racing across it take away, the engine (sound 21), the fades; START skips it.
  The boot goes straight to it: no NETWORK CHECK on the screens (network_check_stand_alone).
- PRESS START in the attract mode (the prompt's message and ignition key end at once); the title's menu
  under the logo; OPTIONS over the title's opening, darkened: CONTROLS (two columns, Kenney's Input
  Prompts Pixel drawn by the window, controls.ini), DIFFICULTY by name, TIME by stage, VIDEO, VOLUME, SOUND
  TEST. DIFFICULTY and TIME reach the races at once (console_settings_to_race) and the EEPROM.
- 2 PLAYERS: both seats in one race, the window's two screens side by side or one over the other.
- PIXELS: sharp, smooth, bilinear, CRT. WIDE.
- & KNUCKLES (DELUXE's name, Sebas): TIME ATTACK with the fastest run's ghost, see-through, while it is on
  the player's route (ghost.c); REVERSE from the goal picked, its start line in the pre-stage's colours
  (the video's extra palette) and its finish where the pre-stage's fork was; FULL, the 31 courses in one
  race, its total time at the goal (routes.c); REVERSE's goal picked on the route map of the race's end,
  whole, its ten goals, a car driving to the one picked (route_select.c); CLASSIC, the arcade's game as it
  is (WAITING FOR CHALLENGERS, the right seat's START joins, its screen shown).
- The menu's song (Magical Sound Shower) and sounds (the name entry's letters); one player with no
  WAITING FOR CHALLENGERS (waiting_banner_show); WIDE on every screen; the pause in a race (Escape, Enter,
  a game controller's Start): the frame in grey, PAUSE, CONTINUE and QUIT GAME in the game's letters (the
  video's overlay of sprites).

## Done (30-10-2026)

- The devices' menus (console/menu.c): no VIDEO on a game device, its picture fixed (WIDE on the Switch,
  4:3 on Anbernic's handhelds, smooth pixels); CONTROLS on Anbernic's handhelds only; 2 PLAYERS on the
  Switch only, side by side; no EXIT where the system leaves games (the Switch).
- The Switch (ports/switch): the game as an .nro with the pack in its romfs and as the .nsp's pieces,
  devkitPro's toolchain; the game's two tasks on stacks of their own without ucontext (runtime/src/tasks.c,
  aarch64: the Switch and Android); OutRunners NSP, SegaSonic NSP's with the pack made from the ROM set
  (ports/switch/nsp/rom_pack.c); tools/check_nsp.py. Runs on Eden (an emulator), the .nro and the .nsp.
- The video draws the screens the window shows alone (s32_video_show_screens): the left one in a one player
  game, its layers, sprites and mixing; the headless runs draw both.
- OutRunners Anbernic (ports/anbernic/maker), as OutRunners NSP (Sebas): PORTS for the handheld's card from
  the game's Anbernic build (build/bin/anbernic, no assets in it) and the player's ROM set, written beside
  the tool or straight into the card's Roms.
- Android (ports/android): libmain.so and the APKs with the NDK and the SDK's tools, without Gradle; the touch
  controls (ports/sdl2/touch.c: the wheel, GAS, BRAKE, START, the gears with the manual transmission alone,
  MUSIC a small oval at the bottom); OutRunners APK, SegaSonic APK's with the pack made from the ROM set.
- The project's icon (tools/make_icon.py): a steering wheel on a sunset, for the builds without a picture of
  the player's own; since 1.0 Sebas's car on that sunset (ports/sdl2/icon/car.png, a picture he took from a
  Steam page that offers it free to use). Sebas's own (local/, never committed): the car for the computer, the flyer for the
  Switch, the title's oval for Android.
- REVERSE's map: no pause over it (it is the race's step 5), so START confirms the goal.
- WIDE 16:9 and 20:9 (Sebas): OPTIONS > VIDEO's WIDE OFF, 16:9 (48 columns more at each side, 416) or 20:9
  (88, 496); Android takes 20:9 where its screen is twice as wide as high or more, the Switch 16:9. 16:9's
  frames the same as before (but VIDEO's line); REVERSE's map kept within its right edge at 20:9.
- REVERSE's time turned round (Sebas: its first course, a goal's, the longest, ran out at 40 seconds): the
  start 99 seconds, the clock's most beside FINAL STAGE (the setting the car adds to its 40, for that one
  start), and the 59 more taken back from the last checkpoints (the pre-stage's gives nothing, the first
  level's 13): the race's whole time the game's own, its margin at the start.

- The computers' executables' icon: the project's wheel (ports/sdl2/icon: a resource on Windows, which SDL
  gives the window, the .apps' on macOS, a picture beside them on Linux); on Windows a picture of the
  player's own where the computer has one (local/icon_pc.png or ORUNNERS_PC_ICON, made an .ico as CMake
  configures): Sebas's, the car.
- The CI (.github/workflows/build.yml, as SegaSonic's): the Switch's .nsp pieces, Android's base APK and
  Anbernic's game built each in its own job, in every computer's package beside OutRunners NSP, OutRunners APK
  and OutRunners Anbernic, with docs/package/README.txt; a tag v* makes a release of the packages.

- Android on a tall screen (Sebas's Fold open): the picture at the top, the touch controls in the room under it,
  as large as it lets them, and between the wheel and the pedals the game's own route map (Sebas: the game's
  pictures, nothing made up): the right seat, unseen with one player, shows the close-up map the game drives
  after a race, its car as far along the route as the race's (console/side_map.c), and the port draws that
  screen there; a phone's screen as before. ORUNNERS_TOUCH_TEST: the touch controls in a computer's window,
  the mouse a finger; the headless build's --side-map.

- The route map fills the room under the picture, behind the controls (Sebas: none of it black), the part
  around the car. 2 PLAYERS on a tablet or an open Fold (Sebas): offered in the title's menu where the screen's
  short side is 4 inches or more, the two screens facing each other, the first player's on the bottom half
  and the second's on the top one turned half round, each with its own touch controls, turned with it.

- Android (Sebas's Fold 7): WIDE chosen again when the screen changes shape (unfolded or folded mid-game),
  the log saying each new size; GAS and BRAKE a quarter smaller in both layouts (Sebas: too big).

- NETWORK (Sebas: four devices as the four cabinets, HOST and JOIN, ARCADE only; every device against every
  other, computers, phones and the Switch alike): console/network.c and its sockets (console/net_udp.c:
  Winsock, libnx's BSD sockets, POSIX). A room hosted sends a beacon to the local network every half second;
  JOIN lists the rooms found and joins one; the room's page shows its devices with their players' names
  (NETWORK > NAME, kept in outrunners.ini) and the host's START, which links them in the list's order (the
  host machine 1, the others 2-4; NETWORK > PLAYERS 2 where 2 PLAYERS is offered: both seats) and presses
  each one's START: the game's own entries, car select and race, as linked cabinets. Every device sends its
  two race records to every other each frame, as the link board would (link_receive_records and
  link_send_records in place of the board's); every datagram written byte by byte. A device unheard for a
  third of a second holds the race (WAIT, the frame in grey); for 3 seconds it is gone (Sebas: as out of
  time): its players taken from the race's order, their cars out of sight, their records sent on by the first
  device still heard, and a race whose host is gone hosted on by its first player still heard from the host's
  last record (its time, the time left, the passes, the order); a room whose host is gone, by the next
  device of its list. Checked with two headless games on one computer (--real-time, tests/console/network_*):
  a race of both to its end and back to the room, the joiner gone mid-race, the host gone mid-race. Its pages
  in the menus' font, in its colour 0E0, white to pink, the line chosen 0C0 (Sebas: not white, yellow and
  orange). Only the room's devices are heard, each at the address it was first heard at; the room's list
  from its host alone; a record's numbers that index the game (players, checkpoints, stages, cars, their
  animations, the course records) kept within its tables before the game reads them.

## Done (31-10-2026)

- WIDE's background through a stage's change (Sebas, and a player on Reddit: the clouds cut after the
  pre-stage): the game swaps its four pages a column at a time while the view's turn keeps that column out
  of its 320, and WIDE's sides showed the half-swapped pages. WIDE keeps the background whole: the change's
  first set through the left column's swap, its last from the right one's on (routes.c); the turn reaches
  only about 0x2A8, so waiting for more turn could not hide it.
- FULL's and REVERSE's background changes (a player's report: glitches between the stages): the game picks
  the order its columns are swapped in by the fork's branch, which a route gives for its stage's
  background, so 13 of FULL's 33 changes swapped the column in sight at once (the clouds turned into the
  city in a frame, 4:3 too). The order now the view's turn's (turn_background_pages, routes.c): all 33 and
  REVERSE's 5 out of sight, as the game's own.
- The route map beside the race (a tall screen, the Fold opened) in CLASSIC too: its right seat joins while
  the race takes entries, before the race and its map.
- CLASSIC 5 seconds more than ARCADE in every part (Sebas: friendlier, and apart from ARCADE): at the start
  and at each checkpoint (console_classic_time).
- OPTIONS: STEERING (the sticks' DEAD ZONE and SENSITIVITY, the keys' and pads' SPEED; issue 1), FPS (the
  frames a second at the picture's top right and in a computer's window's title, its letters the port's
  own 3 x 5), the version at the bottom right (CMake's project version, the devices' packages' too); the
  signature only on the title.

## Done (01-11-2026)

- CONTROLS' triggers (issue 2): a trigger is one more button of the bindings (CONTROL_LEFT_TRIGGER and
  CONTROL_RIGHT_TRIGGER, past SDL's own; "lefttrigger" and "righttrigger" in controls.ini), bound pressed
  halfway; by default the right one the gas and the left one the brake (Sebas), which they press as far as
  they go, from any travel; bound to any other control, it holds it from any travel past its rest's wobble.
  Before, they pressed the pedals always and CONTROLS could not take them. A control keeps three buttons; a
  key or button bound leaves the player's other controls. controls.ini's version 2: a file without it
  (1.1.0's) gets the triggers on the pedals after its own buttons, as they were.
- CONTROLS' pictures of L3, R3, the Guide button, the triggers and Share (Kenney's sheet): those bound
  showed an empty place, and the pedals' a trigger whatever they were.
- The pause's RESTART (issue 4; Sebas: through the car select): the game ends as QUIT GAME's and starts
  again as the menus started it (ARCADE, 2 PLAYERS, TIME ATTACK, FULL, CLASSIC, REVERSE from the same goal,
  its route map skipped), once the left seat is at the title; on the car select (car_select_run, the
  console's) the turntable is at the car chosen before from its start and the console confirms it and the
  transmission chosen before as START would, the wheel held where it picks them: about 7.5 seconds from
  RESTART to the start line, the game's own scenes. Not in NETWORK (the other devices' races); CLASSIC's
  challenger joins again with START. A game a snapshot could not restart: the game's two tasks run on
  native stacks. Checked with the console headless (--restart N): ARCADE with another car and the manual
  transmission, REVERSE, 2 PLAYERS.
- The reference's build on a newer GCC (issue 6): emu.h of arcade-decomp's stand-ins takes <cmath> itself
  (the V60's float conversions), and a text with nothing to put in it no longer goes to snprintf as its
  format.

## Done (04-11-2026)

- Android's WIDE by the screen (issue 15: a 4:3 handheld got 16:9, the picture at the top and the route map
  under it): none on a screen narrower than 3:2, the game's 4:3 picture filling it, but a tablet's, whose
  16:9 keeps the controls and the route map under the picture (an open Fold's, Sebas). A tablet's screen is
  known before the window too (the first display's), for WIDE's first choice.
- OPTIONS > STEERING's WHEEL ROTATION (issue 16: a G29 at 900 turned 450 each way to the end): a racing
  wheel's turn from end to end as its driver has it, 270 (the arcade's: a stick's whole travel, as before)
  to 1080; the game's wheel all the way at 135 each way, the rest past it, the dead zone a part of those
  135. Saved in outrunners.ini (wheel_rotation).
- STEERING's INPUT TEST (Sebas: as the arcade's test mode has it): player 1's wheel, gas and brake as the game
  sees them (the screen's, through the calibration), each a mark on a bar of 16 cells as the test mode's
  input test draws them, and how far in percent (Sebas: not its hexadecimal), to see a racing wheel's ends and
  the pedals' floor; the wheel's mark the way it turns (the game's left is FF), its bar and its -100% to 100%
  the port's travel (EF-0F as the game sees it). A page of its own: the wheel's axis is the menus' arrows
  too, which there do nothing.
- The sprite graphics' lookup between the video's threads (issue 17: a segmentation fault in sprite_word on
  a build without optimization, the README's on Linux, whose CMake has no build type): the block the last
  lookup found is a hint the threads share, and a build that read it again after checking it could index
  another thread's block. Read once now (runtime/src/assets_media.c). It took the first run's assets: they
  leave the sprite chips' empty runs out (all ones, as the board reads them), five blocks, where
  extract_assets.py's are one and never change the hint; both draw the same.

## Done (05-11-2026)

- OPTIONS > STEERING's SET UP WHEEL (a T300RS on Windows, reported on Reddit: the game took no input from
  it): the game reads controllers as SDL's game controllers alone, and SDL has no layout for many wheels
  (it knows a T300RS for a wheel, not where its pedals are). The page asks for the wheel turned left, the gas
  and the brake pressed and let go, and the buttons for shift up, shift down and start
  (ports/sdl2/wheel_setup.c watches every device's axes and buttons meanwhile, each kept open as a
  joystick); a pedal's rest says its axis (an end: the whole axis, inverted at the positive one; the middle:
  combined pedals, half each). The layout is SDL's line for the device: added to SDL, the wheel player 1's
  game controller (the one before it player 2's), INPUT TEST next; written to gamecontrollerdb.txt in the
  saves folder in place of the device's line before, the file's other lines kept. Both games read that file
  as SDL starts (SDL_HINT_GAMECONTROLLERCONFIG_FILE), so a layout made elsewhere works too. Escape cancels.
  A computer's only (ORUNNERS_HANDHELD has none). Checked with SDL's virtual joysticks: a wheel with no
  layout through the six steps, separate and combined pedals, set up again (one line kept), a new start
  reading the file, and the window's game with a virtual pad and wheel through the menus (Escape on the way,
  the wheel player 1's, its turn and pedals on the seat), on Windows and on Linux (SDL 2.30). Built on Windows
  (MSVC) and Linux (gcc) without warnings; macOS's files compiled with clang (arm64, x86_64), its link
  left to the CI. Not checked on a real wheel.

## Done (06-11-2026)

- OPTIONS > STEERING's CENTRING and VIBRATION (the T300RS's player on Reddit: with no force the wheel never
  came back to the centre): the cabinet's wheel had a spring of its own, and the board's one force is the
  wheel motor, on or off (output port D bit 4 of each seat, written by the VBLANK while the test mode's STEERING
  WHEEL REACTION is on and the seat is not in the attract mode: a crash, off the road). ports/sdl2/forces.c,
  each frame for each player's game controller: SDL's spring at CENTRING (the wheel's autocentre where it has
  no spring), a sine of 40 ms at VIBRATION while the seat's motor runs, a game controller's rumble where the
  device has no sine; held in the pause and a network wait; nothing opened with both at 0 (SDL opening a
  haptic turns the device's own autocentre off). Both at 50% at first, kept in outrunners.ini; CENTRING a
  computer's line, VIBRATION every build's; OutRunners Arcade at 50% each, its test mode deciding the shake.
  The board's outputs were already kept (s32_board.outputs): nothing in src/ or runtime/ changed. Checked on
  Linux (SDL 2.30) with a virtual wheel of uinput logging every effect: the arcade game off the road (the
  spring at 50%, the sine on and off with the motor, all erased at the end), the console's with outrunners.ini
  at 30/70, 0/0 (no haptic opened) and 0/70, a wheel with an autocentre and no spring, a pad with rumble only,
  and forces.c alone through changes while it runs (the spring updated, erased at 0 and made again, the sine
  updated while playing, the pause's hold, the haptic let go at 0/0 and opened again). Not checked on a real
  wheel nor on Windows' DirectInput.
- Merge outrunners-decomp up to ba27c10 (the core at arcade-decomp dfc18d9, console-original f9a4594): each
  value at its own width on a big-endian processor, the board's memories in the host's order, the program's
  data laid out as the code reads it. src/ written again with console/replaced.txt; console/routes.c reads
  and writes the background's page word as its two halves (the union gone from struct tilemap_pages). The
  first run's layout written again (extract_layout.py: the tables the decomp split, background_tile_page_lists
  and its packed pages, the backgrounds of four scenes...), and with it the assets' version: a computer's
  first-run folder is taken out again, and a device's pack made before is refused (another version: its
  package is made again with this version's tools). The pack keeps the data as a little-endian host holds it,
  with no units (only a big-endian host's chip_byte reads them). Checked: the 16 scenarios identical; the
  first run's folder against extract_assets.py's, no difference; OutRunners Arcade's window (three video
  threads) on coin_start and two_players, its state, picture and sound the reference's; a pack written and
  two_players run from it with three video threads, the same; a pack made before, refused.
- NETWORK over arcade-lan (lan/, a submodule: github.com/cheviman/arcade-lan, Sebas: one network for the
  ports), its linked game (LAN_LINK, made for this one from these rooms beside TMNT's lockstep): arcade-lan
  keeps the rooms (the beacons, JOIN, the list with where the host hears each device), each device's block to
  every other each frame (the newest kept), a device unheard (heard false) and gone after 3 seconds for the
  rest of the game, a room taking devices while its game goes on, the next device hosting a room whose host is
  gone, and what a device says of itself (lan_set_status: BUSY, a seat in a race, which START waits on).
  console/network.c keeps the game's part: the link's set-up at START (the game's devices in the room's order,
  the host machine 1), the block (the records a machine carries: its own two and a gone one's), each
  machine's taken from the one that carries it (publisher) through check_record (now into a whole struct
  race), a machine gone carried by another, the race hosted on. console/net_udp.c and net.h gone; the
  datagrams' version 2 (a device of 1.2.0 sees no room of one before). Checked with two headless games
  (--real-time, tests/console/network_*): a race of both to its end and back to the room; the joiner gone
  mid-race (160 frames of WAIT, then its car out of sight, the race on to its end alone); the room's host
  gone (the other hosts the room); the race's host gone (the other hosts the race on from its last record,
  its time and time left, and the room). arcade-lan's tests (lan_test, lan_link_test: four devices, a tenth
  of the datagrams lost) on Windows and Linux; built on Windows (MSVC) and Linux (gcc) without warnings.
- The README for the player (959 lines to 122, Sebas: too specific): what the game is, playing it, the
  console version, the controls, NETWORK, building it; the decompilation's own README stays
  outrunners-decomp's, linked (a merge of the decomp keeps the port's README as it is). arcade-lan cited with
  its license, in the packages' licenses/ too.

## Done (07-11-2026)

- OPTIONS > VIDEO's VSYNC (issue 19: tearing on macOS; the port never waited for the screen, its frames paced
  by a timer alone): on at first, kept in outrunners.ini; OutRunners Arcade's always on; a device's screen as
  its SDL shows it (Anbernic's 2.0.12 has no SDL_RenderSetVSync), and off for --fast. The renderer shows each
  frame at the screen's refresh (SDL_RenderSetVSync) and the game keeps its own pace, 60 a second
  (wait_for_frame): a faster screen shows each frame twice or so. A frame a whole frame's time behind that pace
  (a screen a little slower than 60, 59.94 Hz, or the machine busy) is not shown, so as not to wait: the game
  and its sound keep their pace, a frame left out now and then. The pause and a network race's WAIT pace
  themselves the same way (wait_for_frame, not SDL_Delay(16)), as the network counts its time in frames. The
  log says the screen's refresh, the frames left out and the pace. Checked on Windows on a 144 Hz screen:
  1800 frames of a race, none left out, 59.935 frames a second (the start's first frames); the VIDEO page
  drawn. Not checked on macOS, nor on a 60 Hz screen. Interpolated frames for 120 Hz (issue 18) wait for the
  video on the GPU (the Switch's 4 PLAYERS branch).
- The phone vibrates with the cabinet's wheel motor (Sebas: the phone in a crash), for the players on its touch
  controls (no game controller of theirs): forces_device opens the device's own vibrator, which SDL lists on
  Android as a haptic named VIBRATOR_SERVICE (rumble only), and vibrates at VIBRATION's strength while a touch
  player's seat's motor runs: 250 ms asked at once and again every 10 frames (Android starts a vibration over
  at each call), stopped with the motor, in the pause and at the end. STEERING > PHONE VIBRATION (Android's,
  on at first, phone_vibration in outrunners.ini) turns it off; the manifest asks for VIBRATE (SDL's Vibrator
  throws without it). Built for Android (arm64, the base APK, with VIBRATE in it) and Windows without
  warnings; checked by Sebas on a Galaxy Z Fold 7 (an APK made with OutRunners APK): "anda perfecto".
- VIDEO's WIDE 16:10 (Sebas: a Steam Deck's 1280 x 800), as TMNT's: 32 columns more at each side
  (S32_VIDEO_WIDE_SIDE_16_10, frames of 384), the window showing 358 (16:10 at 224 rows); WIDE_16_10 after the
  others in the enum (outrunners.ini keeps the number), VIDEO going through them narrowest first (OFF, 16:10,
  16:9, 20:9). Android's WIDE by the screen: 16:10 from 3:2 up to 16:9 (a tablet's still 16:9, its controls
  under the picture). The headless's --wide-16-10. Checked: the same frames of a FULL race (the start, the
  pre-stage's fork, stage 1) in 16:10 and 16:9 as the window crops them, the sides drawn whole; VIDEO from OFF
  one step right to 16:10; built for Windows, Linux and Android without warnings. Not checked on a Steam Deck.
- The route map beside the race (Sebas, on the Fold 7 opened: the sea and the landmarks with no land under
  them, since 1.2.0): the decompilation's merge made PAGE_SELECT a view of halfwords, and side_map.c (and
  route_select.c, REVERSE's goal) wrote a route map's page select as one word, its upper pages left as they
  were (route_select's by chance the right ones). console_page_select writes both halves, as route_map_update
  does. Checked: the headless's --side-map frames of a race show the close-up map whole again, REVERSE's map
  the same as before; by Sebas on the Fold 7 opened (an APK made with OutRunners APK): "perfecto".
- CLASSIC with one player has no WAITING FOR CHALLENGERS (Sebas: a wait for no one, the right seat's screen
  unseen): the entries close once the choices are made, as in ARCADE; a challenger joins while the left seat
  chooses (the right seat's START), and only then does the game wait, for the challenger's choices.
  tests/console/classic.txt: the race starts at once (its 45 seconds, CLASSIC's 5 more); with the right
  seat's START in the car select, a race of two.

## Done (09-11-2026)

- The devices in packages of their own (Sebas: not inside the computers' packages): a release has six,
  the three computers' with their two games alone, and outrunners-switch.zip, outrunners-android.zip and
  outrunners-anbernic.zip, each the device's game without assets beside its tool for Windows, macOS and
  Linux (OutRunners APK.exe, "OutRunners APK (macOS)", "OutRunners APK (Linux)": the three find the device's
  folder and font.bmp beside them), the licenses and a README of its own (docs/package/README-*.txt). The
  CI's build job leaves the tools in a kit (outrunners-OS-kit.tar.gz, which keeps their permissions) and the
  job devices packs the zips (ports/pack_devices.py), the programs as Unix entries with their permissions.
  Checked: the script on this computer's builds, the Windows tools started from the unpacked packages (the
  APK and PORTS made, the device's folder found beside them); the CI's run before a release.

## Done (11-11-2026)

- Merge outrunners-decomp up to 0a03f7f (the core at arcade-decomp 5714a73, console-original 2c54367): the
  scenarios that cover the code identical on PowerPC, each value at the width the C reads it (toward a port
  to a big-endian system). src/ written again with console/replaced.txt, the same as the merge left it. The
  race's master_time_difficulty is one array of six bytes (its three fields before): console.c and routes.c
  take it so, from the first race copy as the car does. The first run's layout written again (the decomp
  split turntable_scenery_items, ending_actors, goal_actor_scripts and game_assignments_value_texts off
  their neighbours), and with it the assets' version: a computer's first-run folder is taken out again, a
  device's pack made before is refused. FULL's and REVERSE's control scripts poke the race's time as a byte
  of its halfword (poke ADDRESS VALUE HALFWORD), as the decomp's routes do. Checked: the 16 scenarios
  identical, picture and sound; the first run's folder against extract_assets.py's, no difference; the
  console's headless game before and after the merge on tests/console (menu, controls, classic, reverse,
  two_players, time_attack, full: 204,204 frames), its state, picture and sound the same in every frame.
- WIDE's background through a change, the game's own again (a player's video: the canyon stayed behind the
  road to Niagara, then turned into the falls' forest in a frame). Keeping the background whole (31-10) took
  the page that joins the two backgrounds out of the change, and that page is the change: the view comes
  back over it, the old background at one end and the new one at the other. So WIDE showed the old
  background where the game shows the joining page, in its middle 320 columns too, until the last set
  replaced it all at once. Now the game's four page words as it writes them, the last two (the other
  column's swap at a turn of 160, the joining page's at 60) waiting until the turn is back the side's
  columns more, where WIDE's sides are past their column too (wide_background_pages, routes.c): no half
  swapped pages at the sides, which is what keeping it whole was for. The first swap (at 2A0, the turn's
  most about 2A8) cannot wait: the strip a side shows of that column changes to the joining page's as the
  game swaps it. Where a route's change takes the other set (turn_background_pages) the last swap does not
  wait: the joining page is then in the column it was not drawn for, and its swap shows in the 320 columns
  whenever it comes, 4:3 too (FULL's stage 1: San Francisco's skyline gone in a frame; to do). Checked on the
  console's headless game: ARCADE to Niagara by the canyon (tests/console/arcade_niagara.txt and its controls;
  before, 9,932 pixels of the middle 320 columns were not 4:3's in a frame of that change), its two changes
  every 6th frame, and FULL's first 14,000 frames, their seven stretches the same way: the middle 320 columns
  the same as 4:3's in every one, at 16:10, 16:9 and 20:9 (FULL's at the last two), the sides whole to the
  eye at 20:9; 4:3 itself the same as before in 12,000 frames, picture and state. Not looked at in the
  window, nor on a device.
- The spray of Niagara's falls see-through (the same video: the falls blinked; Sebas). The game draws that
  sprite on the background every other frame of its 30 a second so that it looks faint
  (backdrop_translucent_update: the spray, the falls far off in the forest, the pyramids of stages 13 and
  20), two of the screen's frames on and two off; the reference does the same, and so does a longplay of the
  arcade. The console draws it every frame, half its colour and half the colour under it, as the ghost's
  car (S32_SPRITE_GHOST): backdrop_translucent_update in console/replaced.txt (src/ written again: its two
  lines), the console's keeps the handler's count odd and marks the sprites it puts in the list (console.c).
  The arcade build blinks as the cabinet does. Checked on the console's headless game, ARCADE to Niagara: 64
  frames in a row over the falls, the sky's brightness went between 237.7 and 234.6 two frames each (242.1
  and 237.7 on the spray's other picture) and now stays at 235.2 (239.4) through the 8 frames of each of the
  spray's pictures; the picture the same as before until the spray is first in sight (frame 11743). The
  arcade build: the 16 scenarios identical, picture and sound. Not looked at in the window; the pyramids
  not run.
- REVERSE's backgrounds where the game shows them (issue 25: the sky black over a hill, a player's
  screenshots; only the top of each stage's background in sight). The route map where its goal is picked
  (route_select.c) left the background's tilemap zoomed about A0, 70, so the race drew its background 112
  lines lower, its upper pages' empty rows in the sky: the center back at 0 as the map is left, as the game's
  route map leaves it.
- FULL's and REVERSE's palettes as the game's own way to a stage leaves them (issue 25: the lanes eaten by
  orange zigzags, the road red, black blocks in the sky through a change, a hill another colour). A change of
  the game's puts only the colours that are not already the stage before's: the rest stay from the changes on
  the way there (Spain's sky is the pre-stage's to stage 1's). A route comes to a stage from another, or
  starts at a goal: at a fork's change's first step, and at REVERSE's start, the palette is put as the way
  there leaves it (forward_palettes, routes.c: from the pre-stage's start, each change to the next stage of
  the way by stage_backgrounds and each change within a stage of it, their colours and their fades' ends,
  the backgrounds', the road's and the leaving ones'), with the road's fades that way's (road_palette_fades),
  under the new background's own. Checked on the console's headless game: REVERSE from AUSTRALIA (17 frames
  through the race) and FULL (46, one every 2,500) against the same with the old palettes, the frames that
  differed better each; at stage 7 the palette's background half (1000-17FF) the same as ARCADE's on the way
  0-1-3-7 over the same hill; menu, controls, classic, time_attack, two_players and arcade_niagara identical
  to the build before, state and picture in every frame. Not looked at in the window, nor REVERSE from the
  other goals.
- REVERSE's finish's kangaroos (issue 25: grey figures in the parade, a player's screenshot). The finish is
  AUSTRALIA's goal at the pre-stage, and its parade's kangaroos take their colours from AUSTRALIA's scene
  palette (scene_palettes, at 4C00; the pre-stage's is at 4A00, apart): put after the pre-stage's as the
  route comes to it (fork_background_update). Checked on the console's headless game: the parade's
  kangaroos as at ARCADE's AUSTRALIA (0-1-3-7-D-15, the sprites' palette there the same); menu, classic,
  time_attack, two_players and arcade_niagara identical to the build before.
- No pause in a race of the network's (issue 34; Sebas: it breaks the race's run): it held this device's car
  alone while the others raced on. console_can_pause is false while the link is on, so START and Escape go
  on as the cabinet's (the radio's >>), as in the race; a network race is left as before, at its end.
  Checked on two console headless games on one computer (--real-time, tests/console/network_*): both
  racing, the pause never offered; CLASSIC's race offers it as before.
- A network race whose machine 1 is gone before it took the entries goes on (issue 34): the others' requests
  waited for good, as machine 1's left seat takes them. The machine that sends its records on takes them on
  in player 0's record as race_entries_update does (take_lost_entries, network.c): once every player still
  heard has seen the last entry, a request is accepted, the first one opens the entries
  (entry_frames_by_machines), all of them in cut them to ENTRIES_CUT, the countdown closes them. Checked on
  two console headless games (--real-time, tests/console/network_*): the host gone 3 frames after its START,
  the other device was in car select for good, now it races alone; gone 20 frames after, as before (the
  entries already taken, counted down); both on, the race as before.
- NETWORK on Android: Wi-Fi's multicast lock while the network is open (console_network_open), without
  which some phones drop the rooms' beacons (issue 34): android_multicast_lock (ports/sdl2/main.c, JNI
  through SDL's activity), CHANGE_WIFI_MULTICAST_STATE in the manifest. The APK built here; not run on a
  phone.
- SET UP WHEEL with the pedals and a shifter on devices of their own (issue 28: a wheel, pedals and a shifter on
  USB each; the pedals never taken, no force feedback). The wheel's game controller layout stays as it was,
  made of what is on the wheel's device; the steps watch every device, and what they take on another one
  goes to wheel_extras (ports/sdl2/wheel_extras.c, wheel_devices.txt beside gamecontrollerdb.txt), read by
  the wheel's player beside its game controller as its triggers and buttons are. That wheel is player 1's
  as it comes, whatever device came first (its forces with it), and those devices are no player's game
  controller. A wheel with every control its own writes no line: as before. Checked with SDL's virtual
  joysticks (a wheel, pedals, a shifter; and one device with everything): the steps take each control where
  it is, the layouts as before but for what is elsewhere, the pedals' travel and the buttons read back from
  the file. Not tried with a real wheel, pedals and shifter.
- An update no longer stops at "the assets pack is of another version of the game" (issue 37: macOS, after
  1.3.0). The computers' console game writes its assets as a pack (outrunners.assets) beside the folder of
  what it keeps the first time, for the devices' tools, and the search took a pack before the assets'
  folder: after an update, the old build's pack for good. That pack is now tried first, and one that is not
  taken is removed and written again from the folder (or from the first run's again, where the folder is
  the old build's too). Checked on Windows with the pack's tables' version changed: the pack made again and
  the game on; with the folder's version.txt changed too and the ROM set beside, the assets taken out again;
  a good pack loaded once. Not checked on a Mac.
- SET UP WHEEL takes an axis for SHIFT UP, SHIFT DOWN or START (issue 28: a handbrake): of the axes no step
  took (the wheel's, the pedals'), the one pulled and let go, as a pedal is taken; held past the middle of
  its travel, it is the button held. On the wheel's device, SDL's button on an axis in its layout
  ("leftshoulder:a3"); on another, wheel_devices.txt's "start GUID a3 half inverted", the buttons' lines as
  before. Checked with SDL's virtual joysticks: pedals with a handbrake as START (the gas pressed meanwhile
  never taken), a wheel's own handbrake as SHIFT DOWN, held at a third and past the middle; the two cases
  before, the same files.
- outrunners-decomp merged (13-11-2026): the state in the V70's order on any processor (the bookkeeping by
  halfwords, two lists of halfwords at odd addresses read as they are, the output test's bits by byte), the
  EEPROM and the bookkeeping saved low byte first (the same files as before on the PC); the core at
  arcade-decomp 20996ed, console-original 8cf9d7e, src/ decompiled again with console/replaced.txt. The 16
  scenarios identical, picture and sound; the console's headless game the same before and after on
  tests/console (menu, controls, classic, time_attack, two_players, arcade_niagara, full, reverse: state,
  picture and sound) but OPTIONS' version; the assets pack's version the same.

## Done (15-11-2026)

- The pause's QUIT GAME leaves the race's sound off (issue 39: the engine went on at the title, and the
  race's song till the menu's): game mode 1 goes to the title without turning it off, which the arcade never
  needed, as it comes there from the ranking, whose first step does it; check_game_start's QUIT GAME now does
  what that step does, the wheel motor off and reset_screen_sound (RESTART, which goes through it, too).
  Checked with the console headless's new --quit N: ARCADE to Niagara, QUIT GAME at frame 6000 with the gas
  down, the sound the same up to it and then silent from frame 6100 (it went on before); tests/console the
  same before and after (state, picture and sound).
- OPTIONS > VIDEO > WIDE AUTO, the computers' default (issue 40, as the Simpsons port's): WIDE as the shape of
  the screen the window is on asks (wide_for_screen, Android's: 20:9, 16:9, 16:10 or off), chosen again where
  it changes, every frame (a Steam Deck's 16:10 in its hands, 16:9 docked to a TV; the window on another
  monitor), the window sized again for it; what draws and sizes the picture reads console_wide_in_effect.
  outrunners.ini keeps 4 for it; a file that says another keeps it. Checked on Windows (a 3072 x 1728
  monitor): a first start in AUTO, "screen 3072x1728: WIDE AUTO -> 16:9" and the window 796 x 448; with
  wide=0 the window 640 x 448; VIDEO shows AUTO, then OFF; tests/console the same but menu's VIDEO page, WIDE's
  line AUTO. Not tried on a Steam Deck, a 16:10 screen or with two monitors.
- The radio's hidden song, Jingle Bell (Sebas): the game plays it for << and >> pressed together, which a game
  controller's pad (both on it) cannot; console_radio_buttons presses the other one with >> past Last Wave and
  with << before Magical Sound Shower and leaves the car's song at 10, which the game's next << or >> steps
  from (to Last Wave or Magical Sound Shower). Checked on the console headless (the window port's buttons
  through it too): TIME ATTACK, >> twelve times and << ten times, the titles going round with Jingle Bell
  between the two.
- RecompLauncher (Sebas, its guide recomplauncher.com/sdk-files/recomplauncher-agent.md): recomplauncher.json
  at the top of the computers' packages (build.yml), levels 1-3: the player's orunners.zip (game), the console
  game started with --game {game} (start), --prepare --game {game} on its setup screen (prepare), and
  outrunners.ini's video settings, volume and FPS on the game's page (config, settings), the saves' files and
  folder; the README's badge (the port is in its catalog as outrunners-port). In the window ports, only with
  the new arguments: --game SET, the first run's set first (else the window as before, with what was wrong);
  --prepare --game SET, the assets out of it with no window and before SDL starts, "progress 0.1 ..." lines,
  0, 2 without --game, 3 when they did not come out; outrunners.ini's lines read with spaces around '='
  too ("wide = 4"), as a launcher may write them. Checked on Windows: the file valid against the guide's
  schema; --prepare 0 in 0.6 s, 3 with another file, 2 alone; then the game starts with no window between;
  --game with no assets takes them out and plays; with no arguments and no set, the first run's window as
  before; "wide = 0" and "  window_scale =  3" read (960 x 672). Not tried in RecompLauncher itself, on
  Linux or on macOS.
- The Recomp Standards the port did not meet (RecompLauncher's guide), but the achievements (Sebas): the
  computers' games write their log, FILE_NAME.log in the folder of what they keep, the two runs before as
  .1.log and .2.log (stderr, left on a terminal where one shows it); portable.txt beside the game (beside the
  .app) keeps what they write there on Linux and macOS too, as on Windows; RecompLauncher's Big Picture
  (RECOMPLAUNCHER_MODE=bigpicture) starts the console game full screen, not written to outrunners.ini; a
  DualShock's or a DualSense's buttons on CONTROLS are its own (SDL's type of it: cross, circle, square,
  triangle, L1, R1, L2, R2, from Kenney's sheet the game has, each symbol in two tiles), and with no
  controller RECOMPLAUNCHER_PAD=playstation; the release's packages carry its version in their names
  (outrunners-v1.3.2-windows-x64.zip; the CI's "dev" else), the folders in them as before. Checked on
  Windows: four starts, outrunners.log, .1.log and .2.log, the newest first ("OutRunners 1.3.1, the date");
  Big Picture's window 3072 x 1728, the screen's; CONTROLS (keys posted to the window, PrintWindow) with RT,
  LT, RB, LB and Y, and with R2, L2, R1, L1 and a triangle; the devices' packer's names with and without
  --version. portable.txt and the log on Linux and macOS not tried (the CI builds them); a real DualSense
  not tried. The ROM set picked with a dialog waits for SDL3 (its branch).
- The R36S on ArkOS (pull request 41, pauloedsfer's: ports/r36s, ORUNNERS_R36S with ORUNNERS_ANBERNIC): the
  Anbernic build against glibc 2.30, PortMaster's launcher, SELECT + START leaving the game, and a frame past
  its time not drawn (ORUNNERS_FRAMESKIP) so that the game and its sound keep their 60 a second on the RK3326.
  Its package, outrunners-VERSION-r36s.zip, the release's seventh (Sebas: each device its own): the CI's
  anbernic job builds both handhelds (a matrix), and OutRunners R36S, OutRunners Anbernic's sources with
  ORUNNERS_R36S_MAKER, makes the folder ports for the card's EASYROMS of the folder r36s beside it (the same
  files and assets pack as PORTS, the launcher PortMaster's); docs/package/README-r36s.txt. The release job
  takes the computers' packages and the devices' zips alone (the Anbernic's and the R36S's games have files
  of the same names). Checked on Windows: both builds compile with Zig (glibc 2.29 at most and 2.34), OutRunners
  Anbernic's texts the same as before, OutRunners R36S's ports with the R36S's launcher and game and the same
  assets pack as OutRunners Anbernic's, the packer's seven zips. Tried on an R36S by its author; the package on
  one not tried.

## Done (19-11-2026)

- A racing wheel's spring gone a couple of bends into a race, the shake still there (issue 46, a Logitech
  G920): the spring was run once, for a length that is not for ever on Windows nor on macOS (SDL gives it in
  microseconds in 32 bits: SDL_HAPTIC_INFINITY * 1000, 71 minutes, of which a wheel's driver may keep less),
  while the shake is run again each time the motor starts. The effects are run over and over
  (SDL_HAPTIC_INFINITY times) and the spring is looked after (forces.c, keep_spring): run again within a
  second where the device says it is not playing, every 10 seconds whatever it says, and on the first frame
  after the game was held. Checked on Windows with a fake haptic (the spring's runs counted over the frames:
  made once, run again at 600 and 1200 frames, within 60 of a status of not playing, on the frame after a
  hold; a wheel with no status and an autocentre one). On a wheel not tried: the G920's cause is what SDL's
  source says of the length, not seen on one.
- OPTIONS > STEERING > SPEED's INSTANT, past 9 (issue 45): the keys' and the pads' wheel all the way at once
  while one holds it and at the centre at once when let go (STEERING_SPEED_INSTANT, outrunners.ini's
  steering_speed=10; 9 takes 11 frames to the end). Checked: the page shows < INSTANT > after 9 and 1 after
  it (the headless's frames); the wheel's jump in a race not tried.
- 2 PLAYERS with WIDE on: each screen's place in the window was as wide as WIDE's (398 or 496) and its 320
  sat between black bars, both smaller than the screen had room for (issue 44: a small box each on a 21:9
  monitor). The places are the board's 320 in 2 PLAYERS (screen_width). Checked on Windows, WIDE 16:9: the
  window 796 x 448 at the title, 1280 x 448 in 2 PLAYERS, both screens edge to edge (keys posted to the
  window, PrintWindow). The touch layouts and the devices not tried.
- WIDE 21:9 (issue 44: 20:9 left a bar of 4% at each side of a 3440 x 1440 monitor): 108 columns more at
  each side, frames of 536 (S32_VIDEO_WIDE_SIDE_21_9, S32_VIDEO_MAX_WIDTH; the video's WIDE is the port's, the
  decompilation's runtime has none), shown whole (3440 x 1440 is 535 columns, 2560 x 1080 is 531). WIDE_21_9
  after AUTO (outrunners.ini's wide=5; wide_width_kind where the kinds were tested as under AUTO); VIDEO's
  WIDE goes AUTO, OFF, 16:10, 16:9, 20:9, 21:9; a computer's AUTO takes it where the screen is 2.3 times as
  wide as high or more (a 32:9 one has it between bars), Android's stays at 20:9; the headless's --wide-21-9;
  recomplauncher.json's choice. A layer is 512 columns a page: where the game's scenery is one page with
  nothing beside it, its end is in sight sooner than at 20:9 (FULL's frame 3500: the mesa's left edge 14
  columns in, 6 outside 20:9's view), as 20:9 shows it when the view turns.
  Checked on Windows: the 31 courses of tests/console/full.txt at 21:9 and at 20:9, a frame every 2000 (64):
  the middle 496 columns of each the same as 20:9's, the sides looked at one by one; the title, OPTIONS and its
  pages, the car's choice and ARCADE's start at 21:9; the window 1072 x 448 with wide=5; 4000 frames of ARCADE
  at 4:3, 16:10, 16:9 and 20:9 with the same hashes as a build of 496; the arcade's 16 scenarios identical. Not
  tried: an ultrawide monitor (AUTO's choice is by the numbers: 3440 x 1440 and 2560 x 1080 21:9, 2400 x 1080
  20:9), the route's map and the ending at 21:9, Linux and macOS.
- 32:9, tried in the headless with the widest frame at 796 (not kept): the road and the ground go on, the
  roadside's sprites end where the game stops placing them and the layers' scenery is cut and comes round
  again. See To do.

## Done (24-11-2026)

- CONTROLS' key or button takes the control's place (issue 56: << given another button, the pad's down still
  went back a song): controls_bind_key and controls_bind_button leave the control that key alone, or that
  button alone (a key the keys, a button, trigger or stick's way the buttons); before, it went in front and
  the others stayed. The page shows all the control's buttons, three at most (CONSOLE_CONTROLS_BUTTON_STEP;
  it showed the first, and the pedals' A and B worked unseen). More than one is controls.ini's, by hand.
- The sticks' ways as buttons (issue 42: the right stick's up and down as the pedals on the Switch):
  CONTROL_LEFT_STICK_UP to CONTROL_RIGHT_STICK_RIGHT past the triggers, the axes' buttons (controls.c's
  axis_buttons: each its axis and way), "leftstickup", "leftstickdown", "rightstickup", "rightstickdown",
  "rightstickleft", "rightstickright" in controls.ini (the left stick's left and right are the wheel's). On
  the pedals they press as far as they go, as a trigger does, past STICK_REST (4000 of 32767); on any other
  control they hold it past its wobble (AXIS_PRESSED). CONTROLS takes one pushed halfway
  (controls_axis_button); its pictures are Kenney's sheet's (rows 12 and 14). The Switch has no CONTROLS
  page: its controls.ini, by hand (ports/switch/README.md).
- CONTROLS' pictures with WIDE on (since WIDE came, 30f8aff; every computer's since 1.3.2's AUTO): drawn the
  side's columns to the left of their names; console_controls_place counts the side.
  Checked on Windows: controls.c against an SDL virtual controller (40 checks: the bindings replaced and
  saved, the other controls letting go, the stick's travel to the pedals past its rest, the names read and
  written, which axis CONTROLS takes); the page in the window with WIDE 16:9 and OFF (keys posted to the
  window, PrintWindow) with the sticks' pictures and three buttons; every Windows target, the Switch's and the
  Anbernic's with no warnings. Not tried: a pad's stick on the page, a Switch.
- REVERSE's finish's kangaroos (issue 29): not wrong. The ones that cross in front of the crowd are
  AUSTRALIA's goal parade (goal_parade_leftward_update, goal_parade_rightward_update: back and forth for
  ever, from the view 96 segments before them); the comparison took REVERSE and ARCADE at the same frame,
  but REVERSE's race (tests/console/reverse.txt) comes to its goal 146 frames later. ARCADE through
  0-1-3-7-D-15 (route_branches and route_stages put after race_progress_update, a build of its own): every
  object of the finish the same (record, place from the view, side, x_offset), the parade starting and
  moving the same frame by frame, and at the same time after the goal (REVERSE's 22000-22500 against
  ARCADE's 146 before) every sprite's pixel the same; the background, the road's colours and the HUD the
  pre-stage's. The pair 02E1A6 is the one at 256 either side, the same in both.
- The decompilation merged up to 3dc97bf (the game's variables in the host's memory, its state as typed
  structures, the objects' handlers as functions' numbers, the tables and lists of code out of the ROM; the
  core console-original 2f6dba3 on arcade-decomp 3dc3c5a). What the console follows: the race record's fields
  in its state (race->state; the car's model and choice one halfword, RACE_MODEL and RACE_SET_MODEL), the
  settings in eeprom.settings, the route's progress in screen->progress, FUNCTION_ for the functions'
  addresses. The six variables struct world keeps that the console sets (player_count, link_off, link_failed,
  car_numbers, send_video_registers, wheel_motor) are set in both world and the work RAM's copy: the copy
  alone compiles and does nothing (the race crashed at its eighth frame, no players). The ghost's and the
  start line's own handlers are called by number; the start line's objects of the console's streams get the
  console's handler after the game's stream reads them (it now takes CONSOLE_CODE_START_LINE, no function's
  address, as NO_FUNCTION); call_function (runtime/src/game.c) hands a number past the table to
  call_code_elsewhere, the console's objects. Checked on Windows: every target with no warnings, the arcade's
  16 scenarios identical, tests/console's eight identical to the build before in state, picture and sound
  (TIME ATTACK with an empty ghost folder each: a ghost left by one run changes the next). A start line
  object whose record START_LINE_KINDS (16) leaves out does nothing in REVERSE, as before.
- WIDE's sides and the game's edges (as The Simpsons' and TMNT's ports had in players' reports): the game takes
  objects away, stops drawing them, turns them back or puts them in a little past the board's 320, which WIDE
  showed inside the picture (Niagara's spray and the landmarks cut at the sides in every WIDE, the title's palm
  trees short of the right edge at 20:9 and 21:9, the road's crossers taken away in sight at 20:9 and 21:9). The
  decompilation names those places (278e004: PAST_LEFT, PAST_RIGHT, FROM_MIDDLE, support.h) and the console
  moves them by WIDE's side: console_set_sides, each frame where the ports set the video's side, sets
  screen_more_left and screen_more_right too (0 with WIDE off and in 2 PLAYERS). backdrop_off_screen, whose A0
  the decompilation keeps (the middle and the edges' distance at once), is the console's (replaced.txt): off past
  the wider screen's side, but the game's own while the sprite waits to come in (state 0), or a backdrop born
  in a side would stay away from the middle. The headless's --middle-hashes (each screen's 320 columns) and
  --board-edges (WIDE's frames with the board's edges) check it. Checked on Windows: every target with no
  warnings; tests/console's eight at 4:3 identical to the build before the merges (state, picture, sound);
  ARCADE, FULL, REVERSE and the menus at 16:9, 20:9 and 21:9 against --board-edges: the player's screen's middle
  the same but the title (its palm trees put in past the wider side, its logo's cars taken out past it, so the
  logo shines a few frames later), the goal parade (turned back 16 columns past the wider side, as the board's
  past its own) and the landmarks (their height, which the game keeps only while it draws them, a pixel apart);
  Niagara's spray now at the sides, the middle the same. The right screen is the title all along. Not tried:
  the devices' builds, a monitor, the network.

## Done (25-11-2026)

- SDL 3 and the Raspberry Pi (issue 47; Sebas, 19-11-2026: "primero pasarlo a sdl3 o el mas reciente que sirva con
  todo, y agrega una version de raspberi 3 en adelante. y va como regla para todos los ports"; on 25-11-2026, what
  issue 47 is: "sdl3, ios, pi"). TMNT's port did it first (its 1.1.0); this follows it.
- The window port is written for SDL 3 now (ports/sdl, which was ports/sdl2), port_sdl.h what its files include.
  SDL 3.4.20 (03-11-2026), CMakeLists.txt's ORUNNERS_SDL_VERSION, its release's archive by its SHA-256 (the one in
  build/downloads/sdl3-source where it is there); ORUNNERS_STATIC_SDL was ORUNNERS_STATIC_SDL2.
- Each platform: Windows, Linux, macOS and the Raspberry Pi, SDL 3.4.20 from its source inside the games (the
  packages); Android, the same from its source, libSDL3.so beside libmain.so, its Java from its android-project; the
  Switch, devkitPro's own branch of SDL 3 (github.com/devkitPro/SDL, switch-sdl-3.4 at c329016: SDL 3.4.0, not
  released; devkitPro has no switch-sdl3 package yet) built into the game by switch.cmake, by its archive's SHA-256;
  Anbernic's H700 handhelds and the R36S keep their system's SDL 2 (the firmware's 2.0.12, ArkOS's) under the same
  source: ORUNNERS_SDL2_LAYER, ports/sdl/sdl2_layer.h (TMNT's, with what OutRunners adds: the haptic part forces.c
  uses, the right stick's axes, a texture turned, the display's mode, the joysticks' list, the processors' count),
  the stand-in library with SDL_malloc and SDL_RenderFillRect more, and the build's last step
  ports/anbernic/check_sdl.py (no SDL function newer than 2.0.12 asked for).
- The move: SDL's own rename scripts over the sources, then by hand what changed underneath: bool results; float
  rectangles (float_rect in main.c, whole pixels as before); the window and the renderer made with no place and no
  flags (Direct3D 11 is SDL 3's first on Windows); full screen as a bool (SDL 3's is the desktop's mode); the events'
  fields; joysticks, gamepads and haptics by their ids (SDL_GetJoysticks, SDL_GetHaptics); the sound as a stream on
  the default device (SDL_OpenAudioDeviceStream, 1024 sample frames asked of the device as before, the queue's bytes
  by SDL_GetAudioStreamQueued); SDL's base path SDL's own (base_copy); the tools' window handle from its
  properties; SDL_main.h included by main.c (the tools, with a main of their own, SDL_MAIN_HANDLED); Android's
  tablet by the display's content scale (SDL_GetDisplayDPI is gone); an iPad by SDL_IsTablet.
- What the compiler did not say, found and set right: SDL 3 gives an ARGB texture blending by its alpha, and the
  game's frames have none (the picture would be black): texture and scaled SDL_BLENDMODE_NONE. SDL 3's joystick id
  is unsigned and 0 is none: forces.c's -1 and id < 0, and wheel_setup.c's -1 (SET UP WHEEL's "nothing set up"),
  are 0. SDL_GetTouchDevices gives an empty list, not NULL, with no touch screen. The touch controls' shapes kept at
  whole pixels. SDL's rename script had made __APPLE__ SDL_PLATFORM_APPLE in two files that include no SDL
  (ports/android/apk/key.c, ports/switch/nsp/folder_dialog.c): put back.
- The Switch (TMNT's issue 27 on SDL 3): devkitPro's SDL 3 loads EGL only for a window made with SDL_WINDOW_OPENGL,
  and its Switch window is an EGL surface: without it the game stops at its start. And F11 or Alt+Enter on a USB
  keyboard leaves the Switch's window as it is (never full screen: the 1920 x 1080 desktop mode, the picture's top
  left alone; the checklist's point for OutRunners).
- The computers' log says SDL's version, the renderer and the drivers: "SDL 3.4.20, renderer direct3d11, video
  windows, audio wasapi".
- What a player sees changed, as TMNT's port measured it on the same SDL (not measured here): on Windows the
  window is DPI-aware (with the desktop at 125% WINDOW 3 is its real pixels, sharper and smaller); a Nintendo
  controller's buttons by their place (SDL 3's SOUTH, EAST...).
- Checked on Windows (MSVC, every target with no warnings): OutRunners Arcade's and OutRunners' windows run with
  control scripts (attract; ARCADE's race to Niagara in both games; 2 PLAYERS), SDL's dummy video and sound, --fast:
  the same frame by frame on SDL 2 (the same commit built beside it) and on SDL 3, state, picture and sound, 53,604
  frames. The package's build (ORUNNERS_STATIC_SDL=ON): no SDL3.dll and no C runtime asked for, Windows' own
  libraries alone. rom_in_executables: the build's games 0; the package's 4 stretches of "program", 1 of "sound" and
  4 of "pcm", which are SDL 3's own tables inside them (steps 0a 0a ... 0b 0b ... 0c; 00 ... 01 02 03 ... 14; the
  same games with SDL beside them: 0); tools/rom_in_executables.py's trivial() does not know those shapes (the
  decompilation's tool).
- Every port source compiled by Zig against SDL 3.4.20's headers with every warning an error, for Windows, Linux,
  macOS and Android's branches (the NDK's clang).
- The Switch: devkitPro's build, OutRunners.nro and the .nsp's pieces, "SDL-3.4.0" and its Switch video in it.
- Android (NDK 28.2, SDK 35): outrunners-base.apk and this computer's signed one, apksigner v2 and v3; aapt:
  io.github.cheviman.outrunners, SDK 24 to 35, arm64-v8a with libmain.so and libSDL3.so.
- Anbernic and R36S (Zig, the layer over SDL 2.0.12): 86 SDL functions each, the newest of SDL 2.0.12.
- The layer run: the Anbernic's game built natively on Linux (WSL's GCC, the same configuration; it links the
  stand-in library and loads the system's SDL 2.30 as it starts), with SDL's dummy video and sound and ARCADE's race
  to Niagara: 16,001 frames the same as on Windows with SDL 2, state, picture and sound; its log by the layer
  ("SDL 2.30.0, video dummy, audio dummy", the screen's mode, the joysticks).
- Not played by hand yet: the sound heard, game controllers and racing wheels (the haptic part), the pause, VSYNC.
  Not tried on a device: a Switch, a phone, a handheld, a Mac, a Raspberry Pi.
- The Raspberry Pi (3 and later, the 64-bit Raspberry Pi OS): ports/raspberrypi (TMNT's, with OutRunners' names):
  build.sh builds and packs outrunners-VERSION-raspberrypi-arm64.tar.gz (the two games, font.bmp, input_prompts.bmp,
  outrunners.png, recomplauncher.json, README.txt, LICENSE.txt and licenses/), on Debian 12 "Bookworm" for arm64
  (Raspberry Pi OS Legacy's base, glibc 2.36: the games run on it and on Trixie's), SDL 3 inside with Wayland, X11,
  KMS/DRM, ALSA, PulseAudio and PipeWire; the CI's raspberrypi job runs it in debian:bookworm on an arm64 runner;
  wsl.sh makes that system in a folder of WSL's and runs it under QEMU. 64-bit only: every Pi from the 3 on runs the
  64-bit OS.
- Checked under QEMU in that system (wsl.sh): the games ask for libc and libm alone (glibc 2.34 at most) and for no
  SDL function of a library; the package's OutRunners Arcade takes the assets out of orunners.zip (--prepare, the
  first run on arm64); with SDL's dummy video ("SDL 3.4.20, renderer software"), attract (18,001 frames) and
  2 PLAYERS (3,301) the same frame by frame as on Windows with SDL 2, state, picture and sound. Not tried on a
  Raspberry Pi: the screen (Wayland, X11, KMS/DRM), the sound, game controllers, the speed on a Pi 3.
- iOS and iPadOS (issue 47; TMNT's port's, on SDL 3, and outrunners-port's pull request 14, yoshisuga's, the first
  iOS version of the game, on SDL 2, played on an iPhone on iOS 27.2): OutRunners, the console game alone, as on
  Android, for an iPhone or an iPad (arm64, iOS 13 on), an unsigned .ipa in outrunners-VERSION-ios.zip
  (ports/pack_devices.py --ios, docs/package/README-ios.txt), sideloaded (AltStore, SideStore, Sideloadly), never
  the App Store. ports/ios: ios.cmake (CMake's Xcode generator, SDL 3.4.20 static with no HIDAPI, the target
  orunners_ios_games), Info.plist.in, LaunchScreen.storyboard (black), Assets.xcassets (the project's car,
  tools/make_icon.py, which writes it now), README.md. The app takes its assets out of the player's orunners.zip
  in its Documents (main.c's ios_assets, the extractor linked: ORUNNERS_IOS), which the Files app shows; with none,
  its message on the screen and in outrunners.log there. main.c's SDL_PLATFORM_IOS: the log, the settings and the
  records in Documents, the whole screen at its pixels, landscape, the home indicator dimmed, the sound as
  AVAudioSession's playback, the screen kept on, WIDE and the picture between the sides the notch or the Dynamic
  Island takes (ios_side_inset), nothing drawn in the background (an event watch) and a race paused there, an
  iPad as a tablet (SDL_IsTablet).
- iOS's scenes: iOS 27's SDK asks every app for UIKit's scene life cycle, and one without it does not start (pull
  request 14 found it; SDL 2 has none, and it brought its own ios.m). SDL 3.4 has it itself (its app delegate gives
  the scene SDLUIKitSceneDelegate): the Info.plist declares UIApplicationSceneManifest, with
  UIApplicationSupportsMultipleScenes false and no configuration of the port's own. TMNT's port's iOS has no such
  key yet.
- iOS's tasks: runtime/src/tasks.c (the port's own; the decompilation's has fibers and ucontext alone) switches the
  game's two tasks by their stacks on iOS as on the Switch and Android, Apple's ucontext being "No longer
  supported" (pull request 14's way), with Mach-O's names (_host_switch_stacks, no symbol types nor sizes); macOS
  keeps ucontext.
- NETWORK on iOS: arcade-lan at ad5dfe7 (was bd84786; its protocol still 2, so the devices of 1.3.2 play with it),
  built with ARCADE_LAN_NO_BROADCAST on iOS (the rooms found by datagrams to each address of the local network:
  iOS gives an app no broadcasts without Apple's entitlement); its two tests pass.
- The CI's jobs ios (macos-15: the app and its .ipa, read back: the Info.plist's keys, arm64 for iOS, the launch
  screen and the icon in the bundle, no assets in the .ipa) and ios-simulator (the app started with no ROM set: its
  log must say where orunners.zip goes, a screenshot of it); the devices' job packs outrunners-VERSION-ios.zip; the
  release's packages are nine.
- Checked here, with no Mac: ports/sdl's main.c, letters.c, touch.c, forces.c and controls.c compiled by Zig for
  aarch64-ios and aarch64-ios-simulator with its Darwin headers and SDL 3.4.20's, every warning an error, iOS's
  branches in them (the message, the hints, SDL_main); the whole game for both (runtime/src, src/, console/,
  arcade-lan: 81 sources, no warning; runtime/src/byte_order.c is the byte order check's, GCC's alone, not iOS's);
  tasks.c: _host_switch_stacks on iOS and its Simulator, ucontext on macOS, host_switch_stacks on Android; the
  workflow's YAML parsed (ten jobs); pack_devices.py --ios with stand-in folders. Not built, not run: Xcode's build
  (the storyboard, the asset catalog, the link), the Simulator, an iPhone or an iPad: the CI's ios jobs, at the
  next push.
- The windows seen (PrintWindow, a DPI-aware capture: the desktop at 125%): the first run's window 640 x 448 in
  real pixels, its letters whole and sharp; OutRunners' title in WIDE 16:9 (796 x 448) and OutRunners Arcade's two
  screens (1280 x 448), the pictures right (the blend mode above).

- The northern lights of stage 26 and the close-up route map's half-rate picture see-through (issue 32): the game
  draws them every other frame, two of the screen's frames on and two off, which blinks as Niagara's spray did.
  aurora_update and route_map_landmark_update in console/replaced.txt (src/ written again: their four lines; a
  line of src/race/race_cars.c the decompiler wrote otherwise on this tree, perspective_scales[depth] read as the
  crash text's fields, kept as the decompilation has it: to look at there), the console's in console.c: their
  counts left as they are, as they also time the animations (animation_advance counts its frame down each call),
  the frames the game leaves out draw the same picture again (draw_object), and every frame's sprites are a
  ghost's (sprites_see_through, which backdrop_translucent_update takes too). Checked on the console's headless
  game, FULL's race (116,000 frames): the sound the same, the picture different from frame 92,073 to 108,324
  alone (stage 26), the state from 92,069 on (the sprite list's words); frames 95,001 and 95,002, two of the
  game's frames off: the lights there now, faint. The arcade build blinks as the cabinet does. Not seen: the
  route map's picture (in ARCADE's close-up route map), a screen.
- OPTIONS > SOUND (issue 57, a player's: the DJ over the radio's songs, the engine and the tyres): VOLUME's line is
  SOUND's page, VOLUME (the whole sound), MUSIC (the YM3438 and the songs' samples, the drums and the
  instruments), EFFECTS (the engines, the tyres, the crashes, the scenery) and VOICE (the DJ and the other
  voices), 0 to 10 each, 5 the game's own, kept in outrunners.ini (music_volume, effects_volume, voice_volume).
  The MultiPCM's samples by what they are: console/pcm_categories.c, made by tools/pcm_categories.py from
  pcm_samples.txt (241 samples: 142 MUSIC, 51 EFFECTS, 48 VOICE, by the folder of their names); a voice takes its
  sample's category as its key goes on (multipcm's category_of, through the banks' pages as they are then:
  s32_pcm_region_address; console_sample_category), each category its gain (multipcm's category_gain, 256 as it
  is) and the YM3438 its own in the mix (sound_chips_set_gains, console_sound_gains: the setting over 5). The
  console headless's --sound-mix MUSIC,EFFECTS,VOICE. Checked: ARCADE's race to Niagara (16,001 frames) at
  5,5,5 the same as before, state and sound; with VOICE 0 the sound different in 1,220 frames alone, the
  voices' (SEGA's at 2 s, the menus' and the car select's, Go! at 61 s, the checkpoint at 181 s), the state the
  same; with MUSIC 0 in 15,306; the windows' runs at 5 each the same as before, state, picture and sound. Not
  heard yet: the mix by ear.
- REVERSE's start at AUSTRALIA without the people over the water (Sebas's: the start line's stands and people at
  both sides, and its left is the harbour): the pre-stage's start line the console puts in where REVERSE starts has
  its rows drawn in pairs (scenery_pair, animated_scenery_pair: one item each side of the road, the second
  mirrored); at AUSTRALIA (WATER_LEFT_GOAL) presentation_start_line_update runs their one side's handlers instead
  (scenery, animated_scenery: the same record and steps, the pair's first item, at the right). The ten goals'
  starts looked at: only AUSTRALIA's has water at a side (the ATLANTIC OCEAN's is under the sea all round). Checked:
  REVERSE from AUSTRALIA (6,000 frames) different from frame 1,969 on, the sound the same, the left there the gate,
  its sign, the balloon, the flagman and the stage's planters before the harbour; REVERSE from JAPAN and CLASSIC
  the same as before, state, picture and sound. Looked at too, and the game's: the kangaroos of Uluru start small in
  the middle (where they stand, at the side of a road narrow in the distance, then jump across as the car comes
  near), the same at 4:3 and in WIDE's middle (20:9, --board-edges: 128 frames the same to the pixel).
- The radio's MUSIC goes round it all (Sebas's: the space bar, MUSIC, went from the car's song to the station and
  back, two of them; the songs were << and >> alone, [ and ]): console_radio_buttons takes MUSIC too, and a press
  of it on a song but the last is >> while it is held (decided as it is pressed: a song that turns the last one
  meanwhile does not make it the game's MUSIC halfway), on Last Wave the game's own (the station, its DJ), and on
  the station the game's own with the car's song set to the first, Magical Sound Shower (any of the station's
  buttons goes back to the car's song). The seat's radio is the object car_radio_read_buttons runs (seat_radio),
  on its songs in its states 0 and 1. The arcade build's MUSIC is the cabinet's. Checked on the console's
  headless game, CLASSIC with MUSIC pressed every 300 frames: the songs 7, 8, 9, the station (states 2 and 3),
  0, 1 and on to 9; the console's menu, CONTROLS, CLASSIC, 2 PLAYERS and ARCADE's race to Niagara the same as
  before, state, picture and sound (none presses the radio).
- The devices' frames' pace goes to the log only where it is asked for (Sebas's, from the main checkout's
  ports/sdl2/main.c, brought to ports/sdl/main.c): with --pace, or an empty pace.txt beside the log (the Switch's
  folder, Android's external storage, the game's folder elsewhere); a line every 300 frames is a write to the card
  while the game runs, which can hold a frame. The Anbernic's and the Switch's READMEs say so. Compiled for
  Windows, Android and iOS.
- 1.4.0: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v1.4.0.md.

## Done (26-11-2026)

- FULL's and REVERSE's background changes without a cut (issue 30): a route's change at a fork goes to the new
  background's own pages, whole, from its first step, and the old background fades out under them in 24 frames
  (Sebas: a short fade over the cut). The game's change is four page words, a step of the view's turn away and
  back each: the background left (the first four of the nine pages), then a page that joins the two in the
  column out of sight, then the new one's. A route takes the change of the game's way to its stage, whose
  first pages are another stage's (FULL's 1 to 2 is the game's 0 to 2), at the step the game puts the new
  palette: the canyon and its purple sky went in a frame (frame 6795 of tests/console/full.txt; every change
  of REVERSE, which comes to each stage from the other end). And where the view turned the other way than the
  set was drawn for, the joining page sat in the column it was not drawn for: the view came back over its
  edges (the desert cut against the hills at 7040) and its last swap was in sight (San Francisco's skyline
  gone at 7087). No page in the ROM joins two stages the game never joins: route_background_pages puts the
  set's last page word after each of the game's steps, and route_background_fade asks the runtime, before
  the first, for s32_video_fade_tilemap (runtime/src/video.c, the port's own, as WIDE and the extra palette):
  the tilemap's pages, tile bank and the screen's palette as they are, drawn again each frame at the
  tilemap's scroll and weighed out of each pixel's colour, 24/25 down to 1/25. The new background's colours
  are right from that step (the game's palette there is for all nine pages). turn_background_pages (31-10:
  the columns swapped in the order the view's turn takes them) and WIDE's case for it are gone: a route's
  change at a fork swaps no column; within a stage (road events 4 and 5) the course's own set is the turn's.
  Checked: FULL's and REVERSE's changes frame by frame, 4:3 and WIDE (the canyon into San Francisco's bay at
  6795, no edge at 7040 nor 7086, REVERSE's Uluru into Egypt at 5917); the arcade's 16 scenarios identical,
  picture and sound, and the static analysis' 16103 addresses found; the console's headless game on
  tests/console the same as before in menu, controls, CLASSIC, TIME ATTACK, 2 PLAYERS and ARCADE (state,
  picture and sound), in FULL and REVERSE the same sound (their state differs where the changes' page words
  do, and after the turned ones till the next change: next_page_words in the other set). Every target built
  with MSVC with no warnings, video.c and routes.c with clang for arm64 (-Wall -Wextra). A fade costs a draw
  of the tilemap and a second look down the layers at each pixel: CLASSIC with one on all the time, 6.5% more
  time a frame on one thread, 4% on four.
- Three players' reports on 1.4.0 (issues 60, 61 and 62, nicolasbrut-cell). The mouse's pointer, hidden over the
  window once it has stood still for two seconds, from the start too, and shown again as it moves (60: a Raspberry
  Pi's under Batocera sat in the middle of the screen with no mouse to move it): pointer_event and pointer_frame in
  ports/sdl/main.c, TMNT's, on every build but the devices' (ORUNNERS_HANDHELD). The radio's MUSIC the cabinet's
  again by default (61: going round it all made the station a few presses away, and the cabinet's MUSIC comes back
  to the car's song): OPTIONS > SOUND > MUSIC BUTTON, ARCADE (the game's own, from the car's song to the station and
  back to it) or ALL SONGS (25-11's round: each song, the station after Last Wave, Magical Sound Shower again; for
  the touch controls, which have no << and >>, or one key), all_songs in outrunners.ini and the console headless's
  --all-songs. The version in OPTIONS at the right edge of the picture shown, not of the frame (62, and 21, closed
  on 10-11 with no change made): WIDE 16:10's and 16:9's frames, 384 and 416 columns, are shown 358 and 398 wide,
  and the version 3 columns from the frame's edge lost 10 and 6 of them; console_wide_shown_width has the widths
  the window shows (ports/sdl's screen_width takes them from it) and console_wide_shown_side places the version.
  Checked: the console's headless game, CLASSIC with MUSIC pressed every 300 frames, the car's song and the radio's
  state at each change: ARCADE song 7, the station, 7, the station and so on; ALL SONGS 7, 8, 9, the station, 0, 1
  and on, as 1.4.0; OPTIONS' picture at frame 890 of tests/console/menu.txt in OFF, 16:10, 16:9, 20:9 and 21:9, cut
  to the window's width: the version whole, 3 columns from the edge, in each (in 16:10 and 16:9 it was cut, V1.4.);
  tests/console's menu, CONTROLS, 2 PLAYERS, CLASSIC, TIME ATTACK and ARCADE's race to Niagara the same as the build
  before (state, picture and sound), and the menu in WIDE 16:9 different in the picture only while OPTIONS shows
  (727-982, 1105-1182, 1265-1302; the state while the sprite list keeps the version's letters, to 1568), the sound
  the same; every target with no warnings. Not tried: the pointer under Batocera on a Pi, nor live on Windows (the
  mouse is the player's).
- 1.4.1: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v1.4.1.md: issues 30,
  60, 61 and 62. The assets are 1.4.0's (the extraction's layout unchanged): the devices' games of 1.4.0 are taken.
- The computers' executables' icon is Sebas's car alone, see-through around it, not on the sunset's plate (Sebas:
  his car, never the made one): tools/make_icon.py writes ports/sdl/icon's outrunners.ico as a picture of the
  player's own is made (--ico, the same file to the byte as local/icon_pc.png's), outrunners.png and .icns the
  car's pixels enlarged 4 times; the devices' (Switch, iOS, Android) keep the plate, which their systems want
  opaque to the edges, the same to the byte. And a picture of the player's own that cannot be made an icon stops
  CMake's configuration: build/static had been configured with a Python 3.14 whose Pillow does not load, and the
  executables had the made icon in its place, unsaid.
- STEERING > TYRE SLIP (issue 48, antonioneves69: Cannonball-DX's tyre slip for OutRun): while the car's tyres
  slide past their grip (car skidding, which player_car_drive sets with the tyres' noise 3 and the smoke), a racing
  wheel shakes at TYRE SLIP's percent (the motor's sine, SHAKE_PERIOD; the motor's own shake goes first) and its
  spring eases to 67% (Cannonball-DX's "sliding"), and a game controller rumbles as for the motor; 20% by default,
  0% neither, tyre_slip in outrunners.ini. console_tyres_sliding says it for a seat; forces.c holds a slide 8
  frames from its last (SLIP_HOLD), so a car at the edge of its grip does not start and stop the effects each
  frame. The arcade build has none (TYRE_SLIP 0: the cabinet's forces alone). Checked: CLASSIC on the console's
  headless game with --autopilot, the seat's slides as console_tyres_sliding has them: 2525-2534, 3499-3544,
  3911-4010, 4411-4500 (whole, not frame by frame); forces.c built with SDL 3's headers and stubs of SDL's
  functions (a wheel with a spring and a sine, a game controller with rumble alone), five cases: the spring
  eased and the sine at 20% while sliding and 7 frames after, then both as before; the motor's 50% over the
  slide's and back to 20%; TYRE SLIP 0 changing nothing; the controller's rumble at 20% and stopped after the
  hold; nothing at all opened with every force at 0 (the same test fails with no hold and with no easing); the
  STEERING page with its line; every target with no warnings. Not tried: a racing wheel or a controller.
- 1.4.2: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v1.4.2.md: issue 48 and
  the computers' icon. The assets are 1.4.0's (the extraction's layout unchanged): the devices' games of 1.4.0 and
  1.4.1 are taken.
- TYRE SLIP on the phone too (Sebas, trying it on Android: it vibrated off the road alone): forces_device takes
  the slide as forces_frame does, for the players on the touch controls (PHONE VIBRATION off: neither), held
  SLIP_HOLD frames, the motor's first, and a vibration asked again at once as its strength changes. And WHEEL
  ROTATION is a computer's alone, beside CENTRING and SET UP WHEEL (Sebas: Android showed it, at 270): a
  device's sticks turn the game's wheel all the way whatever the ini says (stick_wheel), as raising it there only
  made them turn it less. Checked: forces.c's stub test with a phone's vibrator (SDL_GetHaptics' VIBRATOR_SERVICE),
  P6: nothing before the slide, 20% while sliding, the motor's 50% over it and back to 20% at once, 7 frames held,
  stopped on the 8th, nothing with PHONE VIBRATION off; it fails with the slide not felt on the phone, with no
  hold and with no new vibration on a new strength; the Android build and every Windows target with no warnings
  (MAME's gew.cpp's of the reference tools aside), the APK's game with TYRE SLIP and PHONE VIBRATION and without
  WHEEL ROTATION and CENTRING; Sebas tried it on his phone, on the touch controls ("está perfecto"). Not tried: a
  racing wheel or a game controller.

## Done (30-11-2026)

- Racing wheels' forces back (issue 67, a regression of 1.4.0's SDL 3; issue 46's reporter, a G920): the wheel
  centred as hard whatever CENTRING said, and VIBRATION did nothing. SDL 3, unlike SDL 2, says no game controller
  has a haptic (SDL_IsJoystickHaptic) unless its SDL2_COMPAT hint is on, and the game opens every device as a
  game controller, a wheel too: from 1.4.0 to 1.4.2 no wheel's haptic was opened (so issue 46's fix and 1.4.2's
  TYRE SLIP reached none). What was left on Windows is the autocentre SDL's DirectInput turns on as it opens a
  force feedback device. forces.c's look turns the hint on while it opens a haptic, and only then; a haptic is
  kept for a spring or an autocentre (a wheel), not for a sine alone, which Linux can give a rumbling controller:
  those go on rumbling. outrunners.log says when a device has no haptic, or neither of the two. The tests before
  had SDL's functions as stubs, which know nothing of this. Checked: forces.c with SDL 3.4.20 itself on Linux
  (WSL) and virtual devices (uinput) opened as the game does: a G920's IDs with a spring, a sine and a gain (8 of
  the 10 checks of its forces fail without the fix, none with it: the spring at CENTRING 30 and 80, run, eased to
  67% in a slide and back, gone at 0; VIBRATION 50's sine, TYRE SLIP 20's) and a controller with rumble (still
  rumble, no sine, with the fix and without); the hint off after; forces.c over the SDL 2 layer; every Windows
  target with no warnings. Not tried: a real wheel, nor force feedback on Windows (DirectInput).
- 1.4.3: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v1.4.3.md: issues 63,
  65 and 67. The assets are 1.4.0's (the extraction's layout unchanged): the devices' games of 1.4.0 to 1.4.2 are
  taken.

## Done (04-12-2026)

- WIDE's background at a change, its first swap too (issue 71, two players: after the pre-stage, at the fork,
  a rough cut at the edge of the background beyond 4:3). The game's first swap of a change (the turn past
  2A0) puts the joining page in the column the 320 columns have just left; a side shows that column at any
  turn (the turn reaches only about 2A8), so it waited for nothing (31-10). The joining page there is the new
  background's sky, flat, and the old sky fades to it from the swap (background_leaving_fades): for about two
  hundred frames, as the view stayed turned, a side showed a strip of flat sky cut against the old one's
  gradient and clouds (FULL's within a stage too: a strip of flat green by the trees). Its page word now waits
  for those fades to be over (leaving_fades_on: the screen's palette fades at their palettes; the road's go on
  longer), the two skies then the same, and comes in over the old one in a short fade (s32_video_fade_tilemap,
  24 frames, as a route's change), while the turn is still past 2A0, so the 320 columns are the same: the
  joining page's clouds end in a cut, which the game itself shows in its 320 columns as the view comes back.
  Should the view come back first, at 2A6 on the way back (WIDE_FIRST_SWAP_BACK), without the fade. Checked on
  the console's headless game: ARCADE to Niagara (tests/console/arcade_niagara*.txt) at 16:9, its two changes
  frame by frame before and after (the strip gone, the side's clouds fading out at 4430-4454); its middle 320
  columns (--board-edges --middle-hashes) the same as 4:3's in every frame of 16,000 at 16:10, 16:9, 20:9 and
  21:9 but the two the build before had and one more, 11473, 4 pixels at the edge of the horizon, where the
  game swaps at a turn of exactly 2A0, its column then 2 pixels into the 320 (FULL's 73979 the same, one
  column); FULL (116,000 frames) and REVERSE (30,000) at 16:9 the same way, three changes and one changed;
  tests/console's eight at 4:3 identical to the build before (state, picture, sound); the arcade's 16
  scenarios identical; every Windows target and the Switch's game with no warnings. Not tried: the devices.
- 1.4.4: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v1.4.4.md: issues 68,
  69 and 71. The assets are 1.4.0's (the extraction's layout unchanged): the devices' games of 1.4.0 to 1.4.3 are
  taken.

## Done (16-12-2026)

- The sound's device at its own rate (issue 76: a Raspberry Pi 4 on Batocera with PipeWire, silent on a TV's
  HDMI, sound on a PC monitor's). SDL_OpenAudioDeviceStream opens the device with the stream's format, and SDL 3
  takes the higher of it and 48000 Hz: the device was opened at the mix's 55555 Hz, and PipeWire took the HDMI
  to 88200 Hz, a rate a TV may not take (every other program sends 48000). main.c's open_audio opens the default
  device at its own format (SDL_OpenAudioDevice with no spec) and binds the 55555 Hz stream to it, which SDL
  converts; paused until the start's cushion is in, as before. outrunners.log says the device's rate, channels
  and sample frames. SDL 2's layer (the Anbernic's, the R36S's) as before. Checked: on Windows the device at
  48000 Hz (WASAPI, 480 sample frames) and the stream's queue steady at 2.4 frames while the title plays (a
  temporary line); every Windows target, the Raspberry Pi's package (ports/raspberrypi/wsl.sh) and the
  Anbernic's game (its SDL functions none newer than 2.0.12) with no warnings. Not tried: a Raspberry Pi, a TV,
  the Switch's, Android's and macOS's builds.
- **The ChevimanPorts splash after the SEGA presentation** (Sebas, 16-12-2026: the one sunset-port and TMNT's port
  show after their publisher's logo): sunset-port's picture (console/art/chevimanports.bmp, 288 by 192) at half its
  size, each pixel the four under it averaged, in the middle of the left screen on black (WIDE's sides black too),
  10 of the screen's frames fading in, 60 whole and 10 fading out once the SEGA has faded and the sound program is
  back on its set 0 (presentation.c's splash_frame, console_presentation_frame still true: the game waits, its
  screen black). The game's video does not draw it: the port draws it over the frame (console/splash.c's
  console_draw_splash, as the CONTROLS page's pictures are), main.c's show_screens in the window and write_bmp in
  the headless. START or OK cuts it short, and one pressed during the presentation leaves it out (the title comes
  after either). It is a picture beside the executable: the window's port reads it with SDL as input_prompts.bmp
  (load_splash: an APK's assets, the Switch's romfs, the .app's Resources on macOS and iOS) and hands it to the
  console (console_set_splash); the headless reads it with sunset-port's read_bmp (console_load_splash: beside the
  executable, else console/art). The Windows, Linux and macOS packages (build/bin, the .app), the Raspberry Pi's
  (build.sh), the iOS app, the APKs (android.cmake's assets), the Switch's (the .nsp's pieces, which OutRunners
  NSP puts in its RomFS beside the assets pack, and the .nro's romfs) and Anbernic's and the R36S's PORTS
  (anbernic.cmake, make_ports.c) carry it; OutRunners Arcade reads nothing of it. Checked with the console's
  headless: the SEGA has faded by frame 348, the splash is lit from 351 to 508 (whole from 370 to 490), black to
  514, and the title fades in from 516; tests/console/menu.txt the same sound throughout and the same picture
  from 1393 (ARCADE started), the state not (the title 160 frames later); the arcade's 16 scenarios identical;
  every Windows target with no warnings of the port's (MAME's gew.cpp's six, as before), the Anbernic's game (its
  SDL functions none newer than 2.0.12) and the Raspberry Pi's package built. Not tried: the devices, the
  Switch's, Android's, iOS's and macOS's builds.
- 1.4.5: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v1.4.5.md: issues 72,
  73 and 76 and the splash. The assets are 1.4.0's (the extraction's layout unchanged): the devices' games of
  1.4.0 to 1.4.4 are taken.

## Done (19-12-2026): toward 2.0, the decompilation whole

- **The decompilation's last version merged** (outrunners-decomp 20d2ab4, the whole program decompiled): the
  video and the sound as layers of their own (video/layer.h: the memories video_ram and sprite_ram, the device's
  calls video_colours, video_mixer, video_sprite_copy_jump...; sound/layer.h: sampled_note_on and the other
  events), and the host's pointers (host_of, address_of, call_code_elsewhere for the console's functions by
  number, data_elsewhere and address_elsewhere). console/ rewritten to them (routes, route_select, ghost, draw,
  side_map, sound_mix, network, menu); game.c's world_link_region takes CONSOLE_ORIGINAL's address_elsewhere.
- **The pack, version 2**: each piece's units (a byte's width and place, UNIT(width, place)) and the sound's
  tables by name, which the new loader needs (the record views, assets_sound_table). The first run builds it in C
  from the ROM and runtime/src/extract_layout.c, generated by tools/extract_layout.py from a pack (7740 links, 8
  values, 664 pieces' units as runs, 406 sound names, 1 sprite block: some 500 KB of places and names, no byte of
  the ROM's). The pack carries its maker; one of another build is made again. orunners_assets_check ROM FOLDER
  says "the same" against extract_assets.py's. The `assets` folder of the versions before is no longer read.
- **FULL's and REVERSE's palettes**: routes.c's palette_blocks_now gave each block the next 16 colours; the game's
  upload_palette_list gives every block the same 16 (REVERSE's picture differed from frame 3213, 1640 bytes of
  palette).
- Checked: the console's headless against 1.4.5 (build/bin) on tests/console (arcade_niagara, classic, controls,
  menu, time_attack, two_players, reverse 30001 frames, full 116001): the same picture in every frame; the
  state differs (the game's memory as the new decompilation lays it out) and the sound (the sampler's 44643 Hz,
  55555 before). The first run from orunners.zip in OutRunners.exe (no window: SDL's dummy) wrote the pack and
  ran 600 frames, the picture the headless's; a second start took the same pack; OutRunners Arcade on the
  console's pack the same picture as the game's headless.
- **Issue 33, a room's code**: arcade-lan 0.5.1 (after TMNT's FREE PLAY, 0.4.0, whose byte of the beacon's rules says
  the code too; protocol 3, which a device of the library before it does not hear): lan_host_coded makes a room with
  a code of 4 letters (LAN_CODE_LETTERS, no I, O, 0 or 1), lan_code gives it, and lan_join_coded joins with it; every
  datagram of the room but a beacon, a SEEK and a REFUSED ends with a SipHash-2-4 tag keyed by the game's letters and
  the code; the host refuses a wrong code ("WRONG CODE"), 8 a second at most, a JOIN under the name of a device in
  the room too (a security review of the pushed commit found it unchecked: the codes could be tried at the host's
  speed under that name), and a code given is kept whatever the room's beacon says. The game: NETWORK's ROOM CODE ON
  or OFF (saved: room_code), the host's ROOM page with its code, JOIN's list says CODE for a room that asks for one
  and the CODE page writes it. Checked: lan_test (a coded room: its beacon, a wrong code and none refused, the right
  one in lower case taken, a LEAVE without its tag dropped, its game run) and lan_link_test; two console headless
  games in real time: a wrong code back on NETWORK with THE ROOM'S CODE IS WRONG, TH3T in the room as its second
  device, an open room's race as before.
- **VSYNC with the screen's pace**: on a screen within half a percent of 60 Hz or a multiple of it (59.94,
  119.88, 120 Hz) each frame stays as many refreshes and the screen paces the game (main.c's apply_vsync,
  screen_paced, wait_for_frame); the sound's stream plays a little faster or slower (SDL_SetAudioStreamFrequency
  Ratio, 0.995 to 1.005) as its queue grows or shrinks around 3 frames; 8 frames of 120 late for their refresh,
  and the clock paces them again. Elsewhere (75, 144 Hz) as before. Checked on a 144 Hz monitor: the clock's pace
  as before; a build that took every third refresh ran at 47.96 frames a second (144 / 3). Not tried on a 60 Hz
  screen.
- **SMOOTH and CRT through the GPU's shader** (ports/sdl/gl_present.c): one GLSL 1.00 / 1.10 shader in SDL 3's
  own GL renderer ("opengl", "opengles2"), between its draws (SDL_FlushRenderer) with GL's state put back; each
  pixel's sharp bilinear worked out at once (no picture at a whole number of times), and CRT's scanlines,
  phosphors and vignette as make_crt_overlay's. Windows' window asks for SDL's OpenGL renderer first (Direct3D 11
  before). Where there is no GL renderer (Metal on macOS and iOS), or in the handhelds' SDL 2, as before.
  Checked on Windows: CRT's picture within 1 of 255 of 1.4.5's in every pixel. Not tried: Linux, the Raspberry
  Pi, Android, the Switch.
- Measured, the frame on a Ryzen 9 5900XT (arcade's headless, race_to_goal): the game 1.1 ms; the video 5.8 ms on
  one core (the layers 2.5, the mixer 2.1, the sprites 1.2), 1.9 ms with three more threads.
- **The video on the GPU: the mixer, the layers and the sprites** (ports/sdl/gl_mixer.c; Sebas: "si es mas barato
  mandalo al gpu para no hacer mezclas": with a GL 3 / GLES 3 renderer the CPU neither mixes nor draws, no path
  between). The video describes what it would mix (s32_video_mix_place, s32_video_mixing), row by row what it would
  draw of the layers (s32_video_layers_elsewhere: each row's record and its clip windows' runs), and writes down the
  sprite lists instead of drawing them (s32_video_sprites_place, s32_video_sprite_ops: the buffers' erases and each
  sprite's place, zooms, clips and colours, 128 bytes). Three GLSL ES 3.00 / 1.30 shaders over integer textures draw
  the text, the tilemaps, the bitmap, the backdrop and the faded tilemap's look from the video RAM (128 KB a frame)
  and the tiles' pens (once); the sprites, in the list's order, into the GPU's own sprite buffers from the sprite
  ROM's words (once), each pixel's pen as draw_sprite_row steps to it (the zooms, the words up to an end code), a
  shadow sprite into a plane of its own; and mix them into the window's texture. A row whose runs go back over
  themselves (a window parked off the screen) is drawn by the CPU for its empty flag alone. The pause and
  OPTIONS > CONTROLS read the GPU's frame back. --cpu-mixer, --cpu-layers and --cpu-sprites keep them on the CPU;
  --gpu-check has both draw and compares, pixel for pixel; --frame-hashes hashes each frame as shown (the GPU's
  read back). The handhelds' SDL 2 (the Anbernic's, the R36S's) the same: their window asks for OpenGL ES 3 first
  (SDL 2's OpenGL ES renderer keeps it), the window's texture's number through SDL_GL_BindTexture, nothing newer
  than SDL 2.0.12; where the system has no OpenGL ES 3, the CPU's video as before.
  Checked on Windows (OpenGL 4.6 and OpenGL ES 3.2, NVIDIA): tests/console's 8 runs, 214,152 frames, the same with
  everything on the GPU (and with the layers and the mixer alone, the mixer alone); the arcade's 17 scenarios in
  the window, 1,133,986 frames, the same with everything on the GPU (and with the layers and the mixer alone, the
  mixer alone); the menu's 2,001 frames shown the same hashes on the CPU, with the mixer on the GPU and with the
  layers too; shaders broken on
  purpose differ (the layers' pens: 2,048 frames of the menu's 2,421; the sprites' pixels: 2,376; the sprites'
  end codes not looked for: none in the menu, 3,909 of arcade_niagara's 15,833). Measured, arcade_niagara with
  --fast, ms of CPU a frame (all its threads): 3.48 with the CPU's video, 2.98 with the mixer on the GPU, 2.07 with
  the layers too, 1.71 with the sprites too; 29.2 s, 27.1 s, 23.3 s and 20.3 s. Built with no warnings: Windows, the
  Switch, Android, the Anbernic, the R36S, the Raspberry Pi's package. Not tried: a device (the Switch, Android, a
  handheld, a Raspberry Pi), a GPU but NVIDIA's. Eden (the Switch's emulator) cannot: its shader recompiler has no
  Maxwell IMUL ("Instruction IMUL (reg) is not implemented"), and the Switch's outrunners.log is now unbuffered
  (newlib's was, so a game killed left it empty). The R36S without ORUNNERS_FRAMESKIP (Sebas: "Frameskip 0"):
  every frame drawn, the picture on its GPU.
- **The decompilation's two commits after it** (outrunners-decomp 5350ae1, in the same merge): no pointer before an
  array (course.c's road projection, scenery.c's fork branch walk: the `[-1]` warnings gone), and the video layer's
  back-end packs the text cells itself, so pcmcheck and s32ref link again. tools/core with core 54a9fc1 (the
  decompiler that writes those walks; console-original dccb0cf): src/ written again with it is the same as the
  merge's, file for file.
  Checked: the arcade's 17 scenarios (--native-only --video against the decomp's references, which have the state
  as the game keeps it; the port's build/scenarios are older) the same state and picture; the static analysis finds
  16206 of 16206; every Windows target and the Anbernic's with no warnings of the game's (MAME's gew.cpp, in
  pcmcheck, has three). The sound's check (tools/check_sound.py, which needs build/sound_timed) not run: the two
  commits touch no sound.
- 2.0.0: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v2.0.0.md. The assets'
  pack is version 2: computers and iOS make it again from the ROM set; the devices' packs of 1.x's tools are refused
  ("of another version of the game"). NETWORK is arcade-lan's protocol 3: 1.x's devices are not heard.
- **The devices' makers make the pack again** (for 2.0.1): 2.0.0's OutRunners APK, NSP, Anbernic and R36S all
  stopped with "...assets.folder/data/names.txt cannot be read". ports/switch/nsp/rom_pack.c took the assets out
  into a folder and loaded it, as 1.x's first run wrote one; 2.0's game_assets_extract writes the pack itself, so
  the "folder" was the pack. rom_pack_make is now game_assets_extract, the first run's, and a tool may take another
  ROM set (game_rom_set_load reads it again each time). Found making an APK for a phone: nobody ran a maker for
  2.0.0. Checked: 2.0.0's released OutRunners APK fails so on orunners.zip; with the fix the four makers make their
  package from it (the NSP with Eden's keys and 2.0.0's Switch program); their packs and orunners_assets_check
  --extract's the same, byte for byte (version 2); the console's headless runs 600 frames on the APK's pack, the
  same picture as on the first run's. The computers' first run and iOS's (ios_assets) never went through it.
- **OPTIONS > CONTROLS without reading the GPU's frame back** (issue 78, for 2.0.1): with the frame mixed on the GPU,
  the page read it back each frame (gl_mixer_read, glReadPixels), put the keys' and buttons' pictures over it and
  sent it up again; on a Raspberry Pi 4 the page crawled and froze ("Lagging stops when you open the mapping
  screen asking to push a button"). Now draw_controls draws them alone over a transparent picture (controls_only)
  and gl_mixer_overlay draws it over the GPU's frame in the window's texture: a fourth shader that leaves the frame
  where the picture's alpha is 0, the picture an R32UI texture (unit 15) sent up only when it changes; where it
  cannot, the frame read back as before. The log says once which ("gl: CONTROLS's pictures drawn over the frame on
  the GPU"). Checked on Windows (NVIDIA): a run that opens CONTROLS and stays 3,100 frames on it (player 2's page and
  back), 4,001 frames shown the same hashes on the GPU as on the CPU (--cpu-mixer) and as before, with OpenGL 4.6 and
  with OpenGL ES 3.2 (SDL_RENDER_DRIVER=opengles2); --gpu-check 3,841 frames, none differ, on both; the same run with
  --fast and no hashes 6.87 s before, 5.15 to 5.4 s after (the CPU's 6.8). Built with no warnings: Windows, Android,
  the R36S, the Anbernic, the Switch, the Raspberry Pi. Not tried: a Raspberry Pi 4.
- **SDL's vertex attributes off while the GPU draws** (for 2.0.1; from 2.0.0, found while checking issue 78):
  forced to OpenGL ES on Windows (SDL_RENDER_DRIVER=opengles2) the game sometimes ended at once, a second or two
  in, with an access violation (1 run of 5 to 24 that open CONTROLS, 2.0.0's build as well; none with OpenGL,
  with --frame-hashes or with AddressSanitizer). A crash tracer linked into a build of its own (DbgHelp's stack
  walk from the unhandled exception filter; never in the repository) caught it: nvoglv64.dll reading past a
  page, from glDrawArrays in draw_sprite_ops. SDL's renderer for OpenGL ES leaves its attributes 1 and 2 (its
  colour and its texture's corner) on, in its stream buffer of the last drawing's few vertices, and keep_state
  kept only ATTRIBUTE_CORNER (0): every other array on was read for each of the sprites' thousands of vertices,
  past that buffer (NVIDIA's driver reads it on the processor; another GPU may read anything, or stop). Now
  keep_state (gl_mixer.c and gl_present.c) turns every other attribute's array off, 1 to GL_MAX_VERTEX_ATTRIBS,
  and put_state_back turns those that were on back on. Checked on Windows (NVIDIA): 150 runs on OpenGL ES that
  open CONTROLS, none ended (the traced build had ended on its fifth); the 4,001 frames the CPU's, with OpenGL
  and with OpenGL ES, --gpu-check none differ on both; the run as quick as before (5.7 to 6.4 s, 6.0 to 6.3
  before). Not tried: a device (all of them draw with OpenGL ES); whether issue 78's freeze on the Raspberry Pi 4
  came from this as well.
- **A network record's frame kept within its animation's** (issue 43, for 2.0.1): "the game will frequently crash
  to desktop ... the moment the host selects START" (1.3.2, a Windows PC and a Steam Deck on a LAN), its log ending
  "Game data read at DA01D9, where no asset has data". check_record (console/network.c) kept every number of a
  record from the network within the game's tables but the car's frame, and race_cars.c / race_people.c read
  sprite_animations[animation]->frames[frame]: a frame past the list (which ends with a null) read on and stopped
  the game. Now check_record walks the animation's frames up to the record's and puts 0 where the list ended
  before it. Checked: two headless games on the network (network_host.txt, network_join.txt, --real-time) 30 times,
  and 30 times losing 60% of their datagrams (arcade-lan's loss, set in a throwaway build): none ended, none sent
  such a frame (22 of the lossy 30 raced; START did not reach 8 in the script's time); a throwaway build putting
  frame 200 into every record taken: both games ended with an access violation between frames 1500 and 1800, and
  with the change raced on (frames 200, 3, 255); 5 clean pairs after it raced. Not found: what sent such a frame on
  1.3.2.
- 2.0.1: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v2.0.1.md: the
  devices' makers, issue 78, SDL's vertex attributes and issue 43; the assets are 2.0.0's.
- **The Switch's frames mixed by the CPU** (issue 81, for 2.0.2): on 2.0.1 two players' Switches ran the game
  "visually closer to a rough ~15-30 FPS", "gpu pegged at 99%", where 1.4.4 and 1.4.5 (the CPU's video) were
  smooth. Measured on Windows (RTX 3090, a race of arcade_niagara at 16:9 as the Switch's, glFinish around each
  pass in a throwaway build): the GPU's layers 0.26 ms a frame, sprites 0.18, mixing 0.13, the picture to the
  window 0.06; a Switch's GPU some 50 to 100 times slower takes 28 to 56 ms of a frame's 16.7. Not found why a
  Raspberry Pi 4, a smaller GPU, keeps up (issue 78's player plays on it): devkitPro's Mesa for the Switch, maybe.
  main.c sets cpu_mixer on the Switch, as --cpu-mixer does; SMOOTH stays on its GPU (gl_present.c). Checked on Eden
  (the .nro, 150 s of the attract): 60 frames a second, a frame 6 to 10 ms of work (its video 2.9 to 4.6), as a 1.x
  build there (5 to 8, its video 2.8 to 3.6); the log says no GPU mixing. Not tried: a Switch.
- **CRT's look from its texture** (from issue 81's thread, for 2.0.2: "CRT Video mode is now pretty laggy on a PI4"):
  2.0's presentation shader worked the look out for every pixel of the window, a sine among it; 1.4.5's was a
  texture made once (make_crt_overlay) and drawn over the picture. gl_present.c's shader now reads that texture, on
  the second texture unit, nearest, at the pixel's place in the picture (turned with it), red and blue swapped as
  the picture's on OpenGL ES; gl_present_draw takes it, and draws nothing for CRT without it (the window port's
  own way then). Checked on Windows, a race frame of arcade_niagara at 960 x 672 read back from the window: the
  new CRT within 1 of 255 of 2.0.1's in every pixel (97% the same) with OpenGL, within 2 with OpenGL ES, within 1
  of SDL's own drawing of the texture over the picture (2.0.1's: 2); SMOOTH the same in every pixel. Not tried: a
  Raspberry Pi 4.
- 2.0.2: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v2.0.2.md: issue 81's
  Switch and CRT; the assets are 2.0.0's.
- **BAD BOY's ending** (issue 83, after 2.0.2: a crash to the desktop shortly after the finish line with BAD BOY): the
  goal's actors start in depth layer 200 (goal_actor_scripts), past the 200 layers; one of BAD BOY's winning ending
  (animation 36F) is drawn there on the screen, and on the board that layer's list is the bytes of route_map_signals.
  2.0's host parts stopped the game (exit 3, no host part for the state's byte D800) on any route. Fixed in the
  decompilation (outrunners-decomp cde9ca5: screen depth_layers is 201 records over route_map_signals) and merged;
  the arcade's route_21 (BAD BOY by the right) is MAME's picture and sound. The console's headless takes
  --autopilot-from FRAME (the script's wheel on the car select before it); tests/console/arcade_bad_boy*.txt run
  ARCADE with BAD BOY past its ending. Not tried: a Raspberry Pi 4.
- 2.0.3: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v2.0.3.md: issue 83's
  BAD BOY; the assets are 2.0.0's.
- **CRT SOFT** (issue 82: CRT's look too heavy for some, its values wanted in the .ini): OPTIONS > VIDEO's fifth,
  CRT's overlay (make_crt_overlay) with crt_looks[1], lighter (scanlines 25, mask 92, vignette 10 of 100), those three
  read from and written to outrunners.ini (crt_soft_scanlines, crt_soft_mask, crt_soft_vignette, 0 to 100); CRT as it
  was. Checked on Windows, the window's attract captured: CRT SOFT lighter than CRT, and at 0, 100, 0 SMOOTH's clean
  picture. Not tried: the devices.
- 2.0.4: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v2.0.4.md: issue 82's
  CRT SOFT; the assets are 2.0.0's.
- **VIDEO on the devices** (issues 85 and 87, the Switch; 75 and 77 asked for it too): OPTIONS > VIDEO with PIXELS
  alone on the Switch, Android, iOS, the Anbernic and the R36S (WINDOW, FULL SCREEN, WIDE, VSYNC and 2 PLAYERS stay a
  computer's: their screen is fixed, WIDE by its shape), saved in outrunners.ini; SMOOTH at first, as they were. The
  filters were drawn on every device already; no version had the page there. Checked on Windows, a build with the
  devices' defines in a window: the page, its five filters, CRT SOFT back after closing. Not tried: the devices.
- **CRT's pace on a Raspberry Pi 4** (issue 86: 55 to 58 frames a second on OPTIONS > VIDEO with CRT or CRT SOFT):
  where the screen paces the game (2.0's screen_paced) a frame late for its refresh stayed two, and up to 7 of 120
  were let be, so the whole game ran at 57; 1.4.5 did not show such a frame and kept 60. The time late frames take is
  owed to the game now (refreshes_owed): the next frame is left out for it, never two in a row, and a frame left out
  is not drawn by the filter either. Checked on Windows with a 60 Hz screen made up, one frame of 24 late: 57.4
  frames a second before, 60 after; none late, 60 and none left out in both. Not tried: a Raspberry Pi 4.
- **What the frames ask of the GPU** (for issue 86: the page held 60 with the other filters, so CRT took a page near
  the limit over it). The shaders made to count their own texture reads, WIDE 16:9: OPTIONS > VIDEO took about 3.6
  million a frame (layers 1.54, mixing 1.24, sprites 0.79), as much as a heavy race scene, and its darkening, a shadow
  over the whole screen between the title's sprites and the letters, parted the sprites' drawing in three by its draw
  buffers, which a GPU that draws by tiles pays by writing its tiles out and reading them back. Now (gl_mixer.c): a
  sprite's pixel reads once how far its row's end is (counted when the ROM goes up; 16 MB more of texture), not every
  word before its own; a layer's row of one run does not read its runs; the mixing reads the row's empty layers and
  the group's list once a pixel, not once a layer; what a sprite does not write is masked (glColorMaski; in OpenGL ES
  3 GL_OES/EXT_draw_buffers_indexed, else the draw buffers change as before). About 2.0 million a frame there, 43%
  less, the sprites in one go; the races ask less too. The same pixels (--gpu-check): 55,667 frames in seven runs
  (Niagara, BAD BOY, REVERSE, TIME ATTACK, 2 PLAYERS, the menus twice), OpenGL and OpenGL ES, WIDE 16:9 to 21:9, with
  the masks and without, 0 differ; as a control, a row's end taken one word off differs in 3,684 of 3,833. Mesa's
  compiler takes the shaders (OpenGL ES 3.2 and GLSL 1.30, in WSL). Not tried: a Raspberry Pi 4, so neither its time
  nor that this was all of the issue's cause; the Anbernic and the R36S with the bigger texture.
- **CONTROLS on Android and iOS** (Sebas, 21-12-2026, before players ask): OPTIONS > CONTROLS for a game controller's
  buttons (ORUNNERS_CONTROLS_PAGE), its pictures (input_prompts.bmp) in the APK and the app, PlayStation's symbols for
  its controllers; the touch controls stay fixed. A phone may have neither key nor button: a touch, or Android's back,
  leaves the control it waits for as it was. Checked on Windows, a build with the phone's defines and a virtual
  DualShock 4: the page, R3 made the gas and written in controls.ini, a touch and the back leaving BRAKE as it was; the
  APK has the pictures. Not tried: a phone; iOS's app (Xcode's build is the CI's).
- **A device whose GPU does not keep the pace goes to the CPU's video by itself** (from issue 81; prevention, no
  player has said so): 2.0's GPU mixing was tried on no Android phone, Anbernic nor R36S, and only the Switch has its
  CPU's set. main.c's watch_pace, on the game devices' builds alone, measures the frames the GPU mixes 40 at a time
  from the frame 300 on, their wait for the pace in them (a late frame the next ones make up for is no loss of pace; a
  stop of a quarter of a second, the pause, the background, a load, is not measured). Six measures in a row under 60 a
  second by 3 in 100: the CPU mixes the frames, as with --cpu-mixer, 30 to settle and three measures; it keeps them if
  the middle one is at the pace or 5 in 100 quicker than the GPU's, else the GPU has them back.
  Once a run, never looked at again; outrunners.log has a line for the change and one for the choice, with both paces.
  No frame is left out for it. The sprites of a frame are drawn before it, into one of two buffers, and each side has
  its own: before a change both sides draw them until the other side's two buffers were each erased and drawn there.
  Which is quicker, before a device says: Android's phones differ too much, their CPU had 1.x's video on up to four
  cores; the Anbernic's H700 (four Cortex-A53, Mali-G31) ran 1.x with every frame drawn, its frame's time never
  written down here; the R36S's CPU took about 20 ms a frame in 1.4 with a quarter of a race's frames left out, so its
  CPU would not reach 60 with every frame drawn, and whether its Mali-G31 does better only an R36S can say: there the
  comparison may well keep the GPU. iOS draws with Metal, where the CPU has always mixed them: nothing to watch. The
  Switch's stays the CPU's. What it cannot tell: the two measures are of different seconds of the game, so a race that
  ends between them favours the CPU.
  ORUNNERS_PACE_TEST builds OutRunners with the devices' defines in a computer's window; SLOW_GPU mixes each frame that
  many times more (from the frame SLOW_GPU_FROM to SLOW_GPU_TO), SLOW_CPU makes the CPU's frames take that many ms. Checked on
  Windows (RTX 3090, OpenGL 4.6), --frame-hashes against --cpu-mixer's: a race with the GPU at 14.5 frames a second
  goes to the CPU 212 frames after it slowed, 60 then, 2,701 frames the same; with the CPU slower still (13.4 against
  26.9) back to the GPU, 2,401 the same; 2 PLAYERS (42.1, then 60), 2,501 the same; the GPU as it is, no change in
  3,601 frames, a stop of half a second among them, the same; the GPU slow for 60 frames alone (4 seconds of them), no
  change. Without the sprites on both sides 2 frames differ, so the check sees it. A run beside another that filled the
  GPU (before the measures were six) changed at the frame 823: a GPU busy with something else counts as slow. Built
  with no warnings of the game's: Windows, Android, the Anbernic, the R36S, the Switch.
  Not tried: any device.
- 2.0.5: the version (CMakeLists.txt; the examples of the packages' names), docs/releases/v2.0.5.md: issues 85, 86 and 87,
  CONTROLS on Android and iOS, the devices' GPU watched; the assets are 2.0.0's.
- **CRT's scanlines at exactly twice the game's size** (found after 2.0.5, from a question in issue 87): 640x448, an
  Anbernic's and an R36S's always and a Switch's 2 PLAYERS, had none: a row's two lines are at a quarter and three
  quarters of it, as dark as each other. make_crt_overlay gives the first all its light there and takes from the second
  what both gave up (0.736 of the first in CRT, 0.854 in CRT SOFT), so the picture is as bright as before. Checked on
  Windows: the function before and after at each height from 200 to 2400, of 224 and 448 rows, both looks: the exact
  doubles alone change; a window of 640x448 (WINDOW 2, WIDE OFF) has them in both looks. Not tried: a device. At sizes
  near the double (2.05 times, say) the scanlines still came and went down the picture: the next entry.
- **CRT's scanlines at any size**: a line's place was worked out from where it falls between its row's edges, which at a
  size that is no whole number of times the game's drifts from row to row, so that the scanlines came and went down the
  picture (720 lines: a row's darkening from 0.21 to 0.42; 459 lines: from none to 0.45). By its place among its row's
  lines now (scanline, main.c): 0.22 to 0.24 and 0.22 to 0.26. Under twice the size a row has a line or two, no room
  for a scanline: none there (the phosphor columns and the vignette stay). Checked with the function itself at every
  height from half to twelve times 112, 224 and 448 rows, and a frame of the game worked out with it before and after
  at 459 and 720 lines. Not tried: seen in the window.
- **A split second of something wrong from the results to the title** (issue 31, issue 25's last report): START on the
  ranking goes to the title at once, whose first step moves the background and sends its colours, while its fade from
  black takes its first step a frame or two later; till then the ranking was seen with the background in pieces and the
  title's colours. The arcade always gets there from a fade out. The same from the demo's race, the pause's QUIT GAME,
  the network's start and the route map beside the race, as it came and as it went. Now the screen is black from that
  same frame (console_black_screen, console.c). Checked frame by frame before and after (the ranking in 4:3, 16:9 and
  21:9 and in its fade in, the car, the demo, QUIT GAME, RESTART, the map coming and going); 9,000 frames of ARCADE's
  race with the same state as before. The network's start uses the same code, not tried for this.
- **A network race's START stopping the game** (issue 43, still so in 2.0.1, its player's Steam Deck naming
  race_car_draw_part; issue 20 most likely the same): the right seat's screen, not shown, runs the attract mode behind
  the menu, its demo race from about frame 1530 on. link_set_up clears the race records, and the demo's car, of its own
  model, took its frame from an empty one: an animation before its model's first, past the end of
  race_car_body_wheel_kinds, and a rider's animation from there. The arcade reads some other word of its ROM; here it is
  an access violation, or not, by what lies there. 2.0.1's check (a number at a time) could not see it, and its 60 races
  pressed START at the frame 1300, before the demo. Now a seat whose demo race runs goes back to the title as the
  records are cleared, at the link's start and its end (end_demo_races, console.demo_seats), whatever mode it is in by
  then: with the host's entries here together with its START, race_entries_update has already put it in the entry
  invitation, whose first step still draws the demo's cars (the fix's first version missed it: one stop in some 90
  STARTs, nine of ten with the START 12 frames late). And another device's car keeps the model it was made of and an
  animation of that model's, from the frame it is made in (keep_car_model; a record without its animation yet stopped
  both devices).
- **The host racing alone after its START** (found with the above, no player has said so): the same entry invitation on
  the left seat's screen, where the START was not taken: that device stayed out and the host waited its 10 seconds. The
  START is taken there too.
- **Each device in a race of its own** (the same): the devices keep the newest block of each other, so two entries a
  frame apart whose blocks came together lost the first, and a device that lost the host's hosted its own race (3 of 8
  with the network read every 6 frames). Machine 1 takes the next entry once every device has seen the last, a second
  at the most (hold_entries).
  The three checked with pairs of headless games on one computer: 48 STARTs over the demo's frames, 17 of them with the
  START late or the blocks 6 to 15 frames apart, no stop, no car's animation outside its model's, and both devices with
  the same host and the same racers; menu, two_players and the first 6,500 frames of reverse the same as before, state
  and picture. Not tried: two real devices, more than two, two players on one.
- **A touch the system takes away** (found reading touch.c, no player has said so): SDL 3 says it with
  SDL_EVENT_FINGER_CANCELED (Android's notifications pulled down, a call), which touch_event did not know: the wheel
  or the pedal under that finger stayed held. It lets go now, as with the finger lifted. Not tried: a phone.

## To do

- 32:9 (issue 44): for one player it would need each stage's scenery drawn further out than the game places
  it; for 2 PLAYERS side by side it is 16:9 a screen, which needs WIDE in 2 PLAYERS (today both screens are the
  board's 320).

- **The video on the GPU** (Sebas, 19-12-2026: "enviar a hardware video y sonido", "para fijar fps en todos
  lados"; his choice, OpenGL ES 3 of the port's own, so that the Switch and the Anbernic use theirs): the Switch's
  four players' screens and the handhelds without frames left out (the R36S's ORUNNERS_FRAMESKIP). The CPU's
  video stays the reference (the hashes, the headless), and the GPU's picture is read back and compared with it,
  pixel for pixel, on tests/console. In SDL's own GL context as gl_present.c (OpenGL ES 3.0, GLSL ES 3.00; GL
  3.0, GLSL 1.30: integer textures and bits; SDL's GLES 2 renderer keeps a higher major asked for before it).
  Done (19-12-2026: above): the mixer, the layers, the sprites, the handhelds' SDL 2; the R36S without
  ORUNNERS_FRAMESKIP (Sebas: "Frameskip 0"), every frame drawn. Left: tried on the devices (the R36S at 60 a
  second with every frame: if not, its pace log measured and the slow part made faster), the Switch's four screens. Not on the
  Raspberry Pi 3 (OpenGL ES 2 alone) nor Apple's systems (Metal).
- The handhelds' SDL 2 with SMOOTH's and CRT's shader (a texture its renderer is given to bind stays in its
  cache). (Sebas, 19-12-2026: the filters as they are, on the GPU; no curved screen.)
- VSYNC's screen pace on a 60 Hz screen (a TV, the Switch, a Raspberry Pi): smooth, and the sound's queue.
- The network: checked between devices (Android's multicast lock on a phone that dropped the beacons; the
  Switch, the Steam Deck) (issue 34).
- (done after 1.0) The decompilation's new version merged (2b4e7a0: the game's state as one structure, C
  pointers into it and into the program ROM's records): the core's console-original at arcade-decomp
  82aadc8 with CONSOLE_ORIGINAL; console/ reads the state through game-> and the pointers screen,
  current_object and player_car; data_elsewhere has its way back (address_elsewhere) and rom_pointer reads
  it, for FULL's and REVERSE's courses. The console's frames the same as before it.
- 2 PLAYERS on the Switch up to 4 players a console (Sebas, 30-10-2026), the screen in four, with the
  network's multiplayer (two cabinets in one device).

## Order

1. The build: CONSOLE_ORIGINAL in the core, console/, the two executables, the headless console build.
2. One screen, one sound, no coins.
3. The SEGA presentation and the title's menu (ARCADE, 2 PLAYERS, OPTIONS, EXIT; DELUXE's place).
4. OPTIONS: the test mode's settings, VIDEO with PIXELS, CONTROLS with Kenney's icons, VOLUME, SOUND TEST.
5. 2 PLAYERS with its two layouts.
6. DELUXE: TIME ATTACK, FULL, REVERSE.
7. WIDE.
8. The first run without Python: the game takes its assets out of the player's orunners.zip itself (a C
   extractor that writes the folder extract_assets.py writes), as SegaSonic's does; then the CI's packages,
   the Switch, Android and Anbernic.
9. The network.
