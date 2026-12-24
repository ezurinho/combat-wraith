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
#include <vector>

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

// 1.48.0: aim start delay with variance. The aim waits the base delay plus a
// random share of the variance, so the start is not fixed. `roll01` is a
// random value from 0 to 1. A bad roll keeps the base delay, the base clamps
// to 0..500 ms and the variance to 0..200 ms.
inline int aimDelayWaitMs(int delayMs, int varMs, float roll01)
{
    if (delayMs < 0) delayMs = 0;
    if (delayMs > 500) delayMs = 500;
    if (varMs < 0) varMs = 0;
    if (varMs > 200) varMs = 200;
    if (!std::isfinite(roll01)) return delayMs;
    if (roll01 < 0.f) roll01 = 0.f;
    if (roll01 > 1.f) roll01 = 1.f;
    return delayMs + static_cast<int>(std::lround(static_cast<float>(varMs) * roll01));
}

// 1.48.0: aim hold in ms, 0..300. After the aim key goes up the aim keeps
// moving for this long. 0 stops at once.
inline int clampAimHold(int holdMs)
{
    if (holdMs < 0) return 0;
    if (holdMs > 300) return 300;
    return holdMs;
}

// 1.48.0: true while the hold window is still open. A bad clock stops at once.
inline bool aimHoldReady(double nowMs, double releaseAtMs)
{
    if (!std::isfinite(nowMs) || !std::isfinite(releaseAtMs)) return false;
    return nowMs < releaseAtMs;
}

// 1.37.0: trigger wait. The base delay plus a random share of the jitter, so
// the click timing is not fixed. `roll01` is a random value from 0 to 1. A
// bad roll keeps the base delay, and the jitter clamps to 0..200 ms.
inline int triggerWaitMs(int delayMs, int jitterMs, float roll01)
{
    if (delayMs < 0) delayMs = 0;
    if (jitterMs < 0) jitterMs = 0;
    if (jitterMs > 200) jitterMs = 200;
    if (!std::isfinite(roll01)) return delayMs;
    if (roll01 < 0.f) roll01 = 0.f;
    if (roll01 > 1.f) roll01 = 1.f;
    return delayMs + static_cast<int>(std::lround(static_cast<float>(jitterMs) * roll01));
}

// 1.36.0: vertical aim offset. The offset is added to the vertical error in
// pixels: a positive value aims lower, a negative value aims higher. A bad
// error value stays as it is.
inline float aimOffsetError(float errorY, int offsetPx)
{
    if (!std::isfinite(errorY)) return errorY;
    return errorY + static_cast<float>(offsetPx);
}

// 1.36.0: smooth variation. Each tick the smoothing value moves up or down by
// up to `variationPct` percent of itself, so the aim path is not a perfect
// line. `roll` is a random value from -1 to 1. The result never drops below
// 1, and a bad roll keeps the base value.
inline float aimSmoothWithVariation(float smooth, int variationPct, float roll)
{
    if (!std::isfinite(smooth)) return 1.f;
    const float base = smooth < 1.f ? 1.f : smooth;
    if (variationPct <= 0) return base;
    if (variationPct > 50) variationPct = 50;
    if (!std::isfinite(roll)) return base;
    if (roll < -1.f) roll = -1.f;
    if (roll > 1.f) roll = 1.f;
    const float scale = 1.f + roll * (static_cast<float>(variationPct) / 100.f);
    const float out = base * scale;
    return out < 1.f ? 1.f : out;
}

// 1.39.0: aim prediction. A moving target gets a lead point: the point plus
// its speed times the lead time. The speed comes from two positions and the
// time between them. A bad time, a long gap or a speed above the cap gives no
// speed, so a teleport or a bad read never throws the aim away.
struct LeadVec {
    float x = 0.f, y = 0.f, z = 0.f;
};

inline LeadVec aimVelocity(const LeadVec& prev, const LeadVec& cur, double dtMs,
    float maxSpeed = 25.f)
{
    if (!std::isfinite(dtMs) || dtMs < 1.0 || dtMs > 250.0) return {};
    const float dt = static_cast<float>(dtMs / 1000.0);
    if (!(dt > 0.f) || !std::isfinite(dt)) return {};
    const float vx = (cur.x - prev.x) / dt;
    const float vy = (cur.y - prev.y) / dt;
    const float vz = (cur.z - prev.z) / dt;
    if (!std::isfinite(vx) || !std::isfinite(vy) || !std::isfinite(vz)) return {};
    if (!(maxSpeed > 0.f)) maxSpeed = 25.f;
    const float speed = std::sqrt(vx * vx + vy * vy + vz * vz);
    if (speed > maxSpeed) return {};
    return { vx, vy, vz };
}

inline LeadVec aimLeadPoint(const LeadVec& point, const LeadVec& velocity, int leadMs)
{
    if (leadMs <= 0) return point;
    if (leadMs > 200) leadMs = 200;
    const float t = static_cast<float>(leadMs) / 1000.f;
    return { point.x + velocity.x * t, point.y + velocity.y * t, point.z + velocity.z * t };
}

