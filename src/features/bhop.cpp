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
