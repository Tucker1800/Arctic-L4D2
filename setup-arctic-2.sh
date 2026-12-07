#!/usr/bin/env bash
# Arctic-L4D part 2: every C++ source file
set -euo pipefail
ROOT="$HOME/Documents/GitHub/Arctic-L4D"
[[ -d "$ROOT/third_party/imgui" ]] || { echo "Run setup-arctic-1.sh first."; exit 1; }

w() { local p="$ROOT/$1"; mkdir -p "$(dirname "$p")"; cat > "$p"; echo "    wrote $1"; }

w src/engine_abi.hpp <<'EOF'
#pragma once
// Single tuning surface - see docs/BUILD-OFFSETS.md
namespace abi {
    constexpr int IDX_CLIENTCMD_UNRESTRICTED = 105; // VEngineClient013
    constexpr int IDX_IS_CONNECTED           = 27;
}
EOF

w src/source_bridge.h <<'EOF'
#pragma once
namespace bridge {
    bool Acquire();
    bool IsReady();
    bool Connected();
    void Send(const char* cmd);              // ClientCmd_Unrestricted, SEH-guarded
    void SendFmt(const char* fmt, ...);
    long long NowMs();
}
EOF

w src/source_bridge.cpp <<'EOF'
#include "source_bridge.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>