// 1.42.0: smoothing curve. Returns the share of the error to move this tick.
// 0 linear (1 / smooth, the old rule), 1 exp, 2 smoothstep, 3 ease out.
// A smooth value below 1 or a bad value counts as 1, so the aim snaps.
inline float smoothFactor(int mode, float smooth)
{
    if (!std::isfinite(smooth) || smooth < 1.f) smooth = 1.f;
    const float t = 1.f / smooth;
    switch (mode) {
    case 1: return 1.f - std::exp(-t);
    case 2: return t * t * (3.f - 2.f * t);
    case 3: return 1.f - (1.f - t) * (1.f - t);
    default: return t;
    }
}

// 1.64.0: ease curve. Reshapes the step share: 0 off, 1 ease in (slow start,
// fast finish), 2 ease out (fast start, slow finish), 3 ease in out (slow at
// both ends). The share clamps to 0..1, so a bad value never moves too far.
inline float easeFactor(int ease, float share)
{
    if (!std::isfinite(share)) return 0.f;
    if (share < 0.f) share = 0.f;
    if (share > 1.f) share = 1.f;
    switch (ease) {
    case 1: return share * share;
    case 2: return 1.f - (1.f - share) * (1.f - share);
    case 3: return share < 0.5f ? 2.f * share * share
        : 1.f - (-2.f * share + 2.f) * (-2.f * share + 2.f) * 0.5f;
    default: return share;
    }
}

inline AimStep aimStepPixels(float errorX, float errorY, float smoothX, float smoothY,
    float maxStep, float deadzone, int mode = 0, int ease = 0)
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

    float dx = errorX * easeFactor(ease, smoothFactor(mode, smoothX));
    float dy = errorY * easeFactor(ease, smoothFactor(mode, smoothY));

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

// 1.41.0: aim curve. 0 keeps the straight step. 1..100 bends the step by up
// to 26 degrees while the error is large, so the path arcs toward the target
// and straightens as the aim gets close. The step length stays the same.
struct AimVec {
    float dx = 0.f;
    float dy = 0.f;
};

// 1.61.0: aim strength. Scales the whole aim step: 100 keeps the old step
// and lower values pull softer. The value clamps to 10..100.
inline float aimStrengthFactor(int pct)
{
    if (pct < 10) pct = 10;
    if (pct > 100) pct = 100;
    return static_cast<float>(pct) / 100.f;
}

// 1.61.0: vertical scale. Scales the vertical aim step: 100 keeps the old
// step, 0 leaves the vertical to the hand and 200 doubles it. The value
// clamps to 0..200.
inline float aimVerticalFactor(int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 200) pct = 200;
    return static_cast<float>(pct) / 100.f;
}

// 1.61.0: aim spring. A damped spring moves the aim toward the target: the
// step is the spring speed times the tick time and the speed carries across
// ticks. `settleMs` (60..600) sets how long a correction takes and
// `dampingPct` (30..150) sets how it arrives: under 100 overshoots a little,
// 100 lands clean and over 100 drags. A deadzone stops the move and clears
// the speed; maxStep caps the step and the speed together. A bad error or
// time gives no step.
inline int clampAimSettle(int ms)
{
    if (ms < 60) return 60;
    if (ms > 600) return 600;
    return ms;
}

inline int clampAimDamping(int pct)
{
    if (pct < 30) return 30;
    if (pct > 150) return 150;
    return pct;
}

inline AimVec aimSpringStep(float errorX, float errorY, float& velX, float& velY,
    float dtMs, int settleMs, int dampingPct, float maxStep = 0.f, float deadzone = 0.f)
{
    if (!std::isfinite(errorX) || !std::isfinite(errorY)) return {};
    if (!std::isfinite(velX)) velX = 0.f;
    if (!std::isfinite(velY)) velY = 0.f;
    if (!std::isfinite(dtMs) || dtMs <= 0.f) return {};
    if (dtMs > 50.f) dtMs = 50.f;
    if (!std::isfinite(maxStep)) maxStep = 0.f;
    if (!std::isfinite(deadzone)) deadzone = 0.f;
    if (deadzone > 0.f) {
        const float error = std::sqrt(errorX * errorX + errorY * errorY);
        if (error < deadzone) {
            velX = 0.f;
            velY = 0.f;
            return {};
        }
    }
    const float omega = 4000.f / static_cast<float>(clampAimSettle(settleMs));
    const float zeta = static_cast<float>(clampAimDamping(dampingPct)) / 100.f;
    const float dt = dtMs / 1000.f;
    const float ax = omega * omega * errorX - 2.f * zeta * omega * velX;
    const float ay = omega * omega * errorY - 2.f * zeta * omega * velY;
    velX += ax * dt;
    velY += ay * dt;
    float dx = velX * dt;
    float dy = velY * dt;
    if (maxStep > 0.f) {
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length > maxStep) {
            const float scale = maxStep / length;
            dx *= scale;
            dy *= scale;
            velX *= scale;
            velY *= scale;
        }
    }
    return { dx, dy };
}

