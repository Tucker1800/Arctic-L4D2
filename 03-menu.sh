#!/usr/bin/env bash
set -euo pipefail
cd "${1:-$PWD}"
[ -f src/arctic_menu.cpp ] || { echo "[x] wrong dir"; exit 1; }
for f in src/game_mem.hpp src/features/bhop.h src/features/aimbot.h src/features/esp.h; do
  [ -f "$f" ] || { echo "[x] missing $f - run 01 then 02"; exit 1; }
done

python3 - <<'ARCTIC_EOF'
import pathlib, sys
p = pathlib.Path("src/arctic_menu.cpp"); s = p.read_text()

pairs = [
 ('#include "unload_hook.h"',
  '#include "unload_hook.h"\n#include "features/bhop.h"\n#include "features/knifebot.h"\n'
  '#include "features/aimbot.h"\n#include "features/esp.h"'),
 ('const char* icons[] = { "P", "W", "V", "E" };', 'const char* icons[] = { "P", "W", "V", "E", "A" };'),
 ('for (int i = 0; i < 4; ++i) {', 'for (int i = 0; i < 5; ++i) {'),
 ('"Overlay effects." };', '"Overlay effects.",\n        "Aimbot, bhop, knifebot, ESP." };'),
 ('s_tab == 2 ? "View" : "Effects"', 's_tab == 2 ? "View" : s_tab == 3 ? "Effects" : "Internal"'),
 ('const char* tabs[] = { "Players", "World", "View", "Effects" };',
  'const char* tabs[] = { "Players", "World", "View", "Effects", "Internal" };'),
 ('for (int i = 0; i < 4; ++i) TabPill', 'for (int i = 0; i < 5; ++i) TabPill'),
 ('float pw = (ww.x - 70 - 24 - 3 * 10) / 4.f;', 'float pw = (ww.x - 70 - 24 - 4 * 10) / 5.f;'),
 ('    } else {\n        CardTitle("Effects");', '''    } else if (s_tab == 4) {
        CardTitle("Aim");
        if (match("Aimbot") && SwitchRow("aim", "Aimbot", &aimbot::enabled, true)) state::Touch();
        if (aimbot::enabled) {
            if (match("Fov")) SliderRowF("afov", "Aim FOV", &aimbot::fov, 1.f, 60.f, "%.0f", true);
            if (match("Smooth")) SliderRowF("asmo", "Smoothing", &aimbot::smooth, 1.f, 10.f, "%.1f", true);
            if (match("Fire")) SwitchRow("aof", "Only on fire", &aimbot::onFire, true);
        }
        ImGui::Dummy({0, 6});
        CardTitle("Melee");
        if (match("Knife")) SwitchRow("kb", "Auto melee", &knifebot::melee, true);
        if (match("Shove")) SwitchRow("ks", "Auto shove", &knifebot::shove, true);
        if (knifebot::melee || knifebot::shove)
            if (match("Range")) SliderRowF("kr", "Range", &knifebot::range, 20.f, 200.f, "%.0f", true);
    } else {
        CardTitle("Effects");'''),
 ('    } else {\n        CardTitle("Build");', '''    } else if (s_tab == 4) {
        CardTitle("Movement");
        if (match("Bhop") && SwitchRow("bh", "Bunnyhop", &bhop::enabled, true)) state::Touch();
        if (bhop::enabled) {
            const char* m[] { "Normal", "Safe" };
            ImGui::Combo("##bm", &bhop::mode, m, 2);
        }
        if (match("Fall") && SwitchRow("nf", "No fall damage", &bhop::noFall, true)) state::Touch();
        ImGui::Dummy({0, 6});
        CardTitle("Overlay");
        if (match("ESP") && SwitchRow("esp", "Player ESP", &esp::enabled, true)) state::Touch();
        if (esp::enabled) {
            if (match("Boxes")) SwitchRow("eb", "Boxes", &esp::boxes, true);
            if (match("Names")) SwitchRow("en", "Health text", &esp::names, true);
        }
    } else {
        CardTitle("Build");'''),
]

n = 0
for old, new in pairs:
    if new in s: continue
    if old not in s: sys.exit(f"[x] anchor missing: {old[:70]!r}")
    s = s.replace(old, new, 1); n += 1
if n: p.write_text(s); print(f"[+] menu patched ({n})")
else: print("[=] menu already patched")

d = pathlib.Path("src/arctic_dx9.cpp"); t = d.read_text()
if 'features/esp.h' not in t:
    t = t.replace('#include "source_bridge.h"', '#include "source_bridge.h"\n#include "features/esp.h"', 1)
    t = t.replace("        menu::Frame();", "        menu::Frame();\n        esp::Draw();", 1)
    d.write_text(t); print("[+] present patched")
else:
    print("[=] present already patched")
ARCTIC_EOF

echo "[+] 03 done -> 04"