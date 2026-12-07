#pragma once
namespace game {
    void EnsureCheats(bool on);

    // core
    inline constexpr const char* GOD_ON   = "god 1";
    inline constexpr const char* GOD_OFF  = "god 0";
    inline constexpr const char* NOCLIP   = "noclip";
    inline constexpr const char* AMMO_INF = "sv_infinite_ammo 1";
    inline constexpr const char* AMMO_RES = "sv_infinite_ammo 2";
    inline constexpr const char* HORDE    = "director_force_panic_event";

    // survivor support
    inline constexpr const char* HEAL      = "give health";
    inline constexpr const char* AMMO_GIVE = "give ammo";
    inline constexpr const char* DEFIB     = "give defibrillator";

    // teleports (director)
    inline constexpr const char* TP_CHECKPOINT = "warp_all_survivors_to_checkpoint";
    inline constexpr const char* TP_START      = "warp_all_survivors_to_start";
    inline constexpr const char* TP_FINALE     = "warp_all_survivors_to_finale";

    // view
    inline constexpr const char* TP3RD = "thirdpersonshoulder";
    inline constexpr const char* FP1ST = "firstperson";

    // upgrades
    inline constexpr const char* UPG_LASER = "upgrade_add laser_sight";
    inline constexpr const char* UPG_INC   = "upgrade_add incendiary_ammo";
    inline constexpr const char* UPG_EXP   = "upgrade_add explosive_ammo";

    // spawn helpers
    inline constexpr const char* SPAWN_TANK    = "z_spawn tank";
    inline constexpr const char* SPAWN_WITCH   = "z_spawn witch";
    inline constexpr const char* SPAWN_BOOMER  = "z_spawn boomer";
    inline constexpr const char* SPAWN_SMOKER  = "z_spawn smoker";
    inline constexpr const char* SPAWN_HUNTER  = "z_spawn hunter";
    inline constexpr const char* SPAWN_CHARGER = "z_spawn charger";
    inline constexpr const char* SPAWN_SPITTER = "z_spawn spitter";
    inline constexpr const char* SPAWN_JOCKEY  = "z_spawn jockey";

    // give-prefixed names
    inline constexpr const char* GIVE = "give ";
}
