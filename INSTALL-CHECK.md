# Checking Your Game Files

This port is tested with the **English 2011 PC edition** of *American McGee's Alice* bundled with *Alice: Madness Returns: The Complete Collection* (`Alice1/bin/base/`).

Use the included staging script to copy and SHA-256 verify all required files automatically:

```sh
# Standalone install (copies all 6 PK3s + 28 loose UI/config files + optional loc/*.pk3 packs)
python3 vita/stage_data.py "/path/to/Alice1/bin/base" ./Alice1 --include-loc

# Or if you already have the 6 PK3s in ux0:data/Alice1/base/, stage only the loose UI/config + loc files to merge
python3 vita/stage_data.py "/path/to/Alice1/bin/base" ./Alice1-loose --reuse-packs --include-loc
```

Then copy the resulting `Alice1` folder to `ux0:data/` (so `ux0:data/Alice1/base/pak0.pk3` exists).

---

## Required Base Archives (`ux0:data/Alice1/base/`)

| File | Size (bytes) | SHA-256 |
| --- | ---: | --- |
| `pak0.pk3` | 289,276,327 | `6a63b59cd627902660bd4261461f904bf984e05891eb749d47bcc7fc8cedda62` |
| `pak1_large.pk3` | 157,856,770 | `eac773ca4012842c63738f348d03b2604f6d0798ad26536f7256c659ff7cdfc7` |
| `pak2.pk3` | 102,269,403 | `936d16c2311613c46b3167772b1c22aac693f96814cd70e3224a110884613864` |
| `pak3.pk3` | 93,026,431 | `a779bf348edcfb1d8711d1aad08537b30cf5794e6f8149168f4ca7a415aab8e4` |
| `pak4_english.pk3` | 49,731 | `ca30b395f770c0b5676d42b0ab81582f17976b526ed44c137512014a88672121` |
| `pak5_mod.pk3` | 18,133,775 | `cc36d55ed798fe9ff793c2cfb19551de0611acfa1f70cbf56b41caa068d22340` |

Total: **660,612,437 bytes**. `pak0_low.pk3` does **not** replace `pak0.pk3`.

---

## Required Loose UI & Config Files (`ux0:data/Alice1/base/`)

Copy these 28 loose files from `Alice1/bin/base/` (automatically handled by `vita/stage_data.py`):

- **Configs & scripts (3):** `bind_pc.scr`, `controls_pc_int.urc`, `default_pc.cfg`
- **Menu artwork (16):** `border1_left.tga`, `controls_pc.tga`, `highlight.tga`, `loadbg.tga`, `notification_dialog.tga`, `quitbg.tga`, `title_bg.tga`, and `Zone0.tga` through `Zone8.tga`
- **English interface (`INT/`, 9):** `INT/audio_video.tga`, `INT/controls2.urc`, `INT/credits2.urc`, `INT/legalplate.tga`, `INT/loadsave2.urc`, `INT/main2.urc`, `INT/newgame2.urc`, `INT/quit2.urc`, `INT/title.urc`

*(PlayStation Vita button icons, the custom PS Vita Controls screen, and the updated localized `INT`/`FRA`/`DEU`/`ESN` Options menus are bundled inside `app0:base/pak9_vita_ui.pk3` in the VPK and take priority automatically over the staged PC `.urc` files.)*

---

## Optional Language, Dub & Fansub Packs (`ux0:data/Alice1/base/loc/`)

Place any valid official or community `.pk3` pack in `ux0:data/Alice1/base/loc/` — the game discovers them automatically at startup and lists them under **Options → Game → Language**:

- **Official 2000/2011 packs:** `base_f.pk3` (French dub + FRA UI), `base_g.pk3` (German dub + DEU UI), `base_s.pk3` (Spanish dub + ESN UI), `base_d.pk3` (Dutch), `base_i.pk3` (Italian), `base_j.pk3` (Japanese full dub, menus, `j00font`–`j16font` & subtitles).
- **Russian & Community packs / fansubs:** `base_ru.pk3` (SoftClub Cheshire28 full Russian dub, menus, Cyrillic font & CP1251 subtitles), `pak5_russian.pk3` (Windows-1251 / UTF-8 Cyrillic subtitles + custom `gfx/fonts/` or `gfx/2d/fonts/` font loading), `pak5_polish.pk3`, Czech, Hungarian, Slovak, Croatian, Slovenian, Romanian (Windows-1250), Portuguese, Italian, Dutch, Turkish, Ukrainian, or any custom `.pk3` pack.
- **Optional localized title artwork (`FRA/`, `DEU/`, `ESN/`):** `legalplate.tga` and `audio_video.tga` are also copied automatically when using `--include-loc` (and fall back cleanly to `INT/` if omitted).

---

## Verifying Checksums

- **Linux / WSL:** `sha256sum *.pk3`
- **macOS:** `shasum -a 256 *.pk3`
- **Windows PowerShell:** `Get-FileHash *.pk3`