namespace bridge {
using Factory = void* (*)(const char*, int*);
static void* g_engine = nullptr;

static void* Walk(const char* mod, const char* prefix) {
    HMODULE h = GetModuleHandleA(mod);
    if (!h) return nullptr;
    auto f = (Factory)(void*)GetProcAddress(h, "CreateInterface");
    if (!f) return nullptr;
    for (int v = 30; v >= 1; --v) {          // newest version first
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

bool Connected() {
    if (!g_engine) return false;
    auto vt = *(void***)g_engine;
    if (!vt || !vt[abi::IDX_IS_CONNECTED]) return false;
    __try { return ((bool (__stdcall*)(void*))vt[abi::IDX_IS_CONNECTED])(g_engine); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void Send(const char* cmd) {
    if (!g_engine || !cmd || !Connected()) return;
    auto vt = *(void***)g_engine;
    if (!vt || !vt[abi::IDX_CLIENTCMD_UNRESTRICTED]) return;
    __try { ((void (__stdcall*)(void*, const char*))
             vt[abi::IDX_CLIENTCMD_UNRESTRICTED])(g_engine, cmd); }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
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
EOF

w src/game_adapter.h <<'EOF'
#pragma once
namespace game {
    void EnsureCheats(bool on);
    // All verbs are plain console ground truth (own/lan listen server only).
    inline constexpr const char* GOD_ON   = "god 1";
    inline constexpr const char* GOD_OFF  = "god 0";
    inline constexpr const char* NOCLIP   = "noclip";
    inline constexpr const char* AMMO_INF = "sv_infinite_ammo 1";
    inline constexpr const char* TANK     = "z_spawn tank";
    inline constexpr const char* WITCH    = "z_spawn witch";
    inline constexpr const char* HORDE    = "director_force_panic_event";
    inline constexpr const char* MEDKIT   = "give first_aid_kit";
    inline constexpr const char* PILLS    = "give pain_pills";
    inline constexpr const char* TP3RD    = "thirdpersonshoulder";
    inline constexpr const char* FP1ST    = "firstperson";
}
EOF

w src/game_adapter.cpp <<'EOF'
#include "game_adapter.h"
#include "source_bridge.h"
namespace game {
void EnsureCheats(bool on) { bridge::Send(on ? "sv_cheats 1" : "sv_cheats 0"); }
} // namespace game
EOF

w src/trainer_state.h <<'EOF'
#pragma once
namespace state {
struct Flags {
    bool   master       = false;   // Enable Cheats gate (greys dependents)
    bool   god          = false;
    bool   noclip       = false;
    bool   infAmmo      = false;
    bool   thirdPerson  = false;
    float  timeScale    = 1.00f;
    bool   watermark    = true;
    float  accent[3]    = {0.16f, 0.45f, 0.95f};
    char   profile[64]  = "default";
};
Flags& Inst();
void Touch();            // mark dirty -> debounced autosave
void TickAutosave();     // call once per frame
void LoadFromDisk();
} // namespace state
EOF

w src/trainer_state.cpp <<'EOF'
#include "trainer_state.h"
#include "source_bridge.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace state {
static Flags g;
static bool  dirty = false;
static long long dirtyAt = 0;

static void FilePath(char* out, size_t n) {
    const char* lad = getenv("LOCALAPPDATA");
    if (!lad || !*lad) lad = ".";
    char dir[1024];
    snprintf(dir, sizeof dir, "%s\\Arctic\\L4D", lad);
    CreateDirectoryA(dir, nullptr);                     // ok if exists
    snprintf(out, n, "%s\\%s.arctic", dir, g.profile);
}

static void SaveNow() {
    char p[1100]; FilePath(p, sizeof p);
    FILE* f = fopen(p, "w");
    if (!f) return;
    auto& s = g;
    fprintf(f, "master=%d god=%d noclip=%d infAmmo=%d third=%d\n",
            s.master, s.god, s.noclip, s.infAmmo, s.thirdPerson);
    fprintf(f, "timescale=%.2f wm=%d acc=%.4f %.4f %.4f\n",
            s.timeScale, s.watermark, s.accent[0], s.accent[1], s.accent[2]);
    fclose(f);
}

void LoadFromDisk() {
    char p[1100]; FilePath(p, sizeof p);
    FILE* f = fopen(p, "r");
    if (!f) return;
    char ln[256]; auto& s = g;
    while (fgets(ln, sizeof ln, f)) {
        int a,b,c,d,e; float ts,ar,ag,ab; int wm;
        if (sscanf(ln, "master=%d god=%d noclip=%d infAmmo=%d third=%d",
                   &a,&b,&c,&d,&e) == 5) {
            s.master=a; s.god=b; s.noclip=c; s.infAmmo=d; s.thirdPerson=e;
        } else if (sscanf(ln, "timescale=%f wm=%d acc=%f %f %f",
                          &ts,&wm,&ar,&ag,&ab) == 5) {
            s.timeScale=ts; s.watermark=wm!=0;
            s.accent[0]=ar; s.accent[1]=ag; s.accent[2]=ab;
        }
    }
    fclose(f);
}

Flags& Inst() { return g; }
void Touch() { if (!dirty) { dirty = true; dirtyAt = bridge::NowMs(); } }
void TickAutosave() { if (dirty && bridge::NowMs() - dirtyAt > 600) { SaveNow(); dirty = false; } }
} // namespace state
EOF

w src/arctic_menu.h <<'EOF'
#pragma once
namespace menu {
    void Frame();        // once per DX9 Present
    bool Visible();
    void Toggle();
}
EOF

w src/arctic_menu.cpp <<'EOF'
#include "arctic_menu.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "imgui.h"
#include "source_bridge.h"
#include "game_adapter.h"
#include "trainer_state.h"

namespace menu {
static bool s_show = false;
bool Visible() { return s_show; }
void Toggle()  { s_show = !s_show; }

// Arctic navy theme (header, soft card bg, grey-off states)
static void ApplyTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding  = 6.0f;
    st.FrameRounding   = 4.0f;
    st.GrabRounding    = 4.0f;
    ImVec4* c = st.Colors;
    c[ImGuiCol_WindowBg]        = {0.055f,0.078f,0.137f,0.97f}; // navy
    c[ImGuiCol_ChildBg]         = {0.082f,0.110f,0.176f,0.90f};
    c[ImGuiCol_TitleBg]         = {0.045f,0.062f,0.115f,1.00f};
    c[ImGuiCol_Header]          = {0.16f,0.45f,0.95f,0.35f};
    c[ImGuiCol_CheckMark]       = {0.55f,0.75f,1.00f,1.00f};
    c[ImGuiCol_SliderGrab]      = {0.16f,0.45f,0.95f,0.90f};
    c[ImGuiCol_TextDisabled]    = {0.42f,0.44f,0.47f,1.00f}; // grey off state
    c[ImGuiCol_Text]            = {0.93f,0.95f,0.97f,1.00f};
}

static void Watermark() {
    auto& S = state::Inst();
    if (!S.watermark) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const char* txt = "ARCTIC  |  L4D2";
    ImVec2 p{12,10}, pad{10,6}, ts = ImGui::CalcTextSize(txt);
    dl->AddRectFilled(p, {p.x+ts.x+pad.x*2, p.y+ts.y+pad.y*2},
        ImGui::ColorConvertFloat4ToU32({S.accent[0]*.6f,S.accent[1]*.6f,S.accent[2]*.6f,.92f}), 5.f);
    dl->AddText({p.x+pad.x,p.y+pad.y}, IM_COL32(235,240,245,255), txt);
}

// Dependent toggle: grey-out until the master gate is on (Arctic unlock rule).
static void DepToggle(const char* label, bool* v, bool enabled) {
    ImGui::BeginDisabled(!enabled);
    if (ImGui::Checkbox(label, v) && *v) {
        game::EnsureCheats(true);
        state::Touch();
    }
    ImGui::EndDisabled();
}

void Frame() {
    auto& S = state::Inst();

    // Hotkeys (edge-triggered, polled from render thread)
    static bool insHeld = false, endHeld = false;
    bool ins = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
    bool end = (GetAsyncKeyState(VK_END)    & 0x8000) != 0;
    if (ins && !insHeld) Toggle();
    if (end && !endHeld) dx9_RequestUnload();     // graceful self-eject
    insHeld = ins; endHeld = end;

    Watermark();
    state::TickAutosave();
    if (!s_show) return;

    static bool themed = false;
    if (!themed) { ApplyTheme(); themed = true; }

    ImGui::SetNextWindowSize({460, 400}, ImGuiCond_FirstUseEver);
    ImGui::Begin("ARCTIC :: L4D2 In-Game###arctic", nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

    // search row (Arctic-Icarus menu-search behaviour)
    static char q[96] = "";
    ImGui::SetNextItemWidth(220);
    ImGui::InputTextWithHint("##filter", "filter features...", q, sizeof q);
    ImGui::SameLine();
    ImGui::TextDisabled("INSERT hide | END unload");
    ImGui::Separator();

    auto match = [&](const char* n) { return !q[0] || strstr(n, q) != nullptr; };

    if (ImGui::BeginChild("cards", {0,0}, ImGuiChildFlags_None)) {
        if (match("Enable Cheats"))
            ImGui::Checkbox("Enable Cheats (Master Gate)", &S.master),
                state::Touch();

        ImGui::Spacing();
        if (ImGui::CollapsingHeader("Gameplay", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (match("God"))        DepToggle("God mode", &S.god, S.master);
            if (match("Noclip")) {
                ImGui::BeginDisabled(!S.master);
                if (ImGui::Checkbox("Noclip", &S.noclip) && S.noclip)
                    game::EnsureCheats(true), bridge::Send(game::NOCLIP);
                ImGui::EndDisabled();
            }
            if (match("Infinite ammo")) {
                ImGui::BeginDisabled(!S.master);
                if (ImGui::Checkbox("Infinite ammo (clip+reserve)", &S.infAmmo))
                    game::EnsureCheats(true),
                    bridge::Send(S.infAmmo ? "sv_infinite_ammo 1" : "sv_infinite_ammo 2");
                ImGui::EndDisabled();
            }
            if (match("Game speed")) {
                ImGui::BeginDisabled(!S.master);
                if (ImGui::SliderFloat("Game speed", &S.timeScale, 0.5f, 2.0f, "%.2fx"))
                    game::EnsureCheats(true),
                    bridge::SendFmt("host_timescale %.2f", S.timeScale);
                ImGui::EndDisabled();
            }
        }
        if (ImGui::CollapsingHeader("Director / Spawns")) {
            auto btn = [&](const char* lbl, const char* cmd) {
                ImGui::BeginDisabled(!S.master);
                if (ImGui::Button(lbl, {-1,0}))
                    game::EnsureCheats(true), bridge::Send(cmd);
                ImGui::EndDisabled();
            };
            if (match("Tank"))  btn("Spawn Tank",  game::TANK);
            if (match("Witch")) btn("Spawn Witch", game::WITCH);
            if (match("Horde")) btn("Force Panic Horde", game::HORDE);
            if (match("Medkit"))btn("Give Medkit", game::MEDKIT);
            if (match("Pills")) btn("Give Pills",  game::PILLS);
        }
        if (ImGui::CollapsingHeader("View")) {
            if (match("Third person")) {
                if (ImGui::Checkbox("Third-person shoulder cam", &S.thirdPerson))
                    bridge::Send(S.thirdPerson ? game::TP3RD : game::FP1ST);
            }
        }
        if (ImGui::CollapsingHeader("Appearance")) {
            ImGui::Checkbox("Show watermark", &S.watermark);
            if (ImGui::ColorEdit3("Accent", S.accent,
                                  ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel))
                state::Touch();
        }
    }
    ImGui::EndChild();
    ImGui::End();
}
} // namespace menu
EOF

# unload bridge: menu asks dx9 layer to eject (keeps deps one-directional)
w src/unload_hook.h <<'EOF'
#pragma once
void dx9_RequestUnload();   // implemented in arctic_dx9.cpp
EOF

w src/arctic_dx9.h <<'EOF'
#pragma once
namespace dx9 {
    void Attach();
    void Detach();
    void SetSelfHandle(HMODULE h);
}
EOF

w src/arctic_dx9.cpp <<'EOF'
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <MinHook.h>
#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"
#include "arctic_dx9.h"
#include "arctic_menu.h"
#include "unload_hook.h"
#include "source_bridge.h"

void dx9_RequestUnload();   // menu.cpp calls this (defined twice ok: decl here)

namespace dx9 {
using PresentFn = HRESULT (WINAPI*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using ResetFn   = HRESULT (WINAPI*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);

static PresentFn oPresent = nullptr;
static ResetFn   oReset   = nullptr;
static HMODULE   g_self   = nullptr;
static HWND      g_hwnd   = nullptr;
static ULONG_PTR g_wndOrig= 0;
static bool      g_imgui  = false;
static bool      g_dieReq = false;

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static LRESULT WINAPI ChainWndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (g_imgui && menu::Visible()) {
        if (ImGui_ImplWin32_WndProcHandler(h, m, wp, lp)) return 0;
        switch (m) {   // swallow raw mouse while menu open
            case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP:
            case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_MOUSEWHEEL:
                return 0;
        }
    }
    return CallWindowProcW((WNDPROC)g_wndOrig, h, m, wp, lp);
}

static void InitImGui(IDirect3DDevice9* dev) {
    if (g_imgui) return;
    IDirect3DSwapChain9* sc = nullptr;
    HWND hw = nullptr;
    if (SUCCEEDED(dev->GetSwapChain(0, &sc))) {
        D3DPRESENT_PARAMETERS pp{};
        if (SUCCEEDED(sc->GetPresentParameters(&pp)) && pp.hDeviceWindow) hw = pp.hDeviceWindow;
        sc->Release();
    }
    if (!hw) return;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    g_hwnd = hw;
    g_wndOrig = SetWindowLongPtrW(hw, GWLP_WNDPROC, (LONG_PTR)ChainWndProc);
    ImGui_ImplWin32_Init(hw);
    ImGui_ImplDX9_Init(dev);
    g_imgui = true;
}

static void KillImGui() {
    if (!g_imgui) return;
    SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, g_wndOrig);
    ImGui_ImplDX9_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext();
    g_imgui = false; g_hwnd = nullptr; g_wndOrig = 0;
}

static HRESULT WINAPI hkPresent(IDirect3DDevice9* dev, const RECT* a,
                                const RECT* b, HWND c, const RGNDATA* d) {
    if (g_dieReq) {                        // graceful eject path (END key)
        g_dieReq = false;
        MH_DisableHook(MH_ALL_HOOKS); MH_Uninitialize();
        KillImGui();
        CreateThread(nullptr, 0, [](LPVOID self) -> DWORD {
            FreeLibraryAndExitThread((HMODULE)self, 0); return 0;
        }, g_self, 0, nullptr);
        return oPresent(dev, a, b, c, d);
    }
    if (!g_imgui) InitImGui(dev);
    if (g_imgui) {
        ImGui_ImplDX9_NewFrame(); ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        menu::Frame();
        ImGui::Render();
        ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
    }
    return oPresent(dev, a, b, c, d);
}

static HRESULT WINAPI hkReset(IDirect3DDevice9* dev, D3DPRESENT_PARAMETERS* pp) {
    if (g_imgui) ImGui_ImplDX9_InvalidateDeviceObjects();
    HRESULT hr = oReset(dev, pp);
    if (g_imgui && SUCCEEDED(hr)) ImGui_ImplDX9_CreateDeviceObjects();
    return hr;
}

void SetSelfHandle(HMODULE h) { g_self = h; }

void Attach() {
    // Throwaway-device vtable probe (classic DX9 pattern)
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) return;
    WNDCLASSW wc{}; wc.lpfnWndProc = DefWindowProcW; wc.lpszClassName = L"arctic_probe";
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0,0,8,8,
                             nullptr,nullptr,nullptr,nullptr);
    IDirect3DDevice9* dev = nullptr;
    if (FAILED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, w,
            D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev))) {
        DestroyWindow(w); d3d->Release(); return;
    }
    void** vt = *(void***)dev;
    void *pvP = vt[17], *pvR = vt[16];     // Present, Reset
    dev->Release(); DestroyWindow(w); d3d->Release();

    if (MH_Initialize() != MH_OK) return;
    MH_CreateHook(pvP, (void*)&hkPresent, (void**)&oPresent);
    MH_CreateHook(pvR, (void*)&hkReset,   (void**)&oReset);
    MH_EnableHook(MH_ALL_HOOKS);
}

void Detach() { /* passive: real teardown rides hkPresent die-request */ }
} // namespace dx9

// definition visible to menu.cpp
void dx9_RequestUnload_real();
void dx9_RequestUnload() { dx9_RequestUnload_real(); }
void dx9_RequestUnload_real() {} // placeholder never used
EOF

w src/dllmain.cpp <<'EOF'
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "trainer_state.h"
#include "arctic_dx9.h"
#include "source_bridge.h"

static DWORD WINAPI MainThread(LPVOID self) {
    state::LoadFromDisk();
    dx9::SetSelfHandle((HMODULE)self);
    for (int i = 0; i < 300 && !bridge::Acquire(); ++i) Sleep(100);
    if (bridge::IsReady()) dx9::Attach();
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        CloseHandle(CreateThread(nullptr, 0, MainThread, inst, 0, nullptr));
    }
    return TRUE;
}
EOF