inline AimVec aimCurveStep(float dx, float dy, int curvePct)
{
    if (curvePct <= 0) return { dx, dy };
    if (curvePct > 100) curvePct = 100;
    const float error = std::sqrt(dx * dx + dy * dy);
    if (!(error > 0.f) || !std::isfinite(error)) return { dx, dy };
    const float t = error >= 200.f ? 1.f : error / 200.f;
    const float angle = static_cast<float>(curvePct) / 100.f * 0.45f * t;
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    return { dx * c - dy * s, dx * s + dy * c };
}

// 1.41.0: aim activation. mode 0 uses the aim key (hold, or toggle when
// aimToggle is on), mode 1 uses the aim key or the trigger key, mode 2 is
// always on. The latch only changes in toggle mode.
inline bool aimActive(int mode, bool aimToggle, bool aimKeyDown, bool triggerKeyDown,
    bool& latched, bool wasDown)
{
    if (mode == 2) return true;
    if (mode == 1) return aimKeyDown || triggerKeyDown;
    if (aimToggle) {
        if (aimKeyDown && !wasDown) latched = !latched;
        return latched;
    }
    return aimKeyDown;
}

// 1.41.0: aim range. 0 or less uses the ESP max distance.
inline float aimRange(float aimDistance, float maxDistance)
{
    return aimDistance > 0.f ? aimDistance : maxDistance;
}

// 1.42.0: trigger activation. mode 0 uses the trigger key (hold, or toggle
// when triggerToggle is on), mode 1 toggle, mode 2 always on. The latch only
// changes in toggle mode.
inline bool triggerActive(int mode, bool triggerToggle, bool keyDown, bool& latched,
    bool wasDown)
{
    if (mode == 2) return true;
    if (mode == 1 || triggerToggle) {
        if (keyDown && !wasDown) latched = !latched;
        return latched;
    }
    return keyDown;
}

// 1.42.0: trigger on box entry. When entryOnly is on, the trigger fires only
// on the tick a target enters the box, not every tick while it stays inside.
inline bool triggerEntry(bool inside, bool wasInside, bool entryOnly)
{
    if (!entryOnly) return inside;
    return inside && !wasInside;
}

// 1.43.0: trigger react delay. The trigger waits `reactMs` after a target
// enters the box before the first shot. 0 or less fires at once, and a bad
// elapsed time never fires.
inline bool triggerReactReady(double insideMs, int reactMs)
{
    if (!(insideMs >= 0.0)) return false;
    if (reactMs <= 0) return true;
    if (reactMs > 500) reactMs = 500;
    return insideMs >= static_cast<double>(reactMs);
}

// 1.61.0: trigger react delay with variance. Each entry waits the base react
// delay plus a random share of the variance, so the first shot is not fixed.
// `roll01` is a random value from 0 to 1. A bad roll keeps the base delay,
// the base clamps to 0..500 ms and the variance to 0..200 ms.
inline int triggerReactWaitMs(int reactMs, int varMs, float roll01)
{
    if (reactMs < 0) reactMs = 0;
    if (reactMs > 500) reactMs = 500;
    if (varMs < 0) varMs = 0;
    if (varMs > 200) varMs = 200;
    if (!std::isfinite(roll01)) return reactMs;
    if (roll01 < 0.f) roll01 = 0.f;
    if (roll01 > 1.f) roll01 = 1.f;
    return reactMs + static_cast<int>(std::lround(static_cast<float>(varMs) * roll01));
}

// 1.43.0: trigger hold time. The mouse button stays down for this many ms
// per shot. 0 keeps the old quick tap, and the value clamps to 0..200.
inline int triggerHoldMs(int holdMs)
{
    if (holdMs < 0) return 0;
    if (holdMs > 200) return 200;
    return holdMs;
}

// 1.48.0: trigger hold time with variance. The button stays down for the base
// hold plus a random share of the variance, so the click length is not fixed.
// `roll01` is a random value from 0 to 1. A bad roll keeps the base hold, the
// base clamps to 0..200 ms and the variance to 0..100 ms.
inline int triggerHoldWithVar(int holdMs, int varMs, float roll01)
{
    const int base = triggerHoldMs(holdMs);
    if (varMs < 0) varMs = 0;
    if (varMs > 100) varMs = 100;
    if (!std::isfinite(roll01)) return base;
    if (roll01 < 0.f) roll01 = 0.f;
    if (roll01 > 1.f) roll01 = 1.f;
    return base + static_cast<int>(std::lround(static_cast<float>(varMs) * roll01));
}

// 1.43.0: true when the held mouse button is due to go up.
inline bool triggerReleaseDue(double nowMs, double releaseMs)
{
    if (!std::isfinite(nowMs) || !std::isfinite(releaseMs)) return false;
    return nowMs >= releaseMs;
}

