#pragma once
#include "ArcticUiControls.hpp"

namespace arctic_tabs {
enum class Icon { Player, World, View, Effects, Stats, Profiles, Appearance, Global, Target, None };

inline void DrawIcon(ImDrawList* draw, Icon icon, ImVec2 centre, float scale, ImU32 colour) {
    const auto p = [&](float x, float y) { return ImVec2(centre.x + x * scale, centre.y + y * scale); };
    const auto line = [&](float x, float y, float u, float v) {
        draw->AddLine(p(x, y), p(u, v), colour, 1.6f * scale);
    };
    switch (icon) {
    case Icon::None:
        break;
    case Icon::Target:
        draw->AddCircle(centre,8*scale,colour,28,1.6f*scale);
        draw->AddCircleFilled(centre,1.5f*scale,colour);
        line(-12,0,-5,0); line(5,0,12,0); line(0,-12,0,-5); line(0,5,0,12);
        break;
    case Icon::Global:
        draw->AddCircle(centre, 10 * scale, colour, 28, 1.6f * scale);
        draw->AddEllipse(centre, {4.5f * scale, 10 * scale}, colour, 0, 28, 1.6f * scale);
        line(-9, 0, 9, 0);
        line(-8, -5, 8, -5);
        line(-8, 5, 8, 5);
        break;
    case Icon::Player:
        draw->AddCircle(p(0, -6), 4.2f * scale, colour, 20, 1.6f * scale);
        draw->AddBezierCubic(p(-8, 8), p(-8, 0), p(8, 0), p(8, 8), colour, 1.6f * scale);
        break;
    case Icon::World:
        line(0, -10, 9, -5);
        line(9, -5, 9, 6);
        line(9, 6, 0, 11);
        line(0, 11, -9, 6);
        line(-9, 6, -9, -5);
        line(-9, -5, 0, -10);
        line(-9, -5, 0, 0);
        line(9, -5, 0, 0);
        line(0, 0, 0, 11);
        break;
    case Icon::View:
        draw->AddEllipse(centre, {11 * scale, 7 * scale}, colour, 0, 32, 1.6f * scale);
        draw->AddCircle(centre, 3.5f * scale, colour, 24, 1.6f * scale);
        break;
    case Icon::Stats:
        for (int i = 0; i < 3; ++i) {
            const float x = -9.f + 7.f*i;
            draw->AddRect(p(x, 2.f - 6.f*i), p(x+4.f, 9.f), colour, scale, 1.5f*scale);
        }
        break;
    case Icon::Effects:
        for (int i = 0; i < 3; ++i) {
            const float y = i * 5.f;
            line(0, -10 + y, 11, -5 + y);
            line(11, -5 + y, 0, y);
            line(0, y, -11, -5 + y);
            line(-11, -5 + y, 0, -10 + y);
        }
        break;
    case Icon::Profiles:
        line(-8,-10,8,-10); line(8,-10,8,10);
        line(8,10,-8,10); line(-8,10,-8,-10);
        line(-4, -4, 4, -4);
        line(-4, 1, 4, 1);
        line(-4, 6, 1, 6);
        break;
    case Icon::Appearance:
        draw->AddCircle(centre, 10 * scale, colour, 28, 1.6f * scale);
        draw->AddCircleFilled(p(-4, -3), 1.6f * scale, colour);
        draw->AddCircleFilled(p(4, -3), 1.6f * scale, colour);
        draw->AddCircleFilled(p(0, 4), 1.6f * scale, colour);
        break;
    }
}

inline bool Button(const char* label, Icon icon, ImVec2 min, ImVec2 max, bool selected, bool animate, float scale, float accentShade = 1.f) {
    constexpr int tabStyle = 0;
    ImGui::SetCursorScreenPos(min);
    const bool clicked = ImGui::InvisibleButton(label, {max.x - min.x, max.y - min.y}, ImGuiButtonFlags_EnableNav);
    const float target = selected ? 1.f : ImGui::IsItemHovered() ? .16f : 0.f;
    const float blend = arctic_ui::Animate(ImGui::GetID("tabHighlight"), target, animate);
    auto* draw = ImGui::GetWindowDrawList();
    const ImVec4 baseAccent = arctic_theme::Accent();
    const ImVec4 accent(baseAccent.x*accentShade,baseAccent.y*accentShade,baseAccent.z*accentShade,baseAccent.w);
    if (blend < .999f || tabStyle != 0) {
        draw->AddRectFilled(min, max, ImGui::GetColorU32(arctic_theme::Header()), appearance::Round(9) * scale);
        draw->AddRect(min, max, ImGui::GetColorU32(arctic_theme::Border()), appearance::Round(9) * scale);
    }
    if (tabStyle == 2) {
        if (blend > .001f)
            draw->AddLine({min.x, max.y}, {max.x, max.y},
                          ImGui::GetColorU32(arctic_theme::Translucent(accent, blend)), 3.f * scale);
    } else if (blend > .001f) {
        // Keep the edge crisp without submitting five nearly transparent rings per tab.
        if (tabStyle == 0)
            arctic_ui::GlassRect(draw, min, max, appearance::Round(9) * scale,
                                 arctic_theme::Tone(accent, .95f, blend),
                                 arctic_theme::Tone(accent, .76f, blend));
        const int first = draw->VtxBuffer.Size;
        draw->AddRect(min, max, ImGui::GetColorU32(arctic_theme::Tone(accent, 1.f, blend)),
                      appearance::Round(9) * scale);
        if (arctic_theme::rgbEnabled && accentShade == 1.f)
            arctic_theme::ShadeAccent(draw, first, 2.f);
    }
    const float fontSize = appearance::Font(14.f) * scale;
    const auto displayLabel = arctic_ui::UppercaseTitle(label);
    const auto textSize = ImGui::GetFont()->CalcTextSizeA(fontSize, FLT_MAX, 0, displayLabel.c_str());
    const float iconWidth = icon == Icon::None ? 0.f : 32.f * scale;
    const float left = (min.x + max.x - textSize.x - iconWidth) * .5f;
    const float middle = (min.y + max.y) * .5f;
    const ImU32 ink = ImGui::GetColorU32(arctic_theme::Text());
    if (icon != Icon::None)
        DrawIcon(draw, icon, {left + 11 * scale, middle}, scale, ink);
    draw->PushClipRect(min, max, true);
    arctic_ui::Text(draw,ImGui::GetFont(), fontSize, {left + iconWidth, middle - textSize.y * .5f}, ink, displayLabel.c_str());
    draw->PopClipRect();
    if (selected && tabStyle == 0) {
        const float x = (min.x + max.x) * .5f;
        draw->AddTriangleFilled({x - 7 * scale, max.y}, {x + 7 * scale, max.y}, {x, max.y + 7 * scale},
                                ImGui::GetColorU32(accent));
    }
    return clicked;
}
} // namespace arctic_tabs

