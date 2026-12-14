#include "menu.h"
#include "imgui.h"
#include "shared/src/ArcticUiControls.hpp"
#include "shared/src/Watermark.h"
#include "shared/src/PanelLayout.hpp"
#include "shared/src/ColourSurface.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace preview {
namespace {

struct Settings {
    bool master = false, god = false, noclip = false, ammo = false;
    bool shoulder = false, watermark = true, showFps = false;
    bool esp = false;
    bool boxes = true, names = true, health = true;
    float speed = 1.0f, fov = 90.0f, range = 100.0f, opacity = 1.0f;
    int overlay = 1, camera = 0, difficulty = 1;
    std::array<float, 3> accent{1.0f, 0.0f, 0.4f};
    appearance::Options surface;
};

struct Profile {
    std::string name;
    Settings settings;
    std::optional<Settings> backup;
};

struct Preview {
    Settings settings;
    std::vector<Profile> profiles{{"Default", {}}, {"Co-op", {}}};
    int selected = 0, startup = 0, page = 0;
    bool menuVisible = true;
    char name[48] = {};
    char filter[96] = {};
    char search[96] = {};
    int activeProfile = -1;
    std::string status, lastAction;
    std::array<arctic_panels::Pair, 4> panels;
};

constexpr const char* pages[] = {"Gameplay", "Director / Spawns", "Visuals", "Settings"};

ImVec4 Color(int r, int g, int b)
{
    return {r / 255.0f, g / 255.0f, b / 255.0f, 1};
}

bool Matches(const char* label, const char* query)
{
    std::string text(label), search(query);
    const auto lower = [](unsigned char c) { return static_cast<char>(std::tolower(c)); };
    std::transform(text.begin(), text.end(), text.begin(), lower);
    std::transform(search.begin(), search.end(), search.begin(), lower);
    return text.find(search) != std::string::npos;
}

ImFont* titleFont = nullptr;

void Toggle(const char* label, bool& value, const char* filter)
{
    if (!Matches(label, filter))
        return;
    ImGui::AlignTextToFramePadding();
    const auto row = ImGui::GetCursorScreenPos();
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    ImGui::PushID(label);
    const float scale = arctic_controls::scale;
    const float height = arctic_controls::Grid(ui::TOGGLE_H);
    arctic_ui::Toggle("##switch", arctic_controls::SwitchAt(row.y + (ImGui::GetFrameHeight() - height) * .5f),
                      &value, scale);
    ImGui::PopID();
}

void Slider(const char* label, float& value, float min, float max, const char* format, const char* filter)
{
    if (!Matches(label, filter))
        return;
    const float scale = arctic_controls::scale;
    char amount[32];
    std::snprintf(amount, sizeof amount, format, value);
    ImGui::PushID(label);
    arctic_ui::ScalarRow("##slider", "##value", label, amount, value, min, max, scale, IM_COL32_WHITE);
    ImGui::PopID();
}

template <typename Item>
bool DropdownSelect(const char* id, int& selected, int count, float width, Item item)
{
    const auto at = ImGui::GetCursorScreenPos();
    const float scale = arctic_controls::scale;
    ImGui::PushID(id);
    if (arctic_ui::DropdownButton("choice", item(selected), width, scale))
        ImGui::OpenPopup("##choices");

    bool changed = false;
    if (arctic_ui::BeginDropdownPopup("##choices", at, width, arctic_ui::DropdownHeight(), scale))
    {
        for (int i = 0; i < count; ++i)
        {
            ImGui::PushID(i);
            if (ImGui::Selectable(item(i), i == selected))
            {
                changed = selected != i;
                selected = i;
            }
            ImGui::PopID();
        }
        arctic_ui::EndDropdownPopup();
    }
    ImGui::PopID();
    return changed;
}

template <std::size_t N>
void Dropdown(const char* label, int& value, const char* const (&items)[N], const char* filter)
{
    if (!Matches(label, filter))
        return;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(ImGui::GetWindowContentRegionMax().x * .53f);
    DropdownSelect(label, value, static_cast<int>(N), ImGui::GetContentRegionAvail().x,
                   [&](int i) { return items[i]; });
}

struct PageGrid {
    arctic_panels::Pair& panels;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 size = ImGui::GetContentRegionAvail();
    const float gap = arctic_controls::LayoutGrid(ui::CARD_GUTTER);

