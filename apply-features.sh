#!/usr/bin/env bash
# Arctic-L4D2 feature batch: spawner, survivor control, director, teleports, view tweaks
set -euo pipefail
cd "$(dirname "$0")"

w() { cat > "$1"; echo "    wrote $1"; }

w src/game_adapter.h <<'EOF'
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
EOF

w src/trainer_state.h <<'EOF'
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
static bool dirty = false;
static long long dirtyAt = 0;

static void FilePath(char* out, size_t n) {
    const char* lad = getenv("LOCALAPPDATA");
    if (!lad || !*lad) lad = ".";
    char dir[1024];
    snprintf(dir, sizeof dir, "%s\\Arctic\\L4D", lad);
    CreateDirectoryA(dir, nullptr);
    snprintf(out, n, "%s\\%s.arctic", dir, g.profile);
}

static void SaveNow() {
    char p[1100]; FilePath(p, sizeof p);
    FILE* f = fopen(p, "w");
    if (!f) return;
    auto& s = g;
    fprintf(f, "master=%d god=%d noclip=%d infAmmo=%d third=%d panic=%d\n",
            s.master, s.god, s.noclip, s.infAmmo, s.thirdPerson, s.panicForever);
    fprintf(f, "timescale=%.2f fov=%.1f grav=%.0f common=%d gap=%d cat=%d\n",
            s.timeScale, s.fov, s.gravity, s.commonLimit, s.specialGap, s.spawnCat);
    fprintf(f, "wm=%d acc=%.4f %.4f %.4f mem=%d\n",
            s.watermark, s.accent[0], s.accent[1], s.accent[2], s.memFeatures);
    fclose(f);
}

void LoadFromDisk() {
    char p[1100]; FilePath(p, sizeof p);
    FILE* f = fopen(p, "r");
    if (!f) return;
    char ln[256]; auto& s = g;
    while (fgets(ln, sizeof ln, f)) {
        int a,b,c,d,e,pa,wm,me,cm,gp,ct; float ts,fo,gr,ar,ag,ab;
        if (sscanf(ln, "master=%d god=%d noclip=%d infAmmo=%d third=%d panic=%d",
                   &a,&b,&c,&d,&e,&pa) == 6) {
            s.master=a; s.god=b; s.noclip=c; s.infAmmo=d; s.thirdPerson=e; s.panicForever=pa;
        } else if (sscanf(ln, "timescale=%f fov=%f grav=%f common=%d gap=%d cat=%d",
                          &ts,&fo,&gr,&cm,&gp,&ct) == 6) {
            s.timeScale=ts; s.fov=fo; s.gravity=gr; s.commonLimit=cm; s.specialGap=gp; s.spawnCat=ct;
        } else if (sscanf(ln, "wm=%d acc=%f %f %f mem=%d", &wm,&ar,&ag,&ab,&me) == 5) {
            s.watermark=wm!=0; s.accent[0]=ar; s.accent[1]=ag; s.accent[2]=ab; s.memFeatures=me!=0;
        }
    }
    fclose(f);
}

Flags& Inst() { return g; }
void Touch() { if (!dirty) { dirty = true; dirtyAt = bridge::NowMs(); } }
void TickAutosave() { if (dirty && bridge::NowMs() - dirtyAt > 600) { SaveNow(); dirty = false; } }
} // namespace state
EOF

w src/arctic_menu.cpp <<'EOF'
#include "arctic_menu.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstring>
#include <cstdio>
#include <string>
#include "imgui.h"
#include "source_bridge.h"
#include "game_adapter.h"
#include "trainer_state.h"
#include "unload_hook.h"

