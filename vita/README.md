# Alice on PlayStation Vita

This development port uses the reconstructed PC engine at `5c71707`. The local
server, cgame and fgame run in one native ARM application. The GXM renderer
draws the live game at **960 × 544**. The Linux tests need no console.

## Play

Install **`vita/build/AmericanMcGeesAlice.vpk`** (`ALICE1001`, also copied to `vita/build/gxm.vpk`). Keep the original PC files.
The VPK includes the executable, application metadata, PS Vita UI pack (`pak9_vita_ui.pk3`), and license. Supply
your own data from the 2011 PC release (`Alice1/bin/base/`).

From the repository root, choose a **new output folder**. The staging tool
refuses an existing folder and verifies the copied files by SHA-256.

```sh
python3 vita/stage_data.py "/path/to/Alice1/bin/base" ./private/Alice1 --include-loc
```

Copy the resulting `Alice1` directory to `ux0:data/`. Check that
`ux0:data/Alice1/base/pak0.pk3` exists. If all six `.pk3` archives are
already under `ux0:data/Alice1/base`, stage only the loose UI/config files (and optional `loc/` packs) to merge into it:

```sh
python3 vita/stage_data.py "/path/to/Alice1/bin/base" ./private/Alice1-loose --reuse-packs --include-loc
```

Save slots (`ux0:data/Alice1/save/`), settings (`config.cfg`),
logs (`engine.log`) and generated navigation data belong to `ux0:data/Alice1`. Keep
that folder private and back it up before updating. Optional official or community
language/dub/fansub packs (`base_f.pk3`, `base_g.pk3`, `base_s.pk3`, `base_d.pk3`,
`base_i.pk3`, `base_j.pk3`, `base_ru.pk3`, `pak5_russian.pk3`, `pak5_polish.pk3`, etc.) placed in
`ux0:data/Alice1/base/loc/` are auto-discovered and selectable in **Options → Game → Language**
(`vita_lang`, defaulting to `auto` based on PS Vita system language).

