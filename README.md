<p align="center">
  <img src="media/livearea-banner.png" alt="American McGee's Alice PS Vita LiveArea" width="760" />
</p>

<h1 align="center">American McGee's Alice — PlayStation Vita Port</h1>

<p align="center">
  <img src="https://img.shields.io/badge/Resolution-960%C3%97544%20Native-1f6feb?style=for-the-badge" alt="960x544 Native" />
  <img src="https://img.shields.io/badge/Target-60%20FPS%20%2F%2030%20FPS-2ea043?style=for-the-badge" alt="60 FPS / 30 FPS" />
  <img src="https://img.shields.io/badge/Renderer-Native%20SCE%20GXM%20%2B%203--Core%20SMP-8957e5?style=for-the-badge" alt="Native SCE GXM + 3-Core SMP" />
  <img src="https://img.shields.io/badge/libshacccg-Not%20Required-d29922?style=for-the-badge" alt="No libshacccg required" />
  <img src="https://img.shields.io/badge/License-GPLv2-blue?style=for-the-badge" alt="GPLv2" />
</p>

An unofficial native PlayStation Vita port of **American McGee's Alice (2000)** running at **native 960×544 and 60 FPS** via a custom **SCE GXM** renderer and **3-core SMP** architecture, built directly on **[Wemino/Alice1-decomp](https://github.com/Wemino/Alice1-decomp)**.

