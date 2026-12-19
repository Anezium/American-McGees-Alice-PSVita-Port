# Native Alice updates on PS Vita

The public GXM build checks once at startup. Disable **Options → Game →
Check for Updates** to skip future checks. The archived preference is
`vita_update_check` (default 1). The check sends no save data or credentials.
Offline or unavailable services produce no dialog. A newer release waits for
Title or Main Menu. No or Cancel dismisses it for this session. Yes starts
a download and installation. Keep the game open and the Vita charged.

## Publishing a compatible build

1. Set `ALICE_VITA_APP_VER` in [gxm.mk](gxm.mk). This sets both the code and
   the SFO. Use two digits on each side of the dot. Minor and patch each
   occupy one digit, following MikuPan v1.1.1-beta. For example, `02.00`
   is `v2.0`, `02.01` is `v2.0.1` or `v2.01`, and `02.10` is `v2.1`.
   An optional leading v and trailing -beta are accepted. A stable release
   with the same number as a beta does not trigger a second install.
2. Run `make -C vita -j8 host-check host-renderer-check check gxm` and
   `python3 vita/stage_data_test.py`. The first GXM build downloads two
   SHA-256-pinned VitaSDK packages into the build directory. The private
   curl, Mbed TLS and zlib link keeps the engine inflater separate.
   Host installer tests use system zlib and synthetic ZIPs, entirely offline.
3. Publish a GitHub release or prerelease on
   [Anezium/American-McGees-Alice-PSVita-Port](https://github.com/Anezium/American-McGees-Alice-PSVita-Port/releases).
   Attach the unmodified `AmericanMcGeesAlice.vpk` with that exact spelling.
   Give the first few lines of release notes a short player-facing summary.
   The client queries [the latest ten releases](https://api.github.com/repos/Anezium/American-McGees-Alice-PSVita-Port/releases?per_page=10)
   and selects the highest newer compatible non-draft. The asset must have
   its canonical GitHub download URL and an exact size up to 32 MiB.
   GitHub's `digest` must be `sha256:` followed by 64 hex digits. If absent
   or null, attach `SHA256SUMS.txt` (up to 16 KiB) generated with
   `sha256sum AmericanMcGeesAlice.vpk > SHA256SUMS.txt`. A malformed
   digest or mismatching download always fails. The digest relies on GitHub
   and repository access control. It provides no independent signature.

## Package and transport

Keep the existing eight regular files. Build with vita-pack-vpk and the UI
packer. Use stored or deflated entries, at most 64 MiB total, without extra
fields, directory entries, comments, descriptors or ZIP64. The reader checks
local and central records, limits, names, file types and CRCs. The same
profile applies inside the UI archive, with up to 128 entries.

* `COPYING.txt`
* `sce_sys/icon0.png` (128 × 128)
* `sce_sys/livearea/contents/bg.png` (840 × 500)
* `sce_sys/livearea/contents/startup.png` (350 × 166)
* `sce_sys/livearea/contents/template.xml` referencing both images and psla:eboot
* `base/pak9_vita_ui.pk3` containing the four localized controls menus, Vita shader, and bundled Italian subtitles (`vita_bundled/pak5_italiano.pk3`, auto-extracted to `ux0:data/Alice1/base/loc/pak5_italiano.pk3` at runtime when absent)
* `sce_sys/param.sfo` with TITLE_ID ALICE1001, ATTRIBUTE2 12 and matching APP_VER
* `eboot.bin` with SELF magic and different content from the running version

As in [MikuPan](https://github.com/Anezium/MikuPan-PSVita/blob/v1.1.1-beta/docs/VITA-UPDATER.md),
the public SELF needs unsafe homebrew permissions. Only enable those for
trusted builds. curl uses TLS 1.2 or newer and verifies the peer and host
against the bundled [Mozilla roots](updater/roots.h). This avoids a dependency
on firmware SceHttp/SceSsl verification behavior. Refresh the roots from
[Mozilla's CA extract](https://curl.se/docs/caextract.html) when chains change.
Only HTTPS on api.github.com, github.com, objects.githubusercontent.com,
release-assets.githubusercontent.com and github-releases.githubusercontent.com
is allowed. Every redirect is checked before use. The worker releases curl,
TLS resources, owned NetCtl/Net services, the module and its pool after each
operation. Device tests and map smoke runs skip the check.

## Installation and recovery

Allow at least 64 MiB free on ux0: and enough for both the VPK and extracted
files. The updater refuses pre-existing scratch directories. It hashes the
whole download before unpacking into `ux0:data/Alice1/updater_tmp/`, then
validates each staged file. Only the eight paths above under
`ux0:app/ALICE1001/` are replaced. No data packs, configuration, saves,
private files or bubble credentials are included.

The installer unmounts app0: after validation and moves each original to
`ux0:data/Alice1/updater_bak/` before placing its replacement. Numbered
files 0 through 7 follow the list above. The SFO and executable move last.
A device flush and SHA-256 readback of all installed files precede backup
removal and restart. Reopen from LiveArea if automatic restart fails.

Each same-volume rename is atomic. The eight-file transaction can be
interrupted by a power loss. A failed swap, flush or readback triggers
reverse-order restoration. If storage fails again during rollback, keep both
scratch directories and reinstall a trusted VPK over the existing bubble
with VitaShell. Verify the installation before moving any recovery files
aside. An older build without this updater also needs a manual VPK install.
