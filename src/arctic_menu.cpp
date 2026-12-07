#include "arctic_menu.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstring>
#include <cstdio>
#include "imgui.h"
#include "source_bridge.h"
#include "game_adapter.h"
#include "trainer_state.h"
#include "unload_hook.h"

namespace menu {
static bool s_show = false;
static int  s_tab  = 0;
static char s_status[96] = "Arctic active";
static long long s_statusAt = 0;

bool Visible() { return s_show; }
void Toggle()  { s_show = !s_show; }

// ---------- palette ----------
static const ImU32 C_BG     = IM_COL32(13, 14, 18, 253);
static const ImU32 C_CARD   = IM_COL32(21, 22, 27, 255);
static const ImU32 C_LINE   = IM_COL32(40, 42, 49, 255);
static const ImU32 C_FIELD  = IM_COL32(17, 18, 22, 255);
static const ImU32 C_PINK   = IM_COL32(245, 20, 110, 255);
static const ImU32 C_TEXT   = IM_COL32(237, 238, 242, 255);
static const ImU32 C_MUTED  = IM_COL32(138, 141, 150, 255);
static const ImU32 C_SW_OFF = IM_COL32(68, 70, 78, 255);

static void Status(const char* s) { snprintf(s_status, sizeof s_status, "%s", s); s_statusAt = bridge::NowMs(); }
static ImVec2 TXT(const char* t) { return ImGui::CalcTextSize(t); }

// ---------- header helpers ----------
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

static void SearchField(ImVec2 wp, ImVec2 ww) {
    ImGui::SetCursorPos({ww.x - 340, 16});
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(C_FIELD));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(C_LINE));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f);
    static char q[96] = "";
    ImGui::SetNextItemWidth(318);
    ImGui::InputTextWithHint("##q", "Search all ARCTIC features...", q, sizeof q);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

// ---------- widgets ----------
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
    ImGui::GetWindowDrawList()->AddText(
        {ImGui::GetCursorScreenPos().x, y},
        enabled ? C_TEXT : IM_COL32(237,238,242,90), label);
}

// label left + switch right
static bool SwitchRow(const char* id, const char* label, bool* v, bool enabled) {
    ImVec2 start = ImGui::GetCursorScreenPos();
    RowLabel(label, start.y + 4, enabled);
    ImGui::SetCursorScreenPos({start.x + ImGui::GetContentRegionAvail().x - 38, start.y});
    bool r = Switch(id, v, enabled);
    ImGui::SetCursorScreenPos({start.x, start.y + 30});
    return r;
}

// label + hex + three dots + switch (the Arctic colour row)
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
    bool open = ImGui::IsItemClicked();
    if (open) ImGui::OpenPopup(id);
    if (ImGui::BeginPopup(id)) {
        if (ImGui::ColorPicker3("##p", col,
                ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoSidePreview))
            state::Touch();
        ImGui::EndPopup();
    }
    ImGui::SetCursorScreenPos({right - 38, start.y});
    bool r = Switch((std::string(id) + "sw").c_str(), &enabled, enabled);
    ImGui::SetCursorScreenPos({start.x, start.y + 30});
    return r;
}

// label + value + slider
static bool SliderRow(const char* id, const char* label, float* v, float lo,
                      float hi, const char* fmt, bool enabled) {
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

// ---------- structural widgets ----------
static void SectionHeader(const char* title, const char* sub, ImVec2 ww) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddRectFilled({p.x, p.y + 2}, {p.x + 3, p.y + 34}, C_PINK);
    dl->AddText({p.x + 14, p.y}, C_TEXT, title);
    ImGui::SetWindowFontScale(1.25f);
    ImGui::SetCursorPos({ImGui::GetCursorPosX() + 14, ImGui::GetCursorPosY() - 3});
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_TEXT));
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.f);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 2);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() - 14 + 17);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_MUTED));
    ImGui::TextUnformatted(sub);
    ImGui::PopStyleColor();

    // preview button (top right)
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
    ImU32 bg = active ? C_PINK : C_CARD;
    ImU32 txt = active ? IM_COL32(255,255,255,255) : C_MUTED;

    dl->AddRectFilled(p, {p.x + width, p.y + 34}, bg, 5.f);
    if (!active) dl->AddRect(p, {p.x + width, p.y + 34}, C_LINE, 5.f);
    ImVec2 ts = TXT(label);
    dl->AddText({p.x + (width - ts.x) * .5f, p.y + (34 - ts.y) * .5f}, txt, label);

    ImGui::InvisibleButton(label, {width, 34});
    if (ImGui::IsItemClicked()) s_tab = index;
    ImGui::SetCursorScreenPos({p.x + width + 10, p.y});
}

