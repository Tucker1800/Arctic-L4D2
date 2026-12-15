#!/usr/bin/env bash
set -euo pipefail
cd "${1:-$PWD}"
[ -f CMakeLists.txt ] || { echo "[x] not the Arctic repo"; exit 1; }

BK=".arctic-internal-backup"; mkdir -p "$BK/src/features" "$BK/docs"
for f in src/source_bridge.h src/source_bridge.cpp src/dllmain.cpp src/arctic_menu.cpp \
         src/arctic_dx9.cpp CMakeLists.txt docs/BUILD-OFFSETS.md; do
  [ -f "$f" ] && cp "$f" "$BK/$f"
done
echo "[+] backup -> $BK"

w() { cat > "$1"; }

w src/game_mem.hpp <<'ARCTIC_EOF'
#pragma once
// INTERNAL LAYER. Every build-sensitive value lives here.
// See docs/BUILD-OFFSETS.md before touching anything.
#include <cstdint>

namespace abi2 {
    constexpr int IDX_GET_SCREEN_SIZE     = 6;    // IVEngineClient
    constexpr int IDX_GET_MAX_CLIENTS     = 11;
    constexpr int IDX_GET_LOCAL_PLAYER    = 12;
    constexpr int IDX_SET_VIEW_ANGLES     = 14;
    constexpr int IDX_GET_CLIENT_ENTITY   = 3;    // IClientEntityList003
    constexpr int IDX_GET_HIGHEST_ENTITY  = 6;
    constexpr int IDX_GET_ALL_CLASSES     = 8;    // IBaseClientDLL
    constexpr int IDX_CREATEMOVE          = 21;   // IClientMode
    constexpr const char* SIG_CLIENTMODE  = "8B 0D ? ? ? ? 8B 01";
    constexpr const char* SIG_VIEWMATRIX  = "0F 28 05 ? ? ? ? 8B 0D ? ? ? ? 0F 28 C8";
}

struct Vec3 { float x, y, z; };
struct Ang3 { float x, y, z; };

struct UserCmd {
    int command_number; int tick_count;
    Ang3 viewangles; Vec3 aimdirection;
    float forwardmove, sidemove, upmove;
    int buttons; unsigned char impulse; unsigned char pad[3];
    int weaponselect, weaponsubtype, random_seed;
    short mousedx, mousedy; bool hasbeenpredicted;
};

enum : int { IN_ATTACK = 1, IN_JUMP = 2, IN_DUCK = 4, IN_FORWARD = 8, IN_BACK = 16,
             IN_USE = 32, IN_MOVELEFT = 512, IN_MOVERIGHT = 1024, IN_ATTACK2 = 2048,
             IN_RELOAD = 8192 };
enum : int { FL_ONGROUND = 1 };

namespace netvar { bool Init(); int Offset(const char*, const char*); }

namespace gm {
    bool   Init();
    void   Shutdown();
    void** ClientModePtr();
    float* ViewMatrix();
    void*  LocalPlayer();
    void*  Entity(int);
    int    MaxClients();
    Vec3   Origin(void*);
    Vec3   Velocity(void*);
    Ang3   EyeAngles(void*);
    int    Flags(void*);
    int    Team(void*);
    int    Health(void*);
    bool   Alive(void*);
    void   SetViewAngles(const Ang3&);
    bool   WorldToScreen(const Vec3&, Vec3&);
}
ARCTIC_EOF

w src/game_mem.cpp <<'ARCTIC_EOF'
#include "game_mem.hpp"
#include "source_bridge.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cmath>

namespace {
template <typename T> inline T vcall(void* i, int x) { return (T)(*(void***)i)[x]; }
template <typename T> inline T deref(uintptr_t a, int o) { return *(T)(a + o); }

uintptr_t SigScan(const char* mod, const char* sig) {
    HMODULE h = GetModuleHandleA(mod); if (!h) return 0;
    auto base = (uintptr_t)h;
    auto nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto size = nt->OptionalHeader.SizeOfImage;
    int pat[64]; int n = 0;
    for (const char* p = sig; *p && n < 64;) {
        if (*p == ' ') { ++p; continue; }
        if (*p == '?') { pat[n++] = -1; ++p; if (*p == '?') ++p; }
        else { pat[n++] = (int)strtoul(p, nullptr, 16); p += 2; }
    }
    for (uintptr_t a = base; a < base + size - n; ++a) {
        bool ok = true;
        for (int i = 0; i < n; ++i)
            if (pat[i] != -1 && *(unsigned char*)(a + i) != (unsigned char)pat[i]) { ok = false; break; }
        if (ok) return a;
    }
    return 0;
}

void* CreateInterface(const char* mod, const char* iface) {
    HMODULE h = GetModuleHandleA(mod); if (!h) return nullptr;
    auto f = (void* (*)(const char*, int*))GetProcAddress(h, "CreateInterface");
    return f ? f(iface, nullptr) : nullptr;
}

void*  g_entList = nullptr;
void*  g_clientMode = nullptr;
float* g_viewMatrix = nullptr;
int g_oOrigin, g_oVel, g_oFlags, g_oTeam, g_oHealth, g_oLife, g_oEye;
} // namespace

