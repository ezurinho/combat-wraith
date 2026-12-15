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

} // namespace esp