// 1.43.0: aim jitter. Each tick adds a random offset from -jitter to jitter
// pixels to the aim error. `roll` is a random value from -1 to 1. 0 keeps
// the error, and the jitter clamps to 0..10 px.
inline float aimJitterPx(int jitterPx, float roll)
{
    if (jitterPx <= 0) return 0.f;
    if (jitterPx > 10) jitterPx = 10;
    if (!std::isfinite(roll)) return 0.f;
    if (roll < -1.f) roll = -1.f;
    if (roll > 1.f) roll = 1.f;
    return static_cast<float>(jitterPx) * roll;
}

// 1.44.0: trigger shot cooldown. The trigger waits `cooldownMs` after the last
// shot before the next one. 0 or less fires at once, the value clamps to
// 0..1000 ms, and a bad clock never fires.
inline bool triggerCooldownReady(double nowMs, double lastShotMs, int cooldownMs)
{
    if (cooldownMs <= 0) return true;
    if (cooldownMs > 1000) cooldownMs = 1000;
    if (!std::isfinite(nowMs) || !std::isfinite(lastShotMs)) return false;
    return nowMs - lastShotMs >= static_cast<double>(cooldownMs);
}

// 1.44.0: trigger hit chance. `roll01` is a random value from 0 to 1. 100
// always fires, 0 never fires, and a bad roll fires so a bad random value
// never stops the trigger.
inline bool triggerChanceRoll(int chancePct, float roll01)
{
    if (chancePct >= 100) return true;
    if (chancePct <= 0) return false;
    if (!std::isfinite(roll01)) return true;
    if (roll01 < 0.f) roll01 = 0.f;
    if (roll01 > 1.f) roll01 = 1.f;
    return roll01 * 100.f < static_cast<float>(chancePct);
}

// 1.44.0: aim overshoot. On a big snap (error of 120 px or more) there is a
// 15% chance the step passes the target by `overshootPct` percent, so the
// next tick corrects back. 0 keeps the step, and the value clamps to 0..30.
inline float aimOvershootFactor(int overshootPct, float errorPx, float roll01)
{
    if (overshootPct <= 0) return 1.f;
    if (overshootPct > 30) overshootPct = 30;
    if (!std::isfinite(errorPx) || errorPx < 120.f) return 1.f;
    if (!std::isfinite(roll01)) return 1.f;
    if (roll01 < 0.f || roll01 >= 0.15f) return 1.f;
    return 1.f + static_cast<float>(overshootPct) / 100.f;
}

// 1.44.0: sticky FOV. The locked target stays while it is inside the FOV
// times `stickPct` percent. 100 keeps the old FOV edge, 0 drops the target at
// once, and the value clamps to 0..300.
inline float stickyFov(float fovPx, int stickPct)
{
    if (!std::isfinite(fovPx) || fovPx <= 0.f) return fovPx;
    if (stickPct < 0) stickPct = 0;
    if (stickPct > 300) stickPct = 300;
    return fovPx * static_cast<float>(stickPct) / 100.f;
}

// 1.45.0: aim axis. 0 moves both axes (the old rule), 1 horizontal only,
// 2 vertical only. Any other value moves both.
inline AimStep aimAxisStep(float dx, float dy, int axis)
{
    if (axis == 1) return { dx, 0.f };
    if (axis == 2) return { 0.f, dy };
    return { dx, dy };
}

// 1.45.0: aim flick. On a new target lock there is a `flickPct` percent
// chance to use a fast flick (smooth 1) for that tick. 0 never flicks, 100
// always flicks, and a bad roll never flicks.
inline bool aimFlickRoll(int flickPct, float roll01)
{
    if (flickPct <= 0) return false;
    if (flickPct >= 100) return true;
    if (!std::isfinite(roll01)) return false;
    if (roll01 < 0.f) roll01 = 0.f;
    if (roll01 > 1.f) roll01 = 1.f;
    return roll01 * 100.f < static_cast<float>(flickPct);
}

// 1.45.0: trigger still check. True when the local player moves at or below
// `maxSpeed` meters per second between two body points. A bad time or a
// teleport (above 30 m/s) counts as still, so a bad read never blocks the
// trigger.
inline bool localStill(const LeadVec& prev, const LeadVec& cur, double dtMs,
    float maxSpeed = 0.8f)
{
    if (!(maxSpeed > 0.f)) maxSpeed = 0.8f;
    if (!std::isfinite(dtMs) || dtMs < 1.0 || dtMs > 250.0) return true;
    const float dt = static_cast<float>(dtMs / 1000.0);
    if (!(dt > 0.f)) return true;
    const float dx = cur.x - prev.x;
    const float dy = cur.y - prev.y;
    const float dz = cur.z - prev.z;
    const float speed = std::sqrt(dx * dx + dy * dy + dz * dz) / dt;
    if (!std::isfinite(speed)) return true;
    if (speed > 30.f) return true;
    return speed <= maxSpeed;
}

