#pragma once

// Edge markers for enemies outside the view. Pure geometry: the overlay draws
// the arrow and the distance text, the tests check the spot and the direction
// with no GPU and no game.

#include "sdk.hpp"

#include <algorithm>
#include <cmath>

namespace wraith {

struct EdgeMarker {
    bool visible = false;
    float x = 0.f; // screen pixel on the inset edge
    float y = 0.f;
    float dirX = 0.f; // unit vector pointing outward from the screen centre
    float dirY = 0.f;
};

// The inset keeps the arrow and its label inside the screen edge. A point that
// projects on screen inside the inset returns visible = false: the ESP box
// already shows it. A point to the side maps to the left or right edge, one
// above or below maps to the top or bottom edge, and one behind the camera
// maps to the bottom edge on its side.
// 1.52.0: radius > 0 puts the arrow on a ring around the screen centre
// instead of the edge. The spot still stops at the inset, so a large radius
// never leaves the screen.
inline EdgeMarker edgeMarker(const Camera& cam, const Vec3& world, float margin = 28.f,
    float radius = 0.f)
{
    EdgeMarker out;
    if (!cam.valid || cam.width <= 0 || cam.height <= 0) return out;
    if (!finite(world) || !finite(cam.origin)) return out;

    const float w = static_cast<float>(cam.width);
    const float h = static_cast<float>(cam.height);
    float pad = margin;
    if (!(pad > 0.f)) pad = 0.f;
    if (pad > w * 0.5f - 1.f) pad = w * 0.5f - 1.f;
    if (pad > h * 0.5f - 1.f) pad = h * 0.5f - 1.f;
    if (pad < 0.f) pad = 0.f;

    float sx = 0.f, sy = 0.f;
    if (worldToScreen(cam, world, sx, sy)
        && sx >= pad && sx <= w - pad && sy >= pad && sy <= h - pad) {
        return out;
    }

    const Vec3 rel = world - cam.origin;
    const float fwd = dot(rel, cam.forward);
    const float side = dot(rel, cam.right);
    const float up = dot(rel, cam.up);
    float dx = 0.f, dy = 0.f;
    if (fwd > 0.f) {
        dx = side;
        dy = -up;
    } else {
        // Behind the camera: point to the bottom edge on the side the enemy is.
        dx = side;
        dy = -fwd;
    }
    const float len = std::sqrt(dx * dx + dy * dy);
    if (!(len > 1e-6f)) return out;
    dx /= len;
    dy /= len;

    const float halfW = w * 0.5f - pad;
    const float halfH = h * 0.5f - pad;
    if (radius > 0.f && std::isfinite(radius)) {
        float x = w * 0.5f + dx * radius;
        float y = h * 0.5f + dy * radius;
        if (x < pad) x = pad;
        if (x > w - pad) x = w - pad;
        if (y < pad) y = pad;
        if (y > h - pad) y = h - pad;
        out.visible = true;
        out.x = x;
        out.y = y;
        out.dirX = dx;
        out.dirY = dy;
        return out;
    }
    float t = 1e30f;
    if (std::fabs(dx) > 1e-6f) t = std::min(t, halfW / std::fabs(dx));
    if (std::fabs(dy) > 1e-6f) t = std::min(t, halfH / std::fabs(dy));
    if (!(t < 1e29f)) return out;

    out.visible = true;
    out.x = w * 0.5f + dx * t;
    out.y = h * 0.5f + dy * t;
    out.dirX = dx;
    out.dirY = dy;
    return out;
}

struct ArrowShape {
    float x[3]{};
    float y[3]{};
};

// 1.59.0: offscreen arrow scale in percent (50..150, 100 old).
inline float arrowScaleFactor(int pct)
{
    if (pct < 50) pct = 50;
    if (pct > 150) pct = 150;
    return static_cast<float>(pct) / 100.f;
}

// A small triangle whose tip points along (dirX, dirY) from (x, y). The base
// sits behind the tip, so the arrow reads as "this way".
inline ArrowShape arrowShape(float x, float y, float dirX, float dirY, float size = 9.f)
{
    ArrowShape s;
    const float len = std::sqrt(dirX * dirX + dirY * dirY);
    float ux = 0.f, uy = -1.f;
    if (len > 1e-6f) {
        ux = dirX / len;
        uy = dirY / len;
    }
    const float s0 = size > 1.f ? size : 1.f;
    const float px = -uy;
    const float py = ux;
    s.x[0] = x + ux * s0;
    s.y[0] = y + uy * s0;
    s.x[1] = x - ux * s0 * 0.6f + px * s0 * 0.72f;
    s.y[1] = y - uy * s0 * 0.6f + py * s0 * 0.72f;
    s.x[2] = x - ux * s0 * 0.6f - px * s0 * 0.72f;
    s.y[2] = y - uy * s0 * 0.6f - py * s0 * 0.72f;
    return s;
}

} // namespace wraith
