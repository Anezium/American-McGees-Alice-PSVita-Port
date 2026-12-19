Italian Subtitles Pack (pak5_italiano.pk3)
==========================================

Authors: Doppiapunta & Micartu (I Figli di Gaucci Productions)
Archive: OldGamesItalia
Source:  https://www.oldgamesitalia.net/traduzioni/american-mcgees-alice
Version: 1.1 (American_McGees_Alice_1.1_ITA.rar)

Contents bundled in this port:
- Only the 43 Italian subtitle text files (dialog/*.tlk, covering all 846
  dialogue cues in American McGee's Alice).
- The original PC 2000 default.cfg (keyboard bindings) and Windows path
  wrapper from the 2003 archive are intentionally omitted for PS Vita
  compatibility.
- No binary game assets, textures, audio, or copyrighted Electronic Arts
  files are included.

On PS Vita, pack_vita_ui.py packages these 43 text files deterministically
into vita_bundled/pak5_italiano.pk3 inside app0:base/pak9_vita_ui.pk3.
At startup, if no Italian language pack is already present in
ux0:data/Alice1/base/loc/, the engine installs pak5_italiano.pk3 there
automatically so both new installs and in-place VPK updates receive Italian
subtitles without re-downloading game data.