// 1.46.0: target switch pause. After the locked target changes the aim waits
// `switchMs` before it moves. 0 or less moves at once, the value clamps to
// 0..300 ms, and a bad elapsed time never moves.
inline bool aimSwitchReady(double sinceSwitchMs, int switchMs)
{
    if (!(sinceSwitchMs >= 0.0)) return false;
    if (switchMs <= 0) return true;
    if (switchMs > 300) switchMs = 300;
    return sinceSwitchMs >= static_cast<double>(switchMs);
}

// 1.46.0: trigger grounded check. True when the local player moves up or down
// slower than `maxUpSpeed` meters per second between two body points. A bad
// time or a teleport (above 30 m/s) counts as grounded, so a bad read never
// blocks the trigger.
inline bool localGrounded(const LeadVec& prev, const LeadVec& cur, double dtMs,
    float maxUpSpeed = 2.0f)
{
    if (!(maxUpSpeed > 0.f)) maxUpSpeed = 2.0f;
    if (!std::isfinite(dtMs) || dtMs < 1.0 || dtMs > 250.0) return true;
    const float dt = static_cast<float>(dtMs / 1000.0);
    if (!(dt > 0.f)) return true;
    const float dx = cur.x - prev.x;
    const float dy = cur.y - prev.y;
    const float dz = cur.z - prev.z;
    const float speed = std::sqrt(dx * dx + dy * dy + dz * dz) / dt;
    if (!std::isfinite(speed)) return true;
    if (speed > 30.f) return true;
    return std::fabs(dy) / dt <= maxUpSpeed;
}

// 1.47.0: aim tremor. A slow hand wobble added to the aim error. `phase` is
// the axis phase in radians (0 for x, about 1.57 for y) and `nowMs` is the
// clock in ms. 0 keeps the error, the value clamps to 0..5 px, and a bad
// clock or phase gives no wobble.
inline float aimTremorPx(int tremorPx, double nowMs, float phase)
{
    if (tremorPx <= 0) return 0.f;
    if (tremorPx > 5) tremorPx = 5;
    if (!std::isfinite(nowMs) || !std::isfinite(phase)) return 0.f;
    return static_cast<float>(tremorPx) * std::sin(static_cast<float>(nowMs) * 0.006f + phase);
}

// 1.47.0: recoil pull. While the left button is held the mouse moves down by
// `pullPct` percent of 2 px per 8 ms tick, with a small random share from
// `roll01` (0..1) so the pull is not a fixed line. 0 keeps the mouse still,
// the value clamps to 0..100, and a bad time or roll keeps the base step.
inline float recoilStep(int pullPct, float roll01, float dtMs = 8.f)
{
    if (pullPct <= 0) return 0.f;
    if (pullPct > 100) pullPct = 100;
    if (!std::isfinite(dtMs) || dtMs <= 0.f) dtMs = 8.f;
    if (dtMs > 40.f) dtMs = 40.f;
    float jitter = 1.f;
    if (std::isfinite(roll01)) {
        if (roll01 < 0.f) roll01 = 0.f;
        if (roll01 > 1.f) roll01 = 1.f;
        jitter = 0.8f + 0.4f * roll01;
    }
    return static_cast<float>(pullPct) / 100.f * 2.f * (dtMs / 8.f) * jitter;
}

// 1.66.0: recoil return. After the left button goes up the mouse moves
// back up by the pulled amount, fast at first and slow at the end; most of
// it is back in about 250 ms. `pulledPx` is the pixels pulled down so far;
// the step is negative (up) and never passes zero. 0 or less return percent
// gives no step.
inline float recoilReturnStep(float pulledPx, int returnPct, float dtMs = 8.f)
{
    if (!std::isfinite(pulledPx) || pulledPx <= 0.f) return 0.f;
    if (returnPct <= 0) return 0.f;
    if (returnPct > 100) returnPct = 100;
    if (!std::isfinite(dtMs) || dtMs <= 0.f) dtMs = 8.f;
    if (dtMs > 40.f) dtMs = 40.f;
    float share = static_cast<float>(returnPct) / 100.f * (dtMs / 100.f);
    if (share > 1.f) share = 1.f;
    return -pulledPx * share;
}

// 1.49.0: trigger block key. While the block key is held the trigger holds
// its fire. 0 or less means no block key, so the trigger is never blocked.
inline bool triggerBlocked(int blockKey, bool blockDown)
{
    if (blockKey <= 0) return false;
    return blockDown;
}

// 1.49.0: trigger burst. A burst is 1..5 shots; 1 keeps single shots. The
// pause after a burst clamps to 0..1000 ms.
inline int clampBurst(int shots)
{
    if (shots < 1) return 1;
    if (shots > 5) return 5;
    return shots;
}

inline int clampBurstPause(int pauseMs)
{
    if (pauseMs < 0) return 0;
    if (pauseMs > 1000) return 1000;
    return pauseMs;
}

