#!/bin/bash
# Cross-compiles Jammr - Pocket Jam Station for aarch64 Linux handhelds and stages a PortMaster-ready package in dist/.
# Usage (from repo root): ./portmaster/build.sh
set -euo pipefail

export COPYFILE_DISABLE=1

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIST="$ROOT/dist"
PORTDIR="$DIST/jammr"
rm -rf "$DIST"
mkdir -p "$PORTDIR/libs"

# Debian bullseye (glibc 2.31) keeps the binary compatible with older handheld firmware.
# Owner package by default. Kiosk idle-reset: KIOSK=1 ./portmaster/build.sh
KIOSK="${KIOSK:-0}"

docker run --rm --platform=linux/arm64 -e JAMMR_KIOSK="$KIOSK" -v "$ROOT":/src -w /src debian:bullseye bash -c '
  set -e
  rm -f /etc/apt/sources.list.d/*
  echo "deb http://archive.debian.org/debian bullseye main" > /etc/apt/sources.list
  echo "deb http://archive.debian.org/debian-security bullseye-security main" >> /etc/apt/sources.list
  apt-get -o Acquire::Check-Valid-Until=false update -qq >/dev/null
  DEBIAN_FRONTEND=noninteractive apt-get install -y -qq gcc libsdl2-dev libsdl2-ttf-dev file >/dev/null
  gcc -std=c99 -O2 -DNDEBUG -DJAMMR_KIOSK="${JAMMR_KIOSK:-0}" -Isrc $(sdl2-config --cflags) src/*.c -o dist/jammr/jammr \
      -lSDL2 -lSDL2_ttf -lm -lpthread -Wl,--disable-new-dtags,-rpath,\$ORIGIN/libs
  strip dist/jammr/jammr
  for lib in libSDL2_ttf-2.0.so.0 libfreetype.so.6 libpng16.so.16 libbrotlidec.so.1 libbrotlicommon.so.1; do
    p=$(ldconfig -p | awk -v l="$lib" "\$1==l && /aarch64|AArch64/ {print \$NF; exit}")
    [ -n "$p" ] || { echo "missing $lib"; exit 1; }
    cp -L "$p" dist/jammr/libs/
  done
  file dist/jammr/jammr
  echo "--- needed libs"; readelf -d dist/jammr/jammr | grep NEEDED
  echo "--- max glibc"; objdump -T dist/jammr/jammr dist/jammr/libs/* | grep -o "GLIBC_[0-9.]*" | sort -uV | tail -1
  echo "--- bundled"; ls dist/jammr/libs
'

cp -R "$ROOT/assets" "$PORTDIR/assets"
cp "$ROOT/portmaster/jammr.gptk" "$PORTDIR/"
cp "$ROOT/portmaster/port.json" "$PORTDIR/"
cp "$ROOT/portmaster/Jammr.sh" "$DIST/"
find "$DIST" \( -name '.DS_Store' -o -name '._*' \) -delete
chmod +x "$DIST/Jammr.sh" "$PORTDIR/jammr"

(cd "$DIST" && rm -f jammr.zip Jammr.zip && COPYFILE_DISABLE=1 zip -r -X -q jammr.zip Jammr.sh jammr -x '*.DS_Store' -x '*/._*' -x '__MACOSX/*')
echo "Staged in $DIST (PortMaster autoinstall package: $DIST/jammr.zip)"
