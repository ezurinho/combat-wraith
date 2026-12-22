#pragma once

#include "accent.hpp"
#include "fonts_poppins.h"
#include "settings.hpp"

#include <imgui.h>

#include <chrono>
#include <cmath>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Visual language for the overlay.
//
// The palette is a token set, not a list of colours: widgets read from here, so
// retuning the look is one edit. The base is a near-black neutral warm-free
// slate, the accent comes from the saved accent row (carbon by default), and a
// cold cyan is reserved for values that come from the game (fps, player counts,
// camera mode) so "is this live?" is answered by colour, not by reading.
namespace theme {

inline ImVec4 rgba(int r, int g, int b, float a = 1.f)
{
    return ImVec4(static_cast<float>(r) / 255.f, static_cast<float>(g) / 255.f,
        static_cast<float>(b) / 255.f, a);
}

// ---- accent ----------------------------------------------------------------
//
// The tokens are not const: the menu offers one light theme, so `usePalette`
// rewrites them from `app::gSet.dark` before the style is applied. The dark
// values below are the default and the ones the overlay was tuned against.

inline ImVec4 accent = rgba(203, 213, 225);
inline ImVec4 accentDeep = rgba(71, 85, 105);
inline ImVec4 accentBright = rgba(241, 245, 249);
inline ImVec4 accentSoft = rgba(203, 213, 225, 0.13f);
inline ImVec4 accentLine = rgba(203, 213, 225, 0.28f);

// ---- state -----------------------------------------------------------------

inline ImVec4 live = rgba(94, 214, 234);
inline ImVec4 success = rgba(74, 222, 128);
inline ImVec4 warning = rgba(245, 185, 66);
inline ImVec4 danger = rgba(248, 113, 113);

// ---- text ------------------------------------------------------------------

inline ImVec4 text = rgba(236, 237, 242);
inline ImVec4 textMuted = rgba(154, 160, 180);
inline ImVec4 textDim = rgba(128, 135, 158);

// ---- surfaces --------------------------------------------------------------

inline ImVec4 windowBg = rgba(12, 13, 17, 0.985f);
inline ImVec4 headerBg = rgba(255, 255, 255, 0.018f);
inline ImVec4 sidebarBg = rgba(6, 7, 10, 0.45f);
inline ImVec4 surface = rgba(255, 255, 255, 0.034f);
inline ImVec4 surfaceHover = rgba(255, 255, 255, 0.062f);
inline ImVec4 surfaceActive = rgba(255, 255, 255, 0.09f);
inline ImVec4 track = rgba(0, 0, 0, 0.34f);
inline ImVec4 border = rgba(255, 255, 255, 0.07f);
inline ImVec4 borderStrong = rgba(255, 255, 255, 0.13f);
inline ImVec4 highlight = rgba(255, 255, 255, 0.055f); // 1 px top edge of a card

// ---- geometry --------------------------------------------------------------

inline constexpr float radiusWindow = 10.f;
inline constexpr float radiusCard = 8.f;
inline constexpr float radiusControl = 6.f;
inline constexpr float radiusPill = 999.f;

inline constexpr float sidebarWidth = 158.f;
inline constexpr float headerHeight = 54.f;

// ---- palette ---------------------------------------------------------------

// One function, both palettes: a widget never reads a colour from a branch, so
// the light theme cannot leave a surface behind. The light values only need to
// pass contrast; they do not try to be a second design.
// Seconds on the animation clock; 0 freezes an RGB accent on its base hue.
inline float animationTime()
{
#ifdef _WIN32
    BOOL enabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) && !enabled)
        return 0.f;
    static const auto started = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(std::chrono::steady_clock::now() - started).count();
#else
    return 0.f;
#endif
}

inline void usePalette(bool dark, int accentMode = 0, float timeSeconds = 0.f)
{
    const accent::Set a = accent::palette(accentMode, dark, timeSeconds);
    accent = rgba(a.accent.r, a.accent.g, a.accent.b);
    accentDeep = rgba(a.deep.r, a.deep.g, a.deep.b);
    accentBright = rgba(a.bright.r, a.bright.g, a.bright.b);
    accentSoft = rgba(a.accent.r, a.accent.g, a.accent.b, dark ? 0.13f : 0.10f);
    accentLine = rgba(a.accent.r, a.accent.g, a.accent.b, static_cast<float>(a.lineAlpha) / 255.f);
    if (dark) {
        live = rgba(94, 214, 234);
        success = rgba(74, 222, 128);
        warning = rgba(245, 185, 66);
        danger = rgba(248, 113, 113);
        text = rgba(240, 242, 247);
        textMuted = rgba(158, 168, 188);
        textDim = rgba(122, 133, 156);
        windowBg = rgba(11, 14, 20, 0.99f);
        headerBg = rgba(255, 255, 255, 0.024f);
        sidebarBg = rgba(7, 9, 14, 0.9f);
        surface = rgba(255, 255, 255, 0.04f);
        surfaceHover = rgba(255, 255, 255, 0.07f);
        surfaceActive = rgba(255, 255, 255, 0.1f);
        track = rgba(0, 0, 0, 0.43f);
        border = rgba(148, 163, 184, 0.14f);
        borderStrong = rgba(148, 163, 184, 0.26f);
        highlight = rgba(255, 255, 255, 0.055f);
    } else {
        live = rgba(12, 120, 150);
        success = rgba(22, 140, 60);
        warning = rgba(150, 100, 10);
        danger = rgba(190, 40, 40);
        text = rgba(24, 26, 34);
        textMuted = rgba(84, 90, 108);
        textDim = rgba(108, 114, 132);
        windowBg = rgba(244, 245, 248, 0.99f);
        headerBg = rgba(0, 0, 0, 0.024f);
        sidebarBg = rgba(234, 236, 241, 0.95f);
        surface = rgba(15, 23, 42, 0.04f);
        surfaceHover = rgba(15, 23, 42, 0.07f);
        surfaceActive = rgba(15, 23, 42, 0.1f);
        track = rgba(15, 23, 42, 0.09f);
        border = rgba(15, 23, 42, 0.11f);
        borderStrong = rgba(15, 23, 42, 0.2f);
        highlight = rgba(15, 23, 42, 0.04f);
    }
}

