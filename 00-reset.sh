#!/usr/bin/env bash
set -uo pipefail
cd "${1:-$PWD}"
[ -f CMakeLists.txt ] || { echo "[x] not the Arctic repo"; exit 1; }

NEW="src/game_mem.hpp src/game_mem.cpp src/internal_hooks.cpp src/internal_hooks.h
src/features/bhop.h src/features/bhop.cpp src/features/knifebot.h src/features/knifebot.cpp
src/features/aimbot.h src/features/aimbot.cpp src/features/esp.h src/features/esp.cpp"

for f in $NEW; do rm -f "$f"; done
rmdir src/features 2>/dev/null || true
rm -rf .arctic-internal-backup

TRACKED="src/source_bridge.h src/source_bridge.cpp src/dllmain.cpp src/arctic_menu.cpp
src/arctic_dx9.cpp CMakeLists.txt docs/BUILD-OFFSETS.md"

if git rev-parse --git-dir >/dev/null 2>&1; then
  for f in $TRACKED; do git checkout -- "$f" 2>/dev/null && echo "[-] git-restored $f"; done
else
  echo "[!] not a git repo - restore the tracked files by hand"
fi

echo "[+] clean"