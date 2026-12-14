#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export BOOT_TIMEOUT=${BOOT_TIMEOUT:-90}
exec bash smoke.sh engine
