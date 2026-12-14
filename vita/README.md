# Vita development port

This ports the existing source at `5c71707`. The engine VPK runs the real
client, local server and game modules. It is an emulator-tested development
build, not a release. No hardware connection is needed for these checks.

## Reproduce

From the repository root in Linux or WSL, with GNU Make and VitaSDK (tested
with GCC 15.2.0), vitaGL, vitaShaRK, SceShaccCgExt and mathneon:

```sh
export VITASDK="$HOME/vitasdk"
make -C vita -j6 check game
```

For the runtime test use the SDL frontend of Vita3K, Python 3, Vulkan and
`xvfb-run`. Point `VITA3K` to an absolute executable path. On alice-gates:

```sh
export VITA3K="$HOME/wemino-gxm-2601213/AppDir/AppRun"
export VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json
bash vita/smoke.sh

# The following tests also need the local PC installation and shader compiler.
export ALICE_BASE=/mnt/e/alice-host/alice1-ref/bin/base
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

## Boundaries

The linker resolves each module's COMDATs before localizing all definitions
except its API entry point. This isolates its class and event registries, but
unloading a static module does not reset its storage or rerun constructors.
Map changes still need lifecycle tests. Game code uses 32-bit enums because
the SDK default truncates some animation flags stored in `qboolean`. The SDK
objects use variable-width enums; the resulting linker warning is expected.
Audit any SDK structs containing enums before passing them across that boundary.

The default data root is `ux0:data/alice-decomp`, separate from the Rust port.
The desktop command stream uses a vitaGL bridge at 960x544, not the native
GXM renderer experiment. The loading screen uses a clear instead of embedded
PC art. Debug stipple, desktop launch, external networking and PC achievements
are unavailable. The audio thread consumes stereo PCM from the software WAV
mixer at 48 kHz; MP3, streamed music and cinematic audio are not implemented.
The port maps pad state to key and mouse events. Pad feel, menus, saves,
sleep/resume, full campaign, audio quality and hardware performance still
need verification.
