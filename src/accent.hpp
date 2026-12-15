#pragma once

// Accent palettes shared by the ImGui theme and the plain draw list menu.
// No ImGui, no Windows header: the menu preview and the native tests include
// this directly. `rgb` cycles the hue with the clock; callers pass 0 seconds
// when Windows animations are off, so the hue holds still.
namespace accent {

inline constexpr int carbon = 0;
inline constexpr int amber = 1;
inline constexpr int lime = 2;
inline constexpr int sky = 3;
inline constexpr int rose = 4;
inline constexpr int rgb = 5;
inline constexpr int count = 6;

inline const char* name(int mode)
{
    switch (mode) {
    case carbon: return "carbon";
    case amber: return "amber";
    case lime: return "lime";
    case sky: return "sky";
    case rose: return "rose";
    case rgb: return "rgb";
    default: return "carbon";
    }
}

struct Rgb {
    unsigned char r = 0;
    unsigned char g = 0;
    unsigned char b = 0;
};

struct Set {
    Rgb accent{ 203, 213, 225 };
    Rgb deep{ 71, 85, 105 };
    Rgb bright{ 241, 245, 249 };
    unsigned char lineAlpha = 71;
};

inline Rgb hsv(float h, float s, float v)
{
    while (h < 0.f) h += 1.f;
    while (h >= 1.f) h -= 1.f;
    const float sector = h * 6.f;
    const int i = static_cast<int>(sector) % 6;
    const float f = sector - static_cast<float>(static_cast<int>(sector));
    const float p = v * (1.f - s);
    const float q = v * (1.f - s * f);
    const float t = v * (1.f - s * (1.f - f));
    float r = 0.f, g = 0.f, b = 0.f;
    switch (i) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    const auto toByte = [](float value) {
        const float scaled = value * 255.f + 0.5f;
        if (scaled <= 0.f) return static_cast<unsigned char>(0);
        if (scaled >= 255.f) return static_cast<unsigned char>(255);
        return static_cast<unsigned char>(scaled);
    };
    return Rgb{ toByte(r), toByte(g), toByte(b) };
}

inline Set palette(int mode, bool dark, float timeSeconds)
{
    static const Set darkFixed[5] = {
        { { 203, 213, 225 }, { 71, 85, 105 }, { 241, 245, 249 }, 71 },   // carbon
        { { 245, 185, 66 }, { 124, 83, 18 }, { 255, 214, 130 }, 71 },    // amber
        { { 140, 222, 92 }, { 52, 102, 36 }, { 190, 245, 150 }, 71 },    // lime
        { { 110, 190, 250 }, { 30, 84, 140 }, { 170, 220, 255 }, 71 },   // sky
        { { 245, 130, 160 }, { 125, 42, 68 }, { 255, 185, 205 }, 71 },   // rose
    };
    static const Set lightFixed[5] = {
        { { 71, 85, 105 }, { 40, 50, 64 }, { 20, 26, 34 }, 77 },         // carbon
        { { 160, 105, 10 }, { 120, 80, 12 }, { 100, 64, 4 }, 77 },       // amber
        { { 56, 130, 32 }, { 40, 96, 24 }, { 30, 80, 18 }, 77 },         // lime
        { { 22, 105, 180 }, { 18, 84, 144 }, { 12, 66, 116 }, 77 },      // sky
        { { 190, 55, 95 }, { 148, 36, 72 }, { 120, 24, 56 }, 77 },       // rose
    };
    if (mode < 0 || mode >= count) mode = carbon;
    if (mode != rgb) return dark ? darkFixed[mode] : lightFixed[mode];

    float hue = timeSeconds * 0.18f;
    hue -= static_cast<float>(static_cast<int>(hue));
    if (hue < 0.f) hue += 1.f;
    if (dark) {
        return Set{ hsv(hue, 0.55f, 0.98f), hsv(hue, 0.70f, 0.55f),
            hsv(hue, 0.32f, 1.0f), 71 };
    }
    return Set{ hsv(hue, 0.72f, 0.62f), hsv(hue, 0.80f, 0.42f),
        hsv(hue, 0.85f, 0.32f), 77 };
}

} // namespace accent
