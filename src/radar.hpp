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

// 1.37.0: a radar dot stays inside the round radar. The old square check let
// a dot in the corner sit outside the circle.
inline bool radarInRange(float lx, float lz, float range)
{
    if (!(range > 0.f)) return false;
    if (!std::isfinite(lx) || !std::isfinite(lz)) return false;
    return lx * lx + lz * lz <= range * range;
}

} // namespace wraith
