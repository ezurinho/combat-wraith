#pragma once

// 1.55.0: compass bar math. Pure helpers so tests.cpp can check the strip
// without ImGui, a GPU or the game.
//
// North is +z and east is +x, the same axes the radar and the camera use.

#include "sdk.hpp"

#include <cmath>

namespace wraith {

// Degrees folded into 0..360. A bad value reads 0.
inline float compassNormalize(float deg)
{
    if (!std::isfinite(deg)) return 0.f;
    float out = std::fmod(deg, 360.f);
    if (out < 0.f) out += 360.f;
    if (out >= 360.f) out -= 360.f;
    return out;
}

// Signed turn from the camera yaw to a bearing, -180..180. Positive is right.
inline float compassOffset(float bearingDeg, float yawDeg)
{
    float out = compassNormalize(bearingDeg) - compassNormalize(yawDeg);
    if (out > 180.f) out -= 360.f;
    if (out < -180.f) out += 360.f;
    return out;
}

// Screen x for a mark on the strip, or -1 when the mark is outside the span.
inline float compassX(float offsetDeg, float halfSpanDeg, float width)
{
    if (!std::isfinite(offsetDeg) || !std::isfinite(halfSpanDeg) || !std::isfinite(width))
        return -1.f;
    if (!(halfSpanDeg > 0.f) || !(width > 0.f)) return -1.f;
    if (offsetDeg < -halfSpanDeg || offsetDeg > halfSpanDeg) return -1.f;
    return (offsetDeg / halfSpanDeg * 0.5f + 0.5f) * width;
}

// Bearing in degrees from one world point to another.
inline float compassBearing(const Vec3& from, const Vec3& to)
{
    const float dx = to.x - from.x;
    const float dz = to.z - from.z;
    if (!std::isfinite(dx) || !std::isfinite(dz)) return 0.f;
    if (dx == 0.f && dz == 0.f) return 0.f;
    return compassNormalize(std::atan2(dx, dz) * 180.f / 3.14159265f);
}

// The eight main compass points, 45 degrees each.
inline const char* compassCardinal(float deg)
{
    static const char* names[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    const float norm = compassNormalize(deg);
    const int idx = static_cast<int>(std::floor((norm + 22.5f) / 45.f)) % 8;
    return names[idx];
}

} // namespace wraith
