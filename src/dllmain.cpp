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
