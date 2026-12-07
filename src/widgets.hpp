#pragma once

#include "theme.hpp"

#include <imgui.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

// Custom widget kit for the menu.
//
// Everything here is built from the public ImGui API (InvisibleButton +
// ImDrawList) so the vendored kit tree does not have to be touched. Two rules
// keep the pages visually consistent and cheap to write:
//
//   * a row owns its whole line: the label is drawn on the left and the control
//     is right aligned, so no page has to position anything by hand;
//   * every state change is animated through anim(), which is frame-rate
//     independent, so a hover, a toggle or a page change glides instead of
//     snapping.
namespace widgets {

// ---- small helpers ---------------------------------------------------------

inline ImU32 col(const ImVec4& c, float alphaMul = 1.f)
{
    return ImGui::GetColorU32(ImVec4(c.x, c.y, c.z, c.w * alphaMul));
}

inline ImVec4 mix(const ImVec4& a, const ImVec4& b, float t)
{
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t,
        a.w + (b.w - a.w) * t);
}

inline ImVec4 fade(const ImVec4& c, float alpha)
{
    return ImVec4(c.x, c.y, c.z, c.w * alpha);
}

// Exponential smoothing: the same curve at 30, 60 or 240 fps.
inline float anim(ImGuiID id, float target, float speed, float snap = 0.0015f)
{
    static std::map<ImGuiID, float> store;
    float& value = store[id];
    const float dt = ImGui::GetIO().DeltaTime;
    const float step = dt > 0.f ? dt : 1.f / 60.f;
    value += (target - value) * (1.f - std::exp(-speed * step));
    if (std::fabs(target - value) < snap) value = target;
    return value;
}

inline ImVec2 measure(ImFont* font, float size, const char* text)
{
    return font ? font->CalcTextSizeA(size, 100000.f, 0.f, text) : ImGui::CalcTextSize(text);
}

inline void drawText(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 color, const char* text)
{
    if (!text || !text[0]) return;
    if (font)
        dl->AddText(font, size, pos, color, text);
    else
        dl->AddText(pos, color, text);
}

inline float textWidth(ImFont* font, float size, const char* text)
{
    return measure(font, size, text).x;
}

// Three stacked translucent rects read as a soft shadow without a shader.
inline void shadow(ImDrawList* dl, ImVec2 min, ImVec2 max, float rounding, float strength = 1.f)
{
    for (int i = 3; i >= 1; --i) {
        const float grow = static_cast<float>(i) * 3.f;
        dl->AddRectFilled(ImVec2(min.x - grow, min.y - grow + 2.f), ImVec2(max.x + grow, max.y + grow + 2.f),
            IM_COL32(0, 0, 0, static_cast<int>(9.f * strength)), rounding + grow);
    }
}

// ---- icons -----------------------------------------------------------------

enum class Icon {
    None,
    Eye,
    Crosshair,
    Radar,
    Nut,
    Sliders,
    Info,
    Power,
    Check,
    Chevron,
    Close,
    Bolt,
};

