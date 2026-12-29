#pragma once

// 1.67.0: feedback helpers. Hit marker, damage numbers, session stats and
// down alert. Pure math and text so tests.cpp can check the timing, the rise,
// the colours and the session lines without ImGui, a GPU or the game.

#include "eventlog.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace wraith {

// 1.67.0: health drop from two health reads. A drop is positive; a heal, a
// missing read or a bad value gives 0.
inline float healthDrop(float before, float after)
{
    if (!std::isfinite(before) || !std::isfinite(after)) return 0.f;
    if (before <= 0.f || after < 0.f) return 0.f;
    const float drop = before - after;
    if (!(drop > 0.f)) return 0.f;
    return drop > 100.f ? 100.f : drop;
}

// 1.68.0: feedback alpha with a solid share. The mark stays solid for the
// first `solidPct` percent of its life and then fades to zero. 50 keeps the
// 1.67 half solid rule; 100 keeps the mark solid until its life ends. A bad
// age or life reads zero.
inline int feedbackAlpha(double ageMs, int lifeMs, int solidPct = 50)
{
    if (!std::isfinite(ageMs) || lifeMs <= 0) return 0;
    if (solidPct < 0) solidPct = 0;
    if (solidPct > 100) solidPct = 100;
    if (ageMs < 0.0) ageMs = 0.0;
    const double life = static_cast<double>(lifeMs);
    if (ageMs >= life) return 0;
    const double left = life - ageMs;
    const double fade = life * static_cast<double>(100 - solidPct) / 100.0;
    if (fade <= 0.0 || left >= fade) return 255;
    return static_cast<int>(255.0 * (left / fade) + 0.5);
}

// 1.67.0: hit marker alpha. Solid at the start, then fades to zero over the
// last half of its life. A bad age or life reads zero.
inline int hitMarkerAlpha(double ageMs, int lifeMs)
{
    return feedbackAlpha(ageMs, lifeMs, 50);
}

// 1.67.0: damage number alpha. Same fade rule as the hit marker.
inline int damageNumberAlpha(double ageMs, int lifeMs)
{
    return feedbackAlpha(ageMs, lifeMs, 50);
}

// 1.67.0: damage number rise in pixels. The number moves up by `rise` over
// its life, fast at first and slow at the end. A bad age or life gives 0.
inline float damageNumberRise(double ageMs, int lifeMs, float rise = 18.f)
{
    if (!std::isfinite(ageMs) || lifeMs <= 0 || !std::isfinite(rise) || rise < 0.f) return 0.f;
    if (ageMs < 0.0) ageMs = 0.0;
    const double life = static_cast<double>(lifeMs);
    if (ageMs >= life) return rise;
    const double t = ageMs / life;
    const double eased = 1.0 - (1.0 - t) * (1.0 - t);
    return static_cast<float>(rise * eased);
}

// 1.67.0: damage number text, e.g. "24". A bad or zero drop gives no text.
inline std::string damageNumberText(float damage)
{
    if (!std::isfinite(damage) || damage <= 0.f) return {};
    char text[32]{};
    std::snprintf(text, sizeof(text), "%.0f", damage);
    return text;
}

// 1.67.0: down alert line, e.g. "enemy down 12 m". A bad distance gives no
// line.
inline std::string downAlertText(float distance)
{
    if (!std::isfinite(distance) || distance < 0.f) return {};
    char text[48]{};
    std::snprintf(text, sizeof(text), "enemy down %.0f m", distance);
    return text;
}

// 1.67.0: damage number colour: 0 white, 1 red, 2 green, 3 cyan, 4 gold.
struct FeedbackColor {
    int r = 255;
    int g = 255;
    int b = 255;
};

inline int clampDamageColor(int color)
{
    if (color < 0) return 0;
    if (color > 4) return 4;
    return color;
}

inline FeedbackColor damageColor(int color)
{
    switch (clampDamageColor(color)) {
    case 1: return { 248, 113, 113 };
    case 2: return { 74, 222, 128 };
    case 3: return { 94, 214, 234 };
    case 4: return { 245, 185, 66 };
    default: return { 255, 255, 255 };
    }
}

inline const char* damageColorName(int color)
{
    switch (clampDamageColor(color)) {
    case 1: return "red";
    case 2: return "green";
    case 3: return "cyan";
    case 4: return "gold";
    default: return "white";
    }
}

// 1.68.0: hit marker colour: 0 white, 1 red, 2 green, 3 cyan, 4 gold. The
// palette matches the damage number colours, so the hit and the number can
// share a tint.
inline int clampHitColor(int color)
{
    if (color < 0) return 0;
    if (color > 4) return 4;
    return color;
}

inline FeedbackColor hitColor(int color)
{
    return damageColor(clampHitColor(color));
}

