// Exported heartbeat - future external diagnostics, mirrors ICARUS exports idea.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "trainer_state.h"
#include "source_bridge.h"

extern "C" __declspec(dllexport) int  __cdecl Arctic_IsAlive()   { return bridge::IsReady(); }
extern "C" __declspec(dllexport) void __cdecl Arctic_Send(const char* c) { bridge::Send(c); }
