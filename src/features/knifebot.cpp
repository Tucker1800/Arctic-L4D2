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
