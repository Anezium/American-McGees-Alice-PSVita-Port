# Credits and licences

## Port attribution

**Anezium** built the [original PS Vita port](https://github.com/Anezium/LookingGlass-PSVita)
on [Looking Glass](https://github.com/looking-glass-project/LookingGlass) by **skulitom** and contributors.
It includes work from [periodicalpanda's PS5 port](https://github.com/periodicalpanda/LookingGlass-PS5).
See [NOTICE](NOTICE) for the full attribution.

The v1.0 and v1.1 engine sources retain their MIT terms. For later builds,
consult [the engine licensing terms](https://github.com/Anezium/LookingGlass-PSVita/blob/vita/LEGAL.md#playstation-vita-port)
and the notices supplied with the build. New Vita contributions by Anezium
under Apache 2.0 carry the applicable NOTICE attributions.

## Engine

This port is built on [Looking Glass](https://github.com/looking-glass-project/LookingGlass) by the Looking Glass
contributors. Its licence files are `LICENSE-MIT` and `LEGAL.md` in that repository. The MIT grant covers the
engine code and documentation its contributors wrote; it does not cover the original game content.
The Vita port lives in the fork [Anezium/LookingGlass-PSVita](https://github.com/Anezium/LookingGlass-PSVita).

## Vita libraries and tools

- vitaGL by Rinnegatamante.
- VitaSDK and its contributors.
- The Vita backends for miniquad and cpal in the forks [Anezium/miniquad](https://github.com/Anezium/miniquad)
  and [Anezium/cpal](https://github.com/Anezium/cpal).
- The newlib Vita port by its contributors, and RedBlackTree by Dynmi.

The full list of statically linked libraries, with their licences, is in `THIRD_PARTY_NOTICES-vita.txt`. It is
attached to every release and included in the VPK. Some LGPL libraries are linked statically. The LGPL relink
bundle attached to each release holds their sources and the object files needed to relink the game.
For the written source and relink offer, see `SOURCE-OFFER.txt` inside the VPK or contact the maintainer
through the [engine fork issue tracker](https://github.com/Anezium/LookingGlass-PSVita/issues).

## Game

American McGee's Alice and its original content belong to Electronic Arts and their respective rights holders.
The LiveArea background, bubble icon and start card in the VPK use official American McGee's Alice artwork
(promotional art and the European PC box art); that artwork belongs to Electronic Arts. No game data (the `.pk3`
archives, maps, models, sounds) and no Sony shader compiler are included. This port is not endorsed by Electronic
Arts, Sony or the Looking Glass project.
