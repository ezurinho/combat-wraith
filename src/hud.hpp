#pragma once

// 1.48.0: HUD layout helpers. Pure math and text so tests.cpp can check every
// corner, the near alert and the speed line without a game or a window.

#include <cmath>
#include <cstdio>
#include <string>

namespace wraith {

// 1.48.0: HUD scale in percent, 80..140. 100 keeps the old size.
inline float hudScaleFactor(int pct)
{
    if (pct < 80) pct = 80;
    if (pct > 140) pct = 140;
    return static_cast<float>(pct) / 100.f;
}

struct HudPoint {
    float x = 0.f;
    float y = 0.f;
};

// 1.48.0: HUD corner: 0 top left (the old spot), 1 top right, 2 bottom left,
// 3 bottom right. Returns the top left corner of the pill. A bad screen size
// or pill size keeps the old top left spot.
inline HudPoint hudOrigin(int corner, float screenW, float screenH, float pillW, float pillH,
    float margin = 20.f)
{
    if (!(margin >= 0.f)) margin = 20.f;
    if (!std::isfinite(screenW) || !std::isfinite(screenH) || !std::isfinite(pillW)
        || !std::isfinite(pillH) || screenW <= 0.f || screenH <= 0.f)
        return { margin, 16.f };
    float x = margin;
    float y = 16.f;
    if (corner == 1 || corner == 3) x = screenW - pillW - margin;
    if (corner == 2 || corner == 3) y = screenH - pillH - margin;
    if (x < 0.f) x = 0.f;
    if (y < 0.f) y = 0.f;
    return { x, y };
}

// 1.48.0: near alert. True when the alert range is above 0 and the closest
// enemy is inside it. 0 turns the alert off, and a missing target never fires.
inline bool nearAlertActive(bool found, float distance, int rangeM)
{
    if (!found || rangeM <= 0) return false;
    if (!std::isfinite(distance) || distance < 0.f) return false;
    if (rangeM > 100) rangeM = 100;
    return distance <= static_cast<float>(rangeM);
}

// 1.48.0: local speed in meters per second from two body points and the time
// between them. A bad time, a long gap or a speed above the cap gives 0.
inline float localSpeedMps(float px, float py, float pz, float cx, float cy, float cz,
    double dtMs, float maxSpeed = 30.f)
{
    if (!std::isfinite(dtMs) || dtMs < 1.0 || dtMs > 250.0) return 0.f;
    const float dt = static_cast<float>(dtMs / 1000.0);
    if (!(dt > 0.f)) return 0.f;
    const float dx = cx - px;
    const float dy = cy - py;
    const float dz = cz - pz;
    const float speed = std::sqrt(dx * dx + dy * dy + dz * dz) / dt;
    if (!std::isfinite(speed)) return 0.f;
    if (!(maxSpeed > 0.f)) maxSpeed = 30.f;
    if (speed > maxSpeed) return 0.f;
    return speed;
}

// 1.48.0: speed line for the HUD, e.g. "speed 4.2 m/s". A missing body point
// shows a question mark instead of a made up zero.
inline std::string hudSpeedText(float speedMps, bool known)
{
    if (!known || !std::isfinite(speedMps) || speedMps < 0.f) return "speed ?";
    char text[48]{};
    std::snprintf(text, sizeof(text), "speed %.1f m/s", speedMps);
    return text;
}

// 1.48.0: near line for the HUD, e.g. "near 6 m".
inline std::string hudNearText(float distanceM)
{
    if (!std::isfinite(distanceM) || distanceM < 0.f) return "near ?";
    char text[48]{};
    std::snprintf(text, sizeof(text), "near %.0f m", distanceM);
    return text;
}

// 1.48.0: key line for the HUD, e.g. "aim MOUSE2  trigger MOUSE5".
inline std::string hudKeysText(const char* aim, const char* trigger)
{
    std::string out = "aim ";
    out += aim ? aim : "?";
    out += "  trigger ";
    out += trigger ? trigger : "?";
    return out;
}

// 1.50.0: enemy count line for the HUD, e.g. "enemies 4". A negative count
// shows zero.
inline std::string hudEnemiesText(int count)
{
    if (count < 0) count = 0;
    char text[48]{};
    std::snprintf(text, sizeof(text), "enemies %d", count);
    return text;
}

} // namespace wraith
