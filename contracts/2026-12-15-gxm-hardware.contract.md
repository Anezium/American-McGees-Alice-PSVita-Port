---
task: gxm-hardware
date: 2026-12-15
status: measured
scope_globs: ["vita/main.c", "vita/gxm.mk", "vita/gxm/**", "vita/README.md", "src/qcommon/qfiles.h", "src/qcommon/tiki_main.cpp", "contracts/2026-12-15-gxm-hardware.contract.md"]
forbidden_globs: ["vita/build/**", "vita/video.c"]
test_commands: ["make -C vita -j6 gxm-device"]
max_failures: 2
---

# Goal
Measure the live native engine on a physical Vita in hatter1. Keep the
emulator VPK and the owner's original game installation unchanged.

# Non-goals
No permanent installation, persistent power settings, firmware changes or reboots.
After the stock run the owner requested the Looking Glass profile. Request
444/222/222/166 MHz (ARM, bus, GPU, Xbar) inside the GXM process and
record the clock readbacks during the same test.

# Constraints and plan
Reserve the shared slot, verify closed LiveArea and back up owner files.
Use the locked FTP driver and a reversible, hash-checked SELF swap.
Use the existing Alice archives only as a read-only CD search path;
stage loose files and write output only in a new, isolated test root.
Capture a live frame and retrieve measured frame intervals, then restore
and independently read back the owner installation before releasing.

# Acceptance
| Check | Command or manual check | Expected |
|---|---|---|
| Link | `make -C vita -j6 gxm-device` | Standalone test SELF, no vitaGL |
| Live | Inspect UVC capture and `grep -E 'GXM:|VITA: active snapshot|VITA EXIT' engine.log` | Real scene, advancing snapshots, timed submissions and exit |
| Restore | Inspect owner-final.json and final LiveArea | ALL MATCH and closed |

# Context, escalation and autonomy
Use the WGXM13 host adapter in alice-gates. Stop on conflicting ownership,
unrecognized file changes or ambiguous staging. Preserve dumps. Choose
sample duration and diagnostic verbosity locally. Do not infer performance
from emulator timings or include loading in the steady-state measurement.

## Hardware-driven scope change
First run: data abort at game.elf+0x2a29a in TIKI_Anim_Random after 979
entities. The ARM float load used 0x852e3b0d + 176. The retail spider
CIK record starts at offset 0x439d from 0x852df770, matching the dump.
Allow byte-aligned CIK commands and animation definitions on Vita without
changing the serialized sizes. Regression gate: pass this exact map startup
on hardware, not just under Vita3K.

## Hardware results

The corrected test completed the original hatter1 startup and both boss
encounters on a physical Vita. The device binary for the matrix was built
from `e661ed2` (SELF SHA-256
`f9665034cc16c621e563855a25a6d8548d0bee516c0b7ada34fd0fbb90c4cc37`).
The four runs `hw63a`, `hw63b`, `hw63sa` and `hw63sb` use the same
executable. Every segment read back 444/222/222/166 MHz at 960 x 544.

`vita/qualify.py --pack` checked exactly one movement or combat window
per BSP and target across all 36 maps of the supplied PC installation.
Each window covers about 20 seconds of live input after the opening.
The score is 59.94 times the total number of frames divided by the total
number of display refreshes. A late frame exceeds two refreshes at 30
or one at 60. The results include all frames, even those after death.

| Target | Frames | On time | FPS | Windows without a miss | Longest in refreshes |
| --- | ---: | ---: | ---: | ---: | ---: |
| 30 | 21,573 | 21,522 | 29.9346 | 22/36 | 3 |
| 60 | 40,369 | 37,571 | 56.0483 | 10/36 | 3 |

At 30, the 51 misses were isolated. There were no deaths, cutscenes
or level changes within those 36 windows. Separately, 24 of 9,120
opening intervals were late, peaking at four refreshes. Disk loading
before the first visible frame is outside both measurements.
The original grounds1 route stopped near the Gryphon after about 198
units. The revised path passed seven emulator trials. Its hardware
timing is unverified. The first centipede2 tour had a 13-refresh hitch
associated with a cold sound read. It did not recur on this run.

The hatter2 actor had 15 distinct positions in 16 end-of-window samples
at 30. At 60, the actor stayed at one position across all 15 samples in
that part of the window. Its animation field changed. The traces alone
do not distinguish a script phase from a movement issue. The jlair2
run at 60 includes 485 frames with the player dead. The higher rate
remains experimental. Direct map starts, scripted input and short tests
do not cover an entire playthrough.

## Build and regression checks

The playable VPK uses the later `2ffd153` executable (SHA-256 of
`eboot.bin` is
`b1c6bd58ab2ac29bb6052f10a73e39ae6cba50e1d50d33579e5b5262e23bb8b7`).
This includes named-spawn BSP preloading and a cursor for ordered
animation events. A separate verification build compared 72,704 or
more cursor positions with the original insertion walk. In the logged
blocks, list visits decreased from 14,930,165 to 935,281. These are
operation counts. The revised executable has no measured hardware
FPS change attributed to it.

- Clean VitaSDK build and host checks with
  `make -C vita -j11 host-check check gxm-device gxm` passed.
  The PC compatibility guard at `49ca0da` preserves both ARM hashes.
- All 11 Python tests and the host decoder checks on 33 tracks passed.
- Vita3K cold starts covered 36 levels. A simulated campaign using
  server travel visited 39 destinations, including revisits. All 38
  automatic saves reloaded. This bypasses puzzle and exit logic.
- The regular VPK was exercised through the menu, including save,
  reload, and recovery after falling in wforest. On hardware, a prior
  hatter1 save restored the exact recorded origin and allowed movement.
- PC intro video, rendering corner cases such as reflections and stencil
  shadows, suspend/resume and end-to-end progression remain open.
  A script event limit warning still occurs during potears1 startup.

The desktop symbols, game files, logs, saves and local hardware
backups are outside the repository.
