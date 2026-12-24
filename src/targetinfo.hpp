#pragma once

#include "aim_curve.hpp"
#include "esp_shape.hpp"
#include "sdk.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace wraith {

struct ClosestTarget {
    bool found = false;
    uintptr_t root = 0;
    float distance = 0.f;
    float health = -1.f;
    int team = 0;
};

// The HUD line uses the same filter as the ESP: the local player never counts,
// and with the team check on a real teammate is skipped. Distance 0 means the
// list has no usable target.
inline ClosestTarget closestTarget(const std::vector<Player>& players, uintptr_t me,
    bool teamCheck, int myTeam, float maxDistance)
{
    ClosestTarget best{};
    for (const Player& player : players) {
        if (player.root == me) continue;
        if (teamCheck && player.team != 0 && player.team == myTeam) continue;
        if (!std::isfinite(player.distance) || !(player.distance > 0.f)) continue;
        if (maxDistance > 0.f && player.distance > maxDistance) continue;
        if (best.found && player.distance >= best.distance) continue;
        best.found = true;
        best.root = player.root;
        best.distance = player.distance;
        best.health = player.health;
        best.team = player.team;
    }
    return best;
}

inline std::string closestTargetText(const ClosestTarget& target)
{
    if (!target.found || !std::isfinite(target.distance) || target.distance < 0.f)
        return "closest none";
    char text[96]{};
    if (target.health >= 0.f) {
        std::snprintf(text, sizeof(text), "closest %.0f m  hp %.0f%%",
            target.distance, target.health > 100.f ? 100.f : target.health);
    } else {
        std::snprintf(text, sizeof(text), "closest %.0f m  hp ?", target.distance);
    }
    return text;
}

// 1.56.0: target HUD line near the crosshair. Empty when there is no target.
inline std::string targetHudText(const ClosestTarget& target)
{
    if (!target.found || !std::isfinite(target.distance) || target.distance < 0.f) return {};
    char text[96]{};
    if (target.health >= 0.f) {
        std::snprintf(text, sizeof(text), "target %.0f m  hp %.0f%%",
            target.distance, target.health > 100.f ? 100.f : target.health);
    } else {
        std::snprintf(text, sizeof(text), "target %.0f m  hp ?", target.distance);
    }
    return text;
}

// 1.58.0: target HUD line with the target speed, e.g. "target 12 m  hp 87%
// spd 4.2". A missing speed reads "spd ?" and no target gives no line.
inline std::string targetHudSpeedText(const ClosestTarget& target, float speedMps, bool known)
{
    std::string out = targetHudText(target);
    if (out.empty()) return out;
    if (!known || !std::isfinite(speedMps) || speedMps < 0.f) {
        out += "  spd ?";
        return out;
    }
    char text[32]{};
    std::snprintf(text, sizeof(text), "  spd %.1f", speedMps);
    out += text;
    return out;
}

// 1.57.0: target HUD health bar fraction, 0..1. Unknown or bad health reads 0.
inline float targetHudHealthFrac(float health)
{
    if (!std::isfinite(health) || health <= 0.f) return 0.f;
    if (health >= 100.f) return 1.f;
    return health / 100.f;
}

// ---- aim target pick -------------------------------------------------------

// 1.30.0: the aim target can favor the player closest to the crosshair (the
// old rule), the nearest player in the world, or the player with the lowest
// health. The three choices match the priority lists other aim tools ship.
// 1.65.0: combined weighs the screen distance with the world distance.
enum AimPriority {
    aimCrosshair = 0,
    aimNearest = 1,
    aimLowestHealth = 2,
    aimCombined = 3,
    aimPriorityCount = 4,
};

inline int clampAimPriority(int priority)
{
    if (priority < 0) return aimCrosshair;
    if (priority >= aimPriorityCount) return aimCombined;
    return priority;
}

inline const char* aimPriorityName(int priority)
{
    switch (clampAimPriority(priority)) {
    case aimNearest: return "nearest";
    case aimLowestHealth: return "health";
    case aimCombined: return "combined";
    default: return "crosshair";
    }
}