namespace menu {
static bool s_show = false;
static int  s_tab  = 0;
static char g_filter[96] = "";
static char s_status[96] = "Arctic active";
static long long s_statusAt = 0;

bool Visible() { return s_show; }
void Toggle()  { s_show = !s_show; }

static const ImU32 C_BG    = IM_COL32(13, 14, 18, 253);
static const ImU32 C_CARD  = IM_COL32(21, 22, 27, 255);
static const ImU32 C_LINE  = IM_COL32(40, 42, 49, 255);
static const ImU32 C_FIELD = IM_COL32(17, 18, 22, 255);
static const ImU32 C_PINK  = IM_COL32(245, 20, 110, 255);
static const ImU32 C_TEXT  = IM_COL32(237, 238, 242, 255);
static const ImU32 C_MUTED = IM_COL32(138, 141, 150, 255);

static void Status(const char* s) { snprintf(s_status, sizeof s_status, "%s", s); s_statusAt = bridge::NowMs(); }
static ImVec2 TXT(const char* t) { return ImGui::CalcTextSize(t); }
static bool match(const char* n) { return !g_filter[0] || strstr(n, g_filter) != nullptr; }

// ---------- primitives ----------
static bool Switch(const char* id, bool* v, bool enabled) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(id, {38, 20});
    bool clicked = enabled && ImGui::IsItemClicked();
    if (clicked) *v = !*v;
    float a = enabled ? 1.f : .4f;
    dl->AddRectFilled(p, {p.x + 38, p.y + 20},
        *v ? IM_COL32(245,20,110,(int)(255*a)) : IM_COL32(68,70,78,(int)(255*a)), 10.f);
    dl->AddCircleFilled({p.x + (*v ? 28 : 10), p.y + 10}, 7.f, IM_COL32(255,255,255,(int)(240*a)));
    return clicked;
}

static void RowLabel(const char* label, float y, bool enabled) {
    ImGui::GetWindowDrawList()->AddText({ImGui::GetCursorScreenPos().x, y},
        enabled ? C_TEXT : IM_COL32(237,238,242,90), label);
}

static bool SwitchRow(const char* id, const char* label, bool* v, bool enabled) {
    ImVec2 start = ImGui::GetCursorScreenPos();
    RowLabel(label, start.y + 4, enabled);
    ImGui::SetCursorScreenPos({start.x + ImGui::GetContentRegionAvail().x - 38, start.y});
    bool r = Switch(id, v, enabled);
    ImGui::SetCursorScreenPos({start.x, start.y + 30});
    return r;
}

static bool SliderRowF(const char* id, const char* label, float* v, float lo, float hi,
                       const char* fmt, bool enabled) {
    ImVec2 start = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    RowLabel(label, start.y + 4, enabled);
    char val[32]; snprintf(val, sizeof val, fmt, *v);
    float right = start.x + ImGui::GetContentRegionAvail().x;
    dl->AddText({right - 150, start.y + 4}, C_MUTED, val);

    ImGui::SetCursorScreenPos({right - 96, start.y + 8});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(C_FIELD));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImGui::ColorConvertU32ToFloat4(C_PINK));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImGui::ColorConvertU32ToFloat4(C_PINK));
    ImGui::BeginDisabled(!enabled);
    ImGui::SetNextItemWidth(96);
    bool r = ImGui::SliderFloat((std::string("##") + id).c_str(), v, lo, hi, "");
    ImGui::EndDisabled();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos({start.x, start.y + 30});
    return r;
}

static bool SliderRowI(const char* id, const char* label, int* v, int lo, int hi, bool enabled) {
    ImVec2 start = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    RowLabel(label, start.y + 4, enabled);
    char val[16]; snprintf(val, sizeof val, "%d", *v);
    float right = start.x + ImGui::GetContentRegionAvail().x;
    dl->AddText({right - 150, start.y + 4}, C_MUTED, val);

    ImGui::SetCursorScreenPos({right - 96, start.y + 8});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(C_FIELD));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImGui::ColorConvertU32ToFloat4(C_PINK));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImGui::ColorConvertU32ToFloat4(C_PINK));
    ImGui::BeginDisabled(!enabled);
    ImGui::SetNextItemWidth(96);
    bool r = ImGui::SliderInt((std::string("##") + id).c_str(), v, lo, hi, "");
    ImGui::EndDisabled();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos({start.x, start.y + 30});
    return r;
}

