---
task: native-gxm
date: 2026-12-14
status: active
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
