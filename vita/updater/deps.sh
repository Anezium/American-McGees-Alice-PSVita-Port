#!/usr/bin/env bash
# Private hard-float curl + Mbed TLS pair used by MikuPan v1.1.1-beta.
set -euo pipefail
mkdir -p "$1"
cd "$1"
snapshot=https://github.com/vitasdk/vitasdk-autobuild/releases/download/packages-2026.08-snapshot-20261213.87.1
fetch() {
    local pkg=$1 sum=$2
    if [[ ! -s $pkg ]]; then
        curl -fsSL --retry 2 --proto '=https' --proto-redir '=https' "$snapshot/$pkg" -o "$pkg.part"
        printf '%s  %s\n' "$sum" "$pkg.part" | sha256sum -c -
        mv "$pkg.part" "$pkg"
    fi
    printf '%s  %s\n' "$sum" "$pkg" | sha256sum -c -
    tar -xf "$pkg" arm-vita-eabi
}
fetch curl-mbedtls-8.23.0-1-vita.pkg.tar.xz dd425ab7dfdf57f3d791726ac2f571a3a5b6b43256c1a027051079c08c63b409
fetch mbedtls-3.6.5-1-vita.pkg.tar.xz f0340ba0eae36b2e8358ec033245e85ad442395fcffe3cf19dcc1a9551cfcf07
touch ready