// 1.65.0: combined score. Screen pixels times world metres, so a close enemy
// slightly off the crosshair can beat a far one right on it. A missing
// distance falls back to the screen distance alone.
inline float aimCombinedScore(float screenDistance, float distance)
{
    if (!std::isfinite(screenDistance) || screenDistance < 0.f) screenDistance = 0.f;
    if (!std::isfinite(distance) || !(distance > 0.f)) return screenDistance;
    return screenDistance * distance;
}

// 1.35.0: aim point. Head is the default (head when known, else body); body
// aims at the body point when it is known, else the head.
// 1.46.0: the body point is the chest transform, so the extra points follow
// the head-to-body line: 1 chest (the old body point), 2 neck, 3 waist and
// 4 legs.
enum AimPoint {
    aimHead = 0,
    aimBody = 1,
    aimNeck = 2,
    aimWaist = 3,
    aimLegs = 4,
    aimPointCount = 5,
};

inline int clampAimPoint(int point)
{
    return point >= 0 && point < aimPointCount ? point : aimHead;
}

inline const char* aimPointName(int point)
{
    switch (clampAimPoint(point)) {
    case aimBody: return "chest";
    case aimNeck: return "neck";
    case aimWaist: return "waist";
    case aimLegs: return "legs";
    default: return "head";
    }
}

// 1.46.0: the aim point for one player. `head` and `body` are the two points
// the game gives us; neck sits 35% of the way from the head to the body,
// waist 55% past the body and legs 110% past the body, so every bone stays on
// the same torso line. A missing head or body point falls back to the other.
inline Vec3 aimBonePoint(const Vec3& head, const Vec3& body, int point)
{
    const int mode = clampAimPoint(point);
    if (mode == aimHead) return head;
    if (mode == aimBody) return body;
    const float t = mode == aimNeck ? 0.35f : (mode == aimWaist ? 0.55f : 1.1f);
    const Vec3 base = mode == aimNeck ? head : body;
    const Vec3 dir{ body.x - head.x, body.y - head.y, body.z - head.z };
    return { base.x + dir.x * t, base.y + dir.y * t, base.z + dir.z * t };
}

// 1.49.0: random bone. `roll01` is a random value from 0 to 1; the result is
// one of the five aim points. A bad roll picks the head.
inline int randomBone(float roll01)
{
    if (!std::isfinite(roll01)) return aimHead;
    if (roll01 < 0.f) roll01 = 0.f;
    if (roll01 > 1.f) roll01 = 1.f;
    int bone = static_cast<int>(roll01 * static_cast<float>(aimPointCount));
    if (bone >= aimPointCount) bone = aimPointCount - 1;
    return bone;
}

// 1.63.0: target filters shared by the aim pick and the trigger pick.
// focusDowned lets a downed enemy (health 0) be picked; minDistance skips
// enemies closer than that many meters; healthFilter 0 off, 1 low (health at
// or below filterHealth), 2 high (health at or above filterHealth).
struct TargetFilter {
    bool focusDowned = false;
    float minDistance = 0.f;
    int healthFilter = 0;
    int filterHealth = 50;
};

inline int clampHealthFilter(int mode)
{
    if (mode < 0) return 0;
    if (mode > 2) return 2;
    return mode;
}

inline int clampFilterHealth(int pct)
{
    if (pct < 1) return 1;
    if (pct > 100) return 100;
    return pct;
}

inline const char* healthFilterName(int mode)
{
    switch (clampHealthFilter(mode)) {
    case 1: return "low";
    case 2: return "high";
    default: return "off";
    }
}