// 1.49.0: true when the burst has fired all its shots.
inline bool triggerBurstDone(int shots, int burst)
{
    return shots >= clampBurst(burst);
}

// 1.49.0: true when the pause after a burst is over. A bad clock never blocks
// the trigger.
inline bool triggerBurstReady(double nowMs, double pauseUntilMs)
{
    if (!std::isfinite(nowMs) || !std::isfinite(pauseUntilMs)) return true;
    return nowMs >= pauseUntilMs;
}

// 1.49.0: trigger magnet. The pull clamps to 0..100 percent. Each tick the
// mouse moves a share of the error toward the target, capped at 10 px, so the
// pull is a gentle nudge and never a snap.
inline int clampMagnet(int pct)
{
    if (pct < 0) return 0;
    if (pct > 100) return 100;
    return pct;
}

inline AimVec magnetStep(float errorX, float errorY, int pct)
{
    const int value = clampMagnet(pct);
    if (value <= 0) return {};
    if (!std::isfinite(errorX) || !std::isfinite(errorY)) return {};
    const float share = static_cast<float>(value) / 100.f * 0.2f;
    float dx = errorX * share;
    float dy = errorY * share;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length > 10.f) {
        const float scale = 10.f / length;
        dx *= scale;
        dy *= scale;
    }
    return { dx, dy };
}

// 1.50.0: aim 360. On returns a huge screen radius, so the aimbot ignores
// the FOV circle and can pick any target on screen. Off keeps the FOV radius.
inline float aimFovFor(bool aim360, float fov)
{
    if (aim360) return 1e6f;
    if (!std::isfinite(fov) || fov < 0.f) return 0.f;
    return fov;
}

// 1.58.0: aim fov scale. When the camera fov changes (scope or zoom), the
// pixel fov scales by tan(camFov / 2) / tan(baseFov / 2), so the same circle
// covers the same angle. A bad value keeps the plain fov.
inline float scaledAimFov(float fovPx, float camFovY, float baseFov = 60.f)
{
    if (!std::isfinite(fovPx) || fovPx <= 0.f) return fovPx;
    if (!std::isfinite(camFovY) || camFovY <= 1.f || camFovY >= 179.f) return fovPx;
    if (!std::isfinite(baseFov) || baseFov <= 1.f || baseFov >= 179.f) return fovPx;
    const float ratio = std::tan(camFovY * 3.14159265f / 360.f)
        / std::tan(baseFov * 3.14159265f / 360.f);
    if (!std::isfinite(ratio) || !(ratio > 0.f)) return fovPx;
    float out = fovPx * ratio;
    if (out < 4.f) out = 4.f;
    if (out > 1200.f) out = 1200.f;
    return out;
}

// 1.58.0: trigger distance. 0 keeps the aim range; a positive value caps it.
inline float triggerRange(float triggerDistance, float aimRange)
{
    if (!std::isfinite(triggerDistance) || triggerDistance <= 0.f) return aimRange;
    if (!std::isfinite(aimRange) || aimRange <= 0.f) return triggerDistance;
    return triggerDistance < aimRange ? triggerDistance : aimRange;
}

// 1.59.0: fov height. 100 keeps the circle; lower makes a flat ellipse and
// higher a tall one. The value clamps to 50..150.
inline int clampFovHeight(int pct)
{
    if (pct < 50) return 50;
    if (pct > 150) return 150;
    return pct;
}

// 1.59.0: vertical fov radius in pixels for a height percent.
inline float fovRadiusY(float fovPx, int heightPct)
{
    if (!std::isfinite(fovPx) || fovPx <= 0.f) return 0.f;
    return fovPx * static_cast<float>(clampFovHeight(heightPct)) / 100.f;
}

// 1.59.0: normalized distance from the fov centre. 1 is the ring edge for a
// circle and for an ellipse, so the same check works for both.
inline float fovNormDistance(float dx, float dy, float rx, float ry)
{
    if (!std::isfinite(dx) || !std::isfinite(dy)) return 1e9f;
    if (!(rx > 0.f) || !(ry > 0.f)) return 1e9f;
    const float nx = dx / rx;
    const float ny = dy / ry;
    return std::sqrt(nx * nx + ny * ny);
}

// 1.59.0: aim edge. Scales the aim step by how near the target is to the fov
// edge: full strength at the centre and edgePct/100 at the ring. 100 keeps
// the old full strength everywhere.
// 1.61.0: edge curve shapes the fade: 0 soft (the old t^2 rule), 1 linear
// (t) and 2 sharp (t^4, almost nothing until the aim is close).
inline float aimEdgeFactor(float normDist, int edgePct, int curve = 0)
{
    if (!std::isfinite(normDist)) return 1.f;
    int pct = edgePct < 0 ? 0 : edgePct > 100 ? 100 : edgePct;
    if (pct >= 100) return 1.f;
    float t = normDist;
    if (!(t > 0.f)) return 1.f;
    if (t > 1.f) t = 1.f;
    float shape = t * t;
    if (curve == 1) shape = t;
    else if (curve == 2) shape = t * t * t * t;
    return 1.f - (1.f - static_cast<float>(pct) / 100.f) * shape;
}

