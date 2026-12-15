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
