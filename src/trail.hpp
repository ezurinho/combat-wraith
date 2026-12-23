#pragma once

// 1.60.0: esp trail and move arrow. Pure helpers so the overlay, the menu
// preview and the native tests share one rule.

#include "esp_color.hpp"
#include "offscreen.hpp"

#include <cmath>

namespace wraith {

inline constexpr int trailDotsMin = 3;
inline constexpr int trailDotsMax = 12;
inline constexpr float trailTimeMin = 0.5f;
inline constexpr float trailTimeMax = 4.0f;
inline constexpr int trailWidthMin = 1;
inline constexpr int trailWidthMax = 4;
inline constexpr int moveArrowLenMin = 6;
inline constexpr int moveArrowLenMax = 20;
inline constexpr float moveArrowMinSpeed = 0.4f;

inline int clampTrailDots(int dots)
{
    if (dots < trailDotsMin) return trailDotsMin;
    if (dots > trailDotsMax) return trailDotsMax;
    return dots;
}

inline float clampTrailTime(float seconds)
{
    if (!std::isfinite(seconds)) return 1.5f;
    if (seconds < trailTimeMin) return trailTimeMin;
    if (seconds > trailTimeMax) return trailTimeMax;
    return seconds;
}

inline double trailLifeMs(float seconds)
{
    return static_cast<double>(clampTrailTime(seconds)) * 1000.0;
}

inline int clampTrailWidth(int px)
{
    if (px < trailWidthMin) return trailWidthMin;
    if (px > trailWidthMax) return trailWidthMax;
    return px;
}

// Alpha of a trail sample: 0 is the oldest and count - 1 the newest. The
// oldest dot is dim and the newest is bright.
inline int trailAlpha(int index, int count)
{
    if (count <= 1) return 220;
    if (index < 0) index = 0;
    if (index > count - 1) index = count - 1;
    const float t = static_cast<float>(index) / static_cast<float>(count - 1);
    return 30 + static_cast<int>(190.f * t + 0.5f);
}

// True when a new sample is due: the first one always is, then one every
// gapMs so the trail spans the whole time window.
inline bool trailSampleDue(double lastMs, double nowMs, double gapMs = 60.0)
{
    if (!std::isfinite(lastMs) || !std::isfinite(nowMs)) return true;
    if (nowMs < lastMs) return true;
    return nowMs - lastMs >= gapMs;
}

inline int clampMoveArrowLen(int px)
{
    if (px < moveArrowLenMin) return moveArrowLenMin;
    if (px > moveArrowLenMax) return moveArrowLenMax;
    return px;
}

// Screen direction of the move arrow from the feet point to a point ahead in
// the move direction. False when the delta is too small or not finite.
inline bool moveArrowDir(float fromX, float fromY, float toX, float toY, float& dx, float& dy)
{
    dx = 0.f;
    dy = 0.f;
    if (!std::isfinite(fromX) || !std::isfinite(fromY) || !std::isfinite(toX)
        || !std::isfinite(toY))
        return false;
    const float vx = toX - fromX;
    const float vy = toY - fromY;
    const float len = std::sqrt(vx * vx + vy * vy);
    if (!(len > 0.5f)) return false;
    dx = vx / len;
    dy = vy / len;
    return true;
}

// Move arrow colour: 0 the enemy colour (or the locked target colour), 1
// white, 2 cyan, 3 gold.
inline esp::Rgb moveArrowColor(int mode, const esp::Rgb& base)
{
    switch (mode) {
    case 1: return { 235, 235, 235 };
    case 2: return { 90, 215, 235 };
    case 3: return { 245, 185, 66 };
    default: return base;
    }
}

inline const char* moveArrowColorName(int mode)
{
    switch (mode) {
    case 1: return "white";
    case 2: return "cyan";
    case 3: return "gold";
    default: return "enemy";
    }
}

} // namespace wraith
