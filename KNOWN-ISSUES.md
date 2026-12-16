# Known Limitations and Ongoing Work

## Current Status (Native SCE GXM · 3-Core SMP)

- **Tested dataset & platform:** Verified with the 2011 PC edition (`Alice1/bin/base/`) and optional `base/loc/*.pk3` packs (French, German, Spanish, Dutch, Japanese, Russian Cyrillic CP1251/UTF-8, Polish CP1250 verified end-to-end; localized `INT`/`FRA`/`DEU`/`ESN` PS Vita menus are bundled in `pak9_vita_ui.pk3`). PlayStation TV has not been tested.
- **Hands-on validation still in progress:**
  - Full start-to-finish campaign playthrough on physical hardware (automated campaign travel and reload tests cover all 39 map transitions and 38 automatic saves under Vita3K, plus 7 real-time 60 Hz tour maps and deterministic stress passages verified on physical Vita hardware at `ae3dfc6`).
  - Extended real-hardware suspend/resume stress testing (`scePowerRegisterCallback` + `gxm_on_suspend/resume` + audio suspend guard are implemented and cross-compiled, and need long-session physical sleep/wake verification).
  - Live switching from 60 FPS to 30 FPS after extended multi-map sessions should be tested interactively (standalone 30 FPS mode locks cleanly at 29.97 FPS / 0 missed refreshes on hardware).
- **60 FPS headroom in peak scenes:** Most campaign scenes lock at **59.94 FPS** on real PS Vita hardware at 960×544, while extreme bursts or rare transition frames can occasionally drop a single refresh. You can toggle live between **60 FPS** and **30 FPS** at any time in **Options → Audio / Video** (`vita_fps`), or hold **`R`** on launch for a one-session 30 FPS override.
- **Native GXM renderer scope:** The custom SCE GXM renderer implements multi-stage shaders, mip chains, alpha test, linear distance fog, depth bias, portals/mirrors, lens flares, and hardware fragment gamma (`r_gamma`). Desktop-only debug states, user clip planes, scissor test, stencil shadows, and general-purpose pixel readback are omitted.
- **Saves:** Saves live in `ux0:data/Alice1/save/` and are separate from the old Looking Glass Rust port (`ux0:data/alice/private/saves/`). Some automatic transition saves can capture a dark/black thumbnail if triggered mid-fade; check the map name and timestamp before loading.
- **Unavailable PC features:** Desktop launcher integration (`launchalice2`), network sockets, and PC achievements are disabled on PS Vita.

## Reporting an Issue

When opening an issue, please include:
1. The chapter / map name and what happened right before the issue.
2. Whether **Frame Rate** was set to **60 FPS** or **30 FPS** (and whether you used `R` at launch), plus which language pack (if any) was active.
3. Your `ux0:data/Alice1/engine.log` (never attach copyrighted `.pk3` game files).
