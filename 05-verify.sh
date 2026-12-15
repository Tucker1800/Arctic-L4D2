#!/usr/bin/env bash
set -uo pipefail
cd "${1:-$PWD}"
fail=0
chk() { if eval "$2" >/dev/null 2>&1; then echo "[ok] $1"; else echo "[XX] $1"; fail=1; fi; }

chk "game_mem.hpp exists"        'test -f src/game_mem.hpp'
chk "internal_hooks.cpp exists"  'test -f src/internal_hooks.cpp'
chk "bhop/knifebot/aimbot/esp"   'test -f src/features/esp.cpp && test -f src/features/aimbot.cpp'
chk "EnginePtr declared"         'grep -q EnginePtr src/source_bridge.h'
chk "internal::Init called"      'grep -q "internal::Init" src/dllmain.cpp'
chk "sources in CMakeLists"      'grep -q internal_hooks CMakeLists.txt'
chk "menu tab added"             'grep -q "\"Internal\"" src/arctic_menu.cpp'
chk "esp::Draw in present"       'grep -q "esp::Draw" src/arctic_dx9.cpp'
chk "menu not double-patched"    'test "$(grep -c "features/bhop.h" src/arctic_menu.cpp)" -eq 1'

exit $fail