namespace netvar {
struct Node { char* key; int off; Node* next; };
static Node* g_cache = nullptr;

static int Walk(void* table, const char* want, int base) {
    struct RT { void* props; int n; void* dec; const char* name; bool a, b; };
    struct RP { const char* name; int type, flags, strbuf; bool inside;
                const void* extra; void* arrProp; void* arrLen; void* proxy;
                void* dtProxy; void* dt; int offset, stride, nelems; };
    auto t = (RT*)table;
    for (int i = 0; i < t->n; ++i) {
        auto p = (RP*)((uintptr_t)t->props + i * sizeof(RP));
        if (p->dt) { int r = Walk(p->dt, want, base + p->offset); if (r) return r; }
        if (!strcmp(p->name, want)) return base + p->offset;
    }
    return 0;
}

int Offset(const char* table, const char* prop) {
    char key[128]; snprintf(key, sizeof key, "%s::%s", table, prop);
    for (Node* n = g_cache; n; n = n->next) if (!strcmp(n->key, key)) return n->off;

    auto client = CreateInterface("client.dll", "VClient017");
    if (!client) client = CreateInterface("client.dll", "VClient016");
    if (!client) return 0;

    struct CC { void* c; void* ce; const char* name; void* table; CC* next; int id; };
    auto head = (CC*)vcall<void* (__stdcall*)(void*)>(client, abi2::IDX_GET_ALL_CLASSES)(client);
    int found = 0;
    for (auto c = head; c && !found; c = c->next)
        if (c->table && !strcmp(c->name, table)) found = Walk(c->table, prop, 0);
    if (found) { auto n = new Node{_strdup(key), found, g_cache}; g_cache = n; }
    return found;
}

bool Init() { return Offset("DT_BaseEntity", "m_vecOrigin") != 0; }
} // namespace netvar

namespace gm {
bool Init() {
    if (!bridge::EnginePtr()) return false;
    g_entList = CreateInterface("client.dll", "VClientEntityList003");
    if (!g_entList) return false;

    auto site = SigScan("client.dll", abi2::SIG_CLIENTMODE);
    if (site) g_clientMode = *(void**)*(uintptr_t*)(site + 2);

    auto vm = SigScan("engine.dll", abi2::SIG_VIEWMATRIX);
    if (vm) g_viewMatrix = *(float**)*(uintptr_t*)(vm + 3);

    if (!netvar::Init()) return false;
    g_oOrigin = netvar::Offset("DT_BaseEntity", "m_vecOrigin");
    g_oVel    = netvar::Offset("DT_BaseEntity", "m_vecVelocity");
    g_oFlags  = netvar::Offset("DT_BasePlayer", "m_fFlags");
    g_oTeam   = netvar::Offset("DT_BaseEntity", "m_iTeamNum");
    g_oHealth = netvar::Offset("DT_BaseEntity", "m_iHealth");
    g_oLife   = netvar::Offset("DT_BaseEntity", "m_lifeState");
    g_oEye    = netvar::Offset("DT_BasePlayer", "m_angEyeAngles[0]");
    return g_oOrigin && g_oFlags && g_oHealth;
}

void Shutdown() { g_entList = g_clientMode = nullptr; g_viewMatrix = nullptr; }
void** ClientModePtr() { return &g_clientMode; }
float* ViewMatrix() { return g_viewMatrix; }

void* LocalPlayer() {
    auto en = bridge::EnginePtr();
    return vcall<void* (__stdcall*)(void*)>(en, abi2::IDX_GET_LOCAL_PLAYER)(en);
}
void* Entity(int i) {
    return vcall<void* (__stdcall*)(void*, int)>(g_entList, abi2::IDX_GET_CLIENT_ENTITY)(g_entList, i);
}
int MaxClients() {
    auto en = bridge::EnginePtr();
    return vcall<int (__stdcall*)(void*)>(en, abi2::IDX_GET_MAX_CLIENTS)(en);
}

Vec3 Origin(void* e)   { return deref<Vec3>((uintptr_t)e, g_oOrigin); }
Vec3 Velocity(void* e) { return deref<Vec3>((uintptr_t)e, g_oVel); }
int  Flags(void* e)    { return deref<int>((uintptr_t)e, g_oFlags); }
int  Team(void* e)     { return deref<int>((uintptr_t)e, g_oTeam); }
int  Health(void* e)   { return deref<int>((uintptr_t)e, g_oHealth); }
bool Alive(void* e)    { return e && deref<unsigned char>((uintptr_t)e, g_oLife) == 0; }

Ang3 EyeAngles(void* e) {
    if (!g_oEye) return { 0, 0, 0 };
    return { deref<float>((uintptr_t)e, g_oEye), deref<float>((uintptr_t)e, g_oEye + 4), 0.f };
}

void SetViewAngles(const Ang3& a) {
    auto en = bridge::EnginePtr();
    vcall<void (__stdcall*)(void*, const Ang3&)>(en, abi2::IDX_SET_VIEW_ANGLES)(en, a);
}

bool WorldToScreen(const Vec3& w, Vec3& out) {
    if (!g_viewMatrix) return false;
    float w_ = g_viewMatrix[12]*w.x + g_viewMatrix[13]*w.y + g_viewMatrix[14]*w.z + g_viewMatrix[15];
    if (w_ < 0.01f) return false;
    int sw = 0, sh = 0;
    auto en = bridge::EnginePtr();
    vcall<void (__stdcall*)(void*, int*, int*)>(en, abi2::IDX_GET_SCREEN_SIZE)(en, &sw, &sh);
    if (!sw || !sh) return false;
    float x = g_viewMatrix[0]*w.x + g_viewMatrix[1]*w.y + g_viewMatrix[2]*w.z + g_viewMatrix[3];
    float y = g_viewMatrix[4]*w.x + g_viewMatrix[5]*w.y + g_viewMatrix[6]*w.z + g_viewMatrix[7];
    out.x = (sw * 0.5f) + (sw * 0.5f) * x / w_;
    out.y = (sh * 0.5f) - (sh * 0.5f) * y / w_;
    out.z = 0.f;
    return true;
}
} // namespace gm
ARCTIC_EOF