inline bool targetPassesFilter(const Player& p, bool healthKnown, const TargetFilter& filter)
{
    if (!filter.focusDowned && healthKnown && p.health <= 0.f) return false;
    if (std::isfinite(filter.minDistance) && filter.minDistance > 0.f
        && p.distance > 0.f && p.distance < filter.minDistance)
        return false;
    const int mode = clampHealthFilter(filter.healthFilter);
    if (mode != 0 && std::isfinite(p.health) && p.health >= 0.f) {
        const float hp = p.health > 100.f ? 100.f : p.health;
        const float mark = static_cast<float>(clampFilterHealth(filter.filterHealth));
        if (mode == 1 && hp > mark) return false;
        if (mode == 2 && hp < mark) return false;
    }
    return true;
}

// 1.63.0: nearest enemy distance for the dynamic fov. Skips the local
// player, mates when a team is passed in, and downed players unless focus
// downed is on. Returns 0 when no enemy is found.
inline float nearestEnemyDistance(const std::vector<Player>& players, uintptr_t me,
    int myTeam, bool focusDowned = false)
{
    bool healthKnown = false;
    for (const Player& p : players) {
        if (p.health > 0.f) {
            healthKnown = true;
            break;
        }
    }
    float best = 0.f;
    for (const Player& p : players) {
        if (p.root == me) continue;
        if (myTeam != 0 && p.team != 0 && p.team == myTeam) continue;
        if (!focusDowned && healthKnown && p.health <= 0.f) continue;
        if (!std::isfinite(p.distance) || !(p.distance > 0.f)) continue;
        if (best == 0.f || p.distance < best) best = p.distance;
    }
    return best;
}

// 1.61.0: trigger target. The trigger tests the aim point (the old rule),
// the head, the chest, or the whole screen box the ESP draws. Box mode fires
// while the crosshair sits inside the box plus `slack` pixels.
enum TriggerTarget {
    triggerAim = 0,
    triggerHead = 1,
    triggerChest = 2,
    triggerBox = 3,
    triggerTargetCount = 4,
};

inline int clampTriggerTarget(int mode)
{
    if (mode < 0) return triggerAim;
    if (mode >= triggerTargetCount) return triggerBox;
    return mode;
}

inline const char* triggerTargetName(int mode)
{
    switch (clampTriggerTarget(mode)) {
    case triggerHead: return "head";
    case triggerChest: return "chest";
    case triggerBox: return "box";
    default: return "aim";
    }
}

struct AimPick {
    bool found = false;
    uintptr_t root = 0;
    Vec3 point{}; // head when it is known, otherwise the body point
    float screenDistance = 1e9f;
    float distance = 0.f;
    float health = 0.f;
    int team = 0;
};

