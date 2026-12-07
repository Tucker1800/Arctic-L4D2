#!/usr/bin/env bash
# Arctic-L4D build fixes (gcc/mingw compatibility)
set -euo pipefail
cd "$HOME/Documents/GitHub/Arctic-L4D"

w() { cat > "$1"; echo "    fixed $1"; }

# ---- CMake: drop duplicate WIN32_LEAN_AND_MEAN define, add -municode for wmain ----
w CMakeLists.txt <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(ArcticL4D CXX C)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
set(MH_DIR    ${CMAKE_SOURCE_DIR}/third_party/minihook)

set(TRAINER_SRC
    src/dllmain.cpp src/arctic_exports.cpp
    src/source_bridge.cpp src/game_adapter.cpp
    src/trainer_state.cpp src/arctic_dx9.cpp src/arctic_menu.cpp
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx9.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${MH_DIR}/src/buffer.c ${MH_DIR}/src/hook.c
    ${MH_DIR}/src/trampoline.c ${MH_DIR}/src/hde/hde64.c)

add_library(L4D2InGame SHARED ${TRAINER_SRC})
target_include_directories(L4D2InGame PRIVATE
    src src/ui third_party/imgui third_party/imgui/backends
    third_party/minihook/include third_party/minihook/src)
target_compile_definitions(L4D2InGame PRIVATE
    NOMINMAX UNICODE _UNICODE ARCTIC_L4D2)
target_link_libraries(L4D2InGame PRIVATE d3d9 imm32 user32)
set_target_properties(L4D2InGame PROPERTIES PREFIX "")
set_source_files_properties(${MH_DIR}/src/hde/hde64.c PROPERTIES LANGUAGE C)

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    target_sources(L4D2InGame PRIVATE ${MH_DIR}/src/hde/hde32.c)
endif()

add_executable(LoadArctic loader/loader_main.cpp)
target_compile_definitions(LoadArctic PRIVATE NOMINMAX UNICODE _UNICODE)
target_link_options(LoadArctic PRIVATE -municode)
EOF

# ---- source_bridge: include engine_abi.hpp, drop unsupported __try/__except ----
w src/source_bridge.cpp <<'EOF'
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
EOF

# ---- arctic_dx9: real __stdcall eject thread, clean unload wiring ----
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

