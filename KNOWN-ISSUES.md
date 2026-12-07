# Known limitations and ongoing work — v1.1

## What to expect in v1.1

- **Performance varies by scene.** Heavy encounters (Battle Royale, Jabberwock's Lair, and Blunderbuss blasts) are substantially smoother in v1.1, and Frame Limit now defaults to **30 FPS** for steadier pacing. Very busy scenes can still dip below 30 FPS; you can switch Frame Limit to **Off** (Uncapped) in **Game Options**, select **Apply**, and restart if you prefer uncapped frames.
- **Loading and shader preparation.** First visits to a chapter can take longer while shaders are prepared and cached. Some chapter loads still take several seconds, and boss checkpoints can cause a brief pause.
- **Vita rendering budgets.** To keep memory and GPU budgets within PS Vita hardware limits, the 3D world uses per-map internal render scaling, camera portals and mirrors render at low resolution (one recursion level), and dense particle bursts such as the Blunderbuss explosion are budgeted for the Vita GPU. Water highlights animate, while planar water reflections remain omitted.
- **Game data and saves.** The English 2011 PC data set (`Alice1/bin/base/`) is the tested base. Other PC editions and PlayStation TV have not been verified. Original PC saves cannot be imported. Back up `ux0:data/alice/private/saves/` before updating or switching builds.
- **Languages.** Optional `.pk3` language packs placed in `ux0:data/alice/base/loc/` are auto-discovered (including European packs such as French, German, Spanish, Dutch, Italian, and Japanese, Central European Windows-1250 packs, and Russian Windows-1251/Cyrillic packs). Changing language in **Game Options** requires selecting **Apply** and restarting. See the [installation guide](README.md#optional-languages).

## Reporting an issue

If you report an issue, include the chapter or room, what you did just before it, your game language, whether the 30 FPS cap was on, and your Vita model if known. A short clip helps more than an FPS number on its own. Please do not attach copyrighted game files.
