#pragma once

// Radar axes and facing direction. Pure math so tests.cpp can check both
// modes without ImGui, a GPU or the game.
//
// - rotate mode (the default): the radar turns with the player yaw, so the
//   player always faces up.
// - north up (1.35.0): the world axes stay fixed and the facing marker turns
//   with the yaw.

#include "sdk.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace wraith {

struct RadarAxes {
    Vec3 forward{};
    Vec3 right{};
};

inline RadarAxes radarAxes(bool northUp, float yawDeg)
{
    if (northUp) return RadarAxes{ Vec3{ 0.f, 0.f, 1.f }, Vec3{ 1.f, 0.f, 0.f } };
    const float rad = yawDeg * 3.14159265f / 180.f;
    return RadarAxes{ Vec3{ std::sin(rad), 0.f, std::cos(rad) },
        Vec3{ std::cos(rad), 0.f, -std::sin(rad) } };
}

// Facing direction on the radar in screen units (x right, y down). In rotate
// mode the player faces up; in north-up mode the arrow turns with the yaw.
inline void radarFacing(bool northUp, float yawDeg, float& fx, float& fy)
{
    if (!northUp) {
        fx = 0.f;
        fy = -1.f;
        return;
    }
    const float rad = yawDeg * 3.14159265f / 180.f;
    fx = std::sin(rad);
    fy = -std::cos(rad);
}

// 1.39.0: radar shape. A square radar keeps a dot inside the square; a round
// radar keeps it inside the circle.
inline bool radarInRangeShape(float lx, float lz, float range, bool square)
{
    if (!(range > 0.f)) return false;
    if (!std::isfinite(lx) || !std::isfinite(lz)) return false;
    if (square) return std::fabs(lx) <= range && std::fabs(lz) <= range;
    return lx * lx + lz * lz <= range * range;
}

// 1.37.0: a radar dot stays inside the round radar. The old square check let
// a dot in the corner sit outside the circle.
inline bool radarInRange(float lx, float lz, float range)
{
    return radarInRangeShape(lx, lz, range, false);
}

// 1.39.0: radar dot radius. The slider runs 2..8 and 3 keeps the old look:
// 3.2 px on a normal dot and 4.5 px on the locked target. The dark edge is
// 1.8 px wider on a normal dot and 2 px wider on the locked one.
inline float radarDotRadius(int size, bool locked)
{
    if (size < 2) size = 2;
    if (size > 8) size = 8;
    return static_cast<float>(size) + (locked ? 1.5f : 0.2f);
}

inline float radarDotOuter(int size, bool locked)
{
    return radarDotRadius(size, locked) + (locked ? 2.0f : 1.8f);
}

// 1.40.0: radar corner. 0 bottom left (the old rule), 1 top left, 2 top
// right, 3 bottom right. Returns the centre of the radar in screen pixels.
struct RadarCenter {
    float x = 0.f;
    float y = 0.f;
};

inline RadarCenter radarCenter(int corner, float displayW, float displayH, float size,
    float margin = 24.f, float offsetX = 0.f, float offsetY = 0.f)
{
    const float radius = size * 0.5f;
    const float left = margin + radius;
    const float right = displayW - margin - radius;
    const float top = margin + radius;
    const float bottom = displayH - margin - radius;
    float x = left;
    float y = bottom;
    if (corner == 1) { x = left; y = top; }
    else if (corner == 2) { x = right; y = top; }
    else if (corner == 3) { x = right; y = bottom; }
    if (!std::isfinite(offsetX)) offsetX = 0.f;
    if (!std::isfinite(offsetY)) offsetY = 0.f;
    x += offsetX;
    y += offsetY;
    // 1.52.0: the radar offset stops at the screen edge, so a large value
    // never pushes the whole radar off screen.
    if (std::isfinite(displayW) && displayW >= size) {
        if (x < radius) x = radius;
        if (x > displayW - radius) x = displayW - radius;
    }
    if (std::isfinite(displayH) && displayH >= size) {
        if (y < radius) y = radius;
        if (y > displayH - radius) y = displayH - radius;
    }
    return { x, y };
}

// 1.53.0: radar heading. The overlay keeps a short position history per
// enemy, so a moved delta gives the direction the dot is going on the radar.
// Vertical movement is ignored and a tiny move keeps the last arrow.
struct RadarArrow {
    bool ok = false;
    float x = 0.f;
    float y = 0.f;
};

inline RadarArrow radarHeading(float dx, float dy, float dz, const Vec3& right,
    const Vec3& forward, float minMove = 0.02f)
{
    if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dz)) return {};
    if (!(minMove > 0.f)) minMove = 0.02f;
    const float sx = dx * right.x + dz * right.z;
    const float sz = dx * forward.x + dz * forward.z;
    const float len = std::sqrt(sx * sx + sz * sz);
    if (!(len > minMove)) return {};
    RadarArrow out;
    out.ok = true;
    out.x = sx / len;
    out.y = -sz / len;
    return out;
}

