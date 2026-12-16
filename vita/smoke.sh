#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${VITA3K:?Set VITA3K to the Vita3K executable or extracted AppRun}"
out=$(realpath "${BUILD:-build}")
package=${1:-probe}
case "$package" in
    probe) title=AVPROBE01 ;;
    engine) title=ALDCP0001 ;;
    gxm) title=ALICE1001 ;;
    *) exit 2 ;;
esac
test -s "$out/$package.vpk"
run=$(mktemp -d "$out/$package.XXXXXX")
echo "Isolated run: $run"
app="$run/fs/ux0/app/$title"
mkdir -p "$app"
python3 -m zipfile -e "$out/$package.vpk" "$app"
if [[ $package != probe ]]; then
    : "${ALICE_BASE:?Path to your PC base directory}"
    test -s "$ALICE_BASE/pak0.pk3"
    data="$run/fs/ux0/data/Alice1"
    mkdir -p "$data/base/INT"
    if [[ $package == engine ]]; then
        : "${SHACCCG:?Path to your libshacccg.suprx}"
        test -s "$SHACCCG"
        mkdir -p "$run/fs/ur0/data/external"
        cp "$SHACCCG" "$run/fs/ur0/data/libshacccg.suprx"
        cp "$SHACCCG" "$run/fs/ur0/data/external/libshacccg.suprx"
    fi
    # Only link to private copies, never to the original installation.
    archive_path="$data/base"
    cache="$out/archives-$(printf %s "$ALICE_BASE" | sha256sum | cut -c1-16)"
    mkdir -p "$cache"
    for archive in "$ALICE_BASE"/pak[0-5]*.pk3; do
        cached="$cache/$(basename "$archive")"
        if ! test -f "$cached" || [[ $archive -nt $cached ]] ||
           [[ $(stat -c %s "$archive") != $(stat -c %s "$cached") ]]; then
            cp -p "$archive" "$cached.tmp"
            mv "$cached.tmp" "$cached"
        fi
        ln "$cached" "$archive_path/" || cp "$cached" "$archive_path/"
    done
    cp "$ALICE_BASE"/{default_pc.cfg,bind_pc.scr,controls_pc_int.urc,*.tga} "$data/base/"
    cp -r "$ALICE_BASE/INT/." "$data/base/INT/"
    if [[ -n ${ALICE_LOC_DIR:-} && -d $ALICE_LOC_DIR ]]; then
        mkdir -p "$data/base/loc"
        for lpk in "$ALICE_LOC_DIR"/*.pk3; do
            test -f "$lpk" && cp "$lpk" "$data/base/loc/"
        done
    fi
    if [[ -n ${VITA_LANG:-} ]]; then
        printf 'seta vita_lang "%s"\n' "$VITA_LANG" > "$data/base/autoexec.cfg"
    fi
    [[ ${BOOT_MAP:-} =~ ^[a-z0-9_]{0,48}$ ]] || { echo 'Invalid map name'; exit 2; }
    if [[ -n ${BOOT_TRIAL:-} ]]; then
        [[ $package == gxm && -z ${BOOT_MAP:-} && $BOOT_TRIAL =~ ^(campaign(-reload)?|save-hatter1|route-[a-z0-9_]+(,[a-z0-9_]+)*|trace-(walk-)?[a-z0-9_]+|tour-(60-)?(trace-)?(walk-|fight-)?[a-z0-9_]+(,(60-)?(trace-)?(walk-|fight-)?[a-z0-9_]+)*)$ ]] ||
            { echo 'Invalid qualification scenario'; exit 2; }
        cp "$out/hardware/eboot.bin" "$app/eboot.bin"
        printf '%s' "$BOOT_TRIAL" > "$data/bench-map"
    else
        printf '%s' "${BOOT_MAP:-}" > "$app/boot-test"
    fi
fi
export HOME="$run/home" XDG_CONFIG_HOME="$run/config" XDG_DATA_HOME="$run/data"
export XDG_CACHE_HOME="$run/cache" XDG_STATE_HOME="$run/state"
export SDL_AUDIODRIVER=dummy QT_QPA_PLATFORM=xcb
mkdir -p "$HOME" "$XDG_CONFIG_HOME/Vita3K"
cfg="$XDG_CONFIG_HOME/Vita3K/config.yml"
cat > "$cfg" <<EOF
initial-setup: false
pref-path: $run/fs/
backend-renderer: Vulkan
disable-surface-sync: false
memory-mapping: disabled
audio-backend: SDL
audio-volume: 0
show-welcome: false
show-live-area-screen: false
discord-rich-presence: false
check-for-updates-mode: 0
log-level: 2
EOF
command=("$VITA3K" -f -c "$cfg" --frontend sdl -r "$title")
if [[ -n ${BOOT_MAP:-}${BOOT_TRIAL:-} && $package != probe ]]; then
    command=(python3 "$PWD/display_test.py" "$data/engine.log" "${command[@]}")
fi
cd "$run"
rc=0
timeout -k 3s "${BOOT_TIMEOUT:-40}s" xvfb-run -a -s '-screen 0 960x544x24' "${command[@]}" \
    > console.log 2>&1 || rc=$?
if [[ $package != probe ]]; then
    log="$data/engine.log"
    if test -f "$log"; then tail -15 "$log" | cut -c1-160; fi
    expected=0
    if [[ -n ${BOOT_MAP:-}${BOOT_TRIAL:-} ]]; then
        expected=$(grep -c '^VITA: active snapshot ' "$log" || true)
        if [[ ${BOOT_TRIAL:-} == trace-* || ${BOOT_TRIAL:-} == tour-* ]]; then
            # Timed runs only print one snapshot before buffering I/O.
            if (( expected < 1 )); then rc=1; fi
        elif [[ -n ${BOOT_TRIAL:-} ]]; then
            if (( expected < 4 )); then rc=1; fi
        elif (( expected < 30 )); then rc=1; fi
        grep '^Xvfb:' console.log | tail -4 || true
        if ! grep -Fq 'PASS: varied host frames' console.log; then rc=1; fi
        if [[ $package == gxm ]]; then
            if ! awk '/^VITA: active snapshot / {live=1}
                live && /^GXM: present=[0-9]+ indexed3d=[1-9][0-9]* triangles=[1-9]/ {n++; last=$0}
                END {print last; exit n < 2}' "$log"; then
                echo 'Missing live GXM submissions'
                rc=1
            fi
        fi
    fi
    if [[ $package == gxm ]] && ! grep -Fq 'VITA: native GXM ready' "$log"; then rc=1; fi
    if [[ ${BOOT_TRIAL:-} == tour-* ]]; then
        IFS=, read -ra stops <<< "${BOOT_TRIAL#tour-}"
        if [[ $(grep -c '^SEGMENT: ' "$log") != ${#stops[@]} ||
              $(grep -Ec '^VITA: [0-9]+ frames complete, [1-9][0-9]* presents, [1-9][0-9]{2,} snapshots' "$log") != ${#stops[@]} ]]; then rc=1; fi
        grep '^SEGMENT: ' "$log" || true
    elif [[ ${BOOT_TRIAL:-} == trace-* ]]; then
        grep -Eq '^DETAIL: .* n=[1-9]' "$log" && grep -Fq 'VITA EXIT' "$log" || rc=1
        grep -Eq '^VITA: [0-9]+ frames complete, [1-9][0-9]* presents, [1-9][0-9]{2,} snapshots' "$log" || rc=1
    elif [[ ${BOOT_TRIAL:-} == campaign* ]]; then
        stops=39
        if [[ $BOOT_TRIAL == campaign-reload ]]; then
            stops=77
            [[ $(grep -c '^TRIAL: reload=' "$log") == 38 &&
               $(grep -c '^Loading game\.\.\.' "$log") == 38 ]] || rc=1
            grep -Fxq 'TRIAL: reload PASS slots=38' "$log" || rc=1
        fi
        [[ $(grep -c '^TRIAL: visit=' "$log") == 39 &&
           $(grep -c '^TRIAL: level=' "$log") == "$stops" ]] || rc=1
        grep -Fxq 'TRIAL: campaign PASS levels=39' "$log" && grep -Fq 'VITA EXIT' "$log" || rc=1
        grep '^TRIAL:' "$log" || true
    elif [[ -n ${BOOT_TRIAL:-} ]]; then
        grep -Eq '^TRIAL: (save-load|route) PASS ' "$log" && grep -Fq 'VITA EXIT' "$log" || rc=1
        grep '^TRIAL:' "$log" || true
    elif ! grep -Eq "VITA: [0-9]+ frames complete, [1-9][0-9]* presents, $expected snapshots" "$log"; then
        rc=1
    fi
    if (( rc )) || ! grep -Fq 'Common Initialization Complete' "$log" ||
       grep -Eq 'VITA FATAL|^ERROR:' "$log" ||
       grep -Fq '[invalid_access]' console.log ||
       ! grep -Fq 'The app exited with code 0' console.log; then
        tail -10 console.log | cut -c1-190
        exit 1
    fi
    if [[ -n ${BOOT_TRIAL:-} ]]; then
        echo "PASS: $package trial $BOOT_TRIAL"
    else
        echo "PASS: $package init and display submissions, $expected active snapshots"
    fi
    exit 0
fi
if (( rc )); then tail -12 console.log; exit "$rc"; fi
marker="$run/fs/ux0/data/avprobe01.txt"
if ! grep -Fxq 'PASS: clock, files, math, PCM, game and client exports (two cycles)' "$marker" ||
   ! grep -Fq 'The app exited with code 0' console.log; then
    if test -f "$marker"; then cat "$marker"; fi
    tail -12 console.log
    exit 1
fi
cat "$marker"