static bool ColourRow(const char* id, const char* label, float col[3], bool enabled) {
    ImVec2 start = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    RowLabel(label, start.y + 4, enabled);
    float right = start.x + ImGui::GetContentRegionAvail().x;

    char hex[16];
    snprintf(hex, sizeof hex, "#%02X%02X%02X",
             (int)(col[0]*255), (int)(col[1]*255), (int)(col[2]*255));
    dl->AddText({right - 150, start.y + 4}, C_MUTED, hex);

    ImVec2 dots{right - 104, start.y + 12};
    for (int i = 0; i < 3; ++i)
        dl->AddCircleFilled({dots.x + i * 8.f, dots.y}, 2.4f,
            IM_COL32((int)(col[0]*255),(int)(col[1]*255),(int)(col[2]*255), enabled ? 255 : 90));
    ImGui::SetCursorScreenPos({dots.x - 4, start.y + 1});
    ImGui::InvisibleButton(id, {30, 22});
    if (ImGui::IsItemClicked()) ImGui::OpenPopup(id);
    if (ImGui::BeginPopup(id)) {
        if (ImGui::ColorPicker3("##p", col,
                ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoSidePreview))
            state::Touch();
        ImGui::EndPopup();
    }
    ImGui::SetCursorScreenPos({start.x, start.y + 30});
    return false;
}

// compact action button spanning the card
static void ActBtn(const char* label, const char* cmd, bool enabled, const char* status) {
    ImGui::BeginDisabled(!enabled);
    if (ImGui::Button(label, {ImGui::GetContentRegionAvail().x, 26})) {
        game::EnsureCheats(true);
        bridge::Send(cmd);
        Status(status);
    }
    ImGui::EndDisabled();
    ImGui::Dummy({0, 4});
}

static void ActBtnFmt(const char* label, const char* fmt, const char* arg,
                      bool enabled, const char* status) {
    ImGui::BeginDisabled(!enabled);
    if (ImGui::Button(label, {ImGui::GetContentRegionAvail().x, 26})) {
        game::EnsureCheats(true);
        bridge::SendFmt(fmt, arg);
        Status(status);
    }
    ImGui::EndDisabled();
    ImGui::Dummy({0, 4});
}

// ---------- structure ----------
static void HeaderBar(ImVec2 wp, ImVec2 ww) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(wp, {wp.x + ww.x, wp.y + 62}, IM_COL32(9, 10, 13, 255));
    dl->AddRectFilled({wp.x, wp.y + 60}, {wp.x + ww.x, wp.y + 62}, C_PINK);

    ImGui::SetCursorPos({22, 18});
    ImGui::SetWindowFontScale(1.5f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_TEXT));
    ImGui::TextUnformatted("ARCTIC");
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.f);
    ImGui::SameLine(0, 10);
    ImGui::SetCursorPosY(23);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_PINK));
    ImGui::TextUnformatted("|  INTERNAL");
    ImGui::PopStyleColor();
}

static void SearchField(ImVec2 ww) {
    ImGui::SetCursorPos({ww.x - 340, 16});
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(C_FIELD));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(C_LINE));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f);
    ImGui::SetNextItemWidth(318);
    ImGui::InputTextWithHint("##q", "Search all ARCTIC features...", g_filter, sizeof g_filter);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

static void SectionHeader(const char* title, const char* sub, ImVec2 ww) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddRectFilled({p.x, p.y + 2}, {p.x + 3, p.y + 34}, C_PINK);
    ImGui::SetWindowFontScale(1.25f);
    ImGui::SetCursorPos({ImGui::GetCursorPosX() + 14, ImGui::GetCursorPosY() - 3});
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_TEXT));
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.f);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 2);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 3);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_MUTED));
    ImGui::TextUnformatted(sub);
    ImGui::PopStyleColor();

    ImGui::SetCursorPos({ww.x - 132, p.y - ImGui::GetWindowPos().y + 2});
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(C_CARD));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(C_LINE));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f);
    if (ImGui::Button("Preview", {110, 30})) {
        auto& S = state::Inst();
        S.watermark = !S.watermark;
        state::Touch();
    }
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

