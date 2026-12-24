#pragma once

// 1.48.0: HUD layout helpers. Pure math and text so tests.cpp can check every
// corner, the near alert and the speed line without a game or a window.

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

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
    float margin = 20.f, float offsetX = 0.f, float offsetY = 0.f)
{
    if (!(margin >= 0.f)) margin = 20.f;
    if (!std::isfinite(offsetX)) offsetX = 0.f;
    if (!std::isfinite(offsetY)) offsetY = 0.f;
    if (!std::isfinite(screenW) || !std::isfinite(screenH) || !std::isfinite(pillW)
        || !std::isfinite(pillH) || screenW <= 0.f || screenH <= 0.f) {
        float x = margin + offsetX;
        float y = 16.f + offsetY;
        if (x < 0.f) x = 0.f;
        if (y < 0.f) y = 0.f;
        return { x, y };
    }
    float x = margin;
    float y = 16.f;
    if (corner == 1 || corner == 3) x = screenW - pillW - margin;
    if (corner == 2 || corner == 3) y = screenH - pillH - margin;
    // 1.58.0: the hud offset moves the pill away from its corner and stops at
    // the screen edge, so a large value never pushes the pill off screen.
    x += offsetX;
    y += offsetY;
    if (x < 0.f) x = 0.f;
    if (y < 0.f) y = 0.f;
    if (screenW >= pillW && x > screenW - pillW) x = screenW - pillW;
    if (screenH >= pillH && y > screenH - pillH) y = screenH - pillH;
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

// 1.58.0: camera fov line for the HUD, e.g. "fov 60". A bad value shows a
// question mark.
inline std::string hudFovText(float fovY)
{
    if (!std::isfinite(fovY) || fovY <= 1.f || fovY >= 179.f) return "fov ?";
    char text[32]{};
    std::snprintf(text, sizeof(text), "fov %.0f", fovY);
    return text;
}

// 1.58.0: watermark scale in percent, 80..140. 100 keeps the old size.
inline float watermarkScaleFactor(int pct)
{
    if (pct < 80) pct = 80;
    if (pct > 140) pct = 140;
    return static_cast<float>(pct) / 100.f;
}

// 1.52.0: watermark line, e.g. "combat-wraith 1.52.0  60 fps  14:05". The
// name and version always show; fps and the local time follow their switches.
inline std::string watermarkText(const char* version, bool showFps, float fps,
    bool showClock, int hour, int minute)
{
    std::string out = "combat-wraith ";
    out += (version && *version) ? version : "?";
    if (showFps && std::isfinite(fps) && fps >= 0.f) {
        char text[32]{};
        std::snprintf(text, sizeof(text), "  %.0f fps", fps);
        out += text;
    }
    if (showClock) {
        if (hour < 0) hour = 0;
        if (hour > 23) hour = 23;
        if (minute < 0) minute = 0;
        if (minute > 59) minute = 59;
        char text[32]{};
        std::snprintf(text, sizeof(text), "  %02d:%02d", hour, minute);
        out += text;
    }
    return out;
}

// 1.52.0: watermark spot: 0 top center, 1 bottom center. Returns the top left
// corner of the pill. A bad screen size keeps a small margin.
inline HudPoint watermarkOrigin(int spot, float screenW, float screenH, float pillW,
    float pillH, float margin = 10.f)
{
    if (!(margin >= 0.f)) margin = 10.f;
    if (!std::isfinite(screenW) || !std::isfinite(screenH) || !std::isfinite(pillW)
        || !std::isfinite(pillH) || screenW <= 0.f || screenH <= 0.f)
        return { margin, margin };
    float x = (screenW - pillW) * 0.5f;
    float y = spot == 1 ? screenH - pillH - margin : margin;
    if (x < 0.f) x = 0.f;
    if (y < 0.f) y = 0.f;
    return { x, y };
}

// 1.52.0: overlay frame interval in ms. 30 fps sleeps 33 ms, 60 fps sleeps
// 16 ms. A value under 45 picks the 30 fps pace, so a hand-edited file can
// never make the read-back loop run faster than the menu offers.
inline int overlayFrameMs(int fps)
{
    return fps < 45 ? 33 : 16;
}

// 1.54.0: capture affinity for the overlay window. 0x11 is
// WDA_EXCLUDEFROMCAPTURE, which hides the window from OBS, Discord and
// screenshots; 0 is WDA_NONE, which lets capture tools see it again.
inline unsigned long displayAffinityValue(bool streamProof)
{
    return streamProof ? 0x11ul : 0ul;
}

// 1.54.0: next menu state for the menu key. Toggle flips on a press edge;
// hold opens on a press edge and closes when the key goes up. A menu closed
// by escape or panic stays closed while the key is still held.
inline bool menuNext(bool hold, bool down, bool wasDown, bool current)
{
    if (hold) {
        if (down && !wasDown) return true;
        if (!down) return false;
        return current;
    }
    if (down && !wasDown) return !current;
    return current;
}

// 1.65.0: active list. One item per feature switch, in a fixed order. The
// panel shows the enabled ones and caps the list with a "+N more" line.
struct ActiveItem {
    const char* name;
    bool on;
};

inline std::vector<std::string> activeListLines(const ActiveItem* items, size_t count,
    size_t maxLines = 14)
{
    std::vector<std::string> out;
    if (!items || count == 0) return out;
    size_t on = 0;
    for (size_t i = 0; i < count; ++i)
        if (items[i].on && items[i].name && *items[i].name) ++on;
    if (on == 0) return out;
    if (maxLines < 1) maxLines = 1;
    size_t shown = 0;
    for (size_t i = 0; i < count && shown < maxLines; ++i) {
        if (!items[i].on || !items[i].name || !*items[i].name) continue;
        out.push_back(items[i].name);
        ++shown;
    }
    if (on > shown) out.push_back("+" + std::to_string(on - shown) + " more");
    return out;
}

} // namespace wraith