// Picks the aim target from the same list the ESP draws. The filters match the
// ESP: never the local player, never a teammate when a team is passed in, and
// never past max distance. A player with no head point aims at the body point.
// When health is readable (any player above zero) a downed player with zero
// health is skipped, so the aim does not lock onto a body on the floor. A
// player with no readable distance sorts last under the nearest rule.
// 1.35.0: aimPoint picks the head or the body point, and onlyRoot limits the
// pick to one player (the sticky target).
inline AimPick pickAimTarget(const std::vector<Player>& players, const Camera& cam,
    uintptr_t me, float maxScreenDistance, float maxDistance, int myTeam, int priority,
    int aimPoint = aimHead, uintptr_t onlyRoot = 0, bool closestBone = false,
    float fovOffsetX = 0.f, float fovOffsetY = 0.f, int fovHeightPct = 100,
    const TargetFilter& filter = TargetFilter{}, float closeLock = 0.f)
{
    AimPick best{};
    const int mode = clampAimPriority(priority);
    const int pointMode = clampAimPoint(aimPoint);
    // 1.59.0: the fov centre can move and the fov can be an ellipse. The
    // aim pick uses the same centre and shape the ring draws.
    const float cx = static_cast<float>(cam.width) * 0.5f
        + (std::isfinite(fovOffsetX) ? fovOffsetX : 0.f);
    const float cy = static_cast<float>(cam.height) * 0.5f
        + (std::isfinite(fovOffsetY) ? fovOffsetY : 0.f);
    const float fovRx = maxScreenDistance;
    const float fovRy = fovRadiusY(maxScreenDistance, fovHeightPct);
    const float kFar = 1e9f;
    float bestDist = kFar;
    float bestCombined = kFar;
    bool healthKnown = false;
    for (const Player& p : players) {
        if (p.health > 0.f) {
            healthKnown = true;
            break;
        }
    }

    for (const Player& p : players) {
        if (p.root == me) continue;
        if (onlyRoot != 0 && p.root != onlyRoot) continue;
        if (!p.hasHead && !p.hasBody) continue;
        // 1.63.0: target filters: focus downed, min distance and health.
        if (!targetPassesFilter(p, healthKnown, filter)) continue;
        if (myTeam != 0 && p.team != 0 && p.team == myTeam) continue;
        if (maxDistance > 0.f && p.distance > maxDistance) continue;

        // 1.46.0: every aim point follows the head-to-body line, so a missing
        // head or body point falls back to the other.
        // 1.47.0: closest bone picks the bone point nearest the crosshair.
        const Vec3 head = p.hasHead ? p.head : p.body;
        const Vec3 body = p.hasBody ? p.body : p.head;
        Vec3 point{};
        float sx = 0.f, sy = 0.f;
        if (closestBone) {
            float bestBone = 1e9f;
            bool gotBone = false;
            for (int i = 0; i < aimPointCount; ++i) {
                const Vec3 candidate = aimBonePoint(head, body, i);
                float tx = 0.f, ty = 0.f;
                if (!worldToScreen(cam, candidate, tx, ty)) continue;
                const float bdx = tx - cx;
                const float bdy = ty - cy;
                const float boneScreen = std::sqrt(bdx * bdx + bdy * bdy);
                if (!gotBone || boneScreen < bestBone) {
                    gotBone = true;
                    bestBone = boneScreen;
                    point = candidate;
                    sx = tx;
                    sy = ty;
                }
            }
            if (!gotBone) continue;
        } else {
            point = aimBonePoint(head, body, pointMode);
            if (!worldToScreen(cam, point, sx, sy)) continue;
        }
        const float dx = sx - cx;
        const float dy = sy - cy;
        const float screen = std::sqrt(dx * dx + dy * dy);
        // 1.64.0: close lock. An enemy closer than closeLock meters is picked
        // even outside the fov circle; 0 keeps the fov rule.
        const bool close = std::isfinite(closeLock) && closeLock > 0.f
            && p.distance > 0.f && p.distance <= closeLock;
        if (!close && fovNormDistance(dx, dy, fovRx, fovRy) > 1.f) continue;

        const float dist = p.distance > 0.f ? p.distance : kFar;
        const float combined = aimCombinedScore(screen, p.distance);
        bool better = !best.found;
        if (!better) {
            if (mode == aimNearest) {
                better = dist < bestDist;
            } else if (mode == aimLowestHealth) {
                better = p.health < best.health
                    || (p.health == best.health && screen < best.screenDistance);
            } else if (mode == aimCombined) {
                better = combined < bestCombined
                    || (combined == bestCombined && screen < best.screenDistance);
            } else {
                better = screen < best.screenDistance;
            }
        }
        if (!better) continue;

        best.found = true;
        best.root = p.root;
        best.point = point;
        best.screenDistance = screen;
        best.distance = p.distance;
        best.health = p.health;
        best.team = p.team;
        bestDist = dist;
        bestCombined = combined;
    }
    return best;
}

