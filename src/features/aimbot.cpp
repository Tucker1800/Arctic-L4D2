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