// ---- fonts -----------------------------------------------------------------

inline ImFont* fontSmall = nullptr; // 15 px, labels and values
inline ImFont* fontBody = nullptr;  // 17 px, default
inline ImFont* fontTitle = nullptr; // 21 px, headings and the HUD

inline void applyStyle()
{
    usePalette(app::gSet.dark.load(), app::gSet.accent.load(), animationTime());
    ImGuiStyle& s = ImGui::GetStyle();
    s.FramePadding = ImVec2(12, 7);
    s.ItemSpacing = ImVec2(8, 8);
    s.ItemInnerSpacing = ImVec2(6, 5);
    s.FrameRounding = radiusControl;
    s.WindowRounding = radiusWindow;
    s.WindowBorderSize = 0.f;
    s.PopupBorderSize = 1.f;
    s.WindowPadding = ImVec2(14, 14);
    s.ChildBorderSize = 1.f;
    s.ChildRounding = radiusCard;
    s.PopupRounding = radiusCard;
    s.GrabRounding = radiusControl;
    s.TabRounding = radiusControl;
    s.ScrollbarRounding = radiusPill;
    s.ScrollbarSize = 4.f;
    s.SeparatorTextPadding = ImVec2(10, 10);
    s.SeparatorTextBorderSize = 1.f;
    s.WindowTitleAlign = ImVec2(0.f, 0.5f);
    s.ButtonTextAlign = ImVec2(0.5f, 0.5f);

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = text;
    c[ImGuiCol_TextDisabled] = textDim;
    c[ImGuiCol_WindowBg] = windowBg;
    c[ImGuiCol_ChildBg] = rgba(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = rgba(16, 17, 22, 0.98f);
    c[ImGuiCol_Border] = border;
    c[ImGuiCol_BorderShadow] = rgba(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = track;
    c[ImGuiCol_FrameBgHovered] = rgba(255, 255, 255, 0.07f);
    c[ImGuiCol_FrameBgActive] = rgba(255, 255, 255, 0.10f);
    c[ImGuiCol_TitleBg] = windowBg;
    c[ImGuiCol_TitleBgActive] = windowBg;
    c[ImGuiCol_TitleBgCollapsed] = windowBg;
    c[ImGuiCol_MenuBarBg] = headerBg;
    c[ImGuiCol_ScrollbarBg] = rgba(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = accentLine;
    c[ImGuiCol_ScrollbarGrabHovered] = accent;
    c[ImGuiCol_ScrollbarGrabActive] = accentBright;
    c[ImGuiCol_CheckMark] = accent;
    c[ImGuiCol_SliderGrab] = accent;
    c[ImGuiCol_SliderGrabActive] = accentBright;
    c[ImGuiCol_Button] = surfaceHover;
    c[ImGuiCol_ButtonHovered] = surfaceActive;
    c[ImGuiCol_ButtonActive] = accentSoft;
    c[ImGuiCol_Header] = surface;
    c[ImGuiCol_HeaderHovered] = surfaceHover;
    c[ImGuiCol_HeaderActive] = accentSoft;
    c[ImGuiCol_Separator] = border;
    c[ImGuiCol_SeparatorHovered] = accentLine;
    c[ImGuiCol_SeparatorActive] = accent;
    c[ImGuiCol_ResizeGrip] = rgba(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered] = accentLine;
    c[ImGuiCol_ResizeGripActive] = accent;
    c[ImGuiCol_Tab] = rgba(0, 0, 0, 0);
    c[ImGuiCol_TabHovered] = surfaceHover;
    c[ImGuiCol_TabActive] = accentSoft;
    c[ImGuiCol_TabUnfocused] = rgba(0, 0, 0, 0);
    c[ImGuiCol_TabUnfocusedActive] = surface;
    c[ImGuiCol_PlotLines] = accent;
    c[ImGuiCol_PlotHistogram] = accent;
    c[ImGuiCol_TextSelectedBg] = accentLine;
    c[ImGuiCol_NavHighlight] = accent;
    c[ImGuiCol_ModalWindowDimBg] = rgba(0, 0, 0, 0.55f);
}

// Three sizes from the two embedded Poppins faces: 15 px for labels and values,
// 17 px as the default, 21 px for headings and the HUD line. The atlas borrows
// the raw bytes, which live for the whole process.
inline void loadFonts()
{
    ImGuiIO& io = ImGui::GetIO();

    ImFontConfig cfg{};
    cfg.FontDataOwnedByAtlas = false;
    cfg.OversampleH = 1;
    cfg.OversampleV = 1;
    cfg.PixelSnapH = true;

    const ImWchar* ranges = io.Fonts->GetGlyphRangesDefault();
    fontSmall = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(kPoppinsRegular),
        static_cast<int>(kPoppinsRegularSize), 15.f, &cfg, ranges);
    fontBody = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(kPoppinsRegular),
        static_cast<int>(kPoppinsRegularSize), 17.f, &cfg, ranges);
    fontTitle = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(kPoppinsMedium),
        static_cast<int>(kPoppinsMediumSize), 21.f, &cfg, ranges);

    if (fontBody) io.FontDefault = fontBody;
}

} // namespace theme
