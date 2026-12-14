#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${VITA3K:?Set VITA3K to the Vita3K executable or extracted AppRun}"
out=$(realpath "${BUILD:-build}")
test -s "$out/probe.vpk"
run=$(mktemp -d "$out/smoke.XXXXXX")
echo "Isolated run: $run"
export HOME="$run/home" XDG_CONFIG_HOME="$run/config" XDG_DATA_HOME="$run/data"
export XDG_CACHE_HOME="$run/cache" XDG_STATE_HOME="$run/state"
export SDL_AUDIODRIVER=dummy QT_QPA_PLATFORM=xcb
app="$run/fs/ux0/app/AVPROBE01"
mkdir -p "$app" "$HOME" "$XDG_CONFIG_HOME/Vita3K"
python3 -m zipfile -e "$out/probe.vpk" "$app"
cfg="$XDG_CONFIG_HOME/Vita3K/config.yml"
cat > "$cfg" <<EOF
initial-setup: false
pref-path: $run/fs/
backend-renderer: Vulkan
audio-backend: SDL
audio-volume: 0
show-welcome: false
show-live-area-screen: false
discord-rich-presence: false
check-for-updates-mode: 0
log-level: 2
EOF
cd "$run"
timeout -k 3s 40s xvfb-run -a "$VITA3K" -f -c "$cfg" --frontend sdl -r AVPROBE01 \
    > console.log 2>&1 || { rc=$?; tail -12 console.log; exit "$rc"; }
marker="$run/fs/ux0/data/avprobe01.txt"
if ! grep -Fxq 'PASS: clock, files, math, PCM, game and client exports (two cycles)' "$marker" ||
   ! grep -Fq 'The app exited with code 0' console.log; then
    if test -f "$marker"; then cat "$marker"; fi
    tail -12 console.log
    exit 1
fi
cat "$marker"