// 1.61.0: trigger pick. The trigger uses the same filters as the aim pick
// (never the local player, never a teammate, never a downed player when
// health reads, never past the range) and tests the chosen trigger target:
// the aim point, the head, the chest, or the screen box the ESP draws plus
// `slackPx` pixels. The closest hit to the crosshair wins.
inline AimPick pickTriggerTarget(const std::vector<Player>& players, const Camera& cam,
    uintptr_t me, float radius, float maxDistance, int myTeam, int targetMode,
    int aimPoint = aimHead, int slackPx = 0, int boxHeightPct = 100, int boxWidthPct = 100,
    int boxOffsetY = 0, const TargetFilter& filter = TargetFilter{})
{
    AimPick best{};
    const int mode = clampTriggerTarget(targetMode);
    if (mode != triggerBox && !(radius > 0.f)) return best;
    const float cx = static_cast<float>(cam.width) * 0.5f;
    const float cy = static_cast<float>(cam.height) * 0.5f;
    int slack = slackPx < 0 ? 0 : slackPx > 20 ? 20 : slackPx;
    const float kFar = 1e9f;
    float bestScreen = kFar;
    bool healthKnown = false;
    for (const Player& p : players) {
        if (p.health > 0.f) {
            healthKnown = true;
            break;
        }
    }
    for (const Player& p : players) {
        if (p.root == me) continue;
        if (!p.hasHead && !p.hasBody) continue;
        // 1.63.0: the trigger uses the same target filters as the aim pick.
        if (!targetPassesFilter(p, healthKnown, filter)) continue;
        if (myTeam != 0 && p.team != 0 && p.team == myTeam) continue;
        if (maxDistance > 0.f && p.distance > maxDistance) continue;
        const Vec3 head = p.hasHead ? p.head : p.body;
        const Vec3 body = p.hasBody ? p.body : p.head;
        Vec3 point{};
        float screen = kFar;
        if (mode == triggerBox) {
            float hx = 0.f, hy = 0.f, bx = 0.f, by = 0.f;
            if (!worldToScreen(cam, head, hx, hy)) continue;
            if (!worldToScreen(cam, body, bx, by)) continue;
            const esp::BoxRect box = esp::boxRect(hx, hy, bx, by, boxHeightPct,
                boxWidthPct, boxOffsetY);
            const float left = box.left - static_cast<float>(slack);
            const float right = box.left + box.width + static_cast<float>(slack);
            const float top = box.top - static_cast<float>(slack);
            const float bottom = box.top + box.height + static_cast<float>(slack);
            if (cx < left || cx > right || cy < top || cy > bottom) continue;
            point = body;
            const float mx = box.left + box.width * 0.5f;
            const float my = box.top + box.height * 0.5f;
            screen = std::sqrt((cx - mx) * (cx - mx) + (cy - my) * (cy - my));
        } else {
            const int bone = mode == triggerHead ? aimHead
                : (mode == triggerChest ? aimBody : aimPoint);
            point = aimBonePoint(head, body, bone);
            float sx = 0.f, sy = 0.f;
            if (!worldToScreen(cam, point, sx, sy)) continue;
            const float dx = sx - cx;
            const float dy = sy - cy;
            screen = std::sqrt(dx * dx + dy * dy);
            if (screen > radius) continue;
        }
        if (best.found && !(screen < bestScreen)) continue;
        best.found = true;
        best.root = p.root;
        best.point = point;
        best.screenDistance = screen;
        best.distance = p.distance;
        best.health = p.health;
        best.team = p.team;
        bestScreen = screen;
    }
    return best;
}

// 1.47.0: lock strictness. While a target is locked, another target must be
// closer by this share to take the lock. 100 keeps the old rule (any better
// pick switches), the value clamps to 100..350.
inline int clampLockPct(int pct)
{
    if (pct < 100) return 100;
    if (pct > 350) return 350;
    return pct;
}

