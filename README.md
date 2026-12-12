# American McGee's Alice on PS Vita

This unofficial native port of American McGee's Alice (2000) runs on
[Looking Glass](https://github.com/looking-glass-project/LookingGlass), the open-source engine by **skulitom** and contributors.
**Anezium** created the [original PS Vita port](https://github.com/Anezium/LookingGlass-PSVita),
which uses code from [periodicalpanda's PS5 port](https://github.com/periodicalpanda/LookingGlass-PS5). See [NOTICE](NOTICE).

The v1.0 and v1.1 downloads have been withdrawn. Their source tags remain available.

**[Engine Source Code (LookingGlass-PSVita)](https://github.com/Anezium/LookingGlass-PSVita/tree/v1.1)** | **[Release Notes (v1.1)](RELEASE-NOTES-v1.1.md)** | **[Known Limitations](KNOWN-ISSUES.md)**

The VPK does not include the PC game files or the Sony shader compiler. See [Credits and licences](CREDITS.md)
for the LiveArea artwork and third-party notices.

## Screenshots

Captured directly on PS Vita hardware (`960×544` native resolution):

| | |
| :---: | :---: |
| ![Royal Grounds on PS Vita](media/screenshot-01-royal-grounds.png)<br>*Royal Grounds* | ![Jabberwock boss fight on PS Vita](media/screenshot-02-jabberwock.png)<br>*Jabberwock's Lair* |
| ![Mad Hatter boss arena on PS Vita](media/screenshot-03-mad-hatter.png)<br>*Mad Hatter boss arena* | ![Rotating mirror portal in The Keep on PS Vita](media/screenshot-04-keep-mirror.png)<br>*Live mirror portal — The Keep* |
| ![Live mirror reflection in Mad Hatter's Domain on PS Vita](media/screenshot-05-hatter-mirror.png)<br>*Live mirror reflection — Mad Hatter's Domain* | ![Camera portal doorway in Skool's Out on PS Vita](media/screenshot-06-skool-portal.png)<br>*Camera portal — Skool's Out* |
| ![Mushroom cavern on PS Vita](media/screenshot-07-mushroom-cavern.png)<br>*Centipede cavern* | ![Pale Realm checkered courtyard on PS Vita](media/screenshot-08-pale-realm.png)<br>*Pale Realm* |

## What you need

- A homebrew-enabled PS Vita with VitaShell. PlayStation TV has not been tested.
- `libshacccg.suprx` at `ur0:data/libshacccg.suprx`. If it is missing, extract it from your console with
  [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D).
- Your own English 2011 PC edition of American McGee's Alice, bundled with *Alice: Madness Returns: The Complete Collection*
  (files live under `Alice1/bin/base/`). The six required PK3s are listed below. The original 2000 CD-ROM release and the
  standalone Steam release of *Alice: Madness Returns* do not include this layout.
- About 700 MB free on `ux0:` for the base game, port and shader cache. Optional language packs take extra space.

## Install

1. If you already have `AmericanMcGeesAlice.vpk`, install it with VitaShell. If you already have v1.0 installed, v1.1 installs directly over it (`ALICELG01`, `01.10`) without removing your saves.
2. Copy these six files from the PC game's `Alice1/bin/base/` directory to `ux0:data/alice/base/`, keeping their names.

   | File | Size (bytes) |
   | --- | ---: |
   | `pak0.pk3` | 289,276,327 |
   | `pak1_large.pk3` | 157,856,770 |
   | `pak2.pk3` | 102,269,403 |
   | `pak3.pk3` | 93,026,431 |
   | `pak4_english.pk3` | 49,731 |
   | `pak5_mod.pk3` | 18,133,775 |

   `pak0_low.pk3` does not replace `pak0.pk3`. See [file sizes and SHA-256 checksums](INSTALL-CHECK.md)
   to check your copy. An installer or homebrew catalogue can install the VPK but cannot supply the PC files.
3. Close VitaShell and launch **American McGee's Alice** from LiveArea. First launch can take longer while
   shaders are prepared. If a required file is missing, the game reports its expected location.

### Optional languages

English is built into the six base files above. Place optional localized `.pk3` packs in
`ux0:data/alice/base/loc/` while keeping all six base files in `ux0:data/alice/base/`:

- Original packs: `base_f.pk3` (French), `base_g.pk3` (German), `base_s.pk3` (Spanish), `base_d.pk3` (Dutch),
  `base_i.pk3` (Italian), `base_j.pk3` (Japanese). Checksums for verified European packs are in [INSTALL-CHECK.md](INSTALL-CHECK.md).
- Community translation packs: `.pk3` files in `ux0:data/alice/base/loc/` are auto-discovered, including
  Windows-1250 Central European subtitles (Czech, Polish, Hungarian, Slovak, Croatian) and Windows-1251 Russian
  packs (with Cyrillic bitmap font support when shipped inside the pack).

In **Game Options**, set **Language**, select **Apply**, then restart the game. **Auto** uses your Vita's
system language if its pack is installed and otherwise falls back to English. Vita saves can be shared across languages.

## Default controls

| Input | Action |
| --- | --- |
| Left stick | Move. Push partway to walk or all the way to run |
| Right stick | Look |
| R / L | Primary / alternate attack |
| Cross | Jump, climb, swim up, confirm |
| Square | Interact or use |
| Triangle | Retry or skip a scene |
| Circle | Dive, swim down, go back |
| D-pad left / right | Previous / next toy |
| D-pad up / down | Cheshire Cat hint / inventory |
| Select | Chapter chooser |
| Start | Pause menu |

The touch screen also works in menus. Use **PS Vita Controls** to remap buttons. **Game Options** includes
**Always Run**, **Stick Deadzone** and **Frame Limit**. Frame Limit defaults to **30 FPS** in v1.1 for steadier
pacing. To switch to **Off** (Uncapped) or back, select it, choose **Apply**, then restart the game.

## FAQ and troubleshooting

- **Do I need PSVshell or an overclock plugin?**
  No. The port requests 444 MHz CPU and 222 MHz GPU clocks itself when launched.
- **Where are saves stored? Can I import PC saves?**
  Saves are stored in `ux0:data/alice/private/saves/`. PC saves cannot be imported.
- **Black screen or crash on first launch:**
  Check that `ur0:data/libshacccg.suprx` is present (extract it with [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D))
  and wait for initial shader compilation on first launch. Verify your PK3 sizes and hashes against [INSTALL-CHECK.md](INSTALL-CHECK.md).
- **Reporting a bug:**
  Include the chapter or area, whether **Frame Limit (30 FPS)** or a language pack is enabled, and the steps to
  reproduce it. Do not attach copyrighted PC game files.

## Release and source

See the [v1.1 release notes](RELEASE-NOTES-v1.1.md), [v1.0 release notes](RELEASE-NOTES-v1.0.md), and
[known limitations and ongoing work](KNOWN-ISSUES.md).

The [engine source for this build](https://github.com/Anezium/LookingGlass-PSVita/tree/1dfe77f75dd7e21ea85316b6dea54a44a94e3e6d)
is in the Looking Glass Vita fork. The LGPL source and relink bundle and third-party notices accompany the VPK.
See [Credits and licences](CREDITS.md).

## Support

This port is free and open source. If you enjoy it and want to support my Vita ports, you can buy me a coffee on Ko-fi (completely optional):

<p>
  <a href="https://ko-fi.com/anezium" target="_blank">
    <img height="36" style="border:0px;height:36px;" src="https://storage.ko-fi.com/cdn/kofi4.png?v=6" border="0" alt="Buy Me a Coffee at ko-fi.com" />
  </a>
</p>
