---
task: engine-boot
date: 2026-12-14
status: verified
scope_globs: ["vita/**", "src/qcommon/**", "src/renderer/**", "src/common/**", "contracts/**"]
forbidden_globs: ["paks/**", "screenshots/**", "src/win32/**", "vs*/**"]
test_commands:
  - "make -C vita -j6 check game"
  - "bash vita/smoke.sh"
  - "bash vita/boot.sh"
  - "for map in gvillage hatter1 hatter2 wchess1 jlair2; do BOOT_MAP=$map BOOT_TIMEOUT=150 bash vita/boot.sh || exit 1; done"
  - "git diff --check a318fbb"
---

# Goal
Link the engine and both static modules into a runnable Vita application.
Call Com_Init and Com_Frame in a private Vita3K profile. Record the last
verified startup stage and the first remaining error, if any.

# Constraints
No physical console, shared profile, existing saves, writes to the source
data, or retail files in git/VPK. Use only the supplied local installation
for runtime checks. Keep the Rust project and the module probe intact.
Do not report a boot or a frame as successful without guest evidence.

# Plan and acceptance
Add Vita OS, control and audio adapters; connect the existing GL command
interface for boot using VitaSDK. Native GXM optimization follows correctness.
Verify the final ELF has no unresolved engine imports, boot with a fresh
emulated filesystem, and inspect the guest log for completed init and frames.
The initial engine link had 238 imports, including ordinary SDK and C symbols.
Escalate if further testing would require shared hardware or unavailable data.

# Verification
Using the environment in `vita/README.md`, the module probe, engine boot and
five isolated map starts passed. The final ELF has no strong undefined symbols.
The app package contains only `eboot.bin`, `sce_sys/param.sfo` and `COPYING.txt`.
VPK SHA-256: `5da70f2cad41d1a26400f454472b08eb4244c4479e7eee9d8a60646ccd629072`.

| Map | Spawned entities | Advancing snapshots | Presents after first snapshot | Local run under vita/build |
|---|---:|---:|---:|---|
| gvillage | 362 | 96 | 141 | engine.sLfO2Q |
| hatter1 | 979 | 90 | 132 | engine.ybvlOC |
| hatter2 | 330 | 91 | 130 | engine.bWqzVK |
| wchess1 | 1374 | 93 | 136 | engine.WgLRe6 |
| jlair2 | 81 | 93 | 135 | engine.queul3 |

Each map reached five seconds of simulated time after the first active
snapshot. The standard startup path passed 12 frame calls (`engine.WpqxiP`).
These are boot checks, not a traversal of the old benchmark paths, a gameplay
playthrough, a visual parity comparison or timing results on hardware.
