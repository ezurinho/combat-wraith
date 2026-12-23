#pragma once

// Outline segments for the ESP box. Pure geometry so the draw-list test can
// check every corner without ImGui, a GPU or the game. Style 0 is the full
// rectangle, style 1 is four corner brackets.

#include <cmath>
#include <cstdio>
#include <string>

namespace esp {

struct Seg {
    float x1 = 0.f;
    float y1 = 0.f;
    float x2 = 0.f;
    float y2 = 0.f;
};

struct BoxLines {
    Seg segs[20]{};
    int count = 0;
};

// 1.43.0: corner rounding in pixels, 0..12. The radius never passes half of
// the shorter side, so a small box keeps a clean shape.
inline float boxRadius(float w, float h, int roundingPx)
{
    if (roundingPx <= 0) return 0.f;
    if (roundingPx > 12) roundingPx = 12;
    const float half = (w < h ? w : h) * 0.5f;
    if (!(half > 0.f)) return 0.f;
    const float r = static_cast<float>(roundingPx);
    return r < half ? r : half;
}

// 1.43.0: three segments along a quarter circle, so a rounded corner reads
// as a curve without a real arc primitive.
inline void arcSegs(BoxLines& out, float cx, float cy, float r, float a0, float a1)
{
    const float step = (a1 - a0) / 3.f;
    float px = cx + r * std::cos(a0);
    float py = cy + r * std::sin(a0);
    for (int i = 1; i <= 3; ++i) {
        const float a = a0 + step * static_cast<float>(i);
        const float nx = cx + r * std::cos(a);
        const float ny = cy + r * std::sin(a);
        out.segs[out.count++] = { px, py, nx, ny };
        px = nx;
        py = ny;
    }
}

// 1.40.0: corner size in percent of the box, 10..60. 28 keeps the old look:
// the horizontal arm is 28% of the width and the vertical arm is 18% of the
// height.
// 1.43.0: roundingPx rounds the four corners of the full box. 0 keeps the
// square box, and the corner brackets ignore it.
inline BoxLines boxLines(int style, float x, float y, float w, float h, int cornerPct = 28,
    int roundingPx = 0)
{
    BoxLines out;
    const float right = x + w;
    const float bottom = y + h;
    if (style == 1) {
        if (cornerPct < 10) cornerPct = 10;
        if (cornerPct > 60) cornerPct = 60;
        const float share = static_cast<float>(cornerPct) / 100.f;
        const float tx = w * share;
        const float ty = h * share * 0.64f;
        out.segs[out.count++] = { x, y, x + tx, y };
        out.segs[out.count++] = { x, y, x, y + ty };
        out.segs[out.count++] = { right - tx, y, right, y };
        out.segs[out.count++] = { right, y, right, y + ty };
        out.segs[out.count++] = { x, bottom, x + tx, bottom };
        out.segs[out.count++] = { x, bottom - ty, x, bottom };
        out.segs[out.count++] = { right - tx, bottom, right, bottom };
        out.segs[out.count++] = { right, bottom - ty, right, bottom };
        return out;
    }
    const float r = boxRadius(w, h, roundingPx);
    if (r < 0.5f) {
        out.segs[out.count++] = { x, y, right, y };
        out.segs[out.count++] = { right, y, right, bottom };
        out.segs[out.count++] = { right, bottom, x, bottom };
        out.segs[out.count++] = { x, bottom, x, y };
        return out;
    }
    const float pi = 3.14159265f;
    out.segs[out.count++] = { x + r, y, right - r, y };
    arcSegs(out, right - r, y + r, r, -pi * 0.5f, 0.f);
    out.segs[out.count++] = { right, y + r, right, bottom - r };
    arcSegs(out, right - r, bottom - r, r, 0.f, pi * 0.5f);
    out.segs[out.count++] = { right - r, bottom, x + r, bottom };
    arcSegs(out, x + r, bottom - r, r, pi * 0.5f, pi);
    out.segs[out.count++] = { x, bottom - r, x, y + r };
    arcSegs(out, x + r, y + r, r, pi, pi * 1.5f);
    return out;
}

// 1.38.0: box line width. The slider runs 1..4 and 2 keeps the old look:
// 1.6 px on a normal box and 2.4 px on the locked target.
inline float boxLineWidth(int thickness, bool locked)
{
    if (thickness < 1) thickness = 1;
    if (thickness > 4) thickness = 4;
    return static_cast<float>(thickness) * (locked ? 1.2f : 0.8f);
}

// 1.40.0: box fill strength in percent, 5..60. 11 keeps the old fill (28/255).
inline int boxFillAlpha(int pct)
{
    if (pct < 5) pct = 5;
    if (pct > 60) pct = 60;
    return (pct * 255 + 50) / 100;
}

// 1.39.0: health bar side. 0 left (the old rule), 1 right. Returns the left
// edge of the bar, so the caller keeps the same dark edge around it.
inline float healthBarX(float boxLeft, float width, int side)
{
    if (side == 1) return boxLeft + width + 5.f;
    return boxLeft - 8.f;
}

// 1.39.0: health bar width, 1..5 px. 3 keeps the old look.
inline float healthBarWidth(int thickness)
{
    if (thickness < 1) thickness = 1;
    if (thickness > 5) thickness = 5;
    return static_cast<float>(thickness);
}

struct Rect {
    float x = 0.f;
    float y = 0.f;
    float w = 0.f;
    float h = 0.f;
};

// 1.40.0: health bar rectangle for all four sides. 0 left, 1 right, 2 top,
// 3 bottom. The caller draws a dark edge 1 px around it.
inline Rect healthBarRect(float boxLeft, float boxTop, float width, float height,
    int side, int thickness)
{
    const float t = healthBarWidth(thickness);
    if (side == 1) return { boxLeft + width + 5.f, boxTop, t, height };
    if (side == 2) return { boxLeft, boxTop - 5.f - t, width, t };
    if (side == 3) return { boxLeft, boxTop + height + 5.f, width, t };
    return { boxLeft - 8.f, boxTop, t, height };
}

// 1.39.0: head dot radius. The slider runs 2..8 and 4 keeps the old look:
// 2.8 px for the dot and 4.2 px for its dark edge.
inline float headDotRadius(int size)
{
    if (size < 2) size = 2;
    if (size > 8) size = 8;
    return static_cast<float>(size) * 0.7f;
}

// 1.48.0: head ring radius. The ring sits just outside the head dot, so both
// can be drawn together. The size follows the head size slider.
inline float headRingRadius(int size)
{
    return headDotRadius(size) + 4.f;
}

// 1.40.0: how many enemies the ESP draws. 0 or less draws every enemy the
// list holds; the slider caps at 32.
inline int maxTargetsCount(int setting, int available)
{
    if (available < 0) available = 0;
    if (setting <= 0) return available;
    if (setting > 32) setting = 32;
    return setting < available ? setting : available;
}

// 1.40.0: hide dead targets. A player with zero health is downed; a negative
// health means the value was not readable, so that player stays.
inline bool hideDeadPlayer(float health, bool hide)
{
    return hide && health == 0.f;
}

// 1.40.0: fade with distance. The alpha runs from 1 at the player to 0.35 at
// max distance. A max distance of 0 or less keeps full alpha.
inline float fadeAlpha(float distance, float maxDistance)
{
    if (!(maxDistance > 0.f)) return 1.f;
    if (!std::isfinite(distance) || distance <= 0.f) return 1.f;
    if (distance >= maxDistance) return 0.35f;
    return 1.f - 0.65f * (distance / maxDistance);
}

// 1.40.0: distance unit. 0 meters (the old rule), 1 feet.
inline float distanceValue(float meters, int unit)
{
    if (!std::isfinite(meters)) return meters;
    return unit == 1 ? meters * 3.28084f : meters;
}

inline const char* distanceUnitName(int unit)
{
    return unit == 1 ? "ft" : "m";
}

// 1.35.0: where a snapline starts on the screen. 0 bottom (the old rule),
// 1 center, 2 top. The line ends at the target box.
struct Point {
    float x = 0.f;
    float y = 0.f;
};

inline Point snaplineStart(int origin, float cx, float cy, float height)
{
    if (origin == 1) return { cx, cy };
    if (origin == 2) return { cx, 0.f };
    return { cx, height };
}

// 1.40.0: snapline width, 1..4. 1 keeps the old 1.2 px line.
inline float snaplineWidth(int width)
{
    if (width < 1) width = 1;
    if (width > 4) width = 4;
    return static_cast<float>(width) * 1.2f;
}

// 1.41.0: the distance text sits below the box. A bottom health bar pushes it
// down, so the bar and the text never overlap.
inline float distanceTextOffset(int healthSide, int thickness, bool barOn)
{
    if (barOn && healthSide == 3) return 5.f + healthBarWidth(thickness) + 3.f;
    return 3.f;
}

// 1.41.0: the health number sits above the box. A top health bar pushes it up,
// so the bar and the number never overlap.
// 1.42.0: a bigger text size pushes the number up too, so it never overlaps
// the box. 17 keeps the old -14 px spot.
inline float healthTextOffset(int healthSide, int thickness, bool barOn, int textPx = 17)
{
    const float base = -(static_cast<float>(textPx) - 3.f);
    if (barOn && healthSide == 2) return base - (5.f + healthBarWidth(thickness));
    return base;
}

// 1.53.0: health text style. 0 keeps the old number, 1 shows the percent and
// 2 shows both. Health is clamped to 0..100 and a bad value reads 0.
inline std::string healthLabel(float health, int style)
{
    if (!std::isfinite(health) || health < 0.f) health = 0.f;
    if (health > 100.f) health = 100.f;
    char text[40]{};
    if (style == 1) std::snprintf(text, sizeof(text), "%.0f%%", health);
    else if (style == 2) std::snprintf(text, sizeof(text), "%.0f (%.0f%%)", health, health);
    else std::snprintf(text, sizeof(text), "%.0f", health);
    return text;
}

// 1.53.0: distance text y. 0 keeps the old spot below the box and follows a
// bottom health bar. 1 puts the text above the box, moves it up for a top
// health bar and stacks it above the health number when that is on too.
inline float distanceTextY(float boxTop, float boxBottom, int side, int healthSide,
    int thickness, bool barOn, int textPx = 17, bool healthTextOn = false)
{
    if (side == 1) {
        const float base = boxTop + healthTextOffset(healthSide, thickness, barOn, textPx);
        if (healthTextOn) return base - (static_cast<float>(textPx) + 2.f);
        return base;
    }
    return boxBottom + distanceTextOffset(healthSide, thickness, barOn);
}

// 1.42.0: box size in percent of the projected box, 50..150. 100 keeps the
// old box. The box never gets smaller than 12 px high or 6 px wide.
inline float boxHeight(float height, int pct)
{
    if (pct < 50) pct = 50;
    if (pct > 150) pct = 150;
    const float out = height * static_cast<float>(pct) / 100.f;
    return out < 12.f ? 12.f : out;
}

inline float boxWidth(float width, int pct)
{
    if (pct < 50) pct = 50;
    if (pct > 150) pct = 150;
    const float out = width * static_cast<float>(pct) / 100.f;
    return out < 6.f ? 6.f : out;
}

// 1.42.0: box vertical offset in pixels, -40..40. 0 keeps the old box.
inline float boxTop(float top, int offsetPx)
{
    if (offsetPx < -40) offsetPx = -40;
    if (offsetPx > 40) offsetPx = 40;
    return top + static_cast<float>(offsetPx);
}

// 1.61.0: the box rectangle on screen. The ESP draws it and the trigger box
// target tests it, so what you see is what fires. `hx, hy` is the head point
// and `bx, by` the body point.
struct BoxRect {
    float left = 0.f;
    float top = 0.f;
    float width = 0.f;
    float height = 0.f;
};

inline BoxRect boxRect(float hx, float hy, float bx, float by, int heightPct = 100,
    int widthPct = 100, int offsetY = 0)
{
    float height = std::fabs(by - hy) * 2.2f;
    if (height < 12.f) height = 12.f;
    float width = height * 0.42f;
    if (width < 6.f) width = 6.f;
    height = boxHeight(height, heightPct);
    width = boxWidth(width, widthPct);
    const float top = boxTop(hy, offsetY);
    return { hx - width * 0.5f, top, width, height };
}

// 1.42.0: distance and health text size in pixels, 10..24. 17 keeps the old
// text.
inline float textSize(int px)
{
    if (px < 10) px = 10;
    if (px > 24) px = 24;
    return static_cast<float>(px);
}

// 1.43.0: text scale with distance. On shrinks the text to 60% at max
// distance; off or a max distance of 0 keeps the base size.
inline float scaledTextSize(float basePx, float distance, float maxDistance, bool on)
{
    if (!on) return basePx;
    if (!(maxDistance > 0.f) || !std::isfinite(distance) || distance <= 0.f) return basePx;
    const float t = distance >= maxDistance ? 1.f : distance / maxDistance;
    return basePx * (1.f - 0.4f * t);
}

// 1.42.0: FOV ring line width, 1..4. 1 keeps the old 1.6 px ring.
inline float fovLineWidth(int thickness)
{
    if (thickness < 1) thickness = 1;
    if (thickness > 4) thickness = 4;
    return 1.6f * static_cast<float>(thickness);
}

// 1.42.0: faint fill inside the FOV ring. 0 means no fill.
inline int fovFillAlpha(bool on)
{
    return on ? 18 : 0;
}

// 1.45.0: radar background opacity in percent, 20..100. 100 keeps the old
// dark panel (alpha 190).
inline int radarBgAlpha(int pct)
{
    if (pct < 20) pct = 20;
    if (pct > 100) pct = 100;
    return (190 * pct + 50) / 100;
}

// 1.46.0: FOV ring opacity in percent, 20..100. Scales one base alpha, so the
// ring, the fill, the ticks and the centre dot fade together. 100 keeps the
// old alpha.
inline int fovAlpha(int baseAlpha, int opacityPct)
{
    if (opacityPct < 20) opacityPct = 20;
    if (opacityPct > 100) opacityPct = 100;
    if (baseAlpha < 0) baseAlpha = 0;
    if (baseAlpha > 255) baseAlpha = 255;
    return (baseAlpha * opacityPct + 50) / 100;
}

// 1.47.0: low hp mark. When the threshold is above 0 and the health is at or
// below it, the health bar turns red and blinks. 0 turns it off, and a
// negative health (not readable) never marks.
inline bool lowHpActive(float health, int thresholdPct)
{
    if (thresholdPct <= 0) return false;
    if (!std::isfinite(health) || health < 0.f) return false;
    if (thresholdPct > 100) thresholdPct = 100;
    return health <= static_cast<float>(thresholdPct);
}

// The blink runs at 2 Hz and keeps the alpha between 55% and 100% of the base
// value, so the bar stays readable while it marks a low target. A bad clock
// keeps the base alpha.
inline int lowHpAlpha(int baseAlpha, float health, int thresholdPct, float clockSec)
{
    if (!lowHpActive(health, thresholdPct)) return baseAlpha;
    if (baseAlpha < 0) baseAlpha = 0;
    if (baseAlpha > 255) baseAlpha = 255;
    if (!std::isfinite(clockSec)) return baseAlpha;
    const float wave = 0.5f + 0.5f * std::sin(clockSec * 12.566f);
    const float scale = 0.55f + 0.45f * wave;
    return static_cast<int>(std::lround(static_cast<float>(baseAlpha) * scale));
}

// 1.42.0: target marker ring around the locked aim point, plus four ticks
// just outside the ring.
// 1.59.0: the ring radius follows the marker size slider (6..20 px, 12 old).
inline float markerRadius(int sizePx = 12)
{
    if (sizePx < 6) sizePx = 6;
    if (sizePx > 20) sizePx = 20;
    return static_cast<float>(sizePx);
}

// 1.59.0: target marker line width (1..4 px, 2 old).
inline float markerLineWidth(int thickness = 2)
{
    if (thickness < 1) thickness = 1;
    if (thickness > 4) thickness = 4;
    return static_cast<float>(thickness);
}

inline BoxLines markerTicks(float cx, float cy, float r)
{
    BoxLines out;
    const float gap = 2.f;
    const float len = 4.f;
    out.segs[out.count++] = { cx, cy - r - gap, cx, cy - r - gap - len };
    out.segs[out.count++] = { cx, cy + r + gap, cx, cy + r + gap + len };
    out.segs[out.count++] = { cx - r - gap, cy, cx - r - gap - len, cy };
    out.segs[out.count++] = { cx + r + gap, cy, cx + r + gap + len, cy };
    return out;
}

// 1.44.0: four dark copies around a text line, one pixel up, down, left and
// right, so the text stays readable on a bright background.
struct TextOutline {
    float dx[4] = { 0.f, 0.f, -1.f, 1.f };
    float dy[4] = { -1.f, 1.f, 0.f, 0.f };
};

inline TextOutline textOutlineDirs()
{
    return {};
}

} // namespace esp
