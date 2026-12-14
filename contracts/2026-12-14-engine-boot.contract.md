---
task: engine-boot
date: 2026-12-14
status: active
scope_globs: ["vita/**", "src/qcommon/**", "src/renderer/**", "src/common/**", "contracts/**"]
forbidden_globs: ["paks/**", "screenshots/**", "src/win32/**", "vs*/**"]
test_commands:
  - "make -C vita -j6 check game"
  - "bash vita/smoke.sh"
  - "bash vita/boot.sh"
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
