#pragma once

#include <cstddef>
#include <string>
#include <vector>

// A flat list of rectangles, lines, circles and text with no ImGui and no
// Windows type. The menu fills it, the overlay maps it onto ImGui and the
// software backend rasterizes it to a PNG.
namespace draw {

struct Color {
    unsigned char r = 0;
    unsigned char g = 0;
    unsigned char b = 0;
    unsigned char a = 255;
};

constexpr Color rgba(int r, int g, int b, int a = 255)
{
    return Color{ static_cast<unsigned char>(r), static_cast<unsigned char>(g),
        static_cast<unsigned char>(b), static_cast<unsigned char>(a) };
}

struct Rect {
    float x = 0.f;
    float y = 0.f;
    float w = 0.f;
    float h = 0.f;
    float radius = 0.f;
    Color fill{ 0, 0, 0, 0 };
    Color stroke{ 0, 0, 0, 0 };
    float strokeWidth = 0.f;
};

struct Line {
    float x1 = 0.f;
    float y1 = 0.f;
    float x2 = 0.f;
    float y2 = 0.f;
    float width = 1.f;
    Color color;
};

struct Circle {
    float x = 0.f;
    float y = 0.f;
    float radius = 0.f;
    Color color;
    bool filled = true;
};

struct Text {
    float x = 0.f;
    float y = 0.f;
    float size = 15.f;
    std::string text;
    Color color;
    bool bold = false;
};

struct List {
    std::vector<Rect> rects;
    std::vector<Line> lines;
    std::vector<Circle> circles;
    std::vector<Text> texts;

    void clear()
    {
        rects.clear();
        lines.clear();
        circles.clear();
        texts.clear();
    }
};

struct Input {
    float mouseX = -1.f;
    float mouseY = -1.f;
    bool clicked = false;
    bool down = false;
    // 1.39.0: typed text for the profile name field. The overlay window never
    // takes focus, so the keyboard is polled and the letters arrive here.
    std::string typed;
    bool backspace = false;
    bool enter = false;
    // 1.44.0: arrow keys pick a row in the search results.
    bool arrowUp = false;
    bool arrowDown = false;
};

// A control with no area is not hot. A rect built from two corners in the wrong
// order has no area either, and it used to swallow every point inside the
// flipped interval. The far edge belongs to the next pixel, the same rule ImGui
// uses, so two rows that touch never both take one click.
inline bool inside(const Rect& rect, float x, float y)
{
    if (!(rect.w > 0.f) || !(rect.h > 0.f)) return false;
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

} // namespace draw