// Stroke paths on a 16x16 grid: drawn as polylines so the icons stay crisp at
// any size, need no icon font and cost no atlas space.
inline void icon(Icon id, ImVec2 center, float size, ImU32 color, float thickness = 1.6f)
{
    if (id == Icon::None) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float u = size / 16.f;
    const ImVec2 c = center;

    auto at = [&](float x, float y) { return ImVec2(c.x + (x - 8.f) * u, c.y + (y - 8.f) * u); };

    switch (id) {
    case Icon::Eye: {
        ImVec2 upper[9];
        ImVec2 lower[9];
        for (int i = 0; i < 9; ++i) {
            const float t = static_cast<float>(i) / 8.f;
            const float x = 1.5f + t * 13.f;
            const float curve = 4.2f * std::sin(t * 3.14159f);
            upper[i] = at(x, 8.f - curve);
            lower[i] = at(x, 8.f + curve);
        }
        dl->AddPolyline(upper, 9, color, 0, thickness);
        dl->AddPolyline(lower, 9, color, 0, thickness);
        dl->AddCircleFilled(at(8.f, 8.f), 2.1f * u, color, 16);
        break;
    }
    case Icon::Crosshair: {
        dl->AddCircle(c, 5.6f * u, color, 24, thickness);
        dl->AddLine(at(8.f, 8.f - 5.6f - 2.2f), at(8.f, 8.f - 5.6f + 0.6f), color, thickness);
        dl->AddLine(at(8.f, 8.f + 5.6f - 0.6f), at(8.f, 8.f + 5.6f + 2.2f), color, thickness);
        dl->AddLine(at(8.f - 5.6f - 2.2f, 8.f), at(8.f - 5.6f + 0.6f, 8.f), color, thickness);
        dl->AddLine(at(8.f + 5.6f - 0.6f, 8.f), at(8.f + 5.6f + 2.2f, 8.f), color, thickness);
        dl->AddCircleFilled(c, 1.3f * u, color, 12);
        break;
    }
    case Icon::Radar: {
        dl->AddCircle(c, 6.4f * u, color, 28, thickness);
        dl->AddCircle(c, 1.1f * u, color, 10, thickness);
        const ImVec2 sweep = at(8.f + 5.2f, 8.f - 3.4f);
        dl->AddLine(c, sweep, color, thickness);
        dl->AddCircleFilled(sweep, 1.4f * u, color, 10);
        break;
    }
    case Icon::Nut: {
        ImVec2 hex[7];
        for (int i = 0; i < 6; ++i) {
            const float a = 3.14159f / 6.f + static_cast<float>(i) * 3.14159f / 3.f;
            hex[i] = at(8.f + 6.2f * std::cos(a), 8.f + 6.2f * std::sin(a));
        }
        hex[6] = hex[0];
        dl->AddPolyline(hex, 7, color, 0, thickness);
        dl->AddCircleFilled(c, 2.2f * u, color, 16);
        break;
    }
    case Icon::Sliders: {
        for (int i = 0; i < 3; ++i) {
            const float y = 3.2f + static_cast<float>(i) * 4.8f;
            const float knob = (i == 0) ? 5.6f : (i == 1 ? 10.2f : 7.4f);
            dl->AddLine(at(1.6f, y), at(14.4f, y), color, thickness * 0.8f);
            dl->AddCircleFilled(at(knob, y), 1.9f * u, color, 14);
        }
        break;
    }
    case Icon::Info: {
        dl->AddCircle(c, 6.4f * u, color, 28, thickness);
        dl->AddCircleFilled(at(8.f, 4.9f), 0.95f * u, color, 10);
        dl->AddLine(at(8.f, 7.4f), at(8.f, 11.4f), color, thickness);
        break;
    }
    case Icon::Power: {
        dl->PushClipRect(at(1.f, 1.f), at(15.f, 9.2f), true);
        dl->AddCircle(c, 5.6f * u, color, 28, thickness);
        dl->PopClipRect();
        dl->AddLine(at(8.f, 1.4f), at(8.f, 7.6f), color, thickness);
        break;
    }
    case Icon::Check: {
        const ImVec2 points[]{ at(3.4f, 8.4f), at(6.6f, 11.6f), at(12.6f, 4.6f) };
        dl->AddPolyline(points, 3, color, 0, thickness * 1.15f);
        break;
    }
    case Icon::Chevron: {
        const ImVec2 points[]{ at(5.4f, 7.f), at(8.f, 9.8f), at(10.6f, 7.f) };
        dl->AddPolyline(points, 3, color, 0, thickness);
        break;
    }
    case Icon::Close: {
        dl->AddLine(at(4.4f, 4.4f), at(11.6f, 11.6f), color, thickness);
        dl->AddLine(at(11.6f, 4.4f), at(4.4f, 11.6f), color, thickness);
        break;
    }
    case Icon::Bolt: {
        const ImVec2 points[]{ at(9.2f, 1.8f), at(4.6f, 8.6f), at(8.2f, 8.6f), at(6.8f, 14.2f),
            at(11.4f, 7.2f), at(7.8f, 7.2f), at(9.2f, 1.8f) };
        dl->AddPolyline(points, 7, color, 0, thickness * 0.95f);
        break;
    }
    default: break;
    }
}

// ---- layout ----------------------------------------------------------------

// Line metrics. One place, so a label always sits on the same baseline as its
// control and cards stay in a predictable rhythm.
inline constexpr float rowHeight = 34.f;
inline constexpr float cardPadding = 13.f;
inline constexpr float cardGap = 12.f;
inline constexpr float titleHeight = 26.f;
inline constexpr float labelWidth = 150.f;
inline constexpr float toggleWidth = 38.f;
inline constexpr float toggleHeight = 21.f;
inline constexpr float valueChipWidth = 62.f;
inline constexpr float chipWidth = 132.f;

// Horizontal breathing room added by an enclosing card. beginRow subtracts it so
// a control never touches the card edge.
inline float gInset = 0.f;

// Column the rows start and end at. A widget that registers a hit area moves the
// ImGui cursor to that area, so the row cannot trust GetCursorScreenPos() for x:
// only the enclosing card knows where the column is. Zero means "no card", and
// the cursor decides.
inline float gRowLeft = 0.f;
inline float gRowRight = 0.f;

struct Row {
    ImVec2 min;
    ImVec2 max;
    float width = 0.f;
    float centerY = 0.f;
    ImDrawList* dl = nullptr;
};

