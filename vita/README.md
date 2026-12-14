# Vita ARM bootstrap

This is a port of the existing source at `5c71707`, not a playable build.
No retail data or hardware connection is required for the checks.

## Reproduce

From the repository root in Linux or WSL, with GNU Make, VitaSDK (tested
with GCC 15.2.0) and its `vitaGL.h` header:

```sh
export VITASDK="$HOME/vitasdk"
make -C vita -j6 check
```

For the runtime test use the SDL frontend of Vita3K, Python 3, Vulkan and
`xvfb-run`. Point `VITA3K` to an absolute executable path. On alice-gates:

```sh
VITA3K="$HOME/wemino-gxm-2601213/AppDir/AppRun" \
VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json bash vita/smoke.sh
```

Each test uses a new `vita/build/smoke.*` directory, an empty emulated
filesystem, a private profile and a 40-second timeout. Success requires both
the guest's PASS file and a clean guest exit. No installation on the Vita.

## What is built

- `build/combined.o`: a **relocatable** ARM link of 123 engine, 29 client and
  82 game translation units, plus Vita glue. Counts include shared files built
  with different module definitions. This is not a final executable.
- `build/imports.txt`: undefined references from the relocatable link. Includes
  ordinary C/C++ and SDK symbols as well as unimplemented platform services.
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
The renderer still describes desktop GL commands. `vitaGL.h` supplies types,
not a linked graphics backend. No native GXM game renderer, audio output,
input loop, full OS integration, or playing frame rate is validated here.
The loading screen uses a clear rather than artwork from the PC executable.
