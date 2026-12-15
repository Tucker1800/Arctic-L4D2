#pragma once
#include "ArcticUiControls.hpp"
#include "imgui_internal.h"

namespace arctic_shell {
namespace metrics {
constexpr float DockOffset = 75.f;
constexpr float MainWidth = 890.625f;
constexpr float ReferenceScale = .96f;
// Convert the legacy canvas units to CS2's 75% typography/control scale.
constexpr float ControlScale = .75f / ReferenceScale;
constexpr float CanvasWidth = DockOffset + MainWidth;
constexpr float ContentOffset = -1.125f;
constexpr float SearchWidth = 367.1875f;
constexpr float SearchLeft = CanvasWidth - 21.875f - 407.8125f;
constexpr float DockLeft = 5.f;
constexpr float DockWidth = 59.375f;
constexpr float DockTop = 179.6875f;
constexpr float DockBottom = 484.375f;
constexpr float TabSize = 40.625f;
constexpr float TabPitch = 48.4375f;
constexpr float TabLeft = 17.1875f;
constexpr float FirstTabY = 78.125f;
constexpr float FooterY = 604.6875f;
constexpr float CanvasHeight = 650.f;
} // namespace metrics

constexpr ImU32 Text = IM_COL32(245, 245, 245, 255);
constexpr ImU32 Muted = IM_COL32(160, 160, 165, 255);

// Shell geometry and rendering adapted from Arctic-Icarus trainer_theme.h.
struct Canvas {
    ImDrawList* draw;
    ImVec2 origin;
    float scale;
    ImFont* regular;
    ImFont* bold;

    ImVec2 P(float x, float y) const
    {
        return {origin.x + x * scale, origin.y + y * scale};
    }

    ImU32 AccentTone() const { return ImGui::GetColorU32(arctic_theme::Accent()); }

    void Shell(const char* title, const char* subtitle) const {
        using namespace metrics;
        const float unit = arctic_controls::layoutScale;
        const auto a = P(0, 0), b = P(CanvasWidth, CanvasHeight);
        const float radius = appearance::Round(22.f) * unit;
        const auto border = ImGui::GetColorU32(arctic_theme::Border());
        const float opacity = appearance::options.opacity;
        draw->AddRectFilled(a, b, ImGui::GetColorU32(arctic_theme::Translucent(arctic_theme::Surface(), opacity)), radius);
        const auto left = ImGui::GetColorU32(arctic_theme::Tone(arctic_theme::Header(), 1.35f, opacity));
        const auto right = ImGui::GetColorU32(arctic_theme::Tone(arctic_theme::Header(), .85f, opacity));
        const int first = draw->VtxBuffer.Size;
        draw->AddRectFilled(a, {b.x, a.y + 76 * unit}, left, radius, ImDrawFlags_RoundCornersTop);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(draw, first, draw->VtxBuffer.Size, a, {b.x, a.y}, left, right);
        draw->AddRect({a.x+.5f,a.y+.5f}, {b.x-.5f,b.y-.5f}, border, std::max(0.f,radius-.5f));
        arctic_theme::AccentLine(draw,P(1,59.375f),P(CanvasWidth-1,59.375f),AccentTone(),unit,arctic_theme::rgbEnabled);
        draw->AddLine(P(DockOffset,60.15625f),P(DockOffset,CanvasHeight-1),border,unit);
        arctic_theme::Background(draw,P(DockOffset+1,60.15625f),P(CanvasWidth-1,FooterY-1),unit);
        draw->AddLine(P(DockOffset,FooterY),P(CanvasWidth-1,FooterY),border,unit);
        auto* face = bold ? bold : ImGui::GetFont();
        const auto extent = face->CalcTextSizeA(28*unit, FLT_MAX, 0, title);
        const float mid = a.y + 38*unit, brand = a.x + 32*unit;
        draw->AddText(face, 28*unit, {brand, mid-extent.y*.5f}, Text, title);
        const float divider = brand + extent.x + 14*unit;
        draw->AddLine({divider,mid-12*unit},{divider,mid+12*unit},AccentTone(),std::max(1.f,unit));
        draw->AddText(regular, 16*unit, {divider+12*unit,mid-8*unit}, AccentTone(), subtitle);
    }
};
} // namespace arctic_shell
