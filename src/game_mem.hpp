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
