#!/usr/bin/env bash
# Cross-builds the Win32 trainer DLL (retail L4D2 is 32-bit) and the x64 loader.
set -euo pipefail
cd "$(dirname "$0")"
command -v i686-w64-mingw32-g++ >/dev/null || {
  echo "Missing mingw-w64. Install with: brew install mingw-w64"; exit 1; }

for combo in "win32 i686-w64-mingw32" "win64 x86_64-w64-mingw32"; do
  set -- $combo; tag=$1; cc=$2
  echo "==> Configuring $tag"
  cmake -S . -B "build-$tag" \
    -DCMAKE_TOOLCHAIN_FILE="cmake/mingw-${tag}.toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build "build-$tag" -j "$(sysctl -n hw.ncpu)"
done
cp build-win32/L4D2InGame.dll  dist/"L4D2 InGame.dll"
cp build-win64/LoadArctic.exe  dist/LoadArctic.exe
echo "==> Done: dist/L4D2 InGame.dll + dist/LoadArctic.exe"
