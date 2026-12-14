---
task: native-gxm
date: 2026-12-14
status: passed-vita3k
scope_globs: ["vita/gxm*","vita/gxm/**","vita/Makefile","vita/smoke.sh","vita/README.md","vita/display_test.py","contracts/2026-12-14-native-gxm.contract.md"]
forbidden_globs: ["src/**","vita/video.c","vita/game.mk","vita/build/**"]
test_commands:
  - "make -C vita -j6 gxm"
  - "BOOT_MAP=hatter1 BOOT_TIMEOUT=180 bash vita/smoke.sh gxm"
max_failures: 2
---

# Goal
Present live textured Alice engine geometry using SceGxm on Vita3K, starting
with hatter1. Preserve the engine.vpk reference and static module exports.

# Non-goals
No hardware access, recorded scene replay, private data in Git, new gameplay,
shader parity claims or hardware performance claims.

# Constraints
Use a separate title and build products. No vitaGL or runtime compiler in
the native link or test profile. Retain real audio, input and simulation.

# Acceptance tests
| Check | Command | Expected |
|---|---|---|
| Link | `make -C vita -j6 gxm` | ARM ELF with GXM draws, no GL library |
| Live render | `BOOT_MAP=hatter1 BOOT_TIMEOUT=180 bash vita/smoke.sh gxm` | textured indexed 3D submissions during active snapshots, changing center crops, clean exit |
| Regression | `for m in gvillage hatter2 wchess1 jlair2; do BOOT_MAP=$m BOOT_TIMEOUT=180 bash vita/smoke.sh gxm || exit; done` | same checks |
| Baseline | `sha256sum vita/build/engine.vpk` | unchanged 5da70f2cad41d1a26400f454472b08eb4244c4479e7eee9d8a60646ccd629072 |

# Plan sketch
1. Adapt the local prototype's context and offline shaders.
2. Translate engine array draws, transforms, texture uploads and state.
3. Exercise and instrument native draws separately from display sampling.

# Context
Use the WSL environment in vita/README.md. Guest framebuffer reads can be
stale; inspect the X11 output. SDK enums use a different ABI from engine enums.

# Escalation and autonomy
Report unresolved repeated failures or scope changes. Choose stream sizes
and state coverage locally; document unsupported operations.

# Results
Tested `cb5c955` on alice-gates with Vita3K SDL/Vulkan, isolated profiles
and private PC archives. The native ELF contained both module exports,
`sceGxmBeginScene`, `sceGxmDraw` and `sceGxmDisplayQueueAddEntry`.
`make -C vita -j6 check gxm` and the two-cycle module probe passed.
Native VPK SHA-256: `6ed655aae9fd83615df2bd0007f721c88bce83d391b7b8668460b1c8903319f9`.
The vitaGL hash was unchanged and its hatter1 test passed (90 snapshots).

| Map | Entities spawned | Active snapshots | Presents after first snapshot | Simulated ms |
|---|---:|---:|---:|---:|
| hatter1 | 979 | 87 | 126 | 5000 |
| gvillage | 362 | 98 | 144 | 5000 |
| hatter2 | 330 | 91 | 132 | 5000 |
| wchess1 | 1374 | 96 | 140 | 5100 |
| jlair2 | 81 | 98 | 142 | 5000 |

All five passed live draw, non-flat changing display and clean exit checks.
Empty startup passed with 12 presents. Private captures were inspected:
hatter1 showed the corridor, clock, character and HUD. Present 470 logged
236 textured indexed 3D batches, 11,188 triangles and 82 dual-texture batches.
The native image exhibits more high-frequency texture detail than vitaGL;
this is not a pixel parity test.

One hatter1 ten-frame window took 3889 ms with PNG capture enabled; the
cause is unconfirmed. Two fresh runs without PNG capture passed with 89
and 90 active snapshots. Their first ten-frame intervals took 1112 and
1264 ms, the second 391 and 419 ms, and subsequent windows 330-337 ms.
No sustained frame rate or physical hardware result is inferred.
