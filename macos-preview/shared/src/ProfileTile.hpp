#pragma once
#include "ColourPicker.hpp"

namespace profile_tile {
inline void Portrait(ImDrawList* draw, ImVec2 mid, float unit) {
    const float r = 19*unit;
    const ImU32 ink = ImGui::GetColorU32(arctic_theme::Muted());
    draw->AddCircleFilled(mid,r,ImGui::GetColorU32(arctic_theme::Button()),32);
    draw->AddCircleFilled({mid.x,mid.y-5*unit},4.4f*unit,ink,20);
    draw->AddBezierCubic({mid.x-9*unit,mid.y+10*unit},{mid.x-9*unit,mid.y+unit},
                         {mid.x+9*unit,mid.y+unit},{mid.x+9*unit,mid.y+10*unit},ink,1.7f*unit);
    draw->AddCircle(mid,r,ImGui::GetColorU32(arctic_theme::Translucent(arctic_theme::Accent(),.7f)),36,unit);
}
enum class Action { None, Appearance, Config };
inline Action Draw(ImVec2 at, float unit, bool current) {
    const float tile = 52*unit;
    const ImVec2 end{at.x+tile,at.y+tile};
    ImGui::SetCursorScreenPos(at);
    if (ImGui::InvisibleButton("##profileAvatarTile",{tile,tile},ImGuiButtonFlags_EnableNav))
        ImGui::OpenPopup("##profileSettings");
    const bool open = ImGui::IsPopupOpen("##profileSettings");
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at,end,ImGui::GetColorU32(arctic_theme::Header()),appearance::Round(8)*unit);
    draw->AddRect(at,end,ImGui::GetColorU32(current || open || ImGui::IsItemHovered() ?
                  arctic_theme::Accent() : arctic_theme::Border()),appearance::Round(8)*unit);
    Portrait(draw,{at.x+tile*.5f,at.y+tile*.5f},unit);
    if (!open) return Action::None;
    Action result = Action::None;
    ImGui::SetNextWindowPos({end.x+12*unit,end.y},ImGuiCond_Always,{0,1});
    ImGui::SetNextWindowSize({260*unit,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{12*unit,12*unit});
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding,appearance::Round(9)*unit);
    ImGui::PushStyleColor(ImGuiCol_PopupBg,arctic_theme::Header());
    if (ImGui::BeginPopup("##profileSettings",ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize)) {
        const auto start = ImGui::GetCursorScreenPos();
        Portrait(ImGui::GetWindowDrawList(),{start.x+19*unit,start.y+19*unit},unit);
        ImGui::Dummy({38*unit,38*unit});
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextUnformatted("ARCTIC INTERNAL");
        ImGui::TextDisabled("Local profile");
        ImGui::EndGroup();
        ImGui::Separator();
        static bool details = false;
        if (arctic_ui::ProfileMenuRow("profileDetails","Profile settings",details,unit)) details = !details;
        if (details)
            ImGui::TextWrapped("This preview uses the default local avatar.");
        bool accent = false;
        if (arctic_ui::ProfileMenuRow("profileAppearance","Appearance",false,unit,true,&accent)) result = Action::Appearance;
        if (accent) ImGui::OpenPopup("##profileAccentPicker");
        if (ImGui::IsPopupOpen("##profileAccentPicker")) {
            arctic_colour::PopupStyle style(unit);
            if (ImGui::BeginPopup("##profileAccentPicker")) {
                arctic_colour::Draw(&arctic_theme::menuAccent.x,unit,false,&arctic_theme::defaultAccent.x);
                ImGui::EndPopup();
            }
        }
        if (arctic_ui::ProfileMenuRow("profileConfig","Config",false,unit)) result = Action::Config;
        if (result != Action::None || (!ImGui::IsPopupOpen("##profileAccentPicker") &&
            ImGui::IsKeyPressed(ImGuiKey_Escape,false))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    return result;
}
} // namespace profile_tile
