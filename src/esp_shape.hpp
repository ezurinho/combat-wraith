#pragma once

// Outline segments for the ESP box. Pure geometry so the draw-list test can
// check every corner without ImGui, a GPU or the game. Style 0 is the full
// rectangle, style 1 is four corner brackets.
namespace esp {

struct Seg {
    float x1 = 0.f;
    float y1 = 0.f;
    float x2 = 0.f;
    float y2 = 0.f;
};

struct BoxLines {
    Seg segs[8]{};
    int count = 0;
};

inline BoxLines boxLines(int style, float x, float y, float w, float h)
{
    BoxLines out;
    const float right = x + w;
    const float bottom = y + h;
    if (style == 1) {
        const float tx = w * 0.28f;
        const float ty = h * 0.18f;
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
    out.segs[out.count++] = { x, y, right, y };
    out.segs[out.count++] = { right, y, right, bottom };
    out.segs[out.count++] = { right, bottom, x, bottom };
    out.segs[out.count++] = { x, bottom, x, y };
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

// 1.39.0: head dot radius. The slider runs 2..8 and 4 keeps the old look:
// 2.8 px for the dot and 4.2 px for its dark edge.
inline float headDotRadius(int size)
{
    if (size < 2) size = 2;
    if (size > 8) size = 8;
    return static_cast<float>(size) * 0.7f;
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

} // namespace esp
