#include "menu.hpp"

#include "accent.hpp"
#include "aim_curve.hpp"
#include "esp_color.hpp"
#include "esp_shape.hpp"
#include "feedback.hpp"
#include "hud.hpp"
#include "keys.hpp"
#include "settings.hpp"
#include "xhair.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

// The whole menu, expressed as draw::List primitives. No ImGui here: the
// overlay replays this list into its draw list and the PNG backend rasterizes
// it. Clicks are hit-tested against the same rectangles that get drawn.
namespace menu {

constexpr int kPageCount = 32;

bool simpleMode()
{
    return app::gSet.uiMode.load() == 0;
}

bool pageVisible(int page)
{
    // Simple keeps the three pages a new user needs: visuals, aimbot and the
    // config page with keys and appearance. Advanced lists every page.
    return !simpleMode() || page == 0 || page == 1 || page == 4;
}

namespace {

// Rail order in simple mode: visuals, aimbot, config.
const int kSimplePages[] = { 0, 1, 4 };
constexpr int kSimpleCount = 3;

int visibleCount() { return simpleMode() ? kSimpleCount : kPageCount; }
int slotPage(int slot) { return simpleMode() ? kSimplePages[slot] : slot; }
int pageSlot(int page)
{
    for (int i = 0; i < visibleCount(); ++i)
        if (slotPage(i) == page) return i;
    return 0;
}
int stepPage(int page, int delta)
{
    const int n = visibleCount();
    return slotPage((pageSlot(page) + delta + n) % n);
}

// The menu paints its own list, so it keeps its own copy of the tokens: the
// overlay's theme.hpp cannot be included here (no ImGui in this file). The
// values below are the dark default; `applyPalette` rewrites them from the
// saved setting before every frame.
draw::Color kText = draw::rgba(240, 242, 247);
draw::Color kMuted = draw::rgba(158, 168, 188);
draw::Color kDim = draw::rgba(122, 133, 156);
draw::Color kAccent = draw::rgba(203, 213, 225);
draw::Color kAccentDeep = draw::rgba(71, 85, 105);
draw::Color kAccentBright = draw::rgba(241, 245, 249);
draw::Color kAccentLine = draw::rgba(203, 213, 225, 71);
draw::Color kAccentSoft = draw::rgba(203, 213, 225, 30);
draw::Color kOnAccent = draw::rgba(10, 13, 19);
draw::Color kLive = draw::rgba(94, 214, 234);
draw::Color kWarning = draw::rgba(245, 185, 66);
draw::Color kDanger = draw::rgba(248, 113, 113);
draw::Color kSuccess = draw::rgba(74, 222, 128);
draw::Color kWindow = draw::rgba(11, 14, 20, 252);
draw::Color kHeaderBg = draw::rgba(255, 255, 255, 6);
draw::Color kRailBg = draw::rgba(7, 9, 14, 255);
draw::Color kCard = draw::rgba(18, 23, 32, 255);
draw::Color kSurface = draw::rgba(255, 255, 255, 10);
draw::Color kHover = draw::rgba(255, 255, 255, 18);
draw::Color kBorder = draw::rgba(148, 163, 184, 36);
draw::Color kBorderStrong = draw::rgba(148, 163, 184, 66);
draw::Color kTrack = draw::rgba(0, 0, 0, 110);
draw::Color kRowLine = draw::rgba(148, 163, 184, 20);
draw::Color kHighlight = draw::rgba(255, 255, 255, 14);

void applyPalette(bool dark, int accentMode = 0, float timeSeconds = 0.f)
{
    const accent::Set a = accent::palette(accentMode, dark, timeSeconds);
    kAccent = draw::rgba(a.accent.r, a.accent.g, a.accent.b);
    kAccentDeep = draw::rgba(a.deep.r, a.deep.g, a.deep.b);
    kAccentBright = draw::rgba(a.bright.r, a.bright.g, a.bright.b);
    kAccentLine = draw::rgba(a.accent.r, a.accent.g, a.accent.b, a.lineAlpha);
    kAccentSoft = draw::rgba(a.accent.r, a.accent.g, a.accent.b, dark ? 30 : 24);
    if (dark) {
        kOnAccent = draw::rgba(10, 13, 19);
        kText = draw::rgba(240, 242, 247);
        kMuted = draw::rgba(158, 168, 188);
        kDim = draw::rgba(122, 133, 156);
        kLive = draw::rgba(94, 214, 234);
        kWarning = draw::rgba(245, 185, 66);
        kDanger = draw::rgba(248, 113, 113);
        kSuccess = draw::rgba(74, 222, 128);
        kWindow = draw::rgba(11, 14, 20, 252);
        kHeaderBg = draw::rgba(255, 255, 255, 6);
        kRailBg = draw::rgba(7, 9, 14, 255);
        kCard = draw::rgba(18, 23, 32, 255);
        kSurface = draw::rgba(255, 255, 255, 10);
        kHover = draw::rgba(255, 255, 255, 18);
        kBorder = draw::rgba(148, 163, 184, 36);
        kBorderStrong = draw::rgba(148, 163, 184, 66);
        kTrack = draw::rgba(0, 0, 0, 110);
        kRowLine = draw::rgba(148, 163, 184, 20);
        kHighlight = draw::rgba(255, 255, 255, 14);
    } else {
        kOnAccent = draw::rgba(255, 255, 255);
        kText = draw::rgba(24, 26, 34);
        kMuted = draw::rgba(84, 90, 108);
        kDim = draw::rgba(108, 114, 132);
        kLive = draw::rgba(12, 120, 150);
        kWarning = draw::rgba(150, 100, 10);
        kDanger = draw::rgba(190, 40, 40);
        kSuccess = draw::rgba(22, 140, 60);
        kWindow = draw::rgba(244, 245, 248, 252);
        kHeaderBg = draw::rgba(0, 0, 0, 6);
        kRailBg = draw::rgba(234, 236, 241, 255);
        kCard = draw::rgba(255, 255, 255, 255);
        kSurface = draw::rgba(15, 23, 42, 10);
        kHover = draw::rgba(15, 23, 42, 18);
        kBorder = draw::rgba(15, 23, 42, 28);
        kBorderStrong = draw::rgba(15, 23, 42, 52);
        kTrack = draw::rgba(15, 23, 42, 24);
        kRowLine = draw::rgba(15, 23, 42, 16);
        kHighlight = draw::rgba(15, 23, 42, 10);
    }
    // 1.59.0: menu opacity fades the menu surfaces as one piece.
    const int pct = std::clamp(app::gSet.menuOpacity.load(), app::limits::menuOpacityMin,
        app::limits::menuOpacityMax);
    if (pct < 100) {
        const float f = static_cast<float>(pct) / 100.f;
        const auto fade = [f](draw::Color& col) {
            col.a = static_cast<unsigned char>(static_cast<float>(col.a) * f);
        };
        fade(kWindow); fade(kRailBg); fade(kCard); fade(kSurface); fade(kHover);
        fade(kBorder); fade(kBorderStrong); fade(kTrack); fade(kRowLine); fade(kHighlight);
        fade(kHeaderBg); fade(kAccentLine); fade(kAccentSoft);
    }
}

const char* kPages[] = { "visuals", "aimbot", "radar", "patches", "config", "info", "update", "binds", "crosshair", "tuning", "profiles", "esp", "extras", "overlay", "more", "hud", "misc", "hotkeys", "layout", "screen", "look", "view", "fov", "trail", "feel", "colors", "filters", "human", "lock", "feedback", "alerts", "search" };
const char* kHints[] = { "what is drawn over the game", "how the aim moves",
    "minimap, fov ring and radar options", "verified byte edits", "keys and persistence",
    "live process state", "installed build and release page", "every key at a glance",
    "the dot in the middle of your screen", "fine tuning for aim, esp and radar",
    "save and load named settings", "targets, box and distance options",
    "aim line, marker, jitter and trigger timing", "box, text, health and fov ring",
    "flick, lock, tremor, trigger, recoil, fov, radar", "the status line over the game",
    "trigger burst, magnet, circle and aim marks", "flip or hold switches with a key",
    "watermark, radar spot and menu size", "capture, menu, crosshair and radar marks",
    "radar look, target look and event log", "tracking marks, readouts and extras",
    "fov centre, aim edge, line and marks", "esp trail, move arrow and radar color",
    "aim pull, spring and trigger target", "per-element colors and rgb speed",
    "target filters, dynamic fov and aim marks",
    "aim ease, precision fov and second aim key",
    "aim once, lock one, mouse blend and overlay",
    "hit marker, damage numbers and session stats",
    "low hp alert, hit color and reset key", "find any row by name" };

float textWidth(const char* text, float size)
{
    if (!text) return 0.f;
    return static_cast<float>(std::char_traits<char>::length(text)) * size * 0.51f;
}

std::string elide(const std::string& text, float size, float maxWidth)
{
    const size_t fits = static_cast<size_t>(maxWidth / (size * 0.51f));
    if (text.size() <= fits) return text;
    if (fits <= 3) return text.substr(0, fits);
    return text.substr(0, fits - 3) + "...";
}

class Canvas {
public:
    Canvas(draw::List& out, const draw::Input& input, float scale)
        : out_(out), input_(input), scale_(scale > 0.f ? scale : 1.f) {}

    void rect(float x, float y, float w, float h, float radius, draw::Color fill,
        draw::Color stroke = draw::rgba(0, 0, 0, 0), float strokeWidth = 0.f)
    {
        out_.rects.push_back(draw::Rect{ x, y, w, h, radius, fill, stroke, strokeWidth });
    }

    void line(float x1, float y1, float x2, float y2, draw::Color color, float width = 1.f)
    {
        out_.lines.push_back(draw::Line{ x1, y1, x2, y2, width, color });
    }

    void circle(float x, float y, float radius, draw::Color color, bool filled = true)
    {
        out_.circles.push_back(draw::Circle{ x, y, radius, color, filled });
    }

    void text(float x, float y, float size, const std::string& value, draw::Color color,
        bool bold = false)
    {
        // 1.47.0: remember where the row opened from the search page sits, so
        // the page can draw an accent outline around it.
        if (highlightLabel && !highlightFound && x == 191.f && y >= 160.f
            && value == highlightLabel) {
            highlightFound = true;
            highlightY = y;
        }
        out_.texts.push_back(draw::Text{ x, y, size, value, color, bold });
    }

    void centered(float x, float y, float w, float h, float size, const std::string& value,
        draw::Color color, bool bold = false)
    {
        text(x + (w - textWidth(value.c_str(), size)) * 0.5f,
            y + (h - size) * 0.5f, size, value, color, bold);
    }

    bool hot(const draw::Rect& r) const
    {
        return draw::inside(r, input_.mouseX / scale_, input_.mouseY / scale_);
    }

    float scale() const { return scale_; }

    bool clicked(const draw::Rect& r) const
    {
        return input_.clicked && hot(r);
    }

    const draw::Input& input() const { return input_; }