inline Row beginRow(float height = rowHeight)
{
    Row row{};
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float left = gRowLeft > 0.f ? gRowLeft : at.x;
    const float right = gRowRight > 0.f ? gRowRight
                                       : left + ImGui::GetContentRegionAvail().x - gInset;
    row.min = ImVec2(left, at.y);
    row.width = right - left > 0.f ? right - left : 0.f;
    row.max = ImVec2(right, at.y + height);
    row.centerY = row.min.y + height * 0.5f;
    row.dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(ImVec2(row.min.x, row.min.y + height));
    return row;
}

inline void label(const Row& row, const char* text, bool dim = false)
{
    const ImVec2 size = measure(theme::fontSmall, 15.f, text);
    drawText(row.dl, theme::fontSmall, 15.f, ImVec2(row.min.x, row.centerY - size.y * 0.5f),
        dim ? col(theme::textDim) : col(theme::textMuted), text);
}

// Registers a hit area for the given rect and puts the cursor back where it was.
// Without the restore, every widget would leave the cursor at its own control,
// and the next row would inherit that x and y instead of the row advance.
inline bool hit(const char* id, ImVec2 min, ImVec2 max, bool* hovered = nullptr, bool* held = nullptr)
{
    const ImVec2 resume = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(min);
    ImGui::InvisibleButton(id, ImVec2(max.x - min.x, max.y - min.y));
    const bool hoveredNow = ImGui::IsItemHovered();
    const bool heldNow = ImGui::IsItemActive();
    const bool clicked = ImGui::IsItemClicked();
    ImGui::SetCursorScreenPos(resume);
    if (hovered) *hovered = hoveredNow;
    if (held) *held = heldNow;
    return clicked;
}

// ---- card ------------------------------------------------------------------

struct Card {
    ImVec2 start;
    float width = 0.f;
    float pad = cardPadding;
    float outside = 0.f;
    float outerLeft = 0.f;
    float outerRight = 0.f;
    ImDrawList* dl = nullptr;
    std::string id;
    bool open = false;
};

// A card sizes itself to its content: the surface is drawn in the background
// channel after the items have been submitted, so no page has to know a height.
inline Card beginCard(const char* id, const char* title = nullptr, Icon cardIcon = Icon::None,
    const char* hint = nullptr)
{
    Card card{};
    card.dl = ImGui::GetWindowDrawList();
    card.start = ImGui::GetCursorScreenPos();
    card.width = ImGui::GetContentRegionAvail().x - gInset;
    card.outside = gInset;
    card.outerLeft = gRowLeft;
    card.outerRight = gRowRight;
    card.id = id ? id : "";
    gInset = card.pad;
    gRowLeft = card.start.x + card.pad;
    gRowRight = card.start.x + card.width - card.pad;

    const float head = title ? titleHeight : 0.f;
    ImGui::SetCursorScreenPos(ImVec2(card.start.x + card.pad, card.start.y + card.pad + head));

    card.dl->ChannelsSplit(2);
    card.dl->ChannelsSetCurrent(1);

    if (title) {
        ImVec2 at(card.start.x + card.pad, card.start.y + card.pad - 3.f);
        if (cardIcon != Icon::None) {
            icon(cardIcon, ImVec2(at.x + 7.f, at.y + 10.f), 14.f, col(theme::accent), 1.5f);
            at.x += 22.f;
        }
        drawText(card.dl, theme::fontSmall, 15.f, at, col(theme::text, 0.9f), title);
        if (hint) {
            const float hintX = at.x + textWidth(theme::fontSmall, 15.f, title) + 8.f;
            drawText(card.dl, theme::fontSmall, 15.f, ImVec2(hintX, at.y), col(theme::textDim), hint);
        }
    }
    card.open = true;
    return card;
}

inline void endCard(Card& card)
{
    if (!card.open) return;
    ImDrawList* dl = card.dl;
    const ImVec2 after = ImGui::GetCursorScreenPos();

    dl->ChannelsSetCurrent(0);
    const ImVec2 min = card.start;
    // The right edge comes from the width captured at beginCard: after a row the
    // cursor x is back at the label column, not at the end of the content.
    const ImVec2 max(min.x + card.width, after.y + card.pad - 2.f);
    dl->AddRectFilled(min, max, IM_COL32(255, 255, 255, 7), theme::radiusCard);
    dl->AddRectFilled(min, ImVec2(max.x, min.y + 1.f), col(theme::highlight), theme::radiusCard);
    dl->AddRect(min, max, col(theme::border), theme::radiusCard, 0, 1.f);
    dl->ChannelsMerge();

    gInset = card.outside;
    gRowLeft = card.outerLeft;
    gRowRight = card.outerRight;
    ImGui::SetCursorScreenPos(ImVec2(card.start.x, max.y + cardGap));
    card.open = false;
}

// ---- toggle ----------------------------------------------------------------