w src/internal_hooks.h <<'ARCTIC_EOF'
#pragma once
namespace internal { bool Init(); void Shutdown(); }
ARCTIC_EOF

w src/internal_hooks.cpp <<'ARCTIC_EOF'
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
ARCTIC_EOF

python3 - <<'ARCTIC_EOF'
import pathlib, sys
def patch(p, pairs):
    f = pathlib.Path(p)
    if not f.exists(): sys.exit(f"[x] missing {p}")
    s = f.read_text(); n = 0
    for old, new in pairs:
        if new in s: continue
        if old not in s: sys.exit(f"[x] anchor missing in {p}: {old[:60]}")
        s = s.replace(old, new, 1); n += 1
    if n: f.write_text(s); print(f"[+] patched {p} ({n})")
    else: print(f"[=] {p} already patched")

patch("src/source_bridge.h", [("    long long NowMs();", "    long long NowMs();\n    void* EnginePtr();")])
patch("src/source_bridge.cpp", [
  ("bool IsReady() { return g_engine != nullptr; }",
   "bool IsReady() { return g_engine != nullptr; }\nvoid* EnginePtr() { return g_engine; }")])
patch("src/dllmain.cpp", [
  ('#include "source_bridge.h"', '#include "source_bridge.h"\n#include "internal_hooks.h"'),
  ("if (bridge::IsReady()) dx9::Attach();",
   "if (bridge::IsReady()) { if (!internal::Init()) OutputDebugStringA(\"arctic: internal init failed\"); dx9::Attach(); }")])
patch("CMakeLists.txt", [
  ("    src/trainer_state.cpp src/arctic_dx9.cpp src/arctic_menu.cpp",
   "    src/trainer_state.cpp src/arctic_dx9.cpp src/arctic_menu.cpp\n"
   "    src/game_mem.cpp src/internal_hooks.cpp\n"
   "    src/features/bhop.cpp src/features/knifebot.cpp\n"
   "    src/features/aimbot.cpp src/features/esp.cpp")])
ARCTIC_EOF

cat >> docs/BUILD-OFFSETS.md <<'ARCTIC_EOF'

## Internal layer (UNVERIFIED - confirm before shipping)

All in `src/game_mem.hpp`:

- `IDX_CREATEMOVE` (21) - `IClientMode::CreateMove`. Wrong value crashes on the
  first tick, not at attach. Dump the ClientMode vtable and count.
- `SIG_CLIENTMODE` - `client.dll`, resolves `g_pClientMode` from its
  `mov ecx,[imm32]` load site.
- `SIG_VIEWMATRIX` - `engine.dll`, `movaps xmm0,[g_worldToProject]`.
- `IDX_GET_LOCAL_PLAYER` (12) / `IDX_SET_VIEW_ANGLES` (14) / `IDX_GET_SCREEN_SIZE` (6)
  - `VEngineClient013`.
- `VClient017` - interface name for the netvar walk. If it changes, netvars
  resolve to 0 and every feature silently no-ops instead of crashing.

Netvars are offset-free (RecvTable walk via `IBaseClientDLL::GetAllClasses`).
ARCTIC_EOF

echo "[+] 01 done -> 02"