Italian subtitles (`pak5_italiano.pk3`, 43 text `dialog/*.tlk` files by **Doppiapunta & Micartu**
/ **I Figli di Gaucci Productions**, archived on
[OldGamesItalia](https://www.oldgamesitalia.net/traduzioni/american-mcgees-alice)) are bundled
inside `pak9_vita_ui.pk3` (`vita_bundled/pak5_italiano.pk3`) and automatically installed to
`ux0:data/Alice1/base/loc/pak5_italiano.pk3` on startup when no Italian language pack is already
present. Existing custom Italian packs are never overwritten. The hardware test
executable in `build/hardware` is only for a controlled benchmark.

The normal startup requests **444 MHz ARM, 222 MHz bus, 222 MHz GPU and
166 MHz crossbar** for this process. Check `CLOCKS: phase=startup` in
`engine.log` for the effective settings. An external clock override can
change the result. Gameplay targets **60 FPS at 960 × 544** by default.
Busy scenes can still miss refreshes. Hold **R while launching** to target
30 FPS for that session. Release R after startup. Both modes use the native
resolution and leave the saved frame cap, menus and movie clock untouched.

| Action | Default control |
|---|---|
| Move, walk or run | Left stick, with a radial dead zone and a run threshold |
| Look | Right stick |
| Jump, ascend / descend | Cross / Circle |
| Interact | Square |
| Primary / alternate action | R / L |
| Previous / next item | D-pad left / right |
| Cheshire Cat / Vorpal Blade | D-pad up / down |
| Camera look / pause | Select / Start |
| Menu navigation | D-pad, Cross to confirm, Circle to go back |
| Skip a skippable scene / continue at the in-game death prompt | Triangle |
| Load a slot after the save menu opens | D-pad to select, Cross to confirm |

After a fall, the game can open the save menu automatically. Once you
see the slots, press Cross on the highlighted save. Triangle acts as
Back in this menu. An automatic slot can have a black thumbnail. Check
the level name and timestamp before confirming.

## Reproduce

From the repository root in Linux or WSL, with GNU Make and VitaSDK (tested
with GCC 15.2.0), vitaGL, vitaShaRK, SceShaccCgExt and mathneon:

```sh
export VITASDK="$HOME/vitasdk"
make -C vita -j6 host-check check gxm
python3 -B -m unittest discover -s vita -p '*_test.py'
```

For runtime tests use the SDL frontend of Vita3K, Python 3, Vulkan and
`xvfb-run`. Point `VITA3K` to an absolute executable path. One WSL setup uses
the following environment.

```sh
export VITA3K="/path/to/Vita3K/AppRun"
export VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json
bash vita/smoke.sh

# Native GXM: local data, no guest shader compiler.
export ALICE_BASE="/path/to/Alice1/bin/base"
BOOT_MAP=hatter1 BOOT_TIMEOUT=180 bash vita/smoke.sh gxm
python3 vita/campaign.py --jobs 2 --vpk vita/build/AmericanMcGeesAlice.vpk --out /tmp/alice-private-qa
python3 vita/music/check.py

# Reference only: vitaGL requires a guest shader compiler.
make -C vita -j6 game
export SHACCCG="/path/to/libshacccg.suprx"
bash vita/boot.sh
BOOT_MAP=gvillage BOOT_TIMEOUT=150 bash vita/boot.sh
```

Each test uses a new directory in `vita/build`, a private emulator profile
and a timeout (40 seconds for the module probe, 90 for the engine by default).
The engine harness caches private copies of the PC archives in the ignored
build directory and stages English UI files. Do not distribute this directory.
The original data, saves, shared profiles and physical console are not used
as write targets. No PC or shader compiler files are included in the VPK.

The boot harness adds an `app0:boot-test` marker to its unpacked copy only.
Without a map it checks common initialization and 12 frame calls. With a map,
it requires CA_ACTIVE, at least 30 advancing snapshots spanning five simulated
seconds, display submissions, two distinct non-flat center crops on private
Xvfb, and a clean exit without invalid guest memory accesses. Host-side pixel
sampling uses libX11, not the guest display pointer: the guest can see stale
memory even when Vita3K is showing a changing scene. This is not an image
parity test or an FPS measurement. The normal VPK has no automatic exit.

## What is built

- `build/AmericanMcGeesAlice.vpk` (also copied to `build/gxm.vpk`, Title ID `ALICE1001`, `APP_VER=02.04`, `ATTRIBUTE2=12`): native GXM engine. `build/native/game.elf`
  and `game.map` in the same native directory provide symbols and link evidence.
  The target checks `sceGxmDraw` and rejects GL and runtime compiler linkage.
- `build/engine.vpk` (`ALDCP0001`): engine, server, both game modules and
  the Vita platform adapters. `game.elf` is the corresponding symbolized ELF.
  The guest writes `ux0:data/Alice1/engine.log`; the host log is
  `console.log` in the run directory.
- `build/combined.o`: a **relocatable** ARM link of 123 engine, 29 client and
  82 game translation units, plus Vita glue. Counts include shared files built
  with different module definitions. This is not a final executable.
- `build/imports.txt`: references before the final link against platform
  adapters, SDK libraries and the C/C++ runtime, not missing VPK symbols.
- `build/probe.vpk` (`AVPROBE01`): executable test of both static modules plus
  selected engine code. It checks the clock, directory enumeration, data root,
  plane tests, reciprocal square root and stereo sample conversion. It validates
  the export tables twice without calling game initialization or loading a map.

## Native graphics

`gxm/adapter.c` consumes the engine's qgl dispatch after stage evaluation,
including indexed positions, colors, two UV sets, model and projection
matrices, as well as immediate sky strips and UI quads. Shared renderer
sources still use vitaGL headers for types and tokens. No GL implementation
is linked into the native VPK. `gxm/device.c` uses SDK enum sizes and submits
live batches directly to SceGxm. The context and paired Cg/GXP programs
come from the local GPL-2.0-only wemino-gxm prototype at `b5579bb`.
The build embeds the precompiled GXP files, not the Cg text. Shader edits
require recompilation before packaging. No scene dumps are used.

The submission worker issues the frame's ordered draw packets on a second
core. It drains before the scene ends. At 60 Hz the next scene can fill
the opposite end of the 12 MiB geometry stream while the GPU finishes the
previous scene. Its span is protected until the display callback starts
or a fence completes. A full stream, texture mutation or readback waits
for completion. The display queue still holds one pending entry.
The texture allocator has an
88 MiB pool and up to 16 MiB of overflow storage. It supports mip chains,
alpha comparisons after modulation, linear distance fog and depth bias.
The save path takes a private copy of a completed frame for thumbnails.
Desktop debug states, user clip planes, scissor, stencil shadows, extended
combiners and general-purpose pixel readback remain incomplete. Inspect
mirrors, fog, sky and flares on the target when changing the renderer.

The native map test requires multiple completed presents with indexed,
textured perspective draws after the first active snapshot. `ten_ms` is
elapsed guest time over ten consecutive 3D frame intervals, including
the engine cap and emulator overhead, not GPU time. Optional `CAPTURE_AT=45`
writes one private `display.png` in the ignored run directory once at least
45 snapshots and a non-flat frame are observed. Leave it unset for timing.

## Hardware testing

`make -C vita -j6 gxm-device` builds an instrumented SELF with a separate
entry point and scripted controller input. The test target can start on a
map by name, walk routes, exercise the Hatter and Jabberwock fights or run
a save and reload. It records display callbacks and effective clocks. It
shares the engine and renderer with the normal package. Keep test data and
logs isolated. The normal VPK starts at the title screen.

For Fortress of Doors, put one of these requests in the test data
directory's `bench-map` file without a trailing newline. All three use
the first campaign entrance from Pandemonium. The ordinary `walk-fortress1`
starts at the return from Beyond the Wall.

- `60-turn-fortress1` repeatedly turns between 180° and 105° to bring
  the portal into view quickly.
- `60-sweep-fortress1` turns twice at different elevations at the drop point.
- `60-approach-fortress1` walks through the doorway before the two turns.

Match each `LOOK` line to the following `DEVICE` line for the rendered
view direction and display interval. Use `MOTION` to check the route.

Use the following commands on logs retrieved from the test build.

```sh
python3 vita/measure.py --require-clocks run/engine.log
python3 vita/qualify.py --pack "$ALICE_BASE/pak0.pk3" --samples samples.json \
    run30*/engine.log run60*/engine.log > coverage.csv
```

The second command requires exactly one input window at each target per
map in the local archive. It reports the opening separately from the
20-second measurement, preserves deaths, cutscenes and map changes, and
counts the physical refresh intervals between frames. Each map starts
directly, so equipment and world state can differ from a campaign save.
The 39-visit loading exercise includes three revisits in a single process.
These checks do not certify every puzzle, transition or fight in the game.

The device log also reports three times from the same tick, after pacing
and before reading input. `submit_us` ends at scene submission, `ready_us`
at the display callback before its waits and `scan_us` at the display
refresh. The gap between submission and callback can include queued frames
and scheduler delays. Use `vb` for the actual display cadence.

To exercise the server's campaign transitions and automatic saves under
Vita3K, run the following in a fresh emulator profile. The harness creates
the profile on launch.

```sh
make -C vita -j6 gxm gxm-device
BOOT_TRIAL=campaign BOOT_TIMEOUT=1200 bash vita/smoke.sh gxm
```

The private executable visits 39 map entries in order. It sends the game's
`gamemap` command with the destination and spawn selector. Each stop
checks the server's full destination, the client's BSP filename and five
seconds of simulation. This reproduces the cache selection used when
entering a level from another one. Travel is triggered by the harness
and bypasses the puzzles and exit volumes.

Use `BOOT_TRIAL=campaign-reload` to continue the run by loading all 38
automatic saves from that profile, including the numbered return slots.
The test waits for another five seconds of simulation per load.

## Boundaries

The linker resolves each module's COMDATs before localizing all definitions
except its API entry point. This isolates its class and event registries, but
unloading a static module does not reset its storage or rerun constructors.
The travel test exercises repeated starts and shutdowns. Game code uses 32-bit enums because
the SDK default truncates some animation flags stored in `qboolean`. The SDK
objects use variable-width enums; the resulting linker warning is expected.
Audit any SDK structs containing enums before passing them across that boundary.

The audio thread mixes WAV effects, music and cinematic sound at 48 kHz.
The MP3 decoder is [minimp3](third_party/minimp3), with its license included.
The SD-card files are read outside the audio callback. Startup logos are
skipped. Starting a new game from the menu still plays the opening movie.
Some optional assets and dialogue lip files are missing from the
tested data. Vita3K can return black thumbnails from guest display memory.
Check an actual handheld when verifying these. Desktop launch, external
networking and PC achievements are unavailable. Long play sessions,
suspend/resume and end-to-end progression still need hands-on testing.