// 1.63.0: dynamic fov. The aim fov grows when the nearest enemy is closer
// than rangeM, up to maxPct percent of the base fov. A closer enemy gives a
// bigger fov; no enemy or a far one keeps the base fov.
inline int clampDynamicRange(int meters)
{
    if (meters < 10) return 10;
    if (meters > 200) return 200;
    return meters;
}

inline int clampDynamicMax(int pct)
{
    if (pct < 100) return 100;
    if (pct > 300) return 300;
    return pct;
}

inline float dynamicAimFov(float baseFov, bool enabled, float nearestM, int rangeM, int maxPct)
{
    if (!enabled || !std::isfinite(baseFov) || !(baseFov > 0.f)) return baseFov;
    if (!std::isfinite(nearestM) || !(nearestM > 0.f)) return baseFov;
    const float range = static_cast<float>(clampDynamicRange(rangeM));
    if (nearestM >= range) return baseFov;
    const float maxFactor = static_cast<float>(clampDynamicMax(maxPct)) / 100.f;
    const float t = 1.f - nearestM / range;
    return baseFov * (1.f + (maxFactor - 1.f) * t);
}

// 1.64.0: precision fov. While the precision key is held the aim fov
// shrinks to the precision size, but never grows past the current fov.
inline int clampPrecisionFov(int px)
{
    if (px < 10) return 10;
    if (px > 600) return 600;
    return px;
}

inline float precisionAimFov(float fov, bool held, int precisionPx)
{
    if (!held || !std::isfinite(fov) || !(fov > 0.f)) return fov;
    const float p = static_cast<float>(clampPrecisionFov(precisionPx));
    return p < fov ? p : fov;
}

// 1.64.0: the aim fov the pick and the ring share: the base fov, the camera
// scale, the dynamic growth and the precision shrink.
inline float effectiveAimFov(float baseFov, float camFovY, bool scale, bool dynamicOn,
    float nearestM, int rangeM, int maxPct, bool precisionHeld, int precisionPx)
{
    float fov = scale ? scaledAimFov(baseFov, camFovY) : baseFov;
    if (dynamicOn) fov = dynamicAimFov(fov, true, nearestM, rangeM, maxPct);
    return precisionAimFov(fov, precisionHeld, precisionPx);
}

// 1.63.0: bone cycle. 0 keeps the picked bone; above 0 the aim bone steps
// through head, neck and chest every cycleMs, so the aim point moves on the
// upper body instead of sitting on one spot.
inline int boneCycleIndex(int baseBone, int cycleMs, double nowMs)
{
    const int base = baseBone < 0 ? 0 : baseBone > 4 ? 4 : baseBone;
    if (cycleMs <= 0 || !std::isfinite(nowMs)) return base;
    const int step = static_cast<int>(nowMs / static_cast<double>(cycleMs));
    const int idx = (base + step) % 3;
    return idx < 0 ? idx + 3 : idx;
}

// 1.64.0: bone blend. When the bone changes, the aim point moves from the
// old bone point to the new one over blendMs. 0 jumps at once and a bad time
// counts as done.
inline float boneBlendT(double sinceMs, int blendMs)
{
    if (blendMs <= 0 || !std::isfinite(sinceMs)) return 1.f;
    const float t = static_cast<float>(sinceMs / static_cast<double>(blendMs));
    if (t < 0.f) return 0.f;
    if (t > 1.f) return 1.f;
    return t;
}

// 1.65.0: aim once. The aim pulls to the target once per key press and stops
// after it reaches the target, until the key goes up and down again.
inline bool aimOnceReached(float errorLen, float deadzone)
{
    if (!std::isfinite(errorLen)) return false;
    float reach = std::isfinite(deadzone) && deadzone > 0.f ? deadzone : 0.f;
    if (reach < 1.5f) reach = 1.5f;
    return errorLen <= reach;
}

inline bool aimOnceBlocks(bool aimOnce, bool done)
{
    return aimOnce && done;
}

// 1.65.0: loss grace. After the locked target drops, the aim may recover the
// same target for graceMs. 0 turns the grace off.
inline int clampLossGrace(int ms)
{
    if (ms < 0) return 0;
    if (ms > 1000) return 1000;
    return ms;
}

inline bool lossGraceActive(int graceMs, double nowMs, double lostAtMs)
{
    if (clampLossGrace(graceMs) <= 0) return false;
    if (!std::isfinite(nowMs) || !std::isfinite(lostAtMs) || lostAtMs <= 0.0) return false;
    if (nowMs < lostAtMs) return false;
    return nowMs - lostAtMs <= static_cast<double>(clampLossGrace(graceMs));
}