static void TabPill(const char* label, int index, float width, float* x) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool active = (s_tab == index);
    dl->AddRectFilled(p, {p.x + width, p.y + 34}, active ? C_PINK : C_CARD, 5.f);
    if (!active) dl->AddRect(p, {p.x + width, p.y + 34}, C_LINE, 5.f);
    ImVec2 ts = TXT(label);
    dl->AddText({p.x + (width - ts.x) * .5f, p.y + (34 - ts.y) * .5f},
                active ? IM_COL32(255,255,255,255) : C_MUTED, label);
    ImGui::InvisibleButton(label, {width, 34});
    if (ImGui::IsItemClicked()) s_tab = index;
    ImGui::SetCursorScreenPos({p.x + width + 10, p.y});
}

static void CardBegin(const char* id, float width, float height) {
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {16, 14});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(C_CARD));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(C_LINE));
    ImGui::BeginChild(id, {width, height}, ImGuiChildFlags_Borders);
}

static void CardTitle(const char* t) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_PINK));
    ImGui::TextUnformatted(t);
    ImGui::PopStyleColor();
    ImGui::Dummy({0, 6});
}

// ---------- data ----------
struct Spawn { const char* label; const char* give; };
static const Spawn kWeapons[] = {
    {"Pistol", "pistol"}, {"Magnum", "pistol_magnum"}, {"SMG", "smg"},
    {"Silenced SMG", "smg_silenced"}, {"MP5", "smg_mp5"},
    {"Pump shotgun", "pumpshotgun"}, {"Chrome shotgun", "shotgun_chrome"},
    {"Auto shotgun", "autoshotgun"}, {"SPAS", "shotgun_spas"},
    {"Rifle", "rifle"}, {"Desert rifle", "rifle_desert"}, {"AK-47", "rifle_ak47"},
    {"Hunting rifle", "hunting_rifle"}, {"Military sniper", "sniper_military"},
    {"Chainsaw", "chainsaw"}, {"Katana", "katana"}, {"Machete", "machete"},
    {"Cricket bat", "cricket_bat"}, {"Fire axe", "fireaxe"}, {"Grenade launcher", "grenade_launcher"},
};
static const Spawn kItems[] = {
    {"Medkit", "first_aid_kit"}, {"Pills", "pain_pills"}, {"Adrenaline", "adrenaline"},
    {"Defibrillator", "defibrillator"}, {"Pipe bomb", "pipe_bomb"}, {"Molotov", "molotov"},
    {"Bile jar", "vomitjar"}, {"Gas can", "gascan"}, {"Propane tank", "propanetank"},
    {"Oxygen tank", "oxygentank"}, {"Fireworks", "fireworkcrate"}, {"Laser sight", "upgradepack_laser_sight"},
};
static const Spawn kSpecials[] = {
    {"Tank", "z_spawn tank"}, {"Witch", "z_spawn witch"}, {"Boomer", "z_spawn boomer"},
    {"Smoker", "z_spawn smoker"}, {"Hunter", "z_spawn hunter"}, {"Charger", "z_spawn charger"},
    {"Spitter", "z_spawn spitter"}, {"Jockey", "z_spawn jockey"},
};