    void BeginStack(int index, const char* id)
    {
        const auto bounds = panels.Bounds(index, origin, size, gap);
        ImGui::SetCursorScreenPos(bounds.position);
        ImGui::BeginChild(id, bounds.size, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    }

    void Finish() { panels.Finish(origin, size, gap, ImGui::GetColorU32(arctic_theme::Accent())); }
};

void BeginCard(const char* title, float width, float height = 0, arctic_panels::Pair* panels = nullptr, int index = 0)
{
    ImGui::BeginChild(title, {width, height}, ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PushFont(titleFont);
    if (panels)
        panels->Heading(index, title);
    else
    {
        ImGui::TextUnformatted(title);
        ImGui::Separator();
    }
    ImGui::PopFont();
    ImGui::Spacing();
}

void Gameplay(Preview& ui, PageGrid& grid)
{
    Settings& s = ui.settings;
    grid.BeginStack(0, "Gameplay stack");
    const float half = (ImGui::GetContentRegionAvail().y - grid.gap) * .5f;
    BeginCard("Gameplay controls", 0, half, &grid.panels, 0);
    Toggle("Enable Cheats (Master Gate)", s.master, ui.filter);
    ImGui::BeginDisabled(!s.master);
    Toggle("God mode", s.god, ui.filter);
    Toggle("Infinite ammo", s.ammo, ui.filter);
    ImGui::EndDisabled();
    ImGui::EndChild();

    BeginCard("Movement", 0);
    ImGui::BeginDisabled(!s.master);
    Toggle("Noclip", s.noclip, ui.filter);
    Slider("Game speed", s.speed, 0.5f, 2.0f, "%.2fx", ui.filter);
    ImGui::EndDisabled();
    ImGui::EndChild();
    ImGui::EndChild();

    grid.BeginStack(1, "Camera stack");
    const float cameraHeight = (ImGui::GetContentRegionAvail().y - grid.gap) * .5f;
    BeginCard("Camera", 0, cameraHeight, &grid.panels, 1);
    constexpr const char* cameras[] = {"First person", "Shoulder", "Chase"};
    Dropdown("Camera mode", s.camera, cameras, ui.filter);
    Toggle("Third-person shoulder cam", s.shoulder, ui.filter);
    ImGui::EndChild();

    BeginCard("View tuning", 0);
    Slider("Field of view", s.fov, 60, 120, "%.0f deg", ui.filter);
    ImGui::EndChild();
    ImGui::EndChild();
}

void Director(Preview& ui, PageGrid& grid)
{
    grid.BeginStack(0, "Director stack");
    BeginCard("Director / Spawns", 0, 0, &grid.panels, 0);
    constexpr const char* actions[] = {"Spawn Tank", "Spawn Witch", "Force Panic Horde", "Give Medkit", "Give Pills"};
    ImGui::BeginDisabled(!ui.settings.master);
    for (const char* action : actions)
        if (Matches(action, ui.filter) && arctic_ui::Button(action, {-1, 0}))
            ui.lastAction = action;
    ImGui::EndDisabled();
    if (!ui.lastAction.empty())
        ImGui::TextWrapped("Last preview click: %s", ui.lastAction.c_str());
    ImGui::EndChild();
    ImGui::EndChild();
    grid.BeginStack(1, "Scenario stack");
    BeginCard("Scenario", 0, 0, &grid.panels, 1);
    constexpr const char* difficulties[] = {"Easy", "Normal", "Advanced", "Expert"};
    Dropdown("Difficulty", ui.settings.difficulty, difficulties, ui.filter);
    ImGui::EndChild();
    ImGui::EndChild();
}

void Visuals(Preview& ui, PageGrid& grid)
{
    Settings& s = ui.settings;
    grid.BeginStack(0, "Player overlay stack");
    BeginCard("Player overlays", 0, 0, &grid.panels, 0);
    constexpr const char* overlays[] = {"Off", "Flat", "Glow"};
    Toggle("Enable ESP", s.esp, ui.filter);
    ImGui::BeginDisabled(!s.esp);
    Dropdown("Overlay style", s.overlay, overlays, ui.filter);
    Toggle("2D boxes", s.boxes, ui.filter);
    Toggle("Show names", s.names, ui.filter);
    Toggle("Health bars", s.health, ui.filter);
    Slider("Max distance", s.range, 10, 500, "%.0f m", ui.filter);
    Slider("Overlay opacity", s.opacity, 0, 1, "%.2f", ui.filter);
    ImGui::EndDisabled();
    arctic_ui::ScrollEndShadow(1.f);
    ImGui::EndChild();
    ImGui::EndChild();
    grid.BeginStack(1, "Appearance stack");
    BeginCard("Appearance", 0, 0, &grid.panels, 1);
    Toggle("Show watermark", s.watermark, ui.filter);
    Toggle("FPS on watermark", s.showFps, ui.filter);
    if (Matches("Menu accent", ui.filter))
        ImGui::ColorEdit3("Menu accent", s.accent.data(), ImGuiColorEditFlags_NoInputs);
    if (s.esp && s.overlay != 0)
    {
        ImGui::Spacing();
        const ImVec2 start = ImGui::GetCursorScreenPos();
        const ImVec2 end{start.x + std::min(148.0f, ImGui::GetContentRegionAvail().x), start.y + 115};
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec4 tint{s.accent[0], s.accent[1], s.accent[2], s.opacity};
        const ImU32 color = ImGui::ColorConvertFloat4ToU32(tint);
        if (s.boxes)
        {
            if (s.overlay == 2)
                draw->AddRect({start.x - 2, start.y - 2}, {end.x + 2, end.y + 2}, color, 8);
            draw->AddRect(start, end, color, 6.f, 2.f, ImDrawFlags_None);
        }
        if (s.names)
            draw->AddText({start.x + 12, start.y + 12}, color, "Survivor sample");
        if (s.health)
            draw->AddRectFilled({start.x + 12, end.y - 16}, {end.x - 30, end.y - 10}, color, 3);
        ImGui::Dummy({end.x - start.x, 115});
    }
    ImGui::EndChild();
    ImGui::EndChild();
}

std::string Encode(const Settings& s)
{
    std::ostringstream out;
    out << "ARCTIC-L4D-PREVIEW-3 " << s.master << ' ' << s.god << ' ' << s.noclip << ' ' << s.ammo << ' '
        << s.shoulder << ' ' << s.watermark << ' ' << s.showFps << ' ' << s.boxes << ' ' << s.names << ' '
        << s.health << ' ' << s.speed << ' ' << s.fov << ' ' << s.range << ' ' << s.opacity << ' '
        << s.overlay << ' ' << s.camera << ' ' << s.difficulty;
    for (float channel : s.accent)
        out << ' ' << channel;
    out << ' ' << s.esp << ' ';
    surface_appearance::Write(out, s.surface);
    return out.str();
}

bool Decode(const char* text, Settings& destination)
{
    if (!text)
        return false;
    std::istringstream in(text);
    std::string version, extra;
    Settings s;
    if (!(in >> version >> s.master >> s.god >> s.noclip >> s.ammo >> s.shoulder >> s.watermark
             >> s.showFps >> s.boxes >> s.names >> s.health >> s.speed >> s.fov >> s.range >> s.opacity
             >> s.overlay >> s.camera >> s.difficulty >> s.accent[0] >> s.accent[1] >> s.accent[2])
        || (version != "ARCTIC-L4D-PREVIEW-1" && version != "ARCTIC-L4D-PREVIEW-2" && version != "ARCTIC-L4D-PREVIEW-3"))
        return false;
    if (version != "ARCTIC-L4D-PREVIEW-1" && !(in >> s.esp))
        return false;
    if (version == "ARCTIC-L4D-PREVIEW-3" && !surface_appearance::Read(in, s.surface))
        return false;
    if (in >> extra)
        return false;
    const auto within = [](float value, float min, float max) { return value >= min && value <= max; };
    if (!within(s.speed, .5f, 2) || !within(s.fov, 60, 120) || !within(s.range, 10, 500)
        || !within(s.opacity, 0, 1) || s.overlay < 0 || s.overlay > 2
        || s.camera < 0 || s.camera > 2 || s.difficulty < 0 || s.difficulty > 3
        || !std::all_of(s.accent.begin(), s.accent.end(), [&](float c) { return within(c, 0, 1); }))
        return false;
    destination = s;
    return true;
}

void LoadProfile(Preview& ui, int index)
{
    ui.selected = index;
    ui.settings = ui.profiles[index].settings;
    ui.activeProfile = index;
    ui.status = "Loaded " + ui.profiles[index].name + ".";
}

void ProfilePicker(Preview& ui)
{
    constexpr float width = 220.f;
    constexpr float gap = 6.f;
    const float scale = arctic_controls::scale;
    const float row = arctic_ui::DropdownHeight();
    const auto anchor = ImGui::GetCursorScreenPos();
    const char* label = ui.activeProfile >= 0 ? ui.profiles[ui.activeProfile].name.c_str() : "Select config";
    if (arctic_ui::DropdownButton("footerProfile", label, width, scale, true))
        ImGui::OpenPopup("##footerProfiles");
    const float height = std::min(7.f, static_cast<float>(ui.profiles.size()) + 2.f) * (row + 4.f) + 24.f;
    const float top = std::max(ImGui::GetMainViewport()->WorkPos.y, anchor.y - height - gap);
    ImGui::SetNextWindowPos({anchor.x, top}, ImGuiCond_Appearing);
    ImGui::SetNextWindowSize({width, std::max(row, anchor.y - top - gap)}, ImGuiCond_Appearing);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12, 10});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6, 4});
    int load = -1;
    bool save = false, reset = false;
    if (ImGui::BeginPopup("##footerProfiles", ImGuiWindowFlags_NoMove))
    {
        for (int i = 0; i < static_cast<int>(ui.profiles.size()); ++i)
        {
            ImGui::PushID(i);
            const bool selected = i == ui.activeProfile;
            if (ImGui::Selectable(ui.profiles[i].name.c_str(), selected, 0, {0, row}))
                load = i;
            if (selected)
                ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        ImGui::Separator();
        save = ImGui::Selectable("Save current config", false, 0, {0, row});
        reset = ImGui::Selectable("Reset settings...", false, 0, {0, row});
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    if (load >= 0)
        LoadProfile(ui, load);
    if (save)
    {
        const int index = ui.activeProfile >= 0 ? ui.activeProfile : ui.selected;
        auto& profile = ui.profiles[index];
        profile.backup = profile.settings;
        profile.settings = ui.settings;
        ui.activeProfile = index;
        ui.status = "Saved " + profile.name + " for this session.";
    }
    if (reset)
        ImGui::OpenPopup("Reset settings?");
    if (arctic_ui::ResetSettingsModal("Reset settings?", scale))
    {
        LoadProfile(ui, ui.startup);
        ui.lastAction.clear();
        ui.status = "Restored the session default.";
    }
}

struct SearchEntry { int page; const char* label; bool filterable = true; };

void SearchResults(Preview& ui)
{
    constexpr SearchEntry entries[] = {
        {0, "Gameplay"}, {0, "Enable Cheats (Master Gate)"}, {0, "God mode"},
        {0, "Noclip"}, {0, "Infinite ammo"}, {0, "Game speed"}, {0, "Camera mode"},
        {0, "Third-person shoulder cam"}, {0, "Field of view"},
        {1, "Director / Spawns"}, {1, "Spawn Tank"}, {1, "Spawn Witch"},
        {1, "Force Panic Horde"}, {1, "Give Medkit"}, {1, "Give Pills"}, {1, "Difficulty"},
        {2, "Visuals"}, {2, "Enable ESP"}, {2, "Overlay style"}, {2, "2D boxes"},
        {2, "Show names"}, {2, "Health bars"}, {2, "Max distance"}, {2, "Overlay opacity"},
        {2, "Show watermark"}, {2, "FPS on watermark"}, {2, "Menu accent"},
        {3, "Settings"}, {3, "Configurations", false}, {3, "Colour & surface", false},
        {3, "Accent preset"}, {3, "Accent colour"}, {3, "Panel transparency"},
        {3, "Background style"}, {3, "Background transparency"}, {3, "Background colour"},
        {3, "Corner rounding"}, {3, "Feature size"}, {3, "Save", false}, {3, "Load", false},
        {3, "Set Default", false}, {3, "Export to Clipboard", false}, {3, "Import from Clipboard", false},
        {3, "Duplicate Selected", false}, {3, "Load Backup", false}
    };
    bool found = false;
    int group = -1;
    for (const auto& entry : entries)
    {
        if (!Matches(entry.label, ui.search))
            continue;
        found = true;
        if (group != entry.page)
        {
            if (group != -1)
                ImGui::Spacing();
            ImGui::TextDisabled("%s", pages[entry.page]);
            ImGui::Separator();
            group = entry.page;
        }
        ImGui::PushID(entry.page);
        if (ImGui::Selectable(entry.label))
        {
            ui.panels[ui.page].Cancel();
            ui.page = entry.page;
            ui.search[0] = '\0';
            const bool isPage = std::string_view(entry.label) == pages[entry.page];
            std::snprintf(ui.filter, sizeof ui.filter, "%s",
                          !isPage && entry.filterable ? entry.label : "");
            ImGui::PopID();
            return;
        }
        ImGui::PopID();
    }
    if (!found)
        ImGui::TextDisabled("No matching controls");
}

void Configurations(Preview& ui, PageGrid& grid)
{
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {16, 4});
    const float row = arctic_ui::DropdownHeight();
    grid.BeginStack(0, "Configurations stack");
    const float configHeight = ImGui::GetContentRegionAvail().y;
    BeginCard("Configurations", 0, -row - ImGui::GetStyle().ItemSpacing.y, &grid.panels, 0);
    ImGui::TextDisabled("Saved settings");
    if (ImGui::BeginListBox("##profiles", {-1, std::clamp(configHeight * .27f, 66.f, 120.f)}))
    {
        for (int i = 0; i < static_cast<int>(ui.profiles.size()); ++i)
        {
            ImGui::PushID(i);
            if (ImGui::Selectable(ui.profiles[i].name.c_str(), i == ui.selected))
                ui.selected = i;
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##profile-name", "Config name", ui.name, sizeof ui.name);
    const ImVec2 half{(ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * .5f, row};
    if (arctic_ui::Button("Save", half))
    {
        const std::string name = ui.name[0] ? ui.name : ui.profiles[ui.selected].name;
        const auto existing = std::find_if(ui.profiles.begin(), ui.profiles.end(),
            [&](const Profile& profile) { return profile.name == name; });
        ui.selected = static_cast<int>(existing - ui.profiles.begin());
        if (existing == ui.profiles.end())
            ui.profiles.push_back({name, ui.settings, std::nullopt});
        else
        {
            existing->backup = existing->settings;
            existing->settings = ui.settings;
        }
        ui.name[0] = '\0';
        ui.status = "Saved " + name + " for this session.";
    }
    ImGui::SameLine();
    if (arctic_ui::Button("Load", {-1, row}))
    {
        LoadProfile(ui, ui.selected);
    }
    if (arctic_ui::Button("Set Default", {-1, row}))
    {
        ui.startup = ui.selected;
        ui.status = "Session default: " + ui.profiles[ui.startup].name;
    }
    if (arctic_ui::Button("Export to Clipboard", {-1, row}))
    {
        ImGui::SetClipboardText(Encode(ui.settings).c_str());
        ui.status = "Copied preview settings.";
    }
    if (arctic_ui::Button("Import from Clipboard", {-1, row}))
        ui.status = Decode(ImGui::GetClipboardText(), ui.settings) ? "Imported preview settings."
                                                                 : "Clipboard does not contain a valid preview profile.";
    if (arctic_ui::Button("Duplicate Selected", half))
    {
        const auto& profile = ui.profiles[ui.selected];
        const std::string base = profile.name + " copy";
        std::string name = base;
        for (int n = 2; std::any_of(ui.profiles.begin(), ui.profiles.end(),
             [&](const Profile& item) { return item.name == name; }); ++n)
            name = base + " " + std::to_string(n);
        ui.profiles.push_back({name, profile.settings, std::nullopt});
        ui.selected = static_cast<int>(ui.profiles.size()) - 1;
        ui.status = "Created " + name + ".";
    }
    ImGui::SameLine();
    const auto& selectedProfile = ui.profiles[ui.selected];
    ImGui::BeginDisabled(!selectedProfile.backup.has_value());
    if (arctic_ui::Button("Load Backup", {-1, row}))
    {
        ui.settings = *selectedProfile.backup;
        ui.status = "Loaded the previous save for " + selectedProfile.name + ".";
    }
    ImGui::EndDisabled();
    arctic_ui::ScrollEndShadow(1.f);
    ImGui::EndChild();
    if (arctic_ui::Button("Feature Library", {-1, row}))
        ImGui::OpenPopup("Feature Library");
    if (ImGui::BeginPopup("Feature Library"))
    {
        for (int i = 0; i < 3; ++i)
            if (ImGui::Selectable(pages[i]))
            {
                ui.filter[0] = '\0';
                ui.page = i;
            }
        ImGui::EndPopup();
    }
    ImGui::EndChild();

    grid.BeginStack(1, "Surface stack");
    BeginCard("Colour & surface", 0, ImGui::GetContentRegionAvail().y * .69f, &grid.panels, 1);
    auto& rgb = ui.settings.accent;
    ImVec4 accent{rgb[0], rgb[1], rgb[2], 1.f};
    colour_surface::Draw(ui.settings.surface, accent, arctic_controls::scale, [](const char*) {},
                         [&](const char* label) { return Matches(label, ui.filter); });
    rgb = {accent.x, accent.y, accent.z};
    arctic_ui::ScrollEndShadow(1.f);
    ImGui::EndChild();

    BeginCard("Preview session", 0);
    ImGui::TextWrapped("Hide Arctic Internal. Press F1 to reopen it.");
    const auto ink = arctic_theme::Accent();
    ImGui::PushStyleColor(ImGuiCol_Button, arctic_theme::Tone(ink, .52f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, arctic_theme::Tone(ink, .72f));
    if (arctic_ui::Button("Hide menu", {-1, row}))
        ui.menuVisible = false;
    ImGui::PopStyleColor(2);
    if (arctic_ui::Button("Reset settings", {-1, row}))
    {
        ui.settings = ui.profiles[ui.startup].settings;
        ui.lastAction.clear();
        ui.status = "Restored the session default.";
    }
    ImGui::EndChild();
    ImGui::EndChild();
    ImGui::PopStyleVar();
}
}

void ApplyTheme()
{
    ImGui::StyleColorsDark();
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig regular;
    regular.SizePixels = 15;
    io.FontDefault = io.Fonts->AddFontDefault(&regular);
    ImFontConfig bold = regular;
    bold.SizePixels = 16;
    titleFont = io.FontDefault;
    constexpr const char* regularPath = "/System/Library/Fonts/Supplemental/Arial.ttf";
    constexpr const char* boldPath = "/System/Library/Fonts/Supplemental/Arial Bold.ttf";
    if (auto* file = std::fopen(regularPath, "rb"))
    {
        std::fclose(file);
        io.FontDefault = io.Fonts->AddFontFromFileTTF(regularPath, 15, &regular);
    }
    if (auto* file = std::fopen(boldPath, "rb"))
    {
        std::fclose(file);
        titleFont = io.Fonts->AddFontFromFileTTF(boldPath, 16, &bold);
    }

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 18;
    style.ChildRounding = 6;
    style.FrameRounding = 6;
    style.PopupRounding = 6;
    style.WindowBorderSize = 1;
    style.ChildBorderSize = 1;
    style.FrameBorderSize = 1;
    style.WindowPadding = {22, 15};
    style.FramePadding = {9, 6};
    style.ItemSpacing = {15, 8};
    auto* c = style.Colors;
    c[ImGuiCol_Text] = arctic_theme::Text();
    c[ImGuiCol_TextDisabled] = arctic_theme::Muted();
    c[ImGuiCol_WindowBg] = arctic_theme::Surface();
    c[ImGuiCol_ChildBg] = arctic_theme::Panel();
    c[ImGuiCol_PopupBg] = arctic_theme::Panel();
    c[ImGuiCol_Border] = arctic_theme::Border();
    c[ImGuiCol_Separator] = Color(49, 49, 53);
    c[ImGuiCol_Button] = arctic_theme::Button();
    c[ImGuiCol_ButtonHovered] = Color(52, 42, 48);
    c[ImGuiCol_ButtonActive] = Color(82, 34, 52);
    c[ImGuiCol_FrameBg] = arctic_theme::Input();
    c[ImGuiCol_FrameBgHovered] = Color(40, 38, 42);
    c[ImGuiCol_FrameBgActive] = Color(48, 47, 52);
    c[ImGuiCol_Header] = Color(72, 28, 47);
    c[ImGuiCol_HeaderHovered] = Color(90, 30, 56);
}

namespace {
void Icon(ImDrawList* draw, int page, ImVec2 c, ImU32 color)
{
    switch (page)
    {
    case 0:
        draw->AddCircle(c, 6, color, 0, 1.5f);
        draw->AddLine({c.x - 9, c.y}, {c.x + 9, c.y}, color, 1.5f);
        draw->AddLine({c.x, c.y - 9}, {c.x, c.y + 9}, color, 1.5f);
        break;
    case 1:
        for (float dx : {-5.f, 5.f})
            for (float dy : {-5.f, 5.f})
                draw->AddRect({c.x + dx - 2, c.y + dy - 2}, {c.x + dx + 2, c.y + dy + 2}, color, 1);
        break;
    case 2:
        draw->AddBezierCubic({c.x - 9, c.y}, {c.x - 4, c.y - 8}, {c.x + 4, c.y - 8}, {c.x + 9, c.y}, color, 1.5f);
        draw->AddBezierCubic({c.x - 9, c.y}, {c.x - 4, c.y + 8}, {c.x + 4, c.y + 8}, {c.x + 9, c.y}, color, 1.5f);
        draw->AddCircle(c, 2.5f, color, 0, 1.5f);
        break;
    case 3:
        for (int i = -1; i <= 1; ++i)
        {
            const float y = c.y + i * 5;
            draw->AddLine({c.x - 8, y}, {c.x + 8, y}, color, 1.5f);
            draw->AddCircleFilled({c.x + (i == 0 ? 3 : -3), y}, 2, color);
        }
        break;
    }
}
}

void DrawMenu(bool startInSettings)
{
    static Preview ui;
    if (ImGui::GetFrameCount() == 1 && startInSettings)
        ui.page = 3;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const ImVec4 accent{ui.settings.accent[0], ui.settings.accent[1], ui.settings.accent[2], 1};
    appearance::options = ui.settings.surface;
    arctic_controls::SetScale(1.f, 1.f, appearance::options.fontScale);
    arctic_theme::menuAccent = accent;
    if (ImGui::IsKeyPressed(ImGuiKey_F1, false))
        ui.menuVisible = !ui.menuVisible;
    if (ui.settings.watermark)
        base_ui::RenderWatermark(ui.settings.showFps, accent);
    if (!ui.menuVisible)
    {
        ui.panels[ui.page].Cancel();
        return;
    }
    const ImU32 accentColor = ImGui::ColorConvertFloat4ToU32(accent);
    const ImVec2 size{std::min(854.f, display.x - 146), std::min(622.f, display.y - 90)};
    const ImVec2 origin{(display.x - size.x) * .5f, std::max(64.f, (display.y - size.y) * .5f)};
    constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove;
    ImGui::PushStyleColor(ImGuiCol_CheckMark, accent);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, arctic_theme::Translucent(arctic_theme::Panel(), appearance::options.opacity));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, appearance::Round(6.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, appearance::Round(12.f));
    ImGui::SetNextWindowPos({origin.x - 67, (display.y - 192) * .5f});
    ImGui::SetNextWindowSize({56, 192});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8, 7});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 5});
    if (ImGui::Begin("##rail", nullptr, flags))
    {
        for (int i = 0; i < IM_ARRAYSIZE(pages); ++i)
        {
            ImGui::PushID(i);
            const bool selected = ui.page == i;
            const ImVec4 fill{accent.x * .23f, accent.y * .23f, accent.z * .23f, 1};
            ImGui::PushStyleColor(ImGuiCol_Button, selected ? fill : ImVec4{});
            ImGui::PushStyleColor(ImGuiCol_Border, selected ? accent : ImVec4{});
            if (ImGui::Button("##page", {40, 40}))
            {
                ui.panels[ui.page].Cancel();
                ui.page = i;
                ui.search[0] = ui.filter[0] = '\0';
            }
            ImGui::SetItemTooltip("%s", pages[i]);
            const auto p = ImGui::GetItemRectMin();
            if (selected)
                arctic_ui::SelectionGlow(ImGui::GetWindowDrawList(), p, ImGui::GetItemRectMax(), 1.f);
            Icon(ImGui::GetWindowDrawList(), i, {p.x + 20, p.y + 20},
                 ImGui::GetColorU32(selected ? ImGuiCol_Text : ImGuiCol_TextDisabled));
            ImGui::PopStyleColor(2);
            ImGui::PopID();
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);

    ImGui::SetNextWindowBgAlpha(appearance::options.opacity);
    ImGui::SetNextWindowPos(origin);
    ImGui::SetNextWindowSize(size);
    if (ImGui::Begin("##arctic-l4d", nullptr, flags))
    {
        auto* draw = ImGui::GetWindowDrawList();
        arctic_theme::Background(draw, {origin.x + 1, origin.y + 56},
                                 {origin.x + size.x - 1, origin.y + size.y - 59}, 1.f);
        draw->AddRectFilled({origin.x + 1, origin.y + 1}, {origin.x + size.x - 1, origin.y + 56},
                            ImGui::GetColorU32(arctic_theme::Header()), appearance::Round(11.f), ImDrawFlags_RoundCornersTop);
        ImGui::PushFont(titleFont, 20.f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("ARCTIC");
        ImGui::PopFont();
        ImGui::SameLine();
        ImGui::TextColored(accent, "|  INTERNAL");
        ImGui::SameLine(size.x * .52f);
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##filter", "Search all ARCTIC features...", ui.search, sizeof ui.search);
        if (ImGui::IsItemEdited())
            ui.filter[0] = '\0';
        const bool searching = ui.search[0] != '\0';
        draw->AddLine({origin.x, origin.y + 56}, {origin.x + size.x, origin.y + 56}, accentColor, 2);
        ImGui::SetCursorPosY(76);
        draw->AddRectFilled({origin.x + 22, origin.y + 76}, {origin.x + 25, origin.y + 99}, accentColor);
        ImGui::SetCursorPosX(35);
        ImGui::PushFont(nullptr, 22.f);
        ImGui::TextUnformatted(searching ? "Search results" : pages[ui.page]);
        ImGui::PopFont();
        if (ui.page == 3 && !searching)
        {
            ImGui::SetCursorPosX(35);
            ImGui::PushFont(nullptr, 11.f);
            ImGui::TextDisabled("Appearance and configurations.");
            ImGui::PopFont();
        }

        if (!searching && ui.filter[0])
        {
            ImGui::SameLine();
            if (arctic_ui::Button("Clear filter"))
                ui.filter[0] = '\0';
            else
            {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", ui.filter);
            }
        }
        ImGui::SetCursorPosY(ui.page == 3 ? 130.f : 119.f);
        ImGui::BeginChild("Page", {0, -43}, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
        if (searching)
            SearchResults(ui);
        else
        {
            PageGrid grid{ui.panels[ui.page]};
            switch (ui.page)
            {
            case 0: Gameplay(ui, grid); break;
            case 1: Director(ui, grid); break;
            case 2: Visuals(ui, grid); break;
            case 3: Configurations(ui, grid); break;
            }
            grid.Finish();
        }
        ImGui::EndChild();

        ImGui::Separator();
        ProfilePicker(ui);
        const char* status = !ui.status.empty() ? ui.status.c_str()
                              : ui.settings.esp ? "ESP Enabled" : "ESP Disabled";
        ImGui::SameLine(std::max(ImGui::GetCursorPosX(), size.x - ImGui::CalcTextSize(status).x - 23));
        ImGui::TextColored(ui.settings.esp ? accent : arctic_theme::Muted(), "%s", status);
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}
}
