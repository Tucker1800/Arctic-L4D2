#include "internal_hooks.h"
#include "game_mem.hpp"
#include "arctic_menu.h"
#include "features/bhop.h"
#include "features/knifebot.h"
#include "features/aimbot.h"
#include <MinHook.h>

namespace internal {
using CreateMove_t = bool (__thiscall*)(void*, float, UserCmd*);
static CreateMove_t oCreateMove = nullptr;
static bool g_on = false;

static bool __fastcall hkCreateMove(void* mode, void*, float sample, UserCmd* cmd) {
    bool r = oCreateMove(mode, sample, cmd);
    if (cmd && !menu::Visible()) {
        knifebot::Run(cmd);
        aimbot::Run(cmd);
        bhop::Run(cmd);
    }
    return r;
}

bool Init() {
    if (g_on || !gm::Init()) return false;
    void* mode = *gm::ClientModePtr();
    if (!mode) return false;
    void** vt = *(void***)mode;
    if (MH_CreateHook(vt[abi2::IDX_CREATEMOVE], (void*)&hkCreateMove, (void**)&oCreateMove) != MH_OK)
        return false;
    MH_EnableHook(vt[abi2::IDX_CREATEMOVE]);
    g_on = true;
    return true;
}

void Shutdown() { if (g_on) { MH_DisableHook(MH_ALL_HOOKS); g_on = false; } }
} // namespace internal
