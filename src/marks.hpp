#pragma once

// 1.58.0: tracking marks. Radar last seen and the death mark both fade over
// the mark time setting, so the overlay and the tests share one rule.

#include <cmath>

namespace wraith {

inline constexpr int markSecondsMin = 1;
inline constexpr int markSecondsMax = 10;
inline constexpr int markSecondsDefault = 4;

inline int clampMarkSeconds(int seconds)
{
    if (seconds < markSecondsMin) return markSecondsMin;
    if (seconds > markSecondsMax) return markSecondsMax;
    return seconds;
}

inline double markLifeMs(int seconds)
{
    return static_cast<double>(clampMarkSeconds(seconds)) * 1000.0;
}

// Fade from the peak alpha at age 0 down to 0 at the life end. A bad age or
// life reads 0, so a broken clock never draws a mark.
inline int markFadeAlpha(double ageMs, double lifeMs, int peak = 200)
{
    if (!std::isfinite(ageMs) || !std::isfinite(lifeMs) || !(lifeMs > 0.0)) return 0;
    if (ageMs < 0.0 || ageMs >= lifeMs) return 0;
    if (peak < 0) peak = 0;
    if (peak > 255) peak = 255;
    const float t = static_cast<float>(1.0 - ageMs / lifeMs);
    return static_cast<int>(std::lround(static_cast<float>(peak) * t));
}

// Radar last seen: a dim ring at the last known radar spot.
inline int radarLastSeenAlpha(double ageMs, double lifeMs)
{
    return markFadeAlpha(ageMs, lifeMs, 190);
}

// Death mark: a small X where a player died.
inline int deathMarkAlpha(double ageMs, double lifeMs)
{
    return markFadeAlpha(ageMs, lifeMs, 230);
}

} // namespace wraith
