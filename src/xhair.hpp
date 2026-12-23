#pragma once

// Custom crosshair geometry and colours. No ImGui, no Windows header: the
// overlay draws these segments, the menu shows the same numbers and the
// native tests include this directly.
//
// Every coordinate is a pixel offset from the screen centre (0, 0), so the
// same shape works at any resolution and any DPI.
#include <cmath>

namespace xhair {

enum Style { cross = 0, dot = 1, circle = 2, tee = 3, styleCount = 4 };
inline constexpr int colorCount = 7;

inline const char* styleName(int style)
{
    switch (style) {
    case cross: return "cross";
    case dot: return "dot";
    case circle: return "circle";
    case tee: return "T";
    default: return "cross";
    }
}

inline const char* colorName(int index)
{
    switch (index) {
    case 0: return "white";
    case 1: return "green";
    case 2: return "cyan";
    case 3: return "red";
    case 4: return "pink";
    case 5: return "yellow";
    case 6: return "rgb";
    default: return "white";
    }
}

struct Rgb {
    unsigned char r = 245;
    unsigned char g = 245;
    unsigned char b = 245;
};

// Full-saturation wheel: hue 0..1 (wraps) -> RGB. Used by the "rgb" colour,
// which cycles while the overlay runs so the crosshair is never a static tint.
inline Rgb wheel(float hue)
{
    float h = hue - static_cast<float>(static_cast<int>(hue));
    if (h < 0.f) h += 1.f;
    const float x = 1.f - std::fabs(std::fmod(h * 6.f, 2.f) - 1.f);
    float r = 0.f, g = 0.f, b = 0.f;
    switch (static_cast<int>(h * 6.f) % 6) {
    case 0: r = 1.f; g = x; break;
    case 1: r = x; g = 1.f; break;
    case 2: g = 1.f; b = x; break;
    case 3: g = x; b = 1.f; break;
    case 4: r = x; b = 1.f; break;
    default: r = 1.f; b = x; break;
    }
    Rgb out;
    out.r = static_cast<unsigned char>(r * 255.f + 0.5f);
    out.g = static_cast<unsigned char>(g * 255.f + 0.5f);
    out.b = static_cast<unsigned char>(b * 255.f + 0.5f);
    return out;
}

// RGB cycle speed (1.26.0): 0 normal turns the hue once every 6 s, 1 fast
// every 3 s, 2 slow every 12 s. Anything else clamps to normal, so an old file
// or junk keeps the 1.22.0 pace.
inline constexpr int rgbSpeedMin = 0;
inline constexpr int rgbSpeedMax = 2;
inline constexpr int rgbSpeedDefault = 0;

inline int clampRgbSpeed(int speed)
{
    return speed < rgbSpeedMin ? rgbSpeedMin : speed > rgbSpeedMax ? rgbSpeedMax : speed;
}

inline int rgbSpeedNext(int speed)
{
    const int s = clampRgbSpeed(speed);
    return s >= rgbSpeedMax ? rgbSpeedMin : s + 1;
}

inline const char* rgbSpeedName(int speed)
{
    switch (clampRgbSpeed(speed)) {
    case 1: return "fast";
    case 2: return "slow";
    default: return "normal";
    }
}

inline float huePeriod(int speed)
{
    switch (clampRgbSpeed(speed)) {
    case 1: return 3.f;
    case 2: return 12.f;
    default: return 6.f;
    }
}

// `seconds` only matters for the "rgb" colour (index 6): the hue turns once
// every `period` seconds (6 by default, see huePeriod). Every fixed colour
// ignores both.
inline Rgb colorAt(int index, float seconds, float period = 6.f)
{
    switch (index) {
    case 1: return { 120, 255, 120 };
    case 2: return { 90, 230, 255 };
    case 3: return { 255, 80, 80 };
    case 4: return { 255, 120, 220 };
    case 5: return { 255, 225, 90 };
    case 6: return wheel(seconds / (period > 0.f ? period : 6.f));
    default: return { 245, 245, 245 };
    }
}

inline Rgb color(int index)
{
    return colorAt(index, 0.f);
}

struct Segment {
    float x1 = 0.f;
    float y1 = 0.f;
    float x2 = 0.f;
    float y2 = 0.f;
};

// Shape around the centre. `ring` is the circle style, `dot` the centre dot
// shared by cross, circle and T when the dot toggle is on.
struct Shape {
    Segment seg[4]{};
    int count = 0;
    bool ring = false;
    float ringRadius = 0.f;
    bool dot = false;
    float dotRadius = 0.f;
};

inline Shape shape(int style, float length, float gap, float thickness, bool dotOn)
{
    Shape s;
    if (!(length > 0.f)) length = 0.f;
    if (!(gap >= 0.f)) gap = 0.f;
    if (!(thickness > 0.f)) thickness = 1.f;
    const float reach = gap + length;
    const float defaultDot = thickness * 0.75f < 1.5f ? 1.5f : thickness * 0.75f;
    switch (style) {
    case dot:
        s.dot = true;
        s.dotRadius = length * 0.5f < 2.f ? 2.f : length * 0.5f;
        return s;
    case circle:
        s.ring = true;
        s.ringRadius = reach;
        if (dotOn) {
            s.dot = true;
            s.dotRadius = defaultDot;
        }
        return s;
    case tee:
        s.seg[s.count++] = Segment{ gap, 0.f, reach, 0.f };
        s.seg[s.count++] = Segment{ -gap, 0.f, -reach, 0.f };
        s.seg[s.count++] = Segment{ 0.f, -gap, 0.f, -reach };
        break;
    case cross:
    default:
        s.seg[s.count++] = Segment{ gap, 0.f, reach, 0.f };
        s.seg[s.count++] = Segment{ -gap, 0.f, -reach, 0.f };
        s.seg[s.count++] = Segment{ 0.f, gap, 0.f, reach };
        s.seg[s.count++] = Segment{ 0.f, -gap, 0.f, -reach };
        break;
    }
    if (dotOn) {
        s.dot = true;
        s.dotRadius = defaultDot;
    }
    return s;
}

// Outline width around an arm: the arm plus the edge around it. The edge
// follows the outline slider (1..6 px, default 2 -> two pixels wider than the
// arm, the width every look used before 1.24.0). A junk edge clamps.
inline constexpr int edgeMin = 1;
inline constexpr int edgeMax = 6;
inline constexpr int edgeDefault = 2;

inline int clampEdge(int edge)
{
    return edge < edgeMin ? edgeMin : edge > edgeMax ? edgeMax : edge;
}

inline float outlineWidth(float thickness, int edge)
{
    return (thickness > 0.f ? thickness : 1.f) + static_cast<float>(clampEdge(edge));
}

inline float outlineWidth(float thickness)
{
    return outlineWidth(thickness, edgeDefault);
}

// Shadow under the sight (1.25.0): a soft dark edge drawn 1.5 px down-right
// below every arm, the ring and the dot, wider than the outline by two pixels
// on each side so it reads as a drop shadow. It sits under the outline, so the
// crisp outline edge stays on top. A junk value never changes its width.
inline constexpr float shadowShift = 1.5f;
inline constexpr float shadowSpread = 2.f;
inline constexpr int shadowAlpha = 110;

inline float shadowWidth(float thickness, int edge)
{
    return outlineWidth(thickness, edge) + 2.f * shadowSpread;
}

// Preview fit (1.30.0): the menu draws the sight in a small panel. Half of the
// sight's span from the centre is the arm length plus the gap plus half the
// outline edge. A sight that fits the panel keeps 1:1; a larger one scales
// down so it never leaves the panel. A junk half height keeps 1:1.
inline float previewScale(float length, float gap, float thickness, int edge, float halfHeight)
{
    const float len = length > 0.f ? length : 0.f;
    const float gp = gap > 0.f ? gap : 0.f;
    const float arm = thickness > 0.f ? thickness : 1.f;
    const float halfSpan = len + gp + outlineWidth(arm, edge) * 0.5f;
    if (!(halfHeight > 0.f) || !(halfSpan > 0.f)) return 1.f;
    return halfSpan <= halfHeight ? 1.f : halfHeight / halfSpan;
}

// Opacity (1.28.0): percent of full strength, 20..100, default 100. Every
// crosshair tool compares here ships an opacity slider (Crosshair EDGE Lite,
// HudSight, CrossOver, Crosshair X), so the sight can sit quieter over a
// bright scene without changing its shape. Each base alpha is scaled by the
// same percentage; a junk value clamps to the range.
inline constexpr int opacityMin = 20;
inline constexpr int opacityMax = 100;
inline constexpr int opacityDefault = 100;

inline int clampOpacity(int percent)
{
    return percent < opacityMin ? opacityMin : percent > opacityMax ? opacityMax : percent;
}

inline unsigned char opacityAlpha(int base, int percent)
{
    if (base < 0) base = 0;
    if (base > 255) base = 255;
    const int scaled = (base * clampOpacity(percent) + 50) / 100;
    return static_cast<unsigned char>(scaled > 255 ? 255 : scaled);
}

// Breathe: the arms breathe in and out once every 1.6 seconds. The scale runs
// from 1 (full length) down to breatheMin and back, so the sight keeps one
// readable size while it moves. A negative or junk clock reads as t = 0.
inline constexpr float breatheMin = 0.86f;
inline constexpr float breathePeriod = 1.6f;

inline float breatheScale(float seconds)
{
    if (!(seconds > 0.f)) return 1.f;
    const float phase = seconds / breathePeriod;
    float t = phase - static_cast<float>(static_cast<int>(phase));
    if (t < 0.f) t += 1.f;
    return breatheMin + (1.f - breatheMin) * 0.5f * (1.f + std::cos(t * 6.2831853f));
}

// Four built-in looks. One click sets style, size, centre dot, outline and
// colour together, so a player never has to tune five rows by hand.
struct Preset {
    const char* name;
    int style;
    float length;
    float gap;
    float thickness;
    bool dot;
    bool outline;
    int color;
};

inline constexpr int presetCount = 4;

inline Preset preset(int index)
{
    switch (index) {
    case 1: return { "precision", dot, 8.f, 0.f, 2.f, true, true, 0 };
    case 2: return { "ring", circle, 6.f, 6.f, 2.f, true, true, 2 };
    case 3: return { "speed", cross, 14.f, 6.f, 2.f, false, true, 3 };
    case 0:
    default: return { "classic", cross, 8.f, 4.f, 2.f, true, true, 0 };
    }
}

inline const char* presetName(int index)
{
    return preset(index).name;
}

// The drawn shape after the breathe: only the arm length follows the clock, so
// the gap stays fixed and the centre dot keeps its size. A scale outside
// breatheMin..1 is clamped.
inline Shape breathed(int style, float length, float gap, float thickness, bool dotOn, float seconds)
{
    float scale = breatheScale(seconds);
    if (scale < breatheMin) scale = breatheMin;
    if (scale > 1.f) scale = 1.f;
    return shape(style, length * scale, gap, thickness, dotOn);
}

// 1.54.0: hide the custom crosshair while the aim key is held. The switch
// names the rule, so the overlay and the tests share one place.
inline bool hiddenWhileAiming(bool setting, bool aimDown)
{
    return setting && aimDown;
}

} // namespace xhair
