#pragma once

// One aim tick in screen pixels. The overlay divides the pixel error by the
// smoothing value on each axis, the same rule it always used. Two optional
// limits shape the move:
//
// - deadzone: when the target is closer than this many pixels to the centre,
//   the aim stays still. 0 turns it off.
// - maxStep: the longest step one tick may take, in pixels. A far target then
//   glides in over several ticks instead of jumping across the screen in one.
//   0 turns it off.
//
// Pure math: no Windows type, no ImGui, no game. tests.cpp covers every rule.

#include <cmath>

namespace wraith {

struct AimStep {
    float dx = 0.f;
    float dy = 0.f;
};

// 1.35.0: start delay. The aim waits `delayMs` after the key goes down before
// it moves. 0 or less moves at once, and a bad elapsed time never moves.
inline bool aimDelayReady(double elapsedMs, int delayMs)
{
    if (!(elapsedMs >= 0.0)) return false;
    if (delayMs <= 0) return true;
    return elapsedMs >= static_cast<double>(delayMs);
}

inline AimStep aimStepPixels(float errorX, float errorY, float smoothX, float smoothY,
    float maxStep, float deadzone)
{
    AimStep out;
    if (!std::isfinite(errorX) || !std::isfinite(errorY)) return out;
    if (!std::isfinite(smoothX) || !std::isfinite(smoothY)) return out;
    if (!std::isfinite(maxStep)) maxStep = 0.f;
    if (!std::isfinite(deadzone)) deadzone = 0.f;

    if (deadzone > 0.f) {
        const float error = std::sqrt(errorX * errorX + errorY * errorY);
        if (error < deadzone) return out;
    }

    const float sx = smoothX < 1.f ? 1.f : smoothX;
    const float sy = smoothY < 1.f ? 1.f : smoothY;
    float dx = errorX / sx;
    float dy = errorY / sy;

    if (maxStep > 0.f) {
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length > maxStep) {
            const float scale = maxStep / length;
            dx *= scale;
            dy *= scale;
        }
    }

    out.dx = dx;
    out.dy = dy;
    return out;
}

} // namespace wraith
