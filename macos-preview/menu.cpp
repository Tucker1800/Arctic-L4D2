#include "menu.h"
#include "imgui.h"
#include "shared/src/ArcticUiControls.hpp"
#include "shared/src/Watermark.h"
#include "shared/src/PanelLayout.hpp"
#include "shared/src/ColourSurface.hpp"
#include "shared/src/MenuIcons.hpp"
#include "shared/src/MenuShell.hpp"
#include "shared/src/ProfileTile.hpp"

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
    bool esp = false, animations = true;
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
    std::vector<Profile> profiles;
    int selected = -1, startup = -1, page = 0;
    bool configSection = false;
    bool menuVisible = true;
    bool libraryVisible = false;
    ImVec2 dragOffset{};
    char name[48] = {};
    char filter[96] = {};
    char search[96] = {};
    char libraryQuery[128] = {};
    int libraryCategory = 0;
    int activeProfile = -1;
    std::string status, lastAction;
    std::array<arctic_panels::Pair, 4> panels;
};

constexpr const char* pages[] = {"Gameplay", "Director / Spawns", "Visuals", "Profile"};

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
    const auto at = ImGui::GetCursorScreenPos();
    const float scale = arctic_controls::layoutScale;
    const float headingWidth = ImGui::GetContentRegionAvail().x;
    if (panels)
        panels->Handle(index, at, {headingWidth, 26.f * scale});
    arctic_ui::PanelHeading(ImGui::GetWindowDrawList(), at, headingWidth, title, scale);
    ImGui::SetCursorScreenPos({at.x, at.y + 34.f * scale});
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
    out << "ARCTIC-L4D-PREVIEW-4 " << s.master << ' ' << s.god << ' ' << s.noclip << ' ' << s.ammo << ' '
        << s.shoulder << ' ' << s.watermark << ' ' << s.showFps << ' ' << s.boxes << ' ' << s.names << ' '
        << s.health << ' ' << s.speed << ' ' << s.fov << ' ' << s.range << ' ' << s.opacity << ' '
        << s.overlay << ' ' << s.camera << ' ' << s.difficulty;
    for (float channel : s.accent)
        out << ' ' << channel;
    out << ' ' << s.esp << ' ' << s.animations << ' ';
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
        || (version != "ARCTIC-L4D-PREVIEW-1" && version != "ARCTIC-L4D-PREVIEW-2" && version != "ARCTIC-L4D-PREVIEW-3" && version != "ARCTIC-L4D-PREVIEW-4"))
        return false;
    if (version != "ARCTIC-L4D-PREVIEW-1" && !(in >> s.esp))
        return false;
    if (version == "ARCTIC-L4D-PREVIEW-4" && !(in >> s.animations))
        return false;
    if ((version == "ARCTIC-L4D-PREVIEW-3" || version == "ARCTIC-L4D-PREVIEW-4") &&
        !surface_appearance::Read(in, s.surface))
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

void SaveProfile(Preview& ui, const std::string& name)
{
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
    ui.activeProfile = ui.selected;
    ui.status = "Saved " + name + " for this session.";
}

void ResetProfile(Preview& ui)
{
    if (ui.startup >= 0)
        LoadProfile(ui, ui.startup);
    else
    {
        ui.settings = Settings{};
        ui.activeProfile = -1;
    }
    ui.lastAction.clear();
    ui.status = "Restored the session default.";
}

void ProfilePicker(Preview& ui)
{
    const float width = 280.f * arctic_controls::layoutScale;
    const float gap = 6.f * arctic_controls::layoutScale;
    const float scale = arctic_controls::scale;
    const float row = arctic_ui::DropdownHeight();
    const auto footerAnchor = ImGui::GetCursorScreenPos();
    const char* label = ui.activeProfile >= 0 ? ui.profiles[ui.activeProfile].name.c_str() : "Select config";
    const bool openFromFooter = arctic_ui::DropdownButton("footerProfile", label, width, scale, true);
    if (openFromFooter)
        ImGui::OpenPopup("##footerProfiles");
    const ImVec2 anchor = footerAnchor;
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
        if (ui.profiles.empty())
            ImGui::TextDisabled("No saved configs");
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
        const std::string name = index >= 0 ? ui.profiles[index].name : "My config";
        SaveProfile(ui, name);
    }
    if (reset)
        ImGui::OpenPopup("Reset settings?");
    if (arctic_ui::ResetSettingsModal("Reset settings?", scale))
        ResetProfile(ui);
}

