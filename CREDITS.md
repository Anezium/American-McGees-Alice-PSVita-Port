# Credits and Licences

## Upstream Source Reconstruction

This PlayStation Vita port is built directly on **[Wemino/Alice1-decomp](https://github.com/Wemino/Alice1-decomp)**, the C/C++ source code reconstruction of the 2011 Windows release of *American McGee's Alice* (incorporating fixes from [VorpalFix](https://github.com/Wemino/VorpalFix)).

The reconstructed source code is licensed under the **GNU General Public License v2.0** (`COPYING.txt`), following the upstream Quake III Arena engine licence:

- **[Quake III Arena](https://github.com/id-Software/Quake-III-Arena)** by **id Software** (GNU GPL v2).
- **Heavy Metal: FAKK2 SDK** by **Ritual Entertainment** (ÜberTools engine extensions).
- **American McGee's Alice** by **Rogue Entertainment**, **American McGee**, and **Electronic Arts**.

See [README.upstream.md](README.upstream.md) for the complete list of upstream reconstruction credits and PC engine fixes by Wemino.

## PlayStation Vita Native GXM Port

- **Anezium** — PlayStation Vita port, native SCE GXM renderer, 3-core SMP render/audio/helper pipeline, hardware GXM fragment gamma (`r_gamma`), campaign-wide RAM-budgeted audio preloader, multi-language/dub/fansub engine, localized PlayStation Vita UI/controls (`pak9_vita_ui.pk3`), and LiveArea packaging (`ALICE1001`).

## Previous Looking Glass PS Vita Port

Before migrating to `Wemino/Alice1-decomp`, this repository hosted documentation and releases for our earlier Rust PS Vita port built on [Looking Glass](https://github.com/looking-glass-project/LookingGlass):

- **skulitom** and the **Looking Glass** contributors ([looking-glass-project/LookingGlass](https://github.com/looking-glass-project/LookingGlass)).
- **periodicalpanda (Panda)** for the PS5 port work used in the Vita fork ([periodicalpanda/LookingGlass-PS5](https://github.com/periodicalpanda/LookingGlass-PS5)).
- **Anezium** for the Rust PS Vita fork ([Anezium/LookingGlass-PSVita](https://github.com/Anezium/LookingGlass-PSVita)).

The previous v1.0 / v1.1 Looking Glass documentation and commit history remain preserved on the `legacy/looking-glass-docs` branch.

## Community Translations

- **Italian Subtitles (`pak5_italiano.pk3`):** Created by **Doppiapunta & Micartu** (**I Figli di Gaucci Productions**), archived on **[OldGamesItalia](https://www.oldgamesitalia.net/traduzioni/american-mcgees-alice)** (v1.1). Only the 43 plain-text `dialog/*.tlk` subtitle files (all 846 dialogue cues) are bundled inside `pak9_vita_ui.pk3` (`vita_bundled/pak5_italiano.pk3`) and auto-installed into `ux0:data/Alice1/base/loc/pak5_italiano.pk3` on startup when no valid Italian pack is already present; the original PC 2000 `default.cfg` and binary game assets are excluded.

## Vita Libraries and Tools

- **[VitaSDK](https://vitasdk.org/)** and its contributors (ARM toolchain, SCE stubs, newlib Vita port).
- **[minimp3](vita/third_party/minimp3)** by **lieff** (CC0 1.0 Public Domain — bundled with its licence in `vita/third_party/minimp3/`).
- No `vitaGL`, `vitaShaRK`, or Sony runtime shader compiler (`libshacccg.suprx`) is linked into or distributed with the native GXM VPK (`AmericanMcGeesAlice.vpk`).

## Game Content & Artwork

*American McGee's Alice* and its original assets belong to **Electronic Arts** and their respective rights holders. The LiveArea background (`bg.png`), bubble icon (`icon0.png`), and title logo (`startup.png`) use official 2000 *American McGee's Alice* promotional and European PC box artwork belonging to Electronic Arts.

No copyrighted PC game archives (`.pk3` files, maps, models, sounds, or movies) and no Sony proprietary libraries are included in this repository or in any VPK release. This unofficial fan port is not affiliated with or endorsed by Electronic Arts, Sony Interactive Entertainment, or the Looking Glass project.
