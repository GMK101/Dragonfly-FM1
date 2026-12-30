#!/bin/sh
# Local development only. This script never connects to an instrument.
set -eu
cd "$(dirname "$0")"
mode=${1:-preview}
case "$mode" in
  check|preview|firmware) ;;
  *) echo 'Usage: sh mac-build.sh [check|preview|firmware]' >&2; exit 2 ;;
esac
platform=$(uname -s)-$(uname -m)
echo "Platform $platform"
case "$platform" in
  Darwin-arm64|Linux-x86_64) ;;
  Darwin-x86_64)
    if [ "$(sysctl -n sysctl.proc_translated 2>/dev/null || echo 0)" = 1 ]; then
      echo 'Open a native Apple silicon terminal and try again.' >&2
    else
      echo 'This pin has no Intel Mac setup tools. Use Linux x86-64 for the build.' >&2
    fi
    exit 1 ;;
  *) echo 'This build path supports Apple silicon macOS or Linux x86-64.' >&2; exit 1 ;;
esac
if [ "$platform" = Darwin-arm64 ] && ! xcode-select -p >/dev/null 2>&1; then
  echo 'Install Apple Command Line Tools with xcode-select --install first.' >&2; exit 1
fi
for tool in git cc curl tar awk; do
  command -v "$tool" >/dev/null || { echo "Missing $tool" >&2; exit 1; }
done
runtime=''
if [ "$platform" = Darwin-arm64 ]; then
  for candidate in docker podman; do
    if command -v "$candidate" >/dev/null && "$candidate" info >/dev/null 2>&1; then
      runtime=$candidate
      break
    fi
  done
  if [ -n "$runtime" ]; then
    echo "Available container runtime: $runtime"
  else
    echo 'The preview can run now. The device build needs Docker Desktop or a running Podman machine.'
    if [ "$mode" = firmware ]; then exit 1; fi
  fi
fi
if [ "$mode" = check ]; then echo 'Local checks finished. No downloads made.'; exit 0; fi
pin=7bc43d485ee4bc3e2735f05beab88d5e897e4940
base=.build/fm1-base
mkdir -p .build
if [ ! -d "$base" ]; then
  git clone --no-checkout https://github.com/tidelands/fm1-base.git "$base"
  git -C "$base" checkout --detach "$pin"
fi
if [ "$(git -C "$base" rev-parse HEAD)" != "$pin" ]; then
  echo "Expected fm1-base at $pin. Use a fresh project directory." >&2; exit 1
fi
git -C "$base" submodule update --init --recursive
sh "$base/tools/setup_toolchain.sh" --only uv,python,node,zig,fm1-reader
python="$base/.venv/bin/python"
node="$base/.toolchain/node/bin/node"
"$python" tools/build.py
cc -std=c11 -O2 tests/check.c -o .build/check
cc -std=c11 -O2 -DPLAT_HOST -I"$base/include" tests/panel.c -o .build/panel
.build/check
.build/panel
cc -std=c11 -O2 tests/factory.c -o .build/factory
.build/factory
mkdir -p .build/lcd
"$python" "$base/tools/gen_font.py" .build/lcd/felucca_font.h
cc -std=c11 -O2 -DPLAT_HOST -I"$base/include" -I"$base/device" -I.build/lcd tests/lcd.c -o .build/lcd/render
(cd .build/lcd && ./render)
"$node" tests/parity.js .build/check
"$node" tests/playback.js
"$python" "$base/tools/build.py" src --host
"$python" "$base/tools/build.py" src --web
echo 'FM-1 emulator built. Serve it from this folder with the command below.'
echo "$python -m http.server 8080 --bind 127.0.0.1 --directory src/build/emu"
if [ "$mode" = firmware ]; then
  sh "$base/tools/setup_toolchain.sh" --only jieli,ac79-sdk
  "$python" "$base/tools/build.py" src
  test -s src/build/dragonfly.fwsc
  echo 'Experimental package built in src/build/dragonfly.fwsc. No device was accessed.'
fi