inline const char* hitColorName(int color)
{
    return damageColorName(clampHitColor(color));
}

// 1.68.0: low hp alert colour: 0 red, 1 amber, 2 white, 3 cyan.
inline int clampAlertColor(int color)
{
    if (color < 0) return 0;
    if (color > 3) return 3;
    return color;
}

inline FeedbackColor alertColor(int color)
{
    switch (clampAlertColor(color)) {
    case 1: return { 245, 185, 66 };
    case 2: return { 240, 242, 247 };
    case 3: return { 94, 214, 234 };
    default: return { 248, 113, 113 };
    }
}

inline const char* alertColorName(int color)
{
    switch (clampAlertColor(color)) {
    case 1: return "amber";
    case 2: return "white";
    case 3: return "cyan";
    default: return "red";
    }
}

// 1.68.0: feedback fade start in percent, 0..100. 50 keeps the 1.67 half
// solid rule. Damage rise in pixels, 0..40. 18 keeps the 1.67 rise.
inline int clampFeedbackFade(int pct)
{
    if (pct < 0) return 0;
    if (pct > 100) return 100;
    return pct;
}

inline int clampDamageRise(int px)
{
    if (px < 0) return 0;
    if (px > 40) return 40;
    return px;
}

// 1.68.0: self hp alert threshold in percent, 0..100. 0 turns the alert off.
inline int clampSelfHpAlert(int pct)
{
    if (pct < 0) return 0;
    if (pct > 100) return 100;
    return pct;
}

// 1.68.0: true when the local player health is known, positive and at or
// below the threshold. A missing read, a zero health or an off threshold
// never fires.
inline bool selfHpAlertActive(float health, int thresholdPct, bool known)
{
    if (!known || !std::isfinite(health) || !(health > 0.f)) return false;
    const int threshold = clampSelfHpAlert(thresholdPct);
    if (threshold <= 0) return false;
    return health <= static_cast<float>(threshold);
}

// 1.68.0: low hp alert line, e.g. "low hp 23%". A bad health gives no line
// and a value above 100 clamps to 100.
inline std::string lowHpAlertText(float health)
{
    if (!std::isfinite(health) || health < 0.f) return {};
    if (health > 100.f) health = 100.f;
    char text[32]{};
    std::snprintf(text, sizeof(text), "low hp %.0f%%", health);
    return text;
}

// 1.68.0: session panel opacity in percent, 20..100, and scale in percent,
// 80..140. 100 keeps the old look.
inline int clampSessionOpacity(int pct)
{
    if (pct < 20) return 20;
    if (pct > 100) return 100;
    return pct;
}

inline int clampSessionScale(int pct)
{
    if (pct < 80) return 80;
    if (pct > 140) return 140;
    return pct;
}

inline float sessionScaleFactor(int pct)
{
    return static_cast<float>(clampSessionScale(pct)) / 100.f;
}

// 1.68.0: session panel line count and height. The clock line is optional,
// so the panel shrinks to two lines when it is off. The height matches the
// renderer: (16 * lines + 14) * scale.
inline int sessionLineCount(bool clockOn)
{
    return clockOn ? 3 : 2;
}

inline float sessionPanelHeight(bool clockOn, int scalePct)
{
    const int lines = sessionLineCount(clockOn);
    return (16.f * static_cast<float>(lines) + 14.f) * sessionScaleFactor(scalePct);
}

// 1.68.0: true on the press edge of the reset key. 0 means no key.
inline bool resetKeyPressed(int key, bool down, bool wasDown)
{
    if (key <= 0) return false;
    return down && !wasDown;
}

// 1.67.0: hit marker shape: 0 x, 1 cross, 2 ring.
enum HitMarkerShape {
    hitMarkerX = 0,
    hitMarkerCross = 1,
    hitMarkerRing = 2,
    hitMarkerShapeCount = 3,
};

inline int clampHitMarkerStyle(int style)
{
    if (style < 0) return hitMarkerX;
    if (style >= hitMarkerShapeCount) return hitMarkerRing;
    return style;
}

inline const char* hitMarkerStyleName(int style)
{
    switch (clampHitMarkerStyle(style)) {
    case hitMarkerCross: return "cross";
    case hitMarkerRing: return "ring";
    default: return "x";
    }
}

// 1.67.0: hit marker size in pixels, 6..24. 10 keeps the default.
inline int clampHitMarkerSize(int size)
{
    if (size < 6) return 6;
    if (size > 24) return 24;
    return size;
}

// 1.67.0: hit marker time in ms, 100..1000. 220 keeps the default.
inline int clampHitMarkerTime(int ms)
{
    if (ms < 100) return 100;
    if (ms > 1000) return 1000;
    return ms;
}

