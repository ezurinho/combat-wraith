#pragma once

// Event log helpers. The overlay keeps a short feed of what just happened
// (feature keys, profile changes and the aim lock) in a screen corner. Pure
// math so tests.cpp can check the fade, the corner spot and the line text
// without ImGui, a GPU or the game.

#include <cmath>
#include <cstdio>
#include <string>

namespace wraith {

// 1.57.0: event log line alpha. A line stays solid until the last second,
// then fades to zero. A bad age or life reads zero.
inline int eventLogAlpha(double ageSec, double lifeSec)
{
    if (!std::isfinite(ageSec) || !std::isfinite(lifeSec) || !(lifeSec > 0.0)) return 0;
    if (ageSec < 0.0) ageSec = 0.0;
    if (ageSec >= lifeSec) return 0;
    const double fade = lifeSec < 1.0 ? lifeSec : 1.0;
    const double left = lifeSec - ageSec;
    if (left >= fade) return 255;
    return static_cast<int>(255.0 * (left / fade) + 0.5);
}

// 1.57.0: event log corner origin. corner 0 top left, 1 top right, 2 bottom
// left, 3 bottom right. Returns the top-left corner of the log block.
struct LogPoint {
    float x = 0.f;
    float y = 0.f;
};

inline LogPoint eventLogOrigin(int corner, float displayW, float displayH, float width,
    float height, float margin = 16.f)
{
    if (!std::isfinite(margin) || margin < 0.f) margin = 0.f;
    if (!std::isfinite(displayW) || !std::isfinite(displayH)) return { margin, margin };
    if (!std::isfinite(width) || width < 0.f) width = 0.f;
    if (!std::isfinite(height) || height < 0.f) height = 0.f;
    float x = margin;
    float y = margin;
    if (corner == 1 || corner == 3) x = displayW - margin - width;
    if (corner == 2 || corner == 3) y = displayH - margin - height;
    if (x < 0.f) x = 0.f;
    if (y < 0.f) y = 0.f;
    return { x, y };
}

// 1.66.0: active list corner origin. When the event log is on in the same
// corner, the list moves below it (top corners) or above it (bottom corners)
// so the two panels never overlap.
inline LogPoint activeListOrigin(int corner, float displayW, float displayH,
    float width, float height, float margin, bool logOn, int logCorner, float logHeight)
{
    LogPoint at = eventLogOrigin(corner, displayW, displayH, width, height, margin);
    if (!logOn || logCorner != corner) return at;
    if (!std::isfinite(logHeight) || logHeight < 0.f) logHeight = 0.f;
    const float gap = 8.f;
    if (corner == 0 || corner == 1) at.y += logHeight + gap;
    else at.y -= logHeight + gap;
    if (at.y < 0.f) at.y = 0.f;
    return at;
}

// 1.57.0: one line for a feature switch, e.g. "esp on" or "radar off".
inline std::string eventLogToggle(const char* name, bool on)
{
    if (!name || !*name) return {};
    return std::string(name) + (on ? " on" : " off");
}

// 1.57.0: one line for a new aim lock, e.g. "aim lock 12 m". A bad distance
// gives no line.
inline std::string eventLogAimLock(float distance)
{
    if (!std::isfinite(distance) || distance < 0.f) return {};
    char text[48]{};
    std::snprintf(text, sizeof(text), "aim lock %.0f m", distance);
    return text;
}

} // namespace wraith