// True when the held target keeps the lock against a fresh pick. The metric
// follows the priority: screen distance for crosshair, world distance for
// nearest, health for lowest health. The fresh pick must beat the held value
// divided by the share, so 200% means twice as close.
inline bool lockKeepsHeld(int priority, const AimPick& held, const AimPick& fresh, int lockPct)
{
    if (!held.found || !fresh.found) return false;
    if (held.root == fresh.root) return true;
    const int pct = clampLockPct(lockPct);
    if (pct <= 100) return false;
    const float share = static_cast<float>(pct) / 100.f;
    const int mode = clampAimPriority(priority);
    if (mode == aimNearest) {
        if (!(held.distance > 0.f) || !(fresh.distance > 0.f)) return false;
        return !(fresh.distance < held.distance / share);
    }
    if (mode == aimLowestHealth) {
        if (!(held.health > 0.f) || !(fresh.health > 0.f)) return false;
        return !(fresh.health < held.health / share);
    }
    if (mode == aimCombined) {
        const float heldScore = aimCombinedScore(held.screenDistance, held.distance);
        const float freshScore = aimCombinedScore(fresh.screenDistance, fresh.distance);
        return !(freshScore < heldScore / share);
    }
    return !(fresh.screenDistance < held.screenDistance / share);
}

// 1.35.0: sticky target. While the locked target is still a valid pick and
// the hold time has not passed, keep it instead of switching to a better one.
// A target that dies, leaves the FOV or leaves the distance drops at once.
// 1.44.0: stickPct widens the FOV for the held target only, so a locked
// target can stay a little past the FOV edge. 100 keeps the old FOV edge.
// 1.47.0: lockPct makes another target beat the held one by that share, and
// closestBone aims at the bone point nearest the crosshair.
struct StickyTarget {
    uintptr_t root = 0;
    double sinceMs = 0.0;
};

inline AimPick pickAimTargetSticky(const std::vector<Player>& players, const Camera& cam,
    uintptr_t me, float maxScreenDistance, float maxDistance, int myTeam, int priority,
    int aimPoint, StickyTarget& sticky, double nowMs, int delayMs, int stickPct = 100,
    int lockPct = 100, bool closestBone = false, float fovOffsetX = 0.f,
    float fovOffsetY = 0.f, int fovHeightPct = 100, const TargetFilter& filter = TargetFilter{},
    float closeLock = 0.f, uintptr_t onlyRoot = 0)
{
    // 1.65.0: onlyRoot keeps the pick on one player, for lock one and loss
    // grace. 0 keeps the normal pick.
    const AimPick fresh = pickAimTarget(players, cam, me, maxScreenDistance, maxDistance,
        myTeam, priority, aimPoint, onlyRoot, closestBone, fovOffsetX, fovOffsetY, fovHeightPct,
        filter, closeLock);
    const uintptr_t heldRoot = onlyRoot != 0 ? onlyRoot : sticky.root;
    // 1.47.0: lock strictness. While a target is locked, another target must
    // be closer by this share to take the lock.
    if (sticky.root != 0 && fresh.found && sticky.root != fresh.root
        && clampLockPct(lockPct) > 100) {
        const AimPick held = pickAimTarget(players, cam, me,
            stickyFov(maxScreenDistance, stickPct), maxDistance, myTeam, priority, aimPoint,
            heldRoot, closestBone, fovOffsetX, fovOffsetY, fovHeightPct, filter, closeLock);
        if (held.found && lockKeepsHeld(priority, held, fresh, lockPct)) return held;
    }
    const bool switching = sticky.root != 0 && fresh.found && sticky.root != fresh.root
        && delayMs > 0 && nowMs - sticky.sinceMs < static_cast<double>(delayMs);
    const bool holding = sticky.root != 0 && (!fresh.found || switching);
    if (holding) {
        const AimPick held = pickAimTarget(players, cam, me,
            stickyFov(maxScreenDistance, stickPct), maxDistance, myTeam, priority, aimPoint,
            heldRoot, closestBone, fovOffsetX, fovOffsetY, fovHeightPct, filter, closeLock);
        if (held.found) return held;
    }
    if (!fresh.found) {
        sticky = StickyTarget{};
        return fresh;
    }
    if (delayMs <= 0) {
        sticky.root = fresh.root;
        sticky.sinceMs = nowMs;
        return fresh;
    }
    if (sticky.root != fresh.root) {
        sticky.root = fresh.root;
        sticky.sinceMs = nowMs;
    }
    return fresh;
}

} // namespace wraith