// 1.67.0: damage size in pixels, 10..24. 14 keeps the default.
inline int clampDamageSize(int size)
{
    if (size < 10) return 10;
    if (size > 24) return 24;
    return size;
}

// 1.67.0: damage time in ms, 200..2000. 700 keeps the default.
inline int clampDamageTime(int ms)
{
    if (ms < 200) return 200;
    if (ms > 2000) return 2000;
    return ms;
}

// 1.67.0: session corner, 0 top left, 1 top right, 2 bottom left, 3 bottom
// right.
inline int clampSessionCorner(int corner)
{
    if (corner < 0) return 0;
    if (corner > 3) return 3;
    return corner;
}

// 1.67.0: one line of a hit marker. The renderer draws these lines and the
// tests check the shape without a GPU.
struct HitLine {
    float x1 = 0.f;
    float y1 = 0.f;
    float x2 = 0.f;
    float y2 = 0.f;
};

// 1.67.0: hit marker lines for a style. x draws two diagonal strokes, cross
// draws a plus, ring draws four short ticks around a circle. Returns the
// number of lines written (0..4). A bad size or centre writes nothing.
inline int hitMarkerLines(int style, float cx, float cy, float size, HitLine* out,
    int maxLines = 4)
{
    if (!out || maxLines <= 0) return 0;
    if (!std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(size) || size <= 0.f)
        return 0;
    const float half = size * 0.5f;
    const int shape = clampHitMarkerStyle(style);
    if (shape == hitMarkerRing) {
        const float inner = half * 0.72f;
        const float outer = half;
        int n = 0;
        if (n < maxLines) out[n++] = { cx, cy - outer, cx, cy - inner };
        if (n < maxLines) out[n++] = { cx + inner, cy, cx + outer, cy };
        if (n < maxLines) out[n++] = { cx, cy + inner, cx, cy + outer };
        if (n < maxLines) out[n++] = { cx - outer, cy, cx - inner, cy };
        return n;
    }
    if (shape == hitMarkerCross) {
        int n = 0;
        if (n < maxLines) out[n++] = { cx - half, cy, cx + half, cy };
        if (n < maxLines) out[n++] = { cx, cy - half, cx, cy + half };
        return n;
    }
    const float d = half * 0.70710678f;
    int n = 0;
    if (n < maxLines) out[n++] = { cx - d, cy - d, cx + d, cy + d };
    if (n < maxLines) out[n++] = { cx - d, cy + d, cx + d, cy - d };
    return n;
}

// 1.67.0: session panel origin. It sits below the event log and the active
// list when they share the same corner, so the three panels never overlap.
inline LogPoint sessionOrigin(int corner, float displayW, float displayH, float width,
    float height, float margin, bool logOn, int logCorner, float logHeight,
    bool listOn, int listCorner, float listHeight)
{
    LogPoint at = eventLogOrigin(corner, displayW, displayH, width, height, margin);
    const float gap = 8.f;
    float shift = 0.f;
    if (logOn && logCorner == corner) {
        if (!std::isfinite(logHeight) || logHeight < 0.f) logHeight = 0.f;
        shift += logHeight + gap;
    }
    if (listOn && listCorner == corner) {
        if (!std::isfinite(listHeight) || listHeight < 0.f) listHeight = 0.f;
        shift += listHeight + gap;
    }
    if (corner == 0 || corner == 1) at.y += shift;
    else at.y -= shift;
    if (at.y < 0.f) at.y = 0.f;
    return at;
}

// 1.67.0: session stats lines. The panel shows hits and damage, downs, locks
// and shots, plus the session clock. A bad value reads zero.
inline std::string sessionDamageLine(int hits, int damage)
{
    if (hits < 0) hits = 0;
    if (damage < 0) damage = 0;
    char text[64]{};
    std::snprintf(text, sizeof(text), "hits %d  dmg %d", hits, damage);
    return text;
}

inline std::string sessionCountLine(int downs, int locks, int shots)
{
    if (downs < 0) downs = 0;
    if (locks < 0) locks = 0;
    if (shots < 0) shots = 0;
    char text[64]{};
    std::snprintf(text, sizeof(text), "downs %d  locks %d  shots %d", downs, locks, shots);
    return text;
}

inline std::string sessionClockLine(double seconds)
{
    if (!std::isfinite(seconds) || seconds < 0.0) seconds = 0.0;
    const int total = static_cast<int>(seconds);
    const int hours = total / 3600;
    const int minutes = (total % 3600) / 60;
    const int secs = total % 60;
    char text[32]{};
    if (hours > 0) std::snprintf(text, sizeof(text), "session %d:%02d:%02d", hours, minutes, secs);
    else std::snprintf(text, sizeof(text), "session %02d:%02d", minutes, secs);
    return text;
}

} // namespace wraith
