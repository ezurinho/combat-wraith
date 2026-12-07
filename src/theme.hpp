#pragma once

#include "fonts_poppins.h"

#include <imgui.h>

// Visual language for the overlay.
//
// The palette is a token set, not a list of colours: widgets read from here, so
// retuning the look is one edit. The base is a near-black neutral warm-free
// slate, the accent is the violet the kit shipped with, and a cold cyan is
// reserved for values that come from the game (fps, player counts, camera mode)
// so "is this live?" is answered by colour, not by reading.
namespace theme {

inline ImVec4 rgba(int r, int g, int b, float a = 1.f)
{
    return ImVec4(static_cast<float>(r) / 255.f, static_cast<float>(g) / 255.f,
        static_cast<float>(b) / 255.f, a);
}

// ---- accent ----------------------------------------------------------------

inline const ImVec4 accent = rgba(169, 139, 255);
inline const ImVec4 accentDeep = rgba(106, 71, 224);
inline const ImVec4 accentBright = rgba(203, 183, 255);
inline const ImVec4 accentSoft = rgba(169, 139, 255, 0.13f);
inline const ImVec4 accentLine = rgba(169, 139, 255, 0.28f);

// ---- state -----------------------------------------------------------------

inline const ImVec4 live = rgba(94, 214, 234);
inline const ImVec4 success = rgba(74, 222, 128);
inline const ImVec4 warning = rgba(245, 185, 66);
inline const ImVec4 danger = rgba(248, 113, 113);

// ---- text ------------------------------------------------------------------

inline const ImVec4 text = rgba(236, 237, 242);
inline const ImVec4 textMuted = rgba(154, 160, 180);
inline const ImVec4 textDim = rgba(105, 111, 132);

// ---- surfaces --------------------------------------------------------------

inline const ImVec4 windowBg = rgba(12, 13, 17, 0.985f);
inline const ImVec4 headerBg = rgba(255, 255, 255, 0.018f);
inline const ImVec4 sidebarBg = rgba(6, 7, 10, 0.45f);
inline const ImVec4 surface = rgba(255, 255, 255, 0.034f);
inline const ImVec4 surfaceHover = rgba(255, 255, 255, 0.062f);
inline const ImVec4 surfaceActive = rgba(255, 255, 255, 0.09f);
inline const ImVec4 track = rgba(0, 0, 0, 0.34f);
inline const ImVec4 border = rgba(255, 255, 255, 0.07f);
inline const ImVec4 borderStrong = rgba(255, 255, 255, 0.13f);
inline const ImVec4 highlight = rgba(255, 255, 255, 0.055f); // 1 px top edge of a card

// ---- geometry --------------------------------------------------------------

inline constexpr float radiusWindow = 14.f;
inline constexpr float radiusCard = 10.f;
inline constexpr float radiusControl = 8.f;
inline constexpr float radiusPill = 999.f;

inline constexpr float sidebarWidth = 158.f;
inline constexpr float headerHeight = 54.f;

// ---- fonts -----------------------------------------------------------------

inline ImFont* fontSmall = nullptr; // 15 px, labels and values
inline ImFont* fontBody = nullptr;  // 17 px, default
inline ImFont* fontTitle = nullptr; // 21 px, headings and the HUD

inline void applyStyle()
{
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