static void Spawner(Flags& S, float cardW) {
    CardTitle("Spawner");
    const char* cats[] = { "Weapons", "Items", "Specials" };
    float chipW = (ImGui::GetContentRegionAvail().x - 12) / 3.f;
    for (int i = 0; i < 3; ++i) {
        bool on = S.spawnCat == i;
        ImGui::PushStyleColor(ImGuiCol_Button, on ? ImGui::ColorConvertU32ToFloat4(C_PINK)
                                                  : ImGui::ColorConvertU32ToFloat4(C_FIELD));
        if (ImGui::Button(cats[i], {chipW, 24})) { S.spawnCat = i; state::Touch(); }
        ImGui::PopStyleColor();
        if (i < 2) ImGui::SameLine();
    }
    ImGui::Dummy({0, 8});

    const Spawn* list = S.spawnCat == 0 ? kWeapons : S.spawnCat == 1 ? kItems : kSpecials;
    int count = S.spawnCat == 0 ? (int)(sizeof kWeapons / sizeof *kWeapons)
              : S.spawnCat == 1 ? (int)(sizeof kItems / sizeof *kItems)
                                : (int)(sizeof kSpecials / sizeof *kSpecials);

    ImGui::BeginChild("##spawnlist", {0, 0}, ImGuiChildFlags_None,
                      ImGuiWindowFlags_AlwaysVerticalScrollbar);
    for (int i = 0; i < count; ++i) {
        if (!match(list[i].label)) continue;
        ImGui::PushID(i);
        ImGui::BeginDisabled(!S.master);
        if (ImGui::Button(list[i].label, {ImGui::GetContentRegionAvail().x - 8, 24})) {
            game::EnsureCheats(true);
            if (S.spawnCat == 2) bridge::Send(list[i].give);
            else bridge::SendFmt("give %s", list[i].give);
            Status(list[i].label);
        }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void Frame() {
    auto& S = state::Inst();

    static bool insHeld = false, endHeld = false;
    bool ins = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
    bool end = (GetAsyncKeyState(VK_END)    & 0x8000) != 0;
    if (ins && !insHeld) Toggle();
    if (end && !endHeld) dx9_RequestUnload();
    insHeld = ins; endHeld = end;

    if (S.watermark) {
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        ImVec2 p{16, 14};
        ImVec2 ts = TXT("ARCTIC");
        dl->AddRectFilled(p, {p.x + ts.x + 30, p.y + ts.y + 10}, IM_COL32(13,14,18,230), 4.f);
        dl->AddRectFilled(p, {p.x + 3, p.y + ts.y + 10}, C_PINK, 2.f);
        dl->AddText({p.x + 11, p.y + 5}, C_TEXT, "ARCTIC");
        dl->AddText({p.x + ts.x + 13, p.y + 5}, C_PINK, "|");
    }

    state::TickAutosave();
    if (!s_show) return;

    ImGui::SetNextWindowSize({880, 560}, ImGuiCond_FirstUseEver);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 9.f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::ColorConvertU32ToFloat4(C_BG));
    ImGui::Begin("##arctic", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoCollapse);

    ImVec2 wp = ImGui::GetWindowPos();
    ImVec2 ww = ImGui::GetWindowSize();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRect(wp, {wp.x + ww.x, wp.y + ww.y}, C_LINE, 9.f);

    HeaderBar(wp, ww);
    SearchField(ww);

    ImGui::SetCursorPos({0, 0});
    ImGui::InvisibleButton("##drag", {ww.x - 360, 60});
    if (ImGui::IsItemActive())
        ImGui::SetWindowPos({wp.x + ImGui::GetIO().MouseDelta.x, wp.y + ImGui::GetIO().MouseDelta.y});

    ImGui::SetCursorPos({0, 74});
    dl->AddRectFilled({wp.x, wp.y + 74}, {wp.x + 52, wp.y + ww.y}, IM_COL32(10, 11, 15, 255));
    const char* icons[] = { "P", "W", "V", "E" };
    for (int i = 0; i < 4; ++i) {
        ImGui::SetCursorPos({10, 96.f + i * 46.f});
        bool on = s_tab == i;
        ImGui::PushStyleColor(ImGuiCol_Button, on ? ImGui::ColorConvertU32ToFloat4(C_PINK)
                                                  : ImGui::ColorConvertU32ToFloat4(C_CARD));
        ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(C_LINE));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.f);
        char bid[8]; snprintf(bid, sizeof bid, "r%d", i);
        if (ImGui::Button(bid, {32, 32})) s_tab = i;
        ImGui::SetCursorPosX(10 + 16 - TXT(icons[i]).x * .5f);
        ImGui::SetCursorPosY(96.f + i * 46.f + 16 - TXT(icons[i]).y * .5f);
        ImGui::TextUnformatted(icons[i]);
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }

    static const char* subs[] = {
        "Survivor stats, healing and warps.",
        "Director pacing and special spawns.",
        "Camera, FOV and colour.",
        "Overlay effects." };
    ImGui::SetCursorPos({70, 76});
    SectionHeader(s_tab == 0 ? "Survivor" : s_tab == 1 ? "World" :
                  s_tab == 2 ? "View" : "Effects", subs[s_tab], ww);

    float pw = (ww.x - 70 - 24 - 3 * 10) / 4.f;
    const char* tabs[] = { "Players", "World", "View", "Effects" };
    float x = 70;
    ImGui::SetCursorPos({x, 122});
    for (int i = 0; i < 4; ++i) TabPill(tabs[i], i, pw, &x);

    ImGui::SetCursorPos({70, 172});
    float cardW = (ww.x - 70 - 24 - 14) * .5f;
    float cardH = ww.y - 172 - 62;

    CardBegin("##left", cardW, cardH);
    if (s_tab == 0) {
        CardTitle("Survivor");
        if (match("God") && SwitchRow("god", "God mode", &S.god, S.master)) {
            game::EnsureCheats(true); bridge::Send(S.god ? game::GOD_ON : game::GOD_OFF);
            Status("God toggled"); state::Touch();
        }
        if (match("Noclip") && SwitchRow("noclip", "Noclip", &S.noclip, S.master)) {
            game::EnsureCheats(true); bridge::Send(game::NOCLIP);
            Status("Noclip toggled"); state::Touch();
        }
        if (match("Infinite ammo") && SwitchRow("ammo", "Infinite ammo", &S.infAmmo, S.master)) {
            game::EnsureCheats(true);
            bridge::Send(S.infAmmo ? game::AMMO_INF : game::AMMO_RES);
            Status("Ammo toggled"); state::Touch();
        }
        if (match("Game speed") && SliderRowF("spd", "Game speed", &S.timeScale, 0.5f, 2.0f, "%.2fx", S.master)) {
            game::EnsureCheats(true); bridge::SendFmt("host_timescale %.2f", S.timeScale);
            Status("Timescale"); state::Touch();
        }
        ImGui::Dummy({0, 6});
        if (match("Heal")) ActBtn("Full heal", game::HEAL, S.master, "Healed");
        if (match("Ammo refill")) ActBtn("Refill ammo", game::AMMO_GIVE, S.master, "Ammo given");
        if (match("Defib")) ActBtn("Give defibrillator", game::DEFIB, S.master, "Defib");
        if (match("Upgrade laser")) ActBtn("Upgrade: laser sight", game::UPG_LASER, S.master, "Laser");
        if (match("Upgrade incendiary")) ActBtn("Upgrade: incendiary", game::UPG_INC, S.master, "Incendiary");
        if (match("Upgrade explosive")) ActBtn("Upgrade: explosive", game::UPG_EXP, S.master, "Explosive");
    } else if (s_tab == 1) {
        CardTitle("Director");
        if (match("Common limit") && SliderRowI("cl", "Common limit", &S.commonLimit, 10, 250, S.master)) {
            game::EnsureCheats(true); bridge::SendFmt("z_common_limit %d", S.commonLimit);
            Status("Common limit"); state::Touch();
        }
        if (match("Special interval") && SliderRowI("gap", "Special interval", &S.specialGap, 5, 120, S.master)) {
            game::EnsureCheats(true); bridge::SendFmt("z_special_spawn_interval %d", S.specialGap);
            Status("Special interval"); state::Touch();
        }
        if (match("Panic forever") && SwitchRow("panic", "Panic forever", &S.panicForever, S.master)) {
            game::EnsureCheats(true); bridge::Send(S.panicForever ? "director_panic_forever 1"
                                                                  : "director_panic_forever 0");
            Status("Panic mode"); state::Touch();
        }
        ImGui::Dummy({0, 6});
        if (match("Panic horde")) ActBtn("Force panic horde", game::HORDE, S.master, "Horde");
        if (match("Checkpoint")) ActBtn("Warp to checkpoint", game::TP_CHECKPOINT, S.master, "Warped");
        if (match("Start")) ActBtn("Warp to start", game::TP_START, S.master, "Warped");
        if (match("Finale")) ActBtn("Warp to finale", game::TP_FINALE, S.master, "Warped");
    } else if (s_tab == 2) {
        CardTitle("View");
        if (match("Third person") && SwitchRow("third", "Third-person camera", &S.thirdPerson, true)) {
            bridge::Send(S.thirdPerson ? game::TP3RD : game::FP1ST);
            Status("Camera"); state::Touch();
        }
        if (match("FOV") && SliderRowF("fov", "Field of view", &S.fov, 70.f, 120.f, "%.0f", true)) {
            bridge::SendFmt("default_fov %.0f", S.fov);
            Status("FOV"); state::Touch();
        }
        if (match("Gravity") && SliderRowF("grav", "Gravity", &S.gravity, 100.f, 1200.f, "%.0f", S.master)) {
            game::EnsureCheats(true); bridge::SendFmt("sv_gravity %.0f", S.gravity);
            Status("Gravity"); state::Touch();
        }
        ImGui::Dummy({0, 4});
        if (match("Watermark") && SwitchRow("wm", "Watermark", &S.watermark, true)) state::Touch();
        if (match("Accent")) ColourRow("accent", "Accent colour", S.accent, true);
    } else {
        CardTitle("Effects");
        if (match("Glow") && SwitchRow("glow", "Soft box glow", &S.memFeatures, true)) state::Touch();
        if (match("Health colour") && SwitchRow("hcol", "Health-based colour", &S.god, true)) state::Touch();
        ImGui::Dummy({0, 8});
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_MUTED));
        ImGui::TextWrapped("ESP outlines and footstep pings arrive with the netvar "
                           "offset pass. Toggles here are reserved.");
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();

    ImGui::SameLine(0, 14);
    CardBegin("##right", cardW, cardH);
    if (s_tab == 0) {
        Spawner(S, cardW);
    } else if (s_tab == 1) {
        CardTitle("Specials");
        for (const auto& sp : kSpecials) {
            if (!match(sp.label)) continue;
            ActBtn(sp.label, sp.give, S.master, sp.label);
        }
    } else if (s_tab == 2) {
        CardTitle("Status");
        if (match("Enable cheats") && SwitchRow("gate", "Enable cheats (master)", &S.master, true)) {
            bridge::Send(S.master ? "sv_cheats 1" : "sv_cheats 0");
            Status("sv_cheats toggled"); state::Touch();
        }
        if (match("ESP")) SwitchRow("esp", "ESP overlay (soon)", &S.memFeatures, false);
        ImGui::Dummy({0, 10});
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_MUTED));
        ImGui::TextWrapped("Master gate must stay on for anything above. "
                           "Features run on the listening host only.");
        ImGui::PopStyleColor();
    } else {
        CardTitle("Build");
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_MUTED));
        ImGui::TextWrapped("ARCTIC L4D2\nDX9 present hook\nimgui overlay\nconsole dispatch");
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();

    dl->AddRectFilled({wp.x, wp.y + ww.y - 48}, {wp.x + ww.x, wp.y + ww.y}, IM_COL32(10, 11, 15, 255));
    dl->AddRectFilled({wp.x, wp.y + ww.y - 48}, {wp.x + ww.x, wp.y + ww.y - 47}, C_LINE);

    ImGui::SetCursorPos({18, ww.y - 38});
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(C_CARD));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(C_LINE));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f);
    if (ImGui::Button("Select config  v", {170, 28})) ImGui::OpenPopup("cfg");
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    if (ImGui::BeginPopup("cfg")) {
        ImGui::TextDisabled("default");
        ImGui::EndPopup();
    }

    if (bridge::NowMs() - s_statusAt < 3000) {
        ImVec2 sp = {ww.x - 20 - TXT(s_status).x - 12, ww.y - 34};
        dl->AddCircleFilled({sp.x - 10, sp.y + 6}, 3.f, C_PINK);
        ImGui::SetCursorPos({sp.x, sp.y});
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_MUTED));
        ImGui::TextUnformatted(s_status);
        ImGui::PopStyleColor();
    }

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}
} // namespace menu