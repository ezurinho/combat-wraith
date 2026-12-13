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

} // namespace wraith
