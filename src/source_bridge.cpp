#include "source_bridge.h"
#include "engine_abi.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdarg>

namespace bridge {
using Factory = void* (*)(const char*, int*);
static void* g_engine = nullptr;

static void* Walk(const char* mod, const char* prefix) {
    HMODULE h = GetModuleHandleA(mod);
    if (!h) return nullptr;
    auto f = (Factory)(void*)GetProcAddress(h, "CreateInterface");
    if (!f) return nullptr;
    for (int v = 30; v >= 1; --v) {
        char name[64]; snprintf(name, sizeof name, "%s%03d", prefix, v);
        int r = 0;
        if (void* p = f(name, &r)) return p;
    }
    return nullptr;
}

bool Acquire() {
    if (g_engine) return true;
    g_engine = Walk("engine.dll", "VEngineClient013")
            ?: Walk("engine.dll", "VEngineClient014")
            ?: Walk("engine.dll", "VEngineClient012");
    return g_engine != nullptr;
}
bool IsReady() { return g_engine != nullptr; }
void* EnginePtr() { return g_engine; }

// gcc has no __try/__except; null-check every slot instead.
bool Connected() {
    if (!g_engine) return false;
    auto vt = *(void***)g_engine;
    if (!vt || !vt[abi::IDX_IS_CONNECTED]) return false;
    return ((bool (__stdcall*)(void*))vt[abi::IDX_IS_CONNECTED])(g_engine);
}

void Send(const char* cmd) {
    if (!g_engine || !cmd || !Connected()) return;
    auto vt = *(void***)g_engine;
    if (!vt || !vt[abi::IDX_CLIENTCMD_UNRESTRICTED]) return;
    ((void (__stdcall*)(void*, const char*))
        vt[abi::IDX_CLIENTCMD_UNRESTRICTED])(g_engine, cmd);
}

void SendFmt(const char* fmt, ...) {
    char b[256]; va_list ap; va_start(ap, fmt);
    _vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    Send(b);
}

long long NowMs() {
    static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }();
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return c.QuadPart * 1000LL / f.QuadPart;
}
} // namespace bridge
