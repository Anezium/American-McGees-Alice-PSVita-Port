# Vita development port

This ports the existing source at `5c71707`. The engine VPK runs the real
client, local server and game modules. It is an emulator-tested development
build, not a release. No hardware connection is needed for these checks.

## Reproduce

From the repository root in Linux or WSL, with GNU Make and VitaSDK (tested
with GCC 15.2.0), vitaGL, vitaShaRK, SceShaccCgExt and mathneon:

```sh
export VITASDK="$HOME/vitasdk"
make -C vita -j6 check game gxm
```

For the runtime test use the SDL frontend of Vita3K, Python 3, Vulkan and
`xvfb-run`. Point `VITA3K` to an absolute executable path. On alice-gates:

```sh
export VITA3K="$HOME/wemino-gxm-2601213/AppDir/AppRun"
export VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json
bash vita/smoke.sh

# Native GXM: local data, no guest shader compiler.
export ALICE_BASE=/mnt/e/alice-host/alice1-ref/bin/base
BOOT_MAP=hatter1 BOOT_TIMEOUT=180 bash vita/smoke.sh gxm

# Reference only: vitaGL requires a guest shader compiler.
export SHACCCG="$HOME/wemino-gxm-2601213/fs/ur0/data/libshacccg.suprx"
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

- `build/gxm.vpk` (`ALDCP0002`): native GXM engine. `build/native/game.elf`
  and `game.map` in the same native directory provide symbols and link evidence.
  The target checks `sceGxmDraw` and rejects GL and runtime compiler linkage.
- `build/engine.vpk` (`ALDCP0001`): engine, server, both game modules and
  the Vita platform adapters. `game.elf` is the corresponding symbolized ELF.
  The guest writes `ux0:data/alice-decomp/engine.log`; the host log is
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

The 12 MiB stream is fenced at presentation. The 88 MiB texture pool reuses
pages only after the last referencing scene finishes. This first path uses
linear base-level filtering, modulation and a subset of alpha comparisons.
Multi-texture cutouts have a fixed 0.5 threshold. Extended texture combiners,
fixed-function fog, stencil shadows, user clip planes, scissor, debug lines
and synchronous framebuffer readback are not implemented. Long sessions,
map transitions and worst-case memory usage still need qualification.

The native map test requires multiple completed presents with indexed,
textured perspective draws after the first active snapshot. `ten_ms` is
elapsed guest time over ten consecutive 3D frame intervals, including
the engine cap and emulator overhead, not GPU time. Optional `CAPTURE_AT=45`
writes one private `display.png` in the ignored run directory once at least
45 snapshots and a non-flat frame are observed. Leave it unset for timing.

## Boundaries

The linker resolves each module's COMDATs before localizing all definitions
except its API entry point. This isolates its class and event registries, but
unloading a static module does not reset its storage or rerun constructors.
Map changes still need lifecycle tests. Game code uses 32-bit enums because
the SDK default truncates some animation flags stored in `qboolean`. The SDK
objects use variable-width enums; the resulting linker warning is expected.
Audit any SDK structs containing enums before passing them across that boundary.

The default data root is `ux0:data/alice-decomp`, separate from the Rust port.
Both graphics targets render at 960x544. The loading screen uses a clear instead of embedded
PC art. Debug stipple, desktop launch, external networking and PC achievements
are unavailable. The audio thread consumes stereo PCM from the software WAV
mixer at 48 kHz; MP3, streamed music and cinematic audio are not implemented.
The port maps pad state to key and mouse events. Pad feel, menus, saves,
sleep/resume, full campaign, audio quality and hardware performance still
need verification.