> [!IMPORTANT]
> **Project History — Migration from Looking Glass to Wemino/Alice1-decomp**
>
> Previously, this PS Vita port was developed on our Rust fork of [Looking Glass](https://github.com/looking-glass-project/LookingGlass) ([Anezium/LookingGlass-PSVita](https://github.com/Anezium/LookingGlass-PSVita)), originally created by **skulitom** and contributors with PS5 port work from **periodicalpanda**. That earlier v1.0 / v1.1 documentation and history is preserved on the [`legacy/looking-glass-docs`](https://github.com/Anezium/American-McGees-Alice-PSVita-Port/tree/legacy/looking-glass-docs) branch (and its Rust source remains at [Anezium/LookingGlass-PSVita](https://github.com/Anezium/LookingGlass-PSVita)).
>
> Development has now moved to a **new native C/C++ port** based directly on **[Wemino/Alice1-decomp](https://github.com/Wemino/Alice1-decomp)** — the full source reconstruction of the 2011 PC engine (`alice.exe`), client (`cgamex86`), and game (`fgamex86`) with VorpalFix improvements — paired with a bespoke **native SCE GXM** graphics backend and **3-core SMP** pipeline. This brings **1:1 PC gameplay, physics, scripts, AI, and save compatibility** while unlocking locked **60 FPS at full 960×544** without `vitaGL` or `libshacccg.suprx`.

**Documentation:** [Credits & Licences](CREDITS.md) · [File Checksums (`INSTALL-CHECK.md`)](INSTALL-CHECK.md) · [Native Auto-Updater (`vita/UPDATER.md`)](vita/UPDATER.md) · [Known Limitations](KNOWN-ISSUES.md) · [Technical & Build Notes (`vita/README.md`)](vita/README.md) · [Upstream PC Decomp Notes (`README.upstream.md`)](README.upstream.md)

---

## Highlights

- **Native 960×544 SCE GXM Renderer — Zero `libshacccg.suprx`:** All 18 vertex and fragment shaders (2 vertex + 8 zero-cost default-gamma + 8 on-demand Padé[2/1] gamma) are precompiled into `.gxp` binaries embedded directly inside `eboot.bin`. No `vitaGL`, no `vitaShaRK`, no runtime shader compiler, and no first-launch shader hitching.
- **3-Core SMP Architecture + Hardware HSR:**
  - **Core 0:** Game simulation (`fgame`), client (`cgame`), and early frontend setup.
  - **Core 1:** Dedicated SCE GXM render backend with opaque Hardware Hidden Surface Removal (`NULL`/`NONE` blend state).
  - **Core 2:** Asynchronous 48 kHz audio mixer (native-rate PCM resampling + `minimp3`), lighting/pose/submission workers, and campaign-wide RAM-budgeted audio preloader.
- **60 FPS Default & Live 60 / 30 FPS Toggle:** Targets **60 FPS** at native 960×544 out of the box (automatically requesting **444 MHz ARM / 222 MHz Bus / 222 MHz GPU / 166 MHz XBAR** — no PSVshell required). Switch live between **60 FPS** and **30 FPS** at any time in **Options → Audio / Video** (`vita_fps`), or hold **`R`** while launching for a one-session 30 FPS override.
- **Real-Time Hardware Brightness (`r_gamma`):** Implemented directly inside dedicated GXM fragment shaders bound on demand whenever Brightness deviates from stock default — zero GPU overhead at default brightness, zero extra render passes, and zero extra VRAM.
- **Native PlayStation Vita UI & Hybrid Controls:**
  - Custom PlayStation Vita button icons (`×`, `○`, `□`, `△`, `L`, `R`, sticks, D-pad) and an engraved PS Vita PCH-1000 **Controls** screen packed automatically inside `app0:base/pak9_vita_ui.pk3`, localized across **English (`INT`)**, **French (`FRA`)**, **German (`DEU`)**, and **Spanish (`ESN`)**.
  - Hybrid menu navigation: navigate with **D-pad / Left Stick** (with soft auto-repeat) or move a free pointer with the **Right Stick** or **Front Touchscreen** (tap to click, drag sliders).
  - Progressive Right Stick aim curve in gameplay, `△` view recentering, and `scePowerRegisterCallback` suspend/resume handling.
- **Localized Level & Difficulty Selector (`Select` on Main Menu):** Press **`Select`** (or click **Levels**) on the Main Menu to jump directly to any of the **39 canonical campaign visits** (all 36 maps including the 3 return visits to *Fortress of Doors*, *Skool Daze*, and *Caterpillar's Plot*) across all 9 chapters (`L`/`R` skips chapters, Left/Right switches Easy / Normal / Hard / Nightmare) with authentic progressive weapon loadouts and localized map titles.
- **Native PlayStation Vita Auto-Updater:** Checks GitHub Releases once at startup over TLS 1.2 (using bundled Mozilla roots, SHA-256 verification, atomic same-volume swap with rollback, and native `SceMsgDialog` progress UI), controllable anytime via **Options → Game → Check for Updates** (`vita_update_check`). See [vita/UPDATER.md](vita/UPDATER.md).
- **Full Multi-Language, Dub & Community Fansub Support:**
  - Auto-discovers any valid `.pk3` placed in `ux0:data/Alice1/base/loc/`: official 2000/2011 packs (`base_f.pk3` French, `base_g.pk3` German, `base_s.pk3` Spanish, `base_d.pk3` Dutch, `base_i.pk3` Italian, `base_j.pk3` Japanese full dub, menus, `j00font`–`j16font` & subtitles), Russian SoftClub Cheshire28 (`base_ru.pk3` full dub, menus, Cyrillic font & subtitles), and community translations/fansubs (`pak5_italiano.pk3`, `pak5_russian.pk3`, `pak5_polish.pk3`, Czech, Hungarian, Portuguese, Slovak, Croatian, Slovenian, Romanian, Turkish, Ukrainian, etc.).
  - **Italian Subtitles Bundled Out of the Box (`v2.0.4`+):** The complete 43-file Italian subtitle translation (`pak5_italiano.pk3`, 846/846 dialogue cues, by **Doppiapunta & Micartu / I Figli di Gaucci Productions**, archived on [OldGamesItalia](https://www.oldgamesitalia.net/traduzioni/american-mcgees-alice)) is bundled inside `app0:base/pak9_vita_ui.pk3` and automatically installed into `ux0:data/Alice1/base/loc/pak5_italiano.pk3` on startup when no valid Italian pack is already present (never overwriting existing custom Italian packs, and keeping the 8-file VPK profile compatible with `v2.0`–`v2.0.3` auto-updaters).
  - Automatic PS Vita system language detection (`Auto`), selectable live in **Options → Game → Language** (`vita_lang`), with full **UTF-8 / Windows-1252 / Windows-1250 / Windows-1251 (Russian Cyrillic) / Japanese EA Square (`j00font`–`j16font`)** subtitle decoding and custom font loading (`gfx/fonts/` and `gfx/2d/fonts/`).
- **Unified `ux0:data/Alice1/` Layout & PC-Compatible Saves:** Game data, optional language packs (`base/loc/`), config (`config.cfg`), and PC-compatible saves (`save/`) all live cleanly inside `ux0:data/Alice1/`, completely isolated from the legacy Looking Glass Rust folder (`ux0:data/alice/`).

---

## Screenshots (Real PS Vita Hardware · 960×544 Native GXM)

Captured directly from physical PS Vita hardware running the native SCE GXM renderer at `960×544`:

| | |
| :---: | :---: |
| ![Fortress of Doors on PS Vita](media/screenshot-01-fortress-of-doors.png)<br>*Fortress of Doors (60 FPS)* | ![About Face Clocks on PS Vita](media/screenshot-02-about-face-clocks.png)<br>*About Face — Mad Hatter's Domain (60 FPS)* |
| ![About Face Real-Time Mirror on PS Vita](media/screenshot-03-about-face-mirror.png)<br>*About Face — Real-Time GXM Mirror & Subtitles (60 FPS)* | ![Royal Grounds Combat on PS Vita](media/screenshot-04-royal-grounds-combat.png)<br>*Royal Grounds — Ice Wand Combat (60 FPS)* |
| ![Pool of Tears on PS Vita](media/screenshot-05-pool-of-tears.png)<br>*Pool of Tears — Translucent Water (60 FPS)* | ![Level Selector on PS Vita](media/screenshot-06-level-select.png)<br>*Built-in Level & Difficulty Selector* |
| ![Official Japanese Subtitles on PS Vita](media/screenshot-07-japanese-subtitles.png)<br>*Official Japanese Edition (`j00font`–`j16font` Subtitles, 60 FPS)* | ![Russian SoftClub Cyrillic Menu on PS Vita](media/screenshot-08-russian-cyrillic.png)<br>*Russian SoftClub Cheshire28 Cyrillic UI & PS Vita Prompts* |

<p align="center">
  <img src="media/controls-psvita-preview.png" alt="Custom PlayStation Vita Controls Screen" width="680" /><br/>
  <em>Custom PlayStation Vita Controls screen and button prompts bundled in <code>pak9_vita_ui.pk3</code></em>
</p>

---

## Hardware Performance (Physical PS Vita · 960×544)

Measured on real PS Vita hardware at **960×544 native** with process clocks **444 MHz ARM / 222 MHz Bus / 222 MHz GPU / 166 MHz XBAR** (comparing the initial single-threaded native GXM baseline, the 3-core SMP + HSR milestone, and the latest integrated build `ae3dfc6` with `AliceFront`, campaign audio preloader, and zero-cost default-gamma shaders):

| Scene / Benchmark | Single-Thread GXM (`6cbf208`) | 3-Core SMP + HSR (`d6ef32d`) | Integrated Release (`ae3dfc6`) | Missed Refreshes (`ae3dfc6`) |
| :--- | :---: | :---: | :---: | :---: |
| **Royal Grounds** (`grounds1`, real-time walk) | 42.56 FPS | 59.94 FPS | **59.94 FPS** | **0 / 1,199** |
| **Mad Hatter Boss** (`hatter2`, real-time fight) | 44.49 FPS | 59.94 FPS | **59.94 FPS** | **0 / 1,199** |
| **Hedge Maze** (`hedge3`, real-time walk) | 55.54 FPS | 59.94 FPS | **59.94 FPS** | **0 / 1,199** |
| **Jabberwock's Lair** (`jlair2`, real-time fight) | 58.09 FPS | 59.94 FPS | **59.94 FPS** | **0 / 1,199** |
| **Pale Realm** (`rchess1`, real-time walk) | — | 59.94 FPS | **59.94 FPS** | **0 / 1,199** |
| **Rutledge Asylum** (`facade`, real-time walk) | — | 59.94 FPS | **59.94 FPS** | **0 / 1,199** |
| **Skool's Out** (`skool1`, real-time walk) | — | — | **59.89 FPS** | **1 / 1,199** |
| **Skool's Out Lift** (`skool1`, deterministic 921f) | 45.88 FPS | 59.71 FPS (`2 / 519`) | **59.94 FPS** | **0 / 921** (`0 / 594` focus) |
| **Pool of Tears Bank** (`potears1`, deterministic 1,056f) | 45.33 FPS | 59.77 FPS (`2 / 723`) | **59.88 FPS** | **1 / 1,056** (`1 / 723` focus) |
| **30 FPS Mode** (`skool1`, standalone 30 Hz cap) | 29.97 FPS | 29.97 FPS | **29.97 FPS** | **0 / 600** |

Across the 7 real-time 60 Hz tour maps verified on physical PS Vita hardware at `ae3dfc6`, **8,392 of 8,393 display refreshes hit 60 Hz (99.988%)** with 6 of 7 maps recording zero missed refreshes, while deterministic stress parity (`skool1` Lift `0 / 921` missed; `potears1` Bank `1 / 1,056` missed, exact `BANK48 digest=b92d0594`) improved over `d6ef32d` with zero crash dumps and zero texture pool overflow.

> [!NOTE]
> The integrated release (`ae3dfc6`) includes Core 0 frontend offloading (`AliceFront`), TOCTOU pacing fixes, campaign-wide RAM-budgeted audio preloading (all 36 maps under 40 MiB), on-demand hardware GXM `r_gamma` shaders (zero GPU overhead at stock default brightness, recovering 6.25–8.69 ms of SGX543 fragment time vs always-on Padé gamma), and the full PS Vita UX/controls suite.

---

## What You Need

- A homebrew-enabled **PS Vita** with **VitaShell** *(PlayStation TV has not been tested)*.
- **No `libshacccg.suprx` and no overclock plugin required.**
- Your own legal copy of the **English 2011 PC edition** of *American McGee's Alice*, bundled with *Alice: Madness Returns: The Complete Collection* (`Alice1/bin/base/`).
  - The original 2000 CD-ROM release and the standalone Steam edition of *Alice: Madness Returns* do not use this file layout.
- ~700 MB free on `ux0:` (plus ~100 MB per optional voiced language pack in `base/loc/` if you install French/German/Spanish/Japanese/etc. dubs).

---

## Installation

1. **Install the VPK:** Copy `AmericanMcGeesAlice.vpk` (Title ID **`ALICE1001`**, `APP_VER=02.06`) to your PS Vita and install it with VitaShell *(accept the extended-permissions prompt used by the built-in GitHub auto-updater)*.
2. **Stage your PC game data** from `Alice1/bin/base/`:
   - **Fresh standalone install** (stages the 6 `.pk3` archives + 28 loose UI/config files + optional `loc/*.pk3` packs with SHA-256 verification):
     ```sh
     python3 vita/stage_data.py "/path/to/Alice1/bin/base" ./Alice1 --include-loc
     ```
     Copy the generated `Alice1` folder to `ux0:data/` so that `ux0:data/Alice1/base/pak0.pk3` exists.
   - **Upgrading from an older `ux0:data/alice/` layout?** Move or copy the six base `.pk3` files into `ux0:data/Alice1/base/`, then stage only the 28 loose UI/config files (~12 MB) and merge them into `ux0:data/Alice1/base/`:
     ```sh
     python3 vita/stage_data.py "/path/to/Alice1/bin/base" ./Alice1-loose --reuse-packs --include-loc
     ```
     Copy the contents of `Alice1-loose/base/` into `ux0:data/Alice1/base/` (your legacy Looking Glass saves in `ux0:data/alice/private/saves/` are never touched; this port stores saves in `ux0:data/Alice1/save/`).
   - **Optional Languages, Dubs & Fansubs:** Italian subtitles (`pak5_italiano.pk3`) are automatically installed to `ux0:data/Alice1/base/loc/` by the VPK starting in `v2.0.4`. Drop any additional official (`base_f.pk3`, `base_g.pk3`, `base_s.pk3`, `base_d.pk3`, `base_i.pk3`, `base_j.pk3`), Russian SoftClub Cheshire28 (`base_ru.pk3`), or community (`pak5_russian.pk3`, `pak5_polish.pk3`, etc.) pack into `ux0:data/Alice1/base/loc/`, then choose it in **Options → Game → Language** (or leave on **Auto** to follow your PS Vita's system language).
   - See [INSTALL-CHECK.md](INSTALL-CHECK.md) for the exact list, sizes, and SHA-256 checksums of every required file.
3. **Launch** **American McGee's Alice** from the PS Vita LiveArea.

---

## Controls

| Input | Gameplay | Menus |
| :--- | :--- | :--- |
| **Left Stick** | Move (walk / run threshold) | Navigate (soft auto-repeat) |
| **Right Stick** | Look / Aim (progressive curve) | Free mouse cursor |
| **Front Touchscreen** | — | Direct cursor, tap to click, drag sliders |
| **`R` / `L`** | Primary / Alternate attack | — |
| **`×` (Cross)** | Jump / Swim up | Confirm (or Click when cursor is active) |
| **`○` (Circle)** | Climb / Swim down | Back / Cancel |
| **`□` (Square)** | Use / Interact | — |
| **`△` (Triangle)** | Center view / Skip cutscene / Retry on death | Back |
| **D-pad Left / Right** | Previous / Next weapon | Navigate / Adjust sliders |
| **D-pad Up / Down** | Cheshire Cat hint / Vorpal Blade | Navigate |
| **`Select`** | Camera view toggle | Open / close Level Selector (on Main Menu) |
| **`Start`** | Pause menu | Resume / Back |

- **Frame Rate (`60 FPS` / `30 FPS`):** Adjustable live in **Options → Audio / Video** (`vita_fps`). Hold **`R`** while launching to force 30 FPS for that session only.
- **Brightness:** Adjustable live in **Options → Audio / Video** (`r_gamma`), applied in hardware by the GXM fragment shaders.
- **Language / Dub / Fansub:** Selectable in **Options → Game → Language** (`vita_lang`, defaulting to **Auto** based on PS Vita system language; restart the game after switching).
- **Automatic Updates:** Toggleable in **Options → Game → Check for Updates** (`vita_update_check`, enabled by default; see [vita/UPDATER.md](vita/UPDATER.md)).

---

## Building from Source

Requirements: Linux or WSL with GNU Make, Python 3, and [VitaSDK](https://vitasdk.org/) (`arm-vita-eabi-gcc` / `g++`, tested with GCC 15.2.0).

```sh
export VITASDK="$HOME/vitasdk"
make -C vita -j"$(nproc)" host-check host-renderer-check check gxm
```

This runs all native host unit tests, compiles the engine (`alice`), client (`cgame`), game (`fgame`), native SCE GXM backend, and localized `pak9_vita_ui.pk3`, verifies that **no `vitaGL` / `vitaShaRK` / `SceShaccCg` symbols** are linked, and outputs `vita/build/AmericanMcGeesAlice.vpk` (`ALICE1001`, also copied to `vita/build/gxm.vpk`).

For emulator smoke tests, campaign travel validation, and hardware benchmarking scripts, see [vita/README.md](vita/README.md).

---

## Credits & Licensing

- **Upstream Decompilation:** **[Wemino/Alice1-decomp](https://github.com/Wemino/Alice1-decomp)** — reconstructed 2011 PC source code and VorpalFix improvements (GNU GPL v2).
- **PS Vita Native GXM Port:** **Anezium** — native SCE GXM renderer, 3-core SMP pipeline, hardware shader gamma, campaign audio preloader, PS Vita UI/controls, and LiveArea.
- **Previous Rust Port Attribution:** **[skulitom](https://github.com/looking-glass-project/LookingGlass)** & Looking Glass contributors, and **[periodicalpanda](https://github.com/periodicalpanda/LookingGlass-PS5)** (PS5 port work used in our earlier [Anezium/LookingGlass-PSVita](https://github.com/Anezium/LookingGlass-PSVita) port).
- **Original Engine & Game:** **id Software** (Quake III Arena, GPLv2), **Ritual Entertainment** (FAKK2 / ÜberTools), **Rogue Entertainment**, **American McGee**, and **Electronic Arts**.
- **Italian Subtitle Translation (Bundled `pak5_italiano.pk3`):** **Doppiapunta & Micartu** (**I Figli di Gaucci Productions**), archived on **[OldGamesItalia](https://www.oldgamesitalia.net/traduzioni/american-mcgees-alice)** (v1.1 text-only `dialog/*.tlk` subtitle files).
- **Third-Party Libraries:** **VitaSDK** and **[minimp3](vita/third_party/minimp3)** (CC0).

This codebase is licensed under the **GNU General Public License v2.0** — see [COPYING.txt](COPYING.txt) and [CREDITS.md](CREDITS.md). No copyrighted PC game assets (`.pk3` archives, maps, models, sounds, or movies) are distributed in this repository or in the VPK.

---

## Support

This port is free and open source. If you enjoy it and want to support my PlayStation Vita ports, you can buy me a coffee on Ko-fi (completely optional):

<p>
  <a href="https://ko-fi.com/anezium" target="_blank">
    <img height="36" style="border:0px;height:36px;" src="https://storage.ko-fi.com/cdn/kofi4.png?v=6" border="0" alt="Buy Me a Coffee at ko-fi.com" />
  </a>
</p>