// 1.65.0: max speed. A hard cap on the aim step in pixels per second, so a
// big error can never move the mouse faster than a hand could. 0 is off.
inline int clampAimSpeed(int pxPerSec)
{
    if (pxPerSec < 0) return 0;
    if (pxPerSec > 2000) return 2000;
    return pxPerSec;
}

inline AimStep aimSpeedCap(float dx, float dy, int maxSpeedPx, double dtMs)
{
    AimStep out{ dx, dy };
    if (!std::isfinite(dx) || !std::isfinite(dy)) return AimStep{};
    const int cap = clampAimSpeed(maxSpeedPx);
    if (cap <= 0 || !std::isfinite(dtMs) || dtMs <= 0.0) return out;
    const float maxLen = static_cast<float>(cap) * static_cast<float>(dtMs) / 1000.f;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len > maxLen && len > 0.f) {
        const float scale = maxLen / len;
        out.dx = dx * scale;
        out.dy = dy * scale;
    }
    return out;
}

// 1.66.0: aim path preview. Simulates the aim step from a start error to
// the target with the current settings and returns the path points relative
// to the target (0, 0). The first point is the start error and the last
// point is where the aim stops. Pure math so the menu preview and tests
// share it.
struct AimPathPoint {
    float x = 0.f;
    float y = 0.f;
};

inline std::vector<AimPathPoint> aimPathPreview(float errorX, float errorY,
    float smoothX, float smoothY, int mode, int ease, int curvePct,
    int strengthPct, int verticalPct, float maxStep, bool spring, int settleMs,
    int dampingPct, int speedPx = 0, int steps = 48)
{
    std::vector<AimPathPoint> out;
    if (!std::isfinite(errorX) || !std::isfinite(errorY)) return out;
    if (!std::isfinite(maxStep)) maxStep = 0.f;
    if (steps < 1) steps = 1;
    if (steps > 200) steps = 200;
    float ex = errorX;
    float ey = errorY;
    out.push_back({ ex, ey });
    float velX = 0.f;
    float velY = 0.f;
    const float strength = aimStrengthFactor(strengthPct);
    const float vertical = aimVerticalFactor(verticalPct);
    const float dtMs = 8.f;
    for (int i = 0; i < steps; ++i) {
        if (std::sqrt(ex * ex + ey * ey) < 0.5f) break;
        float dx = 0.f;
        float dy = 0.f;
        if (spring) {
            const AimVec s = aimSpringStep(ex * strength, ey * strength * vertical,
                velX, velY, dtMs, settleMs, dampingPct, maxStep, 0.f);
            dx = s.dx;
            dy = s.dy;
        } else {
            const AimStep s = aimStepPixels(ex, ey, smoothX, smoothY, maxStep, 0.f, mode, ease);
            dx = s.dx * strength;
            dy = s.dy * strength * vertical;
        }
        const AimVec curved = aimCurveStep(dx, dy, curvePct);
        const AimStep capped = aimSpeedCap(curved.dx, curved.dy, speedPx, dtMs);
        ex -= capped.dx;
        ey -= capped.dy;
        out.push_back({ ex, ey });
    }
    return out;
}

// 1.65.0: aim time. The aim corrects for limitMs after the key goes down.
// 0 keeps the aim on for the whole press.
inline int clampAimTime(int ms)
{
    if (ms < 0) return 0;
    if (ms > 2000) return 2000;
    return ms;
}

inline bool aimTimeReady(double elapsedMs, int limitMs)
{
    const int limit = clampAimTime(limitMs);
    if (limit <= 0) return true;
    if (!std::isfinite(elapsedMs)) return true;
    return elapsedMs <= static_cast<double>(limit);
}

// 1.65.0: mouse blend. The aim only corrects while the hand moves the mouse.
// The window keeps a short pause from stopping the aim mid move.
inline bool mouseBlendReady(bool blend, double nowMs, double lastMoveMs, int windowMs = 150)
{
    if (!blend) return true;
    if (!std::isfinite(nowMs) || !std::isfinite(lastMoveMs) || lastMoveMs <= 0.0) return false;
    if (nowMs < lastMoveMs) return false;
    return nowMs - lastMoveMs <= static_cast<double>(windowMs);
}

// 1.65.0: active list corner, 0 top left, 1 top right, 2 bottom left,
// 3 bottom right.
inline int clampActiveCorner(int corner)
{
    if (corner < 0) return 0;
    if (corner > 3) return 3;
    return corner;
}

// 1.50.0: feature key edge. True on the tick a key goes down.
inline bool togglePressed(bool wasDown, bool down)
{
    return down && !wasDown;
}

// 1.51.0: feature key mode. Toggle mode flips the switch on the press edge;
// hold mode keeps the switch on only while the key is down.
inline bool featureKeyNext(bool hold, bool down, bool wasDown, bool current)
{
    if (hold) return down;
    return togglePressed(wasDown, down) ? !current : current;
}

} // namespace wraith
