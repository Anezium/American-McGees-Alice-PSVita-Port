# American McGee's Alice — PS Vita v1.1

A major gameplay, visual parity, performance, and localization update for the unofficial native PS Vita port of *American McGee's Alice* (2000), built on the open-source Looking Glass engine.

Requires the game files from your own English 2011 PC edition bundled with *Alice: Madness Returns: The Complete Collection* (`Alice1/bin/base/`). Neither the PC game files nor the Sony shader compiler are included. Installing v1.1 over v1.0 (`ALICELG01`, Vita version `01.10`) preserves your existing saves.

## Highlights

- **1:1 PC gameplay and visual fidelity (clean-room verification):** Verified gameplay, physics, combat, enemy AI, boss choreography, lighting, decals, particles, and presentation against the original PC `alice.exe` via clean-room Ghidra analysis. Includes retail actor lighting, world dynamic lights, single-pass detail textures, planar fog, Alice's drop shadow, clipped decals, retail aim reticle and HUD layers, camera earthquakes, surface footsteps, and restored enemy/boss attack and locomotion behavior across the campaign.
- **Live camera portals and mirrors on PS Vita:** In-world camera portals and mirrors are now rendered live on PS Vita from their destination PVS at a Vita-friendly resolution budget.
- **Major heavy-fight performance gains:** Reworked Battle Royale end-fight rendering and scratch reuse, Jabberwock's Lair rendering, and Blunderbuss explosion card and fireball budgets for much smoother combat on PS Vita hardware.
- **Gameplay, controls, and visual bug fixes:** Fixed full diagonal run/walk speed on the PS Vita left analog stick, Mad Hatter's Domain (`hatter1`) lever approach and pull softlocks, door interaction prompt reach, rope grab prompts, floor-seam jump consistency, Magma Man combat poses, late lightmap bindings, unlit model layers, Rage Box art, duplicate shader precedence, and mid-action save/restore stability.
- **30 FPS cap by default (+ Uncapped option):** **Frame Limit** now defaults to **30 FPS** for steadier frame pacing. You can switch to **Off** (Uncapped) in **Game Options**, select **Apply**, and restart.
- **Expanded language pack support:** Added Russian Windows-1251/Cyrillic decoding (including custom Cyrillic bitmap fonts shipped inside a pack), Dutch (`base_d.pk3`) menu support, and automatic discovery of optional `.pk3` packs (including Central European Windows-1250 subtitles) placed in `ux0:data/alice/base/loc/`.

## Install & Upgrade

1. Ensure `ur0:data/libshacccg.suprx` is present on your PS Vita (if missing, extract it with [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D)).
2. Download `AmericanMcGeesAlice.vpk` from the release assets below and install it with VitaShell. If upgrading from v1.0, install directly over the existing bubble.
3. Copy the six required PC `.pk3` files from `Alice1/bin/base/` (`pak0.pk3`, `pak1_large.pk3`, `pak2.pk3`, `pak3.pk3`, `pak4_english.pk3`, `pak5_mod.pk3`) into `ux0:data/alice/base/`. Optional language packs go in `ux0:data/alice/base/loc/`.
4. Follow the full [installation guide](https://github.com/Anezium/American-McGees-Alice-PSVita-Port/blob/main/README.md#install) and [file checksums](https://github.com/Anezium/American-McGees-Alice-PSVita-Port/blob/main/INSTALL-CHECK.md) to verify your copy.

## Downloads & SHA-256 Verification

| File | Contents | SHA-256 |
| --- | --- | --- |
| `AmericanMcGeesAlice.vpk` | Native PS Vita port (`ALICELG01`, version `01.10`) | `68244c4c60ff69a5c54b4bb84cdd922b068272c66c8ad5906ed54eb22680e464` |
| `alice-lgpl-v1.1.tar.gz` | Corresponding LGPL library sources and material to relink the build | `b87848469c62634f1fc99284307494eb1d7e7e83c6e0f31c2c367994bed6181b` |
| `THIRD_PARTY_NOTICES-vita.txt` | Third-party licence and attribution notices | `c66b2a55f3d1060c70bfb7bb30a5eb52f84addf5a5f25950f67b8e92e8b81706` |
| `SHA256SUMS` | Checksums for these three files | `48090c9abed05a20d8c2df47c91d0615201526c04a3a411224841501b0e4b17e` |

[Engine source at the v1.1 release commit (`1dfe77f7`)](https://github.com/Anezium/LookingGlass-PSVita/tree/1dfe77f75dd7e21ea85316b6dea54a44a94e3e6d) · [Known limitations](https://github.com/Anezium/American-McGees-Alice-PSVita-Port/blob/main/KNOWN-ISSUES.md)

*American McGee's Alice* belongs to Electronic Arts. This project is not affiliated with or endorsed by Electronic Arts, Sony, or the Looking Glass project.