// 1.47.0: radar trail. Each enemy leaves a short line of fading dots behind
// it on the radar. A sample is kept every 90 ms and the dots fade out over
// 1200 ms, so the trail shows where a player came from without filling the
// radar.
inline constexpr double radarTrailLifeMs = 1200.0;
inline constexpr double radarTrailStepMs = 90.0;

inline int radarTrailAlpha(double ageMs, double lifeMs = radarTrailLifeMs)
{
    if (!std::isfinite(ageMs) || !std::isfinite(lifeMs) || !(lifeMs > 0.0)) return 0;
    if (ageMs < 0.0 || ageMs >= lifeMs) return 0;
    const float t = static_cast<float>(1.0 - ageMs / lifeMs);
    return static_cast<int>(std::lround(160.f * t));
}

// 1.54.0: radar health ring fraction, 0..1. Health is clamped to 0..100 and
// a bad value reads empty.
inline float radarHealthFrac(float health)
{
    if (!std::isfinite(health) || health <= 0.f) return 0.f;
    if (health >= 100.f) return 1.f;
    return health / 100.f;
}

// 1.55.0: radar icon style: 0 dot (the old rule), 1 arrow, 2 ring. A bad
// value falls back to the dot.
inline int radarIconKind(int style)
{
    if (style < 0) return 0;
    if (style > 2) return 2;
    return style;
}

// 1.55.0: direction for the arrow icon. It follows the heading when known,
// else it points up.
inline void radarIconDir(bool hasHeading, float headingX, float headingY, float& x, float& y)
{
    if (hasHeading && std::isfinite(headingX) && std::isfinite(headingY)) {
        const float len = std::sqrt(headingX * headingX + headingY * headingY);
        if (len > 1e-4f) {
            x = headingX / len;
            y = headingY / len;
            return;
        }
    }
    x = 0.f;
    y = -1.f;
}

// 1.56.0: radar distance rings. Two rings sit at one third and two thirds of
// the range, with a short label in meters.
inline float radarRingDistance(float range, int ring)
{
    if (!std::isfinite(range) || !(range > 0.f)) return 0.f;
    if (ring < 1 || ring > 2) return 0.f;
    return range * static_cast<float>(ring) / 3.f;
}

inline std::string radarRingLabel(float range, int ring)
{
    const float dist = radarRingDistance(range, ring);
    if (!(dist > 0.f)) return {};
    char text[32]{};
    std::snprintf(text, sizeof(text), "%.0f m", dist);
    return text;
}

// 1.56.0: radar sweep angle in radians. One turn every 4 seconds; a bad
// clock holds still.
inline float radarSweepAngle(double seconds, double periodSec = 4.0)
{
    if (!std::isfinite(seconds) || !std::isfinite(periodSec) || !(periodSec > 0.0)) return 0.f;
    double turn = seconds / periodSec;
    turn -= std::floor(turn);
    return static_cast<float>(turn * 6.2831853);
}

// 1.57.0: radar auto range. The range follows the farthest shown enemy with
// a 10% margin, rounded up to the next 10 m and clamped to the slider range.
// No enemy keeps the smallest range.
inline float radarAutoRange(float farthest, float minRange = 20.f, float maxRange = 400.f)
{
    if (!std::isfinite(minRange) || !(minRange > 0.f)) minRange = 20.f;
    if (!std::isfinite(maxRange) || maxRange < minRange) maxRange = minRange;
    if (!std::isfinite(farthest) || !(farthest > 0.f)) return minRange;
    float want = std::ceil(farthest * 1.1f / 10.f) * 10.f;
    if (want < minRange) want = minRange;
    if (want > maxRange) want = maxRange;
    return want;
}

// 1.57.0: radar range label, e.g. "120 m". A bad range has no label.
inline std::string radarRangeLabel(float range)
{
    if (!std::isfinite(range) || !(range > 0.f)) return {};
    char text[32]{};
    std::snprintf(text, sizeof(text), "%.0f m", range);
    return text;
}

// 1.57.0: north direction on the radar in screen units (x right, y down).
// North-up mode keeps north at the top; rotate mode turns it with the yaw.
inline void radarNorthDir(bool northUp, float yawDeg, float& x, float& y)
{
    if (northUp) {
        x = 0.f;
        y = -1.f;
        return;
    }
    const float rad = yawDeg * 3.14159265f / 180.f;
    x = -std::sin(rad);
    y = -std::cos(rad);
}

// 1.57.0: radar dot scale by distance. A dot at the centre keeps full size
// and a dot at the radar edge shrinks to 55%. A bad value keeps full size.
inline float radarDotScale(float distance, float range)
{
    if (!std::isfinite(distance) || !std::isfinite(range) || !(range > 0.f) || distance <= 0.f)
        return 1.f;
    float t = distance / range;
    if (t < 0.f) t = 0.f;
    if (t > 1.f) t = 1.f;
    return 1.f - 0.45f * t;
}

} // namespace wraith
