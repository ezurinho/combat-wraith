#pragma once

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

// ---- aim target pick -------------------------------------------------------

// 1.30.0: the aim target can favor the player closest to the crosshair (the
// old rule), the nearest player in the world, or the player with the lowest
// health. The three choices match the priority lists other aim tools ship.
enum AimPriority {
    aimCrosshair = 0,
    aimNearest = 1,
    aimLowestHealth = 2,
    aimPriorityCount = 3,
};

inline int clampAimPriority(int priority)
{
    if (priority < 0) return aimCrosshair;
    if (priority >= aimPriorityCount) return aimLowestHealth;
    return priority;
}

inline const char* aimPriorityName(int priority)
{
    switch (clampAimPriority(priority)) {
    case aimNearest: return "nearest";
    case aimLowestHealth: return "health";
    default: return "crosshair";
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
inline AimPick pickAimTarget(const std::vector<Player>& players, const Camera& cam,
    uintptr_t me, float maxScreenDistance, float maxDistance, int myTeam, int priority)
{
    AimPick best{};
    const int mode = clampAimPriority(priority);
    const float cx = static_cast<float>(cam.width) * 0.5f;
    const float cy = static_cast<float>(cam.height) * 0.5f;
    const float kFar = 1e9f;
    float bestDist = kFar;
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
        if (healthKnown && p.health <= 0.f) continue;
        if (myTeam != 0 && p.team != 0 && p.team == myTeam) continue;
        if (maxDistance > 0.f && p.distance > maxDistance) continue;

        const Vec3 point = p.hasHead ? p.head : p.body;
        float sx = 0.f, sy = 0.f;
        if (!worldToScreen(cam, point, sx, sy)) continue;
        const float dx = sx - cx;
        const float dy = sy - cy;
        const float screen = std::sqrt(dx * dx + dy * dy);
        if (screen > maxScreenDistance) continue;

        const float dist = p.distance > 0.f ? p.distance : kFar;
        bool better = !best.found;
        if (!better) {
            if (mode == aimNearest) {
                better = dist < bestDist;
            } else if (mode == aimLowestHealth) {
                better = p.health < best.health
                    || (p.health == best.health && screen < best.screenDistance);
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
    }
    return best;
}

} // namespace wraith
