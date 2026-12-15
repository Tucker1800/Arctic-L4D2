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
#include "features/esp.h"

// v1.90.4 does not surface this declaration to gcc - declare it manually
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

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
        esp::Draw();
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
