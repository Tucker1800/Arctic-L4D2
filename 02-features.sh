#!/usr/bin/env bash
set -euo pipefail
cd "${1:-$PWD}"
[ -f src/game_mem.hpp ] || { echo "[x] run 01 first"; exit 1; }
mkdir -p src/features
w() { cat > "$1"; }

w src/features/bhop.h <<'ARCTIC_EOF'
#pragma once
#include "../game_mem.hpp"
namespace bhop { extern bool enabled, noFall; extern int mode; void Run(UserCmd*); }
ARCTIC_EOF

w src/features/bhop.cpp <<'ARCTIC_EOF'
#include "bhop.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
namespace bhop {
bool enabled = false, noFall = false;
int  mode = 1;
static bool lastJump = false, shouldFake = false;

void Run(UserCmd* cmd) {
    if (!enabled) return;
    void* lp = gm::LocalPlayer();
    if (!gm::Alive(lp)) return;
    const int flags = gm::Flags(lp);

    if (GetAsyncKeyState(VK_SPACE) & 0x8000) {
        if (mode == 1) {
            if ((cmd->buttons & IN_JUMP) && !(flags & FL_ONGROUND)) cmd->buttons &= ~IN_JUMP;
        } else {
            if (!lastJump && shouldFake) { shouldFake = false; cmd->buttons |= IN_JUMP; }
            else if (cmd->buttons & IN_JUMP) {
                if (flags & FL_ONGROUND) { lastJump = true; shouldFake = true; }
                else { cmd->buttons &= ~IN_JUMP; lastJump = false; }
            } else lastJump = shouldFake = false;
        }
    }
    if (noFall && !(flags & FL_ONGROUND)) cmd->forwardmove = NAN;
}
}
ARCTIC_EOF

w src/features/knifebot.h <<'ARCTIC_EOF'
#pragma once
#include "../game_mem.hpp"
namespace knifebot { extern bool melee, shove; extern float fov, range; void Run(UserCmd*); }
ARCTIC_EOF

w src/features/knifebot.cpp <<'ARCTIC_EOF'
#include "knifebot.h"
#include <cmath>
namespace knifebot {
bool melee = false, shove = false;
float fov = 70.f, range = 90.f;

static bool InRange(void* lp, void* e, const Ang3& view, float maxD, float maxFov) {
    Vec3 a = gm::Origin(lp), b = gm::Origin(e);
    Vec3 d{ b.x - a.x, b.y - a.y, b.z - a.z };
    float dist = std::sqrt(d.x*d.x + d.y*d.y + d.z*d.z);
    if (dist > maxD) return false;
    float yaw = std::atan2(d.y, d.x) * 57.29578f;
    return std::fabs(std::remainder(yaw - view.y, 360.f)) <= maxFov;
}

void Run(UserCmd* cmd) {
    if (!melee && !shove) return;
    if (cmd->buttons & (IN_ATTACK | IN_ATTACK2 | IN_USE)) return;
    void* lp = gm::LocalPlayer();
    if (!gm::Alive(lp)) return;
    Ang3 view = gm::EyeAngles(lp);

    bool can = false;
    for (int i = 1; i <= gm::MaxClients(); ++i) {
        void* e = gm::Entity(i);
        if (!e || e == lp || !gm::Alive(e)) continue;
        if (gm::Team(e) == gm::Team(lp)) continue;
        if (!InRange(lp, e, view, range, fov)) continue;
        can = true; break;
    }
    if (!can) return;
    if (melee) cmd->buttons |= IN_ATTACK;
    if (shove) cmd->buttons |= IN_ATTACK2;
}
}
ARCTIC_EOF

w src/features/aimbot.h <<'ARCTIC_EOF'
#pragma once
#include "../game_mem.hpp"
namespace aimbot { extern bool enabled, onFire, ignoreTeam; extern float fov, maxDist, smooth; void Run(UserCmd*); }
ARCTIC_EOF

