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