struct SearchEntry { int page; const char* label; bool filterable = true; };

void SearchResults(Preview& ui, bool openFirst)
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
        {3, "Profile"}, {3, "Configurations", false}, {3, "Colour & surface", false},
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
        const bool first = !found;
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
        if (ImGui::Selectable(entry.label) || (openFirst && first))
        {
            ui.panels[ui.page].Cancel();
            ui.page = entry.page;
            if (entry.page == 3)
                ui.configSection = !entry.filterable;
            ui.libraryVisible = false;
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

// Layout adapted from the Arctic-CS2 Feature Library.
void FeatureLibrary(Preview& ui, float width, float height)
{
    enum Category { All, GameplayControls, DirectorControls, Camera, PlayerVisuals, Watermark, Settings };
    constexpr const char* categories[] = {
        "All", "Gameplay", "Director / Spawns", "Camera & view", "Player visuals", "Watermark", "Settings"
    };
    struct Entry { Category category; const char* name; const char* description; };
    constexpr Entry entries[] = {
        {GameplayControls, "Enable Cheats (Master Gate)", "Unlocks the sample gameplay and spawn controls in the preview."},
        {GameplayControls, "God mode", "Toggles the sample invulnerability setting."},
        {GameplayControls, "Noclip", "Toggles the sample free-movement setting."},
        {GameplayControls, "Infinite ammo", "Toggles the sample ammunition setting."},
        {GameplayControls, "Game speed", "Adjusts the sample speed multiplier from 0.50x to 2.00x."},
        {DirectorControls, "Spawn Tank", "Records a sample Tank button press in the Director card."},
        {DirectorControls, "Spawn Witch", "Records a sample Witch button press in the Director card."},
        {DirectorControls, "Force Panic Horde", "Records a sample horde button press in the Director card."},
        {DirectorControls, "Give Medkit", "Records a sample medkit button press in the Director card."},
        {DirectorControls, "Give Pills", "Records a sample pills button press in the Director card."},
        {DirectorControls, "Difficulty", "Selects the sample scenario difficulty."},
        {Camera, "Camera mode", "Choose first-person, shoulder, or chase in the camera dropdown."},
        {Camera, "Third-person shoulder cam", "Toggles the sample shoulder-camera setting."},
        {Camera, "Field of view", "Adjusts the dummy camera field of view from 60 to 120 degrees."},
        {PlayerVisuals, "Enable ESP", "Shows the sample overlay and updates the footer status."},
        {PlayerVisuals, "Overlay style", "Selects Off, Flat, or Glow for the sample overlay."},
        {PlayerVisuals, "2D boxes", "Draws a border around the survivor sample."},
        {PlayerVisuals, "Show names", "Displays the survivor sample label."},
        {PlayerVisuals, "Health bars", "Displays the survivor sample health bar."},
        {PlayerVisuals, "Max distance", "Changes the sample distance setting in metres."},
        {PlayerVisuals, "Overlay opacity", "Changes the opacity of the sample overlay."},
        {Watermark, "Show watermark", "Displays Arctic Internal in the upper-left of the preview window."},
        {Watermark, "FPS on watermark", "Adds the preview frame rate to the watermark."},
        {Settings, "Colour & surface", "Change the accent, background pattern, transparency, corners, and feature size."},
        {Settings, "Configurations", "Save and load session profiles, choose a default, or transfer settings via the clipboard."},
        {Settings, "Menu animations", "Toggles motion on the navigation and profile controls."},
    };
    const float unit = arctic_controls::layoutScale;
    const float row = arctic_controls::Grid(ui::ROW_H);
    const float gap = 12.f * unit;
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, appearance::Round(8.f)*unit);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, appearance::Round(7.f)*unit);
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableRounding, appearance::Round(7.f)*unit);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.f * unit, 4.f * unit));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, arctic_theme::Translucent(arctic_theme::Panel(),appearance::options.opacity));
    ImGui::PushStyleColor(ImGuiCol_Border, arctic_theme::Border());
    ImGui::PushStyleColor(ImGuiCol_FrameBg, arctic_theme::Button());
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
    ImGui::PushStyleColor(ImGuiCol_Header, arctic_theme::Translucent(arctic_theme::Accent(),.22f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, arctic_theme::Translucent(arctic_theme::Accent(),.13f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, arctic_theme::Translucent(arctic_theme::Accent(),.32f));
    if (ImGui::BeginChild("##featureLibraryPage",{width,height},ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)) {
        ImGui::PushID("featureLibrary");
        const float contentWidth = ImGui::GetContentRegionAvail().x;
        ImGui::PushFont(ImGui::GetFont(), arctic_controls::LabelSize * arctic_controls::scale);
        // Match the header search field: rounded frame, leading magnifier and text inset.
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, appearance::Round(8.f)*unit);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {40.f*unit,14.f*unit});
        ImGui::SetNextItemWidth(-1);
        bool resetScroll = ImGui::InputTextWithHint("##librarySearch", "Search all features...",
                                                    ui.libraryQuery, sizeof ui.libraryQuery);
        const ImVec2 searchMin = ImGui::GetItemRectMin();
        const ImVec2 searchMax = ImGui::GetItemRectMax();
        const ImVec2 glass(searchMin.x+20.f*unit,(searchMin.y+searchMax.y)*.5f-2.f*unit);
        auto* searchDraw = ImGui::GetWindowDrawList();
        const ImU32 searchInk = ImGui::GetColorU32(arctic_theme::Muted());
        searchDraw->AddCircle(glass,6.f*unit,searchInk,32,1.6f*unit);
        searchDraw->AddLine({glass.x+4.5f*unit,glass.y+4.5f*unit},
                            {glass.x+9.f*unit,glass.y+9.f*unit},searchInk,1.6f*unit);
        ImGui::PopStyleVar(2);
        const auto libraryFontSize = arctic_controls::LabelSize * arctic_controls::scale;
        const float bodyHeight = std::max(1.f, ImGui::GetContentRegionAvail().y);
        const float navWidth = std::max(1.f, std::min(165.f * unit, contentWidth * .32f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12.f * unit, 12.f * unit});
        if (ImGui::BeginChild("##libraryNavigation", {navWidth, bodyHeight}, ImGuiChildFlags_Borders)) {
            const float labelInset = 8.f*unit;
            const float categoryHeight = row;
            ImGui::Indent(labelInset);
            ImGui::TextDisabled("CATEGORIES");
            ImGui::Unindent(labelInset);
            ImGui::Spacing();
            for (int i = 0; i < IM_ARRAYSIZE(categories); ++i) {
                ImGui::PushID(i);
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const float categoryWidth = std::max(1.f,ImGui::GetContentRegionAvail().x);
                if (ImGui::Selectable("##category", ui.libraryCategory == i, 0, {categoryWidth, categoryHeight}))
                {
                    resetScroll |= ui.libraryCategory != i;
                    ui.libraryCategory = i;
                }
                auto* categoryDraw = ImGui::GetWindowDrawList();
                const ImVec2 textSize = ImGui::CalcTextSize(categories[i]);
                categoryDraw->PushClipRect(at,{at.x+categoryWidth,at.y+categoryHeight},true);
                arctic_ui::Text(categoryDraw,ImGui::GetFont(),ImGui::GetFontSize(),
                    {at.x+labelInset,at.y+(categoryHeight-textSize.y)*.5f},
                    ImGui::GetColorU32(arctic_theme::Text()),categories[i]);
                categoryDraw->PopClipRect();
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::SameLine(0.f, gap);
        if (resetScroll)
            ImGui::SetNextWindowScroll({-1.f, 0.f});
        if (ImGui::BeginChild("##libraryEntries", {0.f, bodyHeight}, ImGuiChildFlags_Borders)) {
            ImGui::PushFont(ImGui::GetFont(), appearance::Font(19.f) * unit);
            ImGui::TextUnformatted(ui.libraryCategory == 0 ? "All features" : categories[ui.libraryCategory]);
            ImGui::PopFont();
            ImGui::TextDisabled("Feature reference");
            ImGui::Separator();
            const char* previous = nullptr;
            int count = 0;
            for (const auto& entry : entries) {
                if (ui.libraryCategory != 0 && ui.libraryCategory != entry.category)
                    continue;
                const char* section = categories[entry.category];
                if (!Matches(section, ui.libraryQuery) && !Matches(entry.name, ui.libraryQuery) &&
                    !Matches(entry.description, ui.libraryQuery))
                    continue;
                if (previous != section)
                {
                    ImGui::Spacing();
                    ImGui::TextColored(arctic_theme::Accent(), "%s", section);
                    previous = section;
                }
                ImGui::PushFont(ImGui::GetFont(), libraryFontSize);
                ImGui::TextUnformatted(entry.name);
                ImGui::PopFont();
                ImGui::PushStyleColor(ImGuiCol_Text, arctic_theme::Muted());
                ImGui::TextWrapped("%s", entry.description);
                ImGui::PopStyleColor();
                ImGui::Spacing();
                ImGui::Separator();
                ++count;
            }
            if (!count) ImGui::TextDisabled("No matching features.");
            ImGui::Spacing();

        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopFont();
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor(6);
    ImGui::PopStyleVar(5);
}

void Configurations(Preview& ui)
{
    const float scale = arctic_controls::scale;
    const float row = arctic_controls::Grid(ui::ROW_H);
    const float gap = arctic_controls::LayoutGrid(ui::CARD_GUTTER);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, arctic_controls::Grid(ui::ROW_GAP)});
    ImGui::TextDisabled("Saved settings");
    const float reserved = 6.f * (row + arctic_controls::Grid(ui::ROW_GAP)) + 2.f * ImGui::GetTextLineHeightWithSpacing();
    const float listHeight = std::max(row, ImGui::GetContentRegionAvail().y - reserved);
    if (arctic_ui::BeginScrollBox(scale, "##config-list", {0, listHeight}, ImGuiChildFlags_Borders))
    {
        if (ui.profiles.empty())
            ImGui::TextDisabled("No saved configs yet.");
        for (int i = 0; i < static_cast<int>(ui.profiles.size()); ++i)
        {
            ImGui::PushID(i);
            if (ImGui::Selectable(ui.profiles[i].name.c_str(), i == ui.selected, 0, {0, row}))
                ui.selected = i;
            ImGui::PopID();
        }
    }
    arctic_ui::EndScrollBox(scale);
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##profile-name", "Config name", ui.name, sizeof ui.name);
    const ImVec2 half{(ImGui::GetContentRegionAvail().x - gap) * .5f, row};
    if (arctic_ui::Button("Save", half))
    {
        const std::string name = ui.name[0] ? ui.name : ui.selected >= 0 ? ui.profiles[ui.selected].name : "My config";
        SaveProfile(ui, name);
        ui.name[0] = '\0';
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(ui.selected < 0);
    if (arctic_ui::Button("Load", {-1, row}))
        LoadProfile(ui, ui.selected);
    if (arctic_ui::Button("Set Default", {-1, row}))
    {
        ui.startup = ui.selected;
        ui.status = "Session default: " + ui.profiles[ui.startup].name;
    }
    ImGui::EndDisabled();
    if (arctic_ui::Button("Export to Clipboard", {-1, row}))
    {
        ImGui::SetClipboardText(Encode(ui.settings).c_str());
        ui.status = "Copied preview settings.";
    }
    if (arctic_ui::Button("Import from Clipboard", {-1, row}))
        ui.status = Decode(ImGui::GetClipboardText(), ui.settings) ? "Imported preview settings."
                                                                 : "Clipboard does not contain a valid preview profile.";
    ImGui::BeginDisabled(ui.selected < 0);
    if (arctic_ui::Button("Duplicate Selected", half))
    {
        const Profile copy = ui.profiles[ui.selected];
        const std::string base = copy.name + " copy";
        std::string name = base;
        for (int n = 2; std::any_of(ui.profiles.begin(), ui.profiles.end(),
             [&](const Profile& item) { return item.name == name; }); ++n)
            name = base + " " + std::to_string(n);
        ui.profiles.push_back({name, copy.settings, std::nullopt});
        ui.selected = static_cast<int>(ui.profiles.size()) - 1;
        ui.status = "Created " + name + ".";
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool hasBackup = ui.selected >= 0 && ui.profiles[ui.selected].backup.has_value();
    ImGui::BeginDisabled(!hasBackup);
    if (arctic_ui::Button("Load Backup", {-1, row}) && hasBackup)
    {
        ui.settings = *ui.profiles[ui.selected].backup;
        ui.status = "Loaded the previous save for " + ui.profiles[ui.selected].name + ".";
    }
    ImGui::EndDisabled();
    ImGui::PopStyleVar();
}

void ProfilePage(Preview& ui, const arctic_shell::Canvas& shell)
{
    using arctic_tabs::Icon;
    const float unit = arctic_controls::layoutScale;
    constexpr float contentWidth = 1084.f;
    constexpr float half = (contentWidth - ui::CARD_GUTTER) * .5f;
    constexpr float right = half + ui::CARD_GUTTER;
    const auto point = [&](float x, float y) {
        return shell.P(98.f + x * arctic_shell::metrics::ControlScale, y * arctic_shell::metrics::ControlScale);
    };

    if (arctic_tabs::Button("Appearance", Icon::Appearance, point(0, 174), point(half, 219),
                            !ui.configSection, ui.settings.animations, unit))
    {
        ui.configSection = false;
        ui.filter[0] = '\0';
    }
    if (arctic_tabs::Button("Config", Icon::Profiles, point(right, 174), point(contentWidth, 219),
                            ui.configSection, ui.settings.animations, unit))
    {
        ui.configSection = true;
        ui.filter[0] = '\0';
    }

    const auto card = [&](const char* id, const char* title, float x, float y, float height, auto content) {
        const float pad = arctic_controls::LayoutGrid(ui::CARD_PAD);
        ImGui::SetCursorScreenPos(point(x, y));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {pad, pad});
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, appearance::Round(9.f) * unit);
        const bool visible = ImGui::BeginChild(id, {half * unit, height * unit},
            ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::PopStyleVar(2);
        if (visible)
        {
            const auto at = ImGui::GetCursorScreenPos();
            arctic_ui::PanelHeading(ImGui::GetWindowDrawList(), at, ImGui::GetContentRegionAvail().x, title, unit);
            ImGui::SetCursorScreenPos({at.x, at.y + 34.f * unit});
            content();
            arctic_ui::ScrollEndShadow(unit);
        }
        ImGui::EndChild();
    };

    if (ui.configSection)
        card("##profileConfig", "Configurations", 0, 244, 499, [&] { Configurations(ui); });
    else
        card("##profileSurface", "Colour & surface", 0, 244, 499, [&] {
            auto& rgb = ui.settings.accent;
            ImVec4 accent{rgb[0], rgb[1], rgb[2], 1.f};
            colour_surface::Draw(ui.settings.surface, accent, unit, [](const char*) {},
                                 [&](const char* label) { return Matches(label, ui.filter); });
            rgb = {accent.x, accent.y, accent.z};
        });

    card("##profileInterface", "Interface", right, 244, 225, [&] {
        Toggle("Menu animations", ui.settings.animations, "");
    });
    card("##profileSession", "Session", right, 485, 258, [&] {
        ImGui::TextWrapped("Hide Arctic Internal. Press F1 or Insert to reopen it.");
        ImGui::Dummy({0, arctic_controls::Grid(ui::ROW_GAP)});
        const auto accent = arctic_theme::Accent();
        ImGui::PushStyleColor(ImGuiCol_Button, arctic_theme::Tone(accent, .52f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, arctic_theme::Tone(accent, .72f));
        if (arctic_ui::Button("Hide menu", {-1, arctic_ui::DropdownHeight()}))
            ui.menuVisible = false;
        ImGui::PopStyleColor(2);
    });
}
}

void ApplyTheme(const char* regularFont, const char* boldFont)
{
    ImGui::StyleColorsDark();
    ImGuiIO& io = ImGui::GetIO();
    if (regularFont)
        io.FontDefault = io.Fonts->AddFontFromFileTTF(regularFont, 16.f);
    if (!io.FontDefault)
        io.FontDefault = io.Fonts->AddFontDefault();
    if (boldFont)
        titleFont = io.Fonts->AddFontFromFileTTF(boldFont, 16.f);
    if (!titleFont)
        titleFont = io.FontDefault;
    arctic_ui::headingFont = titleFont;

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
bool DockTile(const arctic_shell::Canvas& shell, const char* label, arctic_tabs::Icon icon,
              float y, bool selected)
{
    using namespace arctic_shell::metrics;
    const float unit = arctic_controls::layoutScale;
    const auto min = shell.P(TabLeft, y);
    const auto max = shell.P(TabLeft + TabSize, y + TabSize);
    ImGui::SetCursorScreenPos(min);
    const bool clicked = ImGui::InvisibleButton(label, {max.x - min.x, max.y - min.y},
                                                ImGuiButtonFlags_EnableNav);
    const bool hovered = ImGui::IsItemHovered();
    const float blend = arctic_ui::Animate(ImGui::GetID(label), selected ? 1.f : hovered ? .2f : 0.f, arctic_ui::animationsEnabled);
    if (blend > .001f)
    {
        const float rounding = appearance::Round(8.f) * unit;
        arctic_ui::SelectionGlow(shell.draw, min, max, unit, .65f * blend);
        shell.draw->AddRectFilled(min, max, ImGui::GetColorU32(arctic_theme::Tone(arctic_theme::Accent(), .2f, blend)), rounding);
        shell.draw->AddRect(min, max, ImGui::GetColorU32(arctic_theme::Tone(arctic_theme::Accent(), 1.f, blend)), rounding);
    }
    arctic_tabs::DrawIcon(shell.draw, icon, {(min.x + max.x) * .5f, (min.y + max.y) * .5f},
                         unit * (selected || hovered ? 1.03f : .95f),
                         selected ? arctic_shell::Text : arctic_shell::Muted);
    ImGui::SetItemTooltip("%s", label);
    return clicked;
}

void HideMenuButton(Preview& ui, const arctic_shell::Canvas& shell)
{
    using namespace arctic_shell::metrics;
    const float unit = arctic_controls::layoutScale;
    const auto at = shell.P(CanvasWidth - 56.25f, 12.5f);
    const float width = 34.375f * shell.scale;
    const ImVec2 end{at.x + width, at.y + width};
    ImGui::SetCursorScreenPos(at);
    if (ImGui::InvisibleButton("##power", {width, width}, ImGuiButtonFlags_EnableNav))
        ImGui::OpenPopup("##hideMenu");
    const bool hovered = ImGui::IsItemHovered();
    const float rounding = appearance::Round(6.25f) * shell.scale;
    shell.draw->AddRectFilled(at, end, ImGui::GetColorU32(arctic_theme::Button()), rounding);
    shell.draw->AddRect(at, end, hovered ? shell.AccentTone() : ImGui::GetColorU32(arctic_theme::Border()), rounding);
    const ImVec2 center{at.x + width * .5f, at.y + width * .5f};
    shell.draw->PathArcTo(center, 9.f * unit, -.9f, 4.04f, 24);
    shell.draw->PathStroke(shell.AccentTone(), 0, 1.8f * unit);
    shell.draw->AddLine({center.x, center.y - 11.f * unit}, {center.x, center.y - 2.f * unit},
                        shell.AccentTone(), 1.8f * unit);

    ImGui::SetNextWindowPos({end.x, end.y + 8.f * unit}, ImGuiCond_Appearing, {1, 0});
    if (ImGui::BeginPopup("##hideMenu"))
    {
        ImGui::TextUnformatted("Hide menu?");
        ImGui::TextDisabled("Press F1 to reopen Arctic Internal.");
        if (arctic_ui::Button("Cancel"))
            ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if (arctic_ui::Button("Hide menu"))
        {
            ui.menuVisible = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
}

void DrawMenu(bool startInSettings, bool startInConfig, bool startInLibrary)
{
    using namespace arctic_shell::metrics;
    static Preview ui;
    if (ImGui::GetFrameCount() == 1)
        ui.libraryVisible = startInLibrary;
    if (ImGui::GetFrameCount() == 1 && (startInSettings || startInConfig))
    {
        ui.page = 3;
        ui.configSection = startInConfig;
    }

    auto* viewport = ImGui::GetMainViewport();
    const float scale = std::max(.1f, std::min({ReferenceScale, (viewport->WorkSize.x - 20.f) / CanvasWidth,
                                               (viewport->WorkSize.y - 20.f) / CanvasHeight}));
    const float unit = scale * ControlScale;
    const ImVec4 accent{ui.settings.accent[0], ui.settings.accent[1], ui.settings.accent[2], 1};
    appearance::options = ui.settings.surface;
    arctic_controls::SetScale(unit, 1.f, appearance::options.fontScale);
    arctic_theme::menuAccent = accent;
    arctic_ui::animationsEnabled = ui.settings.animations;
    if (ImGui::IsKeyPressed(ImGuiKey_F1, false) || ImGui::IsKeyPressed(ImGuiKey_Insert, false))
        ui.menuVisible = !ui.menuVisible;
    if (ui.settings.watermark)
        base_ui::RenderWatermark(ui.settings.showFps, accent);
    if (!ui.menuVisible)
    {
        ui.panels[ui.page].Cancel();
        return;
    }

    const ImVec2 size{CanvasWidth * scale, CanvasHeight * scale};
    const ImVec2 center{(viewport->WorkSize.x - MainWidth * scale) * .5f - DockOffset * scale,
                        (viewport->WorkSize.y - size.y) * .5f};
    const ImVec2 position{
        viewport->WorkPos.x + std::clamp(center.x + ui.dragOffset.x, 0.f, std::max(0.f, viewport->WorkSize.x - size.x)),
        viewport->WorkPos.y + std::clamp(center.y + ui.dragOffset.y, 0.f, std::max(0.f, viewport->WorkSize.y - size.y))
    };
    ui.dragOffset = {position.x - viewport->WorkPos.x - center.x, position.y - viewport->WorkPos.y - center.y};
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_CheckMark, accent);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, arctic_theme::Translucent(arctic_theme::Panel(), appearance::options.opacity));
    const float pad = arctic_controls::LayoutGrid(ui::CARD_PAD);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {pad, pad});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, arctic_controls::LayoutGrid(ui::CARD_RADIUS));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, appearance::Round(5.f) * unit);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, appearance::Round(9.f) * unit);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8.f * unit, 6.f * unit});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6.f * unit, 4.f * unit});
    ImFont* regular = ImGui::GetIO().FontDefault;
    ImGui::PushFont(regular, arctic_controls::LabelSize * arctic_controls::scale);

    if (ImGui::Begin("##arctic-l4d", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse))
    {
        auto* draw = ImGui::GetWindowDrawList();
        const arctic_shell::Canvas shell{draw, position, scale, regular, titleFont};
        draw->PushClipRect(position, shell.P(CanvasWidth, CanvasHeight), false);
        shell.Shell("ARCTIC", "INTERNAL");
        draw->PopClipRect();

        ImGui::SetCursorScreenPos(shell.P(10, 4));
        ImGui::InvisibleButton("##moveArctic", {(SearchLeft - 24.f) * scale, 51.f * scale});
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
        {
            const auto delta = ImGui::GetIO().MouseDelta;
            ui.dragOffset.x += delta.x;
            ui.dragOffset.y += delta.y;
        }

        HideMenuButton(ui, shell);
        using Icon = arctic_tabs::Icon;
        constexpr int dockPages[] = {0, 2, 1};
        constexpr Icon dockIcons[] = {Icon::Player, Icon::View, Icon::World};
        for (int slot = 0; slot < IM_ARRAYSIZE(dockPages); ++slot)
        {
            const int page = dockPages[slot];
            if (DockTile(shell, pages[page], dockIcons[slot], FirstTabY + TabPitch * slot,
                         !ui.libraryVisible && ui.page == page))
            {
                ui.panels[ui.page].Cancel();
                ui.page = page;
                ui.libraryVisible = false;
                ui.search[0] = ui.filter[0] = '\0';
            }
        }
        if (DockTile(shell, "Feature Library", Icon::Effects, FirstTabY + TabPitch * IM_ARRAYSIZE(dockPages),
                     ui.libraryVisible))
        {
            ui.panels[ui.page].Cancel();
            ui.libraryVisible = true;
            ui.search[0] = ui.filter[0] = '\0';
        }
        const auto action = profile_tile::Draw(shell.P(TabLeft, CanvasHeight - TabSize - 14.f * ControlScale),
                                                unit, ui.page == 3 && !ui.libraryVisible);
        ui.settings.accent = {arctic_theme::menuAccent.x, arctic_theme::menuAccent.y, arctic_theme::menuAccent.z};
        if (action != profile_tile::Action::None)
        {
            ui.panels[ui.page].Cancel();
            ui.page = 3;
            ui.configSection = action == profile_tile::Action::Config;
            ui.libraryVisible = false;
            ui.search[0] = ui.filter[0] = '\0';
        }

        const auto searchAt = shell.P(SearchLeft, 12.5f);
        ImGui::SetCursorScreenPos(searchAt);
        ImGui::SetNextItemWidth(SearchWidth * scale);
        ImGui::PushFont(regular, 14.f * unit);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, appearance::Round(8.f) * unit);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {40.f * unit, 14.f * unit});
        if ((ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeySuper) && ImGui::IsKeyPressed(ImGuiKey_K, false))
            ImGui::SetKeyboardFocusHere();
        const bool submitted = ImGui::InputTextWithHint("##filter", "Search all ARCTIC features...",
            ui.search, sizeof ui.search, ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::IsItemEdited())
            ui.filter[0] = '\0';
        const auto inputEnd = ImGui::GetItemRectMax();
        ImGui::PopStyleVar(2);
        ImGui::PopFont();
        const ImVec2 lens{searchAt.x + 20.f * unit, (searchAt.y + inputEnd.y) * .5f - 2.f * unit};
        draw->AddCircle(lens, 6.f * unit, arctic_shell::Muted, 24, 1.6f * unit);
        draw->AddLine({lens.x + 4.5f * unit, lens.y + 4.5f * unit},
                      {lens.x + 9.f * unit, lens.y + 9.f * unit}, arctic_shell::Muted, 1.6f * unit);
        if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            ui.search[0] = '\0';
        const bool searching = ui.search[0] != '\0';

        constexpr const char* subtitles[] = {"Survival, movement and camera controls.",
            "Director controls, sample spawns and difficulty.", "Player overlay and watermark settings.",
            "Appearance and configurations."};
        const char* title = searching ? "Search results" : ui.libraryVisible ? "FEATURE LIBRARY" : ui.page == 3 ? "PROFILE" : pages[ui.page];
        const char* subtitle = searching ? "Find settings across every tab." :
                               ui.libraryVisible ? "Browse the existing feature reference." : subtitles[ui.page];
        arctic_controls::PageTitle(draw, regular, shell.P(98.f, 75.78125f), title, subtitle,
                                   shell.AccentTone(), arctic_shell::Text);

        if (!searching && !ui.libraryVisible && ui.filter[0])
        {
            ImGui::SetCursorScreenPos(shell.P(CanvasWidth - 145.f, 82.f));
            if (arctic_ui::Button("Clear filter"))
                ui.filter[0] = '\0';
        }

        if (ui.libraryVisible && !searching)
        {
            constexpr float contentTop = 136.f;
            ImGui::SetCursorScreenPos(shell.P(98.f, contentTop));
            FeatureLibrary(ui, 1084.f * unit, (FooterY - contentTop - 24.f) * scale);
        }
        else if (ui.page == 3 && !searching)
            ProfilePage(ui, shell);
        else
        {
            constexpr float contentTop = 136.f;
            ImGui::SetCursorScreenPos(shell.P(98.f, contentTop));
            ImGui::BeginChild("Page", {1084.f * unit, (FooterY - contentTop - 24.f) * scale},
                              ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
            if (searching)
                SearchResults(ui, submitted);
            else
            {
                PageGrid grid{ui.panels[ui.page]};
                switch (ui.page)
                {
                case 0: Gameplay(ui, grid); break;
                case 1: Director(ui, grid); break;
                case 2: Visuals(ui, grid); break;
                }
                grid.Finish();
            }
            ImGui::EndChild();

        }

        const float footerCentre = (FooterY + CanvasHeight) * .5f;
        ImGui::SetCursorScreenPos(shell.P(DockOffset + 28.f * ControlScale,
            footerCentre - arctic_ui::DropdownHeight() / (2.f * scale)));
        ProfilePicker(ui);
        const char* status = !ui.status.empty() ? ui.status.c_str()
                              : ui.settings.esp ? "ESP Enabled" : "ESP Disabled";
        const float statusFontSize = 12.f * unit;
        const auto textSize = regular->CalcTextSizeA(statusFontSize, FLT_MAX, 0, status);
        const auto right = shell.P(CanvasWidth - 32.f * ControlScale, footerCentre);
        const auto left = shell.P(DockOffset + 330.f * ControlScale, FooterY);
        const float x = std::max(left.x + 12.f * unit, right.x - textSize.x);
        draw->PushClipRect(left, {right.x, shell.P(0, CanvasHeight).y}, true);
        if (ui.settings.esp)
            draw->AddCircleFilled({x - 12.f * unit, right.y}, 3.f * unit, shell.AccentTone());
        draw->AddText(regular, statusFontSize, {x, right.y - textSize.y * .5f}, arctic_shell::Muted, status);
        draw->PopClipRect();
    }
    ImGui::End();
    ImGui::PopFont();
    ImGui::PopStyleVar(7);
    ImGui::PopStyleColor(2);
}
}