namespace dx9 {
using PresentFn = HRESULT (WINAPI*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using ResetFn   = HRESULT (WINAPI*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);

static PresentFn oPresent = nullptr;
static ResetFn   oReset   = nullptr;
static HMODULE   g_self   = nullptr;
static HWND      g_hwnd   = nullptr;
static ULONG_PTR g_wndOrig= 0;
static bool      g_imgui  = false;
static bool      g_die    = false;

static LRESULT WINAPI ChainWndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (g_imgui && menu::Visible()) {
        if (ImGui_ImplWin32_WndProcHandler(h, m, wp, lp)) return 0;
        switch (m) {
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

// WINAPI keeps the correct stdcall convention on 32-bit (a bare lambda would not).
static DWORD WINAPI EjectThread(LPVOID self) {
    Sleep(300);   // let the game thread finish the frame first
    FreeLibraryAndExitThread((HMODULE)self, 0);
    return 0;
}

static HRESULT WINAPI hkPresent(IDirect3DDevice9* dev, const RECT* a,
                                const RECT* b, HWND c, const RGNDATA* d) {
    if (g_die) {
        g_die = false;
        MH_DisableHook(MH_ALL_HOOKS); MH_Uninitialize();
        KillImGui();
        CloseHandle(CreateThread(nullptr, 0, EjectThread, g_self, 0, nullptr));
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
void RequestUnload() { g_die = true; }

void Attach() {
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

void Detach() { /* teardown runs via hkPresent die-request */ }
} // namespace dx9

void dx9_RequestUnload() { dx9::RequestUnload(); }
EOF

# ---- arctic_menu: add missing includes, proper if-blocks ----
w src/arctic_menu.cpp <<'EOF'
#include "arctic_menu.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstring>
#include "imgui.h"
#include "source_bridge.h"
#include "game_adapter.h"
#include "trainer_state.h"
#include "unload_hook.h"

namespace menu {
static bool s_show = false;
bool Visible() { return s_show; }
void Toggle()  { s_show = !s_show; }

static void ApplyTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 6.0f; st.FrameRounding = 4.0f; st.GrabRounding = 4.0f;
    ImVec4* c = st.Colors;
    c[ImGuiCol_WindowBg]     = {0.055f,0.078f,0.137f,0.97f};
    c[ImGuiCol_ChildBg]      = {0.082f,0.110f,0.176f,0.90f};
    c[ImGuiCol_TitleBg]      = {0.045f,0.062f,0.115f,1.00f};
    c[ImGuiCol_Header]       = {0.16f,0.45f,0.95f,0.35f};
    c[ImGuiCol_CheckMark]    = {0.55f,0.75f,1.00f,1.00f};
    c[ImGuiCol_SliderGrab]   = {0.16f,0.45f,0.95f,0.90f};
    c[ImGuiCol_TextDisabled] = {0.42f,0.44f,0.47f,1.00f};
    c[ImGuiCol_Text]         = {0.93f,0.95f,0.97f,1.00f};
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

    static bool insHeld = false, endHeld = false;
    bool ins = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
    bool end = (GetAsyncKeyState(VK_END)    & 0x8000) != 0;
    if (ins && !insHeld) Toggle();
    if (end && !endHeld) dx9_RequestUnload();
    insHeld = ins; endHeld = end;

    Watermark();
    state::TickAutosave();
    if (!s_show) return;

    static bool themed = false;
    if (!themed) { ApplyTheme(); themed = true; }

    ImGui::SetNextWindowSize({460, 400}, ImGuiCond_FirstUseEver);
    ImGui::Begin("ARCTIC :: L4D2 In-Game###arctic", nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

    static char q[96] = "";
    ImGui::SetNextItemWidth(220);
    ImGui::InputTextWithHint("##filter", "filter features...", q, sizeof q);
    ImGui::SameLine();
    ImGui::TextDisabled("INSERT hide | END unload");
    ImGui::Separator();

    auto match = [&](const char* n) { return !q[0] || strstr(n, q) != nullptr; };

    ImGui::BeginChild("cards", {0,0}, ImGuiChildFlags_None);

    if (match("Enable Cheats"))
        if (ImGui::Checkbox("Enable Cheats (Master Gate)", &S.master))
            state::Touch();

    ImGui::Spacing();
    if (ImGui::CollapsingHeader("Gameplay", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (match("God")) DepToggle("God mode", &S.god, S.master);
        if (match("Noclip")) {
            ImGui::BeginDisabled(!S.master);
            if (ImGui::Checkbox("Noclip", &S.noclip) && S.noclip) {
                game::EnsureCheats(true);
                bridge::Send(game::NOCLIP);
            }
            ImGui::EndDisabled();
        }
        if (match("Infinite ammo")) {
            ImGui::BeginDisabled(!S.master);
            if (ImGui::Checkbox("Infinite ammo (clip+reserve)", &S.infAmmo)) {
                game::EnsureCheats(true);
                bridge::Send(S.infAmmo ? "sv_infinite_ammo 1" : "sv_infinite_ammo 2");
            }
            ImGui::EndDisabled();
        }
        if (match("Game speed")) {
            ImGui::BeginDisabled(!S.master);
            if (ImGui::SliderFloat("Game speed", &S.timeScale, 0.5f, 2.0f, "%.2fx")) {
                game::EnsureCheats(true);
                bridge::SendFmt("host_timescale %.2f", S.timeScale);
            }
            ImGui::EndDisabled();
        }
    }
    if (ImGui::CollapsingHeader("Director / Spawns")) {
        auto btn = [&](const char* lbl, const char* cmd) {
            ImGui::BeginDisabled(!S.master);
            if (ImGui::Button(lbl, {-1,0})) {
                game::EnsureCheats(true);
                bridge::Send(cmd);
            }
            ImGui::EndDisabled();
        };
        if (match("Tank"))   btn("Spawn Tank", game::TANK);
        if (match("Witch"))  btn("Spawn Witch", game::WITCH);
        if (match("Horde"))  btn("Force Panic Horde", game::HORDE);
        if (match("Medkit")) btn("Give Medkit", game::MEDKIT);
        if (match("Pills"))  btn("Give Pills", game::PILLS);
    }
    if (ImGui::CollapsingHeader("View")) {
        if (match("Third person"))
            if (ImGui::Checkbox("Third-person shoulder cam", &S.thirdPerson))
                bridge::Send(S.thirdPerson ? game::TP3RD : game::FP1ST);
    }
    if (ImGui::CollapsingHeader("Appearance")) {
        ImGui::Checkbox("Show watermark", &S.watermark);
        if (ImGui::ColorEdit3("Accent", S.accent,
                ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel))
            state::Touch();
    }

    ImGui::EndChild();
    ImGui::End();
}
} // namespace menu
EOF

# ---- loader: mingw-safe wide-char code, -municode entry ----
w loader/loader_main.cpp <<'EOF'
// Arctic loader - remote LoadLibraryW injection (Arctic-Icarus loader contract).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cwchar>

static DWORD FindPid(const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do { if (_wcsicmp(pe.szExeFile, exe) == 0) { pid = pe.th32ProcessID; break; } }
        while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

int wmain(int argc, wchar_t** argv) {
    const wchar_t* exe = argc > 1 ? argv[1] : L"left4dead2.exe";
    DWORD pid = FindPid(exe);
    if (!pid) { fwprintf(stderr, L"[arctic] %s not running - launch the game first.\n", exe); return 1; }

    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION |
                           PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
                           PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!h) { fwprintf(stderr, L"[arctic] OpenProcess failed - run as admin?\n"); return 2; }

    BOOL wow = FALSE; IsWow64Process(h, &wow);
    const wchar_t* arch = wow ? L"win32" : L"win64";

    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    wchar_t dir[MAX_PATH];
    wcsncpy(dir, self, MAX_PATH);
    dir[MAX_PATH - 1] = 0;
    wchar_t* s = dir + wcslen(dir);
    while (s > dir && *s != L'\\') --s;
    *s = 0;                                  // ...\dist

    wchar_t dll[MAX_PATH];
    swprintf(dll, MAX_PATH, L"%s\\%s L4D2InGame.dll", dir, arch);
    if (GetFileAttributesW(dll) == INVALID_FILE_ATTRIBUTES) {
        fwprintf(stderr, L"[arctic] missing %s\n", dll);
        CloseHandle(h); return 3;
    }
    fwprintf(stdout, L"[arctic] pid=%lu -> %s\n", pid, dll);

    SIZE_T bytes = (wcslen(dll) + 1) * sizeof(wchar_t);
    void* mem = VirtualAllocEx(h, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!mem || !WriteProcessMemory(h, mem, dll, bytes, nullptr)) {
        fwprintf(stderr, L"[arctic] write failed\n"); CloseHandle(h); return 4;
    }
    auto pLoad = (LPTHREAD_START_ROUTINE)GetProcAddress(
        GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HANDLE th = CreateRemoteThread(h, nullptr, 0, pLoad, mem, 0, nullptr);
    if (!th) { fwprintf(stderr, L"[arctic] remote thread failed\n"); CloseHandle(h); return 5; }
    WaitForSingleObject(th, 8000);
    DWORD base = 0; GetExitCodeThread(th, &base);
    CloseHandle(th); VirtualFreeEx(h, mem, 0, MEM_RELEASE); CloseHandle(h);
    if (!base) { fwprintf(stderr, L"[arctic] LoadLibrary returned 0\n"); return 6; }
    fwprintf(stdout, L"[arctic] injected @ 0x%08lX  |  INSERT = menu, END = unload\n", base);
    return 0;
}
EOF

echo "==> All fixes applied. Rebuild with: ./build.sh"