static bool CardBegin(const char* id, float width, float height) {
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {16, 14});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(C_CARD));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(C_LINE));
    ImGui::BeginChild(id, {width, height}, ImGuiChildFlags_Borders);
    return true;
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
    SearchField(wp, ww);

    // drag strip (header, excluding search/close zones)
    ImGui::SetCursorPos({0, 0});
    ImGui::InvisibleButton("##drag", {ww.x - 360, 60});
    if (ImGui::IsItemActive())
        ImGui::SetWindowPos({wp.x + ImGui::GetIO().MouseDelta.x, wp.y + ImGui::GetIO().MouseDelta.y});

    // left icon rail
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

    // section header + tabs
    ImGui::SetCursorPos({70, 76});
    SectionHeader("Visuals", "Model tint, lighting and overlays.", {ww.x, ww.y});

    ImGui::SetCursorPos({70, 122});
    float pw = (ww.x - 70 - 24 - 3 * 10) / 4.f;
    const char* tabs[] = { "Players", "World", "View", "Effects" };
    float x = 70;
    ImGui::SetCursorPos({x, 122});
    for (int i = 0; i < 4; ++i) { TabPill(tabs[i], i, pw, &x); }

    // body
    ImGui::SetCursorPos({70, 172});
    float cardW = (ww.x - 70 - 24 - 14) * .5f;
    float cardH = ww.y - 172 - 62;
    static char qbuf[96];
    auto match = [&](const char* n) { return !qbuf[0] || strstr(n, qbuf) != nullptr; };

    // left card
    CardBegin("##left", cardW, cardH);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_PINK));
    ImGui::TextUnformatted(s_tab == 0 ? "Survivor" : s_tab == 1 ? "Director" :
                           s_tab == 2 ? "View" : "Effects");
    ImGui::PopStyleColor();
    ImGui::Dummy({0, 8});

    if (s_tab == 0) {
        if (match("God")) {
            if (SwitchRow("god", "God mode", &S.god, S.master)) {
                game::EnsureCheats(true); bridge::Send(S.god ? game::GOD_ON : game::GOD_OFF);
                Status("God toggled"); state::Touch();
            }
        }
        if (match("Noclip")) {
            if (SwitchRow("noclip", "Noclip", &S.noclip, S.master)) {
                game::EnsureCheats(true); bridge::Send(game::NOCLIP);
                Status("Noclip toggled"); state::Touch();
            }
        }
        if (match("ammo")) {
            if (SwitchRow("ammo", "Infinite ammo", &S.infAmmo, S.master)) {
                game::EnsureCheats(true);
                bridge::Send(S.infAmmo ? game::AMMO_INF : "sv_infinite_ammo 2");
                Status("Ammo toggled"); state::Touch();
            }
        }
        if (match("speed")) {
            if (SliderRow("spd", "Game speed", &S.timeScale, 0.5f, 2.0f, "%.2fx", S.master)) {
                game::EnsureCheats(true); bridge::SendFmt("host_timescale %.2f", S.timeScale);
                Status("Timescale"); state::Touch();
            }
        }
    } else if (s_tab == 1) {
        auto action = [&](const char* id, const char* label, const char* cmd) {
            if (!match(label)) return;
            ImGui::SetCursorScreenPos({ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y});
            if (ImGui::Button(label, {ImGui::GetContentRegionAvail().x, 28})) {
                game::EnsureCheats(true); bridge::Send(cmd); Status(label);
            }
            ImGui::Dummy({0, 6});
        };
        action("tank",  "Spawn tank",        game::TANK);
        action("witch", "Spawn witch",       game::WITCH);
        action("horde", "Force panic horde", game::HORDE);
        action("med",   "Give medkit",       game::MEDKIT);
        action("pills", "Give pills",        game::PILLS);
    } else if (s_tab == 2) {
        if (match("third")) {
            if (SwitchRow("third", "Third-person camera", &S.thirdPerson, true)) {
                bridge::Send(S.thirdPerson ? game::TP3RD : game::FP1ST);
                Status("Camera"); state::Touch();
            }
        }
        if (match("watermark")) {
            if (SwitchRow("wm", "Watermark", &S.watermark, true)) state::Touch();
        }
        if (match("accent")) {
            ColourRow("accent", "Accent colour", S.accent, true);
        }
    } else {
        if (match("theme")) {
            ImGui::Button("Match theme menu", {ImGui::GetContentRegionAvail().x, 28});
            ImGui::Dummy({0, 6});
        }
        if (match("glow")) {
            if (SwitchRow("glow", "Soft box glow", &S.infAmmo, true)) {}
        }
        if (match("health")) {
            if (SwitchRow("health", "Health-based colour", &S.god, true)) {}
        }
    }
    ImGui::EndChild();

    // right card
    ImGui::SameLine(0, 14);
    CardBegin("##right", cardW, cardH);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_PINK));
    ImGui::TextUnformatted("Status");
    ImGui::PopStyleColor();
    ImGui::Dummy({0, 8});
    if (match("gate")) {
        if (SwitchRow("gate", "Enable cheats (master)", &S.master, true)) {
            bridge::Send(S.master ? "sv_cheats 1" : "sv_cheats 0");
            Status("sv_cheats toggled"); state::Touch();
        }
    }
    if (match("esp")) {
        ImGui::Dummy({0, 6});
        SwitchRow("esp", "ESP overlay (soon)", &S.memFeatures, false);
    }
    ImGui::Dummy({0, 10});
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(C_MUTED));
    ImGui::TextWrapped("Footstep pings and survivor outlines land here once the "
                       "offset audit in docs/BUILD-OFFSETS.md is validated.");
    ImGui::PopStyleColor();
    ImGui::EndChild();

    // footer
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
        ImGui::TextDisabled("default.arctic");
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