---
task: gxm-hardware
date: 2026-12-15
status: active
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
