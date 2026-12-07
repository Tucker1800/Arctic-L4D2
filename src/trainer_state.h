#pragma once
namespace state {
struct Flags {
    bool  master      = false;
    bool  god         = false;
    bool  noclip      = false;
    bool  infAmmo     = false;
    bool  thirdPerson = false;
    bool  panicForever= false;
    float timeScale   = 1.00f;
    float fov         = 90.f;
    float gravity     = 600.f;
    int   commonLimit = 30;
    int   specialGap  = 45;
    int   spawnCat    = 0;
    bool  watermark   = true;
    float accent[3]   = {0.96f, 0.08f, 0.43f};
    bool  memFeatures = false;
    char  profile[64] = "default";
};
Flags& Inst();
void Touch();
void TickAutosave();
void LoadFromDisk();
} // namespace state
