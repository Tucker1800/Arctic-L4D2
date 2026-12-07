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