// Toggle placed on an existing row, so a page can pair it with anything else.
inline bool toggleAt(const char* id, const Row& row, bool* value)
{
    const ImVec2 min(row.max.x - toggleWidth, row.centerY - toggleHeight * 0.5f);
    const ImVec2 max(min.x + toggleWidth, min.y + toggleHeight);

    const ImGuiID widgetId = ImGui::GetID(id);
    bool hovered = false;
    if (hit(id, min, max, &hovered)) *value = !*value;

    const float on = anim(widgetId, *value ? 1.f : 0.f, 16.f);
    const float hov = anim(widgetId ^ 0x9e37u, hovered ? 1.f : 0.f, 14.f);
    const float glow = anim(widgetId ^ 0x51u, (*value && hovered) ? 1.f : 0.f, 12.f);

    ImDrawList* dl = row.dl;
    if (glow > 0.01f) {
        dl->AddRectFilled(ImVec2(min.x - 3.f, min.y - 3.f), ImVec2(max.x + 3.f, max.y + 3.f),
            col(theme::accent, 0.10f * glow), theme::radiusPill);
    }

    const ImVec4 off = mix(theme::track, theme::surfaceActive, hov);
    const ImVec4 fill = mix(off, theme::accentDeep, on);
    dl->AddRectFilled(min, max, col(fill, 1.f), theme::radiusPill);
    if (on > 0.01f) {
        dl->AddRectFilledMultiColor(min, max, col(theme::accentDeep, on), col(theme::accent, on),
            col(theme::accent, on), col(theme::accentDeep, on), theme::radiusPill);
    }
    dl->AddRect(min, max, col(mix(theme::border, theme::accentLine, on), 1.f), theme::radiusPill, 0, 1.f);

    const float travel = toggleWidth - toggleHeight;
    const float knobX = min.x + toggleHeight * 0.5f + travel * on;
    const float knobR = (toggleHeight * 0.5f - 3.5f) * (1.f + 0.06f * hov);
    dl->AddCircleFilled(ImVec2(knobX, row.centerY), knobR, col(mix(theme::textDim, theme::text, on), 1.f), 20);
    return true;
}

inline bool toggle(const char* id, const char* text, bool* value)
{
    Row row = beginRow();
    label(row, text);
    return toggleAt(id, row, value);
}

// ---- slider ----------------------------------------------------------------

struct NumberEdit {
    bool active = false;
    char buffer[32]{};
};

inline std::map<ImGuiID, NumberEdit>& edits()
{
    static std::map<ImGuiID, NumberEdit> state;
    return state;
}