    // 1.47.0: the row label the search page opened, if any.
    const char* highlightLabel = nullptr;
    bool highlightFound = false;
    float highlightY = 0.f;

private:
    draw::List& out_;
    const draw::Input& input_;
    float scale_;
};

void iconBolt(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    const float pts[][2] = { { 9.2f, 1.8f }, { 4.6f, 8.6f }, { 8.2f, 8.6f },
        { 6.8f, 14.2f }, { 11.4f, 7.2f }, { 7.8f, 7.2f }, { 9.2f, 1.8f } };
    for (int i = 0; i < 6; ++i)
        c.line(cx + (pts[i][0] - 8.f) * u, cy + (pts[i][1] - 8.f) * u,
            cx + (pts[i + 1][0] - 8.f) * u, cy + (pts[i + 1][1] - 8.f) * u, color, 1.6f);
}

// The brand mark: a compact W drawn as one polyline, so the header reads as
// "combat wraith" before the name is read.
void iconWraith(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    const float pts[][2] = { { 2.6f, 3.4f }, { 5.2f, 12.2f }, { 8.f, 7.4f },
        { 10.8f, 12.2f }, { 13.4f, 3.4f } };
    for (int i = 0; i < 4; ++i)
        c.line(cx + (pts[i][0] - 8.f) * u, cy + (pts[i][1] - 8.f) * u,
            cx + (pts[i + 1][0] - 8.f) * u, cy + (pts[i + 1][1] - 8.f) * u, color, 1.8f);
}

void iconEye(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    float px = 0.f, py = 0.f;
    for (int i = 0; i <= 8; ++i) {
        const float t = static_cast<float>(i) / 8.f;
        const float x = cx + (1.5f + t * 13.f - 8.f) * u;
        const float y = cy + (8.f - 4.2f * std::sin(t * 3.14159f) - 8.f) * u;
        if (i) c.line(px, py, x, y, color, 1.4f);
        px = x; py = y;
    }
    for (int i = 0; i <= 8; ++i) {
        const float t = static_cast<float>(i) / 8.f;
        const float x = cx + (1.5f + t * 13.f - 8.f) * u;
        const float y = cy + (8.f + 4.2f * std::sin(t * 3.14159f) - 8.f) * u;
        if (i) c.line(px, py, x, y, color, 1.4f);
        px = x; py = y;
    }
    c.circle(cx, cy, 2.1f * u, color);
}

void iconCrosshair(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.34f;
    c.circle(cx, cy, r, color, false);
    c.line(cx - r - 2.f, cy, cx - r + 2.f, cy, color, 1.4f);
    c.line(cx + r - 2.f, cy, cx + r + 2.f, cy, color, 1.4f);
    c.line(cx, cy - r - 2.f, cx, cy - r + 2.f, color, 1.4f);
    c.line(cx, cy + r - 2.f, cx, cy + r + 2.f, color, 1.4f);
    c.circle(cx, cy, 1.3f, color);
}

void iconReticle(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    for (int i = 0; i < 4; ++i) {
        const float dx = i == 0 ? 1.f : (i == 1 ? -1.f : 0.f);
        const float dy = i == 2 ? 1.f : (i == 3 ? -1.f : 0.f);
        c.line(cx + dx * 2.4f * u, cy + dy * 2.4f * u, cx + dx * 7.f * u, cy + dy * 7.f * u,
            color, 1.6f);
    }
    c.circle(cx, cy, 1.3f * u, color);
}

void iconRadar(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    c.circle(cx, cy, size * 0.36f, color, false);
    c.circle(cx, cy, size * 0.18f, color, false);
    c.line(cx, cy, cx + size * 0.28f, cy - size * 0.24f, color, 1.4f);
}

void iconNut(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.32f;
    c.circle(cx, cy, r, color, false);
    c.circle(cx, cy, r * 0.42f, color, false);
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * 1.0472f;
        c.line(cx + std::cos(a) * r, cy + std::sin(a) * r,
            cx + std::cos(a) * (r + 2.f), cy + std::sin(a) * (r + 2.f), color, 1.4f);
    }
}

void iconSliders(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    for (int i = 0; i < 3; ++i) {
        const float y = cy + (i - 1) * 4.2f * u;
        c.line(cx - 6.f * u, y, cx + 6.f * u, y, color, 1.3f);
        c.circle(cx + (i == 1 ? 2.f : -2.f) * u, y, 1.7f * u, color);
    }
}

void iconTune(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.36f;
    c.circle(cx, cy, r, color, false);
    c.line(cx, cy, cx + r * 0.55f, cy - r * 0.55f, color, 1.5f);
    c.circle(cx, cy, 1.4f, color);
}

void iconInfo(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    c.circle(cx, cy, size * 0.34f, color, false);
    c.circle(cx, cy - size * 0.15f, 1.f, color);
    c.line(cx, cy - size * 0.02f, cx, cy + size * 0.2f, color, 1.5f);
}

// 1.39.0: a folder for the profiles page.
void iconFolder(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float w = size * 0.92f;
    const float h = size * 0.62f;
    const float x = cx - w * 0.5f;
    const float y = cy - h * 0.5f + 1.5f;
    c.rect(x, y, w, h, 2.5f, draw::rgba(0, 0, 0, 0), color, 1.3f);
    c.line(x + 2.f, y - 2.5f, x + w * 0.42f, y - 2.5f, color, 1.3f);
    c.line(x + w * 0.42f, y - 2.5f, x + w * 0.5f, y, color, 1.3f);
}

void iconClose(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.3f;
    c.line(cx - r, cy - r, cx + r, cy + r, color, 1.5f);
    c.line(cx + r, cy - r, cx - r, cy + r, color, 1.5f);
}

void iconChevron(Canvas& c, float cx, float cy, float size, draw::Color color, bool right)
{
    const float u = size / 16.f;
    const float dx = (right ? 1.f : -1.f) * 3.2f * u;
    c.line(cx - dx, cy - 4.f * u, cx + dx, cy, color, 1.5f);
    c.line(cx + dx, cy, cx - dx, cy + 4.f * u, color, 1.5f);
}

void iconKeyboard(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float w = size * 0.92f;
    const float h = size * 0.62f;
    c.rect(cx - w * 0.5f, cy - h * 0.5f, w, h, 2.5f, draw::rgba(0, 0, 0, 0), color, 1.3f);
    for (int i = 0; i < 3; ++i)
        c.circle(cx - w * 0.24f + static_cast<float>(i) * w * 0.24f, cy - h * 0.14f, 1.1f, color);
    c.line(cx - w * 0.24f, cy + h * 0.18f, cx + w * 0.24f, cy + h * 0.18f, color, 1.3f);
}

// 1.40.0: a small esp box with four corner ticks and a head dot.
void iconTarget(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    const float x0 = cx - 4.6f * u, x1 = cx + 4.6f * u;
    const float y0 = cy - 5.6f * u, y1 = cy + 5.6f * u;
    const float t = 3.2f * u;
    c.line(x0, y0, x0 + t, y0, color, 1.4f);
    c.line(x0, y0, x0, y0 + t, color, 1.4f);
    c.line(x1, y0, x1 - t, y0, color, 1.4f);
    c.line(x1, y0, x1, y0 + t, color, 1.4f);
    c.line(x0, y1, x0 + t, y1, color, 1.4f);
    c.line(x0, y1, x0, y1 - t, color, 1.4f);
    c.line(x1, y1, x1 - t, y1, color, 1.4f);
    c.line(x1, y1, x1, y1 - t, color, 1.4f);
    c.circle(cx, cy, 1.5f * u, color);
}

// 1.42.0: a plus in a rounded square for the extras page.
void iconPlus(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.36f;
    const float arm = size * 0.2f;
    c.line(cx - r, cy - r, cx + r, cy - r, color, 1.4f);
    c.line(cx + r, cy - r, cx + r, cy + r, color, 1.4f);
    c.line(cx + r, cy + r, cx - r, cy + r, color, 1.4f);
    c.line(cx - r, cy + r, cx - r, cy - r, color, 1.4f);
    c.line(cx - arm, cy, cx + arm, cy, color, 1.5f);
    c.line(cx, cy - arm, cx, cy + arm, color, 1.5f);
}

// 1.43.0: a box with a text line under it for the overlay page.
void iconOverlay(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float w = size * 0.78f;
    const float h = size * 0.56f;
    const float x = cx - w * 0.5f;
    const float y = cy - h * 0.5f - size * 0.14f;
    c.rect(x, y, w, h, 2.5f, draw::rgba(0, 0, 0, 0), color, 1.3f);
    c.line(cx - w * 0.3f, cy + size * 0.36f, cx + w * 0.3f, cy + size * 0.36f, color, 1.4f);
}

// 1.43.0: a magnifier for the search page.
void iconSearch(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.28f;
    c.circle(cx - size * 0.1f, cy - size * 0.1f, r, color, false);
    c.line(cx + r * 0.55f, cy + r * 0.55f, cx + size * 0.42f, cy + size * 0.42f, color, 1.6f);
}

// 1.59.0: a ring with a moved centre for the fov page.
void iconFov(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.42f;
    c.circle(cx, cy, r, color, false);
    c.circle(cx + r * 0.35f, cy - r * 0.2f, 1.6f, color);
    c.line(cx - r * 0.55f, cy, cx - r * 0.2f, cy, color, 1.3f);
    c.line(cx, cy - r * 0.55f, cx, cy - r * 0.2f, color, 1.3f);
}

// 1.60.0: a dotted path with an arrow head for the trail page.
void iconTrail(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    c.circle(cx - 5.f * u, cy + 4.f * u, 1.4f * u, color);
    c.circle(cx - 1.f * u, cy + 1.f * u, 1.4f * u, color);
    c.circle(cx + 3.f * u, cy - 1.f * u, 1.4f * u, color);
    c.line(cx + 4.5f * u, cy - 2.f * u, cx + 7.f * u, cy - 5.f * u, color, 1.4f);
    c.line(cx + 7.f * u, cy - 5.f * u, cx + 4.5f * u, cy - 5.5f * u, color, 1.4f);
    c.line(cx + 7.f * u, cy - 5.f * u, cx + 6.5f * u, cy - 2.5f * u, color, 1.4f);
}

// 1.61.0: a small dial with a needle for the feel page.
void iconFeel(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.38f;
    c.circle(cx, cy, r, color, false);
    for (int i = 0; i < 3; ++i) {
        const float a = -2.2f + static_cast<float>(i) * 0.7f;
        c.line(cx + std::cos(a) * r * 0.72f, cy + std::sin(a) * r * 0.72f,
            cx + std::cos(a) * r, cy + std::sin(a) * r, color, 1.2f);
    }
    c.line(cx, cy, cx + r * 0.5f, cy - r * 0.45f, color, 1.5f);
    c.circle(cx, cy, 1.4f, color);
}

// 1.62.0: three small swatches for the colors page.
void iconColors(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.17f;
    const float gap = size * 0.42f;
    c.circle(cx - gap, cy, r, color, false);
    c.circle(cx, cy - gap * 0.5f, r, color, false);
    c.circle(cx + gap, cy, r, color, false);
    c.circle(cx, cy + gap * 0.5f, r, color, false);
}

// 1.63.0: a funnel for the filters page.
void iconFilters(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    c.line(cx - 6.f * u, cy - 4.f * u, cx + 6.f * u, cy - 4.f * u, color, 1.5f);
    c.line(cx - 6.f * u, cy - 4.f * u, cx - 1.5f * u, cy + 1.f * u, color, 1.4f);
    c.line(cx + 6.f * u, cy - 4.f * u, cx + 1.5f * u, cy + 1.f * u, color, 1.4f);
    c.line(cx - 1.5f * u, cy + 1.f * u, cx - 1.5f * u, cy + 5.f * u, color, 1.4f);
    c.line(cx + 1.5f * u, cy + 1.f * u, cx + 1.5f * u, cy + 5.f * u, color, 1.4f);
}

// 1.64.0: a small person for the human page.
void iconHuman(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    c.circle(cx, cy - 3.5f * u, 2.8f * u, color, false);
    c.line(cx - 5.f * u, cy + 5.f * u, cx - 3.f * u, cy + 2.f * u, color, 1.4f);
    c.line(cx - 3.f * u, cy + 2.f * u, cx + 3.f * u, cy + 2.f * u, color, 1.4f);
    c.line(cx + 3.f * u, cy + 2.f * u, cx + 5.f * u, cy + 5.f * u, color, 1.4f);
}

// 1.65.0: a small padlock for the lock page.
void iconLock(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    c.rect(cx - 4.5f * u, cy - 0.5f * u, 9.f * u, 6.5f * u, 1.6f * u,
        draw::rgba(0, 0, 0, 0), color, 1.4f);
    c.line(cx - 2.6f * u, cy - 0.5f * u, cx - 2.6f * u, cy - 3.2f * u, color, 1.4f);
    c.line(cx - 2.6f * u, cy - 3.2f * u, cx + 2.6f * u, cy - 3.2f * u, color, 1.4f);
    c.line(cx + 2.6f * u, cy - 3.2f * u, cx + 2.6f * u, cy - 0.5f * u, color, 1.4f);
    c.circle(cx, cy + 2.6f * u, 1.1f * u, color);
}

// 1.67.0: a small hit marker ring with four ticks for the feedback page.
void iconFeedback(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.34f;
    c.circle(cx, cy, r, color, false);
    const float inner = r * 0.62f;
    const float outer = r * 1.35f;
    c.line(cx, cy - outer, cx, cy - inner, color, 1.4f);
    c.line(cx + inner, cy, cx + outer, cy, color, 1.4f);
    c.line(cx, cy + inner, cx, cy + outer, color, 1.4f);
    c.line(cx - outer, cy, cx - inner, cy, color, 1.4f);
}

// 1.68.0: a warning triangle with a mark inside for the alerts page.
void iconAlerts(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    const float top = cy - 6.2f * u;
    const float left = cx - 6.6f * u;
    const float right = cx + 6.6f * u;
    const float bottom = cy + 5.4f * u;
    c.line(cx, top, right, bottom, color, 1.5f);
    c.line(right, bottom, left, bottom, color, 1.5f);
    c.line(left, bottom, cx, top, color, 1.5f);
    c.line(cx, cy - 1.6f * u, cx, cy + 1.4f * u, color, 1.6f);
    c.circle(cx, cy + 3.2f * u, 0.9f * u, color);
}

// 1.48.0: a small status pill with a dot and two lines for the hud page.
void iconHud(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float w = size * 0.94f;
    const float h = size * 0.62f;
    const float x = cx - w * 0.5f;
    const float y = cy - h * 0.5f;
    c.rect(x, y, w, h, 3.f, draw::rgba(0, 0, 0, 0), color, 1.3f);
    c.circle(x + w * 0.22f, y + h * 0.34f, 1.4f, color);
    c.line(x + w * 0.38f, y + h * 0.34f, x + w * 0.8f, y + h * 0.34f, color, 1.3f);
    c.line(x + w * 0.38f, y + h * 0.68f, x + w * 0.68f, y + h * 0.68f, color, 1.3f);
}

// 1.50.0: a key cap with a dot for the hotkeys page.
void iconHotkeys(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float w = size * 0.86f;
    const float h = size * 0.62f;
    const float x = cx - w * 0.5f;
    const float y = cy - h * 0.5f;
    c.rect(x, y, w, h, 3.f, draw::rgba(0, 0, 0, 0), color, 1.3f);
    c.circle(cx, cy, size * 0.12f, color);
}

// 1.52.0: a small screen with a top bar and a corner dot for the layout page.
void iconLayout(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float w = size * 0.94f;
    const float h = size * 0.7f;
    const float x = cx - w * 0.5f;
    const float y = cy - h * 0.5f;
    c.rect(x, y, w, h, 3.f, draw::rgba(0, 0, 0, 0), color, 1.3f);
    c.line(cx - w * 0.22f, y + h * 0.26f, cx + w * 0.22f, y + h * 0.26f, color, 1.4f);
    c.circle(x + w * 0.24f, y + h * 0.68f, 1.6f, color);
}

// 1.49.0: a circle with a plus for the misc page.
void iconMisc(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float r = size * 0.36f;
    c.circle(cx, cy, r, color, false);
    c.line(cx - r * 0.5f, cy, cx + r * 0.5f, cy, color, 1.5f);
    c.line(cx, cy - r * 0.5f, cx, cy + r * 0.5f, color, 1.5f);
}

// 1.45.0: three dots for the more page.
void iconMore(Canvas& c, float cx, float cy, float size, draw::Color color)
{
    const float u = size / 16.f;
    for (int i = -1; i <= 1; ++i)
        c.circle(cx + static_cast<float>(i) * 4.6f * u, cy, 1.9f * u, color);
}

// 1.45.0: a small star for the pin button on the search page.
void iconStar(Canvas& c, float cx, float cy, float r, draw::Color color, bool filled)
{
    float px[5]{}, py[5]{};
    for (int i = 0; i < 5; ++i) {
        const float a = -1.5707963f + static_cast<float>(i) * 6.2831853f / 5.f;
        px[i] = cx + std::cos(a) * r;
        py[i] = cy + std::sin(a) * r;
    }
    for (int i = 0; i < 5; ++i) {
        const int j = (i + 2) % 5;
        c.line(px[i], py[i], px[j], py[j], color, filled ? 1.7f : 1.1f);
    }
    if (filled) c.circle(cx, cy, r * 0.32f, color);
}

void icon(Canvas& c, int kind, float cx, float cy, float size, draw::Color color)
{
    switch (kind) {
    case 0: iconEye(c, cx, cy, size, color); break;
    case 1: iconCrosshair(c, cx, cy, size, color); break;
    case 2: iconRadar(c, cx, cy, size, color); break;
    case 3: iconNut(c, cx, cy, size, color); break;
    case 4: iconSliders(c, cx, cy, size, color); break;
    case 5: iconInfo(c, cx, cy, size, color); break;
    case 6: iconBolt(c, cx, cy, size, color); break;
    case 7: iconKeyboard(c, cx, cy, size, color); break;
    case 8: iconReticle(c, cx, cy, size, color); break;
    case 9: iconTune(c, cx, cy, size, color); break;
    case 10: iconFolder(c, cx, cy, size, color); break;
    case 11: iconTarget(c, cx, cy, size, color); break;
    case 12: iconPlus(c, cx, cy, size, color); break;
    case 13: iconOverlay(c, cx, cy, size, color); break;
    case 14: iconMore(c, cx, cy, size, color); break;
    case 15: iconHud(c, cx, cy, size, color); break;
    case 16: iconMisc(c, cx, cy, size, color); break;
    case 17: iconHotkeys(c, cx, cy, size, color); break;
    case 18: iconLayout(c, cx, cy, size, color); break;
    // 1.58.0: the screen, look, view and search pages each get their own
    // icon. Before this the last three slots had no icon at all.
    case 19: iconOverlay(c, cx, cy, size, color); break;
    case 20: iconEye(c, cx, cy, size, color); break;
    case 21: iconHud(c, cx, cy, size, color); break;
    // 1.59.0: the fov page sits before search, so search moves to slot 23.
    // 1.60.0: the trail page sits before search, so search moves to slot 24.
    // 1.61.0: the feel page sits before search, so search moves to slot 25.
    case 22: iconFov(c, cx, cy, size, color); break;
    case 23: iconTrail(c, cx, cy, size, color); break;
    case 24: iconFeel(c, cx, cy, size, color); break;
    // 1.63.0: the filters page sits before search, so search moves to slot 27.
    // 1.64.0: the human page sits before search, so search moves to slot 28.
    // 1.65.0: the lock page sits before search, so search moves to slot 29.
    // 1.67.0: the feedback page sits before search, so search moves to slot 30.
    // 1.68.0: the alerts page sits before search, so search moves to slot 31.
    case 25: iconColors(c, cx, cy, size, color); break;
    case 26: iconFilters(c, cx, cy, size, color); break;
    case 27: iconHuman(c, cx, cy, size, color); break;
    case 28: iconLock(c, cx, cy, size, color); break;
    case 29: iconFeedback(c, cx, cy, size, color); break;
    case 30: iconAlerts(c, cx, cy, size, color); break;
    case 31: iconSearch(c, cx, cy, size, color); break;
    default: break;
    }
}

struct Card {
    float x;
    float y;
    float w;
    float h;
    float rowY;
    float noteY;
    float rowH = 34.f;
};

Card card(Canvas& c, float x, float y, float w, float rows, const char* title, int iconKind,
    const char* hint = nullptr, bool note = false, float rowH = 34.f)
{
    constexpr float pad = 13.f;
    constexpr float titleH = 26.f;
    const float h = pad * 2.f + titleH + rows * rowH + (note ? 20.f : 0.f);
    c.rect(x, y, w, h, 8.f, kCard, kBorder, 1.f);
    c.line(x + 10.f, y + 1.5f, x + w - 10.f, y + 1.5f, kHighlight, 1.f);
    if (iconKind >= 0) icon(c, iconKind, x + 22.f, y + pad + 10.f, 14.f, kAccent);
    c.text(x + (iconKind >= 0 ? 36.f : pad), y + pad + 2.f, 15.f, title, kText, true);
    if (hint) c.text(x + (iconKind >= 0 ? 36.f + textWidth(title, 15.f) + 10.f : pad + textWidth(title, 15.f) + 10.f),
        y + pad + 3.f, 13.f, hint, kDim);
    // 1.33.0: a hairline under the header groups the title apart from the rows.
    c.line(x + 13.f, y + pad + titleH - 0.5f, x + w - 13.f, y + pad + titleH - 0.5f, kRowLine, 1.f);
    return Card{ x, y, w, h, y + pad + titleH, y + pad + titleH + rows * rowH, rowH };
}

void cardNote(Canvas& c, const Card& card, const char* text)
{
    c.text(card.x + 13.f, card.noteY + 3.f, 13.f, text, kDim);
}

void rowLine(Canvas& c, const Card& card, float y)
{
    if (y + card.rowH < card.noteY - 0.5f)
        c.line(card.x + 13.f, y + card.rowH - 0.5f, card.x + card.w - 13.f, y + card.rowH - 0.5f, kRowLine, 1.f);
}

bool toggleRow(Canvas& c, const Card& card, float row, const char* label, bool& value)
{
    const float y = card.rowY + row * card.rowH;
    const draw::Rect rowHit{ card.x, y, card.w, card.rowH };
    const bool rowHot = c.hot(rowHit);
    if (rowHot) c.rect(rowHit.x + 4.f, rowHit.y + 1.f, rowHit.w - 8.f, rowHit.h - 2.f, 6.f, kHover);
    c.text(card.x + 13.f, y + 8.f, 15.f, label, kText);
    const draw::Rect hit{ card.x + card.w - 13.f - 38.f, y + (card.rowH - 21.f) * 0.5f, 38.f, 21.f };
    const bool pressed = c.clicked(rowHit);
    if (pressed) value = !value;
    const bool hot = c.hot(hit);
    const float on = value ? 1.f : 0.f;
    const draw::Color fill = value ? kAccent : (hot ? kHover : kTrack);
    c.rect(hit.x, hit.y, hit.w, hit.h, 10.5f, fill, value ? kAccentLine : kBorder, 1.f);
    const float knobX = hit.x + 10.5f + (hit.w - 21.f) * on;
    c.circle(knobX, hit.y + 10.5f, 7.f, value ? kOnAccent : (hot ? kText : kMuted));
    rowLine(c, card, y);
    return pressed;
}

bool valueRow(Canvas& c, const Card& card, float row, const char* label, const char* value,
    draw::Color tint, float rowH = 34.f)
{
    const float y = card.rowY + row * rowH;
    c.text(card.x + 13.f, y + 8.f, 15.f, label, kText);
    const float w = textWidth(value, 15.f);
    c.text(card.x + card.w - 13.f - w, y + 8.f, 15.f, value, tint);
    rowLine(c, card, y);
    return false;
}

// 1.33.0: a value row whose right side is a small pill with a dot, so a state
// reads at a glance (checking, up to date, update available, unknown).
bool badgeRow(Canvas& c, const Card& card, float row, const char* label, const char* value,
    draw::Color tint)
{
    const float y = card.rowY + row * card.rowH;
    c.text(card.x + 13.f, y + 8.f, 15.f, label, kText);
    const float textW = textWidth(value, 13.f);
    const float w = textW + 30.f;
    const float x = card.x + card.w - 13.f - w;
    const float by = y + (card.rowH - 22.f) * 0.5f;
    c.rect(x, by, w, 22.f, 11.f, draw::rgba(tint.r, tint.g, tint.b, 24),
        draw::rgba(tint.r, tint.g, tint.b, 80), 1.f);
    c.circle(x + 11.f, by + 11.f, 3.2f, tint);
    c.text(x + 18.f, by + 3.f, 13.f, value, tint);
    rowLine(c, card, y);
    return false;
}

void sliderRow(Canvas& c, const Card& card, float row, const char* label, float& value,
    float low, float high, const char* suffix, int decimals)
{
    const float y = card.rowY + row * card.rowH;
    if (c.hot(draw::Rect{ card.x, y, card.w, card.rowH }))
        c.rect(card.x + 4.f, y + 1.f, card.w - 8.f, card.rowH - 2.f, 6.f, kHover);
    c.text(card.x + 13.f, y + 8.f, 15.f, label, kText);
    const float chipW = 62.f;
    const float trackX = card.x + 13.f + 112.f;
    const float trackW = card.w - 13.f * 2.f - 112.f - chipW - 10.f;
    const draw::Rect track{ trackX, y + (card.rowH - 6.f) * 0.5f, trackW, 6.f };
    const bool dragging = c.input().down && c.hot(track);
    if (dragging) {
        // `hot` converts window pixels to design pixels. The value must use
        // the same point; a 150% window used to jump to the far end.
        const float mouseX = c.input().mouseX / c.scale();
        const float t = std::clamp((mouseX - track.x) / track.w, 0.f, 1.f);
        value = low + (high - low) * t;
    }
    const float t = std::clamp((value - low) / (high - low), 0.f, 1.f);
    c.rect(track.x, track.y, track.w, track.h, 3.f, kTrack);
    c.rect(track.x, track.y, track.w * t, track.h, 3.f, kAccent);
    const float knobX = track.x + track.w * t;
    // 1.33.0: the knob grows a little while the slider is held.
    c.circle(knobX, track.y + track.h * 0.5f, dragging ? 7.4f : 6.5f, kAccent);
    c.circle(knobX, track.y + track.h * 0.5f, dragging ? 4.8f : 4.2f, kText);
    char text[40]{};
    if (decimals > 0) std::snprintf(text, sizeof(text), "%.*f%s", decimals, value, suffix ? suffix : "");
    else std::snprintf(text, sizeof(text), "%.0f%s", value, suffix ? suffix : "");
    const float chipX = card.x + card.w - 13.f - chipW;
    const float chipY = y + (card.rowH - 24.f) * 0.5f;
    c.rect(chipX, chipY, chipW, 24.f, 6.f, kSurface, dragging ? kAccent : kBorder, 1.f);
    c.centered(chipX, chipY, chipW, 24.f, 15.f, text, kText);
    rowLine(c, card, y);
}

bool segment(Canvas& c, Card& card, const char* const* items, int count, int& current, float width,
    float x = -1.f, float fontSize = 15.f, float height = 28.f)
{
    const float y = card.rowY;
    const float h = height;
    const float left = x < 0.f ? card.x + 13.f : x;
    c.rect(left, y, width, h, 7.f, kTrack, kBorder, 1.f);
    const float cell = width / static_cast<float>(count);
    bool changed = false;
    for (int i = 0; i < count; ++i) {
        const draw::Rect hit{ left + cell * i, y, cell, h };
        if (c.clicked(hit)) { current = i; changed = true; }
        const bool selected = current == i;
        if (selected)
            c.rect(hit.x + 2.f, hit.y + 2.f, hit.w - 4.f, hit.h - 4.f, 5.f, kAccent);
        c.centered(hit.x, hit.y, hit.w, hit.h, fontSize, items[i],
            selected ? kOnAccent : (c.hot(hit) ? kText : kMuted));
    }
    card.rowY += 34.f;
    return changed;
}

bool accentButton(Canvas& c, float x, float y, float w, float h, const char* label)
{
    const draw::Rect hit{ x, y, w, h };
    const bool pressed = c.clicked(hit);
    // 1.33.0: a hovered button lifts one pixel; the hit box stays put.
    const float lift = c.hot(hit) ? -1.f : 0.f;
    c.rect(x, y + lift, w, h, 7.f, c.hot(hit) ? kAccentBright : kAccent, kAccentLine, 1.f);
    c.centered(x, y + lift, w, h, 15.f, label, kOnAccent, true);
    return pressed;
}

bool ghostButton(Canvas& c, float x, float y, float w, float h, const char* label)
{
    const draw::Rect hit{ x, y, w, h };
    const bool pressed = c.clicked(hit);
    const float lift = c.hot(hit) ? -1.f : 0.f;
    c.rect(x, y + lift, w, h, 7.f, c.hot(hit) ? kHover : kSurface,
        c.hot(hit) ? kBorderStrong : kBorder, 1.f);
    c.centered(x, y + lift, w, h, 15.f, label, c.hot(hit) ? kText : kMuted);
    return pressed;
}

void keyChip(Canvas& c, const Card& card, float row, const char* label, const char* key,
    bool waiting, bool& pressed, float rowH = 34.f)
{
    const float y = card.rowY + row * rowH;
    c.text(card.x + 13.f, y + 8.f, 15.f, label, kText);
    const draw::Rect hit{ card.x + card.w - 13.f - 132.f, y + (rowH - 24.f) * 0.5f, 132.f, 24.f };
    if (c.hot(draw::Rect{ card.x, y, card.w, rowH }))
        c.rect(card.x + 4.f, y + 1.f, card.w - 8.f, rowH - 2.f, 6.f, kHover);
    pressed = c.clicked(hit);
    c.rect(hit.x, hit.y, hit.w, hit.h, 6.f, kSurface, waiting ? kAccent : kBorder, waiting ? 1.5f : 1.f);
    c.centered(hit.x, hit.y, hit.w, hit.h, 15.f, waiting ? "press a key" : key,
        waiting ? kAccent : kText);
}

void header(Canvas& c, Host& host, State& state)
{
    c.rect(0, 0, kWidth, kHeader, 0.f, kHeaderBg);
    c.rect(0, kHeader - 1.f, kWidth, 1.f, 0.f, kBorder);
    c.rect(12.f, 0.f, kWidth - 24.f, 3.f, 1.5f, kAccent);

    c.rect(18.f, 13.f, 28.f, 28.f, 8.f, kAccentDeep, kAccentLine, 1.f);
    iconWraith(c, 32.f, 27.f, 16.f, kText);
    c.text(54.f, 7.f, 21.f, "combat wraith", kText, true);
    c.text(54.f, 31.f, 15.f, std::string("external overlay  |  v") + WRAITH_VERSION, kDim);

    // 1.34.0: the simple / advanced switch lives in the header so the mode is
    // visible on every page. The choice is saved at once, and a page that
    // simple mode hides falls back to visuals so the menu never shows an
    // unlisted page.
    {
        static const char* modes[] = { "simple", "advanced" };
        const int mode = simpleMode() ? 0 : 1;
        const draw::Rect track = layout::modeToggle();
        c.rect(track.x, track.y, track.w, track.h, 7.f, kTrack, kBorder, 1.f);
        for (int i = 0; i < 2; ++i) {
            const draw::Rect cell = layout::modeCell(i);
            if (c.clicked(cell) && mode != i) {
                app::gSet.uiMode = i;
                if (!pageVisible(state.page)) state.page = 0;
                state.status = host.save();
            }
            if (mode == i)
                c.rect(cell.x + 2.f, cell.y + 2.f, cell.w - 4.f, cell.h - 4.f, 5.f, kAccent);
            c.centered(cell.x, cell.y, cell.w, cell.h, 12.f, modes[i],
                mode == i ? kOnAccent : (c.hot(cell) ? kText : kMuted));
        }
    }

    const bool live = host.live();
    const char* stateText = live ? "game live" : "game offline";
    const draw::Color tint = live ? kLive : kWarning;
    const draw::Rect pill = layout::statusPill(live);
    // The status is also the shortest way to the process page: one click on
    // the pill answers "what is it reading?" from any page.
    const bool hot = c.hot(pill);
    c.rect(pill.x, pill.y, pill.w, pill.h, 10.f,
        draw::rgba(tint.r, tint.g, tint.b, hot ? 46 : 24),
        draw::rgba(tint.r, tint.g, tint.b, hot ? 130 : 76), 1.f);
    c.circle(pill.x + 11.f, pill.y + 10.f, 3.2f, tint);
    c.text(pill.x + 18.f, pill.y + 4.f, 15.f, stateText, tint);
    if (c.clicked(pill)) state.page = 5;

    const draw::Rect close = layout::close();
    if (c.hot(close)) c.rect(close.x, close.y, close.w, close.h, 8.f, draw::rgba(248, 113, 113, 41));
    iconClose(c, close.x + close.w * 0.5f, close.y + close.h * 0.5f, 12.f,
        c.hot(close) ? kDanger : kMuted);
}

void rail(Canvas& c, Host& host, State& state)
{
    c.rect(0, kHeader, kRail, kHeight - kHeader, 0.f, kRailBg);
    c.rect(kRail - 1.f, kHeader, 1.f, kHeight - kHeader, 0.f, kBorder);
    // 1.33.0: a small label names the list and a hairline separates the page
    // list from the simple / advanced switch.
    const int slots = visibleCount();
    c.text(16.f, 57.f, 11.f, "pages", kDim);
    // 1.66.0: the page counter names the slot in the rail, so a long list
    // never leaves the user guessing how far down it is.
    {
        char pos[24]{};
        std::snprintf(pos, sizeof(pos), "%d / %d", pageSlot(state.page) + 1, slots);
        c.text(kRail - 12.f - textWidth(pos, 11.f), 57.f, 11.f, pos, kDim);
    }
    c.line(12.f, kHeight - 84.f, kRail - 12.f, kHeight - 84.f, kBorder, 1.f);
    for (int i = 0; i < slots; ++i) {
        const int page = slotPage(i);
        const draw::Rect hit = layout::nav(i);
        const bool selected = state.page == page;
        if (c.clicked(hit)) state.page = page;
        if (selected) {
            c.rect(hit.x, hit.y, hit.w, hit.h, 7.f, kAccentSoft, kAccentLine, 1.f);
        } else if (c.hot(hit)) {
            c.rect(hit.x, hit.y, hit.w, hit.h, 7.f, kHover);
        }
        icon(c, page, hit.x + 19.f, hit.y + hit.h * 0.5f, 15.f,
            selected ? kAccent : (c.hot(hit) ? kText : kMuted));
        c.text(hit.x + 35.f, hit.y + (hit.h - 15.f) * 0.5f, 15.f, kPages[page],
            selected ? kText : (c.hot(hit) ? kText : kMuted));
    }

    // 1.66.0: simple mode shows a short note under the three pages. The note
    // is a button: one click switches to advanced mode and shows every page.
    if (simpleMode()) {
        const draw::Rect note{ 12.f, 127.f, 134.f, 86.f };
        const bool noteHot = c.hot(note);
        c.rect(note.x, note.y, note.w, note.h, 8.f, kCard, noteHot ? kBorderStrong : kBorder, 1.f);
        c.text(note.x + 10.f, note.y + 8.f, 12.f, "simple mode", kText, true);
        c.text(note.x + 10.f, note.y + 26.f, 11.f, "only the main", kDim);
        c.text(note.x + 10.f, note.y + 40.f, 11.f, "pages are shown.", kDim);
        c.text(note.x + 10.f, note.y + 58.f, 11.f, "advanced mode", noteHot ? kText : kAccent);
        c.text(note.x + 10.f, note.y + 72.f, 11.f, "shows all pages.", noteHot ? kText : kAccent);
        if (c.clicked(note)) {
            app::gSet.uiMode = 1;
            state.status = host.save();
        }
    }

    // The accent bar glides from the previous slot to the new one while the
    // page fades in. A host with no clock snaps it to the target slot.
    {
        const draw::Rect target = layout::nav(pageSlot(state.page));
        const float barInset = (target.h - 3.f) * 0.5f;
        float barY = target.y + barInset;
        if (state.prevPage >= 0 && state.prevPage != state.page
            && pageVisible(state.prevPage) && state.pageFade < 1.f) {
            const draw::Rect from = layout::nav(pageSlot(state.prevPage));
            const float t = std::clamp(state.pageFade, 0.f, 1.f);
            const float eased = 1.f - (1.f - t) * (1.f - t);
            barY = (from.y + barInset) + ((target.y + barInset) - (from.y + barInset)) * eased;
        }
        c.rect(target.x, barY, 3.f, 3.f, 1.5f, kAccent);
    }

    // 1.34.0: the update button and the page pager sit at the bottom of the
    // rail, so the header keeps room for the simple / advanced switch.
    {
        const wraith::update::Info info = host.updateInfo();
        if (info.status == wraith::update::Status::Available) {
            const bool staged = wraith::update::hasStagedUpdate(info);
            const std::string label = staged ? std::string("update ready")
                : "update " + (info.latest.empty() ? std::string("available") : info.latest);
            const draw::Color btnTint = staged ? kSuccess : kWarning;
            const draw::Rect btn = layout::updateButton(label);
            const bool btnHot = c.hot(btn);
            c.rect(btn.x, btn.y, btn.w, btn.h, 8.f,
                draw::rgba(btnTint.r, btnTint.g, btnTint.b, btnHot ? 48 : 24),
                draw::rgba(btnTint.r, btnTint.g, btnTint.b, btnHot ? 130 : 80), 1.f);
            c.circle(btn.x + 12.f, btn.y + 14.f, 3.0f, btnTint);
            c.text(btn.x + 20.f, btn.y + 7.f, 12.f, elide(label, 12.f, btn.w - 28.f).c_str(), btnTint);
            if (c.clicked(btn)) {
                if (!pageVisible(6)) {
                    app::gSet.uiMode = 1;
                    state.status = host.save();
                }
                state.page = 6;
            }
        }
    }
    {
        const draw::Rect track = layout::pager();
        c.rect(track.x, track.y, track.w, track.h, 7.f, kTrack, kBorder, 1.f);
        for (int i = 0; i < 2; ++i) {
            const draw::Rect step = layout::pageStep(i ? 1 : -1);
            const bool stepHot = c.hot(step);
            if (stepHot) c.rect(step.x + 2.f, step.y + 2.f, step.w - 4.f, step.h - 4.f, 5.f, kHover);
            // 1.66.0: the arrows carry a word, so the pager reads as prev and
            // next at a glance.
            const char* word = i ? "next" : "prev";
            const float wordW = textWidth(word, 12.f);
            const float groupW = 14.f + 5.f + wordW;
            const float gx = step.x + (step.w - groupW) * 0.5f;
            const float cy = step.y + step.h * 0.5f;
            const draw::Color tint = stepHot ? kText : kMuted;
            if (i == 0) {
                iconChevron(c, gx + 7.f, cy, 14.f, tint, false);
                c.text(gx + 19.f, cy - 6.f, 12.f, word, tint);
            } else {
                c.text(gx, cy - 6.f, 12.f, word, tint);
                iconChevron(c, gx + wordW + 12.f, cy, 14.f, tint, true);
            }
            if (c.clicked(step)) state.page = stepPage(state.page, i ? 1 : -1);
        }
        c.line(track.x + track.w * 0.5f, track.y + 6.f, track.x + track.w * 0.5f,
            track.y + track.h - 6.f, kRowLine, 1.f);
    }

    char fps[32]{};
    std::snprintf(fps, sizeof(fps), "%.0f fps", state.fps);
    c.text(16.f, kHeight - 26.f, 15.f, fps, kDim);
}

// 1.27.0: the rgb speed lives on the rgb cell of the colour segment. The hint
// and the click handler read the same rectangle. Canvas::clicked does not
// consume the click, so the hint can preview the colour and speed that this
// frame's click will leave armed instead of trailing it by one repaint.
draw::Rect rgbCellRect(float cardY)
{
    const float cell = 348.f / static_cast<float>(xhair::colorCount);
    return draw::Rect{ 178.f + 13.f + cell * 6.f, cardY + 13.f + 26.f + 68.f, cell, 28.f };
}

struct ColourPreview {
    int tint;
    int speed;
};

ColourPreview previewColour(Canvas& c, float cardY)
{
    const int armed = app::gSet.crosshairColor.load();
    int tint = armed;
    const float x = 178.f + 13.f;
    const float y = cardY + 13.f + 26.f + 68.f;
    const float cell = 348.f / static_cast<float>(xhair::colorCount);
    for (int i = 0; i < xhair::colorCount; ++i) {
        if (c.clicked(draw::Rect{ x + cell * i, y, cell, 28.f })) tint = i;
    }
    int speed = xhair::clampRgbSpeed(app::gSet.crosshairRgbSpeed.load());
    if (armed == 6 && tint == 6 && c.clicked(rgbCellRect(cardY)))
        speed = xhair::rgbSpeedNext(speed);
    return { tint, speed };
}

std::string crosshairHint(Canvas& c, float cardY, const char* idle)
{
    const ColourPreview preview = previewColour(c, cardY);
    if (preview.tint != 6) return idle;
    return std::string("rgb speed: ") + xhair::rgbSpeedName(preview.speed) + " (click rgb)";
}

// 1.30.0: live crosshair preview. It draws the same shape, colour, outline,
// drop shade, opacity, breathe and rgb speed the overlay uses, on a flat dark
// panel with a bright band in the middle so the outline stays readable. The
// sight scales down only when it does not fit the panel; a normal sight draws
// at 1:1. Returns the scale so the caller can name a shrunk preview.
float crosshairPreview(Canvas& c, float x, float y, float w, float h, float clock)
{
    c.rect(x, y, w, h, 8.f, kCard, kBorder, 1.f);
    const float bandW = w * 0.34f;
    c.rect(x + (w - bandW) * 0.5f, y + 5.f, bandW, h - 10.f, 4.f,
        draw::rgba(214, 220, 230, 255));

    const float length = app::gSet.crosshairLength.load();
    const float gap = app::gSet.crosshairGap.load();
    const float thickness = app::gSet.crosshairThickness.load() > 0.f
        ? app::gSet.crosshairThickness.load() : 1.f;
    const int edge = xhair::clampEdge(app::gSet.crosshairEdge.load());
    const float scale = xhair::previewScale(length, gap, thickness, edge, h * 0.5f - 10.f);
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;

    if (!app::gSet.crosshair.load()) {
        c.centered(cx - 20.f, cy - 8.f, 40.f, 16.f, 13.f, "off", kDim);
        return scale;
    }

    const xhair::Shape s = app::gSet.crosshairBreathe.load()
        ? xhair::breathed(app::gSet.crosshairStyle.load(), length, gap, thickness,
            app::gSet.crosshairDot.load(), clock)
        : xhair::shape(app::gSet.crosshairStyle.load(), length, gap, thickness,
            app::gSet.crosshairDot.load());
    const xhair::Rgb rgb = xhair::colorAt(app::gSet.crosshairColor.load(), clock,
        xhair::huePeriod(app::gSet.crosshairRgbSpeed.load()));
    const int opacity = xhair::clampOpacity(
        static_cast<int>(app::gSet.crosshairOpacity.load() + 0.5f));
    const draw::Color tint = draw::rgba(rgb.r, rgb.g, rgb.b, xhair::opacityAlpha(255, opacity));
    const draw::Color edgeColor = draw::rgba(0, 0, 0, xhair::opacityAlpha(190, opacity));
    const draw::Color shade = draw::rgba(0, 0, 0, xhair::opacityAlpha(xhair::shadowAlpha, opacity));
    const bool outline = app::gSet.crosshairOutline.load();
    const bool shadow = app::gSet.crosshairShadow.load();
    const float armW = thickness * scale;
    const float edgeW = xhair::outlineWidth(thickness, edge) * scale;
    const float shadowW = xhair::shadowWidth(thickness, edge) * scale;
    const float shift = xhair::shadowShift * scale;

    for (int i = 0; i < s.count; ++i) {
        const xhair::Segment& seg = s.seg[i];
        const float x1 = cx + seg.x1 * scale;
        const float y1 = cy + seg.y1 * scale;
        const float x2 = cx + seg.x2 * scale;
        const float y2 = cy + seg.y2 * scale;
        if (shadow) c.line(x1 + shift, y1 + shift, x2 + shift, y2 + shift, shade, shadowW);
        if (outline) c.line(x1, y1, x2, y2, edgeColor, edgeW);
        c.line(x1, y1, x2, y2, tint, armW);
    }
    if (s.ring) {
        const float r = s.ringRadius * scale;
        if (shadow) c.circle(cx + shift, cy + shift, r, shade, false);
        if (outline) c.circle(cx, cy, r + edgeW * 0.5f, edgeColor, false);
        c.circle(cx, cy, r, tint, false);
    }
    if (s.dot) {
        const float r = s.dotRadius * scale;
        if (shadow) c.circle(cx + shift, cy + shift, r + 1.f + xhair::shadowSpread * scale, shade);
        if (outline) c.circle(cx, cy, r + 1.f, edgeColor);
        c.circle(cx, cy, r, tint);
    }
    return scale;
}

void pageVisuals(Canvas& c, float clock)
{
    static const char* boxStyles[] = { "full", "corners" };
    if (simpleMode()) {
        // Simple: the four switches that matter, nothing else.
        Card elements = card(c, 178.f, 122.f, 374.f, 4.f, "elements", 0, "per-player drawing");
        bool esp = app::gSet.esp.load();
        bool box = app::gSet.box.load();
        bool health = app::gSet.healthBar.load();
        bool distance = app::gSet.distance.load();
        toggleRow(c, elements, 0.f, "esp master", esp);
        toggleRow(c, elements, 1.f, "boxes", box);
        toggleRow(c, elements, 2.f, "health bars", health);
        toggleRow(c, elements, 3.f, "distance", distance);
        app::gSet.esp = esp;
        app::gSet.box = box;
        app::gSet.healthBar = health;
        app::gSet.distance = distance;

        // The custom crosshair stays one card in simple mode: on/off, the
        // style and the colour. Length, gap, thickness and outline live on
        // the crosshair page in advanced mode.
        static const char* styles[] = { "cross", "dot", "circle", "T" };
        static const char* colors[] = { "white", "green", "cyan", "red", "pink", "yellow", "rgb" };
        const float crossY = elements.y + elements.h + 12.f;
        // 1.27.0: the simple card names the rgb speed too when rgb is armed.
        const std::string crossHint = crosshairHint(c, crossY, "drawn at the centre of the screen");
        Card cross = card(c, 178.f, crossY, 374.f, 3.f, "crosshair", 8, crossHint.c_str());
        bool crossOn = app::gSet.crosshair.load();
        toggleRow(c, cross, 0.f, "crosshair", crossOn);
        app::gSet.crosshair = crossOn;
        // segment() draws at rowY and advances it by one row.
        cross.rowY += 34.f;
        int style = app::gSet.crosshairStyle.load();
        if (segment(c, cross, styles, xhair::styleCount, style, 348.f)) app::gSet.crosshairStyle = style;
        int tint = app::gSet.crosshairColor.load();
        const int prevTint = tint;
        if (segment(c, cross, colors, xhair::colorCount, tint, 348.f)) app::gSet.crosshairColor = tint;
        // 1.27.0: pressing the rgb cell again cycles the hue speed here too,
        // the same way the look card does on the advanced crosshair page.
        int rgbSpeed = xhair::clampRgbSpeed(app::gSet.crosshairRgbSpeed.load());
        if (tint == 6 && prevTint == 6 && c.clicked(rgbCellRect(crossY)))
            rgbSpeed = xhair::rgbSpeedNext(rgbSpeed);
        app::gSet.crosshairRgbSpeed = rgbSpeed;

        // 1.30.0: live preview under the card, so the sight can be tuned
        // without hiding the game behind the menu.
        // 1.32.0: 104 px tall, so the panel ends at 592 and the status toast
        // (596..622) never covers its bottom edge.
        const float previewY = cross.y + cross.h + 12.f;
        const float scale = crosshairPreview(c, 178.f, previewY, 374.f, 104.f, clock);
        c.text(190.f, previewY + 9.f, 12.f,
            scale < 1.f ? "preview · scaled to fit" : "preview · 1:1", kDim);
        return;
    }
    // 1.38.0: the limits card merged into the elements card, so the box
    // thickness slider fits next to the box style and the card ends at 568,
    // above the status toast.
    // 1.39.0: rows are 28 px high, so the card also holds the head dot switch
    // and the head size slider, and still ends above the status toast.
    // 1.41.0: the health text switch moved here from the tuning page, next to
    // the health bars switch, so the card holds fourteen rows and ends at 586.
    // 1.48.0: the head ring switch joins the card as row 14; rows are 27 px
    // high and the max distance hint moves into the title, so the card holds
    // fifteen rows and ends at 579, above the status toast.
    Card elements = card(c, 178.f, 122.f, 374.f, 15.f, "elements", 0, "0 m draws all players", false, 27.f);
    static const char* healthItems[] = { "off", "num", "%", "both" };
    static const char* distanceItems[] = { "off", "bottom", "top" };
    bool esp = app::gSet.esp.load();
    bool box = app::gSet.box.load();
    bool boxFilled = app::gSet.boxFilled.load();
    bool health = app::gSet.healthBar.load();
    bool snaplines = app::gSet.snaplines.load();
    bool team = app::gSet.teamCheck.load();
    bool offscreen = app::gSet.offscreen.load();
    bool headDot = app::gSet.headDot.load();
    bool headRing = app::gSet.headRing.load();
    int style = app::gSet.boxStyle.load();
    toggleRow(c, elements, 0.f, "esp master", esp);
    toggleRow(c, elements, 1.f, "boxes", box);
    // 1.33.0: the label sits on the left and the two-cell segment on the
    // right, like the method row. The old full-width segment covered the label.
    c.text(elements.x + 13.f, elements.rowY + 2.f * elements.rowH + 8.f, 15.f, "box style", kText);
    Card styleCard = elements;
    styleCard.rowY = elements.rowY + 2.f * elements.rowH;
    if (segment(c, styleCard, boxStyles, 2, style, 236.f, elements.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.boxStyle = style;
    // 1.38.0: box line width, 1..4 px.
    float boxThickness = static_cast<float>(app::gSet.boxThickness.load());
    sliderRow(c, elements, 3.f, "box thickness", boxThickness,
        static_cast<float>(app::limits::boxThicknessMin),
        static_cast<float>(app::limits::boxThicknessMax), " px", 0);
    app::gSet.boxThickness = static_cast<int>(std::lround(boxThickness));
    toggleRow(c, elements, 4.f, "box fill", boxFilled);
    toggleRow(c, elements, 5.f, "health bars", health);
    // 1.53.0: health text segment: off, number, percent or both.
    Card healthCard = elements;
    healthCard.rowY = elements.rowY + 6.f * elements.rowH;
    c.text(elements.x + 13.f, healthCard.rowY + 8.f, 15.f, "health text", kText);
    const bool healthTextOn = app::gSet.healthText.load();
    int healthMode = healthTextOn ? 1 + std::clamp(app::gSet.healthStyle.load(), 0, 2) : 0;
    if (segment(c, healthCard, healthItems, 4, healthMode, 236.f,
            elements.x + 13.f + 112.f, 13.f, 26.f)) {
        app::gSet.healthText = healthMode > 0;
        if (healthMode > 0) app::gSet.healthStyle = healthMode - 1;
    }
    // 1.53.0: distance segment: off, below the box or above it.
    Card distanceCard = elements;
    distanceCard.rowY = elements.rowY + 7.f * elements.rowH;
    c.text(elements.x + 13.f, distanceCard.rowY + 8.f, 15.f, "distance", kText);
    const bool distanceOn = app::gSet.distance.load();
    int distanceMode = distanceOn ? 1 + std::clamp(app::gSet.distanceSide.load(), 0, 1) : 0;
    if (segment(c, distanceCard, distanceItems, 3, distanceMode, 236.f,
            elements.x + 13.f + 112.f, 13.f, 26.f)) {
        app::gSet.distance = distanceMode > 0;
        if (distanceMode > 0) app::gSet.distanceSide = distanceMode - 1;
    }
    toggleRow(c, elements, 8.f, "snaplines", snaplines);
    toggleRow(c, elements, 9.f, "team filter", team);
    toggleRow(c, elements, 10.f, "offscreen arrows", offscreen);
    float maxDistance = app::gSet.maxDistance.load();
    sliderRow(c, elements, 11.f, "max distance", maxDistance, 0.f, 1000.f, " m", 0);
    // 1.39.0: the head dot switch moved here from the tuning page, next to
    // the head size slider.
    toggleRow(c, elements, 12.f, "head dot", headDot);
    float headSize = static_cast<float>(app::gSet.headDotSize.load());
    sliderRow(c, elements, 13.f, "head size", headSize,
        static_cast<float>(app::limits::headDotSizeMin),
        static_cast<float>(app::limits::headDotSizeMax), " px", 0);
    // 1.48.0: a ring around every enemy head.
    toggleRow(c, elements, 14.f, "head ring", headRing);
    app::gSet.esp = esp;
    app::gSet.box = box;
    app::gSet.boxFilled = boxFilled;
    app::gSet.healthBar = health;
    app::gSet.snaplines = snaplines;
    app::gSet.teamCheck = team;
    app::gSet.offscreen = offscreen;
    app::gSet.headDot = headDot;
    app::gSet.headRing = headRing;
    app::gSet.headDotSize = static_cast<int>(std::lround(headSize));
    app::gSet.maxDistance = maxDistance;
}

// 1.41.0: aim activation. The segment has four cells: hold, toggle, either
// and always. Toggle stays in settings.json as aim_toggle, so an old file
// keeps its mode.
int aimActivation()
{
    const int mode = app::gSet.aimMode.load();
    if (mode == 2) return 3;
    if (mode == 1) return 2;
    return app::gSet.aimToggle.load() ? 1 : 0;
}

void setAimActivation(int activation)
{
    app::gSet.aimMode = activation == 3 ? 2 : (activation == 2 ? 1 : 0);
    app::gSet.aimToggle = activation == 1;
}

// 1.42.0: trigger mode. The segment has three cells: hold, toggle and always.
// Toggle stays in settings.json as trigger_toggle, so an old file keeps its
// mode.
const char* const triggerModes[] = { "hold", "toggle", "always" };

int triggerModeValue()
{
    const int mode = app::gSet.triggerMode.load();
    if (mode == 2) return 2;
    if (mode == 1) return 1;
    return app::gSet.triggerToggle.load() ? 1 : 0;
}

void setTriggerMode(int mode)
{
    app::gSet.triggerMode = mode == 2 ? 2 : (mode == 1 ? 1 : 0);
    app::gSet.triggerToggle = mode == 1;
}

void pageAim(Canvas& c, Host& host, State& state)
{
    static const char* priorities[] = { "crosshair", "nearest", "health", "combined" };
    static const char* activations[] = { "hold", "toggle", "either", "always" };
    if (simpleMode()) {
        // Simple: aim on/off, fov, smoothing, the activation mode and the
        // target pick. Presets and the trigger card stay in advanced mode.
        Card aim = card(c, 178.f, 122.f, 374.f, 5.f, "aim", 1);
        bool aimbot = app::gSet.aimbot.load();
        float fov = app::gSet.aimFov.load();
        float smooth = app::gSet.aimSmooth.load();
        toggleRow(c, aim, 0.f, "aimbot", aimbot);
        sliderRow(c, aim, 1.f, "fov", fov, 10.f, 600.f, " px", 0);
        sliderRow(c, aim, 2.f, "smooth x", smooth, 1.f, 30.f, "", 0);
        // 1.41.0: activation replaces the aim toggle switch.
        Card activationCard = aim;
        activationCard.rowY = aim.rowY + 3.f * aim.rowH;
        c.text(aim.x + 13.f, activationCard.rowY + 8.f, 15.f, "activation", kText);
        int activation = aimActivation();
        if (segment(c, activationCard, activations, 4, activation, 236.f,
                aim.x + 13.f + 112.f, 13.f))
            setAimActivation(activation);
        app::gSet.aimbot = aimbot;
        app::gSet.aimFov = fov;
        app::gSet.aimSmooth = smooth;
        app::gSet.aimSmoothY = smooth;
        // 1.30.0: row 4 picks the aim target.
        Card priorityCard = aim;
        priorityCard.rowY = aim.rowY + 4.f * aim.rowH;
        int priority = app::gSet.aimPriority.load();
        if (segment(c, priorityCard, priorities, 4, priority, 348.f))
            app::gSet.aimPriority = priority;
        return;
    }
    static const char* presets[] = { "legit", "semi-rage", "rage" };
    int method = app::gSet.aimMethod.load();
    const char* methodHint = (method == 1 && !host.angleWriteReady()) ? "needs write chains" : nullptr;
    // 1.30.0: the old custom line moved into the card hint.
    // 1.37.0: max step and deadzone moved to the tuning page.
    // 1.41.0: the preset segment moved into the aim card as row 0, so the
    // card holds nine rows at 28 px (preset, aimbot, method, fov, smooth x,
    // smooth y, activation, priority, aim curve) and the trigger card holds
    // five rows. The cards end at 426 and 626, above the footer.
    const char* aimHint = methodHint ? methodHint
        : (host.preset() < 0 ? "custom: no preset" : nullptr);
    Card aim = card(c, 178.f, 122.f, 374.f, 9.f, "aim", 1, aimHint, false, 28.f);
    Card presetCard = aim;
    presetCard.rowY = aim.rowY;
    int current = host.preset();
    if (segment(c, presetCard, presets, 3, current, 348.f)) {
        host.applyPreset(current);
        state.status = std::string("preset applied: ") + presets[current];
    }
    bool aimbot = app::gSet.aimbot.load();
    float fov = app::gSet.aimFov.load();
    float smooth = app::gSet.aimSmooth.load();
    float smoothY = app::gSet.aimSmoothY.load();
    toggleRow(c, aim, 1.f, "aimbot", aimbot);
    // The Method row is one hit area. Its combo is only 24 px tall, so a click
    // on the label or on the row above the combo did nothing. One click on the
    // row flips the method once, the same as every toggle row.
    const draw::Rect methodRow{ aim.x, aim.rowY + 2.f * aim.rowH, aim.w, aim.rowH };
    if (c.hot(methodRow)) c.rect(methodRow.x, methodRow.y, methodRow.w, methodRow.h, 4.f, kHover);
    c.text(aim.x + 13.f, methodRow.y + 8.f, 15.f, "method", kText);
    const draw::Rect combo{ aim.x + aim.w - 13.f - 132.f,
        methodRow.y + (aim.rowH - 24.f) * 0.5f, 132.f, 24.f };
    c.rect(combo.x, combo.y, combo.w, combo.h, 6.f, kSurface, kBorder, 1.f);
    c.text(combo.x + 10.f, combo.y + 4.f, 15.f, method == 0 ? "mouse" : "angle write", kText);
    c.line(combo.x + combo.w - 18.f, combo.y + 10.f, combo.x + combo.w - 14.f, combo.y + 14.f, kDim, 1.3f);
    c.line(combo.x + combo.w - 14.f, combo.y + 14.f, combo.x + combo.w - 10.f, combo.y + 10.f, kDim, 1.3f);
    if (c.clicked(methodRow)) method = (method + 1) % 2;
    sliderRow(c, aim, 3.f, "fov", fov, 10.f, 600.f, " px", 0);
    sliderRow(c, aim, 4.f, "smooth x", smooth, 1.f, 30.f, "", 0);
    sliderRow(c, aim, 5.f, "smooth y", smoothY, 1.f, 30.f, "", 0);
    // 1.41.0: activation replaces the aim toggle switch.
    Card activationCard = aim;
    activationCard.rowY = aim.rowY + 6.f * aim.rowH;
    c.text(aim.x + 13.f, activationCard.rowY + 8.f, 15.f, "activation", kText);
    int activation = aimActivation();
    if (segment(c, activationCard, activations, 4, activation, 236.f,
            aim.x + 13.f + 112.f, 13.f))
        setAimActivation(activation);
    app::gSet.aimbot = aimbot;
    app::gSet.aimMethod = method;
    app::gSet.aimFov = fov;
    app::gSet.aimSmooth = smooth;
    app::gSet.aimSmoothY = smoothY;
    // 1.30.0: row 7 picks the aim target: closest to the crosshair (the old
    // rule), nearest in the world or lowest health.
    Card priorityCard = aim;
    priorityCard.rowY = aim.rowY + 7.f * aim.rowH;
    int priority = app::gSet.aimPriority.load();
    if (segment(c, priorityCard, priorities, 4, priority, 348.f))
        app::gSet.aimPriority = priority;
    // 1.41.0: aim curve, 0..100 %. 0 moves in a straight line.
    float curve = static_cast<float>(app::gSet.aimCurve.load());
    sliderRow(c, aim, 8.f, "aim curve", curve,
        static_cast<float>(app::limits::aimCurveMin),
        static_cast<float>(app::limits::aimCurveMax), " %", 0);
    app::gSet.aimCurve = static_cast<int>(std::lround(curve));

    Card trigger = card(c, 178.f, aim.y + aim.h + 8.f, 374.f, 5.f, "trigger", 6, nullptr, false, 28.f);
    bool triggerbot = app::gSet.triggerbot.load();
    float radius = app::gSet.triggerRadius.load();
    int delay = app::gSet.triggerDelay.load();
    int jitter = app::gSet.triggerJitterMs.load();
    toggleRow(c, trigger, 0.f, "triggerbot", triggerbot);
    // 1.42.0: trigger mode segment replaces the trigger toggle switch. Toggle
    // stays in settings.json as trigger_toggle, so an old file keeps its mode.
    Card triggerModeCard = trigger;
    triggerModeCard.rowY = trigger.rowY + 1.f * trigger.rowH;
    c.text(trigger.x + 13.f, triggerModeCard.rowY + 8.f, 15.f, "trigger mode", kText);
    int triggerMode = triggerModeValue();
    if (segment(c, triggerModeCard, triggerModes, 3, triggerMode, 236.f,
            trigger.x + 13.f + 112.f, 13.f))
        setTriggerMode(triggerMode);
    sliderRow(c, trigger, 2.f, "pixel radius", radius, 1.f, 40.f, " px", 0);
    // 1.35.0: the trigger delay uses the shared slider row, so a drag at 150%
    // lands at the same fraction as at 100% and the knob grows while held.
    float delayValue = static_cast<float>(delay);
    sliderRow(c, trigger, 3.f, "delay", delayValue, 0.f, 1000.f, " ms", 0);
    // 1.37.0: random extra wait per shot, so the click timing is not fixed.
    float jitterValue = static_cast<float>(jitter);
    sliderRow(c, trigger, 4.f, "jitter", jitterValue, static_cast<float>(app::limits::triggerJitterMin),
        static_cast<float>(app::limits::triggerJitterMax), " ms", 0);
    delay = static_cast<int>(std::lround(delayValue));
    jitter = static_cast<int>(std::lround(jitterValue));
    app::gSet.triggerbot = triggerbot;
    app::gSet.triggerRadius = radius;
    app::gSet.triggerDelay = delay;
    app::gSet.triggerJitterMs = jitter;
}

// 1.37.0: fine tuning that does not fit on the main pages: aim point, sticky
// target, start delay, aim offset, smooth variation, max step, deadzone,
// snapline origin, health text and head dot. Advanced mode only.
void pageTuning(Canvas& c)
{
    // 1.46.0: five aim points in top-to-bottom order. The stored values keep
    // 0 head and 1 chest (the old body point), so an old file aims at the
    // same spot.
    static const char* points[] = { "head", "neck", "chest", "waist", "legs" };
    static const int pointValues[] = { 0, 2, 1, 3, 4 };
    static const char* origins[] = { "bottom", "center", "top" };
    // 1.40.0: the health bar can sit on all four sides of the box.
    static const char* sides[] = { "left", "right", "top", "bottom" };
    // 1.39.0: rows are 28 px high, so the aim card holds eight rows and the
    // esp card four rows, both above the status toast.
    // 1.41.0: the aim card gains aim distance (nine rows plus the note) and
    // the esp card loses health text (three rows), so both still end above
    // the status toast.
    // 1.44.0: the aim card gains aim stick (ten rows plus the note) and the
    // esp card loses bar thickness (two rows), so both still end above the
    // status toast.
    // 1.48.0: the aim card gains aim delay var (eleven rows) and rows are
    // 27 px high; the max distance note moves into the title, so the aim card
    // ends at 471 and the esp card at 585, above the status toast.
    Card aim = card(c, 178.f, 122.f, 374.f, 11.f, "aim", 1,
        "fine tuning; 0 m uses max distance", false, 27.f);
    c.text(aim.x + 13.f, aim.rowY + 8.f, 15.f, "aim point", kText);
    Card pointCard = aim;
    pointCard.rowY = aim.rowY;
    int pointIndex = 0;
    for (int i = 0; i < 5; ++i)
        if (pointValues[i] == app::gSet.aimPoint.load()) pointIndex = i;
    if (segment(c, pointCard, points, 5, pointIndex, 236.f, aim.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.aimPoint = pointValues[pointIndex];
    float sticky = static_cast<float>(app::gSet.aimStickyMs.load());
    sliderRow(c, aim, 1.f, "switch delay", sticky, static_cast<float>(app::limits::aimStickyMin),
        static_cast<float>(app::limits::aimStickyMax), " ms", 0);
    float delay = static_cast<float>(app::gSet.aimDelayMs.load());
    sliderRow(c, aim, 2.f, "start delay", delay, static_cast<float>(app::limits::aimDelayMin),
        static_cast<float>(app::limits::aimDelayMax), " ms", 0);
    // 1.48.0: random extra wait on each aim start.
    float delayVar = static_cast<float>(app::gSet.aimDelayVar.load());
    sliderRow(c, aim, 3.f, "aim delay var", delayVar,
        static_cast<float>(app::limits::aimDelayVarMin),
        static_cast<float>(app::limits::aimDelayVarMax), " ms", 0);
    // 1.36.0: vertical aim offset and smooth variation.
    float offset = static_cast<float>(app::gSet.aimOffsetY.load());
    sliderRow(c, aim, 4.f, "aim offset", offset, static_cast<float>(app::limits::aimOffsetMin),
        static_cast<float>(app::limits::aimOffsetMax), " px", 0);
    float smoothVar = static_cast<float>(app::gSet.aimSmoothVar.load());
    sliderRow(c, aim, 5.f, "smooth variation", smoothVar,
        static_cast<float>(app::limits::aimSmoothVarMin),
        static_cast<float>(app::limits::aimSmoothVarMax), " %", 0);
    // 1.37.0: max step and deadzone moved here from the aim page.
    float maxStep = app::gSet.aimMaxStep.load();
    sliderRow(c, aim, 6.f, "max step", maxStep, app::limits::aimMaxStepMin,
        app::limits::aimMaxStepMax, " px", 0);
    float deadzone = app::gSet.aimDeadzone.load();
    sliderRow(c, aim, 7.f, "deadzone", deadzone, app::limits::aimDeadzoneMin,
        app::limits::aimDeadzoneMax, " px", 0);
    // 1.39.0: lead a moving target by its speed times this time.
    float prediction = static_cast<float>(app::gSet.aimPrediction.load());
    sliderRow(c, aim, 8.f, "prediction", prediction,
        static_cast<float>(app::limits::aimPredictionMin),
        static_cast<float>(app::limits::aimPredictionMax), " ms", 0);
    // 1.41.0: aim range in meters. 0 uses the max distance.
    float aimDistance = app::gSet.aimDistance.load();
    sliderRow(c, aim, 9.f, "aim distance", aimDistance,
        static_cast<float>(app::limits::aimDistanceMin),
        static_cast<float>(app::limits::aimDistanceMax), " m", 0);
    // 1.44.0: sticky FOV in percent. The locked target stays while it is
    // inside the FOV times this share. 100 keeps the old FOV edge.
    float stickPct = static_cast<float>(app::gSet.aimStickPct.load());
    sliderRow(c, aim, 10.f, "aim stick", stickPct,
        static_cast<float>(app::limits::aimStickMin),
        static_cast<float>(app::limits::aimStickMax), " %", 0);
    app::gSet.aimStickyMs = static_cast<int>(std::lround(sticky));
    app::gSet.aimDelayMs = static_cast<int>(std::lround(delay));
    app::gSet.aimDelayVar = static_cast<int>(std::lround(delayVar));
    app::gSet.aimOffsetY = static_cast<int>(std::lround(offset));
    app::gSet.aimSmoothVar = static_cast<int>(std::lround(smoothVar));
    app::gSet.aimMaxStep = maxStep;
    app::gSet.aimDeadzone = deadzone;
    app::gSet.aimPrediction = static_cast<int>(std::lround(prediction));
    app::gSet.aimDistance = aimDistance;
    app::gSet.aimStickPct = static_cast<int>(std::lround(stickPct));

    Card esp = card(c, 178.f, aim.y + aim.h + 8.f, 374.f, 2.f, "esp", 0, nullptr, false, 27.f);
    c.text(esp.x + 13.f, esp.rowY + 8.f, 15.f, "snapline from", kText);
    Card originCard = esp;
    originCard.rowY = esp.rowY;
    int origin = app::gSet.snaplineOrigin.load();
    if (segment(c, originCard, origins, 3, origin, 236.f, esp.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.snaplineOrigin = origin;
    // 1.39.0: the health bar sits on the left or the right of the box.
    // 1.40.0: the bar can also sit above or below the box.
    Card sideCard = esp;
    sideCard.rowY = esp.rowY + 1.f * esp.rowH;
    c.text(esp.x + 13.f, sideCard.rowY + 8.f, 15.f, "health side", kText);
    int side = app::gSet.healthSide.load();
    if (segment(c, sideCard, sides, 4, side, 236.f, esp.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.healthSide = side;
}

void pageRadar(Canvas& c)
{
    static const char* corners[] = { "left", "right", "top", "bottom" };
    // 1.40.0: rows are 28 px high, so the radar card holds four rows and the
    // world card eight rows plus the note, both above the status toast.
    // 1.47.0: the radar card gains radar trail (five rows at 28 px) and the
    // world card uses 27 px rows without a note, so both cards end above the
    // status toast.
    Card radar = card(c, 178.f, 122.f, 374.f, 5.f, "radar", 2, "no camera needed", false, 28.f);
    bool on = app::gSet.radar.load();
    bool cone = app::gSet.radarCone.load();
    bool trail = app::gSet.radarTrail.load();
    float size = app::gSet.radarSize.load();
    float range = app::gSet.radarRange.load();
    toggleRow(c, radar, 0.f, "radar", on);
    toggleRow(c, radar, 1.f, "view cone", cone);
    sliderRow(c, radar, 2.f, "size", size, 80.f, 360.f, " px", 0);
    sliderRow(c, radar, 3.f, "range", range, 20.f, 400.f, " m", 0);
    // 1.47.0: radar trail leaves fading dots behind each enemy.
    toggleRow(c, radar, 4.f, "radar trail", trail);
    app::gSet.radar = on;
    app::gSet.radarCone = cone;
    app::gSet.radarTrail = trail;
    app::gSet.radarSize = size;
    app::gSet.radarRange = range;

    // 1.39.0: rows are 28 px high, so the world card holds six rows and the
    // note, above the status toast.
    // 1.40.0: the radar corner and the radar background rows moved in, so the
    // world card holds eight rows.
    Card extras = card(c, 178.f, radar.y + radar.h + 12.f, 374.f, 8.f, "world", 1, nullptr, false, 27.f);
    bool fov = app::gSet.fovCircle.load();
    bool fovOnly = app::gSet.fovOnlyAim.load();
    bool north = app::gSet.radarNorth.load();
    bool mates = app::gSet.radarMates.load();
    bool square = app::gSet.radarSquare.load();
    bool radarBg = app::gSet.radarBg.load();
    toggleRow(c, extras, 0.f, "fov circle", fov);
    // 1.36.0: fov only aim and radar north up moved here from the tuning page,
    // so every world option sits together.
    toggleRow(c, extras, 1.f, "fov only aim", fovOnly);
    toggleRow(c, extras, 2.f, "radar north up", north);
    // 1.38.0: teammates show on the radar as small green dots.
    toggleRow(c, extras, 3.f, "radar mates", mates);
    // 1.39.0: square radar frame instead of the round one.
    toggleRow(c, extras, 4.f, "radar square", square);
    // 1.39.0: radar dot size, 2..8 px.
    float dotSize = static_cast<float>(app::gSet.radarDotSize.load());
    sliderRow(c, extras, 5.f, "dot size", dotSize,
        static_cast<float>(app::limits::radarDotSizeMin),
        static_cast<float>(app::limits::radarDotSizeMax), " px", 0);
    // 1.40.0: the radar sits in any of the four screen corners.
    Card cornerCard = extras;
    cornerCard.rowY = extras.rowY + 6.f * extras.rowH;
    c.text(extras.x + 13.f, cornerCard.rowY + 8.f, 15.f, "corner", kText);
    int corner = app::gSet.radarCorner.load();
    if (segment(c, cornerCard, corners, 4, corner, 236.f, extras.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.radarCorner = corner;
    // 1.40.0: the dark radar background can be turned off.
    toggleRow(c, extras, 7.f, "radar background", radarBg);
    app::gSet.fovCircle = fov;
    app::gSet.fovOnlyAim = fovOnly;
    app::gSet.radarNorth = north;
    app::gSet.radarMates = mates;
    app::gSet.radarSquare = square;
    app::gSet.radarDotSize = static_cast<int>(std::lround(dotSize));
    app::gSet.radarBg = radarBg;
}

// 1.41.0: live preview of the ESP box, health bar, head dot, snapline and
// distance text with the current settings. `top` is the top of the preview
// box and `cx` the centre of the preview column.
void espPreview(Canvas& c, float top, float cx, float clock)
{
    // 1.42.0: the preview follows the box size, box offset and text size
    // settings, clamped so it always fits inside the card. `top` is the head
    // position; the box top moves with the box offset.
    const float headY = top;
    const float cardBottom = top + 78.f;
    // 1.43.0: the preview text follows the text scale setting at 42 m.
    const float textPx = esp::scaledTextSize(esp::textSize(app::gSet.textSize.load()), 42.f,
        app::gSet.maxDistance.load(), app::gSet.textScale.load());
    const float textTop = cardBottom - 8.f - textPx;
    const float boxBottomMax = textTop - 3.f;
    const float boxTop = std::clamp(esp::boxTop(headY, app::gSet.boxOffsetY.load()),
        top - 6.f, boxBottomMax - 20.f);
    const float h = std::clamp(esp::boxHeight(44.f, app::gSet.boxHeight.load()), 20.f,
        boxBottomMax - boxTop);
    const float w = std::clamp(esp::boxWidth(22.f, app::gSet.boxWidth.load()), 12.f, 34.f);
    const float bottom = boxTop + h;
    const float left = cx - w * 0.5f;
    const esp::Rgb rgb = esp::enemyColor(app::gSet.espColor.load(), 1, clock,
        app::gSet.rgbSpeed.load());
    // 1.62.0: the preview follows the per-element colours.
    const esp::Rgb boxRgb = esp::elementColor(app::gSet.boxColor.load(), rgb);
    const esp::Rgb snapRgb = esp::elementColor(app::gSet.snaplineColor.load(), rgb);
    const esp::Rgb textRgb = esp::elementColor(app::gSet.textColor.load(), rgb);
    const esp::Rgb headRgb = esp::elementColor(app::gSet.headColor.load(), rgb);
    const draw::Color color = draw::rgba(boxRgb.r, boxRgb.g, boxRgb.b, 235);
    const int side = app::gSet.healthSide.load();
    const int thickness = app::gSet.healthThickness.load();
    const bool barOn = app::gSet.healthBar.load();
    const float hp = 70.f;

    if (app::gSet.box.load()) {
        // 1.43.0: the preview box follows the box rounding setting.
        const int rounding = app::gSet.boxRounding.load();
        if (app::gSet.boxFilled.load()) {
            const int alpha = esp::boxFillAlpha(app::gSet.boxFillAlpha.load());
            c.rect(left, boxTop, w, h, esp::boxRadius(w, h, rounding),
                draw::rgba(boxRgb.r, boxRgb.g, boxRgb.b, alpha));
        }
        const esp::BoxLines lines = esp::boxLines(app::gSet.boxStyle.load(), left, boxTop, w, h,
            app::gSet.cornerSize.load(), rounding);
        const float thick = esp::boxLineWidth(app::gSet.boxThickness.load(), false);
        // 1.44.0: the preview follows the box outline switch.
        if (app::gSet.boxOutline.load()) {
            for (int i = 0; i < lines.count; ++i) {
                const esp::Seg& s = lines.segs[i];
                c.line(s.x1, s.y1, s.x2, s.y2, draw::rgba(0, 0, 0, 120), thick + 2.2f);
            }
        }
        for (int i = 0; i < lines.count; ++i) {
            const esp::Seg& s = lines.segs[i];
            c.line(s.x1, s.y1, s.x2, s.y2, color, thick);
        }
    }
    if (barOn) {
        const esp::Rect bar = esp::healthBarRect(left, boxTop, w, h, side, thickness);
        c.rect(bar.x - 1.f, bar.y - 1.f, bar.w + 2.f, bar.h + 2.f, 1.5f, draw::rgba(0, 0, 0, 150));
        const esp::Rgb hpRgb = esp::healthColor(hp, app::gSet.healthColor.load());
        const draw::Color hpColor = draw::rgba(hpRgb.r, hpRgb.g, hpRgb.b, 240);
        if (side >= 2)
            c.rect(bar.x, bar.y, bar.w * (hp / 100.f), bar.h, 1.f, hpColor);
        else
            c.rect(bar.x, bar.y + bar.h * (1.f - hp / 100.f), bar.w, bar.h * (hp / 100.f),
                1.f, hpColor);
    }
    // 1.54.0: the preview follows the health text row and its style.
    const auto previewText = [&c](float x, float y, float px, const char* text,
                               draw::Color tint) {
        // 1.44.0: the preview follows the text outline switch.
        if (app::gSet.textOutline.load()) {
            const esp::TextOutline o = esp::textOutlineDirs();
            for (int i = 0; i < 4; ++i)
                c.text(x + o.dx[i], y + o.dy[i], px, text, draw::rgba(0, 0, 0, 190));
        }
        c.text(x, y, px, text, tint);
    };
    if (app::gSet.healthText.load()) {
        const std::string hpText = esp::healthLabel(hp, app::gSet.healthStyle.load());
        const float hpY = boxTop + esp::healthTextOffset(side, thickness, barOn,
            static_cast<int>(std::lround(textPx)));
        const esp::Rgb hpRgb = esp::healthColor(hp, app::gSet.healthColor.load());
        previewText(left, hpY, textPx, hpText.c_str(), draw::rgba(hpRgb.r, hpRgb.g, hpRgb.b, 240));
    }
    if (app::gSet.snaplines.load()) {
        const int origin = app::gSet.snaplineOrigin.load();
        const esp::Point from = esp::snaplineStart(origin, cx, boxTop + h * 0.5f, bottom + 21.f);
        const float fromY = origin == 2 ? boxTop - 11.f : from.y;
        c.line(from.x, fromY, cx, bottom, draw::rgba(snapRgb.r, snapRgb.g, snapRgb.b, 235),
            esp::snaplineWidth(app::gSet.snaplineWidth.load()));
    }
    if (app::gSet.distance.load()) {
        const int unit = app::gSet.distanceUnit.load();
        char text[32]{};
        std::snprintf(text, sizeof(text), "%.0f %s",
            esp::distanceValue(42.f, unit), esp::distanceUnitName(unit));
        const float y = esp::distanceTextY(boxTop, bottom, app::gSet.distanceSide.load(), side,
            thickness, barOn, static_cast<int>(std::lround(textPx)), app::gSet.healthText.load());
        previewText(left, y, textPx, text, draw::rgba(textRgb.r, textRgb.g, textRgb.b, 235));
    }
    if (app::gSet.headDot.load()) {
        const float r = esp::headDotRadius(app::gSet.headDotSize.load());
        c.circle(cx, headY, r + 1.4f, draw::rgba(0, 0, 0, 150));
        c.circle(cx, headY, r, draw::rgba(headRgb.r, headRgb.g, headRgb.b, 235));
    }
    // 1.48.0: the preview follows the head ring switch.
    if (app::gSet.headRing.load()) {
        const float r = esp::headRingRadius(app::gSet.headDotSize.load());
        c.circle(cx, headY, r + 1.2f, draw::rgba(0, 0, 0, 150), false);
        c.circle(cx, headY, r, draw::rgba(headRgb.r, headRgb.g, headRgb.b, 235), false);
    }
}

// 1.40.0: targets, box and distance options that do not fit on the visuals
// page. Advanced mode only.
// 1.41.0: the box card gains the enemy colour row and a live preview card
// sits under it.
void pageEsp(Canvas& c, float clock)
{
    static const char* units[] = { "m", "ft" };
    static const char* colors[] = { "team", "red", "green", "cyan", "white", "rgb" };
    Card targets = card(c, 178.f, 122.f, 374.f, 4.f, "targets", 0, "0 draws all", false, 28.f);
    float maxTargets = static_cast<float>(app::gSet.maxTargets.load());
    sliderRow(c, targets, 0.f, "max targets", maxTargets,
        static_cast<float>(app::limits::maxTargetsMin),
        static_cast<float>(app::limits::maxTargetsMax), "", 0);
    bool hideDead = app::gSet.hideDead.load();
    bool fadeDistance = app::gSet.fadeDistance.load();
    toggleRow(c, targets, 1.f, "hide dead", hideDead);
    toggleRow(c, targets, 2.f, "fade with distance", fadeDistance);
    Card unitCard = targets;
    unitCard.rowY = targets.rowY + 3.f * targets.rowH;
    c.text(targets.x + 13.f, unitCard.rowY + 8.f, 15.f, "distance unit", kText);
    int unit = app::gSet.distanceUnit.load();
    if (segment(c, unitCard, units, 2, unit, 236.f, targets.x + 13.f + 112.f))
        app::gSet.distanceUnit = unit;
    app::gSet.maxTargets = static_cast<int>(std::lround(maxTargets));
    app::gSet.hideDead = hideDead;
    app::gSet.fadeDistance = fadeDistance;

    Card box = card(c, 178.f, targets.y + targets.h + 8.f, 374.f, 4.f, "box and lines", 4,
        nullptr, false, 28.f);
    float corner = static_cast<float>(app::gSet.cornerSize.load());
    sliderRow(c, box, 0.f, "corner size", corner,
        static_cast<float>(app::limits::cornerSizeMin),
        static_cast<float>(app::limits::cornerSizeMax), " %", 0);
    float fill = static_cast<float>(app::gSet.boxFillAlpha.load());
    sliderRow(c, box, 1.f, "fill strength", fill,
        static_cast<float>(app::limits::boxFillAlphaMin),
        static_cast<float>(app::limits::boxFillAlphaMax), " %", 0);
    float snapWidth = static_cast<float>(app::gSet.snaplineWidth.load());
    sliderRow(c, box, 2.f, "snapline width", snapWidth,
        static_cast<float>(app::limits::snaplineWidthMin),
        static_cast<float>(app::limits::snaplineWidthMax), " px", 0);
    // 1.41.0: enemy colour: team, red, green, cyan, white or rgb cycle.
    Card colorCard = box;
    colorCard.rowY = box.rowY + 3.f * box.rowH;
    c.text(box.x + 13.f, colorCard.rowY + 8.f, 15.f, "enemy color", kText);
    int color = app::gSet.espColor.load();
    if (segment(c, colorCard, colors, 6, color, 236.f, box.x + 13.f + 112.f, 13.f))
        app::gSet.espColor = color;
    app::gSet.cornerSize = static_cast<int>(std::lround(corner));
    app::gSet.boxFillAlpha = static_cast<int>(std::lround(fill));
    app::gSet.snaplineWidth = static_cast<int>(std::lround(snapWidth));

    // 1.41.0: live preview card, so the box, fill, corners, health bar, head
    // dot, snapline and distance text can be tuned without hiding the game.
    const float previewY = box.y + box.h + 8.f;
    const float previewH = 128.f;
    c.rect(178.f, previewY, 374.f, previewH, 8.f, kCard, kBorder, 1.f);
    c.line(188.f, previewY + 1.5f, 178.f + 374.f - 10.f, previewY + 1.5f, kHighlight, 1.f);
    icon(c, 11, 178.f + 22.f, previewY + 13.f + 10.f, 14.f, kAccent);
    c.text(178.f + 36.f, previewY + 13.f + 2.f, 15.f, "preview", kText, true);
    c.text(178.f + 36.f + textWidth("preview", 15.f) + 10.f, previewY + 13.f + 3.f, 13.f, "live", kDim);
    c.line(178.f + 13.f, previewY + 13.f + 26.f - 0.5f, 178.f + 374.f - 13.f,
        previewY + 13.f + 26.f - 0.5f, kRowLine, 1.f);
    espPreview(c, previewY + 50.f, 178.f + 374.f * 0.5f, clock);
}

// 1.42.0: aim line, target marker, smoothing curve, trigger on entry, box
// size and offset, text size and the FOV ring options. Advanced mode only.
// 1.42.0: aim line, target marker, smoothing curve, trigger on entry, box
// size and offset, text size and the FOV ring options. Advanced mode only.
// 1.43.0: the overlay rows moved to the overlay page; the aim card gains aim
// jitter and the trigger card gains react delay and hold time.
void pageExtras(Canvas& c)
{
    static const char* lineFrom[] = { "bottom", "crosshair", "top" };
    static const char* smoothModes[] = { "linear", "exp", "smooth", "ease" };
    // 1.44.0: the aim card holds seven rows at 28 px and ends at 370; the
    // trigger card holds five rows plus a note and ends at 590, above the
    // status toast.
    // 1.48.0: the trigger card gains hold variance (six rows) and rows are
    // 27 px high; the cooldown hint moves into the title, so the aim card ends
    // at 363 and the trigger card at 585, above the status toast.
    Card aim = card(c, 178.f, 122.f, 374.f, 7.f, "aim", 1, nullptr, false, 27.f);
    bool aimLine = app::gSet.aimLine.load();
    bool targetMarker = app::gSet.targetMarker.load();
    toggleRow(c, aim, 0.f, "aim line", aimLine);
    Card lineCard = aim;
    lineCard.rowY = aim.rowY + 1.f * aim.rowH;
    c.text(aim.x + 13.f, lineCard.rowY + 8.f, 15.f, "line from", kText);
    int lineFromValue = app::gSet.aimLineFrom.load();
    if (segment(c, lineCard, lineFrom, 3, lineFromValue, 236.f,
            aim.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.aimLineFrom = lineFromValue;
    float lineWidth = static_cast<float>(app::gSet.aimLineWidth.load());
    sliderRow(c, aim, 2.f, "line width", lineWidth,
        static_cast<float>(app::limits::aimLineWidthMin),
        static_cast<float>(app::limits::aimLineWidthMax), " px", 0);
    toggleRow(c, aim, 3.f, "target marker", targetMarker);
    Card smoothCard = aim;
    smoothCard.rowY = aim.rowY + 4.f * aim.rowH;
    c.text(aim.x + 13.f, smoothCard.rowY + 8.f, 15.f, "smoothing", kText);
    int smoothMode = app::gSet.aimSmoothMode.load();
    if (segment(c, smoothCard, smoothModes, 4, smoothMode, 236.f,
            aim.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.aimSmoothMode = smoothMode;
    // 1.43.0: aim jitter, 0..10 px. 0 keeps the old aim.
    float jitter = static_cast<float>(app::gSet.aimJitter.load());
    sliderRow(c, aim, 5.f, "aim jitter", jitter,
        static_cast<float>(app::limits::aimJitterMin),
        static_cast<float>(app::limits::aimJitterMax), " px", 0);
    // 1.44.0: aim overshoot, 0..30 %. 0 keeps the old aim.
    float overshoot = static_cast<float>(app::gSet.aimOvershoot.load());
    sliderRow(c, aim, 6.f, "aim overshoot", overshoot,
        static_cast<float>(app::limits::aimOvershootMin),
        static_cast<float>(app::limits::aimOvershootMax), " %", 0);
    app::gSet.aimLine = aimLine;
    app::gSet.targetMarker = targetMarker;
    app::gSet.aimLineWidth = static_cast<int>(std::lround(lineWidth));
    app::gSet.aimJitter = static_cast<int>(std::lround(jitter));
    app::gSet.aimOvershoot = static_cast<int>(std::lround(overshoot));

    Card trigger = card(c, 178.f, aim.y + aim.h + 8.f, 374.f, 6.f, "trigger", 6,
        "cooldown spaces shots", false, 27.f);
    bool triggerEntry = app::gSet.triggerEntry.load();
    toggleRow(c, trigger, 0.f, "trigger on entry", triggerEntry);
    // 1.43.0: react delay waits after a target enters the box; hold time
    // keeps the mouse button down for one shot.
    float react = static_cast<float>(app::gSet.triggerReactMs.load());
    sliderRow(c, trigger, 1.f, "react delay", react,
        static_cast<float>(app::limits::triggerReactMin),
        static_cast<float>(app::limits::triggerReactMax), " ms", 0);
    float hold = static_cast<float>(app::gSet.triggerHoldMs.load());
    sliderRow(c, trigger, 2.f, "hold time", hold,
        static_cast<float>(app::limits::triggerHoldMin),
        static_cast<float>(app::limits::triggerHoldMax), " ms", 0);
    // 1.48.0: random extra hold time per shot.
    float holdVar = static_cast<float>(app::gSet.triggerHoldVar.load());
    sliderRow(c, trigger, 3.f, "hold variance", holdVar,
        static_cast<float>(app::limits::triggerHoldVarMin),
        static_cast<float>(app::limits::triggerHoldVarMax), " ms", 0);
    // 1.44.0: shot cooldown spaces two shots; hit chance may skip a shot.
    float cooldown = static_cast<float>(app::gSet.triggerCooldownMs.load());
    sliderRow(c, trigger, 4.f, "shot cooldown", cooldown,
        static_cast<float>(app::limits::triggerCooldownMin),
        static_cast<float>(app::limits::triggerCooldownMax), " ms", 0);
    float chance = static_cast<float>(app::gSet.triggerChance.load());
    sliderRow(c, trigger, 5.f, "hit chance", chance,
        static_cast<float>(app::limits::triggerChanceMin),
        static_cast<float>(app::limits::triggerChanceMax), " %", 0);
    app::gSet.triggerEntry = triggerEntry;
    app::gSet.triggerReactMs = static_cast<int>(std::lround(react));
    app::gSet.triggerHoldMs = static_cast<int>(std::lround(hold));
    app::gSet.triggerHoldVar = static_cast<int>(std::lround(holdVar));
    app::gSet.triggerCooldownMs = static_cast<int>(std::lround(cooldown));
    app::gSet.triggerChance = static_cast<int>(std::lround(chance));
}

// 1.43.0: box size, offset and rounding, health colour, text size and scale,
// and the FOV ring options. Advanced mode only.
void pageOverlay(Canvas& c)
{
    static const char* healthColors[] = { "auto", "green", "red", "white" };
    // 1.44.0: the box card holds seven rows at 28 px and ends at 370; the
    // text and fov card holds five rows plus a note and ends at 590, above
    // the status toast.
    // 1.47.0: the box card gains low hp mark (eight rows at 27 px) and the
    // text and fov card uses 27 px rows with the scale hint in the title.
    Card box = card(c, 178.f, 122.f, 374.f, 8.f, "box and health", 13, nullptr, false, 27.f);
    float boxHeight = static_cast<float>(app::gSet.boxHeight.load());
    sliderRow(c, box, 0.f, "box height", boxHeight,
        static_cast<float>(app::limits::boxHeightMin),
        static_cast<float>(app::limits::boxHeightMax), " %", 0);
    float boxWidth = static_cast<float>(app::gSet.boxWidth.load());
    sliderRow(c, box, 1.f, "box width", boxWidth,
        static_cast<float>(app::limits::boxWidthMin),
        static_cast<float>(app::limits::boxWidthMax), " %", 0);
    float boxOffset = static_cast<float>(app::gSet.boxOffsetY.load());
    sliderRow(c, box, 2.f, "box offset", boxOffset,
        static_cast<float>(app::limits::boxOffsetMin),
        static_cast<float>(app::limits::boxOffsetMax), " px", 0);
    // 1.43.0: box rounding, 0..12 px. 0 keeps square corners.
    float rounding = static_cast<float>(app::gSet.boxRounding.load());
    sliderRow(c, box, 3.f, "box rounding", rounding,
        static_cast<float>(app::limits::boxRoundingMin),
        static_cast<float>(app::limits::boxRoundingMax), " px", 0);
    // 1.44.0: the dark outline under the box lines can be turned off.
    bool boxOutline = app::gSet.boxOutline.load();
    toggleRow(c, box, 4.f, "box outline", boxOutline);
    Card colorCard = box;
    colorCard.rowY = box.rowY + 5.f * box.rowH;
    c.text(box.x + 13.f, colorCard.rowY + 8.f, 15.f, "health color", kText);
    int healthColor = app::gSet.healthColor.load();
    if (segment(c, colorCard, healthColors, 4, healthColor, 236.f,
            box.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.healthColor = healthColor;
    // 1.44.0: bar thickness moved here from the tuning page, next to the
    // health colour.
    float barThickness = static_cast<float>(app::gSet.healthThickness.load());
    sliderRow(c, box, 6.f, "bar thickness", barThickness,
        static_cast<float>(app::limits::healthThicknessMin),
        static_cast<float>(app::limits::healthThicknessMax), " px", 0);
    // 1.47.0: low hp mark turns the health bar red and blinks it.
    float lowHp = static_cast<float>(app::gSet.lowHp.load());
    sliderRow(c, box, 7.f, "low hp mark", lowHp,
        static_cast<float>(app::limits::lowHpMin),
        static_cast<float>(app::limits::lowHpMax), " %", 0);
    app::gSet.boxHeight = static_cast<int>(std::lround(boxHeight));
    app::gSet.boxWidth = static_cast<int>(std::lround(boxWidth));
    app::gSet.boxOffsetY = static_cast<int>(std::lround(boxOffset));
    app::gSet.boxRounding = static_cast<int>(std::lround(rounding));
    app::gSet.boxOutline = boxOutline;
    app::gSet.healthThickness = static_cast<int>(std::lround(barThickness));
    app::gSet.lowHp = static_cast<int>(std::lround(lowHp));

    Card text = card(c, 178.f, box.y + box.h + 8.f, 374.f, 5.f, "text and fov", 4,
        "scale shrinks text", false, 27.f);
    float textSize = static_cast<float>(app::gSet.textSize.load());
    sliderRow(c, text, 0.f, "text size", textSize,
        static_cast<float>(app::limits::textSizeMin),
        static_cast<float>(app::limits::textSizeMax), " px", 0);
    // 1.43.0: text scale shrinks the text with distance.
    bool textScale = app::gSet.textScale.load();
    toggleRow(c, text, 1.f, "text scale", textScale);
    // 1.44.0: four dark copies around the distance and health text.
    bool textOutline = app::gSet.textOutline.load();
    toggleRow(c, text, 2.f, "text outline", textOutline);
    float fovThickness = static_cast<float>(app::gSet.fovThickness.load());
    sliderRow(c, text, 3.f, "fov thickness", fovThickness,
        static_cast<float>(app::limits::fovThicknessMin),
        static_cast<float>(app::limits::fovThicknessMax), " px", 0);
    bool fovFill = app::gSet.fovFill.load();
    toggleRow(c, text, 4.f, "fov fill", fovFill);
    app::gSet.textSize = static_cast<int>(std::lround(textSize));
    app::gSet.textScale = textScale;
    app::gSet.textOutline = textOutline;
    app::gSet.fovThickness = static_cast<int>(std::lround(fovThickness));
    app::gSet.fovFill = fovFill;
}

// 1.45.0: aim axis, aim flick, trigger still, fov color and radar opacity.
// 1.46.0: the card splits in two: aim (axis, flick, switch pause) and
// trigger and look (still, grounded, fov color, fov opacity, radar opacity).
// Advanced mode only.
void pageMore(Canvas& c)
{
    static const char* axes[] = { "both", "horizontal", "vertical" };
    static const char* fovColors[] = { "gold", "enemy", "white", "cyan" };
    // 1.47.0: the aim card gains lock strictness, aim tremor and closest bone
    // (six rows); the trigger and look card gains recoil pull (six rows plus
    // the note). Both cards end above the status toast.
    // 1.48.0: the aim card gains aim hold (seven rows) and rows are 27 px
    // high, so the aim card ends at 363 and the trigger and look card at 585,
    // above the status toast.
    Card aim = card(c, 178.f, 122.f, 374.f, 7.f, "aim", 1, "axis, flick, lock, tremor, hold", false, 27.f);
    Card axisCard = aim;
    c.text(aim.x + 13.f, axisCard.rowY + 8.f, 15.f, "aim axis", kText);
    int axis = app::gSet.aimAxis.load();
    if (segment(c, axisCard, axes, 3, axis, 236.f, aim.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.aimAxis = axis;
    float flick = static_cast<float>(app::gSet.aimFlick.load());
    sliderRow(c, aim, 1.f, "aim flick", flick,
        static_cast<float>(app::limits::aimFlickMin),
        static_cast<float>(app::limits::aimFlickMax), " %", 0);
    // 1.46.0: a short pause after the locked target changes.
    float switchMs = static_cast<float>(app::gSet.aimSwitchMs.load());
    sliderRow(c, aim, 2.f, "switch pause", switchMs,
        static_cast<float>(app::limits::aimSwitchMin),
        static_cast<float>(app::limits::aimSwitchMax), " ms", 0);
    // 1.47.0: lock strictness, aim tremor and closest bone.
    float lockPct = static_cast<float>(app::gSet.aimLockPct.load());
    sliderRow(c, aim, 3.f, "lock strictness", lockPct,
        static_cast<float>(app::limits::aimLockMin),
        static_cast<float>(app::limits::aimLockMax), " %", 0);
    float tremor = static_cast<float>(app::gSet.aimTremor.load());
    sliderRow(c, aim, 4.f, "aim tremor", tremor,
        static_cast<float>(app::limits::aimTremorMin),
        static_cast<float>(app::limits::aimTremorMax), " px", 0);
    bool closest = app::gSet.aimClosest.load();
    toggleRow(c, aim, 5.f, "closest bone", closest);
    // 1.48.0: keep aiming for a moment after the aim key goes up.
    float holdMs = static_cast<float>(app::gSet.aimHoldMs.load());
    sliderRow(c, aim, 6.f, "aim hold", holdMs,
        static_cast<float>(app::limits::aimHoldMin),
        static_cast<float>(app::limits::aimHoldMax), " ms", 0);
    app::gSet.aimFlick = static_cast<int>(std::lround(flick));
    app::gSet.aimSwitchMs = static_cast<int>(std::lround(switchMs));
    app::gSet.aimLockPct = static_cast<int>(std::lround(lockPct));
    app::gSet.aimTremor = static_cast<int>(std::lround(tremor));
    app::gSet.aimClosest = closest;
    app::gSet.aimHoldMs = static_cast<int>(std::lround(holdMs));

    // 1.66.0: the trigger and look card gains recoil return and uses 24 px
    // rows (seven rows), so it still ends above the status toast.
    Card look = card(c, 178.f, aim.y + aim.h + 8.f, 374.f, 7.f, "trigger and look", 0,
        "still, grounded, fov, radar", false, 24.f);
    bool still = app::gSet.triggerStill.load();
    toggleRow(c, look, 0.f, "trigger still", still);
    // 1.46.0: fire only while the local player is on the ground.
    bool ground = app::gSet.triggerGround.load();
    toggleRow(c, look, 1.f, "trigger grounded", ground);
    Card fovCard = look;
    fovCard.rowY = look.rowY + 2.f * look.rowH;
    c.text(look.x + 13.f, fovCard.rowY + 8.f, 15.f, "fov color", kText);
    int fovColor = app::gSet.fovColor.load();
    if (segment(c, fovCard, fovColors, 4, fovColor, 236.f, look.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.fovColor = fovColor;
    // 1.46.0: one opacity slider fades the FOV ring, fill, ticks and dot.
    float fovOpacity = static_cast<float>(app::gSet.fovOpacity.load());
    sliderRow(c, look, 3.f, "fov opacity", fovOpacity,
        static_cast<float>(app::limits::fovOpacityMin),
        static_cast<float>(app::limits::fovOpacityMax), " %", 0);
    float radarOpacity = static_cast<float>(app::gSet.radarOpacity.load());
    sliderRow(c, look, 4.f, "radar opacity", radarOpacity,
        static_cast<float>(app::limits::radarOpacityMin),
        static_cast<float>(app::limits::radarOpacityMax), " %", 0);
    // 1.47.0: recoil pull moves the mouse down while the left button is held.
    float recoil = static_cast<float>(app::gSet.recoilPull.load());
    sliderRow(c, look, 5.f, "recoil pull", recoil,
        static_cast<float>(app::limits::recoilPullMin),
        static_cast<float>(app::limits::recoilPullMax), " %", 0);
    // 1.66.0: recoil return moves the mouse back up after the left button goes up.
    float recoilBack = static_cast<float>(app::gSet.recoilReturn.load());
    sliderRow(c, look, 6.f, "recoil return", recoilBack,
        static_cast<float>(app::limits::recoilReturnMin),
        static_cast<float>(app::limits::recoilReturnMax), " %", 0);
    app::gSet.triggerStill = still;
    app::gSet.triggerGround = ground;
    app::gSet.fovOpacity = static_cast<int>(std::lround(fovOpacity));
    app::gSet.radarOpacity = static_cast<int>(std::lround(radarOpacity));
    app::gSet.recoilPull = static_cast<int>(std::lround(recoil));
    app::gSet.recoilReturn = static_cast<int>(std::lround(recoilBack));
}

// 1.48.0: the hud page. The status pill over the game can move to any corner,
// show the target line, the local speed, the keys and a near alert, and scale
// up or down. A live preview sits under the card.
void hudPreview(Canvas& c, float x, float y, float w, float h)
{
    c.rect(x, y, w, h, 6.f, draw::rgba(8, 10, 15, 255), kBorder, 1.f);
    if (!app::gSet.hud.load()) {
        c.centered(x, y + h * 0.5f - 8.f, w, 16.f, 13.f, "hud off", kDim);
        return;
    }
    const float scale = wraith::hudScaleFactor(app::gSet.hudScale.load());
    // 1.58.0: the preview holds up to seven lines (the fov line joins), so
    // the mock text is a little smaller and the line step is tighter.
    const float textSize = 9.f * scale;
    const float line = textSize + 1.f;
    const float padX = 16.f * scale;
    const float padR = 8.f * scale;
    const float padY = 6.f * scale;
    const bool near = wraith::nearAlertActive(true, 6.f, app::gSet.nearAlert.load());
    const char* lines[7]{};
    draw::Color colors[7]{};
    int count = 0;
    lines[count] = "wraith players 4/6 camera matrix 60 fps";
    colors[count++] = kLive;
    if (app::gSet.hudTarget.load()) {
        lines[count] = "closest 12 m hp 87%";
        colors[count++] = kText;
    }
    if (app::gSet.hudEnemies.load()) {
        lines[count] = "enemies 4";
        colors[count++] = kText;
    }
    if (app::gSet.hudSpeed.load()) {
        lines[count] = "speed 4.2 m/s";
        colors[count++] = draw::rgba(160, 210, 255);
    }
    if (app::gSet.hudFov.load()) {
        lines[count] = "fov 60";
        colors[count++] = kMuted;
    }
    if (near) {
        lines[count] = "near 6 m";
        colors[count++] = kDanger;
    }
    if (app::gSet.hudKeys.load()) {
        lines[count] = "aim MOUSE2  trigger MOUSE5";
        colors[count++] = kMuted;
    }
    float width = 0.f;
    for (int i = 0; i < count; ++i) {
        const float tw = textWidth(lines[i], textSize);
        if (tw > width) width = tw;
    }
    const float pillW = width + padX + padR;
    const float pillH = line * static_cast<float>(count) + padY * 2.f;
    const wraith::HudPoint at = wraith::hudOrigin(app::gSet.hudCorner.load(), w, h, pillW, pillH,
        8.f, static_cast<float>(app::gSet.hudOffsetX.load()),
        static_cast<float>(app::gSet.hudOffsetY.load()));
    const float px = x + at.x;
    const float py = y + at.y;
    c.rect(px, py, pillW, pillH, 6.f * scale, draw::rgba(11, 14, 20, 235),
        near ? draw::rgba(255, 100, 95, 140) : kBorder, 1.f);
    c.rect(px + 1.f, py + 5.f * scale, 2.f, pillH - 10.f * scale, 1.f, near ? kDanger : kLive);
    c.circle(px + 9.f * scale, py + 5.f * scale + line * 0.5f, 2.f * scale, near ? kDanger : kLive);
    for (int i = 0; i < count; ++i)
        c.text(px + padX, py + 4.f * scale + line * static_cast<float>(i), textSize, lines[i],
            colors[i]);
}

void pageHud(Canvas& c)
{
    static const char* corners[] = { "top", "bottom" };
    static const char* sides[] = { "left", "right" };
    // 1.48.0: eight rows at 28 px, so the card ends at 398 and the preview
    // card at 586, above the status toast.
    // 1.50.0: the hud enemies row joins as row 6; rows are 27 px and the
    // preview is 170 px tall, so the card ends at 417 and the preview at 595.
    // 1.55.0: the compass row joins as row 9; rows are 24 px and the preview
    // stays 170 px tall, so the card ends at 414 and the preview at 592.
    Card hud = card(c, 178.f, 122.f, 374.f, 10.f, "hud", 15, "status line over the game", false, 24.f);
    bool on = app::gSet.hud.load();
    toggleRow(c, hud, 0.f, "hud", on);
    app::gSet.hud = on;
    Card cornerCard = hud;
    cornerCard.rowY = hud.rowY + 1.f * hud.rowH;
    c.text(hud.x + 13.f, cornerCard.rowY + 8.f, 15.f, "hud corner", kText);
    int corner = app::gSet.hudCorner.load() >= 2 ? 1 : 0;
    if (segment(c, cornerCard, corners, 2, corner, 236.f, hud.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.hudCorner = (app::gSet.hudCorner.load() % 2) + corner * 2;
    Card sideCard = hud;
    sideCard.rowY = hud.rowY + 2.f * hud.rowH;
    c.text(hud.x + 13.f, sideCard.rowY + 8.f, 15.f, "hud side", kText);
    int side = app::gSet.hudCorner.load() % 2;
    if (segment(c, sideCard, sides, 2, side, 236.f, hud.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.hudCorner = (app::gSet.hudCorner.load() / 2) * 2 + side;
    bool target = app::gSet.hudTarget.load();
    toggleRow(c, hud, 3.f, "hud target", target);
    app::gSet.hudTarget = target;
    bool speed = app::gSet.hudSpeed.load();
    toggleRow(c, hud, 4.f, "hud speed", speed);
    app::gSet.hudSpeed = speed;
    bool keys = app::gSet.hudKeys.load();
    toggleRow(c, hud, 5.f, "hud keys", keys);
    app::gSet.hudKeys = keys;
    // 1.50.0: enemy count line in the HUD.
    bool enemies = app::gSet.hudEnemies.load();
    toggleRow(c, hud, 6.f, "hud enemies", enemies);
    app::gSet.hudEnemies = enemies;
    float nearAlert = static_cast<float>(app::gSet.nearAlert.load());
    sliderRow(c, hud, 7.f, "near alert", nearAlert,
        static_cast<float>(app::limits::nearAlertMin),
        static_cast<float>(app::limits::nearAlertMax), " m", 0);
    app::gSet.nearAlert = static_cast<int>(std::lround(nearAlert));
    float scale = static_cast<float>(app::gSet.hudScale.load());
    sliderRow(c, hud, 8.f, "hud scale", scale,
        static_cast<float>(app::limits::hudScaleMin),
        static_cast<float>(app::limits::hudScaleMax), " %", 0);
    app::gSet.hudScale = static_cast<int>(std::lround(scale));
    // 1.55.0: compass bar at the top centre.
    bool compass = app::gSet.compass.load();
    toggleRow(c, hud, 9.f, "compass", compass);
    app::gSet.compass = compass;

    const float previewY = hud.y + hud.h + 8.f;
    const float previewH = 170.f;
    c.rect(178.f, previewY, 374.f, previewH, 8.f, kCard, kBorder, 1.f);
    c.line(188.f, previewY + 1.5f, 178.f + 374.f - 10.f, previewY + 1.5f, kHighlight, 1.f);
    icon(c, 15, 178.f + 22.f, previewY + 13.f + 10.f, 14.f, kAccent);
    c.text(178.f + 36.f, previewY + 13.f + 2.f, 15.f, "preview", kText, true);
    c.text(178.f + 36.f + textWidth("preview", 15.f) + 10.f, previewY + 13.f + 3.f, 13.f,
        "moves with the corner", kDim);
    c.line(178.f + 13.f, previewY + 13.f + 26.f - 0.5f, 178.f + 374.f - 13.f,
        previewY + 13.f + 26.f - 0.5f, kRowLine, 1.f);
    hudPreview(c, 191.f, previewY + 52.f, 348.f, 114.f);
}

// 1.49.0: the misc page. Trigger burst, magnet and circle, plus the aim
// marks and the team ESP switch. Advanced mode only.
void pageMisc(Canvas& c)
{
    // 1.56.0: rows are 26 px and the aim marks card gains the target hud row,
    // so the three cards end at 278, 468 and 580.
    Card trigger = card(c, 178.f, 122.f, 374.f, 4.f, "trigger", 6, "burst, magnet, circle",
        false, 26.f);
    float burst = static_cast<float>(app::gSet.triggerBurst.load());
    sliderRow(c, trigger, 0.f, "burst shots", burst,
        static_cast<float>(app::limits::triggerBurstMin),
        static_cast<float>(app::limits::triggerBurstMax), "", 0);
    app::gSet.triggerBurst = static_cast<int>(std::lround(burst));
    float burstPause = static_cast<float>(app::gSet.triggerBurstPause.load());
    sliderRow(c, trigger, 1.f, "burst pause", burstPause,
        static_cast<float>(app::limits::triggerBurstPauseMin),
        static_cast<float>(app::limits::triggerBurstPauseMax), " ms", 0);
    app::gSet.triggerBurstPause = static_cast<int>(std::lround(burstPause));
    float magnet = static_cast<float>(app::gSet.triggerMagnet.load());
    sliderRow(c, trigger, 2.f, "magnet", magnet,
        static_cast<float>(app::limits::triggerMagnetMin),
        static_cast<float>(app::limits::triggerMagnetMax), " %", 0);
    app::gSet.triggerMagnet = static_cast<int>(std::lround(magnet));
    bool circle = app::gSet.triggerCircle.load();
    toggleRow(c, trigger, 3.f, "trigger circle", circle);
    app::gSet.triggerCircle = circle;

    // 1.50.0: aim 360 joins the aim marks card and the team colour joins the
    // team card, so the last card ends at 574, above the status toast.
    Card marks = card(c, 178.f, trigger.y + trigger.h + 8.f, 374.f, 5.f, "aim marks", 1,
        "offset, dot, bone, 360, hud", false, 26.f);
    float offsetX = static_cast<float>(app::gSet.aimOffsetX.load());
    sliderRow(c, marks, 0.f, "aim offset x", offsetX,
        static_cast<float>(app::limits::aimOffsetXMin),
        static_cast<float>(app::limits::aimOffsetXMax), " px", 0);
    app::gSet.aimOffsetX = static_cast<int>(std::lround(offsetX));
    bool predDot = app::gSet.predictionDot.load();
    toggleRow(c, marks, 1.f, "prediction dot", predDot);
    app::gSet.predictionDot = predDot;
    bool randomBone = app::gSet.aimRandomBone.load();
    toggleRow(c, marks, 2.f, "random bone", randomBone);
    app::gSet.aimRandomBone = randomBone;
    // 1.50.0: aim 360 ignores the FOV circle.
    bool aim360 = app::gSet.aim360.load();
    toggleRow(c, marks, 3.f, "aim 360", aim360);
    app::gSet.aim360 = aim360;
    // 1.56.0: target pill near the crosshair.
    bool targetHud = app::gSet.targetHud.load();
    toggleRow(c, marks, 4.f, "target hud", targetHud);
    app::gSet.targetHud = targetHud;

    static const char* teamColors[] = { "blue", "green", "cyan", "yellow" };
    Card team = card(c, 178.f, marks.y + marks.h + 8.f, 374.f, 2.f, "team", 0,
        "teammates in blue", false, 26.f);
    bool teamEsp = app::gSet.teamEsp.load();
    toggleRow(c, team, 0.f, "team esp", teamEsp);
    app::gSet.teamEsp = teamEsp;
    Card teamColorCard = team;
    teamColorCard.rowY = team.rowY + 1.f * team.rowH;
    c.text(team.x + 13.f, teamColorCard.rowY + 8.f, 15.f, "team color", kText);
    int teamColor = app::gSet.teamColor.load();
    if (segment(c, teamColorCard, teamColors, 4, teamColor, 236.f,
            team.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.teamColor = teamColor;
}

// 1.52.0: pairs of menu actions bound to the same key. The hotkeys page lists
// them in the key check card, so a clash shows in the menu without running
// the settings check.
struct SharedKey {
    std::string label;
    int vk = 0;
};

std::vector<SharedKey> sharedKeys()
{
    struct NamedKey {
        const char* label;
        int key;
    };
    const NamedKey keys[] = {
        { "menu key", app::gSet.menuKey.load() },
        { "aim key", app::gSet.aimKey.load() },
        { "trigger key", app::gSet.triggerKey.load() },
        { "overlay key", app::gSet.overlayKey.load() },
        { "panic key", app::gSet.panicKey.load() },
        { "block key", app::gSet.blockKey.load() },
        { "esp key", app::gSet.espKey.load() },
        { "aimbot key", app::gSet.aimbotKey.load() },
        { "triggerbot key", app::gSet.triggerbotKey.load() },
        { "radar key", app::gSet.radarKey.load() },
        { "crosshair key", app::gSet.crosshairKey.load() },
        { "profile key", app::gSet.profileKey.load() },
        { "precision key", app::gSet.precisionKey.load() },
        { "aim key 2", app::gSet.aimKey2.load() },
        { "trigger key 2", app::gSet.triggerKey2.load() },
        { "reset key", app::gSet.resetKey.load() },
    };
    std::vector<SharedKey> out;
    const int count = static_cast<int>(sizeof(keys) / sizeof(keys[0]));
    for (int i = 0; i < count; ++i) {
        if (keys[i].key <= 0) continue;
        for (int j = i + 1; j < count; ++j) {
            if (keys[j].key != keys[i].key) continue;
            out.push_back(SharedKey{ std::string(keys[i].label) + " + " + keys[j].label,
                keys[i].key });
        }
    }
    return out;
}

// 1.50.0: feature toggle keys. A press flips the matching switch.
void pageHotkeys(Canvas& c, Host& host, State& state)
{
    // 1.51.0: the feature keys card uses the key cap icon, and a second card
    // picks toggle or hold for the five feature keys.
    Card keys = card(c, 178.f, 122.f, 374.f, 5.f, "feature keys", 17,
        "press to flip the switch", true, 28.f);
    bool pressed = false;
    keyChip(c, keys, 0.f, "esp key", keys::label(app::gSet.espKey.load()),
        host.captureSlot() == 6, pressed, 28.f);
    if (pressed) { host.startKeyCapture(6); state.status = "press a key for the esp switch"; }
    keyChip(c, keys, 1.f, "aimbot key", keys::label(app::gSet.aimbotKey.load()),
        host.captureSlot() == 7, pressed, 28.f);
    if (pressed) { host.startKeyCapture(7); state.status = "press a key for the aimbot switch"; }
    keyChip(c, keys, 2.f, "triggerbot key", keys::label(app::gSet.triggerbotKey.load()),
        host.captureSlot() == 8, pressed, 28.f);
    if (pressed) {
        host.startKeyCapture(8);
        state.status = "press a key for the triggerbot switch";
    }
    keyChip(c, keys, 3.f, "radar key", keys::label(app::gSet.radarKey.load()),
        host.captureSlot() == 9, pressed, 28.f);
    if (pressed) { host.startKeyCapture(9); state.status = "press a key for the radar switch"; }
    keyChip(c, keys, 4.f, "crosshair key", keys::label(app::gSet.crosshairKey.load()),
        host.captureSlot() == 10, pressed, 28.f);
    if (pressed) {
        host.startKeyCapture(10);
        state.status = "press a key for the crosshair switch";
    }
    // 1.52.0: delete clears a bind to none, so the "0 means no key" note is
    // reachable from the menu; escape still cancels the wait.
    cardNote(c, keys, "press a key; delete clears; 0 means no key");

    Card mode = card(c, 178.f, keys.y + keys.h + 8.f, 374.f, 1.f, "key mode", 7,
        nullptr, true, 34.f);
    bool hold = app::gSet.featureKeysHold.load();
    toggleRow(c, mode, 0.f, "hold feature keys", hold);
    app::gSet.featureKeysHold = hold;
    cardNote(c, mode, "hold keeps a switch on while the key is down");

    // 1.52.0: key check card. A key used by two actions is listed here, so a
    // clash is visible in the menu and not only in --settings-check.
    const std::vector<SharedKey> shared = sharedKeys();
    const int shownShared = static_cast<int>(shared.size() > 2 ? 2 : shared.size());
    Card check = card(c, 178.f, mode.y + mode.h + 8.f, 374.f,
        static_cast<float>(shownShared > 0 ? shownShared : 1), "key check", 17,
        nullptr, true, 27.f);
    if (shared.empty()) {
        valueRow(c, check, 0.f, "shared keys", "none", kLive, 27.f);
        cardNote(c, check, "every key is used once");
    } else {
        for (int i = 0; i < shownShared; ++i) {
            const SharedKey& pair = shared[static_cast<size_t>(i)];
            valueRow(c, check, static_cast<float>(i), pair.label.c_str(),
                keys::label(pair.vk), kWarning, 27.f);
        }
        if (shared.size() > 2) {
            char note[48]{};
            std::snprintf(note, sizeof(note), "and %zu more pairs", shared.size() - 2);
            cardNote(c, check, note);
        } else {
            cardNote(c, check, "two switches on one key");
        }
    }
}

// 1.52.0: layout page. Watermark line, radar spot, arrow ring radius, menu
// scale and overlay frame limit. Advanced mode only.
void pageLayout(Canvas& c)
{
    static const char* spots[] = { "top", "bottom" };
    static const char* fpsItems[] = { "30 fps", "60 fps" };
    Card mark = card(c, 178.f, 122.f, 374.f, 4.f, "watermark", 15,
        "name and version on screen", false, 27.f);
    bool on = app::gSet.watermark.load();
    toggleRow(c, mark, 0.f, "watermark", on);
    app::gSet.watermark = on;
    bool showFps = app::gSet.watermarkFps.load();
    toggleRow(c, mark, 1.f, "watermark fps", showFps);
    app::gSet.watermarkFps = showFps;
    bool showClock = app::gSet.watermarkClock.load();
    toggleRow(c, mark, 2.f, "watermark clock", showClock);
    app::gSet.watermarkClock = showClock;
    Card spotCard = mark;
    spotCard.rowY = mark.rowY + 3.f * mark.rowH;
    c.text(mark.x + 13.f, spotCard.rowY + 8.f, 15.f, "watermark spot", kText);
    int spot = app::gSet.watermarkSpot.load();
    if (segment(c, spotCard, spots, 2, spot, 236.f, mark.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.watermarkSpot = spot;

    // 1.53.0: the radar spot card gains radar heading, so the dots show the
    // way each enemy moves. The screen card moves down 27 px and still ends
    // above the status toast.
    Card radar = card(c, 178.f, mark.y + mark.h + 8.f, 374.f, 4.f, "radar spot", 2,
        "offset, cross, heading", false, 27.f);
    float offsetX = static_cast<float>(app::gSet.radarOffsetX.load());
    sliderRow(c, radar, 0.f, "radar offset x", offsetX,
        static_cast<float>(app::limits::radarOffsetXMin),
        static_cast<float>(app::limits::radarOffsetXMax), " px", 0);
    app::gSet.radarOffsetX = static_cast<int>(std::lround(offsetX));
    float offsetY = static_cast<float>(app::gSet.radarOffsetY.load());
    sliderRow(c, radar, 1.f, "radar offset y", offsetY,
        static_cast<float>(app::limits::radarOffsetYMin),
        static_cast<float>(app::limits::radarOffsetYMax), " px", 0);
    app::gSet.radarOffsetY = static_cast<int>(std::lround(offsetY));
    bool cross = app::gSet.radarCross.load();
    toggleRow(c, radar, 2.f, "radar crosshair", cross);
    app::gSet.radarCross = cross;
    bool heading = app::gSet.radarHeading.load();
    toggleRow(c, radar, 3.f, "radar heading", heading);
    app::gSet.radarHeading = heading;

    Card screen = card(c, 178.f, radar.y + radar.h + 8.f, 374.f, 3.f, "screen", 4,
        "0 px keeps the edge", false, 27.f);
    float arrow = static_cast<float>(app::gSet.arrowRadius.load());
    sliderRow(c, screen, 0.f, "arrow radius", arrow,
        static_cast<float>(app::limits::arrowRadiusMin),
        static_cast<float>(app::limits::arrowRadiusMax), " px", 0);
    app::gSet.arrowRadius = static_cast<int>(std::lround(arrow));
    float scale = static_cast<float>(app::gSet.menuScale.load());
    sliderRow(c, screen, 1.f, "menu scale", scale,
        static_cast<float>(app::limits::menuScaleMin),
        static_cast<float>(app::limits::menuScaleMax), " %", 0);
    app::gSet.menuScale = static_cast<int>(std::lround(scale));
    Card fpsCard = screen;
    fpsCard.rowY = screen.rowY + 2.f * screen.rowH;
    c.text(screen.x + 13.f, fpsCard.rowY + 8.f, 15.f, "overlay fps", kText);
    int fpsIndex = app::gSet.overlayFps.load() <= 45 ? 0 : 1;
    if (segment(c, fpsCard, fpsItems, 2, fpsIndex, 236.f, screen.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.overlayFps = fpsIndex == 0 ? 30 : 60;
}

// 1.43.0: every row the search page can find, in page order. The menu test
// builds each page and checks every row label is listed here.
struct SearchRow {
    const char* name;
    int page;
};

const SearchRow kSearchRows[] = {
    { "esp master", 0 }, { "boxes", 0 }, { "box style", 0 }, { "box thickness", 0 },
    { "box fill", 0 }, { "health bars", 0 }, { "health text", 0 }, { "distance", 0 },
    { "snaplines", 0 }, { "team filter", 0 }, { "offscreen arrows", 0 },
    { "max distance", 0 }, { "head dot", 0 }, { "head size", 0 }, { "head ring", 0 },
    { "preset", 1 }, { "aimbot", 1 }, { "method", 1 }, { "fov", 1 }, { "smooth x", 1 },
    { "smooth y", 1 }, { "activation", 1 }, { "priority", 1 }, { "aim curve", 1 },
    { "triggerbot", 1 }, { "trigger mode", 1 }, { "pixel radius", 1 }, { "delay", 1 },
    { "jitter", 1 },
    { "radar", 2 }, { "view cone", 2 }, { "size", 2 }, { "range", 2 }, { "fov circle", 2 },
    { "fov only aim", 2 }, { "radar north up", 2 }, { "radar mates", 2 },
    { "radar square", 2 }, { "dot size", 2 }, { "corner", 2 }, { "radar background", 2 },
    { "radar trail", 2 },
    { "rescan", 3 }, { "restore all", 3 }, { "patch table", 3 },
    { "menu key", 4 }, { "aim key", 4 }, { "trigger key", 4 }, { "overlay key", 4 },
    { "panic key", 4 }, { "block key", 4 }, { "dark theme", 4 }, { "accent", 4 }, { "save settings", 4 },
    { "save highlight clip", 4 }, { "export config", 4 }, { "import config", 4 },
    { "copy config", 4 }, { "paste config", 4 }, { "reload config", 4 },
    { "pid", 5 }, { "module", 5 }, { "base", 5 }, { "static block", 5 },
    { "local player", 5 }, { "players", 5 }, { "camera", 5 }, { "aim target", 5 },
    { "patches", 5 }, { "quit overlay", 5 }, { "reset settings", 5 }, { "copy report", 5 },
    { "installed", 6 }, { "latest", 6 }, { "status", 6 }, { "release page", 6 },
    { "check now", 6 }, { "open release page", 6 }, { "install now and restart", 6 },
    { "menu", 7 }, { "aim", 7 }, { "trigger", 7 }, { "overlay toggle", 7 },
    { "panic hide", 7 }, { "block", 7 }, { "profile", 7 }, { "key list", 7 }, { "play or pause", 7 }, { "step one frame", 7 },
    { "first or last frame", 7 }, { "event filter", 7 }, { "map cells", 7 },
    { "damage heatmap", 7 },
    { "crosshair", 8 }, { "style", 8 }, { "color", 8 }, { "length", 8 }, { "gap", 8 },
    { "thickness", 8 }, { "centre dot", 8 }, { "outline", 8 }, { "breathe", 8 },
    { "outline px", 8 }, { "shadow", 8 }, { "opacity", 8 },
    { "aim point", 9 }, { "switch delay", 9 }, { "start delay", 9 }, { "aim delay var", 9 },
    { "aim offset", 9 },
    { "smooth variation", 9 }, { "max step", 9 }, { "deadzone", 9 }, { "prediction", 9 },
    { "aim distance", 9 }, { "aim stick", 9 }, { "snapline from", 9 }, { "health side", 9 },
    { "profile name", 10 }, { "profile key", 10 }, { "save profile", 10 }, { "quick save", 10 },
    { "clear name", 10 }, { "rename", 10 }, { "duplicate", 10 },
    { "max targets", 11 }, { "hide dead", 11 }, { "fade with distance", 11 },
    { "distance unit", 11 }, { "corner size", 11 }, { "fill strength", 11 },
    { "snapline width", 11 }, { "enemy color", 11 },
    { "aim line", 12 }, { "line from", 12 }, { "line width", 12 },
    { "target marker", 12 }, { "smoothing", 12 }, { "aim jitter", 12 },
    { "aim overshoot", 12 }, { "trigger on entry", 12 }, { "react delay", 12 },
    { "hold time", 12 }, { "hold variance", 12 }, { "shot cooldown", 12 }, { "hit chance", 12 },
    { "box height", 13 }, { "box width", 13 }, { "box offset", 13 },
    { "box rounding", 13 }, { "box outline", 13 }, { "health color", 13 },
    { "bar thickness", 13 }, { "low hp mark", 13 }, { "text size", 13 }, { "text scale", 13 },
    { "text outline", 13 }, { "fov thickness", 13 }, { "fov fill", 13 },
    { "aim axis", 14 }, { "aim flick", 14 }, { "switch pause", 14 },
    { "lock strictness", 14 }, { "aim tremor", 14 }, { "closest bone", 14 },
    { "aim hold", 14 },
    { "trigger still", 14 }, { "trigger grounded", 14 }, { "fov color", 14 },
    { "fov opacity", 14 }, { "radar opacity", 14 }, { "recoil pull", 14 },
    { "recoil return", 14 },
    { "hud", 15 }, { "hud corner", 15 }, { "hud side", 15 }, { "hud target", 15 },
    { "hud speed", 15 }, { "hud keys", 15 }, { "hud enemies", 15 }, { "near alert", 15 },
    { "hud scale", 15 }, { "compass", 15 },
    { "burst shots", 16 }, { "burst pause", 16 }, { "magnet", 16 }, { "trigger circle", 16 },
    { "aim offset x", 16 }, { "prediction dot", 16 }, { "random bone", 16 }, { "aim 360", 16 },
    { "team esp", 16 }, { "team color", 16 }, { "target hud", 16 },
    { "esp key", 17 }, { "aimbot key", 17 }, { "triggerbot key", 17 }, { "radar key", 17 },
    { "crosshair key", 17 }, { "hold feature keys", 17 }, { "shared keys", 17 },
    { "watermark", 18 }, { "watermark fps", 18 }, { "watermark clock", 18 },
    { "watermark spot", 18 }, { "radar offset x", 18 }, { "radar offset y", 18 },
    { "radar crosshair", 18 }, { "radar heading", 18 }, { "arrow radius", 18 },
    { "menu scale", 18 }, { "overlay fps", 18 },
    { "stream proof", 19 }, { "hold menu key", 19 }, { "hide crosshair", 19 },
    { "radar health", 19 }, { "radar icon", 19 }, { "radar rings", 19 },
    { "radar sweep", 19 },
    { "radar auto", 20 }, { "radar range label", 20 }, { "radar north mark", 20 },
    { "radar dot scale", 20 }, { "target color", 20 }, { "target hud bar", 20 },
    { "target hud locked", 20 }, { "event log", 20 }, { "log corner", 20 },
    { "log side", 20 }, { "log time", 20 }, { "log opacity", 20 },
    { "radar last seen", 21 }, { "death mark", 21 }, { "mark time", 21 },
    { "target speed", 21 }, { "hud fov", 21 }, { "hud offset x", 21 },
    { "hud offset y", 21 }, { "watermark scale", 21 }, { "menu dim", 21 },
    { "aim fov scale", 21 }, { "trigger distance", 21 }, { "menu opacity", 21 },
    { "fov offset x", 22 }, { "fov offset y", 22 }, { "fov height", 22 },
    { "aim edge", 22 }, { "line color", 22 }, { "line opacity", 22 },
    { "line dot", 22 }, { "marker size", 22 }, { "marker thickness", 22 },
    { "arrow scale", 22 }, { "arrow filled", 22 }, { "radar self", 22 },
    { "esp trail", 23 }, { "trail dots", 23 }, { "trail time", 23 },
    { "trail width", 23 }, { "move arrow", 23 }, { "arrow length", 23 },
    { "arrow color", 23 }, { "arrow only moving", 23 }, { "radar color", 23 },
    { "radar frame", 23 },
    { "aim strength", 24 }, { "vertical scale", 24 }, { "edge curve", 24 },
    { "spring", 24 }, { "settle time", 24 }, { "damping", 24 },
    { "trigger target", 24 }, { "box slack", 24 }, { "react var", 24 },
    { "trigger mark", 24 },
    { "box color", 25 }, { "snapline color", 25 }, { "text color", 25 },
    { "head color", 25 }, { "radar dot color", 25 }, { "offscreen color", 25 },
    { "trail color", 25 }, { "compass color", 25 }, { "rgb speed", 25 },
    { "focus downed", 26 }, { "min distance", 26 }, { "health filter", 26 },
    { "filter health", 26 }, { "dynamic fov", 26 }, { "dynamic range", 26 },
    { "dynamic max", 26 }, { "deadzone ring", 26 }, { "bone cycle", 26 },
    { "ease curve", 27 }, { "bone blend", 27 }, { "precision key", 27 },
    { "precision fov", 27 }, { "close lock", 27 }, { "aim key 2", 27 },
    { "trigger key 2", 27 },
    { "aim once", 28 }, { "lock one", 28 }, { "mouse blend", 28 },
    { "loss grace", 28 }, { "max speed", 28 }, { "aim time", 28 },
    { "hide unfocused", 28 }, { "active list", 28 }, { "list corner", 28 },
    { "list side", 28 },
    { "hit marker", 29 }, { "hit style", 29 }, { "hit size", 29 }, { "hit time", 29 },
    { "damage numbers", 29 }, { "damage size", 29 }, { "damage time", 29 },
    { "damage color", 29 }, { "session stats", 29 }, { "session corner", 29 },
    { "down alert", 29 }, { "reset stats", 29 },
    { "self hp alert", 30 }, { "alert frame", 30 }, { "alert pill", 30 },
    { "alert color", 30 }, { "hit color", 30 }, { "fade start", 30 },
    { "damage rise", 30 }, { "feedback outline", 30 }, { "reset key", 30 },
    { "session clock", 30 }, { "session opacity", 30 }, { "session scale", 30 }
};

// 1.46.0: settings keys whose row name is not the key with spaces, so typing
// a key from settings.json (trigger_cooldown_ms) still finds its row.
struct SearchAlias {
    const char* key;
    const char* row;
};

const SearchAlias kSearchAliases[] = {
    { "aimbot_method", "method" }, { "aim_fov", "fov" }, { "aim_smooth", "smooth x" },
    { "aim_smooth_y", "smooth y" }, { "aim_mode", "activation" },
    { "aim_priority", "priority" }, { "trigger_radius", "pixel radius" },
    { "trigger_delay_ms", "delay" }, { "trigger_jitter_ms", "jitter" },
    { "radar_cone", "view cone" }, { "radar_size", "size" }, { "radar_range", "range" },
    { "radar_north", "radar north up" }, { "radar_dot_size", "dot size" },
    { "radar_corner", "corner" }, { "radar_bg", "radar background" },
    { "dark", "dark theme" },
    { "crosshair_style", "style" }, { "crosshair_color", "color" },
    { "crosshair_length", "length" }, { "crosshair_gap", "gap" },
    { "crosshair_thickness", "thickness" }, { "crosshair_dot", "centre dot" },
    { "crosshair_outline", "outline" }, { "crosshair_breathe", "breathe" },
    { "crosshair_edge", "outline px" }, { "crosshair_shadow", "shadow" },
    { "crosshair_opacity", "opacity" },
    { "aim_sticky_ms", "switch delay" }, { "aim_delay_ms", "start delay" },
    { "aim_offset_y", "aim offset" }, { "aim_smooth_var", "smooth variation" },
    { "aim_max_step", "max step" }, { "aim_deadzone", "deadzone" },
    { "aim_prediction", "prediction" }, { "aim_stick_pct", "aim stick" },
    { "snapline_origin", "snapline from" },
    { "fade_distance", "fade with distance" }, { "box_fill_alpha", "fill strength" },
    { "esp_color", "enemy color" },
    { "aim_line_from", "line from" }, { "aim_line_width", "line width" },
    { "aim_smooth_mode", "smoothing" },
    { "trigger_entry", "trigger on entry" }, { "trigger_react_ms", "react delay" },
    { "trigger_hold_ms", "hold time" }, { "trigger_cooldown_ms", "shot cooldown" },
    { "trigger_chance", "hit chance" },
    { "box_offset_y", "box offset" }, { "health_thickness", "bar thickness" },
    { "aim_switch_ms", "switch pause" }, { "trigger_ground", "trigger grounded" },
    { "aim_lock_pct", "lock strictness" }, { "aim_closest", "closest bone" },
    { "low_hp", "low hp mark" },
    { "aim_hold_ms", "aim hold" }, { "trigger_hold_var", "hold variance" },
    { "trigger_burst", "burst shots" }, { "trigger_burst_pause", "burst pause" },
    { "trigger_magnet", "magnet" }, { "aim_random_bone", "random bone" },
    { "aim_360", "aim 360" }, { "team_color", "team color" }, { "hud_enemies", "hud enemies" },
    { "esp_key", "esp key" }, { "aimbot_key", "aimbot key" },
    { "triggerbot_key", "triggerbot key" }, { "radar_key", "radar key" },
    { "crosshair_key", "crosshair key" }, { "feature_keys_hold", "hold feature keys" },
    { "radar_cross", "radar crosshair" },
    { "health_style", "health text" }, { "distance_side", "distance" },
    { "radar_heading", "radar heading" }, { "key_list", "key list" },
    { "profile_key", "profile key" },
    { "stream_proof", "stream proof" }, { "menu_hold", "hold menu key" },
    { "crosshair_aim_hide", "hide crosshair" }, { "radar_health", "radar health" },
    { "radar_icon", "radar icon" }, { "compass", "compass" },
    { "radar_rings", "radar rings" }, { "radar_sweep", "radar sweep" },
    { "target_hud", "target hud" },
    { "radar_auto", "radar auto" }, { "radar_range_label", "radar range label" },
    { "radar_north_mark", "radar north mark" }, { "radar_dot_scale", "radar dot scale" },
    { "target_color", "target color" }, { "target_hud_bar", "target hud bar" },
    { "target_hud_locked", "target hud locked" }, { "event_log", "event log" },
    { "event_log_corner", "log corner" }, { "event_log_seconds", "log time" },
    { "event_log_opacity", "log opacity" },
    { "radar_last_seen", "radar last seen" }, { "death_mark", "death mark" },
    { "mark_seconds", "mark time" }, { "target_hud_speed", "target speed" },
    { "hud_fov", "hud fov" }, { "hud_offset_x", "hud offset x" },
    { "hud_offset_y", "hud offset y" }, { "watermark_scale", "watermark scale" },
    { "menu_dim", "menu dim" }, { "aim_fov_scale", "aim fov scale" },
    { "trigger_distance", "trigger distance" },
    { "menu_opacity", "menu opacity" },
    { "fov_offset_x", "fov offset x" }, { "fov_offset_y", "fov offset y" },
    { "fov_height", "fov height" }, { "aim_edge", "aim edge" },
    { "aim_line_color", "line color" }, { "aim_line_opacity", "line opacity" },
    { "aim_line_dot", "line dot" }, { "marker_size", "marker size" },
    { "marker_thickness", "marker thickness" }, { "arrow_scale", "arrow scale" },
    { "arrow_filled", "arrow filled" }, { "radar_self", "radar self" },
    { "esp_trail", "esp trail" }, { "trail_dots", "trail dots" },
    { "trail_time", "trail time" }, { "trail_width", "trail width" },
    { "move_arrow", "move arrow" }, { "move_arrow_len", "arrow length" },
    { "move_arrow_color", "arrow color" }, { "move_arrow_move", "arrow only moving" },
    { "radar_color", "radar color" }, { "radar_frame", "radar frame" },
    { "aim_strength", "aim strength" }, { "aim_vertical", "vertical scale" },
    { "aim_edge_curve", "edge curve" }, { "aim_spring", "spring" },
    { "aim_settle", "settle time" }, { "aim_damping", "damping" },
    { "trigger_target", "trigger target" }, { "trigger_slack", "box slack" },
    { "trigger_react_var", "react var" }, { "trigger_mark", "trigger mark" },
    { "box_color", "box color" }, { "snapline_color", "snapline color" },
    { "text_color", "text color" }, { "head_color", "head color" },
    { "radar_dot_color", "radar dot color" }, { "offscreen_color", "offscreen color" },
    { "trail_color", "trail color" }, { "compass_color", "compass color" },
    { "rgb_speed", "rgb speed" },
    { "focus_downed", "focus downed" }, { "min_distance", "min distance" },
    { "health_filter", "health filter" }, { "filter_health", "filter health" },
    { "dynamic_fov", "dynamic fov" }, { "dynamic_range", "dynamic range" },
    { "dynamic_max", "dynamic max" }, { "deadzone_ring", "deadzone ring" },
    { "bone_cycle", "bone cycle" },
    { "aim_ease", "ease curve" }, { "bone_blend", "bone blend" },
    { "precision_key", "precision key" }, { "precision_fov", "precision fov" },
    { "close_lock", "close lock" }, { "aim_key2", "aim key 2" },
    { "trigger_key2", "trigger key 2" },
    { "aim_once", "aim once" }, { "lock_one", "lock one" },
    { "mouse_blend", "mouse blend" }, { "loss_grace", "loss grace" },
    { "aim_speed", "max speed" }, { "aim_time", "aim time" },
    { "hide_unfocused", "hide unfocused" }, { "active_list", "active list" },
    { "active_corner", "list corner" }, { "recoil_return", "recoil return" },
    { "hit_marker", "hit marker" }, { "hit_marker_style", "hit style" },
    { "hit_marker_size", "hit size" }, { "hit_marker_time", "hit time" },
    { "damage_numbers", "damage numbers" }, { "damage_size", "damage size" },
    { "damage_time", "damage time" }, { "damage_color", "damage color" },
    { "session_stats", "session stats" }, { "session_corner", "session corner" },
    { "down_alert", "down alert" },
    { "self_hp_alert", "self hp alert" }, { "alert_frame", "alert frame" },
    { "alert_pill", "alert pill" }, { "alert_color", "alert color" },
    { "hit_color", "hit color" }, { "feedback_fade", "fade start" },
    { "damage_rise", "damage rise" }, { "feedback_outline", "feedback outline" },
    { "reset_key", "reset key" }, { "session_clock", "session clock" },
    { "session_opacity", "session opacity" }, { "session_scale", "session scale" }
};

// 1.45.0: true when `name` is one of the pinned rows.
bool isPinned(const std::vector<std::string>& pinned, const std::string& name)
{
    return std::find(pinned.begin(), pinned.end(), name) != pinned.end();
}

// 1.54.0: screen page. Stream proof, hold menu key, hide crosshair while
// aiming and the radar health ring. Advanced mode only.
void pageScreen(Canvas& c)
{
    Card capture = card(c, 178.f, 122.f, 374.f, 1.f, "capture", 4,
        "hide from screen capture", true, 27.f);
    bool streamProof = app::gSet.streamProof.load();
    toggleRow(c, capture, 0.f, "stream proof", streamProof);
    app::gSet.streamProof = streamProof;
    cardNote(c, capture, "off lets obs and discord see the overlay");

    Card menuCard = card(c, 178.f, capture.y + capture.h + 8.f, 374.f, 1.f, "menu", 17,
        nullptr, true, 27.f);
    bool menuHold = app::gSet.menuHold.load();
    toggleRow(c, menuCard, 0.f, "hold menu key", menuHold);
    app::gSet.menuHold = menuHold;
    cardNote(c, menuCard, "menu shows while the key is held");

    Card view = card(c, 178.f, menuCard.y + menuCard.h + 8.f, 374.f, 1.f, "aim view", 1,
        nullptr, true, 27.f);
    bool aimHide = app::gSet.crosshairAimHide.load();
    toggleRow(c, view, 0.f, "hide crosshair", aimHide);
    app::gSet.crosshairAimHide = aimHide;
    cardNote(c, view, "crosshair hides while aiming");

    // 1.55.0: the radar marks card gains a second row with the icon style.
    // 1.56.0: it gains radar rings and radar sweep as rows 2 and 3; rows are
    // 24 px and the note moves into the title hint, so the card ends at 591.
    Card marks = card(c, 178.f, view.y + view.h + 8.f, 374.f, 4.f, "radar marks", 2,
        "health, icon, rings, sweep", false, 24.f);
    bool radarHealth = app::gSet.radarHealth.load();
    toggleRow(c, marks, 0.f, "radar health", radarHealth);
    app::gSet.radarHealth = radarHealth;
    static const char* radarIcons[] = { "dot", "arrow", "ring" };
    Card iconCard = marks;
    iconCard.rowY = marks.rowY + 1.f * marks.rowH;
    c.text(marks.x + 13.f, iconCard.rowY + 8.f, 15.f, "radar icon", kText);
    int radarIcon = std::clamp(app::gSet.radarIcon.load(), app::limits::radarIconMin,
        app::limits::radarIconMax);
    if (segment(c, iconCard, radarIcons, 3, radarIcon, 236.f, marks.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.radarIcon = radarIcon;
    bool radarRings = app::gSet.radarRings.load();
    toggleRow(c, marks, 2.f, "radar rings", radarRings);
    app::gSet.radarRings = radarRings;
    bool radarSweep = app::gSet.radarSweep.load();
    toggleRow(c, marks, 3.f, "radar sweep", radarSweep);
    app::gSet.radarSweep = radarSweep;
}

// 1.57.0: look page. Radar look, target look and the event log. Advanced
// mode only.
void pageLook(Canvas& c)
{
    static const char* targetColors[] = { "gold", "white", "red", "cyan" };
    static const char* corners[] = { "top", "bottom" };
    static const char* sides[] = { "left", "right" };
    // 1.57.0: rows are 24 px, so the three cards end at 270, 402 and 582,
    // above the status toast.
    Card radar = card(c, 178.f, 122.f, 374.f, 4.f, "radar look", 2,
        "auto, label, north, scale", false, 24.f);
    bool radarAuto = app::gSet.radarAuto.load();
    toggleRow(c, radar, 0.f, "radar auto", radarAuto);
    app::gSet.radarAuto = radarAuto;
    bool rangeLabel = app::gSet.radarRangeLabel.load();
    toggleRow(c, radar, 1.f, "radar range label", rangeLabel);
    app::gSet.radarRangeLabel = rangeLabel;
    bool northMark = app::gSet.radarNorthMark.load();
    toggleRow(c, radar, 2.f, "radar north mark", northMark);
    app::gSet.radarNorthMark = northMark;
    bool dotScale = app::gSet.radarDotScale.load();
    toggleRow(c, radar, 3.f, "radar dot scale", dotScale);
    app::gSet.radarDotScale = dotScale;

    Card target = card(c, 178.f, radar.y + radar.h + 8.f, 374.f, 3.f, "target look", 1,
        "color, bar, locked only", false, 24.f);
    Card colorCard = target;
    c.text(target.x + 13.f, colorCard.rowY + 8.f, 15.f, "target color", kText);
    int targetColor = std::clamp(app::gSet.targetColor.load(), app::limits::targetColorMin,
        app::limits::targetColorMax);
    if (segment(c, colorCard, targetColors, 4, targetColor, 236.f,
            target.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.targetColor = targetColor;
    bool hudBar = app::gSet.targetHudBar.load();
    toggleRow(c, target, 1.f, "target hud bar", hudBar);
    app::gSet.targetHudBar = hudBar;
    bool hudLocked = app::gSet.targetHudLocked.load();
    toggleRow(c, target, 2.f, "target hud locked", hudLocked);
    app::gSet.targetHudLocked = hudLocked;

    Card log = card(c, 178.f, target.y + target.h + 8.f, 374.f, 5.f, "event log", 15,
        "keys, profile and aim lock", false, 24.f);
    bool logOn = app::gSet.eventLog.load();
    toggleRow(c, log, 0.f, "event log", logOn);
    app::gSet.eventLog = logOn;
    Card cornerCard = log;
    cornerCard.rowY = log.rowY + 1.f * log.rowH;
    c.text(log.x + 13.f, cornerCard.rowY + 8.f, 15.f, "log corner", kText);
    int corner = app::gSet.eventLogCorner.load() >= 2 ? 1 : 0;
    if (segment(c, cornerCard, corners, 2, corner, 236.f, log.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.eventLogCorner = (app::gSet.eventLogCorner.load() % 2) + corner * 2;
    Card sideCard = log;
    sideCard.rowY = log.rowY + 2.f * log.rowH;
    c.text(log.x + 13.f, sideCard.rowY + 8.f, 15.f, "log side", kText);
    int side = app::gSet.eventLogCorner.load() % 2;
    if (segment(c, sideCard, sides, 2, side, 236.f, log.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.eventLogCorner = (app::gSet.eventLogCorner.load() / 2) * 2 + side;
    float seconds = static_cast<float>(app::gSet.eventLogSeconds.load());
    sliderRow(c, log, 3.f, "log time", seconds,
        static_cast<float>(app::limits::eventLogSecondsMin),
        static_cast<float>(app::limits::eventLogSecondsMax), " s", 0);
    app::gSet.eventLogSeconds = static_cast<int>(std::lround(seconds));
    float opacity = static_cast<float>(app::gSet.eventLogOpacity.load());
    sliderRow(c, log, 4.f, "log opacity", opacity,
        static_cast<float>(app::limits::eventLogOpacityMin),
        static_cast<float>(app::limits::eventLogOpacityMax), " %", 0);
    app::gSet.eventLogOpacity = static_cast<int>(std::lround(opacity));
}

// 1.58.0: view page. Tracking marks, readouts and extra look options.
// Advanced mode only.
void pageView(Canvas& c)
{
    // 1.58.0: rows are 24 px, so the three cards end at 246, 402 and 558,
    // above the status toast.
    // 1.59.0: the extras card gains menu opacity, so it ends at 582.
    Card tracking = card(c, 178.f, 122.f, 374.f, 3.f, "tracking", 2,
        "last seen, death mark, time", false, 24.f);
    bool lastSeen = app::gSet.radarLastSeen.load();
    toggleRow(c, tracking, 0.f, "radar last seen", lastSeen);
    app::gSet.radarLastSeen = lastSeen;
    bool deathMark = app::gSet.deathMark.load();
    toggleRow(c, tracking, 1.f, "death mark", deathMark);
    app::gSet.deathMark = deathMark;
    float markSeconds = static_cast<float>(app::gSet.markSeconds.load());
    sliderRow(c, tracking, 2.f, "mark time", markSeconds,
        static_cast<float>(app::limits::markSecondsMin),
        static_cast<float>(app::limits::markSecondsMax), " s", 0);
    app::gSet.markSeconds = static_cast<int>(std::lround(markSeconds));

    Card readouts = card(c, 178.f, tracking.y + tracking.h + 8.f, 374.f, 4.f, "readouts", 15,
        "target speed, fov, hud offset", false, 24.f);
    bool targetSpeed = app::gSet.targetHudSpeed.load();
    toggleRow(c, readouts, 0.f, "target speed", targetSpeed);
    app::gSet.targetHudSpeed = targetSpeed;
    bool hudFov = app::gSet.hudFov.load();
    toggleRow(c, readouts, 1.f, "hud fov", hudFov);
    app::gSet.hudFov = hudFov;
    float offsetX = static_cast<float>(app::gSet.hudOffsetX.load());
    sliderRow(c, readouts, 2.f, "hud offset x", offsetX,
        static_cast<float>(app::limits::hudOffsetXMin),
        static_cast<float>(app::limits::hudOffsetXMax), " px", 0);
    app::gSet.hudOffsetX = static_cast<int>(std::lround(offsetX));
    float offsetY = static_cast<float>(app::gSet.hudOffsetY.load());
    sliderRow(c, readouts, 3.f, "hud offset y", offsetY,
        static_cast<float>(app::limits::hudOffsetYMin),
        static_cast<float>(app::limits::hudOffsetYMax), " px", 0);
    app::gSet.hudOffsetY = static_cast<int>(std::lround(offsetY));

    // 1.59.0: the look extras card gains menu opacity (five rows), so it
    // ends at 582, above the status toast.
    Card extras = card(c, 178.f, readouts.y + readouts.h + 8.f, 374.f, 5.f, "look extras", 4,
        "watermark, menu, aim, trigger", false, 24.f);
    float scale = static_cast<float>(app::gSet.watermarkScale.load());
    sliderRow(c, extras, 0.f, "watermark scale", scale,
        static_cast<float>(app::limits::watermarkScaleMin),
        static_cast<float>(app::limits::watermarkScaleMax), " %", 0);
    app::gSet.watermarkScale = static_cast<int>(std::lround(scale));
    bool menuDim = app::gSet.menuDim.load();
    toggleRow(c, extras, 1.f, "menu dim", menuDim);
    app::gSet.menuDim = menuDim;
    bool aimFovScale = app::gSet.aimFovScale.load();
    toggleRow(c, extras, 2.f, "aim fov scale", aimFovScale);
    app::gSet.aimFovScale = aimFovScale;
    float triggerDistance = static_cast<float>(app::gSet.triggerDistance.load());
    sliderRow(c, extras, 3.f, "trigger distance", triggerDistance,
        static_cast<float>(app::limits::triggerDistanceMin),
        static_cast<float>(app::limits::triggerDistanceMax), " m", 0);
    app::gSet.triggerDistance = static_cast<int>(std::lround(triggerDistance));
    float menuOpacity = static_cast<float>(app::gSet.menuOpacity.load());
    sliderRow(c, extras, 4.f, "menu opacity", menuOpacity,
        static_cast<float>(app::limits::menuOpacityMin),
        static_cast<float>(app::limits::menuOpacityMax), " %", 0);
    app::gSet.menuOpacity = static_cast<int>(std::lround(menuOpacity));
}

// 1.59.0: fov page. Three cards: the fov ring shape and aim edge, the aim
// line look, and the target marks. Rows are 24 px, so the cards end at 270,
// 402 and 582, above the status toast.
void pageFov(Canvas& c)
{
    Card ring = card(c, 178.f, 122.f, 374.f, 4.f, "fov circle", 1,
        "centre, shape and edge fade", false, 24.f);
    float fovOffsetX = static_cast<float>(app::gSet.fovOffsetX.load());
    sliderRow(c, ring, 0.f, "fov offset x", fovOffsetX,
        static_cast<float>(app::limits::fovOffsetXMin),
        static_cast<float>(app::limits::fovOffsetXMax), " px", 0);
    app::gSet.fovOffsetX = static_cast<int>(std::lround(fovOffsetX));
    float fovOffsetY = static_cast<float>(app::gSet.fovOffsetY.load());
    sliderRow(c, ring, 1.f, "fov offset y", fovOffsetY,
        static_cast<float>(app::limits::fovOffsetYMin),
        static_cast<float>(app::limits::fovOffsetYMax), " px", 0);
    app::gSet.fovOffsetY = static_cast<int>(std::lround(fovOffsetY));
    float fovHeight = static_cast<float>(app::gSet.fovHeight.load());
    sliderRow(c, ring, 2.f, "fov height", fovHeight,
        static_cast<float>(app::limits::fovHeightMin),
        static_cast<float>(app::limits::fovHeightMax), " %", 0);
    app::gSet.fovHeight = static_cast<int>(std::lround(fovHeight));
    float aimEdge = static_cast<float>(app::gSet.aimEdge.load());
    sliderRow(c, ring, 3.f, "aim edge", aimEdge,
        static_cast<float>(app::limits::aimEdgeMin),
        static_cast<float>(app::limits::aimEdgeMax), " %", 0);
    app::gSet.aimEdge = static_cast<int>(std::lround(aimEdge));

    Card line = card(c, 178.f, ring.y + ring.h + 8.f, 374.f, 3.f, "aim line", 12,
        "color, opacity and dot", false, 24.f);
    static const char* const lineColors[] = { "target", "enemy", "white", "cyan" };
    Card colorCard = line;
    colorCard.rowY = line.rowY;
    c.text(line.x + 13.f, colorCard.rowY + 8.f, 15.f, "line color", kText);
    int lineColor = app::gSet.aimLineColor.load();
    if (segment(c, colorCard, lineColors, 4, lineColor, 236.f,
            line.x + 13.f + 112.f, 13.f, 26.f))
        app::gSet.aimLineColor = lineColor;
    float lineOpacity = static_cast<float>(app::gSet.aimLineOpacity.load());
    sliderRow(c, line, 1.f, "line opacity", lineOpacity,
        static_cast<float>(app::limits::aimLineOpacityMin),
        static_cast<float>(app::limits::aimLineOpacityMax), " %", 0);
    app::gSet.aimLineOpacity = static_cast<int>(std::lround(lineOpacity));
    bool lineDot = app::gSet.aimLineDot.load();
    toggleRow(c, line, 2.f, "line dot", lineDot);
    app::gSet.aimLineDot = lineDot;

    Card marks = card(c, 178.f, line.y + line.h + 8.f, 374.f, 5.f, "markers", 11,
        "size, arrows and radar self", false, 24.f);
    float markerSize = static_cast<float>(app::gSet.markerSize.load());
    sliderRow(c, marks, 0.f, "marker size", markerSize,
        static_cast<float>(app::limits::markerSizeMin),
        static_cast<float>(app::limits::markerSizeMax), " px", 0);
    app::gSet.markerSize = static_cast<int>(std::lround(markerSize));
    float markerThickness = static_cast<float>(app::gSet.markerThickness.load());
    sliderRow(c, marks, 1.f, "marker thickness", markerThickness,
        static_cast<float>(app::limits::markerThicknessMin),
        static_cast<float>(app::limits::markerThicknessMax), " px", 0);
    app::gSet.markerThickness = static_cast<int>(std::lround(markerThickness));
    float arrowScale = static_cast<float>(app::gSet.arrowScale.load());
    sliderRow(c, marks, 2.f, "arrow scale", arrowScale,
        static_cast<float>(app::limits::arrowScaleMin),
        static_cast<float>(app::limits::arrowScaleMax), " %", 0);
    app::gSet.arrowScale = static_cast<int>(std::lround(arrowScale));
    bool arrowFilled = app::gSet.arrowFilled.load();
    toggleRow(c, marks, 3.f, "arrow filled", arrowFilled);
    app::gSet.arrowFilled = arrowFilled;
    bool radarSelf = app::gSet.radarSelf.load();
    toggleRow(c, marks, 4.f, "radar self", radarSelf);
    app::gSet.radarSelf = radarSelf;
}

// 1.60.0: trail page. Esp trail, move arrow and radar colour. Rows are 24 px,
// so the cards end at 270, 426 and 534, above the status toast.
void pageTrail(Canvas& c)
{
    Card trail = card(c, 178.f, 122.f, 374.f, 4.f, "esp trail", 12,
        "dots, time and width", false, 24.f);
    bool espTrail = app::gSet.espTrail.load();
    toggleRow(c, trail, 0.f, "esp trail", espTrail);
    app::gSet.espTrail = espTrail;
    float trailDots = static_cast<float>(app::gSet.trailDots.load());
    sliderRow(c, trail, 1.f, "trail dots", trailDots,
        static_cast<float>(app::limits::trailDotsMin),
        static_cast<float>(app::limits::trailDotsMax), "", 0);
    app::gSet.trailDots = static_cast<int>(std::lround(trailDots));
    float trailTime = app::gSet.trailTime.load();
    sliderRow(c, trail, 2.f, "trail time", trailTime,
        app::limits::trailTimeMin, app::limits::trailTimeMax, " s", 1);
    app::gSet.trailTime = trailTime;
    float trailWidth = static_cast<float>(app::gSet.trailWidth.load());
    sliderRow(c, trail, 3.f, "trail width", trailWidth,
        static_cast<float>(app::limits::trailWidthMin),
        static_cast<float>(app::limits::trailWidthMax), " px", 0);
    app::gSet.trailWidth = static_cast<int>(std::lround(trailWidth));

    Card arrow = card(c, 178.f, trail.y + trail.h + 8.f, 374.f, 4.f, "move arrow", 1,
        "length, color and motion", false, 24.f);
    bool moveArrow = app::gSet.moveArrow.load();
    toggleRow(c, arrow, 0.f, "move arrow", moveArrow);
    app::gSet.moveArrow = moveArrow;
    float arrowLen = static_cast<float>(app::gSet.moveArrowLen.load());
    sliderRow(c, arrow, 1.f, "arrow length", arrowLen,
        static_cast<float>(app::limits::moveArrowLenMin),
        static_cast<float>(app::limits::moveArrowLenMax), " px", 0);
    app::gSet.moveArrowLen = static_cast<int>(std::lround(arrowLen));
    static const char* const arrowColors[] = { "enemy", "white", "cyan", "gold" };
    Card colorCard = arrow;
    colorCard.rowY = arrow.rowY + 2.f * arrow.rowH;
    c.text(arrow.x + 13.f, colorCard.rowY + 8.f, 15.f, "arrow color", kText);
    int arrowColor = app::gSet.moveArrowColor.load();
    if (segment(c, colorCard, arrowColors, 4, arrowColor, 236.f,
            arrow.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.moveArrowColor = arrowColor;
    bool arrowMove = app::gSet.moveArrowMove.load();
    toggleRow(c, arrow, 3.f, "arrow only moving", arrowMove);
    app::gSet.moveArrowMove = arrowMove;

    Card radar = card(c, 178.f, arrow.y + arrow.h + 8.f, 374.f, 2.f, "radar color", 2,
        "frame, grid and labels", false, 24.f);
    static const char* const radarColors[] = { "slate", "teal", "gold", "white", "red", "green" };
    Card radarColorCard = radar;
    radarColorCard.rowY = radar.rowY;
    c.text(radar.x + 13.f, radarColorCard.rowY + 8.f, 15.f, "radar color", kText);
    int radarColor = app::gSet.radarColor.load();
    if (segment(c, radarColorCard, radarColors, 6, radarColor, 236.f,
            radar.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.radarColor = radarColor;
    bool radarFrame = app::gSet.radarFrame.load();
    toggleRow(c, radar, 1.f, "radar frame", radarFrame);
    app::gSet.radarFrame = radarFrame;
}

// 1.61.0: feel page. Aim pull, aim spring and trigger target. Rows are 24 px,
// so the cards end at 246, 378 and 510, above the status toast.
void pageFeel(Canvas& c)
{
    Card pull = card(c, 178.f, 122.f, 374.f, 3.f, "aim pull", 9,
        "strength, vertical and edge curve", false, 24.f);
    float strength = static_cast<float>(app::gSet.aimStrength.load());
    sliderRow(c, pull, 0.f, "aim strength", strength,
        static_cast<float>(app::limits::aimStrengthMin),
        static_cast<float>(app::limits::aimStrengthMax), " %", 0);
    app::gSet.aimStrength = static_cast<int>(std::lround(strength));
    float vertical = static_cast<float>(app::gSet.aimVertical.load());
    sliderRow(c, pull, 1.f, "vertical scale", vertical,
        static_cast<float>(app::limits::aimVerticalMin),
        static_cast<float>(app::limits::aimVerticalMax), " %", 0);
    app::gSet.aimVertical = static_cast<int>(std::lround(vertical));
    static const char* const edgeCurves[] = { "soft", "linear", "sharp" };
    Card curveCard = pull;
    curveCard.rowY = pull.rowY + 2.f * pull.rowH;
    c.text(pull.x + 13.f, curveCard.rowY + 8.f, 15.f, "edge curve", kText);
    int edgeCurve = app::gSet.aimEdgeCurve.load();
    if (segment(c, curveCard, edgeCurves, 3, edgeCurve, 236.f,
            pull.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.aimEdgeCurve = edgeCurve;

    Card spring = card(c, 178.f, pull.y + pull.h + 8.f, 374.f, 3.f, "aim spring", 9,
        "settle time and damping", false, 24.f);
    bool aimSpring = app::gSet.aimSpring.load();
    toggleRow(c, spring, 0.f, "spring", aimSpring);
    app::gSet.aimSpring = aimSpring;
    float settle = static_cast<float>(app::gSet.aimSettle.load());
    sliderRow(c, spring, 1.f, "settle time", settle,
        static_cast<float>(app::limits::aimSettleMin),
        static_cast<float>(app::limits::aimSettleMax), " ms", 0);
    app::gSet.aimSettle = static_cast<int>(std::lround(settle));
    float damping = static_cast<float>(app::gSet.aimDamping.load());
    sliderRow(c, spring, 2.f, "damping", damping,
        static_cast<float>(app::limits::aimDampingMin),
        static_cast<float>(app::limits::aimDampingMax), " %", 0);
    app::gSet.aimDamping = static_cast<int>(std::lround(damping));

    Card trigger = card(c, 178.f, spring.y + spring.h + 8.f, 374.f, 4.f, "trigger target", 6,
        "where the trigger fires", false, 24.f);
    static const char* const targets[] = { "aim", "head", "chest", "box" };
    Card targetCard = trigger;
    targetCard.rowY = trigger.rowY;
    c.text(trigger.x + 13.f, targetCard.rowY + 8.f, 15.f, "trigger target", kText);
    int triggerTarget = app::gSet.triggerTarget.load();
    if (segment(c, targetCard, targets, 4, triggerTarget, 236.f,
            trigger.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.triggerTarget = triggerTarget;
    float slack = static_cast<float>(app::gSet.triggerSlack.load());
    sliderRow(c, trigger, 1.f, "box slack", slack,
        static_cast<float>(app::limits::triggerSlackMin),
        static_cast<float>(app::limits::triggerSlackMax), " px", 0);
    app::gSet.triggerSlack = static_cast<int>(std::lround(slack));
    float reactVar = static_cast<float>(app::gSet.triggerReactVar.load());
    sliderRow(c, trigger, 2.f, "react var", reactVar,
        static_cast<float>(app::limits::triggerReactVarMin),
        static_cast<float>(app::limits::triggerReactVarMax), " ms", 0);
    app::gSet.triggerReactVar = static_cast<int>(std::lround(reactVar));
    // 1.62.0: trigger mark draws the trigger target in green when the
    // trigger sees it, so what you see is what fires.
    bool triggerMark = app::gSet.triggerMark.load();
    toggleRow(c, trigger, 3.f, "trigger mark", triggerMark);
    app::gSet.triggerMark = triggerMark;
}

// 1.62.0: colors page. Per-element colours for the box, snapline, distance
// text, head dot, radar dots, offscreen arrows, trail and compass, plus the
// rgb speed of the enemy colour. Rows are 24 px, so the cards end at 246,
// 378 and 510, above the status toast.
void pageColors(Canvas& c)
{
    static const char* const tints[] = { "enemy", "white", "cyan", "gold", "pink" };
    Card box = card(c, 178.f, 122.f, 374.f, 3.f, "box and lines", 9,
        "box, snapline and text", false, 24.f);
    Card boxCard = box;
    boxCard.rowY = box.rowY;
    c.text(box.x + 13.f, boxCard.rowY + 8.f, 15.f, "box color", kText);
    int boxColor = app::gSet.boxColor.load();
    if (segment(c, boxCard, tints, 5, boxColor, 236.f, box.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.boxColor = boxColor;
    Card snapCard = box;
    snapCard.rowY = box.rowY + box.rowH;
    c.text(box.x + 13.f, snapCard.rowY + 8.f, 15.f, "snapline color", kText);
    int snapColor = app::gSet.snaplineColor.load();
    if (segment(c, snapCard, tints, 5, snapColor, 236.f, box.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.snaplineColor = snapColor;
    Card textCard = box;
    textCard.rowY = box.rowY + 2.f * box.rowH;
    c.text(box.x + 13.f, textCard.rowY + 8.f, 15.f, "text color", kText);
    int textColor = app::gSet.textColor.load();
    if (segment(c, textCard, tints, 5, textColor, 236.f, box.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.textColor = textColor;

    Card marks = card(c, 178.f, box.y + box.h + 8.f, 374.f, 3.f, "marks", 11,
        "head, radar and arrows", false, 24.f);
    Card headCard = marks;
    headCard.rowY = marks.rowY;
    c.text(marks.x + 13.f, headCard.rowY + 8.f, 15.f, "head color", kText);
    int headColor = app::gSet.headColor.load();
    if (segment(c, headCard, tints, 5, headColor, 236.f, marks.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.headColor = headColor;
    Card radarCard = marks;
    radarCard.rowY = marks.rowY + marks.rowH;
    c.text(marks.x + 13.f, radarCard.rowY + 8.f, 15.f, "radar dot color", kText);
    int radarColor = app::gSet.radarDotColor.load();
    if (segment(c, radarCard, tints, 5, radarColor, 236.f, marks.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.radarDotColor = radarColor;
    Card offCard = marks;
    offCard.rowY = marks.rowY + 2.f * marks.rowH;
    c.text(marks.x + 13.f, offCard.rowY + 8.f, 15.f, "offscreen color", kText);
    int offColor = app::gSet.offscreenColor.load();
    if (segment(c, offCard, tints, 5, offColor, 236.f, marks.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.offscreenColor = offColor;

    Card world = card(c, 178.f, marks.y + marks.h + 8.f, 374.f, 3.f, "world", 9,
        "trail, compass and rgb speed", false, 24.f);
    Card trailCard = world;
    trailCard.rowY = world.rowY;
    c.text(world.x + 13.f, trailCard.rowY + 8.f, 15.f, "trail color", kText);
    int trailColor = app::gSet.trailColor.load();
    if (segment(c, trailCard, tints, 5, trailColor, 236.f, world.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.trailColor = trailColor;
    Card compassCard = world;
    compassCard.rowY = world.rowY + world.rowH;
    c.text(world.x + 13.f, compassCard.rowY + 8.f, 15.f, "compass color", kText);
    int compassColor = app::gSet.compassColor.load();
    if (segment(c, compassCard, tints, 5, compassColor, 236.f, world.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.compassColor = compassColor;
    float rgbSpeed = static_cast<float>(app::gSet.rgbSpeed.load());
    sliderRow(c, world, 2.f, "rgb speed", rgbSpeed,
        static_cast<float>(app::limits::rgbSpeedMin),
        static_cast<float>(app::limits::rgbSpeedMax), " %", 0);
    app::gSet.rgbSpeed = static_cast<int>(std::lround(rgbSpeed));
}

// 1.63.0: filters page. Target filters for the aim and the trigger, dynamic
// fov that grows when an enemy is close, and aim marks: the deadzone ring
// and the bone cycle. Rows are 24 px, so the cards end at 270, 402 and 510,
// above the status toast.
void pageFilters(Canvas& c)
{
    Card target = card(c, 178.f, 122.f, 374.f, 4.f, "target", 9,
        "who the aim and trigger pick", false, 24.f);
    bool focusDowned = app::gSet.focusDowned.load();
    toggleRow(c, target, 0.f, "focus downed", focusDowned);
    app::gSet.focusDowned = focusDowned;
    float minDistance = static_cast<float>(app::gSet.minDistance.load());
    sliderRow(c, target, 1.f, "min distance", minDistance,
        static_cast<float>(app::limits::minDistanceMin),
        static_cast<float>(app::limits::minDistanceMax), " m", 0);
    app::gSet.minDistance = static_cast<int>(std::lround(minDistance));
    static const char* const healthFilters[] = { "off", "low", "high" };
    Card healthCard = target;
    healthCard.rowY = target.rowY + 2.f * target.rowH;
    c.text(target.x + 13.f, healthCard.rowY + 8.f, 15.f, "health filter", kText);
    int healthFilter = app::gSet.healthFilter.load();
    if (segment(c, healthCard, healthFilters, 3, healthFilter, 236.f,
            target.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.healthFilter = healthFilter;
    float filterHealth = static_cast<float>(app::gSet.filterHealth.load());
    sliderRow(c, target, 3.f, "filter health", filterHealth,
        static_cast<float>(app::limits::filterHealthMin),
        static_cast<float>(app::limits::filterHealthMax), " %", 0);
    app::gSet.filterHealth = static_cast<int>(std::lround(filterHealth));

    Card dyn = card(c, 178.f, target.y + target.h + 8.f, 374.f, 3.f, "dynamic fov", 9,
        "grow the fov when an enemy is close", false, 24.f);
    bool dynamicFov = app::gSet.dynamicFov.load();
    toggleRow(c, dyn, 0.f, "dynamic fov", dynamicFov);
    app::gSet.dynamicFov = dynamicFov;
    float dynamicRange = static_cast<float>(app::gSet.dynamicRange.load());
    sliderRow(c, dyn, 1.f, "dynamic range", dynamicRange,
        static_cast<float>(app::limits::dynamicRangeMin),
        static_cast<float>(app::limits::dynamicRangeMax), " m", 0);
    app::gSet.dynamicRange = static_cast<int>(std::lround(dynamicRange));
    float dynamicMax = static_cast<float>(app::gSet.dynamicMax.load());
    sliderRow(c, dyn, 2.f, "dynamic max", dynamicMax,
        static_cast<float>(app::limits::dynamicMaxMin),
        static_cast<float>(app::limits::dynamicMaxMax), " %", 0);
    app::gSet.dynamicMax = static_cast<int>(std::lround(dynamicMax));

    Card marks = card(c, 178.f, dyn.y + dyn.h + 8.f, 374.f, 2.f, "aim marks", 9,
        "deadzone ring and bone cycle", false, 24.f);
    bool deadzoneRing = app::gSet.deadzoneRing.load();
    toggleRow(c, marks, 0.f, "deadzone ring", deadzoneRing);
    app::gSet.deadzoneRing = deadzoneRing;
    float boneCycle = static_cast<float>(app::gSet.boneCycle.load());
    sliderRow(c, marks, 1.f, "bone cycle", boneCycle,
        static_cast<float>(app::limits::boneCycleMin),
        static_cast<float>(app::limits::boneCycleMax), " ms", 0);
    app::gSet.boneCycle = static_cast<int>(std::lround(boneCycle));
}

// 1.64.0: human page. Aim ease curves, bone blend, the precision key and
// fov, close lock and the second aim key. Rows are 24 px, so the cards end
// at 222, 354 and 438, above the status toast.
// 1.66.0: live aim path preview. It runs the same step, curve, strength,
// vertical, spring and speed cap the overlay uses from a fixed start error
// to the target, so the path shows how the current aim settings move.
void aimPathPreview(Canvas& c, float x, float y, float w, float h)
{
    c.rect(x, y, w, h, 8.f, kCard, kBorder, 1.f);
    c.line(x + 10.f, y + 1.5f, x + w - 10.f, y + 1.5f, kHighlight, 1.f);
    c.text(x + 13.f, y + 9.f, 15.f, "aim path preview", kText, true);
    c.text(x + 13.f + textWidth("aim path preview", 15.f) + 10.f, y + 10.f, 13.f,
        "current aim settings", kDim);
    c.line(x + 13.f, y + 30.f, x + w - 13.f, y + 30.f, kRowLine, 1.f);
    const float startX = 220.f;
    const float startY = -60.f;
    const std::vector<wraith::AimPathPoint> path = wraith::aimPathPreview(startX, startY,
        app::gSet.aimSmooth.load(), app::gSet.aimSmoothY.load(), app::gSet.aimSmoothMode.load(),
        app::gSet.aimEase.load(), app::gSet.aimCurve.load(), app::gSet.aimStrength.load(),
        app::gSet.aimVertical.load(), app::gSet.aimMaxStep.load(), app::gSet.aimSpring.load(),
        app::gSet.aimSettle.load(), app::gSet.aimDamping.load(), app::gSet.aimSpeed.load());
    // 1.66.0: fit the whole path inside the plot box, so the start, the bend
    // and the target stay readable at any smoothing, curve or spring setting.
    const float plotX = x + 22.f;
    const float plotY = y + 36.f;
    const float plotW = w - 44.f;
    const float plotH = h - 36.f - 26.f;
    float minX = 0.f, maxX = startX, minY = 0.f, maxY = startY;
    for (const wraith::AimPathPoint& p : path) {
        minX = std::min(minX, p.x);
        maxX = std::max(maxX, p.x);
        minY = std::min(minY, p.y);
        maxY = std::max(maxY, p.y);
    }
    const float spanX = std::max(1.f, maxX - minX);
    const float spanY = std::max(1.f, maxY - minY);
    const float scale = std::min(plotW / spanX, plotH / spanY);
    const float offX = plotX + (plotW - spanX * scale) * 0.5f - minX * scale;
    const float offY = plotY + (plotH - spanY * scale) * 0.5f - minY * scale;
    const auto px = [&](float v) { return offX + v * scale; };
    const auto py = [&](float v) { return offY + v * scale; };
    const float sx = px(startX);
    const float sy = py(startY);
    const float tx = px(0.f);
    const float ty = py(0.f);
    // A faint straight line from start to target shows how far the path bends.
    c.line(sx, sy, tx, ty, kBorderStrong, 1.f);
    for (size_t i = 1; i < path.size(); ++i) {
        c.line(px(path[i - 1].x), py(path[i - 1].y), px(path[i].x), py(path[i].y),
            kAccent, 2.f);
    }
    // Start mark: a small crosshair where the aim begins.
    c.line(sx - 5.f, sy, sx + 5.f, sy, kMuted, 1.5f);
    c.line(sx, sy - 5.f, sx, sy + 5.f, kMuted, 1.5f);
    c.text(sx - 4.f, (sy + 18.f <= plotY + plotH) ? sy + 8.f : sy - 18.f, 11.f, "start", kDim);
    // Target mark: a ring and four ticks, like the target marker.
    c.circle(tx, ty, 6.f, kAccent, false);
    c.line(tx - 10.f, ty, tx - 6.f, ty, kAccent, 1.5f);
    c.line(tx + 6.f, ty, tx + 10.f, ty, kAccent, 1.5f);
    c.line(tx, ty - 10.f, tx, ty - 6.f, kAccent, 1.5f);
    c.line(tx, ty + 6.f, tx, ty + 10.f, kAccent, 1.5f);
    c.circle(tx, ty, 1.6f, kAccent);
    c.text(tx - textWidth("target", 11.f) * 0.5f,
        (ty - 24.f >= plotY) ? ty - 24.f : ty + 12.f, 11.f, "target", kDim);
    // One line names the settings that shape the path.
    char part[96]{};
    std::string summary;
    if (app::gSet.aimSpring.load()) {
        std::snprintf(part, sizeof(part), "spring on · settle %d ms · damping %d%%",
            app::gSet.aimSettle.load(), app::gSet.aimDamping.load());
    } else {
        static const char* const easeNames[] = { "ease off", "ease in", "ease out", "ease in-out" };
        const int ease = std::clamp(app::gSet.aimEase.load(), 0, 3);
        std::snprintf(part, sizeof(part), "%s · curve %d%% · strength %d%%",
            easeNames[ease], app::gSet.aimCurve.load(), app::gSet.aimStrength.load());
    }
    summary = part;
    const int speed = app::gSet.aimSpeed.load();
    if (speed > 0) {
        std::snprintf(part, sizeof(part), " · %d px/s", speed);
        summary += part;
    } else if (!app::gSet.aimSpring.load()) {
        summary += " · no speed cap";
    }
    c.text(x + 13.f, y + h - 18.f, 12.f, elide(summary, 12.f, w - 26.f).c_str(), kDim);
}

void pageHuman(Canvas& c, Host& host, State& state)
{
    static const char* const eases[] = { "off", "in", "out", "in-out" };
    Card ease = card(c, 178.f, 122.f, 374.f, 2.f, "ease", 9,
        "shape the aim step like a human flick", false, 24.f);
    Card easeCard = ease;
    easeCard.rowY = ease.rowY;
    c.text(ease.x + 13.f, easeCard.rowY + 8.f, 15.f, "ease curve", kText);
    int aimEase = app::gSet.aimEase.load();
    if (segment(c, easeCard, eases, 4, aimEase, 236.f, ease.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.aimEase = aimEase;
    float boneBlend = static_cast<float>(app::gSet.boneBlend.load());
    sliderRow(c, ease, 1.f, "bone blend", boneBlend,
        static_cast<float>(app::limits::boneBlendMin),
        static_cast<float>(app::limits::boneBlendMax), " ms", 0);
    app::gSet.boneBlend = static_cast<int>(std::lround(boneBlend));

    Card precision = card(c, 178.f, ease.y + ease.h + 8.f, 374.f, 3.f, "precision", 9,
        "hold the key to shrink the fov", false, 24.f);
    bool pressed = false;
    keyChip(c, precision, 0.f, "precision key", keys::label(app::gSet.precisionKey.load()),
        host.captureSlot() == 12, pressed, 24.f);
    if (pressed) { host.startKeyCapture(12); state.status = "press a key for precision fov"; }
    float precisionFov = static_cast<float>(app::gSet.precisionFov.load());
    sliderRow(c, precision, 1.f, "precision fov", precisionFov,
        static_cast<float>(app::limits::precisionFovMin),
        static_cast<float>(app::limits::precisionFovMax), " px", 0);
    app::gSet.precisionFov = static_cast<int>(std::lround(precisionFov));
    float closeLock = static_cast<float>(app::gSet.closeLock.load());
    sliderRow(c, precision, 2.f, "close lock", closeLock,
        static_cast<float>(app::limits::closeLockMin),
        static_cast<float>(app::limits::closeLockMax), " m", 0);
    app::gSet.closeLock = static_cast<int>(std::lround(closeLock));

    Card keysCard = card(c, 178.f, precision.y + precision.h + 8.f, 374.f, 2.f, "keys", 4,
        "a second aim and trigger key", false, 24.f);
    keyChip(c, keysCard, 0.f, "aim key 2", keys::label(app::gSet.aimKey2.load()),
        host.captureSlot() == 13, pressed, 24.f);
    if (pressed) { host.startKeyCapture(13); state.status = "press a key for the second aim key"; }
    keyChip(c, keysCard, 1.f, "trigger key 2", keys::label(app::gSet.triggerKey2.load()),
        host.captureSlot() == 14, pressed, 24.f);
    if (pressed) { host.startKeyCapture(14); state.status = "press a key for the second trigger key"; }
    // 1.66.0: live aim path preview under the cards. It is 120 px tall, so
    // the panel ends at 590, above the status toast.
    aimPathPreview(c, 178.f, keysCard.y + keysCard.h + 8.f, 374.f, 120.f);
}

// 1.65.0: lock page. Aim once, lock one, mouse blend, loss grace, max speed,
// aim time, hide unfocused and the active list. Advanced mode only.
void pageLock(Canvas& c)
{
    static const char* corners[] = { "top", "bottom" };
    static const char* sides[] = { "left", "right" };
    // 1.65.0: rows are 24 px, so the three cards end at 270, 378 and 534,
    // above the status toast.
    Card hold = card(c, 178.f, 122.f, 374.f, 4.f, "hold", 1,
        "one pull, one target, one hand", false, 24.f);
    bool aimOnce = app::gSet.aimOnce.load();
    toggleRow(c, hold, 0.f, "aim once", aimOnce);
    app::gSet.aimOnce = aimOnce;
    bool lockOne = app::gSet.lockOne.load();
    toggleRow(c, hold, 1.f, "lock one", lockOne);
    app::gSet.lockOne = lockOne;
    bool mouseBlend = app::gSet.mouseBlend.load();
    toggleRow(c, hold, 2.f, "mouse blend", mouseBlend);
    app::gSet.mouseBlend = mouseBlend;
    float lossGrace = static_cast<float>(app::gSet.lossGrace.load());
    sliderRow(c, hold, 3.f, "loss grace", lossGrace,
        static_cast<float>(app::limits::lossGraceMin),
        static_cast<float>(app::limits::lossGraceMax), " ms", 0);
    app::gSet.lossGrace = static_cast<int>(std::lround(lossGrace));

    Card limit = card(c, 178.f, hold.y + hold.h + 8.f, 374.f, 2.f, "limit", 9,
        "cap the step and the press", false, 24.f);
    float aimSpeed = static_cast<float>(app::gSet.aimSpeed.load());
    sliderRow(c, limit, 0.f, "max speed", aimSpeed,
        static_cast<float>(app::limits::aimSpeedMin),
        static_cast<float>(app::limits::aimSpeedMax), " px/s", 0);
    app::gSet.aimSpeed = static_cast<int>(std::lround(aimSpeed));
    float aimTime = static_cast<float>(app::gSet.aimTime.load());
    sliderRow(c, limit, 1.f, "aim time", aimTime,
        static_cast<float>(app::limits::aimTimeMin),
        static_cast<float>(app::limits::aimTimeMax), " ms", 0);
    app::gSet.aimTime = static_cast<int>(std::lround(aimTime));

    Card overlay = card(c, 178.f, limit.y + limit.h + 8.f, 374.f, 4.f, "overlay", 13,
        "hide and list", false, 24.f);
    bool hideUnfocused = app::gSet.hideUnfocused.load();
    toggleRow(c, overlay, 0.f, "hide unfocused", hideUnfocused);
    app::gSet.hideUnfocused = hideUnfocused;
    bool activeList = app::gSet.activeList.load();
    toggleRow(c, overlay, 1.f, "active list", activeList);
    app::gSet.activeList = activeList;
    Card cornerCard = overlay;
    cornerCard.rowY = overlay.rowY + 2.f * overlay.rowH;
    c.text(overlay.x + 13.f, cornerCard.rowY + 8.f, 15.f, "list corner", kText);
    int corner = app::gSet.activeCorner.load() >= 2 ? 1 : 0;
    if (segment(c, cornerCard, corners, 2, corner, 236.f, overlay.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.activeCorner = (app::gSet.activeCorner.load() % 2) + corner * 2;
    Card sideCard = overlay;
    sideCard.rowY = overlay.rowY + 3.f * overlay.rowH;
    c.text(overlay.x + 13.f, sideCard.rowY + 8.f, 15.f, "list side", kText);
    int side = app::gSet.activeCorner.load() % 2;
    if (segment(c, sideCard, sides, 2, side, 236.f, overlay.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.activeCorner = (app::gSet.activeCorner.load() / 2) * 2 + side;
}

// 1.67.0: feedback page. Hit marker, damage numbers and session stats. Rows
// are 24 px, so the three cards end at 270, 426 and 582.
void pageFeedback(Canvas& c, Host& host, State& state)
{
    static const char* hitStyles[] = { "x", "cross", "ring" };
    static const char* damageColors[] = { "white", "red", "green", "cyan", "gold" };
    static const char* corners[] = { "top", "bottom" };
    static const char* sides[] = { "left", "right" };

    Card hit = card(c, 178.f, 122.f, 374.f, 4.f, "hit marker", 8,
        "a short mark at the crosshair", false, 24.f);
    bool hitMarker = app::gSet.hitMarker.load();
    toggleRow(c, hit, 0.f, "hit marker", hitMarker);
    app::gSet.hitMarker = hitMarker;
    Card styleCard = hit;
    styleCard.rowY = hit.rowY + 1.f * hit.rowH;
    c.text(hit.x + 13.f, styleCard.rowY + 8.f, 15.f, "hit style", kText);
    int style = wraith::clampHitMarkerStyle(app::gSet.hitMarkerStyle.load());
    if (segment(c, styleCard, hitStyles, 3, style, 236.f, hit.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.hitMarkerStyle = style;
    float hitSize = static_cast<float>(app::gSet.hitMarkerSize.load());
    sliderRow(c, hit, 2.f, "hit size", hitSize,
        static_cast<float>(app::limits::hitMarkerSizeMin),
        static_cast<float>(app::limits::hitMarkerSizeMax), " px", 0);
    app::gSet.hitMarkerSize = static_cast<int>(std::lround(hitSize));
    float hitTime = static_cast<float>(app::gSet.hitMarkerTime.load());
    sliderRow(c, hit, 3.f, "hit time", hitTime,
        static_cast<float>(app::limits::hitMarkerTimeMin),
        static_cast<float>(app::limits::hitMarkerTimeMax), " ms", 0);
    app::gSet.hitMarkerTime = static_cast<int>(std::lround(hitTime));

    Card damage = card(c, 178.f, hit.y + hit.h + 8.f, 374.f, 4.f, "damage numbers", 11,
        "the health drop near the enemy", false, 24.f);
    bool damageNumbers = app::gSet.damageNumbers.load();
    toggleRow(c, damage, 0.f, "damage numbers", damageNumbers);
    app::gSet.damageNumbers = damageNumbers;
    float damageSize = static_cast<float>(app::gSet.damageSize.load());
    sliderRow(c, damage, 1.f, "damage size", damageSize,
        static_cast<float>(app::limits::damageSizeMin),
        static_cast<float>(app::limits::damageSizeMax), " px", 0);
    app::gSet.damageSize = static_cast<int>(std::lround(damageSize));
    float damageTime = static_cast<float>(app::gSet.damageTime.load());
    sliderRow(c, damage, 2.f, "damage time", damageTime,
        static_cast<float>(app::limits::damageTimeMin),
        static_cast<float>(app::limits::damageTimeMax), " ms", 0);
    app::gSet.damageTime = static_cast<int>(std::lround(damageTime));
    Card colorCard = damage;
    colorCard.rowY = damage.rowY + 3.f * damage.rowH;
    c.text(damage.x + 13.f, colorCard.rowY + 8.f, 15.f, "damage color", kText);
    int color = wraith::clampDamageColor(app::gSet.damageColor.load());
    if (segment(c, colorCard, damageColors, 5, color, 236.f, damage.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.damageColor = color;

    Card session = card(c, 178.f, damage.y + damage.h + 8.f, 374.f, 4.f, "session", 15,
        "hits, damage, downs and shots", false, 24.f);
    bool sessionStats = app::gSet.sessionStats.load();
    toggleRow(c, session, 0.f, "session stats", sessionStats);
    app::gSet.sessionStats = sessionStats;
    Card cornerTop = session;
    cornerTop.rowY = session.rowY + 1.f * session.rowH;
    c.text(session.x + 13.f, cornerTop.rowY + 8.f, 15.f, "session corner", kText);
    int top = app::gSet.sessionCorner.load() >= 2 ? 1 : 0;
    if (segment(c, cornerTop, corners, 2, top, 114.f, session.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.sessionCorner = (app::gSet.sessionCorner.load() % 2) + top * 2;
    Card cornerSide = session;
    cornerSide.rowY = session.rowY + 1.f * session.rowH;
    int side = app::gSet.sessionCorner.load() % 2;
    if (segment(c, cornerSide, sides, 2, side, 114.f, session.x + 13.f + 112.f + 114.f + 8.f,
            13.f, 24.f))
        app::gSet.sessionCorner = (app::gSet.sessionCorner.load() / 2) * 2 + side;
    bool downAlert = app::gSet.downAlert.load();
    toggleRow(c, session, 2.f, "down alert", downAlert);
    app::gSet.downAlert = downAlert;
    if (ghostButton(c, session.x + 13.f, session.rowY + 3.f * session.rowH + 1.f, 348.f, 22.f,
            "reset stats"))
        state.status = host.resetSession();
}

// 1.68.0: low health alerts, hit look and the session panel look.
void pageAlerts(Canvas& c, Host& host, State& state)
{
    static const char* alertColors[] = { "red", "amber", "white", "cyan" };
    static const char* hitColors[] = { "white", "red", "green", "cyan", "gold" };

    Card low = card(c, 178.f, 122.f, 374.f, 4.f, "low hp", 30,
        "a warning when your health drops", false, 24.f);
    float hpAlert = static_cast<float>(app::gSet.selfHpAlert.load());
    sliderRow(c, low, 0.f, "self hp alert", hpAlert,
        static_cast<float>(app::limits::selfHpAlertMin),
        static_cast<float>(app::limits::selfHpAlertMax), " %", 0);
    app::gSet.selfHpAlert = wraith::clampSelfHpAlert(static_cast<int>(std::lround(hpAlert)));
    bool alertFrame = app::gSet.alertFrame.load();
    toggleRow(c, low, 1.f, "alert frame", alertFrame);
    app::gSet.alertFrame = alertFrame;
    bool alertPill = app::gSet.alertPill.load();
    toggleRow(c, low, 2.f, "alert pill", alertPill);
    app::gSet.alertPill = alertPill;
    Card alertColorCard = low;
    alertColorCard.rowY = low.rowY + 3.f * low.rowH;
    c.text(low.x + 13.f, alertColorCard.rowY + 8.f, 15.f, "alert color", kText);
    int alertColor = wraith::clampAlertColor(app::gSet.alertColor.load());
    if (segment(c, alertColorCard, alertColors, 4, alertColor, 236.f,
            low.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.alertColor = alertColor;

    Card hit = card(c, 178.f, low.y + low.h + 8.f, 374.f, 4.f, "hit look", 8,
        "color and fade for hit feedback", false, 24.f);
    Card hitColorCard = hit;
    hitColorCard.rowY = hit.rowY;
    c.text(hit.x + 13.f, hitColorCard.rowY + 8.f, 15.f, "hit color", kText);
    int hitColor = wraith::clampHitColor(app::gSet.hitColor.load());
    if (segment(c, hitColorCard, hitColors, 5, hitColor, 236.f,
            hit.x + 13.f + 112.f, 13.f, 24.f))
        app::gSet.hitColor = hitColor;
    float fadeStart = static_cast<float>(app::gSet.feedbackFade.load());
    sliderRow(c, hit, 1.f, "fade start", fadeStart,
        static_cast<float>(app::limits::feedbackFadeMin),
        static_cast<float>(app::limits::feedbackFadeMax), " %", 0);
    app::gSet.feedbackFade = wraith::clampFeedbackFade(static_cast<int>(std::lround(fadeStart)));
    float damageRise = static_cast<float>(app::gSet.damageRise.load());
    sliderRow(c, hit, 2.f, "damage rise", damageRise,
        static_cast<float>(app::limits::damageRiseMin),
        static_cast<float>(app::limits::damageRiseMax), " px", 0);
    app::gSet.damageRise = wraith::clampDamageRise(static_cast<int>(std::lround(damageRise)));
    bool feedbackOutline = app::gSet.feedbackOutline.load();
    toggleRow(c, hit, 3.f, "feedback outline", feedbackOutline);
    app::gSet.feedbackOutline = feedbackOutline;

    Card session = card(c, 178.f, hit.y + hit.h + 8.f, 374.f, 4.f, "session", 15,
        "reset key, clock and panel look", false, 24.f);
    bool pressed = false;
    keyChip(c, session, 0.f, "reset key", keys::label(app::gSet.resetKey.load()),
        host.captureSlot() == 15, pressed, 24.f);
    if (pressed) { host.startKeyCapture(15); state.status = "press a key for reset stats"; }
    bool sessionClock = app::gSet.sessionClock.load();
    toggleRow(c, session, 1.f, "session clock", sessionClock);
    app::gSet.sessionClock = sessionClock;
    float sessionOpacity = static_cast<float>(app::gSet.sessionOpacity.load());
    sliderRow(c, session, 2.f, "session opacity", sessionOpacity,
        static_cast<float>(app::limits::sessionOpacityMin),
        static_cast<float>(app::limits::sessionOpacityMax), " %", 0);
    app::gSet.sessionOpacity =
        wraith::clampSessionOpacity(static_cast<int>(std::lround(sessionOpacity)));
    float sessionScale = static_cast<float>(app::gSet.sessionScale.load());
    sliderRow(c, session, 3.f, "session scale", sessionScale,
        static_cast<float>(app::limits::sessionScaleMin),
        static_cast<float>(app::limits::sessionScaleMax), " %", 0);
    app::gSet.sessionScale = wraith::clampSessionScale(static_cast<int>(std::lround(sessionScale)));
}

// 1.43.0: find any row by name and jump to its page. The field takes typed
// letters like the profile name field; the list shows the first ten matches.
// 1.45.0: a star on every row pins it; pinned rows show first when the field
// is empty.
void pageSearch(Canvas& c, Host& host, State& state)
{
    if (!state.favoritesLoaded) {
        state.favorites = host.favorites();
        state.favoritesLoaded = true;
    }
    Card find = card(c, 178.f, 122.f, 374.f, 1.f, "find a setting", 19, "type a few letters",
        false, 28.f);
    const draw::Rect field{ find.x + 13.f, find.rowY + 3.f, 348.f, 28.f };
    const bool hotField = c.hot(field);
    c.rect(field.x, field.y, field.w, field.h, 7.f, kSurface,
        state.searchEdit ? kAccent : (hotField ? kBorderStrong : kBorder),
        state.searchEdit ? 1.5f : 1.f);
    const bool empty = state.searchQuery.empty();
    c.text(field.x + 10.f, field.y + 5.f, 15.f,
        empty ? "type a row name" : state.searchQuery.c_str(), empty ? kDim : kText);
    if (c.clicked(field)) state.searchEdit = true;
    bool changed = false;
    if (state.searchEdit) {
        for (char ch : c.input().typed) {
            if (state.searchQuery.size() >= 24) break;
            const bool letter = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
            const bool digit = ch >= '0' && ch <= '9';
            if (!letter && !digit && ch != ' ' && ch != '-') continue;
            state.searchQuery.push_back(ch >= 'A' && ch <= 'Z'
                ? static_cast<char>(ch - 'A' + 'a') : ch);
            changed = true;
        }
        if (c.input().backspace && !state.searchQuery.empty()) {
            state.searchQuery.pop_back();
            changed = true;
        }
    }
    if (changed) state.searchPick = 0;
    const std::vector<SearchHit> hits = searchRows(state.searchQuery, state.favorites);
    const int shown = static_cast<int>(hits.size() > 10 ? 10 : hits.size());
    Card list = card(c, 178.f, find.y + find.h + 8.f, 374.f,
        static_cast<float>(shown > 0 ? shown : 1), "results", -1, nullptr, true, 28.f);
    if (shown == 0) {
        state.searchPick = 0;
        cardNote(c, list, empty ? "type a few letters to find a row" : "no row matches");
        return;
    }
    // 1.44.0: the up and down keys pick a row; Enter opens the picked row.
    if (state.searchPick < 0) state.searchPick = 0;
    if (state.searchPick >= shown) state.searchPick = shown - 1;
    if (c.input().arrowDown) state.searchPick = (state.searchPick + 1) % shown;
    if (c.input().arrowUp) state.searchPick = (state.searchPick + shown - 1) % shown;
    for (int i = 0; i < shown; ++i) {
        const SearchHit& hit = hits[static_cast<size_t>(i)];
        const float y = list.rowY + static_cast<float>(i) * 28.f;
        const draw::Rect rowHit{ list.x, y, list.w, 28.f };
        const draw::Rect pinHit{ list.x + list.w - 13.f - 24.f, y + 3.f, 24.f, 22.f };
        const bool picked = i == state.searchPick;
        const bool pinned = isPinned(state.favorites, hit.name);
        if (picked || c.hot(rowHit))
            c.rect(rowHit.x + 4.f, rowHit.y + 1.f, rowHit.w - 8.f, rowHit.h - 2.f, 6.f, kHover);
        if (picked) c.rect(rowHit.x + 4.f, rowHit.y + 6.f, 2.f, 16.f, 1.f, kAccent);
        c.text(list.x + 13.f, y + 7.f, 15.f, hit.name.c_str(), kText);
        const char* pageName = kPages[hit.page];
        const float pw = textWidth(pageName, 13.f);
        c.text(list.x + list.w - 13.f - 28.f - pw, y + 8.f, 13.f, pageName, kDim);
        if (c.hot(pinHit)) c.rect(pinHit.x, pinHit.y, pinHit.w, pinHit.h, 5.f, kHover);
        iconStar(c, pinHit.x + 12.f, pinHit.y + 11.f, 6.f,
            pinned ? kAccent : (c.hot(pinHit) ? kText : kDim), pinned);
        rowLine(c, list, y);
        if (c.clicked(pinHit)) {
            state.status = host.toggleFavorite(hit.name);
            state.favorites = host.favorites();
            return;
        }
        if (c.clicked(rowHit)) {
            state.page = hit.page;
            state.searchEdit = false;
            // 1.47.0: highlight the row on its own page for a moment.
            state.highlightRow = hit.name;
            state.highlightTime = host.animationTime();
            state.status = std::string("opened ") + pageName;
            return;
        }
    }
    if (c.input().enter) {
        const SearchHit& pick = hits[static_cast<size_t>(state.searchPick)];
        state.page = pick.page;
        state.searchEdit = false;
        state.highlightRow = pick.name;
        state.highlightTime = host.animationTime();
        state.status = std::string("opened ") + kPages[pick.page];
        return;
    }
    if (empty && !state.favorites.empty()) {
        cardNote(c, list, "pinned rows show first; click a star to pin or unpin");
    } else if (hits.size() > 10) {
        char note[64]{};
        std::snprintf(note, sizeof(note), "showing 10 of %zu rows", hits.size());
        cardNote(c, list, note);
    } else {
        cardNote(c, list, "up/down picks a row; click or Enter opens it");
    }
}

void pagePatches(Canvas& c, Host& host, State& state)
{
    const float y = 122.f;
    if (accentButton(c, 178.f, y, 104.f, 30.f, "rescan"))
        state.status = host.rescan();
    if (ghostButton(c, 290.f, y, 104.f, 30.f, "restore all"))
        state.status = host.restoreAll();
    c.text(178.f, y + 38.f, 13.f, "byte verified before every write", kDim);

    const float cardY = y + 58.f;
    Card table = card(c, 178.f, cardY, 374.f, static_cast<float>(host.patchCount()),
        "patch table", 3, nullptr, true);
    if (host.patchCount() == 0) cardNote(c, table, "no patches in offsets.json");
    // One band per patch row. A click at a shared edge belongs to the lower
    // row only, so one click cannot toggle two patches at 100% or 150%.
    std::vector<RowBand> bands;
    bands.reserve(host.patchCount());
    for (std::size_t i = 0; i < host.patchCount(); ++i)
        bands.push_back(RowBand{ table.rowY + static_cast<float>(i) * 34.f, 34.f });
    const int picked = rowAt(bands.data(), static_cast<int>(bands.size()),
        c.input().mouseY, c.scale());

    for (std::size_t i = 0; i < host.patchCount(); ++i) {
        const PatchRow row = host.patch(i);
        const float ry = table.rowY + static_cast<float>(i) * 34.f;
        c.text(table.x + 13.f, ry + 8.f, 15.f, row.name, row.canToggle ? kText : kMuted);
        const char* status = row.state == 2 ? "refused" : row.state == 1 ? "applied" : row.status.c_str();
        c.text(table.x + 13.f + 150.f, ry + 8.f, 15.f, status,
            row.state == 2 ? kDanger : row.state == 1 ? kSuccess : kDim);
        const draw::Rect rowHit{ table.x, ry, table.w, 34.f };
        if (c.hot(rowHit)) c.rect(rowHit.x, rowHit.y, rowHit.w, rowHit.h, 4.f, kHover);
        const draw::Rect hit{ table.x + table.w - 13.f - 38.f, ry + 6.5f, 38.f, 21.f };
        const bool pressed = c.clicked(rowHit) && picked == static_cast<int>(i) && row.canToggle;
        const bool on = row.enabled;
        c.rect(hit.x, hit.y, hit.w, hit.h, 10.5f, on ? kAccent : kTrack,
            on ? kAccentLine : kBorder, 1.f);
        c.circle(hit.x + 10.5f + (pressed ? 17.f : (on ? 17.f : 0.f)), hit.y + 10.5f, 7.f,
            on ? kOnAccent : kMuted);
        rowLine(c, table, ry);
        if (pressed) state.status = host.togglePatch(i, !on);
    }

    if (host.patchCount() > 0) {
        char applied[64]{};
        std::snprintf(applied, sizeof(applied), "%zu of %zu patches applied",
            host.appliedPatches(), host.patchCount());
        const float summaryY = table.y + table.h + 12.f;
        c.text(178.f, summaryY, 13.f, applied, kDim);
        const float barX = 178.f + textWidth(applied, 13.f) + 12.f;
        const float barW = 374.f - (barX - 178.f);
        const float ratio = std::clamp(static_cast<float>(host.appliedPatches())
            / static_cast<float>(host.patchCount()), 0.f, 1.f);
        c.rect(barX, summaryY + 3.f, barW, 5.f, 2.5f, kSurface, kBorder, 1.f);
        c.rect(barX, summaryY + 3.f, barW * ratio, 5.f, 2.5f, kSuccess);
    }
}

void pageConfig(Canvas& c, Host& host, State& state)
{
    // 1.32.0: five keys (panic hide added). The note moved into the card hint
    // so the appearance card still ends at 594, above the status toast.
    // 1.49.0: the block key is the sixth chip; rows are 27 px high, so the
    // keys card ends at 336 and the appearance card at 566.
    Card keys = card(c, 178.f, 122.f, 374.f, 6.f, "keys", 4, "click a chip, then press a key",
        false, 27.f);
    bool pressed = false;
    keyChip(c, keys, 0.f, "menu key", keys::label(app::gSet.menuKey.load()),
        host.captureSlot() == 0, pressed, 27.f);
    if (pressed) { host.startKeyCapture(0); state.status = "press a key for the menu"; }
    keyChip(c, keys, 1.f, "aim key", keys::label(app::gSet.aimKey.load()),
        host.captureSlot() == 1, pressed, 27.f);
    if (pressed) { host.startKeyCapture(1); state.status = "press a key for aim"; }
    keyChip(c, keys, 2.f, "trigger key", keys::label(app::gSet.triggerKey.load()),
        host.captureSlot() == 2, pressed, 27.f);
    if (pressed) { host.startKeyCapture(2); state.status = "press a key for trigger"; }
    keyChip(c, keys, 3.f, "overlay key", keys::label(app::gSet.overlayKey.load()),
        host.captureSlot() == 3, pressed, 27.f);
    if (pressed) { host.startKeyCapture(3); state.status = "press a key for the overlay toggle"; }
    keyChip(c, keys, 4.f, "panic key", keys::label(app::gSet.panicKey.load()),
        host.captureSlot() == 4, pressed, 27.f);
    if (pressed) { host.startKeyCapture(4); state.status = "press a key for panic hide"; }
    keyChip(c, keys, 5.f, "block key", keys::label(app::gSet.blockKey.load()),
        host.captureSlot() == 5, pressed, 27.f);
    if (pressed) { host.startKeyCapture(5); state.status = "press a key for the trigger block"; }

    Card save = card(c, 178.f, keys.y + keys.h + 8.f, 374.f, simpleMode() ? 4.f : 5.f,
        "appearance", 5, simpleMode() ? nullptr : "copy, paste and reload", !simpleMode());
    bool dark = app::gSet.dark.load();
    if (toggleRow(c, save, 0.f, "dark theme", dark)) {
        app::gSet.dark = dark;
        applyPalette(dark, app::gSet.accent.load(), host.animationTime());
        // The choice has to survive a restart, so the toggle writes the file
        // instead of waiting for the save button.
        state.status = host.save();
    }
    static const char* accents[] = { "carbon", "amber", "lime", "sky", "rose", "rgb" };
    int mode = app::gSet.accent.load();
    valueRow(c, save, 1.f, "accent", accent::name(mode), kAccent);
    Card accentCard = save;
    accentCard.rowY = save.rowY + 2.f * 34.f;
    if (segment(c, accentCard, accents, accent::count, mode, 348.f)) {
        app::gSet.accent = mode;
        applyPalette(dark, mode, host.animationTime());
        state.status = host.save();
    }
    if (accentButton(c, save.x + 13.f, save.rowY + 3.f * 34.f + 2.f, 132.f, 28.f, "save settings"))
        state.status = host.save();
    if (ghostButton(c, save.x + 13.f + 144.f, save.rowY + 3.f * 34.f + 2.f, 168.f, 28.f, "save highlight clip"))
        state.status = host.saveClip();
    if (simpleMode()) return;
    if (ghostButton(c, save.x + 13.f, save.rowY + 4.f * 34.f + 2.f, 170.f, 28.f, "export config"))
        state.status = host.exportConfig();
    if (ghostButton(c, save.x + 13.f + 178.f, save.rowY + 4.f * 34.f + 2.f, 170.f, 28.f, "import config"))
        state.status = host.importConfig();
    // 1.51.0: copy and paste share the config as text through the clipboard.
    // 1.52.0: reload reads settings.json again, so an edited file or a
    // copied config lands without a restart. Three buttons share the row.
    if (ghostButton(c, save.x + 13.f, save.noteY - 2.f, 112.f, 24.f, "copy config"))
        state.status = host.copyConfig();
    if (ghostButton(c, save.x + 13.f + 118.f, save.noteY - 2.f, 112.f, 24.f, "paste config"))
        state.status = host.pasteConfig();
    if (ghostButton(c, save.x + 13.f + 236.f, save.noteY - 2.f, 112.f, 24.f, "reload config"))
        state.status = host.reloadConfig();
}

void pageInfo(Canvas& c, Host& host, State& state)
{
    Card info = card(c, 178.f, 122.f, 374.f, 9.f, "process", 5);
    char buffer[96]{};
    std::snprintf(buffer, sizeof(buffer), "%lu", host.pid());
    valueRow(c, info, 0.f, "pid", buffer, kText);
    valueRow(c, info, 1.f, "module", host.moduleName().c_str(), kText);
    std::snprintf(buffer, sizeof(buffer), "0x%llX", static_cast<unsigned long long>(host.base()));
    valueRow(c, info, 2.f, "base", buffer, kText);
    std::snprintf(buffer, sizeof(buffer), "0x%llX", static_cast<unsigned long long>(host.staticBlock()));
    valueRow(c, info, 3.f, "static block", buffer, kText);
    std::snprintf(buffer, sizeof(buffer), "0x%llX", static_cast<unsigned long long>(host.localPlayer()));
    valueRow(c, info, 4.f, "local player", buffer, kText);
    std::snprintf(buffer, sizeof(buffer), "%zu", host.playerCount());
    valueRow(c, info, 5.f, "players", buffer, host.playerCount() ? kLive : kDim);
    valueRow(c, info, 6.f, "camera", host.cameraMatrix() ? "matrix" : "transform fallback",
        host.cameraMatrix() ? kLive : kWarning);
    std::snprintf(buffer, sizeof(buffer), "0x%llX",
        static_cast<unsigned long long>(host.aimTarget()));
    valueRow(c, info, 7.f, "aim target", buffer,
        host.aimTarget() ? kAccent : kDim);
    std::snprintf(buffer, sizeof(buffer), "%zu / %zu", host.appliedPatches(), host.patchCount());
    valueRow(c, info, 8.f, "patches", buffer, kText);

    if (ghostButton(c, info.x + 13.f, info.y + info.h + 10.f, 120.f, 30.f, "quit overlay"))
        host.quit();
    // 1.38.0: reset every setting to its default. The first click arms the
    // button, the second click resets, so one click never clears the config.
    const draw::Rect reset = layout::reset();
    const char* resetLabel = state.resetArmed ? "click again to reset" : "reset settings";
    if (ghostButton(c, reset.x, reset.y, reset.w, reset.h, resetLabel)) {
        if (state.resetArmed) {
            state.status = host.resetSettings();
            state.resetArmed = false;
            applyPalette(app::gSet.dark.load(), app::gSet.accent.load(), host.animationTime());
        } else {
            state.resetArmed = true;
            state.status = "click reset again to clear every setting";
        }
    }
    // 1.51.0: copy a short report for a bug report.
    if (ghostButton(c, info.x + 13.f, info.y + info.h + 48.f, 170.f, 28.f, "copy report")) {
        char report[512]{};
        std::snprintf(report, sizeof(report),
            "combat-wraith %s\npid %lu module %s\nbase 0x%llX static 0x%llX\n"
            "local 0x%llX aim 0x%llX\nplayers %zu camera %s\npatches %zu/%zu",
            WRAITH_VERSION, host.pid(), host.moduleName().c_str(),
            static_cast<unsigned long long>(host.base()),
            static_cast<unsigned long long>(host.staticBlock()),
            static_cast<unsigned long long>(host.localPlayer()),
            static_cast<unsigned long long>(host.aimTarget()),
            host.playerCount(), host.cameraMatrix() ? "matrix" : "transform",
            host.appliedPatches(), host.patchCount());
        state.status = host.copyText(report);
    }
    c.text(info.x + 13.f + 178.f, info.y + info.h + 56.f, 13.f, "version and process state", kDim);
    // 1.69.0: the repo agent one-line row: last decision, hit rate and blocks.
    // The elision counts display bytes and never cuts the two-byte middle dot.
    std::string agentText = host.agentLine();
    const std::size_t agentFits = static_cast<std::size_t>((374.f - 24.f) / (11.f * 0.51f));
    if (agentText.size() > agentFits) {
        std::size_t cut = agentFits > 3 ? agentFits - 3 : agentFits;
        while (cut > 0 && (static_cast<unsigned char>(agentText[cut]) & 0xC0) == 0x80) --cut;
        agentText = agentText.substr(0, cut) + "...";
    }
    c.rect(178.f, 562.f, 374.f, 26.f, 8.f, kSurface, kBorder, 1.f);
    c.rect(186.f, 571.f, 3.f, 8.f, 1.5f, kAccent);
    c.text(196.f, 569.f, 11.f, agentText.c_str(), kMuted);
}

void pageUpdate(Canvas& c, Host& host, State& state)
{
    const wraith::update::Info info = host.updateInfo();
    const bool offer = wraith::update::hasVerifiedDownloadOffer(info);
    const bool staged = wraith::update::hasStagedUpdate(info);
    const bool applying = info.apply == "applying";

    Card release = card(c, 178.f, 122.f, 374.f, 4.f, "release", 6, nullptr, true);
    valueRow(c, release, 0.f, "installed", WRAITH_VERSION, kText);
    const std::string latest = info.latest.empty() ? "unknown" : info.latest;
    valueRow(c, release, 1.f, "latest", latest.c_str(), info.latest.empty() ? kDim : kText);

    const std::string verdict = wraith::update::statusText(info);
    draw::Color tint = kDim;
    if (info.checking) tint = kMuted;
    else if (info.status == wraith::update::Status::Current) tint = kSuccess;
    else if (info.status == wraith::update::Status::Available) tint = kWarning;
    // 1.33.0: the status is a pill with a dot, so the state reads at a glance.
    badgeRow(c, release, 2.f, "status", verdict.c_str(), tint);

    const std::string pageUrl = info.releaseUrl.empty()
        ? std::string(wraith::update::kReleasePage) : info.releaseUrl;
    valueRow(c, release, 3.f, "release page", elide(pageUrl, 15.f, 240.f).c_str(),
        info.status == wraith::update::Status::Unknown ? kDim : kMuted);

    std::string note = "this build is the newest release";
    if (info.checking) note = "asking api.github.com, 8 s budget";
    else if (applying) note = "installing the update; the app restarts now";
    else if (staged) note = "update ready: restart to finish";
    else if (info.status == wraith::update::Status::Available)
        note = "a newer tag exists; the update downloads on its own";
    else if (info.status == wraith::update::Status::Unknown)
        note = info.error.empty() ? "release check failed; the game still runs" : info.error;
    // The release body carries the short changelog: show its first bullets
    // only when a newer release truly exists. Up to date, checking or a failed
    // check shows no changelog line.
    if (!info.checking && !staged && !applying
        && info.status == wraith::update::Status::Available && !info.notes.empty()) {
        note = "what's new · " + info.notes;
    }
    cardNote(c, release, elide(note, 13.f, 348.f).c_str());

    const float rowY = release.y + release.h + 10.f;
    const draw::Rect check = layout::releaseCheck();
    if (ghostButton(c, check.x, check.y, check.w, check.h, "Check now")) {
        state.status = host.refreshUpdate() ? "checking releases" : "release check already running";
    }
    const draw::Rect open = layout::releaseOpen();
    if (ghostButton(c, open.x, open.y, open.w, open.h, "Open release page")) {
        host.openReleasePage();
        state.status = "release page opened in the browser";
    }

    const float actionY = rowY + 40.f;
    if (offer) {
        const bool busy = info.download == "downloading" || info.staged == "staging";
        if (busy) {
            c.text(178.f, actionY + 7.f, 13.f,
                info.staged == "staging" ? "unpacking the zip and checking the new exe"
                                         : "downloading the zip, then the sha256 check",
                kMuted);
            // 1.33.0: a moving bar shows the download or unpack step is running.
            const float barY = actionY + 30.f;
            const float barW = 374.f;
            const float segW = barW * 0.3f;
            const float clock = host.animationTime();
            const float t = clock > 0.f ? std::fmod(clock * 0.55f, 1.f) : 0.35f;
            c.rect(178.f, barY, barW, 4.f, 2.f, kTrack);
            c.rect(178.f + (barW - segW) * t, barY, segW, 4.f, 2.f, kAccent);
        } else if (staged) {
            c.text(178.f, actionY + 7.f, 13.f, "the zip is verified and staged", kMuted);
        } else if (accentButton(c, 178.f, actionY, 374.f, 32.f, "Download zip + verify sha256")) {
            state.status = host.downloadUpdate();
        }
        const draw::Rect install = layout::releaseInstall();
        if (staged && !applying) {
            if (accentButton(c, install.x, install.y, install.w, install.h, "Install now and restart")) {
                state.status = host.installUpdate();
            }
        }
        std::string line;
        draw::Color lineTint = kDim;
        if (applying) {
            line = "installing; the app restarts now";
        } else if (info.apply == "failed") {
            line = "install failed: " + info.applyError;
            lineTint = kDanger;
        } else if (staged) {
            line = "ready: " + info.stagedDir;
            lineTint = kSuccess;
        } else if (info.staged == "failed") {
            line = "stage failed: " + info.stagedError;
            lineTint = kDanger;
        } else if (info.download == "verified") {
            line = "verified " + info.downloadAsset;
            lineTint = kSuccess;
        } else if (info.download == "failed") {
            line = "failed: " + info.downloadError;
            lineTint = kDanger;
        } else {
            line = "the zip is checked against SHA256SUMS.txt and the GitHub digest";
        }
        if (!line.empty()) {
            c.text(178.f, actionY + 88.f, 13.f, elide(line, 13.f, 374.f), lineTint);
        }
        c.text(178.f, actionY + 108.f, 13.f,
            elide("the old exe stays as combat-wraith.exe.bak; offsets.json is never touched",
                13.f, 374.f),
            kDim);
    } else {
        c.text(178.f, actionY + 7.f, 13.f,
            info.checking ? "the button waits for the first answer"
                          : "no zip asset with a checksum list to download",
            kDim);
    }

    // 1.33.0: three steps show where the update is: check, verify, install.
    // The dot colour is the state: green done, amber running, red failed, dim waiting.
    {
        enum StepState { stepWaiting, stepActive, stepDone, stepFailed };
        StepState checkState = stepWaiting;
        if (info.checking) checkState = stepActive;
        else if (info.status == wraith::update::Status::Current
            || info.status == wraith::update::Status::Available) checkState = stepDone;
        else checkState = stepFailed;
        StepState verifyState = stepWaiting;
        if (info.download == "failed" || info.staged == "failed") verifyState = stepFailed;
        else if (info.download == "downloading" || info.staged == "staging") verifyState = stepActive;
        else if (info.download == "verified" || info.staged == "ready" || applying) verifyState = stepDone;
        StepState installState = stepWaiting;
        if (info.apply == "failed") installState = stepFailed;
        else if (applying) installState = stepDone;
        else if (info.staged == "ready") installState = stepActive;

        const char* labels[3] = { "1 check", "2 verify", "3 install" };
        const StepState states[3] = { checkState, verifyState, installState };
        const float stripY = 516.f;
        c.rect(178.f, stripY, 374.f, 44.f, 8.f, kCard, kBorder, 1.f);
        const float cell = 374.f / 3.f;
        for (int i = 0; i < 3; ++i) {
            const float x = 178.f + cell * static_cast<float>(i);
            draw::Color dot = kDim;
            draw::Color label = kDim;
            if (states[i] == stepDone) { dot = kSuccess; label = kText; }
            else if (states[i] == stepActive) { dot = kWarning; label = kText; }
            else if (states[i] == stepFailed) { dot = kDanger; label = kDanger; }
            c.circle(x + 18.f, stripY + 22.f, 4.f, dot);
            c.text(x + 28.f, stripY + 13.f, 13.f, labels[i], label);
            if (i > 0) c.line(x, stripY + 10.f, x, stripY + 34.f, kRowLine, 1.f);
        }
    }
}

void pageCrosshair(Canvas& c, float clock)
{
    static const char* styles[] = { "cross", "dot", "circle", "T" };
    static const char* colors[] = { "white", "green", "cyan", "red", "pink", "yellow", "rgb" };
    // 1.30.0: live preview in the header band, right of the title and hint, so
    // every shape slider shows its effect on the same frame.
    crosshairPreview(c, 404.f, 60.f, 148.f, 58.f, clock);
    c.text(411.f, 64.f, 11.f, "preview", kDim);
    // 1.26.0: with the rgb colour armed the card hint names the cycle speed,
    // so the hidden-on-demand control is readable without opening anything.
    // 1.27.0: the hint previews this same frame's click, so arming rgb reads
    // "rgb speed: normal (click rgb)" on the click frame itself.
    const std::string lookHint = crosshairHint(c, 122.f, "drawn over the game");
    Card look = card(c, 178.f, 122.f, 374.f, 3.f, "crosshair", 8, lookHint.c_str());
    bool on = app::gSet.crosshair.load();
    toggleRow(c, look, 0.f, "crosshair", on);
    app::gSet.crosshair = on;
    look.rowY += 34.f;
    int style = app::gSet.crosshairStyle.load();
    if (segment(c, look, styles, xhair::styleCount, style, 348.f)) app::gSet.crosshairStyle = style;
    int tint = app::gSet.crosshairColor.load();
    const int prevTint = tint;
    if (segment(c, look, colors, xhair::colorCount, tint, 348.f)) app::gSet.crosshairColor = tint;
    // 1.26.0: with the rgb colour armed, pressing the rgb cell again turns the
    // hue cycle normal (6 s) -> fast (3 s) -> slow (12 s).
    int rgbSpeed = xhair::clampRgbSpeed(app::gSet.crosshairRgbSpeed.load());
    if (tint == 6 && prevTint == 6 && c.clicked(rgbCellRect(look.y)))
        rgbSpeed = xhair::rgbSpeedNext(rgbSpeed);
    app::gSet.crosshairRgbSpeed = rgbSpeed;

    // 1.25.0: the shape card has nine rows (breathe, outline px, shadow).
    // 1.28.0: the tenth row is opacity; rows are 28 px high (was 30) so the
    // taller card still ends at 620, above the footer hints at 664 px tall.
    Card shapeCard = card(c, 178.f, look.y + look.h + 12.f, 374.f, 10.f, "shape", 4,
        "dot: length is its diameter", false, 28.f);
    float length = app::gSet.crosshairLength.load();
    float gap = app::gSet.crosshairGap.load();
    float thickness = app::gSet.crosshairThickness.load();
    bool dot = app::gSet.crosshairDot.load();
    bool outline = app::gSet.crosshairOutline.load();
    bool breathe = app::gSet.crosshairBreathe.load();
    float edge = static_cast<float>(xhair::clampEdge(app::gSet.crosshairEdge.load()));
    bool shadow = app::gSet.crosshairShadow.load();
    float opacity = static_cast<float>(xhair::clampOpacity(
        static_cast<int>(app::gSet.crosshairOpacity.load() + 0.5f)));
    sliderRow(c, shapeCard, 0.f, "length", length, app::limits::crosshairLengthMin,
        app::limits::crosshairLengthMax, " px", 0);
    sliderRow(c, shapeCard, 1.f, "gap", gap, app::limits::crosshairGapMin,
        app::limits::crosshairGapMax, " px", 0);
    sliderRow(c, shapeCard, 2.f, "thickness", thickness, app::limits::crosshairThicknessMin,
        app::limits::crosshairThicknessMax, " px", 0);
    toggleRow(c, shapeCard, 3.f, "centre dot", dot);
    toggleRow(c, shapeCard, 4.f, "outline", outline);
    app::gSet.crosshairLength = length;
    app::gSet.crosshairGap = gap;
    app::gSet.crosshairThickness = thickness;
    app::gSet.crosshairDot = dot;
    app::gSet.crosshairOutline = outline;
    // Row 6: 1.23.0 breathe, the arms breathe once every 1.6 s.
    toggleRow(c, shapeCard, 6.f, "breathe", breathe);
    app::gSet.crosshairBreathe = breathe;
    // Row 7: 1.24.0 outline edge in pixels, 1..6. Two keeps the old fixed width.
    sliderRow(c, shapeCard, 7.f, "outline px", edge, static_cast<float>(xhair::edgeMin),
        static_cast<float>(xhair::edgeMax), " px", 0);
    app::gSet.crosshairEdge = xhair::clampEdge(static_cast<int>(edge + 0.5f));
    // Row 8: 1.25.0 soft drop shadow under the sight, drawn below the outline.
    toggleRow(c, shapeCard, 8.f, "shadow", shadow);
    app::gSet.crosshairShadow = shadow;
    // Row 5: four built-in looks. A click replaces every value at once.
    {
        static const char* looks[] = { "classic", "precision", "ring", "speed" };
        Card presetRow = shapeCard;
        presetRow.rowY = shapeCard.rowY + 5.f * 28.f;
        int pick = -1;
        if (segment(c, presetRow, looks, xhair::presetCount, pick, 348.f)) {
            const xhair::Preset pr = xhair::preset(pick);
            app::gSet.crosshairStyle = pr.style;
            app::gSet.crosshairLength = pr.length;
            app::gSet.crosshairGap = pr.gap;
            app::gSet.crosshairThickness = pr.thickness;
            app::gSet.crosshairDot = pr.dot;
            app::gSet.crosshairOutline = pr.outline;
            app::gSet.crosshairColor = pr.color;
        }
    }
    // Row 9: 1.28.0 opacity, 20..100 percent. A preset leaves it alone.
    sliderRow(c, shapeCard, 9.f, "opacity", opacity,
        app::limits::crosshairOpacityMin, app::limits::crosshairOpacityMax, " %", 0);
    app::gSet.crosshairOpacity = static_cast<float>(
        xhair::clampOpacity(static_cast<int>(opacity + 0.5f)));
}

// 1.39.0: named profiles. The name field takes typed letters, digits, space,
// dash and underscore; save writes the current settings under that name, load
// applies a saved profile at once and delete removes it.
void pageProfiles(Canvas& c, Host& host, State& state)
{
    // 1.53.0: the name card gains a third row with the profile key chip. A
    // press loads the next saved profile, so profiles swap without the menu.
    // 1.55.0: a fourth row holds the rename and duplicate buttons. Click a
    // profile name in the list to pick it, edit the name field, then rename
    // or duplicate it.
    Card nameCard = card(c, 178.f, 122.f, 374.f, 4.f, "profile name", 4,
        "letters, digits, space, - and _");
    const draw::Rect field{ nameCard.x + 13.f, nameCard.rowY + 3.f, 348.f, 28.f };
    const bool hotField = c.hot(field);
    c.rect(field.x, field.y, field.w, field.h, 7.f, kSurface,
        state.profileEdit ? kAccent : (hotField ? kBorderStrong : kBorder),
        state.profileEdit ? 1.5f : 1.f);
    const bool empty = state.profileName.empty();
    c.text(field.x + 10.f, field.y + 5.f, 15.f,
        empty ? "type a name" : state.profileName.c_str(), empty ? kDim : kText);
    if (c.clicked(field)) state.profileEdit = true;
    if (state.profileEdit) {
        for (char ch : c.input().typed) {
            if (state.profileName.size() >= 16) break;
            const bool letter = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
            const bool digit = ch >= '0' && ch <= '9';
            if (letter || digit || ch == ' ' || ch == '-' || ch == '_')
                state.profileName.push_back(ch);
        }
        if (c.input().backspace && !state.profileName.empty()) state.profileName.pop_back();
    }
    const float buttonY = nameCard.rowY + 34.f + 3.f;
    if (accentButton(c, nameCard.x + 13.f, buttonY, 112.f, 28.f, "save profile")) {
        if (state.profileName.empty()) {
            state.status = "type a profile name first";
        } else {
            state.status = host.saveProfile(state.profileName);
            state.profileEdit = false;
        }
    }
    // 1.51.0: quick save writes the current sliders into the default profile.
    if (ghostButton(c, nameCard.x + 13.f + 118.f, buttonY, 112.f, 28.f, "quick save")) {
        const std::string def = host.defaultProfile();
        if (def.empty()) state.status = "star a profile first";
        else state.status = host.saveProfile(def);
    }
    if (ghostButton(c, nameCard.x + 13.f + 236.f, buttonY, 112.f, 28.f, "clear name")) {
        state.profileName.clear();
        state.profileEdit = false;
    }
    if (state.profileEdit && c.input().enter && !state.profileName.empty()) {
        state.status = host.saveProfile(state.profileName);
        state.profileEdit = false;
    }
    bool keyPressed = false;
    keyChip(c, nameCard, 2.f, "profile key", keys::label(app::gSet.profileKey.load()),
        host.captureSlot() == 11, keyPressed, 34.f);
    if (keyPressed) {
        host.startKeyCapture(11);
        state.status = "press a key to load the next profile";
    }
    // 1.55.0: rename and duplicate the picked profile.
    const float pickY = nameCard.rowY + 3.f * 34.f + 3.f;
    if (ghostButton(c, nameCard.x + 13.f, pickY, 170.f, 28.f, "rename")) {
        if (state.profilePick.empty()) {
            state.status = "pick a profile first";
        } else if (state.profileName.empty()) {
            state.status = "type a profile name first";
        } else {
            const std::string old = state.profilePick;
            state.status = host.renameProfile(old, state.profileName);
            const std::vector<std::string> after = host.profiles();
            const bool hasNew = std::find(after.begin(), after.end(), state.profileName)
                != after.end();
            const bool hasOld = std::find(after.begin(), after.end(), old) != after.end();
            if (hasNew && !hasOld) state.profilePick = state.profileName;
        }
    }
    if (ghostButton(c, nameCard.x + 13.f + 178.f, pickY, 170.f, 28.f, "duplicate")) {
        if (state.profilePick.empty()) {
            state.status = "pick a profile first";
        } else if (state.profileName.empty()) {
            state.status = "type a profile name first";
        } else {
            const std::string old = state.profilePick;
            const std::vector<std::string> before = host.profiles();
            state.status = host.duplicateProfile(old, state.profileName);
            const std::vector<std::string> after = host.profiles();
            const bool hasNew = std::find(after.begin(), after.end(), state.profileName)
                != after.end();
            const bool hadNew = std::find(before.begin(), before.end(), state.profileName)
                != before.end();
            if (hasNew && !hadNew) state.profilePick = state.profileName;
        }
    }

    const std::vector<std::string> names = host.profiles();
    if (!state.profilePick.empty()
        && std::find(names.begin(), names.end(), state.profilePick) == names.end())
        state.profilePick.clear();
    const int shown = static_cast<int>(names.size() > 6 ? 6 : names.size());
    // 1.55.0: list rows are 33 px high, so six rows and the note still end
    // above the status toast under the taller name card.
    Card list = card(c, 178.f, nameCard.y + nameCard.h + 12.f, 374.f,
        static_cast<float>(shown > 0 ? shown : 1), "saved profiles", 5, nullptr, true, 33.f);
    if (names.empty()) {
        cardNote(c, list, "no saved profiles yet");
        return;
    }
    const std::string def = host.defaultProfile();
    for (int i = 0; i < shown; ++i) {
        const float y = list.rowY + static_cast<float>(i) * 33.f;
        const std::string& name = names[static_cast<size_t>(i)];
        const bool picked = !state.profilePick.empty() && state.profilePick == name;
        const draw::Rect nameHit{ list.x + 13.f, y, list.w - 13.f - 13.f - 132.f - 34.f, 33.f };
        if (picked || c.hot(nameHit))
            c.rect(list.x + 6.f, y + 1.f, list.w - 6.f - 4.f - 13.f - 132.f - 34.f, 31.f, 6.f,
                kHover);
        c.text(list.x + 13.f, y + 8.f, 15.f, name.c_str(), picked ? kAccent : kText);
        if (c.clicked(nameHit)) {
            state.profilePick = name;
            state.profileName = name;
            state.profileEdit = false;
            state.status = "picked " + name;
        }
        // 1.49.0: the star marks the default profile, loaded at start.
        const draw::Rect starHit{ list.x + list.w - 13.f - 132.f - 34.f, y + 4.f, 26.f, 26.f };
        const bool isDefault = !def.empty() && def == name;
        if (c.hot(starHit)) c.rect(starHit.x, starHit.y, starHit.w, starHit.h, 6.f, kHover);
        iconStar(c, starHit.x + 13.f, starHit.y + 13.f, 6.5f,
            isDefault ? kAccent : (c.hot(starHit) ? kText : kMuted), isDefault);
        if (c.clicked(starHit)) state.status = host.setDefaultProfile(name);
        const draw::Rect loadHit{ list.x + list.w - 13.f - 132.f, y + 4.f, 62.f, 26.f };
        const draw::Rect delHit{ list.x + list.w - 13.f - 62.f, y + 4.f, 62.f, 26.f };
        if (ghostButton(c, loadHit.x, loadHit.y, loadHit.w, loadHit.h, "load")) {
            state.status = host.loadProfile(name);
            applyPalette(app::gSet.dark.load(), app::gSet.accent.load(), host.animationTime());
        }
        if (ghostButton(c, delHit.x, delHit.y, delHit.w, delHit.h, "delete")) {
            state.status = host.deleteProfile(name);
            if (state.profilePick == name) state.profilePick.clear();
        }
        rowLine(c, list, y);
    }
    if (names.size() > 6) {
        char note[64]{};
        std::snprintf(note, sizeof(note), "showing 6 of %zu profiles", names.size());
        cardNote(c, list, note);
    } else {
        cardNote(c, list, "the star loads at start; quick save writes it");
    }
}

void pageBinds(Canvas& c)
{
    // Every key in one place: the five overlay binds saved in settings.json
    // and the replay keys a viewer reaches for first. The replay page keeps
    // the full list behind its keys button (?).
    // 1.49.0: the block key joins the list; both cards use 27 px rows, so the
    // replay card still ends above the status toast.
    // 1.53.0: the overlay card gains the key list switch, so the panel that
    // lists every key in use turns on from the page that lists the keys.
    // 1.54.0: the profile key joins the list, and the replay note moves into
    // the title hint, so both cards still end above the status toast.
    Card overlay = card(c, 178.f, 122.f, 374.f, 8.f, "overlay", 4, "saved in settings.json",
        false, 27.f);
    valueRow(c, overlay, 0.f, "menu", keys::label(app::gSet.menuKey.load()), kAccent, 27.f);
    valueRow(c, overlay, 1.f, "aim", keys::label(app::gSet.aimKey.load()), kAccent, 27.f);
    valueRow(c, overlay, 2.f, "trigger", keys::label(app::gSet.triggerKey.load()), kAccent, 27.f);
    valueRow(c, overlay, 3.f, "overlay toggle", keys::label(app::gSet.overlayKey.load()), kAccent, 27.f);
    valueRow(c, overlay, 4.f, "panic hide", keys::label(app::gSet.panicKey.load()), kAccent, 27.f);
    valueRow(c, overlay, 5.f, "block", keys::label(app::gSet.blockKey.load()), kAccent, 27.f);
    valueRow(c, overlay, 6.f, "profile", keys::label(app::gSet.profileKey.load()), kAccent, 27.f);
    bool keyList = app::gSet.keyList.load();
    toggleRow(c, overlay, 7.f, "key list", keyList);
    app::gSet.keyList = keyList;

    // 1.54.0: the replay card uses 24 px rows and no note, so both cards end
    // above the status toast.
    Card replay = card(c, 178.f, overlay.y + overlay.h + 8.f, 374.f, 6.f, "replay", 7,
        "press ? in the replay for the full key list", false, 24.f);
    valueRow(c, replay, 0.f, "play or pause", "Space", kText, 24.f);
    valueRow(c, replay, 1.f, "step one frame", "Left / Right", kText, 24.f);
    valueRow(c, replay, 2.f, "first or last frame", "Home / End", kText, 24.f);
    valueRow(c, replay, 3.f, "event filter", "E", kText, 24.f);
    valueRow(c, replay, 4.f, "map cells", "M", kText, 24.f);
    valueRow(c, replay, 5.f, "damage heatmap", "H", kText, 24.f);
}

} // namespace

std::vector<SearchHit> searchRows(const std::string& query, const std::vector<std::string>& pinned)
{
    // 1.46.0: a settings key finds its row too. Underscores and dashes count
    // as spaces, so aim_flick matches aim flick and trigger_cooldown_ms
    // matches shot cooldown through the alias table.
    std::string q;
    for (char ch : query) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        if (ch == '_' || ch == '-') ch = ' ';
        if (ch == ' ' && (q.empty() || q.back() == ' ')) continue;
        q.push_back(ch);
    }
    while (!q.empty() && q.back() == ' ') q.pop_back();
    std::vector<SearchHit> out;
    if (q.empty()) {
        // 1.45.0: pinned rows come first, then every other row in page order.
        for (const std::string& name : pinned) {
            for (const SearchRow& row : kSearchRows) {
                if (name != row.name) continue;
                bool dup = false;
                for (const SearchHit& hit : out)
                    if (hit.name == row.name) { dup = true; break; }
                if (!dup) out.push_back({ row.name, row.page });
                break;
            }
        }
        for (const SearchRow& row : kSearchRows) {
            bool dup = false;
            for (const SearchHit& hit : out)
                if (hit.name == row.name) { dup = true; break; }
            if (!dup) out.push_back({ row.name, row.page });
        }
        return out;
    }
    for (const SearchRow& row : kSearchRows) {
        if (std::string(row.name).find(q) != std::string::npos)
            out.push_back({ row.name, row.page });
    }
    for (const SearchRow& row : kSearchRows) {
        if (std::string(row.name).find(q) != std::string::npos) continue;
        if (std::string(kPages[row.page]).find(q) == std::string::npos) continue;
        out.push_back({ row.name, row.page });
    }
    for (const SearchAlias& alias : kSearchAliases) {
        std::string key;
        for (char ch : std::string(alias.key)) {
            if (ch == '_' || ch == '-') ch = ' ';
            key.push_back(ch);
        }
        if (key.find(q) == std::string::npos) continue;
        for (const SearchRow& row : kSearchRows) {
            if (std::string(row.name) != alias.row) continue;
            bool dup = false;
            for (const SearchHit& hit : out)
                if (hit.name == row.name) { dup = true; break; }
            if (!dup) out.push_back({ row.name, row.page });
            break;
        }
    }
    return out;
}

draw::Rect layout::close()
{
    return draw::Rect{ kWidth - 18.f - kCloseSize, 14.f, kCloseSize, kCloseSize };
}

draw::Rect layout::nav(int page)
{
    // 1.45.0: sixteen pages fit in the rail at 29 px steps, above the update
    // button and the pager.
    // 1.48.0: seventeen pages fit at 27 px steps, so the hud page sits before
    // the search page and the last slot still ends above the update button.
    // 1.49.0: eighteen pages fit at 26 px steps, so the misc page sits before
    // the search page and the last slot still ends above the update button.
    // 1.50.0: nineteen pages fit at 24 px steps, so the hotkeys page sits
    // before the search page and the last slot still ends above the button.
    // 1.52.0: twenty pages fit at 23 px steps, so the layout page sits
    // between hotkeys and search and the last slot still ends above the button.
    // 1.54.0: twenty-one pages fit at 22 px steps, so the screen page sits
    // between layout and search and the last slot still ends above the button.
    // 1.57.0: twenty-two pages fit at 21 px steps, so the look page sits
    // between screen and search and the last slot still ends above the button.
    // 1.58.0: twenty-three pages fit at 20 px steps, so the view page sits
    // between look and search and the last slot still ends above the button.
    // 1.59.0: twenty-four pages fit at 19 px steps, so the fov page sits
    // between view and search and the last slot still ends above the button.
    // 1.60.0: twenty-five pages fit at 18 px steps, so the trail page sits
    // between fov and search and the last slot still ends above the button.
    // 1.61.0: twenty-six pages fit at 17 px steps, so the feel page sits
    // between trail and search and the last slot still ends above the button.
    // 1.62.0: twenty-seven pages fit at 16 px steps, so the colors page sits
    // between feel and search and the last slot still ends above the button.
    // 1.63.0: twenty-eight pages fit at 16 px steps, so the filters page sits
    // between colors and search and the last slot still ends above the button.
    // 1.64.0: twenty-nine pages fit at 16 px steps, so the human page sits
    // between filters and search and the last slot still ends above the button.
    // 1.65.0: thirty pages fit at 15 px steps, so the lock page sits between
    // human and search and the last slot still ends above the button.
    // 1.67.0: thirty-one pages fit at 14 px steps, so the feedback page sits
    // between lock and search and the last slot still ends above the button.
    // 1.68.0: thirty-two pages fit at 14 px steps, so the alerts page sits
    // between feedback and search and the last slot still ends above the button.
    return draw::Rect{ 12.f, 70.f + static_cast<float>(page) * 14.f, 134.f, 14.f };
}

draw::Rect layout::quit()
{
    return draw::Rect{ 191.f, 122.f + 52.f + 9.f * 34.f + 10.f, 120.f, 30.f };
}

draw::Rect layout::reset()
{
    return draw::Rect{ 319.f, 122.f + 52.f + 9.f * 34.f + 10.f, 170.f, 30.f };
}

draw::Rect layout::pageStep(int delta)
{
    return draw::Rect{ delta < 0 ? 12.f : 79.f, kHeight - 76.f, 67.f, 28.f };
}

draw::Rect layout::pager()
{
    return draw::Rect{ 12.f, kHeight - 76.f, 134.f, 28.f };
}

draw::Rect layout::releaseCheck()
{
    return draw::Rect{ 178.f, 340.f, 182.f, 30.f };
}

draw::Rect layout::releaseOpen()
{
    return draw::Rect{ 370.f, 340.f, 182.f, 30.f };
}

draw::Rect layout::releaseInstall()
{
    return draw::Rect{ 178.f, 422.f, 374.f, 34.f };
}

draw::Rect layout::modeToggle()
{
    return draw::Rect{ 286.f, 13.f, 110.f, 28.f };
}

draw::Rect layout::modeCell(int index)
{
    const draw::Rect track = modeToggle();
    const float cell = track.w * 0.5f;
    return draw::Rect{ track.x + cell * static_cast<float>(index), track.y, cell, track.h };
}

draw::Rect layout::updateButton(const std::string& label)
{
    // 1.34.0: the update button sits in the rail above the divider, so the
    // header keeps room for the simple / advanced switch. The label is elided
    // to the button width when it is drawn.
    (void)label;
    return draw::Rect{ 12.f, kHeight - 124.f, 134.f, 28.f };
}

draw::Rect layout::statusPill(bool live)
{
    const char* stateText = live ? "game live" : "game offline";
    const float pillW = textWidth(stateText, 15.f) + 26.f;
    return draw::Rect{ kWidth - 18.f - kCloseSize - 10.f - pillW, 14.f, pillW, 20.f };
}

int rowAt(const RowBand* rows, int count, float y, float scale)
{
    if (!rows || count <= 0 || !(scale > 0.f)) return -1;
    const float height = y / scale;
    if (!std::isfinite(height)) return -1;
    // Rows are in paint order. A point on a shared edge must belong to the
    // lower row, so the half-open rule is checked in order and only one row
    // can answer.
    for (int i = 0; i < count; ++i) {
        const RowBand& band = rows[i];
        if (!(band.height > 0.f)) continue;
        if (height >= band.top && height < band.top + band.height) return i;
    }
    return -1;
}

void build(Host& host, State& state, const draw::Input& input, draw::List& list,
    float scale)
{
    if (!state.open) return;
    const float clock = host.animationTime();
    applyPalette(app::gSet.dark.load(), app::gSet.accent.load(), host.animationTime());
    if (!pageVisible(state.page)) state.page = 0;
    // Page fade: 180 ms when the host clock advances. A host with no clock
    // (previews, tests, reduced motion) snaps straight to the end state.
    if (state.page != state.lastPage) {
        state.prevPage = state.lastPage;
        state.lastPage = state.page;
        state.lastTime = clock;
        state.pageFade = clock > 0.f ? 0.f : 1.f;
    } else if (clock > 0.f && clock > state.lastTime) {
        state.pageFade = std::min(1.f, state.pageFade + (clock - state.lastTime) / 0.18f);
        state.lastTime = clock;
    } else if (!(clock > 0.f)) {
        state.pageFade = 1.f;
    }
    Canvas c(list, input, scale);
    // 1.47.0: the row opened from the search page gets an accent outline for
    // 1.6 s on a running clock. A host with no clock keeps it.
    if (!state.highlightRow.empty() && clock > 0.f && clock > state.highlightTime + 1.6f)
        state.highlightRow.clear();
    c.highlightLabel = state.highlightRow.empty() ? nullptr : state.highlightRow.c_str();

    c.rect(0, 0, kWidth, kHeight, 10.f, kWindow, kBorder, 1.f);
    header(c, host, state);
    if (c.clicked(layout::close())) state.open = false;
    rail(c, host, state);
    // 1.38.0: leaving the info page disarms the reset button.
    if (state.page != 5) state.resetArmed = false;
    // 1.39.0: leaving the profiles page drops the name field focus.
    if (state.page != 10) {
        state.profileEdit = false;
        state.profilePick.clear();
    }
    // 1.43.0: leaving the search page drops the search field focus.
    // 1.44.0: the picked row starts at the top when the page opens again.
    // 1.45.0: the pinned rows reload when the page opens again.
    // 1.48.0: the search page moved to page 16, after the hud page.
    // 1.49.0: the misc page sits before the search page, so search is page 17.
    // 1.50.0: the hotkeys page sits before the search page, so search is page 18.
    // 1.52.0: the layout page sits between hotkeys and search, so search is
    // page 19.
    // 1.54.0: the screen page sits between layout and search, so search is
    // page 20.
    // 1.57.0: the look page sits between screen and search, so search is
    // page 21.
    // 1.58.0: the view page sits between look and search, so search is page 22.
    // 1.59.0: the fov page sits between view and search, so search is page 23.
    // 1.60.0: the trail page sits between fov and search, so search is page 24.
    // 1.61.0: the feel page sits between trail and search, so search is page 25.
    // 1.62.0: the colors page sits between feel and search, so search is page 26.
    // 1.63.0: the filters page sits between colors and search, so search is page 27.
    // 1.64.0: the human page sits between filters and search, so search is page 28.
    // 1.65.0: the lock page sits between human and search, so search is page 29.
    // 1.67.0: the feedback page sits between lock and search, so search is page 30.
    // 1.68.0: the alerts page sits between feedback and search, so search is page 31.
    if (state.page != 31) {
        state.searchEdit = false;
        state.searchPick = 0;
        state.favoritesLoaded = false;
    }

    c.rect(166.f, 73.f, 3.f, 16.f, 1.5f, kAccent);
    c.text(178.f, 68.f, 24.f, kPages[state.page], kText, true);
    c.text(178.f, 98.f, 14.f, kHints[state.page], kMuted);

    const size_t r0 = list.rects.size();
    const size_t l0 = list.lines.size();
    const size_t c0 = list.circles.size();
    const size_t t0 = list.texts.size();
    switch (state.page) {
    case 0: pageVisuals(c, clock); break;
    case 1: pageAim(c, host, state); break;
    case 2: pageRadar(c); break;
    case 3: pagePatches(c, host, state); break;
    case 4: pageConfig(c, host, state); break;
    case 5: pageInfo(c, host, state); break;
    case 6: pageUpdate(c, host, state); break;
    case 7: pageBinds(c); break;
    case 8: pageCrosshair(c, clock); break;
    case 9: pageTuning(c); break;
    case 10: pageProfiles(c, host, state); break;
    case 11: pageEsp(c, clock); break;
    case 12: pageExtras(c); break;
    case 13: pageOverlay(c); break;
    case 14: pageMore(c); break;
    case 15: pageHud(c); break;
    case 16: pageMisc(c); break;
    case 17: pageHotkeys(c, host, state); break;
    case 18: pageLayout(c); break;
    case 19: pageScreen(c); break;
    case 20: pageLook(c); break;
    case 21: pageView(c); break;
    case 22: pageFov(c); break;
    case 23: pageTrail(c); break;
    case 24: pageFeel(c); break;
    case 25: pageColors(c); break;
    case 26: pageFilters(c); break;
    case 27: pageHuman(c, host, state); break;
    case 28: pageLock(c); break;
    case 29: pageFeedback(c, host, state); break;
    case 30: pageAlerts(c, host, state); break;
    case 31: pageSearch(c, host, state); break;
    default: pageBinds(c); break;
    }
    // 1.47.0: accent outline around the row opened from the search page.
    if (c.highlightFound) {
        c.rect(182.f, c.highlightY - 7.f, 366.f, 26.f, 6.f, draw::rgba(0, 0, 0, 0), kAccent, 1.5f);
        c.rect(182.f, c.highlightY - 3.f, 3.f, 18.f, 1.5f, kAccent);
    }
    if (state.pageFade < 1.f) {
        // Fade and rise the page body only: transform and opacity, nothing else.
        const float fade = std::max(0.f, state.pageFade);
        const float lift = (1.f - fade) * 8.f;
        const auto dim = [fade](draw::Color& col) {
            col.a = static_cast<unsigned char>(col.a * fade);
        };
        for (size_t i = r0; i < list.rects.size(); ++i) {
            list.rects[i].y += lift;
            dim(list.rects[i].fill);
            dim(list.rects[i].stroke);
        }
        for (size_t i = l0; i < list.lines.size(); ++i) {
            list.lines[i].y1 += lift;
            list.lines[i].y2 += lift;
            dim(list.lines[i].color);
        }
        for (size_t i = c0; i < list.circles.size(); ++i) {
            list.circles[i].y += lift;
            dim(list.circles[i].color);
        }
        for (size_t i = t0; i < list.texts.size(); ++i) {
            list.texts[i].y += lift;
            dim(list.texts[i].color);
        }
    }

    // Footer shortcuts as keycaps: the key reads as a key, the action as a
    // label, so the three binds scan in one pass. They share the signature
    // line so the crosshair page keeps its full height above the footer.
    // 1.33.0: a hairline separates the page body from the footer.
    c.line(178.f, kHeight - 32.f, kWidth - 20.f, kHeight - 32.f, kBorder, 1.f);
    {
        const char* actions[3] = { "menu", "aim", "trigger" };
        const char* labels[3] = { keys::label(app::gSet.menuKey.load()),
            keys::label(app::gSet.aimKey.load()), keys::label(app::gSet.triggerKey.load()) };
        float keyW[3]{};
        float labelW[3]{};
        float total = 0.f;
        for (int i = 0; i < 3; ++i) {
            keyW[i] = textWidth(labels[i], 12.f) + 12.f;
            labelW[i] = textWidth(actions[i], 12.f);
            total += keyW[i] + 5.f + labelW[i] + (i < 2 ? 12.f : 0.f);
        }
        float hx = kWidth - 20.f - total;
        const float hy = kHeight - 23.f;
        for (int i = 0; i < 3; ++i) {
            c.rect(hx, hy, keyW[i], 18.f, 5.f, kSurface, kBorderStrong, 1.f);
            c.centered(hx, hy, keyW[i], 18.f, 12.f, labels[i], kText);
            c.text(hx + keyW[i] + 5.f, hy + 3.f, 12.f, actions[i], kMuted);
            hx += keyW[i] + 5.f + labelW[i] + 12.f;
        }
    }
    c.text(178.f, kHeight - 21.f, 13.f, "made by ezur", kDim);

    // 1.43.0: the toast hides after four seconds on a running clock, so it
    // never sits over the bottom rows forever. A host with no clock keeps it.
    if (state.status != state.lastStatus) {
        state.lastStatus = state.status;
        state.statusTime = clock;
    } else if (!state.status.empty() && clock > 0.f && clock > state.statusTime + 4.f) {
        state.status.clear();
        state.lastStatus.clear();
    }
    if (!state.status.empty()) {
        const std::string shown = state.status.size() > 42 ? state.status.substr(0, 42) : state.status;
        const float toastW = textWidth(shown.c_str(), 15.f) + 42.f;
        c.rect(178.f, kHeight - 68.f, toastW, 26.f, 8.f, kCard, kAccentLine, 1.f);
        c.rect(178.f, kHeight - 64.f, 3.f, 18.f, 1.5f, kAccent);
        iconBolt(c, 196.f, kHeight - 55.f, 12.f, kAccent);
        c.text(208.f, kHeight - 61.f, 15.f, shown, kText);
    }
}

Fit fitFor(float width, float height, float margin, float menuScale)
{
    const float roomW = width - margin * 2.f;
    const float roomH = height - margin * 2.f;
    if (!(roomW > 0.f) || !(roomH > 0.f)) return {};
    // 1.52.0: the menu scale is the wanted zoom; a small window still wins
    // when the scaled panel would not fit inside the margin.
    float want = menuScale > 0.f ? menuScale / 100.f : 1.f;
    if (want < 0.5f) want = 0.5f;
    if (want > 2.f) want = 2.f;
    const float scale = std::min(want, std::min(roomW / kWidth, roomH / kHeight));
    return { scale, (width - kWidth * scale) * 0.5f,
        (height - kHeight * scale) * 0.5f };
}

void transform(draw::List& list, float scale)
{
    if (!(scale > 0.f) || scale == 1.f) return;
    for (draw::Rect& r : list.rects) {
        r.x *= scale; r.y *= scale; r.w *= scale; r.h *= scale;
        r.radius *= scale; r.strokeWidth *= scale;
    }
    for (draw::Line& l : list.lines) {
        l.x1 *= scale; l.y1 *= scale; l.x2 *= scale; l.y2 *= scale;
        l.width *= scale;
    }
    for (draw::Circle& c : list.circles) {
        c.x *= scale; c.y *= scale; c.radius *= scale;
    }
    for (draw::Text& t : list.texts) {
        t.x *= scale; t.y *= scale; t.size *= scale;
    }
}

} // namespace menu
