#pragma once

// Enemy colour for the ESP, the radar dots and the HUD line. Pure values so
// the overlay, the menu preview and the native tests share one rule.

#include "xhair.hpp"

namespace esp {

struct Rgb {
    int r = 235;
    int g = 235;
    int b = 235;
};

// 1.62.0: rgb speed scales the rainbow turn of the enemy colour. 100 keeps
// the old 6 second turn, 200 turns twice as fast and 50 half as fast.
inline int clampRgbSpeed(int pct)
{
    if (pct < 10) return 10;
    if (pct > 400) return 400;
    return pct;
}

inline float rgbSpeedFactor(int pct)
{
    return static_cast<float>(clampRgbSpeed(pct)) / 100.f;
}

// 1.41.0: enemy colour. 0 keeps the team rule (team 1 red, team 2 blue,
// other white), 1 red, 2 green, 3 cyan, 4 white, 5 rgb cycles the hue once
// every 6 seconds. `seconds` only matters for the rgb setting.
// 1.62.0: speedPct scales the rgb turn; 100 keeps the old 6 second cycle.
inline Rgb enemyColor(int setting, int team, float seconds = 0.f, int speedPct = 100)
{
    switch (setting) {
    case 1: return { 255, 90, 90 };
    case 2: return { 90, 235, 130 };
    case 3: return { 90, 215, 235 };
    case 4: return { 235, 235, 235 };
    case 5: {
        const xhair::Rgb rgb = xhair::wheel(seconds * rgbSpeedFactor(speedPct) / 6.f);
        return { rgb.r, rgb.g, rgb.b };
    }
    default:
        if (team == 1) return { 255, 90, 90 };
        if (team == 2) return { 90, 170, 255 };
        return { 235, 235, 235 };
    }
}

inline const char* enemyColorName(int setting)
{
    switch (setting) {
    case 1: return "red";
    case 2: return "green";
    case 3: return "cyan";
    case 4: return "white";
    case 5: return "rgb";
    default: return "team";
    }
}

// 1.41.0: health bar colour: green at full health, amber near half, red when
// nearly dead. The overlay and the menu preview share this rule.
// 1.43.0: mode 0 keeps the auto rule, 1 green, 2 red, 3 white.
inline Rgb healthColor(float hp, int mode = 0)
{
    if (mode == 1) return { 90, 235, 130 };
    if (mode == 2) return { 255, 90, 90 };
    if (mode == 3) return { 235, 235, 235 };
    const float t = hp <= 0.f ? 0.f : (hp >= 100.f ? 1.f : hp / 100.f);
    return { static_cast<int>(235.f * (1.f - t)), static_cast<int>(200.f * t), 45 };
}

inline const char* healthColorName(int mode)
{
    switch (mode) {
    case 1: return "green";
    case 2: return "red";
    case 3: return "white";
    default: return "auto";
    }
}

// 1.45.0: FOV ring colour: 0 gold (the old rule), 1 the enemy colour, 2
// white, 3 cyan. `enemy` is the colour the ESP uses for enemies.
inline Rgb fovColor(int mode, const Rgb& enemy)
{
    switch (mode) {
    case 1: return enemy;
    case 2: return { 235, 235, 235 };
    case 3: return { 90, 215, 235 };
    default: return { 245, 185, 66 };
    }
}

inline const char* fovColorName(int mode)
{
    switch (mode) {
    case 1: return "enemy";
    case 2: return "white";
    case 3: return "cyan";
    default: return "gold";
    }
}

// 1.59.0: aim line colour: 0 target (the old rule, the locked target colour),
// 1 the enemy colour, 2 white, 3 cyan.
inline Rgb aimLineColor(int mode, const Rgb& target, const Rgb& enemy)
{
    switch (mode) {
    case 1: return enemy;
    case 2: return { 235, 235, 235 };
    case 3: return { 90, 215, 235 };
    default: return target;
    }
}

inline const char* aimLineColorName(int mode)
{
    switch (mode) {
    case 1: return "enemy";
    case 2: return "white";
    case 3: return "cyan";
    default: return "target";
    }
}

// 1.50.0: team colour for team ESP boxes, offscreen arrows and radar mates.
// 0 blue (the old rule), 1 green, 2 cyan, 3 yellow.
inline Rgb teamColor(int mode)
{
    switch (mode) {
    case 1: return { 130, 220, 170 };
    case 2: return { 90, 215, 235 };
    case 3: return { 245, 205, 90 };
    default: return { 120, 170, 255 };
    }
}

inline const char* teamColorName(int mode)
{
    switch (mode) {
    case 1: return "green";
    case 2: return "cyan";
    case 3: return "yellow";
    default: return "blue";
    }
}

// 1.57.0: locked target highlight colour: 0 gold (the old rule), 1 white,
// 2 red, 3 cyan. The ESP box, the radar dot, the aim line, the target marker
// and the target pill follow it.
inline Rgb targetColor(int mode)
{
    switch (mode) {
    case 1: return { 240, 242, 247 };
    case 2: return { 255, 90, 90 };
    case 3: return { 90, 215, 235 };
    default: return { 255, 205, 70 };
    }
}

inline const char* targetColorName(int mode)
{
    switch (mode) {
    case 1: return "white";
    case 2: return "red";
    case 3: return "cyan";
    default: return "gold";
    }
}

// 1.60.0: radar frame colour: 0 slate (the old rule), 1 teal, 2 gold,
// 3 white, 4 red, 5 green. The frame, grid, ticks, rings, labels, north
// mark, crosshair and sweep follow it.
inline Rgb radarColor(int mode)
{
    switch (mode) {
    case 1: return { 94, 214, 234 };
    case 2: return { 245, 185, 66 };
    case 3: return { 235, 235, 235 };
    case 4: return { 255, 90, 90 };
    case 5: return { 90, 235, 130 };
    default: return { 148, 163, 184 };
    }
}

inline const char* radarColorName(int mode)
{
    switch (mode) {
    case 1: return "teal";
    case 2: return "gold";
    case 3: return "white";
    case 4: return "red";
    case 5: return "green";
    default: return "slate";
    }
}

// 1.62.0: per-element colour. 0 keeps the enemy colour (the old rule), 1
// white, 2 cyan, 3 gold, 4 pink. Every ESP element can pick its own tint.
inline int clampElementColor(int mode)
{
    if (mode < 0) return 0;
    if (mode > 4) return 4;
    return mode;
}

inline Rgb elementColor(int mode, const Rgb& base)
{
    switch (clampElementColor(mode)) {
    case 1: return { 235, 235, 235 };
    case 2: return { 90, 215, 235 };
    case 3: return { 245, 185, 66 };
    case 4: return { 255, 120, 190 };
    default: return base;
    }
}

inline const char* elementColorName(int mode)
{
    switch (clampElementColor(mode)) {
    case 1: return "white";
    case 2: return "cyan";
    case 3: return "gold";
    case 4: return "pink";
    default: return "enemy";
    }
}

} // namespace esp