inline bool slider(const char* id, const char* text, float* value, float low, float high,
    const char* unit = nullptr, int decimals = 0, float step = 0.f)
{
    Row row = beginRow();
    label(row, text);

    const float chipW = valueChipWidth;
    const ImVec2 chipMax(row.max.x, row.centerY + 11.f);
    const ImVec2 chipMin(row.max.x - chipW, row.centerY - 11.f);
    const ImVec2 trackMin(row.min.x + labelWidth, row.centerY - 3.f);
    const ImVec2 trackMax(chipMin.x - 12.f, row.centerY + 3.f);

    const ImGuiID widgetId = ImGui::GetID(id);
    NumberEdit& edit = edits()[widgetId];

    char shown[48]{};
    std::snprintf(shown, sizeof(shown), decimals > 0 ? "%.*f" : "%.0f", decimals,
        static_cast<double>(*value));

    bool hovered = false;
    bool held = false;
    hit(id, trackMin, ImVec2(trackMax.x, trackMax.y + 7.f), &hovered, &held);

    bool changed = false;
    if (held) {
        const ImGuiIO& io = ImGui::GetIO();
        float t = (io.MousePos.x - trackMin.x) / (trackMax.x - trackMin.x);
        t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
        float next = low + (high - low) * t;
        if (step > 0.f) next = low + std::round((next - low) / step) * step;
        if (next < low) next = low;
        if (next > high) next = high;
        if (next != *value) {
            *value = next;
            changed = true;
        }
    }

    bool chipHovered = false;
    if (hit("##chip", chipMin, chipMax, &chipHovered)) {
        edit.active = true;
        edit.buffer[0] = '\0';
    }

    const float t = high > low ? (*value - low) / (high - low) : 0.f;
    const float filled = anim(widgetId ^ 0x1234u, t, 20.f);
    const float hov = anim(widgetId ^ 0x99u, hovered || held ? 1.f : 0.f, 14.f);

    ImDrawList* dl = row.dl;
    dl->AddRectFilled(trackMin, trackMax, col(theme::track, 1.f), theme::radiusPill);
    const float fillX = trackMin.x + (trackMax.x - trackMin.x) * filled;
    if (fillX > trackMin.x + 1.f) {
        dl->AddRectFilledMultiColor(trackMin, ImVec2(fillX, trackMax.y), col(theme::accentDeep),
            col(theme::accent), col(theme::accent), col(theme::accentDeep), theme::radiusPill);
    }

    const ImVec2 knob(fillX, row.centerY);
    if (hov > 0.02f) dl->AddCircleFilled(knob, 8.f, col(theme::accent, 0.16f * hov), 20);
    dl->AddCircleFilled(knob, 4.2f + 0.7f * hov, col(mix(theme::accent, theme::accentBright, hov), 1.f), 20);

    const ImVec4 chipBg = mix(theme::surface, theme::surfaceHover, chipHovered ? 1.f : 0.f);
    dl->AddRectFilled(chipMin, chipMax, col(edit.active ? theme::accentSoft : chipBg), 7.f);
    dl->AddRect(chipMin, chipMax, col(edit.active ? theme::accentLine : theme::border), 7.f, 0, 1.f);

    char chipText[64]{};
    if (unit && unit[0])
        std::snprintf(chipText, sizeof(chipText), "%s %s", shown, unit);
    else
        std::snprintf(chipText, sizeof(chipText), "%s", shown);
    const ImVec2 chipSize = measure(theme::fontSmall, 15.f, chipText);
    drawText(dl, theme::fontSmall, 15.f,
        ImVec2(chipMin.x + (chipW - chipSize.x) * 0.5f, row.centerY - chipSize.y * 0.5f),
        col(edit.active ? theme::accentBright : theme::text), chipText);

    if (edit.active) {
        ImGui::SetCursorScreenPos(ImVec2(chipMin.x + 2.f, chipMin.y + 2.f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.f, 1.f));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, theme::accentSoft);
        ImGui::PushStyleColor(ImGuiCol_Border, theme::accentLine);
        ImGui::PushFont(theme::fontSmall);
        ImGui::SetNextItemWidth(chipW - 4.f);
        char editId[64]{};
        std::snprintf(editId, sizeof(editId), "##edit%s", id);
        const bool committed = ImGui::InputText(editId, edit.buffer, sizeof(edit.buffer),
            ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::PopFont();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar();

        const bool done = committed || ImGui::IsItemDeactivated();
        if (done) {
            if (edit.buffer[0]) {
                float next = static_cast<float>(std::atof(edit.buffer));
                if (next < low) next = low;
                if (next > high) next = high;
                *value = next;
                changed = true;
            }
            edit.active = false;
        }
    }
    return changed;
}

inline bool sliderInt(const char* id, const char* text, int* value, int low, int high,
    const char* unit = nullptr)
{
    float asFloat = static_cast<float>(*value);
    if (!slider(id, text, &asFloat, static_cast<float>(low), static_cast<float>(high), unit, 0, 1.f))
        return false;
    *value = static_cast<int>(std::lround(asFloat));
    return true;
}

// ---- combo -----------------------------------------------------------------