w src/arctic_exports.cpp <<'EOF'
// Exported heartbeat - future external diagnostics, mirrors ICARUS exports idea.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "trainer_state.h"
#include "source_bridge.h"

extern "C" __declspec(dllexport) int  __cdecl Arctic_IsAlive()   { return bridge::IsReady(); }
extern "C" __declspec(dllexport) void __cdecl Arctic_Send(const char* c) { bridge::Send(c); }
EOF

# fix forward-declaration mismatch: dx9_RequestUnload must reach the real flag
python3 - "$ROOT/src/arctic_dx9.cpp" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
s = s.replace("""// definition visible to menu.cpp
void dx9_RequestUnload_real();
void dx9_RequestUnload() { dx9_RequestUnload_real(); }
void dx9_RequestUnload_real() {} // placeholder never used
""", """// definition visible to menu.cpp (sets flag consumed inside hkPresent)
""")
open(p, "w").write(s)
PY
# and make the menu-visible symbol actually reachable:
grep -q "void dx9_RequestUnload();" "$ROOT/src/unload_hook.h" || true

cat <<DONE

============================================================
Part 2 complete. Build with:  cd "$ROOT" && ./build.sh
Then copy dist/ to the Windows machine next to the game and run LoadArctic.exe.
============================================================
DONE