w src/features/aimbot.cpp <<'ARCTIC_EOF'
#include "aimbot.h"
#include <cmath>
namespace aimbot {
bool enabled = false, onFire = true, ignoreTeam = true;
float fov = 12.f, maxDist = 2500.f, smooth = 1.f;

static float FovTo(const Vec3& a, const Ang3& v, const Vec3& b) {
    Vec3 d{ b.x - a.x, b.y - a.y, b.z - a.z };
    float len = std::sqrt(d.x*d.x + d.y*d.y + d.z*d.z);
    if (len < 1.f) return 999.f;
    float yaw = std::atan2(d.y, d.x) * 57.29578f;
    float pitch = -std::asin(d.z / len) * 57.29578f;
    float dy = std::remainder(yaw - v.y, 360.f), dp = pitch - v.x;
    return std::sqrt(dy*dy + dp*dp);
}

void Run(UserCmd* cmd) {
    if (!enabled) return;
    if (onFire && !(cmd->buttons & IN_ATTACK)) return;
    void* lp = gm::LocalPlayer();
    if (!gm::Alive(lp)) return;

    Vec3 eye = gm::Origin(lp);
    Ang3 view = cmd->viewangles;

    void* best = nullptr; float bestFov = fov;
    for (int i = 1; i <= gm::MaxClients(); ++i) {
        void* e = gm::Entity(i);
        if (!e || e == lp || !gm::Alive(e)) continue;
        if (ignoreTeam && gm::Team(e) == gm::Team(lp)) continue;
        Vec3 t = gm::Origin(e);
        float d = std::sqrt((t.x-eye.x)*(t.x-eye.x) + (t.y-eye.y)*(t.y-eye.y));
        if (d > maxDist) continue;
        float f = FovTo(eye, view, t);
        if (f < bestFov) { bestFov = f; best = e; }
    }
    if (!best) return;

    Vec3 t = gm::Origin(best);
    Vec3 d{ t.x - eye.x, t.y - eye.y, t.z - eye.z };
    float len = std::sqrt(d.x*d.x + d.y*d.y + d.z*d.z);
    if (len < 1.f) return;
    Ang3 want;
    want.y = std::atan2(d.y, d.x) * 57.29578f;
    want.x = -std::asin(d.z / len) * 57.29578f;
    want.z = 0.f;

    if (smooth > 1.f) {
        want.x = view.x + std::remainder(want.x - view.x, 360.f) / smooth;
        want.y = view.y + std::remainder(want.y - view.y, 360.f) / smooth;
    }
    cmd->viewangles = want;
    gm::SetViewAngles(want);
}
}
ARCTIC_EOF

w src/features/esp.h <<'ARCTIC_EOF'
#pragma once
#include "../game_mem.hpp"
namespace esp { extern bool enabled, names, boxes; void Draw(); }
ARCTIC_EOF

w src/features/esp.cpp <<'ARCTIC_EOF'
#include "esp.h"
#include <cstdio>
#include "imgui.h"
namespace esp {
bool enabled = false, names = true, boxes = true;

void Draw() {
    if (!enabled) return;
    void* lp = gm::LocalPlayer();
    if (!lp) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    for (int i = 1; i <= gm::MaxClients(); ++i) {
        void* e = gm::Entity(i);
        if (!e || e == lp || !gm::Alive(e)) continue;

        Vec3 o = gm::Origin(e);
        Vec3 feet{ o.x, o.y, o.z }, head{ o.x, o.y, o.z + 72.f };
        Vec3 sf, sh;
        if (!gm::WorldToScreen(feet, sf) || !gm::WorldToScreen(head, sh)) continue;

        ImU32 col = (gm::Team(e) == gm::Team(lp)) ? IM_COL32(80,200,255,220)
                                                  : IM_COL32(245,20,110,220);
        if (boxes) {
            float h = sf.y - sh.y, w = h * 0.45f;
            dl->AddRect({ sh.x - w/2, sh.y }, { sh.x + w/2, sf.y }, col, 0.f, 0, 1.5f);
        }
        if (names) {
            char buf[64]; snprintf(buf, sizeof buf, "%d hp", gm::Health(e));
            dl->AddText({ sh.x - 18, sh.y - 15 }, col, buf);
        }
    }
}
}
ARCTIC_EOF

echo "[+] 02 done -> 03"