inline bool combo(const char* id, const char* text, int* current, const char* const* items, int count)
{
    Row row = beginRow();
    label(row, text);

    const ImVec2 min(row.max.x - chipWidth, row.centerY - 11.f);
    const ImVec2 max(min.x + chipWidth, row.centerY + 11.f);

    const ImGuiID widgetId = ImGui::GetID(id);
    bool hovered = false;
    if (hit(id, min, max, &hovered)) ImGui::OpenPopup(id);

    const float hov = anim(widgetId ^ 0x31u, hovered ? 1.f : 0.f, 14.f);
    const float open = anim(widgetId ^ 0x77u, ImGui::IsPopupOpen(id) ? 1.f : 0.f, 14.f);

    ImDrawList* dl = row.dl;
    const ImVec4 bg = mix(theme::surface, theme::surfaceHover, hov);
    dl->AddRectFilled(min, max, col(mix(bg, theme::accentSoft, open), 1.f), theme::radiusControl);
    dl->AddRect(min, max, col(mix(theme::border, theme::accentLine, open), 1.f), theme::radiusControl, 0, 1.f);

    const char* shown = (*current >= 0 && *current < count) ? items[*current] : "-";
    const ImVec2 size = measure(theme::fontSmall, 15.f, shown);
    drawText(dl, theme::fontSmall, 15.f, ImVec2(min.x + 11.f, row.centerY - size.y * 0.5f), col(theme::text),
        shown);
    icon(Icon::Chevron, ImVec2(max.x - 13.f, row.centerY), 12.f,
        col(mix(theme::textDim, theme::accentBright, open), 1.f), 1.5f);

    bool changed = false;
    ImGui::SetNextWindowPos(ImVec2(min.x, max.y + 5.f));
    ImGui::SetNextWindowSize(ImVec2(chipWidth, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(5.f, 5.f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.f, 1.f));
    if (ImGui::BeginPopup(id)) {
        for (int i = 0; i < count; ++i) {
            const bool selected = i == *current;
            ImGui::PushID(i);
            const ImVec2 rowMin = ImGui::GetCursorScreenPos();
            const float itemHeight = 26.f;
            ImGui::InvisibleButton("##item", ImVec2(chipWidth - 10.f, itemHeight));
            const bool itemHovered = ImGui::IsItemHovered();
            const bool itemClicked = ImGui::IsItemClicked();
            ImDrawList* popupDraw = ImGui::GetWindowDrawList();
            if (itemHovered || selected) {
                popupDraw->AddRectFilled(rowMin, ImVec2(rowMin.x + chipWidth - 10.f, rowMin.y + itemHeight),
                    col(selected ? theme::accentSoft : theme::surfaceHover), 6.f);
            }
            drawText(popupDraw, theme::fontSmall, 15.f, ImVec2(rowMin.x + 10.f, rowMin.y + itemHeight * 0.5f - 8.f),
                col(selected ? theme::accentBright : theme::textMuted), items[i]);
            if (selected) {
                icon(Icon::Check, ImVec2(rowMin.x + chipWidth - 24.f, rowMin.y + itemHeight * 0.5f), 12.f,
                    col(theme::accent), 1.6f);
            }
            ImGui::PopID();
            if (itemClicked) {
                *current = i;
                changed = true;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    return changed;
}

// ---- buttons ---------------------------------------------------------------

inline bool accentButton(const char* id, const char* text, ImVec2 pos, ImVec2 size = ImVec2(132.f, 30.f))
{
    const ImVec2 min = pos;
    const ImVec2 max(min.x + size.x, min.y + size.y);
    bool hovered = false;
    const bool pressed = hit(id, min, max, &hovered);

    const float hov = anim(ImGui::GetID(id) ^ 0x5u, hovered ? 1.f : 0.f, 14.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec4 from = mix(theme::accentDeep, theme::accent, hov);
    const ImVec4 to = mix(theme::accent, theme::accentBright, hov * 0.8f);
    dl->AddRectFilledMultiColor(min, max, col(from), col(to), col(to), col(from), theme::radiusControl);
    const ImVec2 textSize = measure(theme::fontSmall, 15.f, text);
    drawText(dl, theme::fontSmall, 15.f,
        ImVec2(min.x + (size.x - textSize.x) * 0.5f, min.y + (size.y - textSize.y) * 0.5f),
        col(theme::rgba(17, 14, 26)), text);
    return pressed;
}

inline bool ghostButton(const char* id, const char* text, ImVec2 pos, ImVec2 size = ImVec2(112.f, 30.f))
{
    const ImVec2 min = pos;
    const ImVec2 max(min.x + size.x, min.y + size.y);
    bool hovered = false;
    const bool pressed = hit(id, min, max, &hovered);

    const float hov = anim(ImGui::GetID(id) ^ 0x6u, hovered ? 1.f : 0.f, 14.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(min, max, col(mix(theme::surface, theme::surfaceHover, hov), 1.f), theme::radiusControl);
    dl->AddRect(min, max, col(mix(theme::border, theme::borderStrong, hov), 1.f), theme::radiusControl, 0, 1.f);
    const ImVec2 textSize = measure(theme::fontSmall, 15.f, text);
    drawText(dl, theme::fontSmall, 15.f,
        ImVec2(min.x + (size.x - textSize.x) * 0.5f, min.y + (size.y - textSize.y) * 0.5f),
        col(mix(theme::textMuted, theme::text, hov)), text);
    return pressed;
}

// Segmented control: the selected label gets a pill that glides under it.
inline bool segment(const char* id, const char* const* items, int count, int* current, float width)
{
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const float height = 28.f;
    const ImVec2 max(min.x + width, min.y + height);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(min, max, col(theme::track, 1.f), theme::radiusControl);

    const ImGuiID barId = ImGui::GetID(id);
    const float cellWidth = width / static_cast<float>(count);
    const bool hasSelection = *current >= 0 && *current < count;
    const float targetX = min.x + cellWidth * static_cast<float>(*current < 0 ? 0 : *current);
    const float pillX = anim(barId, targetX, 18.f);
    if (hasSelection) {
        dl->AddRectFilled(ImVec2(pillX + 3.f, min.y + 3.f), ImVec2(pillX + cellWidth - 3.f, max.y - 3.f),
            col(theme::accentSoft), 6.f);
        dl->AddRect(ImVec2(pillX + 3.f, min.y + 3.f), ImVec2(pillX + cellWidth - 3.f, max.y - 3.f),
            col(theme::accentLine), 6.f, 0, 1.f);
    }

    bool changed = false;
    for (int i = 0; i < count; ++i) {
        ImGui::PushID(i);
        const ImVec2 cellMin(min.x + cellWidth * static_cast<float>(i), min.y);
        const ImVec2 cellMax(cellMin.x + cellWidth, max.y);
        bool hovered = false;
        if (hit("##seg", cellMin, cellMax, &hovered) && *current != i) {
            *current = i;
            changed = true;
        }
        const bool selected = i == *current;
        const ImVec2 size = measure(theme::fontSmall, 15.f, items[i]);
        drawText(dl, theme::fontSmall, 15.f,
            ImVec2(cellMin.x + (cellWidth - size.x) * 0.5f, min.y + (height - size.y) * 0.5f),
            col(selected ? theme::text : (hovered ? theme::textMuted : theme::textDim)), items[i]);
        ImGui::PopID();
    }

    ImGui::SetCursorScreenPos(ImVec2(min.x, max.y + 6.f));
    return changed;
}

// ---- key bind --------------------------------------------------------------

inline bool keyChip(const char* id, const char* text, const char* keyText, bool waiting)
{
    Row row = beginRow();
    label(row, text);

    const ImVec2 min(row.max.x - chipWidth, row.centerY - 11.f);
    const ImVec2 max(min.x + chipWidth, row.centerY + 11.f);

    bool hovered = false;
    const bool pressed = hit(id, min, max, &hovered);

    const ImGuiID widgetId = ImGui::GetID(id);
    const float hov = anim(widgetId ^ 0x2u, hovered ? 1.f : 0.f, 14.f);
    const float pulse = waiting ? 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 4.4f) : 0.f;

    ImDrawList* dl = row.dl;
    dl->AddRectFilled(min, max, col(mix(theme::surface, theme::surfaceHover, hov), 1.f), theme::radiusControl);
    dl->AddRect(min, max,
        col(waiting ? fade(theme::accent, 0.35f + 0.45f * pulse) : mix(theme::border, theme::borderStrong, hov)),
        theme::radiusControl, 0, waiting ? 1.4f : 1.f);

    const char* shown = waiting ? "press a key" : keyText;
    const ImVec2 size = measure(theme::fontSmall, 15.f, shown);
    drawText(dl, theme::fontSmall, 15.f,
        ImVec2(min.x + (chipWidth - size.x) * 0.5f, row.centerY - size.y * 0.5f),
        col(waiting ? theme::accentBright : theme::text), shown);
    return pressed;
}

// ---- misc ------------------------------------------------------------------

inline void divider(float gap = 10.f)
{
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float left = gRowLeft > 0.f ? gRowLeft : at.x;
    const float right = gRowRight > 0.f ? gRowRight : left + ImGui::GetContentRegionAvail().x - gInset;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(left, at.y), ImVec2(right, at.y + 1.f),
        col(theme::border));
    ImGui::SetCursorScreenPos(ImVec2(left, at.y + 1.f + gap));
}

inline void note(const char* text)
{
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float left = gRowLeft > 0.f ? gRowLeft : at.x;
    const ImVec2 size = measure(theme::fontSmall, 15.f, text);
    drawText(ImGui::GetWindowDrawList(), theme::fontSmall, 15.f, ImVec2(left, at.y), col(theme::textDim),
        text);
    ImGui::SetCursorScreenPos(ImVec2(left, at.y + size.y + 6.f));
}

inline void infoRow(const char* text, const char* value, const ImVec4& color)
{
    Row row = beginRow(24.f);
    drawText(row.dl, theme::fontSmall, 15.f, ImVec2(row.min.x, row.centerY - 8.f), col(theme::textDim), text);
    const ImVec2 size = measure(theme::fontSmall, 15.f, value);
    drawText(row.dl, theme::fontSmall, 15.f, ImVec2(row.max.x - size.x, row.centerY - 8.f), col(color), value);
}

// Status line at the bottom of the menu: the fade only replays when the text
// changes, so a repeated save does not flash.
struct StatusToast {
    std::string message;
};

inline void toast(StatusToast& state, const char* message)
{
    if (message && message[0] && state.message != message) state.message = message;
    const float visible = anim(ImGui::GetID("##toast"), state.message.empty() ? 0.f : 1.f, 12.f);
    if (visible < 0.02f || state.message.empty()) return;

    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Keep the toast inside the column: a long status must not run under the
    // key hints on the right.
    std::string shown = state.message;
    while (shown.size() > 4 && textWidth(theme::fontSmall, 15.f, shown.c_str()) > 236.f)
        shown.pop_back();
    const ImVec2 size = measure(theme::fontSmall, 15.f, shown.c_str());
    const float height = 26.f;
    const ImVec2 min(at.x, at.y);
    const ImVec2 max(at.x + size.x + 40.f, at.y + height);
    dl->AddRectFilled(min, max, col(theme::accent, 0.10f * visible), theme::radiusControl);
    dl->AddRect(min, max, col(theme::accentLine, visible), theme::radiusControl, 0, 1.f);
    icon(Icon::Bolt, ImVec2(min.x + 15.f, min.y + height * 0.5f), 12.f, col(theme::accent, visible), 1.4f);
    drawText(dl, theme::fontSmall, 15.f, ImVec2(min.x + 27.f, min.y + height * 0.5f - size.y * 0.5f),
        col(theme::text, visible), shown.c_str());
    ImGui::SetCursorScreenPos(ImVec2(at.x, max.y + 4.f));
}

// ---- sidebar navigation ----------------------------------------------------

struct NavState {
    ImVec2 origin{};
    float width = 0.f;
    float itemHeight = 34.f;
    float gap = 2.f;
    int count = 0;
    int selected = 0;
    ImDrawList* dl = nullptr;
    bool open = false;
};

inline std::map<ImGuiID, NavState>& navStates()
{
    static std::map<ImGuiID, NavState> state;
    return state;
}

// Begins a nav column. The gliding pill is a single rect drawn in the background
// channel by navEnd once the selected index is known, which is why items can be
// submitted before it exists.
inline void navBegin(const char* id, int count, float width)
{
    NavState& nav = navStates()[ImGui::GetID(id)];
    nav.origin = ImGui::GetCursorScreenPos();
    nav.width = width;
    nav.count = count;
    nav.dl = ImGui::GetWindowDrawList();
    nav.open = true;
    nav.dl->ChannelsSplit(2);
    nav.dl->ChannelsSetCurrent(1);
}

inline bool navItem(const char* id, Icon navIcon, const char* text, int index, int* current)
{
    ImGuiID barId = ImGui::GetID(id);
    NavState& nav = navStates()[barId];
    if (!nav.open) return false;

    const ImVec2 min(nav.origin.x, nav.origin.y + (nav.itemHeight + nav.gap) * static_cast<float>(index));
    const ImVec2 max(min.x + nav.width, min.y + nav.itemHeight);
    const bool selected = *current == index;

    ImGui::PushID(index);
    ImGui::SetCursorScreenPos(min);
    ImGui::InvisibleButton("##nav", ImVec2(nav.width, nav.itemHeight));
    const bool hovered = ImGui::IsItemHovered();
    const bool pressed = ImGui::IsItemClicked();
    ImGui::PopID();
    if (pressed) *current = index;

    const ImGuiID itemId = barId ^ (0x1000u + static_cast<unsigned>(index));
    const float hov = anim(itemId ^ 0x3u, hovered && !selected ? 1.f : 0.f, 15.f);
    const float act = anim(itemId ^ 0x4u, selected ? 1.f : 0.f, 15.f);

    if (hov > 0.01f) {
        nav.dl->ChannelsSetCurrent(0);
        nav.dl->AddRectFilled(min, max, col(theme::surface, hov), 8.f);
        nav.dl->ChannelsSetCurrent(1);
    }

    const ImVec4 tint = mix(mix(theme::textMuted, theme::text, hov), theme::accentBright, act);
    icon(navIcon, ImVec2(min.x + 19.f, min.y + nav.itemHeight * 0.5f), 15.f, col(tint), 1.55f);
    drawText(nav.dl, theme::fontSmall, 15.f, ImVec2(min.x + 35.f, min.y + nav.itemHeight * 0.5f - 8.f),
        col(tint), text);

    if (selected) nav.selected = index;
    return pressed;
}

inline void navEnd(const char* id, int* current)
{
    ImGuiID barId = ImGui::GetID(id);
    NavState& nav = navStates()[barId];
    if (!nav.open) return;
    nav.selected = *current;

    nav.dl->ChannelsSetCurrent(0);
    const float targetY = nav.origin.y + (nav.itemHeight + nav.gap) * static_cast<float>(nav.selected);
    const float pillY = anim(barId ^ 0x77u, targetY, 17.f);
    const ImVec2 min(nav.origin.x, pillY);
    const ImVec2 max(nav.origin.x + nav.width, pillY + nav.itemHeight);
    nav.dl->AddRectFilled(min, max, col(theme::accent, 0.11f), 8.f);
    nav.dl->AddRect(min, max, col(theme::accentLine, 0.85f), 8.f, 0, 1.f);
    nav.dl->AddRectFilled(ImVec2(min.x, min.y + 9.f), ImVec2(min.x + 2.5f, max.y - 9.f), col(theme::accent),
        theme::radiusPill);
    nav.dl->ChannelsMerge();

    const float total = (nav.itemHeight + nav.gap) * static_cast<float>(nav.count);
    ImGui::SetCursorScreenPos(ImVec2(nav.origin.x, nav.origin.y + total + 4.f));
    nav.open = false;
}

} // namespace widgets
