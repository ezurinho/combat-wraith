#include "agent.hpp"
#include "app.hpp"
#include "compass.hpp"
#include "drawlist.h"
#include "esp_color.hpp"
#include "esp_shape.hpp"
#include "eventlog.hpp"
#include "feedback.hpp"
#include "highlight.hpp"
#include "hud.hpp"
#include "keys.hpp"
#include "marks.hpp"
#include "menu.hpp"
#include "menu_imgui.hpp"
#include "offscreen.hpp"
#include "radar.hpp"
#include "targetinfo.hpp"
#include "theme.hpp"
#include "trail.hpp"
#include "widgets.hpp"
#include "xhair.hpp"

#include <imgui.h>
#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <vector>

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

namespace app {

int gMenuPage = 0;
std::string gMenuQuery;

namespace {

constexpr int kVkCount = 256;

struct KeyCapture {
    int slot = -1; // 0 menu, 1 aim, 2 trigger, 3 overlay toggle
    bool previous[kVkCount]{};
};

// Highlight clips: the ring holds the last 30 s of the shared snapshot, one
// sample per second. The toast below the HUD confirms a saved clip for 4 s.
wraith::highlight::Ring gClipRing;
bool gClipSampled = false;
double gClipLastSample = 0.0;
std::string gClipToast;
double gClipToastAt = -100.0;

// 1.57.0: event log lines. The feed keeps the last six events and draws the
// live ones in the chosen corner.
struct EventLogLine {
    std::string text;
    double at = 0.0;
};
std::deque<EventLogLine> gEventLog;
constexpr size_t kEventLogMax = 6;

// 1.67.0: feedback state. The health map keeps the last read per player root
// so a drop can be told from a heal. The hit markers and damage numbers are
// short lived entries drawn on the foreground list.
struct HitMarkerEntry {
    double at = 0.0;
    int lifeMs = 220;
    int style = 0;
    int size = 10;
};
std::deque<HitMarkerEntry> gHitMarkers;
constexpr size_t kHitMarkerMax = 4;

struct DamageNumberEntry {
    float x = 0.f;
    float y = 0.f;
    float damage = 0.f;
    double at = 0.0;
    int lifeMs = 700;
    int size = 14;
    int color = 0;
};
std::deque<DamageNumberEntry> gDamageNumbers;
constexpr size_t kDamageNumberMax = 16;

std::unordered_map<uintptr_t, float> gHealthBefore;
// 1.68.0: true while the local player is under the self hp alert mark, so the
// event log gets one line per low health episode.
bool gLowHpLatch = false;

double clipClock()
{
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

std::string clipStamp()
{
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
    if (localtime_s(&parts, &now) != 0) return "unknown";
    char buffer[32]{};
    if (std::strftime(buffer, sizeof(buffer), "%Y%m%d-%H%M%S", &parts) == 0) return "unknown";
    return buffer;
}

std::string clipSavedAt()
{
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
    if (localtime_s(&parts, &now) != 0) return "unknown";
    char buffer[32]{};
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &parts) == 0) return "unknown";
    return buffer;
}

KeyCapture& capture()
{
    static KeyCapture state;
    return state;
}

State copyState()
{
    std::lock_guard<std::mutex> lock(gSnapshot.mtx);
    return gSnapshot.state;
}

bool snapshotReady()
{
    std::lock_guard<std::mutex> lock(gSnapshot.mtx);
    return gSnapshot.ready;
}

// 1.41.0: the enemy colour follows the esp color setting. 0 keeps the old
// team rule, 5 cycles the hue with the overlay clock.
// 1.62.0: the rgb turn follows the rgb speed setting.
ImU32 enemyColor(int setting, int team, float seconds)
{
    const esp::Rgb rgb = esp::enemyColor(setting, team, seconds, gSet.rgbSpeed.load());
    return IM_COL32(rgb.r, rgb.g, rgb.b, 235);
}

// 1.62.0: per-element colour. 0 keeps the enemy colour, 1 white, 2 cyan,
// 3 gold, 4 pink.
ImU32 tintColor(int setting, const esp::Rgb& base)
{
    const esp::Rgb rgb = esp::elementColor(setting, base);
    return IM_COL32(rgb.r, rgb.g, rgb.b, 235);
}

// 1.63.0: the aim bone the aim loop is using. With a bone cycle on, the
// marker, the aim line, the prediction dot and the trigger follow gAimBone.
// 1.64.0: gAimBone always holds the bone the aim uses, so the marks follow
// the random bone too, and the bone blend moves them between bones.
int currentAimBone()
{
    return gAimBone.load();
}

wraith::Vec3 aimBonePointBlended(const wraith::Vec3& head, const wraith::Vec3& body)
{
    const int bone = currentAimBone();
    wraith::Vec3 point = wraith::aimBonePoint(head, body, bone);
    const int prev = gAimBonePrev.load();
    const int blend = gAimBoneBlend.load();
    if (prev >= 0 && prev != bone && blend < 100) {
        const wraith::Vec3 from = wraith::aimBonePoint(head, body, prev);
        const float t = static_cast<float>(blend) / 100.f;
        point.x = from.x + (point.x - from.x) * t;
        point.y = from.y + (point.y - from.y) * t;
        point.z = from.z + (point.z - from.z) * t;
    }
    return point;
}

// Green at full health, amber near half, red when nearly dead.
// 1.43.0: mode 0 auto, 1 green, 2 red, 3 white.
ImU32 healthColor(float hp, int mode = 0)
{
    const esp::Rgb rgb = esp::healthColor(hp, mode);
    return IM_COL32(rgb.r, rgb.g, rgb.b, 240);
}

// 1.57.0: locked target highlight colour. Gold is the old rule.
ImU32 lockedColor(int alpha = 255)
{
    const esp::Rgb rgb = esp::targetColor(gSet.targetColor.load());
    return IM_COL32(rgb.r, rgb.g, rgb.b, alpha);
}

const char* keyName(int vk)
{
    static char buffer[24];
    switch (vk) {
    case VK_LBUTTON: return "MOUSE1";
    case VK_RBUTTON: return "MOUSE2";
    case VK_MBUTTON: return "MOUSE3";
    case VK_XBUTTON1: return "MOUSE4";
    case VK_XBUTTON2: return "MOUSE5";
    case VK_INSERT: return "INSERT";
    case VK_DELETE: return "DELETE";
    case VK_HOME: return "HOME";
    case VK_END: return "END";
    case VK_PRIOR: return "PGUP";
    case VK_NEXT: return "PGDN";
    case VK_SPACE: return "SPACE";
    case VK_LSHIFT: return "LSHIFT";
    case VK_RSHIFT: return "RSHIFT";
    case VK_LCONTROL: return "LCTRL";
    case VK_RCONTROL: return "RCTRL";
    case VK_TAB: return "TAB";
    case VK_CAPITAL: return "CAPS";
    default:
        break;
    }
    if (vk >= VK_F1 && vk <= VK_F12) {
        std::snprintf(buffer, sizeof(buffer), "F%d", vk - VK_F1 + 1);
        return buffer;
    }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        buffer[0] = static_cast<char>(vk);
        buffer[1] = '\0';
        return buffer;
    }
    std::snprintf(buffer, sizeof(buffer), "VK 0x%02X", vk);
    return buffer;
}

void pollKeyCapture()
{
    KeyCapture& state = capture();
    for (int vk = 1; vk < kVkCount; ++vk) {
        const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (state.slot >= 0 && down && !state.previous[vk]) {
            // 1.52.0: escape cancels the wait, delete clears the bind to none
            // and any other key becomes the new bind.
            const int action = keys::captureAction(vk);
            if (action != 0) {
                const int key = action < 0 ? 0 : action;
                if (state.slot == 0) gSet.menuKey = key;
                else if (state.slot == 1) gSet.aimKey = key;
                else if (state.slot == 2) gSet.triggerKey = key;
                else if (state.slot == 3) gSet.overlayKey = key;
                else if (state.slot == 4) gSet.panicKey = key;
                else if (state.slot == 5) gSet.blockKey = key;
                else if (state.slot == 6) gSet.espKey = key;
                else if (state.slot == 7) gSet.aimbotKey = key;
                else if (state.slot == 8) gSet.triggerbotKey = key;
                else if (state.slot == 9) gSet.radarKey = key;
                else if (state.slot == 10) gSet.crosshairKey = key;
                else if (state.slot == 11) gSet.profileKey = key;
                else if (state.slot == 12) gSet.precisionKey = key;
                else if (state.slot == 13) gSet.aimKey2 = key;
                else if (state.slot == 14) gSet.triggerKey2 = key;
                else if (state.slot == 15) gSet.resetKey = key;
            }
            state.slot = -1;
        }
        state.previous[vk] = down;
    }
}

} // namespace

// 1.50.0: true while the menu waits for a key press.
bool keyCaptureActive()
{
    return capture().slot >= 0;
}

// One line that answers "is this thing even reading the game?". Without it a
// silent ESP is indistinguishable from an overlay that never started.
void drawHud(size_t players, size_t roots, bool cameraValid, size_t patchesApplied,
    size_t patchesTotal)
{
    // The clip toast is drawn even when the HUD line is turned off: a saved
    // clip is a direct answer to a key press and must be visible.
    if (!gClipToast.empty() && clipClock() - gClipToastAt < 4.0) {
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        ImFont* toastFont = theme::fontSmall;
        const std::string lineText = gClipToast;
        const ImVec2 size = toastFont ? toastFont->CalcTextSizeA(15.f, 100000.f, 0.f, lineText.c_str())
                                      : ImGui::CalcTextSize(lineText.c_str());
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        const float w = size.x + 24.f;
        const ImVec2 at((display.x - w) * 0.5f, display.y - 56.f);
        fg->AddRectFilled(at, ImVec2(at.x + w, at.y + 30.f), IM_COL32(18, 23, 32, 240), 9.f);
        fg->AddRect(at, ImVec2(at.x + w, at.y + 30.f), IM_COL32(46, 230, 200, 150), 9.f, 0, 1.f);
        fg->AddRectFilled(ImVec2(at.x + 1.f, at.y + 7.f), ImVec2(at.x + 4.f, at.y + 23.f),
            IM_COL32(46, 230, 200, 220), 1.5f);
        if (toastFont) fg->AddText(toastFont, 15.f, ImVec2(at.x + 14.f, at.y + 6.f),
            IM_COL32(220, 240, 238, 245), lineText.c_str());
        else fg->AddText(ImVec2(at.x + 14.f, at.y + 6.f), IM_COL32(220, 240, 238, 245), lineText.c_str());
    }
    const bool hudOn = gSet.hud.load();
    // 1.53.0: key list lines. Every bound key shows, so no one has to
    // remember a key.
    std::vector<std::string> keyLines;
    std::vector<bool> keyActive;
    if (gSet.keyList.load()) {
        const int aimVk = gSet.aimKey.load();
        const int triggerVk = gSet.triggerKey.load();
        const int blockVk = gSet.blockKey.load();
        const keys::KeyEntry entries[] = {
            { "menu", gSet.menuKey.load(), gMenuOpen.load() },
            { "aim", aimVk, gAimActive.load() || (aimVk > 0 && keyDown(aimVk)) },
            { "trigger", triggerVk, triggerVk > 0 && keyDown(triggerVk) },
            { "overlay", gSet.overlayKey.load(), false },
            { "panic", gSet.panicKey.load(), gPanic.load() },
            { "block", blockVk, blockVk > 0 && keyDown(blockVk) },
            { "esp", gSet.espKey.load(), gSet.esp.load() },
            { "aimbot", gSet.aimbotKey.load(), gSet.aimbot.load() },
            { "triggerbot", gSet.triggerbotKey.load(), gSet.triggerbot.load() },
            { "radar", gSet.radarKey.load(), gSet.radar.load() },
            { "crosshair", gSet.crosshairKey.load(), gSet.crosshair.load() },
            { "profile", gSet.profileKey.load(), false },
            { "reset", gSet.resetKey.load(), false },
        };
        keyLines = keys::listLines(entries,
            static_cast<int>(sizeof(entries) / sizeof(entries[0])), &keyActive);
    }
    if (!hudOn && keyLines.empty()) return;

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImFont* font = theme::fontSmall;
    const float scale = wraith::hudScaleFactor(gSet.hudScale.load());
    ImVec2 pillMin(0.f, 0.f);
    ImVec2 pillMax(0.f, 0.f);
    bool havePill = false;
    if (hudOn) {
        // Same rule as --verify --wait and --trace --wait: one raw root is the
        // menu's own profile object, not a match.
        const bool inMatch = matchVisible(players, roots);
        const std::string patches = patchProgressText(patchesApplied, patchesTotal);
        char text[224]{};
        std::snprintf(text, sizeof(text),
            "wraith  players %zu/%zu  camera %s  %s  %.0f fps",
            players, roots,
            cameraValid ? (gCameraMatrix.load() ? "matrix" : "transform") : "none",
            patches.c_str(), ImGui::GetIO().Framerate);

        const ImU32 color = !inMatch ? IM_COL32(255, 190, 80, 235)
                                     : (cameraValid ? IM_COL32(120, 230, 150, 235)
                                                    : IM_COL32(255, 120, 110, 235));
        const char* hint = "";
        if (!inMatch) hint = "waiting for a match";
        else if (players == 0) hint = "list read, transforms rejected - run --dump-classes";
        else if (!cameraValid) hint = "camera unresolved - run --calibrate --write";

        const State st = copyState();
        const bool teamCheck = gSet.teamCheck.load();
        const int myTeam = teamCheck ? wraith::teamOf(st.players, st.me) : 0;
        const wraith::ClosestTarget closest = wraith::closestTarget(st.players, st.me,
            teamCheck, myTeam, gSet.maxDistance.load());
        const std::string targetLine = wraith::closestTargetText(closest);
        const ImU32 targetColor = closest.found
            ? enemyColor(gSet.espColor.load(), closest.team, static_cast<float>(clipClock()))
            : ImGui::GetColorU32(theme::textDim);

        // 1.48.0: local speed from the local body point on a short clock.
        // 1.61.0: turning the speed line off drops the old sample, so turning
        // it back on never shows a spike from a stale point.
        static bool haveLocal = false;
        static wraith::Vec3 lastLocal{};
        static double lastMs = 0.0;
        float speedMps = 0.f;
        bool speedKnown = false;
        if (gSet.hudSpeed.load()) {
            const double nowMs = clipClock() * 1000.0;
            for (const auto& p : st.players) {
                if (p.root != st.me) continue;
                if (haveLocal) {
                    speedMps = wraith::localSpeedMps(lastLocal.x, lastLocal.y, lastLocal.z,
                        p.body.x, p.body.y, p.body.z, nowMs - lastMs);
                    speedKnown = true;
                }
                lastLocal = p.body;
                lastMs = nowMs;
                haveLocal = true;
                break;
            }
        } else if (haveLocal) {
            haveLocal = false;
            lastLocal = {};
            lastMs = 0.0;
        }

        // 1.48.0: near alert and the extra HUD lines.
        const bool nearOn = wraith::nearAlertActive(closest.found, closest.distance,
            gSet.nearAlert.load());
        const std::string speedLine = gSet.hudSpeed.load()
            ? wraith::hudSpeedText(speedMps, speedKnown) : std::string();
        const std::string nearLine = nearOn ? wraith::hudNearText(closest.distance) : std::string();
        // 1.50.0: enemy count line, same filter as the ESP shown list.
        int enemyCount = 0;
        if (gSet.hudEnemies.load()) {
            for (const auto& p : st.players) {
                if (p.root == st.me) continue;
                const bool mate = teamCheck && p.team != 0 && p.team == myTeam;
                if (mate && !gSet.teamEsp.load()) continue;
                if (gSet.maxDistance.load() > 0.f && p.distance > gSet.maxDistance.load()) continue;
                if (esp::hideDeadPlayer(p.health, gSet.hideDead.load())) continue;
                ++enemyCount;
            }
        }
        const std::string enemiesLine = gSet.hudEnemies.load()
            ? wraith::hudEnemiesText(enemyCount) : std::string();
        std::string keysLine;
        if (gSet.hudKeys.load()) {
            const std::string aimLabel = keys::label(gSet.aimKey.load());
            const std::string triggerLabel = keys::label(gSet.triggerKey.load());
            keysLine = wraith::hudKeysText(aimLabel.c_str(), triggerLabel.c_str());
        }
        // 1.58.0: camera fov line, e.g. "fov 60".
        const std::string fovLine = gSet.hudFov.load()
            ? wraith::hudFovText(st.camera.valid ? st.camera.fovY : -1.f) : std::string();

        // Drawn with an explicit font so the HUD does not depend on PushFont.
        const float textSize = 15.f * scale;
        const auto measure = [font, textSize](const char* line) {
            return font ? font->CalcTextSizeA(textSize, 100000.f, 0.f, line)
                        : ImGui::CalcTextSize(line);
        };
        // 1.48.0: up to five lines: status, target, speed, near alert and keys.
        // 1.50.0: the enemy count line joins them after the target line.
        // 1.58.0: the fov line joins them after the speed line.
        const char* lines[7]{};
        ImU32 lineColors[7]{};
        int lineCount = 0;
        lines[lineCount] = text;
        lineColors[lineCount++] = color;
        if (gSet.hudTarget.load()) {
            lines[lineCount] = targetLine.c_str();
            lineColors[lineCount++] = targetColor;
        }
        if (!enemiesLine.empty()) {
            lines[lineCount] = enemiesLine.c_str();
            lineColors[lineCount++] = IM_COL32(220, 226, 236, 235);
        }
        if (!speedLine.empty()) {
            lines[lineCount] = speedLine.c_str();
            lineColors[lineCount++] = IM_COL32(160, 210, 255, 235);
        }
        if (!fovLine.empty()) {
            lines[lineCount] = fovLine.c_str();
            lineColors[lineCount++] = IM_COL32(148, 163, 184, 235);
        }
        if (!nearLine.empty()) {
            lines[lineCount] = nearLine.c_str();
            lineColors[lineCount++] = IM_COL32(255, 100, 95, 240);
        }
        if (!keysLine.empty()) {
            lines[lineCount] = keysLine.c_str();
            lineColors[lineCount++] = IM_COL32(148, 163, 184, 235);
        }
        float width = 0.f;
        float line = textSize;
        for (int i = 0; i < lineCount; ++i) {
            const ImVec2 size = measure(lines[i]);
            if (size.x > width) width = size.x;
            if (i == 0 && size.y > 0.f) line = size.y;
        }
        const float padX = 25.f * scale;
        const float padR = 11.f * scale;
        const float padY = 9.f * scale;
        const float height = line * static_cast<float>(lineCount) + padY * 2.f;
        const wraith::HudPoint at = wraith::hudOrigin(gSet.hudCorner.load(), display.x, display.y,
            width + padX + padR, height, 20.f, static_cast<float>(gSet.hudOffsetX.load()),
            static_cast<float>(gSet.hudOffsetY.load()));
        pillMin = ImVec2(at.x, at.y);
        pillMax = ImVec2(at.x + width + padX + padR, at.y + height);
        havePill = true;
        const ImU32 accent = nearOn ? IM_COL32(255, 100, 95, 240) : color;
        const ImU32 border = nearOn ? IM_COL32(255, 100, 95, 140) : IM_COL32(148, 163, 184, 60);

        draw->AddRectFilled(pillMin, pillMax, IM_COL32(11, 14, 20, 215), 10.f * scale);
        draw->AddRect(pillMin, pillMax, border, 10.f * scale, 0, 1.f);
        draw->AddRectFilled(ImVec2(pillMin.x + 1.f, pillMin.y + 8.f * scale),
            ImVec2(pillMin.x + 4.f, pillMax.y - 8.f * scale), accent, 1.5f);
        draw->AddCircleFilled(ImVec2(pillMin.x + 15.f * scale, pillMin.y + 7.f * scale + line * 0.5f),
            3.2f * scale, accent, 12);
        for (int i = 0; i < lineCount; ++i) {
            const ImVec2 pos(pillMin.x + padX, pillMin.y + 7.f * scale + line * static_cast<float>(i));
            if (font) draw->AddText(font, textSize, pos, lineColors[i], lines[i]);
            else draw->AddText(pos, lineColors[i], lines[i]);
        }

        if (*hint) {
            const bool bottom = gSet.hudCorner.load() == 2 || gSet.hudCorner.load() == 3;
            const ImVec2 hintAt(pillMin.x + 2.f,
                bottom ? pillMin.y - line - 5.f : pillMax.y + 5.f);
            if (font) draw->AddText(font, textSize, hintAt, ImGui::GetColorU32(theme::textDim), hint);
            else draw->AddText(hintAt, ImGui::GetColorU32(theme::textDim), hint);
        }
    }
    // 1.53.0: key list panel. It sits under the HUD pill at the top corners
    // and over it at the bottom corners, so the two never overlap. With the
    // HUD off it takes the corner spot on its own.
    if (!keyLines.empty()) {
        const float px = 13.f;
        const float lineH = 16.f;
        const float padX = 12.f;
        const float padY = 8.f;
        float maxW = 0.f;
        for (const std::string& line : keyLines) {
            const ImVec2 size = font ? font->CalcTextSizeA(px, 100000.f, 0.f, line.c_str())
                                     : ImGui::CalcTextSize(line.c_str());
            if (size.x > maxW) maxW = size.x;
        }
        const float w = maxW + padX * 2.f;
        const float h = lineH * static_cast<float>(keyLines.size()) + padY * 2.f - 2.f;
        const int corner = gSet.hudCorner.load();
        float x = 20.f;
        float y = 16.f;
        if (havePill) {
            const bool rightSide = corner == 1 || corner == 3;
            const bool bottom = corner == 2 || corner == 3;
            x = rightSide ? pillMax.x - w : pillMin.x;
            y = bottom ? pillMin.y - h - 6.f : pillMax.y + 6.f;
        } else {
            const wraith::HudPoint at = wraith::hudOrigin(corner, display.x, display.y, w, h, 20.f);
            x = at.x;
            y = at.y;
        }
        if (display.x > 1.f && display.y > 1.f) {
            if (x > display.x - w - 6.f) x = display.x - w - 6.f;
            if (y > display.y - h - 6.f) y = display.y - h - 6.f;
        }
        if (x < 6.f) x = 6.f;
        if (y < 6.f) y = 6.f;
        draw->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(11, 14, 20, 200), 8.f);
        draw->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(148, 163, 184, 70), 8.f, 0, 1.f);
        for (size_t i = 0; i < keyLines.size(); ++i) {
            const ImVec2 at(x + padX, y + padY + lineH * static_cast<float>(i));
            // 1.54.0: a row lights up while its feature or key is on.
            const bool lit = i < keyActive.size() && keyActive[i];
            const ImU32 rowColor = lit ? IM_COL32(80, 230, 205, 245)
                                       : IM_COL32(170, 184, 204, 235);
            if (font) draw->AddText(font, px, at, rowColor, keyLines[i].c_str());
            else draw->AddText(at, rowColor, keyLines[i].c_str());
        }
    }
}

// 1.53.0: short line near the bottom of the overlay. The menu uses the same
// toast area, so a profile key press reads without opening the menu.
void pushOverlayToast(const std::string& text)
{
    gClipToast = text;
    gClipToastAt = clipClock();
}

// 1.57.0: add one line to the event log feed. The feed keeps the last six
// lines, so an old event never pushes the newest one out.
void pushEventLog(const std::string& text)
{
    if (text.empty()) return;
    gEventLog.push_back(EventLogLine{ text, clipClock() });
    while (gEventLog.size() > kEventLogMax) gEventLog.pop_front();
}

// 1.57.0: event log feed in a screen corner. The newest line sits on top,
// each line stays solid until its last second and then fades out.
void drawEventLog()
{
    if (!gSet.eventLog.load()) return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    const double now = clipClock();
    const double life = static_cast<double>(std::clamp(gSet.eventLogSeconds.load(),
        app::limits::eventLogSecondsMin, app::limits::eventLogSecondsMax));
    const int opacity = std::clamp(gSet.eventLogOpacity.load(),
        app::limits::eventLogOpacityMin, app::limits::eventLogOpacityMax);
    std::vector<const EventLogLine*> live;
    for (auto it = gEventLog.rbegin(); it != gEventLog.rend(); ++it) {
        if (wraith::eventLogAlpha(now - it->at, life) <= 0) continue;
        live.push_back(&(*it));
        if (live.size() >= kEventLogMax) break;
    }
    if (live.empty()) return;
    ImFont* font = theme::fontSmall;
    const float px = 13.f;
    const float lineH = 22.f;
    const float gap = 4.f;
    float width = 0.f;
    for (const EventLogLine* line : live) {
        const float tw = font ? font->CalcTextSizeA(px, 100000.f, 0.f, line->text.c_str()).x
                              : ImGui::CalcTextSize(line->text.c_str()).x;
        if (tw > width) width = tw;
    }
    const float pillW = width + 22.f;
    const float blockH = static_cast<float>(live.size()) * lineH
        + static_cast<float>(live.size() - 1) * gap;
    const wraith::LogPoint at = wraith::eventLogOrigin(gSet.eventLogCorner.load(), display.x,
        display.y, pillW, blockH, 16.f);
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    for (size_t i = 0; i < live.size(); ++i) {
        const EventLogLine* line = live[i];
        const int alpha = wraith::eventLogAlpha(now - line->at, life) * opacity / 100;
        if (alpha <= 0) continue;
        const float y = at.y + static_cast<float>(i) * (lineH + gap);
        draw->AddRectFilled(ImVec2(at.x, y), ImVec2(at.x + pillW, y + lineH),
            IM_COL32(11, 14, 20, 190 * alpha / 255), 6.f);
        draw->AddRect(ImVec2(at.x, y), ImVec2(at.x + pillW, y + lineH),
            IM_COL32(148, 163, 184, 70 * alpha / 255), 6.f, 0, 1.f);
        draw->AddRectFilled(ImVec2(at.x + 1.f, y + 5.f), ImVec2(at.x + 4.f, y + lineH - 5.f),
            IM_COL32(46, 230, 200, 220 * alpha / 255), 1.5f);
        const ImU32 textColor = IM_COL32(220, 240, 238, alpha);
        if (font) draw->AddText(font, px, ImVec2(at.x + 12.f, y + 4.f), textColor,
            line->text.c_str());
        else draw->AddText(ImVec2(at.x + 12.f, y + 4.f), textColor, line->text.c_str());
    }
}

// 1.52.0: watermark line, a small brand pill at the top or bottom centre.
// The name and version always show; fps and local time follow their switches.
void drawWatermark()
{
    if (!gSet.watermark.load()) return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
    const bool clockOk = localtime_s(&parts, &now) == 0;
    const std::string line = wraith::watermarkText(WRAITH_VERSION, gSet.watermarkFps.load(),
        ImGui::GetIO().Framerate, gSet.watermarkClock.load() && clockOk,
        clockOk ? parts.tm_hour : 0, clockOk ? parts.tm_min : 0);
    ImFont* font = theme::fontSmall;
    // 1.58.0: watermark scale zooms the pill, the dot and the text together.
    const float scale = wraith::watermarkScaleFactor(gSet.watermarkScale.load());
    const float px = 14.f * scale;
    const ImVec2 size = font ? font->CalcTextSizeA(px, 100000.f, 0.f, line.c_str())
                             : ImGui::CalcTextSize(line.c_str());
    const float padX = 14.f * scale;
    const float padY = 6.f * scale;
    const float w = size.x + padX * 2.f + 10.f * scale;
    const float h = px + padY * 2.f;
    const wraith::HudPoint at = wraith::watermarkOrigin(gSet.watermarkSpot.load(),
        display.x, display.y, w, h, 10.f);
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(ImVec2(at.x, at.y), ImVec2(at.x + w, at.y + h),
        IM_COL32(11, 14, 20, 190), 8.f * scale);
    draw->AddRect(ImVec2(at.x, at.y), ImVec2(at.x + w, at.y + h),
        IM_COL32(148, 163, 184, 70), 8.f * scale, 0, 1.f);
    draw->AddCircleFilled(ImVec2(at.x + padX, at.y + h * 0.5f), 3.f * scale,
        IM_COL32(46, 230, 200, 230), 10);
    const ImVec2 textAt(at.x + padX + 10.f * scale, at.y + padY);
    if (font) draw->AddText(font, px, textAt, IM_COL32(220, 226, 236, 235), line.c_str());
    else draw->AddText(textAt, IM_COL32(220, 226, 236, 235), line.c_str());
}

// 1.55.0: compass strip at the top centre. It shows the eight main
// directions and a small mark for every enemy the ESP would show, placed by
// bearing from the local player. The strip moves down when the watermark
// takes the top spot.
void drawCompass()
{
    if (!gSet.compass.load() || !snapshotReady()) return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    const State st = copyState();
    if (!st.camera.valid) return;

    wraith::Vec3 origin = st.camera.origin;
    for (const auto& p : st.players) {
        if (p.root == st.me) { origin = p.body; break; }
    }

    const float width = std::min(360.f, display.x - 40.f);
    if (width < 120.f) return;
    const float height = 26.f;
    const float x = (display.x - width) * 0.5f;
    const float y = (gSet.watermark.load() && gSet.watermarkSpot.load() == 0) ? 44.f : 14.f;
    const float halfSpan = 90.f;
    const float yaw = st.camera.yaw;
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(ImVec2(x, y), ImVec2(x + width, y + height),
        IM_COL32(11, 14, 20, 190), 8.f);
    draw->AddRect(ImVec2(x, y), ImVec2(x + width, y + height),
        IM_COL32(148, 163, 184, 70), 8.f, 0, 1.f);

    ImFont* font = theme::fontSmall;
    const float labelPx = 12.f;
    for (int deg = 0; deg < 360; deg += 15) {
        const float off = wraith::compassOffset(static_cast<float>(deg), yaw);
        const float px = wraith::compassX(off, halfSpan, width);
        if (px < 0.f) continue;
        const bool major = deg % 45 == 0;
        const float tickH = major ? 7.f : 4.f;
        draw->AddLine(ImVec2(x + px, y + height - tickH - 2.f),
            ImVec2(x + px, y + height - 2.f),
            IM_COL32(148, 163, 184, major ? 170 : 90), 1.f);
        if (!major) continue;
        const char* label = wraith::compassCardinal(static_cast<float>(deg));
        const ImVec2 size = font ? font->CalcTextSizeA(labelPx, 100000.f, 0.f, label)
                                 : ImGui::CalcTextSize(label);
        const float lx = x + px - size.x * 0.5f;
        if (lx < x + 4.f || lx + size.x > x + width - 4.f) continue;
        if (font) draw->AddText(font, labelPx, ImVec2(lx, y + 3.f),
            IM_COL32(220, 226, 236, 235), label);
        else draw->AddText(ImVec2(lx, y + 3.f), IM_COL32(220, 226, 236, 235), label);
    }
    draw->AddLine(ImVec2(x + width * 0.5f, y + 1.f), ImVec2(x + width * 0.5f, y + height - 1.f),
        IM_COL32(46, 230, 200, 220), 1.5f);

    if (!gSet.esp.load()) return;
    const bool skipMates = gSet.teamCheck.load();
    const bool showMates = gSet.teamEsp.load();
    const int myTeam = skipMates ? wraith::teamOf(st.players, st.me) : 0;
    const float maxDist = gSet.maxDistance.load();
    const bool hideDead = gSet.hideDead.load();
    const float clock = static_cast<float>(clipClock());
    for (const auto& p : st.players) {
        if (p.root == st.me) continue;
        const bool mate = skipMates && p.team != 0 && p.team == myTeam;
        if (mate && !showMates) continue;
        // 1.61.0: the compass hides dead players with the same rule as the
        // ESP, so both lists always agree.
        if (esp::hideDeadPlayer(p.health, hideDead)) continue;
        if (maxDist > 0.f && p.distance > maxDist) continue;
        const wraith::Vec3 target = p.hasHead ? p.head : p.body;
        const float bearing = wraith::compassBearing(origin, target);
        const float off = wraith::compassOffset(bearing, yaw);
        const float px = wraith::compassX(off, halfSpan, width);
        if (px < 0.f) continue;
        const bool locked = gAimTarget.load() != 0 && p.root == gAimTarget.load();
        // 1.58.0: the compass mate mark follows the team colour setting, like
        // the ESP box, the offscreen arrow and the radar mate dot.
        const esp::Rgb mateRgb = esp::teamColor(gSet.teamColor.load());
        const esp::Rgb enemyRgb = esp::enemyColor(gSet.espColor.load(), p.team, clock,
            gSet.rgbSpeed.load());
        const ImU32 color = mate ? IM_COL32(mateRgb.r, mateRgb.g, mateRgb.b, 235)
            : (locked ? lockedColor()
                      : tintColor(gSet.compassColor.load(), enemyRgb));
        const float mx = x + px;
        const float my = y + height - 5.f;
        draw->AddTriangleFilled(ImVec2(mx, my - 5.f), ImVec2(mx - 4.f, my + 3.f),
            ImVec2(mx + 4.f, my + 3.f), IM_COL32(11, 14, 20, 220));
        draw->AddTriangleFilled(ImVec2(mx, my - 3.5f), ImVec2(mx - 2.8f, my + 2.f),
            ImVec2(mx + 2.8f, my + 2.f), color);
    }
}

// 1.44.0: ESP text with a dark edge. The default is one dark copy down and
// right; text outline draws four dark copies around the line instead, so the
// text stays readable on a bright background.
void drawEspText(ImDrawList* draw, ImFont* font, float px, float x, float y, ImU32 color,
    const char* text, bool outline)
{
    if (outline) {
        const esp::TextOutline o = esp::textOutlineDirs();
        for (int i = 0; i < 4; ++i) {
            const ImVec2 at(x + o.dx[i], y + o.dy[i]);
            if (font) draw->AddText(font, px, at, IM_COL32(0, 0, 0, 190), text);
            else draw->AddText(at, IM_COL32(0, 0, 0, 190), text);
        }
    } else {
        const ImVec2 at(x + 1.f, y + 1.f);
        if (font) draw->AddText(font, px, at, IM_COL32(0, 0, 0, 170), text);
        else draw->AddText(at, IM_COL32(0, 0, 0, 170), text);
    }
    const ImVec2 at(x, y);
    if (font) draw->AddText(font, px, at, color, text);
    else draw->AddText(at, color, text);
}

// 1.60.0: esp trail and move arrow. The trail keeps the last body points of
// each shown enemy and draws fading dots on the ESP; the move arrow sits at
// the feet and points where the enemy walks.
void drawTrailAndArrows(ImDrawList* draw, const wraith::Camera& cam, const State& st,
    const std::vector<const wraith::Player*>& shown, uintptr_t target, float clock)
{
    const bool trailOn = gSet.espTrail.load();
    const bool arrowOn = gSet.moveArrow.load();
    const bool skipMates = gSet.teamCheck.load();
    const int myTeam = skipMates ? wraith::teamOf(st.players, st.me) : 0;
    struct Sample {
        wraith::Vec3 pos{};
        double ms = 0.0;
    };
    static std::unordered_map<uintptr_t, std::deque<Sample>> history;
    if (!trailOn && !arrowOn) {
        if (!history.empty()) history.clear();
        return;
    }
    const double nowMs = clipClock() * 1000.0;
    const double lifeMs = wraith::trailLifeMs(gSet.trailTime.load());
    // Drop old samples and old roots, so the table never grows across matches.
    for (auto it = history.begin(); it != history.end();) {
        while (!it->second.empty() && nowMs - it->second.front().ms > lifeMs)
            it->second.pop_front();
        if (it->second.empty()) it = history.erase(it);
        else ++it;
    }
    const int maxDots = wraith::clampTrailDots(gSet.trailDots.load());
    const float trailW = static_cast<float>(wraith::clampTrailWidth(gSet.trailWidth.load()));
    const float arrowLen = static_cast<float>(wraith::clampMoveArrowLen(gSet.moveArrowLen.load()));
    for (const wraith::Player* pp : shown) {
        const wraith::Player& p = *pp;
        auto& list = history[p.root];
        if (list.empty() || wraith::trailSampleDue(list.back().ms, nowMs)) {
            list.push_back(Sample{ p.body, nowMs });
            while (static_cast<int>(list.size()) > maxDots) list.pop_front();
        }
        const bool locked = target != 0 && p.root == target;
        const esp::Rgb enemyRgb = esp::enemyColor(gSet.espColor.load(), p.team, clock,
            gSet.rgbSpeed.load());
        const esp::Rgb baseRgb = locked ? esp::targetColor(gSet.targetColor.load()) : enemyRgb;
        // 1.62.0: the trail follows its own colour setting.
        const bool mate = skipMates && p.team != 0 && p.team == myTeam;
        const esp::Rgb trailRgb = locked ? esp::targetColor(gSet.targetColor.load())
            : (mate ? esp::teamColor(gSet.teamColor.load())
                    : esp::elementColor(gSet.trailColor.load(), enemyRgb));
        if (trailOn && list.size() >= 2) {
            const int count = static_cast<int>(list.size());
            ImVec2 prev{};
            bool havePrev = false;
            for (int i = 0; i < count; ++i) {
                float sx = 0.f, sy = 0.f;
                if (!wraith::worldToScreen(cam, list[static_cast<size_t>(i)].pos, sx, sy)) {
                    havePrev = false;
                    continue;
                }
                const int alpha = wraith::trailAlpha(i, count);
                const ImU32 color = IM_COL32(trailRgb.r, trailRgb.g, trailRgb.b, alpha);
                if (havePrev) draw->AddLine(prev, ImVec2(sx, sy), color, trailW);
                draw->AddCircleFilled(ImVec2(sx, sy), trailW + 1.2f, color, 10);
                prev = ImVec2(sx, sy);
                havePrev = true;
            }
        }
        if (arrowOn) {
            float vx = 0.f, vy = 0.f, vz = 0.f;
            float speed = 0.f;
            if (list.size() >= 2) {
                const Sample& a = list[list.size() - 2];
                const Sample& b = list[list.size() - 1];
                const double dt = b.ms - a.ms;
                if (dt > 1.0) {
                    speed = wraith::localSpeedMps(a.pos.x, a.pos.y, a.pos.z,
                        b.pos.x, b.pos.y, b.pos.z, dt);
                    vx = b.pos.x - a.pos.x;
                    vy = b.pos.y - a.pos.y;
                    vz = b.pos.z - a.pos.z;
                }
            }
            if (gSet.moveArrowMove.load() && speed < wraith::moveArrowMinSpeed) continue;
            float fx = 0.f, fy = 0.f;
            if (!wraith::worldToScreen(cam, p.body, fx, fy)) continue;
            float ax = 0.f, ay = 0.f;
            if (!wraith::worldToScreen(cam, { p.body.x + vx, p.body.y + vy, p.body.z + vz },
                    ax, ay))
                continue;
            float dx = 0.f, dy = 0.f;
            if (!wraith::moveArrowDir(fx, fy, ax, ay, dx, dy)) continue;
            const esp::Rgb arrowRgb = wraith::moveArrowColor(gSet.moveArrowColor.load(), baseRgb);
            const ImU32 arrowColor = IM_COL32(arrowRgb.r, arrowRgb.g, arrowRgb.b, 235);
            const wraith::ArrowShape outer = wraith::arrowShape(fx, fy, dx, dy, arrowLen + 2.2f);
            const wraith::ArrowShape inner = wraith::arrowShape(fx, fy, dx, dy, arrowLen);
            draw->AddTriangleFilled(ImVec2(outer.x[0], outer.y[0]),
                ImVec2(outer.x[1], outer.y[1]), ImVec2(outer.x[2], outer.y[2]),
                IM_COL32(0, 0, 0, 190));
            draw->AddTriangleFilled(ImVec2(inner.x[0], inner.y[0]),
                ImVec2(inner.x[1], inner.y[1]), ImVec2(inner.x[2], inner.y[2]), arrowColor);
        }
    }
}

void drawEsp()
{
    if (!gSet.esp.load() || !snapshotReady()) return;

    const State st = copyState();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;

    wraith::Camera cam = st.camera;
    cam.width = static_cast<int>(display.x);
    cam.height = static_cast<int>(display.y);
    if (!cam.valid || cam.width <= 0) return;

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const float cx = display.x * 0.5f;
    const float cy = display.y * 0.5f;
    const float clock = static_cast<float>(clipClock());
    const uintptr_t target = gAimTarget.load();
    // 1.49.0: prediction dot. Keep the last body point and time of every
    // player, so the dot can sit on the predicted aim point.
    struct PredSample {
        wraith::Vec3 pos{};
        double ms = 0.0;
    };
    static std::unordered_map<uintptr_t, PredSample> predSamples;
    std::unordered_map<uintptr_t, wraith::Vec3> predSpeeds;
    const int leadMs = gSet.aimPrediction.load();
    if (gSet.predictionDot.load() && leadMs > 0) {
        const double nowMs = clipClock() * 1000.0;
        // 1.59.0: drop old samples, so the table never grows across matches.
        for (auto it = predSamples.begin(); it != predSamples.end();) {
            if (nowMs - it->second.ms > 5000.0) it = predSamples.erase(it);
            else ++it;
        }
        for (const auto& p : st.players) {
            if (p.root == st.me) continue;
            const auto it = predSamples.find(p.root);
            if (it != predSamples.end()) {
                const wraith::LeadVec v = wraith::aimVelocity(
                    { it->second.pos.x, it->second.pos.y, it->second.pos.z },
                    { p.body.x, p.body.y, p.body.z }, nowMs - it->second.ms);
                if (v.x != 0.f || v.y != 0.f || v.z != 0.f)
                    predSpeeds[p.root] = wraith::Vec3{ v.x, v.y, v.z };
            }
            predSamples[p.root] = PredSample{ p.body, nowMs };
        }
    } else if (!predSamples.empty()) {
        // 1.60.0: turning the prediction dot off drops the old samples.
        predSamples.clear();
    }
    const bool skipMates = gSet.teamCheck.load();
    const int myTeam = skipMates ? wraith::teamOf(st.players, st.me) : 0;

    // 1.35.0: fov only aim hides the ring until the aim key is active.
    // 1.42.0: the ring width follows the fov thickness slider and the fill
    // switch draws a faint disc inside the ring.
    if (gSet.aimbot.load() && gSet.fovCircle.load()
        && (!gSet.fovOnlyAim.load() || gAimActive.load())) {
        // 1.58.0: aim fov scale keeps the same angle when the camera fov
        // changes, so the ring and the aim pick stay in step.
        // 1.59.0: the ring centre can move and the ring can be an ellipse.
        // 1.63.0: the ring follows the dynamic fov, so what you see is what
        // the aim pick uses.
        // 1.64.0: the ring follows the precision fov too.
        const int precisionKey = gSet.precisionKey.load();
        const bool precisionHeld = precisionKey > 0 && keyDown(precisionKey);
        const float nearest = gSet.dynamicFov.load()
            ? wraith::nearestEnemyDistance(st.players, st.me, myTeam,
                gSet.focusDowned.load()) : 0.f;
        const float fov = wraith::effectiveAimFov(gSet.aimFov.load(), cam.fovY,
            gSet.aimFovScale.load(), gSet.dynamicFov.load(), nearest,
            gSet.dynamicRange.load(), gSet.dynamicMax.load(), precisionHeld,
            gSet.precisionFov.load());
        const float offX = static_cast<float>(gSet.fovOffsetX.load());
        const float offY = static_cast<float>(gSet.fovOffsetY.load());
        const ImVec2 center(cx + offX, cy + offY);
        const float rx = fov;
        const float ry = wraith::fovRadiusY(fov, gSet.fovHeight.load());
        const bool ellipse = std::fabs(ry - rx) > 0.5f;
        const float ringW = esp::fovLineWidth(gSet.fovThickness.load());
        const int fillAlpha = esp::fovFillAlpha(gSet.fovFill.load());
        // 1.45.0: the ring colour follows the fov color segment.
        const esp::Rgb ring = esp::fovColor(gSet.fovColor.load(),
            esp::enemyColor(gSet.espColor.load(), 1, clock, gSet.rgbSpeed.load()));
        // 1.46.0: one opacity slider fades the ring, the fill, the ticks and
        // the centre dot together.
        const int opacity = gSet.fovOpacity.load();
        if (fillAlpha > 0) {
            const ImU32 fillColor = IM_COL32(ring.r, ring.g, ring.b,
                esp::fovAlpha(fillAlpha, opacity));
            if (!ellipse) {
                draw->AddCircleFilled(center, rx, fillColor, 48);
            } else {
                ImVec2 pts[48];
                for (int i = 0; i < 48; ++i) {
                    const float a = static_cast<float>(i) * 6.2831853f / 48.f;
                    pts[i] = ImVec2(center.x + std::cos(a) * rx, center.y + std::sin(a) * ry);
                }
                draw->AddConvexPolyFilled(pts, 48, fillColor);
            }
        }
        const int segments = 36;
        const ImU32 ringColor = IM_COL32(ring.r, ring.g, ring.b, esp::fovAlpha(120, opacity));
        for (int i = 0; i < segments; ++i) {
            const float a0 = static_cast<float>(i) * 6.2831853f / static_cast<float>(segments) + 0.035f;
            const float a1 = static_cast<float>(i + 1) * 6.2831853f / static_cast<float>(segments) - 0.035f;
            if (!ellipse) {
                draw->PathArcTo(center, rx, a0, a1, 5);
                draw->PathStroke(ringColor, 0, ringW);
            } else {
                ImVec2 pts[6];
                for (int k = 0; k <= 5; ++k) {
                    const float a = a0 + (a1 - a0) * static_cast<float>(k) / 5.f;
                    pts[k] = ImVec2(center.x + std::cos(a) * rx, center.y + std::sin(a) * ry);
                }
                draw->AddPolyline(pts, 6, ringColor, 0, ringW);
            }
        }
        for (int i = 0; i < 4; ++i) {
            const float a = static_cast<float>(i) * 1.5707963f;
            const float dx = std::cos(a), dy = std::sin(a);
            draw->AddLine(ImVec2(center.x + dx * (rx - 5.f), center.y + dy * (ry - 5.f)),
                ImVec2(center.x + dx * (rx + 5.f), center.y + dy * (ry + 5.f)),
                IM_COL32(ring.r, ring.g, ring.b, esp::fovAlpha(190, opacity)), ringW);
        }
        draw->AddCircleFilled(center, 2.f,
            IM_COL32(ring.r, ring.g, ring.b, esp::fovAlpha(200, opacity)));
    }

    // 1.63.0: deadzone ring. A small circle at the crosshair shows the aim
    // deadzone radius, so the stop area is visible while tuning.
    if (gSet.aimbot.load() && gSet.deadzoneRing.load() && gSet.aimDeadzone.load() > 0) {
        const float r = static_cast<float>(gSet.aimDeadzone.load());
        const esp::Rgb ring = esp::fovColor(gSet.fovColor.load(),
            esp::enemyColor(gSet.espColor.load(), 1, clock, gSet.rgbSpeed.load()));
        draw->AddCircle(ImVec2(cx, cy), r, IM_COL32(ring.r, ring.g, ring.b, 150), 24, 1.2f);
        draw->AddCircleFilled(ImVec2(cx, cy), 1.6f, IM_COL32(ring.r, ring.g, ring.b, 190));
    }

    // 1.49.0: trigger circle. A thin ring around the crosshair shows the
    // trigger radius while the triggerbot is on.
    if (gSet.triggerbot.load() && gSet.triggerCircle.load()) {
        const float radius = gSet.triggerRadius.load();
        const ImVec2 center(cx, cy);
        const esp::Rgb ring = esp::fovColor(gSet.fovColor.load(),
            esp::enemyColor(gSet.espColor.load(), 1, clock, gSet.rgbSpeed.load()));
        draw->AddCircle(center, radius, IM_COL32(ring.r, ring.g, ring.b, 150), 32, 1.4f);
        for (int i = 0; i < 4; ++i) {
            const float a = static_cast<float>(i) * 1.5707963f;
            const float dx = std::cos(a), dy = std::sin(a);
            draw->AddLine(ImVec2(cx + dx * (radius - 3.f), cy + dy * (radius - 3.f)),
                ImVec2(cx + dx * (radius + 3.f), cy + dy * (radius + 3.f)),
                IM_COL32(ring.r, ring.g, ring.b, 190), 1.4f);
        }
    }

    // 1.40.0: hide dead targets, cap the count and fade with distance.
    std::vector<const wraith::Player*> shown;
    shown.reserve(st.players.size());
    for (const auto& p : st.players) {
        if (p.root == st.me) continue;
        const bool mate = skipMates && p.team != 0 && p.team == myTeam;
        if (mate && !gSet.teamEsp.load()) continue;
        if (gSet.maxDistance.load() > 0.f && p.distance > gSet.maxDistance.load()) continue;
        if (esp::hideDeadPlayer(p.health, gSet.hideDead.load())) continue;
        shown.push_back(&p);
    }
    const int maxTargets = gSet.maxTargets.load();
    if (maxTargets > 0) {
        std::sort(shown.begin(), shown.end(),
            [](const wraith::Player* a, const wraith::Player* b) { return a->distance < b->distance; });
        const int cap = esp::maxTargetsCount(maxTargets, static_cast<int>(shown.size()));
        if (cap < static_cast<int>(shown.size())) shown.resize(static_cast<size_t>(cap));
    }
    const int distanceUnit = gSet.distanceUnit.load();
    const float fadeOn = gSet.fadeDistance.load() ? 1.f : 0.f;
    // 1.60.0: the trail and the move arrows sit under the boxes.
    drawTrailAndArrows(draw, cam, st, shown, target, clock);
    for (const wraith::Player* pp : shown) {
        const wraith::Player& p = *pp;
        const wraith::Vec3 top = p.hasHead ? p.head : p.body;
        float hx = 0.f, hy = 0.f, bx = 0.f, by = 0.f;
        if (!wraith::worldToScreen(cam, top, hx, hy)) continue;
        if (!wraith::worldToScreen(cam, p.body, bx, by)) continue;

        float height = std::fabs(by - hy) * 2.2f;
        if (height < 12.f) height = 12.f;
        float width = height * 0.42f;
        if (width < 6.f) width = 6.f;
        // 1.42.0: box height and width scale in percent and the box can move
        // up or down. The head dot stays on the head.
        height = esp::boxHeight(height, gSet.boxHeight.load());
        width = esp::boxWidth(width, gSet.boxWidth.load());
        const float boxTop = esp::boxTop(hy, gSet.boxOffsetY.load());
        const float boxBottom = boxTop + height;
        // 1.42.0: distance and health text follow the text size slider.
        // 1.43.0: text scale shrinks the text with distance.
        const float baseTextPx = esp::textSize(gSet.textSize.load());
        const float textPx = esp::scaledTextSize(baseTextPx, p.distance,
            gSet.maxDistance.load(), gSet.textScale.load());
        ImFont* textFont = theme::fontBody;

        const bool locked = target != 0 && p.root == target;
        // 1.49.0: team esp draws teammates in blue when the team check is on.
        // 1.50.0: the team colour setting picks blue, green, cyan or yellow.
        const bool mate = skipMates && p.team != 0 && p.team == myTeam;
        const esp::Rgb mateRgb = esp::teamColor(gSet.teamColor.load());
        const esp::Rgb targetRgb = esp::targetColor(gSet.targetColor.load());
        const esp::Rgb enemyRgb = esp::enemyColor(gSet.espColor.load(), p.team, clock,
            gSet.rgbSpeed.load());
        // 1.62.0: per-element colours. The locked target keeps the target
        // colour and mates keep the team colour; every other enemy follows
        // the colour picked for that element.
        const esp::Rgb boxRgb = locked ? targetRgb
            : (mate ? mateRgb : esp::elementColor(gSet.boxColor.load(), enemyRgb));
        const esp::Rgb snapRgb = locked ? targetRgb
            : (mate ? mateRgb : esp::elementColor(gSet.snaplineColor.load(), enemyRgb));
        const esp::Rgb textRgb = locked ? targetRgb
            : (mate ? mateRgb : esp::elementColor(gSet.textColor.load(), enemyRgb));
        const esp::Rgb headRgb = locked ? targetRgb
            : (mate ? mateRgb : esp::elementColor(gSet.headColor.load(), enemyRgb));
        const esp::Rgb predRgb = locked ? targetRgb : (mate ? mateRgb : enemyRgb);
        const float fade = (locked || fadeOn <= 0.f) ? 1.f
            : esp::fadeAlpha(p.distance, gSet.maxDistance.load());
        const auto faded = [fade](const esp::Rgb& rgb) -> ImU32 {
            return IM_COL32(rgb.r, rgb.g, rgb.b, static_cast<int>(235.f * fade));
        };
        const ImU32 boxColor = faded(boxRgb);
        const ImU32 snapColor = faded(snapRgb);
        const ImU32 textColor = faded(textRgb);
        const ImU32 headColor = faded(headRgb);
        const ImU32 predColor = faded(predRgb);

        if (gSet.box.load()) {
            const float left = hx - width * 0.5f;
            // 1.38.0: the box line width follows the box thickness slider.
            const float thick = esp::boxLineWidth(gSet.boxThickness.load(), locked);
            // 1.43.0: the full box corners can be rounded.
            const int rounding = gSet.boxRounding.load();
            if (gSet.boxFilled.load()) {
                // 1.40.0: the fill strength follows the fill slider.
                const int fillAlpha = static_cast<int>(
                    static_cast<float>(esp::boxFillAlpha(gSet.boxFillAlpha.load())) * fade);
                const ImU32 fill = (boxColor & 0x00FFFFFFu) | (static_cast<ImU32>(fillAlpha) << 24);
                draw->AddRectFilled(ImVec2(left, boxTop), ImVec2(left + width, boxBottom), fill,
                    esp::boxRadius(width, height, rounding));
            }
            const int style = gSet.boxStyle.load();
            // 1.40.0: the corner brackets follow the corner size slider.
            const esp::BoxLines lines = esp::boxLines(style, left, boxTop, width, height,
                gSet.cornerSize.load(), rounding);
            // 1.44.0: the dark outline under the box lines can be turned off.
            const bool outline = gSet.boxOutline.load();
            if (outline) {
                for (int i = 0; i < lines.count; ++i) {
                    const esp::Seg& seg = lines.segs[i];
                    draw->AddLine(ImVec2(seg.x1, seg.y1), ImVec2(seg.x2, seg.y2),
                        IM_COL32(0, 0, 0, 120), thick + 2.2f);
                }
            }
            for (int i = 0; i < lines.count; ++i) {
                const esp::Seg& seg = lines.segs[i];
                draw->AddLine(ImVec2(seg.x1, seg.y1), ImVec2(seg.x2, seg.y2), boxColor, thick);
            }
            if (style == 0 && outline) {
                // Dark corner ticks keep the full box readable against bright scenery.
                const float tick = width * 0.28f;
                const ImU32 edge = IM_COL32(0, 0, 0, 120);
                draw->AddLine(ImVec2(left, boxTop), ImVec2(left + tick, boxTop), edge, 1.f);
                draw->AddLine(ImVec2(left + width - tick, boxBottom),
                    ImVec2(left + width, boxBottom), edge, 1.f);
            }
        }

        if (gSet.healthBar.load() && p.health >= 0.f) {
            const float hp = p.health > 100.f ? 100.f : p.health;
            // 1.39.0: the bar sits on the left or the right of the box and
            // follows the bar thickness slider.
            // 1.40.0: the bar can also sit above or below the box.
            const esp::Rect bar = esp::healthBarRect(hx - width * 0.5f, boxTop, width, height,
                gSet.healthSide.load(), gSet.healthThickness.load());
            draw->AddRectFilled(ImVec2(bar.x - 1.f, bar.y - 1.f),
                ImVec2(bar.x + bar.w + 1.f, bar.y + bar.h + 1.f), IM_COL32(0, 0, 0, 150), 1.5f);
            // 1.47.0: low hp mark turns the bar red and blinks it.
            const int lowHp = gSet.lowHp.load();
            const ImU32 hpColor = esp::lowHpActive(hp, lowHp)
                ? IM_COL32(255, 80, 80, esp::lowHpAlpha(255, hp, lowHp, clock))
                : healthColor(hp, gSet.healthColor.load());
            if (gSet.healthSide.load() >= 2) {
                draw->AddRectFilled(ImVec2(bar.x, bar.y),
                    ImVec2(bar.x + bar.w * (hp / 100.f), bar.y + bar.h), hpColor, 1.f);
            } else {
                draw->AddRectFilled(ImVec2(bar.x, bar.y + bar.h * (1.f - hp / 100.f)),
                    ImVec2(bar.x + bar.w, bar.y + bar.h), hpColor, 1.f);
            }
        }
        // 1.36.0: the health number sits above the box and draws even when the
        // health bar is off.
        // 1.41.0: a top health bar pushes the number up, so they never overlap.
        // 1.42.0: the number follows the text size slider.
        if (gSet.healthText.load() && p.health >= 0.f) {
            const float hp = p.health > 100.f ? 100.f : p.health;
            // 1.53.0: the health text can show the number, the percent or both.
            const std::string hpText = esp::healthLabel(hp, gSet.healthStyle.load());
            const float hpY = boxTop + esp::healthTextOffset(gSet.healthSide.load(),
                gSet.healthThickness.load(), gSet.healthBar.load() && p.health >= 0.f,
                static_cast<int>(std::lround(textPx)));
            const ImVec2 at(hx - width * 0.5f, hpY);
            const int lowHp = gSet.lowHp.load();
            const ImU32 hpTextColor = esp::lowHpActive(hp, lowHp)
                ? IM_COL32(255, 80, 80, esp::lowHpAlpha(255, hp, lowHp, clock))
                : healthColor(hp, gSet.healthColor.load());
            drawEspText(draw, textFont, textPx, at.x, at.y, hpTextColor, hpText.c_str(),
                gSet.textOutline.load());
        }

        if (gSet.snaplines.load()) {
            // 1.35.0: the line starts at the bottom, the centre or the top.
            // 1.40.0: the line width follows the snapline width slider.
            const esp::Point from = esp::snaplineStart(gSet.snaplineOrigin.load(), cx, cy, display.y);
            draw->AddLine(ImVec2(from.x, from.y), ImVec2(hx, boxBottom), snapColor,
                esp::snaplineWidth(gSet.snaplineWidth.load()));
        }

        if (gSet.distance.load()) {
            char text[64]{};
            // 1.40.0: the distance text follows the distance unit setting.
            std::snprintf(text, sizeof(text), "%.0f %s",
                esp::distanceValue(p.distance, distanceUnit), esp::distanceUnitName(distanceUnit));
            // 1.41.0: a bottom health bar pushes the distance text down.
            // 1.53.0: the distance text can sit above the box and stacks over
            // the health number when both are on.
            const float distY = esp::distanceTextY(boxTop, boxBottom, gSet.distanceSide.load(),
                gSet.healthSide.load(), gSet.healthThickness.load(),
                gSet.healthBar.load() && p.health >= 0.f,
                static_cast<int>(std::lround(textPx)), gSet.healthText.load());
            const ImVec2 at(hx - width * 0.5f, distY);
            drawEspText(draw, textFont, textPx, at.x, at.y, textColor, text,
                gSet.textOutline.load());
        }

        // 1.36.0: a small dot on every enemy head.
        // 1.39.0: the dot size follows the head size slider.
        if (gSet.headDot.load() && p.hasHead) {
            const float dotR = esp::headDotRadius(gSet.headDotSize.load());
            draw->AddCircleFilled(ImVec2(hx, hy), dotR + 1.4f, IM_COL32(0, 0, 0, 150), 12);
            draw->AddCircleFilled(ImVec2(hx, hy), dotR, headColor, 12);
        }

        // 1.48.0: a ring around every enemy head.
        if (gSet.headRing.load() && p.hasHead) {
            const float ringR = esp::headRingRadius(gSet.headDotSize.load());
            draw->AddCircle(ImVec2(hx, hy), ringR + 1.2f, IM_COL32(0, 0, 0, 150), 16, 2.4f);
            draw->AddCircle(ImVec2(hx, hy), ringR, headColor, 16, 1.6f);
        }

        // 1.49.0: prediction dot on the predicted aim point.
        // 1.61.0: the dot follows the real aim bone point, not only head or
        // body, so neck, waist and legs match the aim pick.
        if (gSet.predictionDot.load() && leadMs > 0) {
            const auto it = predSpeeds.find(p.root);
            if (it != predSpeeds.end()) {
                const wraith::Vec3 aimHead = p.hasHead ? p.head : p.body;
                const wraith::Vec3 aimBody = p.hasBody ? p.body : p.head;
                const wraith::Vec3 base = aimBonePointBlended(aimHead, aimBody);
                const wraith::LeadVec lead = wraith::aimLeadPoint(
                    { base.x, base.y, base.z },
                    { it->second.x, it->second.y, it->second.z }, leadMs);
                float px = 0.f, py = 0.f;
                if (wraith::worldToScreen(cam, wraith::Vec3{ lead.x, lead.y, lead.z }, px, py)) {
                    draw->AddCircleFilled(ImVec2(px, py), 4.2f, IM_COL32(0, 0, 0, 160), 12);
                    draw->AddCircleFilled(ImVec2(px, py), 2.6f, predColor, 12);
                }
            }
        }

        if (locked) {
            if (p.hasHead)
                draw->AddCircle(ImVec2(hx, hy), 4.f, lockedColor(220), 12, 1.6f);
            // 1.42.0: target marker ring and four ticks on the locked aim point.
            // 1.61.0: the marker sits on the real aim bone point, so neck,
            // waist and legs match the aim pick.
            if (gSet.targetMarker.load()) {
                const wraith::Vec3 aimHead = p.hasHead ? p.head : p.body;
                const wraith::Vec3 aimBody = p.hasBody ? p.body : p.head;
                const wraith::Vec3 aimAt = aimBonePointBlended(aimHead, aimBody);
                float mx = hx, my = hy;
                wraith::worldToScreen(cam, aimAt, mx, my);
                // 1.59.0: the marker size and line width follow the sliders.
                const float mr = esp::markerRadius(gSet.markerSize.load());
                const float mw = esp::markerLineWidth(gSet.markerThickness.load());
                draw->AddCircle(ImVec2(mx, my), mr, lockedColor(235), 24, mw);
                const esp::BoxLines ticks = esp::markerTicks(mx, my, mr);
                for (int i = 0; i < ticks.count; ++i) {
                    const esp::Seg& seg = ticks.segs[i];
                    draw->AddLine(ImVec2(seg.x1, seg.y1), ImVec2(seg.x2, seg.y2),
                        lockedColor(235), mw);
                }
            }
        }
    }

    // 1.58.0: death mark. A small X stays at the last body spot of a dead
    // player and fades over the mark time after the body leaves the list.
    struct DeadMark {
        wraith::Vec3 pos{};
        double at = 0.0;
        int team = 0;
        bool inList = false;
    };
    static std::unordered_map<uintptr_t, DeadMark> deadMarks;
    if (!gSet.deathMark.load()) {
        // 1.60.0: turning the mark off drops the old marks at once.
        if (!deadMarks.empty()) deadMarks.clear();
    } else {
        const double now = clipClock();
        const double life = wraith::markLifeMs(gSet.markSeconds.load());
        for (auto& item : deadMarks) item.second.inList = false;
        for (const auto& p : st.players) {
            if (p.root == st.me) continue;
            const bool mate = skipMates && p.team != 0 && p.team == myTeam;
            if (mate && !gSet.teamEsp.load()) continue;
            if (gSet.maxDistance.load() > 0.f && p.distance > gSet.maxDistance.load()) continue;
            if (!std::isfinite(p.health) || p.health < 0.f) continue;
            if (p.health > 0.f) {
                deadMarks.erase(p.root);
                continue;
            }
            DeadMark& mark = deadMarks[p.root];
            // 1.59.0: body always holds a point (it falls back to the head),
            // so the mark never stays at the origin.
            mark.pos = p.body;
            mark.at = now;
            mark.team = p.team;
            mark.inList = true;
        }
        for (auto it = deadMarks.begin(); it != deadMarks.end();) {
            const DeadMark& mark = it->second;
            if (!mark.inList && now - mark.at > life) {
                it = deadMarks.erase(it);
                continue;
            }
            const int alpha = wraith::deathMarkAlpha((now - mark.at) * 1000.0, life);
            if (alpha <= 0) {
                ++it;
                continue;
            }
            float sx = 0.f, sy = 0.f;
            if (wraith::worldToScreen(cam, mark.pos, sx, sy)) {
                const esp::Rgb rgb = esp::enemyColor(gSet.espColor.load(), mark.team, clock,
                    gSet.rgbSpeed.load());
                const ImU32 color = IM_COL32(rgb.r, rgb.g, rgb.b, alpha);
                const ImU32 edge = IM_COL32(0, 0, 0, alpha * 3 / 4);
                const float r = 6.f;
                draw->AddLine(ImVec2(sx - r, sy - r), ImVec2(sx + r, sy + r), edge, 4.f);
                draw->AddLine(ImVec2(sx - r, sy + r), ImVec2(sx + r, sy - r), edge, 4.f);
                draw->AddLine(ImVec2(sx - r, sy - r), ImVec2(sx + r, sy + r), color, 2.f);
                draw->AddLine(ImVec2(sx - r, sy + r), ImVec2(sx + r, sy - r), color, 2.f);
            }
            ++it;
        }
    }

    // 1.42.0: aim line from the bottom, the crosshair or the top to the
    // locked target aim point. It follows the aim point setting.
    if (gSet.aimLine.load() && target != 0) {
        for (const auto& p : st.players) {
            if (p.root != target) continue;
            // 1.61.0: the line ends on the real aim bone point, so neck,
            // waist and legs match the aim pick.
            const wraith::Vec3 aimHead = p.hasHead ? p.head : p.body;
            const wraith::Vec3 aimBody = p.hasBody ? p.body : p.head;
            const wraith::Vec3 point = aimBonePointBlended(aimHead, aimBody);
            float tx = 0.f, ty = 0.f;
            if (!wraith::worldToScreen(cam, point, tx, ty)) break;
            const esp::Point from = esp::snaplineStart(gSet.aimLineFrom.load(), cx, cy, display.y);
            // 1.59.0: the aim line picks its colour and opacity, and can end
            // with a dot on the target point.
            const esp::Rgb targetRgb = esp::targetColor(gSet.targetColor.load());
            const esp::Rgb enemyRgb = esp::enemyColor(gSet.espColor.load(), p.team, clock,
                gSet.rgbSpeed.load());
            const esp::Rgb lineRgb = esp::aimLineColor(gSet.aimLineColor.load(), targetRgb, enemyRgb);
            const int lineAlpha = esp::fovAlpha(235, gSet.aimLineOpacity.load());
            const ImU32 lineColor = IM_COL32(lineRgb.r, lineRgb.g, lineRgb.b, lineAlpha);
            draw->AddLine(ImVec2(from.x, from.y), ImVec2(tx, ty), lineColor,
                esp::snaplineWidth(gSet.aimLineWidth.load()));
            if (gSet.aimLineDot.load()) {
                draw->AddCircleFilled(ImVec2(tx, ty), 4.f, lineColor, 16);
                draw->AddCircle(ImVec2(tx, ty), 4.f, IM_COL32(0, 0, 0, lineAlpha * 3 / 4), 16, 1.2f);
            }
            break;
        }
    }

    // 1.30.0: edge arrows for enemies outside the view. The nearest eight stay
    // so the screen edges never fill up; a locked target shows in gold, the
    // rest in their team colour. The distance text sits inside the arrow.
    if (gSet.offscreen.load()) {
        struct Marker {
            wraith::EdgeMarker edge;
            float distance = 0.f;
            int team = 0;
            bool locked = false;
            bool mate = false;
        };
        std::vector<Marker> markers;
        for (const auto& p : st.players) {
            if (p.root == st.me) continue;
            const bool mate = skipMates && p.team != 0 && p.team == myTeam;
            if (mate && !gSet.teamEsp.load()) continue;
            if (gSet.maxDistance.load() > 0.f && p.distance > gSet.maxDistance.load()) continue;
            if (esp::hideDeadPlayer(p.health, gSet.hideDead.load())) continue;
            const wraith::Vec3 point = p.hasHead ? p.head : p.body;
            // 1.52.0: a positive arrow radius puts the marker on a ring around
            // the screen centre; 0 keeps it on the screen edge.
            const wraith::EdgeMarker m = wraith::edgeMarker(cam, point, 28.f,
                static_cast<float>(gSet.arrowRadius.load()));
            if (!m.visible) continue;
            markers.push_back(Marker{ m, p.distance, p.team, target != 0 && p.root == target, mate });
        }
        std::sort(markers.begin(), markers.end(),
            [](const Marker& a, const Marker& b) { return a.distance < b.distance; });
        if (markers.size() > 8) markers.resize(8);

        ImFont* font = theme::fontSmall;
        const esp::Rgb mateRgb = esp::teamColor(gSet.teamColor.load());
        for (const Marker& item : markers) {
            const esp::Rgb enemyRgb = esp::enemyColor(gSet.espColor.load(), item.team, clock,
                gSet.rgbSpeed.load());
            const ImU32 color = item.locked ? lockedColor()
                : (item.mate ? IM_COL32(mateRgb.r, mateRgb.g, mateRgb.b, 235)
                             : tintColor(gSet.offscreenColor.load(), enemyRgb));
            const ImU32 edge = IM_COL32(0, 0, 0, 190);
            // 1.59.0: the arrow size follows the arrow scale slider and the
            // arrow can be an outline only.
            const float scale = wraith::arrowScaleFactor(gSet.arrowScale.load());
            const wraith::ArrowShape outer = wraith::arrowShape(item.edge.x, item.edge.y,
                item.edge.dirX, item.edge.dirY, 11.5f * scale);
            const wraith::ArrowShape inner = wraith::arrowShape(item.edge.x, item.edge.y,
                item.edge.dirX, item.edge.dirY, 8.5f * scale);
            if (gSet.arrowFilled.load()) {
                draw->AddTriangleFilled(ImVec2(outer.x[0], outer.y[0]),
                    ImVec2(outer.x[1], outer.y[1]), ImVec2(outer.x[2], outer.y[2]), edge);
                draw->AddTriangleFilled(ImVec2(inner.x[0], inner.y[0]),
                    ImVec2(inner.x[1], inner.y[1]), ImVec2(inner.x[2], inner.y[2]), color);
            } else {
                draw->AddTriangle(ImVec2(outer.x[0], outer.y[0]),
                    ImVec2(outer.x[1], outer.y[1]), ImVec2(outer.x[2], outer.y[2]), edge, 3.2f);
                draw->AddTriangle(ImVec2(inner.x[0], inner.y[0]),
                    ImVec2(inner.x[1], inner.y[1]), ImVec2(inner.x[2], inner.y[2]), color, 1.6f);
            }

            char text[32]{};
            std::snprintf(text, sizeof(text), "%.0f %s",
                esp::distanceValue(item.distance, distanceUnit), esp::distanceUnitName(distanceUnit));
            const float textW = font
                ? font->CalcTextSizeA(13.f, 100000.f, 0.f, text).x
                : ImGui::CalcTextSize(text).x;
            const float textH = 13.f;
            ImVec2 at(item.edge.x - item.edge.dirX * 22.f * scale - textW * 0.5f,
                item.edge.y - item.edge.dirY * 22.f * scale - textH * 0.5f);
            if (at.x < 4.f) at.x = 4.f;
            if (at.y < 4.f) at.y = 4.f;
            if (at.x + textW > display.x - 4.f) at.x = display.x - 4.f - textW;
            if (at.y + textH > display.y - 4.f) at.y = display.y - 4.f - textH;
            drawEspText(draw, font, 13.f, at.x, at.y, color, text, gSet.textOutline.load());
        }
    }
}

// Custom crosshair: drawn on the foreground list so it sits above the ESP
// boxes and the radar, at the centre of the overlay, with or without a match.
void drawCrosshair()
{
    if (!gSet.crosshair.load()) return;
    // 1.54.0: hide the custom crosshair while the aim key is held.
    if (xhair::hiddenWhileAiming(gSet.crosshairAimHide.load(),
            app::keyDown(gSet.aimKey.load())))
        return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;

    const float thickness = gSet.crosshairThickness.load() > 0.f ? gSet.crosshairThickness.load() : 1.f;
    // 1.23.0: breathe makes the arms breathe once every 1.6 s; the gap and the
    // centre dot keep their size so the sight stays readable.
    const float clock = static_cast<float>(ImGui::GetTime());
    const xhair::Shape s = gSet.crosshairBreathe.load()
        ? xhair::breathed(gSet.crosshairStyle.load(), gSet.crosshairLength.load(),
            gSet.crosshairGap.load(), thickness, gSet.crosshairDot.load(), clock)
        : xhair::shape(gSet.crosshairStyle.load(), gSet.crosshairLength.load(),
            gSet.crosshairGap.load(), thickness, gSet.crosshairDot.load());
    // 1.22.0: colour 6 ("rgb") turns on the hue wheel while the overlay runs.
    const xhair::Rgb rgb = xhair::colorAt(gSet.crosshairColor.load(), clock,
        xhair::huePeriod(gSet.crosshairRgbSpeed.load()));
    // 1.28.0: one opacity slider scales the fill, the outline and the shadow.
    const int opacity = xhair::clampOpacity(
        static_cast<int>(gSet.crosshairOpacity.load() + 0.5f));
    const ImU32 tint = IM_COL32(rgb.r, rgb.g, rgb.b, xhair::opacityAlpha(255, opacity));
    const ImU32 edge = IM_COL32(0, 0, 0, xhair::opacityAlpha(190, opacity));
    const bool outline = gSet.crosshairOutline.load();
    // 1.24.0: the outline edge follows the outline slider (1..6 px).
    const float edgeWidth = xhair::outlineWidth(thickness, gSet.crosshairEdge.load());
    // 1.25.0: an optional soft drop shadow sits under the sight, shifted 1.5 px
    // down-right and wider than the outline, so the outline keeps the crisp edge.
    const bool shadow = gSet.crosshairShadow.load();
    const ImU32 shade = IM_COL32(0, 0, 0, xhair::opacityAlpha(xhair::shadowAlpha, opacity));
    const float shadowW = xhair::shadowWidth(thickness, gSet.crosshairEdge.load());
    const float cx = display.x * 0.5f;
    const float cy = display.y * 0.5f;
    const float sx = cx + xhair::shadowShift;
    const float sy = cy + xhair::shadowShift;

    ImDrawList* draw = ImGui::GetForegroundDrawList();
    for (int i = 0; i < s.count; ++i) {
        const xhair::Segment& seg = s.seg[i];
        if (shadow)
            draw->AddLine(ImVec2(cx + seg.x1 + xhair::shadowShift, cy + seg.y1 + xhair::shadowShift),
                ImVec2(cx + seg.x2 + xhair::shadowShift, cy + seg.y2 + xhair::shadowShift),
                shade, shadowW);
        if (outline)
            draw->AddLine(ImVec2(cx + seg.x1, cy + seg.y1), ImVec2(cx + seg.x2, cy + seg.y2),
                edge, edgeWidth);
        draw->AddLine(ImVec2(cx + seg.x1, cy + seg.y1), ImVec2(cx + seg.x2, cy + seg.y2),
            tint, thickness);
    }
    if (s.ring) {
        if (shadow)
            draw->AddCircle(ImVec2(sx, sy), s.ringRadius, shade, 64, shadowW);
        if (outline)
            draw->AddCircle(ImVec2(cx, cy), s.ringRadius, edge, 64, edgeWidth);
        draw->AddCircle(ImVec2(cx, cy), s.ringRadius, tint, 64, thickness);
    }
    if (s.dot) {
        if (shadow)
            draw->AddCircleFilled(ImVec2(sx, sy), s.dotRadius + 1.f + xhair::shadowSpread, shade, 16);
        if (outline) draw->AddCircleFilled(ImVec2(cx, cy), s.dotRadius + 1.f, edge, 16);
        draw->AddCircleFilled(ImVec2(cx, cy), s.dotRadius, tint, 16);
    }
}

void drawRadar()
{
    if (!gSet.radar.load() || !snapshotReady()) return;

    const State st = copyState();

    wraith::Vec3 origin{};
    bool haveOrigin = false;
    for (const auto& p : st.players) {
        if (p.root == st.me) { origin = p.body; haveOrigin = true; break; }
    }
    if (!haveOrigin && st.camera.valid) { origin = st.camera.origin; haveOrigin = true; }
    if (!haveOrigin) return;

    // 1.35.0: north up keeps the world axes fixed; the default rotates with yaw.
    const bool northUp = gSet.radarNorth.load();
    const wraith::RadarAxes axes = wraith::radarAxes(northUp, st.camera.yaw);
    const wraith::Vec3 forward = axes.forward;
    const wraith::Vec3 right = axes.right;
    float faceX = 0.f, faceY = -1.f;
    wraith::radarFacing(northUp, st.camera.yaw, faceX, faceY);
    const float perpX = -faceY;
    const float perpY = faceX;

    const float size = gSet.radarSize.load();
    float range = gSet.radarRange.load() <= 0.f ? 100.f : gSet.radarRange.load();
    const bool skipMates = gSet.teamCheck.load();
    const bool showMates = gSet.radarMates.load();
    const int myTeam = skipMates ? wraith::teamOf(st.players, st.me) : 0;
    // 1.57.0: radar auto range. The range follows the farthest shown dot, so
    // far enemies stay on the radar and a close fight zooms in.
    if (gSet.radarAuto.load()) {
        float farthest = 0.f;
        for (const auto& p : st.players) {
            if (p.root == st.me) continue;
            const bool mate = skipMates && p.team != 0 && p.team == myTeam;
            if (mate && !showMates) continue;
            // 1.59.0: dead players do not stretch the auto range when the
            // radar hides dead players.
            if (esp::hideDeadPlayer(p.health, gSet.hideDead.load())) continue;
            const wraith::Vec3 delta = p.body - origin;
            const float lx = wraith::dot(delta, right);
            const float lz = wraith::dot(delta, forward);
            const float d = std::sqrt(lx * lx + lz * lz);
            if (std::isfinite(d) && d > farthest) farthest = d;
        }
        range = wraith::radarAutoRange(farthest, app::limits::radarRangeMin,
            app::limits::radarRangeMax);
    }
    const float radius = size * 0.5f;
    const float scale = radius / range;

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    // 1.40.0: the radar sits in any of the four corners.
    // 1.52.0: the radar offset nudges it away from the corner.
    const wraith::RadarCenter rc = wraith::radarCenter(gSet.radarCorner.load(),
        display.x, display.y, size, 24.f, static_cast<float>(gSet.radarOffsetX.load()),
        static_cast<float>(gSet.radarOffsetY.load()));
    const ImVec2 center(rc.x, rc.y);
    const bool bg = gSet.radarBg.load();
    // 1.45.0: the radar background opacity follows the radar opacity slider.
    const int bgAlpha = esp::radarBgAlpha(gSet.radarOpacity.load());

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    // 1.39.0: the radar frame can be a square instead of a circle.
    const bool square = gSet.radarSquare.load();
    // 1.60.0: radar colour and frame. The frame, grid, ticks, rings, labels,
    // north mark, crosshair and sweep follow the radar colour; radar frame
    // off hides the frame, the ticks and the grid lines.
    const esp::Rgb frameRgb = esp::radarColor(gSet.radarColor.load());
    const bool frameOn = gSet.radarFrame.load();
    const ImU32 frameColor = IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 110);
    const ImU32 gridColor = IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 40);
    const ImU32 tickColor = IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 150);
    const ImU32 ringColor = IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 90);
    const ImU32 labelColor = IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 220);
    const ImU32 northColor = IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 235);
    const ImU32 crossColor = IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 80);
    const ImU32 dotColor = IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 150);
    if (square) {
        const ImVec2 min(center.x - radius, center.y - radius);
        const ImVec2 max(center.x + radius, center.y + radius);
        if (bg) draw->AddRectFilled(min, max, IM_COL32(11, 14, 20, bgAlpha), 6.f);
        if (frameOn) draw->AddRect(min, max, frameColor, 6.f, 0, 1.5f);
        if (bg && frameOn) {
            for (int i = 1; i <= 2; ++i) {
                const float t = static_cast<float>(i) / 3.f;
                const float gx = min.x + size * t;
                const float gy = min.y + size * t;
                draw->AddLine(ImVec2(gx, min.y + 4.f), ImVec2(gx, max.y - 4.f), gridColor, 1.f);
                draw->AddLine(ImVec2(min.x + 4.f, gy), ImVec2(max.x - 4.f, gy), gridColor, 1.f);
            }
        }
    } else {
        if (bg) draw->AddCircleFilled(center, radius, IM_COL32(11, 14, 20, bgAlpha), 64);
        if (frameOn) draw->AddCircle(center, radius, frameColor, 64, 1.5f);
        if (bg && frameOn) {
            draw->AddCircle(center, radius * 0.66f, gridColor, 64, 1.f);
            draw->AddCircle(center, radius * 0.33f, gridColor, 64, 1.f);
        }
    }
    if (frameOn) {
        for (int i = 0; i < 4; ++i) {
            const float a = static_cast<float>(i) * 1.5707963f;
            const float dx = std::cos(a), dy = std::sin(a);
            draw->AddLine(ImVec2(center.x + dx * (radius - 5.f), center.y + dy * (radius - 5.f)),
                ImVec2(center.x + dx * radius, center.y + dy * radius), tickColor, 1.4f);
        }
    }
    // 1.56.0: radar distance rings with range labels at one third and two
    // thirds of the range.
    if (gSet.radarRings.load()) {
        ImFont* font = theme::fontSmall;
        const float labelPx = 11.f;
        for (int i = 1; i <= 2; ++i) {
            const float r = radius * static_cast<float>(i) / 3.f;
            if (square) {
                draw->AddRect(ImVec2(center.x - r, center.y - r),
                    ImVec2(center.x + r, center.y + r), ringColor, 4.f, 0, 1.f);
            } else {
                draw->AddCircle(center, r, ringColor, 48, 1.f);
            }
            const std::string label = wraith::radarRingLabel(range, i);
            if (label.empty()) continue;
            const ImVec2 ts = font ? font->CalcTextSizeA(labelPx, 100000.f, 0.f, label.c_str())
                                   : ImGui::CalcTextSize(label.c_str());
            const float lx = center.x + r * 0.7071f - ts.x * 0.5f;
            const float ly = center.y - r * 0.7071f - ts.y * 0.5f;
            draw->AddRectFilled(ImVec2(lx - 3.f, ly - 1.f),
                ImVec2(lx + ts.x + 3.f, ly + ts.y + 1.f), IM_COL32(11, 14, 20, 170), 3.f);
            if (font) draw->AddText(font, labelPx, ImVec2(lx, ly), labelColor, label.c_str());
            else draw->AddText(ImVec2(lx, ly), labelColor, label.c_str());
        }
    }
    // 1.57.0: radar range label at the bottom centre inside the radar.
    if (gSet.radarRangeLabel.load()) {
        const std::string label = wraith::radarRangeLabel(range);
        if (!label.empty()) {
            ImFont* font = theme::fontSmall;
            const float labelPx = 11.f;
            const ImVec2 ts = font ? font->CalcTextSizeA(labelPx, 100000.f, 0.f, label.c_str())
                                   : ImGui::CalcTextSize(label.c_str());
            const float lx = center.x - ts.x * 0.5f;
            const float ly = center.y + radius - ts.y - 8.f;
            draw->AddRectFilled(ImVec2(lx - 3.f, ly - 1.f),
                ImVec2(lx + ts.x + 3.f, ly + ts.y + 1.f), IM_COL32(11, 14, 20, 170), 3.f);
            if (font) draw->AddText(font, labelPx, ImVec2(lx, ly), labelColor, label.c_str());
            else draw->AddText(ImVec2(lx, ly), labelColor, label.c_str());
        }
    }
    // 1.57.0: radar north mark. A small N on the rim shows where north is;
    // in rotate mode it turns with the yaw.
    if (gSet.radarNorthMark.load()) {
        float nx = 0.f, ny = -1.f;
        wraith::radarNorthDir(northUp, st.camera.yaw, nx, ny);
        const float rim = radius - 10.f;
        if (rim > 0.f) {
            const ImVec2 at(center.x + nx * rim, center.y + ny * rim);
            ImFont* font = theme::fontSmall;
            const float labelPx = 11.f;
            const char* label = "N";
            const ImVec2 ts = font ? font->CalcTextSizeA(labelPx, 100000.f, 0.f, label)
                                   : ImGui::CalcTextSize(label);
            draw->AddCircleFilled(at, 8.f, IM_COL32(11, 14, 20, 200), 16);
            if (font) draw->AddText(font, labelPx, ImVec2(at.x - ts.x * 0.5f, at.y - ts.y * 0.5f),
                northColor, label);
            else draw->AddText(ImVec2(at.x - ts.x * 0.5f, at.y - ts.y * 0.5f), northColor, label);
        }
    }
    // 1.52.0: radar crosshair lines and a small centre dot.
    if (gSet.radarCross.load()) {
        const float inner = radius - 4.f;
        if (inner > 0.f) {
            draw->AddLine(ImVec2(center.x - inner, center.y), ImVec2(center.x + inner, center.y),
                crossColor, 1.f);
            draw->AddLine(ImVec2(center.x, center.y - inner), ImVec2(center.x, center.y + inner),
                crossColor, 1.f);
        }
        draw->AddCircle(center, 2.5f, dotColor, 12, 1.f);
    }

    if (gSet.radarCone.load() && st.camera.valid && st.camera.fovY > 1.f) {
        const float aspect = display.y > 1.f ? display.x / display.y : 1.6f;
        const float halfY = st.camera.fovY * 0.5f * 3.14159265f / 180.f;
        float halfAngle = std::atan(std::tan(halfY) * aspect);
        if (halfAngle > 1.5f) halfAngle = 1.5f;
        if (halfAngle < 0.1f) halfAngle = 0.1f;

        const float c = std::cos(halfAngle), s = std::sin(halfAngle);
        const ImVec2 left(center.x + (faceX * c - perpX * s) * radius,
            center.y + (faceY * c - perpY * s) * radius);
        const ImVec2 rightEdge(center.x + (faceX * c + perpX * s) * radius,
            center.y + (faceY * c + perpY * s) * radius);
        // 1.61.0: the view cone follows the radar colour too.
        draw->AddTriangleFilled(center, left, rightEdge,
            IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 26));
        draw->AddLine(center, left, IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 90), 1.f);
        draw->AddLine(center, rightEdge, IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, 90), 1.f);
    }

    // 1.56.0: radar sweep. A rotating line with a short fading tail.
    if (gSet.radarSweep.load()) {
        const float a = wraith::radarSweepAngle(clipClock());
        const float len = radius - 3.f;
        if (len > 0.f) {
            for (int i = 4; i >= 0; --i) {
                const float ang = a - static_cast<float>(i) * 0.14f;
                const int alpha = i == 0 ? 150 : 90 - i * 18;
                draw->AddLine(center,
                    ImVec2(center.x + std::cos(ang) * len, center.y + std::sin(ang) * len),
                    IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, alpha), i == 0 ? 1.6f : 1.f);
            }
        }
    }

    // 1.47.0: radar trail. Each enemy leaves a short line of fading dots
    // behind it, so the radar shows where a player came from.
    struct TrailPoint {
        wraith::Vec3 pos{};
        double at = 0.0;
    };
    static std::unordered_map<uintptr_t, std::deque<TrailPoint>> trails;
    const bool trailOn = gSet.radarTrail.load();
    const double trailNow = clipClock();
    if (trailOn) {
        for (auto it = trails.begin(); it != trails.end();) {
            if (it->second.empty() || trailNow - it->second.back().at > 2.0)
                it = trails.erase(it);
            else
                ++it;
        }
    } else if (!trails.empty()) {
        trails.clear();
    }
    // 1.53.0: radar heading. The last body spot per enemy gives the move
    // direction, so each dot gets a small arrow that points where it goes.
    struct HeadingPoint {
        wraith::Vec3 pos{};
        float dirX = 0.f;
        float dirY = 0.f;
        bool hasPos = false;
        bool ok = false;
        double seen = 0.0;
    };
    static std::unordered_map<uintptr_t, HeadingPoint> headings;
    const bool headingOn = gSet.radarHeading.load();
    const double headingNow = clipClock();
    if (headingOn) {
        for (auto it = headings.begin(); it != headings.end();) {
            if (headingNow - it->second.seen > 2.0) it = headings.erase(it);
            else ++it;
        }
    } else if (!headings.empty()) {
        headings.clear();
    }
    // 1.58.0: radar last seen. A dim ring stays at the last known radar spot
    // for a few seconds after an enemy leaves the range or the list.
    struct LastSeen {
        wraith::Vec3 pos{};
        double at = 0.0;
        bool live = false;
    };
    static std::unordered_map<uintptr_t, LastSeen> lastSeen;
    const bool lastSeenOn = gSet.radarLastSeen.load();
    const double lastSeenNow = clipClock();
    const double markLife = wraith::markLifeMs(gSet.markSeconds.load());
    if (lastSeenOn) {
        for (auto& item : lastSeen) item.second.live = false;
        for (auto it = lastSeen.begin(); it != lastSeen.end();) {
            if (lastSeenNow - it->second.at > markLife) it = lastSeen.erase(it);
            else ++it;
        }
    } else if (!lastSeen.empty()) {
        lastSeen.clear();
    }
    for (const auto& p : st.players) {
        if (p.root == st.me) continue;
        const bool mate = skipMates && p.team != 0 && p.team == myTeam;
        if (mate && !showMates) continue;
        // 1.59.0: the body point is always valid, and dead players stay off
        // the radar when hide dead is on.
        if (esp::hideDeadPlayer(p.health, gSet.hideDead.load())) continue;
        const wraith::Vec3 delta = p.body - origin;
        const float lx = wraith::dot(delta, right);
        const float lz = wraith::dot(delta, forward);
        if (!std::isfinite(lx) || !std::isfinite(lz)) continue;
        // 1.37.0: the dot stays inside the round radar.
        // 1.39.0: a square radar keeps the dot inside the square.
        if (!wraith::radarInRangeShape(lx, lz, range, square)) continue;
        if (lastSeenOn) {
            LastSeen& entry = lastSeen[p.root];
            entry.pos = p.body;
            entry.at = lastSeenNow;
            entry.live = true;
        }

        const ImVec2 dot(center.x + lx * scale, center.y - lz * scale);
        // 1.38.0: teammates show as small green dots when radar mates is on.
        // 1.50.0: the dot follows the team colour setting.
        if (mate) {
            const esp::Rgb mateRgb = esp::teamColor(gSet.teamColor.load());
            draw->AddCircleFilled(dot, 4.2f, IM_COL32(11, 14, 20, 220), 16);
            draw->AddCircleFilled(dot, 2.6f, IM_COL32(mateRgb.r, mateRgb.g, mateRgb.b, 220), 16);
            continue;
        }
        const bool locked = gAimTarget.load() != 0 && p.root == gAimTarget.load();
        // 1.57.0: radar dot scale. A near dot keeps full size and a far dot
        // shrinks, so distance reads at a glance.
        const float dotMul = gSet.radarDotScale.load()
            ? wraith::radarDotScale(std::sqrt(lx * lx + lz * lz), range) : 1.f;
        // 1.47.0: trail dots fade out behind the enemy dot.
        if (trailOn) {
            auto& list = trails[p.root];
            if (list.empty()
                || (trailNow - list.back().at) * 1000.0 >= wraith::radarTrailStepMs) {
                list.push_back(TrailPoint{ p.body, trailNow });
                while (!list.empty()
                    && (trailNow - list.front().at) * 1000.0 > wraith::radarTrailLifeMs)
                    list.pop_front();
            }
            const esp::Rgb trailRgb = esp::enemyColor(gSet.espColor.load(), p.team,
                static_cast<float>(trailNow), gSet.rgbSpeed.load());
            const ImU32 base = locked ? lockedColor()
                : tintColor(gSet.radarDotColor.load(), trailRgb);
            for (const TrailPoint& tp : list) {
                const int alpha = wraith::radarTrailAlpha((trailNow - tp.at) * 1000.0);
                if (alpha <= 0) continue;
                const wraith::Vec3 td = tp.pos - origin;
                const float tlx = wraith::dot(td, right);
                const float tlz = wraith::dot(td, forward);
                if (!wraith::radarInRangeShape(tlx, tlz, range, square)) continue;
                const ImVec2 at(center.x + tlx * scale, center.y - tlz * scale);
                draw->AddCircleFilled(at, 2.2f,
                    (base & 0x00FFFFFFu) | (static_cast<ImU32>(alpha) << 24), 10);
            }
        }
        // 1.53.0: heading arrow beyond the dot. A small move keeps the last
        // arrow, so a standing enemy still shows where it walked.
        float headX = 0.f, headY = 0.f;
        bool haveHeading = false;
        if (headingOn) {
            HeadingPoint& hp = headings[p.root];
            if (hp.hasPos) {
                const wraith::Vec3 move = p.body - hp.pos;
                const wraith::RadarArrow arrow = wraith::radarHeading(
                    move.x, move.y, move.z, right, forward);
                if (arrow.ok) {
                    if (hp.ok) {
                        const float bx = hp.dirX * 0.6f + arrow.x * 0.4f;
                        const float by = hp.dirY * 0.6f + arrow.y * 0.4f;
                        const float len = std::sqrt(bx * bx + by * by);
                        if (len > 1e-4f) {
                            hp.dirX = bx / len;
                            hp.dirY = by / len;
                        }
                    } else {
                        hp.dirX = arrow.x;
                        hp.dirY = arrow.y;
                        hp.ok = true;
                    }
                }
            }
            hp.pos = p.body;
            hp.hasPos = true;
            hp.seen = headingNow;
            if (hp.ok) {
                headX = hp.dirX;
                headY = hp.dirY;
                haveHeading = true;
            }
        }
        // 1.39.0: the dot size follows the radar dot size slider.
        // 1.55.0: the icon style picks a dot, an arrow or a ring.
        const int dotSize = gSet.radarDotSize.load();
        const int iconKind = wraith::radarIconKind(gSet.radarIcon.load());
        const esp::Rgb radarRgb = esp::enemyColor(gSet.espColor.load(), p.team,
            static_cast<float>(clipClock()), gSet.rgbSpeed.load());
        const ImU32 dotColor = locked ? lockedColor()
            : tintColor(gSet.radarDotColor.load(), radarRgb);
        if (iconKind == 1) {
            float dirX = 0.f, dirY = -1.f;
            wraith::radarIconDir(haveHeading, headX, headY, dirX, dirY);
            const float len = (wraith::radarDotRadius(dotSize, locked) + 2.4f) * dotMul;
            const wraith::ArrowShape outer = wraith::arrowShape(dot.x, dot.y, dirX, dirY, len + 1.8f);
            draw->AddTriangleFilled(ImVec2(outer.x[0], outer.y[0]), ImVec2(outer.x[1], outer.y[1]),
                ImVec2(outer.x[2], outer.y[2]), IM_COL32(11, 14, 20, 220));
            const wraith::ArrowShape inner = wraith::arrowShape(dot.x, dot.y, dirX, dirY, len);
            draw->AddTriangleFilled(ImVec2(inner.x[0], inner.y[0]), ImVec2(inner.x[1], inner.y[1]),
                ImVec2(inner.x[2], inner.y[2]), dotColor);
        } else if (iconKind == 2) {
            const float r = wraith::radarDotRadius(dotSize, locked) * dotMul;
            draw->AddCircleFilled(dot, r + 1.8f, IM_COL32(11, 14, 20, 220), 16);
            draw->AddCircle(dot, r, dotColor, 16, 2.2f);
        } else {
            draw->AddCircleFilled(dot, wraith::radarDotOuter(dotSize, locked) * dotMul,
                IM_COL32(11, 14, 20, 220), 16);
            draw->AddCircleFilled(dot, wraith::radarDotRadius(dotSize, locked) * dotMul, dotColor, 16);
        }
        // 1.54.0: health ring around the dot. The arc length follows the
        // enemy health, so a hurt enemy is easy to read on the radar.
        if (gSet.radarHealth.load()) {
            const float frac = wraith::radarHealthFrac(p.health);
            const float ringR = wraith::radarDotOuter(dotSize, locked) * dotMul + 2.6f;
            draw->AddCircle(dot, ringR, IM_COL32(11, 14, 20, 210), 20, 2.8f);
            if (frac > 0.f) {
                const float a0 = -1.5707963f;
                draw->PathArcTo(dot, ringR, a0, a0 + 6.2831853f * frac, 18);
                draw->PathStroke(healthColor(p.health, gSet.healthColor.load()), 0, 1.8f);
            }
        }
        // 1.53.0: heading arrow beyond the dot. The arrow icon already points
        // along the heading, so the extra arrow is skipped for that style.
        if (haveHeading && iconKind != 1) {
            const float dr = wraith::radarDotRadius(dotSize, locked) * dotMul;
            const float ax = dot.x + headX * (dr + 4.5f);
            const float ay = dot.y + headY * (dr + 4.5f);
            const esp::Rgb headRgb = esp::enemyColor(gSet.espColor.load(), p.team,
                static_cast<float>(headingNow), gSet.rgbSpeed.load());
            const ImU32 arrowColor = locked ? lockedColor()
                : tintColor(gSet.radarDotColor.load(), headRgb);
            const wraith::ArrowShape outer = wraith::arrowShape(ax, ay, headX, headY, 4.8f);
            draw->AddTriangleFilled(ImVec2(outer.x[0], outer.y[0]), ImVec2(outer.x[1], outer.y[1]),
                ImVec2(outer.x[2], outer.y[2]), IM_COL32(11, 14, 20, 220));
            const wraith::ArrowShape inner = wraith::arrowShape(ax, ay, headX, headY, 3.4f);
            draw->AddTriangleFilled(ImVec2(inner.x[0], inner.y[0]), ImVec2(inner.x[1], inner.y[1]),
                ImVec2(inner.x[2], inner.y[2]), arrowColor);
        }
    }

    // 1.58.0: radar last seen rings for enemies that left the range or the
    // list. The ring sits at the last known spot and fades with the mark time.
    if (lastSeenOn) {
        for (const auto& item : lastSeen) {
            const LastSeen& entry = item.second;
            if (entry.live) continue;
            const int alpha = wraith::radarLastSeenAlpha((lastSeenNow - entry.at) * 1000.0,
                markLife);
            if (alpha <= 0) continue;
            const wraith::Vec3 delta = entry.pos - origin;
            const float lx = wraith::dot(delta, right);
            const float lz = wraith::dot(delta, forward);
            if (!std::isfinite(lx) || !std::isfinite(lz)) continue;
            if (!wraith::radarInRangeShape(lx, lz, range, square)) continue;
            const ImVec2 at(center.x + lx * scale, center.y - lz * scale);
            draw->AddCircle(at, 4.6f, IM_COL32(11, 14, 20, 200 * alpha / 255), 14, 2.4f);
            // 1.61.0: the last seen ring follows the radar colour too.
            draw->AddCircle(at, 4.6f, IM_COL32(frameRgb.r, frameRgb.g, frameRgb.b, alpha),
                14, 1.4f);
        }
    }

    // Own facing marker: up in rotate mode, turned with the yaw in north-up mode.
    // 1.59.0: the radar self switch hides it for a clean radar.
    if (gSet.radarSelf.load()) {
        draw->AddTriangleFilled(
            ImVec2(center.x + faceX * 9.f, center.y + faceY * 9.f),
            ImVec2(center.x - faceX * 6.f - perpX * 6.5f, center.y - faceY * 6.f - perpY * 6.5f),
            ImVec2(center.x - faceX * 6.f + perpX * 6.5f, center.y - faceY * 6.f + perpY * 6.5f),
            IM_COL32(11, 14, 20, 220));
        draw->AddTriangleFilled(
            ImVec2(center.x + faceX * 6.5f, center.y + faceY * 6.5f),
            ImVec2(center.x - faceX * 4.5f - perpX * 4.5f, center.y - faceY * 4.5f - perpY * 4.5f),
            ImVec2(center.x - faceX * 4.5f + perpX * 4.5f, center.y - faceY * 4.5f + perpY * 4.5f),
            IM_COL32(240, 242, 247, 235));
    }
}

// 1.56.0: target pill near the crosshair. It shows the locked aim target
// when there is one, else the closest target the HUD line uses.
void drawTargetHud()
{
    if (!gSet.targetHud.load() || !snapshotReady()) return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    const State st = copyState();
    const bool teamCheck = gSet.teamCheck.load();
    const int myTeam = teamCheck ? wraith::teamOf(st.players, st.me) : 0;
    wraith::ClosestTarget target{};
    const uintptr_t locked = gAimTarget.load();
    if (locked != 0) {
        for (const auto& p : st.players) {
            if (p.root != locked) continue;
            if (!std::isfinite(p.distance) || !(p.distance > 0.f)) break;
            target.found = true;
            target.root = p.root;
            target.distance = p.distance;
            target.health = p.health;
            target.team = p.team;
            break;
        }
    }
    if (!target.found)
        target = wraith::closestTarget(st.players, st.me, teamCheck, myTeam,
            gSet.maxDistance.load());
    // 1.57.0: the pill can show only the locked aim target.
    const bool lockedTarget = locked != 0 && target.found && target.root == locked;
    if (gSet.targetHudLocked.load() && !lockedTarget) return;
    // 1.58.0: target speed from the last body spot of the target.
    std::string line;
    struct SpeedSample {
        wraith::Vec3 pos{};
        double ms = 0.0;
        bool has = false;
    };
    static std::unordered_map<uintptr_t, SpeedSample> speedSamples;
    if (gSet.targetHudSpeed.load()) {
        const double nowMs = clipClock() * 1000.0;
        // 1.59.0: drop old samples, so the table never grows across matches.
        for (auto it = speedSamples.begin(); it != speedSamples.end();) {
            if (nowMs - it->second.ms > 5000.0) it = speedSamples.erase(it);
            else ++it;
        }
        float speed = 0.f;
        bool known = false;
        for (const auto& p : st.players) {
            if (p.root != target.root) continue;
            SpeedSample& sample = speedSamples[p.root];
            if (sample.has) {
                speed = wraith::localSpeedMps(sample.pos.x, sample.pos.y, sample.pos.z,
                    p.body.x, p.body.y, p.body.z, nowMs - sample.ms);
                known = true;
            }
            sample.pos = p.body;
            sample.ms = nowMs;
            sample.has = true;
            break;
        }
        line = wraith::targetHudSpeedText(target, speed, known);
    } else {
        // 1.60.0: turning the speed line off drops the old samples.
        if (!speedSamples.empty()) speedSamples.clear();
        line = wraith::targetHudText(target);
    }
    if (line.empty()) return;
    ImFont* font = theme::fontSmall;
    const float px = 13.f;
    const ImVec2 size = font ? font->CalcTextSizeA(px, 100000.f, 0.f, line.c_str())
                             : ImGui::CalcTextSize(line.c_str());
    // 1.57.0: a small health bar sits under the line when health is known.
    const bool barOn = gSet.targetHudBar.load() && std::isfinite(target.health)
        && target.health >= 0.f;
    const float w = size.x + 16.f;
    const float h = barOn ? 30.f : 22.f;
    const float cx = display.x * 0.5f;
    const float cy = display.y * 0.5f;
    float x = cx + 26.f;
    float y = cy + 26.f;
    if (x + w > display.x - 8.f) x = cx - 26.f - w;
    if (y + h > display.y - 8.f) y = cy - 26.f - h;
    if (x < 8.f) x = 8.f;
    if (y < 8.f) y = 8.f;
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(11, 14, 20, 190), 6.f);
    draw->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(148, 163, 184, 70), 6.f, 0, 1.f);
    const ImU32 color = lockedTarget ? lockedColor()
        : enemyColor(gSet.espColor.load(), target.team, static_cast<float>(clipClock()));
    if (font) draw->AddText(font, px, ImVec2(x + 8.f, y + 4.f), color, line.c_str());
    else draw->AddText(ImVec2(x + 8.f, y + 4.f), color, line.c_str());
    if (barOn) {
        const float frac = wraith::targetHudHealthFrac(target.health);
        const float bx = x + 8.f;
        const float by = y + 22.f;
        const float bw = w - 16.f;
        const float bh = 4.f;
        draw->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh),
            IM_COL32(148, 163, 184, 70), 2.f);
        if (frac > 0.f)
            draw->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw * frac, by + bh),
                healthColor(target.health, gSet.healthColor.load()), 2.f);
    }
}

// 1.62.0: trigger mark. Draws the trigger target the trigger tests: a green
// ring on the aim, head or chest point, or the green box outline in box mode.
// It uses the same pick as the trigger, so what you see is what fires.
void drawTriggerMark()
{
    if (!gSet.triggerMark.load() || !gSet.triggerbot.load() || !snapshotReady()) return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    const State st = copyState();
    wraith::Camera cam = st.camera;
    cam.width = static_cast<int>(display.x);
    cam.height = static_cast<int>(display.y);
    if (!cam.valid || cam.width <= 0) return;
    const int myTeam = gSet.teamCheck.load() ? wraith::teamOf(st.players, st.me) : 0;
    const float range = wraith::triggerRange(static_cast<float>(gSet.triggerDistance.load()),
        wraith::aimRange(gSet.aimDistance.load(), gSet.maxDistance.load()));
    wraith::TargetFilter filter;
    filter.focusDowned = gSet.focusDowned.load();
    filter.minDistance = static_cast<float>(gSet.minDistance.load());
    filter.healthFilter = gSet.healthFilter.load();
    filter.filterHealth = gSet.filterHealth.load();
    const wraith::AimPick trig = wraith::pickTriggerTarget(st.players, cam, st.me,
        gSet.triggerRadius.load(), range, myTeam, gSet.triggerTarget.load(),
        currentAimBone(), gSet.triggerSlack.load(), gSet.boxHeight.load(),
        gSet.boxWidth.load(), gSet.boxOffsetY.load(), filter);
    if (!trig.found) return;
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const ImU32 markColor = IM_COL32(90, 235, 130, 235);
    const ImU32 markEdge = IM_COL32(0, 0, 0, 190);
    const int mode = wraith::clampTriggerTarget(gSet.triggerTarget.load());
    if (mode == wraith::triggerBox) {
        for (const auto& p : st.players) {
            if (p.root != trig.root) continue;
            float hx = 0.f, hy = 0.f, bx = 0.f, by = 0.f;
            if (!wraith::worldToScreen(cam, p.hasHead ? p.head : p.body, hx, hy)) break;
            if (!wraith::worldToScreen(cam, p.hasBody ? p.body : p.head, bx, by)) break;
            const esp::BoxRect box = esp::boxRect(hx, hy, bx, by, gSet.boxHeight.load(),
                gSet.boxWidth.load(), gSet.boxOffsetY.load());
            const float slack = static_cast<float>(gSet.triggerSlack.load());
            const float left = box.left - slack;
            const float top = box.top - slack;
            const float right = box.left + box.width + slack;
            const float bottom = box.top + box.height + slack;
            draw->AddRect(ImVec2(left, top), ImVec2(right, bottom), markEdge, 0.f, 0, 3.6f);
            draw->AddRect(ImVec2(left, top), ImVec2(right, bottom), markColor, 0.f, 0, 1.6f);
            break;
        }
    } else {
        float tx = 0.f, ty = 0.f;
        if (!wraith::worldToScreen(cam, trig.point, tx, ty)) return;
        draw->AddCircle(ImVec2(tx, ty), 7.f, markEdge, 20, 3.4f);
        draw->AddCircle(ImVec2(tx, ty), 7.f, markColor, 20, 1.6f);
        draw->AddCircleFilled(ImVec2(tx, ty), 2.f, markColor, 12);
    }
}

// 1.67.0: live event log height, so the active list and the session panel
// can move below it (top corners) or above it (bottom corners).
float liveEventLogHeight()
{
    if (!gSet.eventLog.load()) return 0.f;
    const double now = clipClock();
    const double life = static_cast<double>(std::clamp(gSet.eventLogSeconds.load(),
        app::limits::eventLogSecondsMin, app::limits::eventLogSecondsMax));
    size_t live = 0;
    for (auto it = gEventLog.rbegin(); it != gEventLog.rend(); ++it) {
        if (wraith::eventLogAlpha(now - it->at, life) <= 0) continue;
        ++live;
        if (live >= kEventLogMax) break;
    }
    if (live == 0) return 0.f;
    return static_cast<float>(live) * 22.f + static_cast<float>(live - 1) * 4.f;
}

std::vector<std::string> activeListLinesNow()
{
    const wraith::ActiveItem items[] = {
        { "aimbot", gSet.aimbot.load() },
        { "triggerbot", gSet.triggerbot.load() },
        { "esp", gSet.esp.load() },
        { "radar", gSet.radar.load() },
        { "crosshair", gSet.crosshair.load() },
        { "hud", gSet.hud.load() },
        { "fov circle", gSet.fovCircle.load() },
        { "esp trail", gSet.espTrail.load() },
        { "watermark", gSet.watermark.load() },
        { "compass", gSet.compass.load() },
        { "event log", gSet.eventLog.load() },
        { "key list", gSet.keyList.load() },
        { "target hud", gSet.targetHud.load() },
        { "aim line", gSet.aimLine.load() },
        { "target marker", gSet.targetMarker.load() },
        { "trigger mark", gSet.triggerMark.load() },
        { "prediction dot", gSet.predictionDot.load() },
        { "deadzone ring", gSet.deadzoneRing.load() },
        { "trigger circle", gSet.triggerCircle.load() },
        { "radar rings", gSet.radarRings.load() },
        { "radar sweep", gSet.radarSweep.load() },
        { "radar health", gSet.radarHealth.load() },
        { "radar trail", gSet.radarTrail.load() },
        { "radar heading", gSet.radarHeading.load() },
        { "radar last seen", gSet.radarLastSeen.load() },
        { "death mark", gSet.deathMark.load() },
        { "move arrow", gSet.moveArrow.load() },
        { "head dot", gSet.headDot.load() },
        { "head ring", gSet.headRing.load() },
        { "snaplines", gSet.snaplines.load() },
        { "boxes", gSet.box.load() },
        { "health bars", gSet.healthBar.load() },
        { "distance", gSet.distance.load() },
        { "offscreen arrows", gSet.offscreen.load() },
        { "team esp", gSet.teamEsp.load() },
        { "radar mates", gSet.radarMates.load() },
        { "aim once", gSet.aimOnce.load() },
        { "lock one", gSet.lockOne.load() },
        { "mouse blend", gSet.mouseBlend.load() },
        { "loss grace", gSet.lossGrace.load() > 0 },
        { "max speed", gSet.aimSpeed.load() > 0 },
        { "aim time", gSet.aimTime.load() > 0 },
        { "combined aim", gSet.aimPriority.load() == 3 },
        { "aim spring", gSet.aimSpring.load() },
        { "aim curve", gSet.aimCurve.load() > 0 },
        { "recoil pull", gSet.recoilPull.load() > 0 },
        { "recoil return", gSet.recoilReturn.load() > 0 },
        { "hit marker", gSet.hitMarker.load() },
        { "damage numbers", gSet.damageNumbers.load() },
        { "session stats", gSet.sessionStats.load() },
        { "down alert", gSet.downAlert.load() },
        { "self hp alert", gSet.selfHpAlert.load() > 0 },
    };
    return wraith::activeListLines(items, sizeof(items) / sizeof(items[0]));
}

float activeListHeight(const std::vector<std::string>& lines)
{
    if (lines.empty()) return 0.f;
    return 16.f * static_cast<float>(lines.size()) + 8.f * 2.f - 2.f;
}

// 1.65.0: active list. A small panel in the chosen corner names every
// feature that is on, so the screen tells what the overlay is doing.
void drawActiveList()
{
    if (!gSet.activeList.load()) return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    const std::vector<std::string> lines = activeListLinesNow();
    if (lines.empty()) return;
    ImFont* font = theme::fontSmall;
    const float px = 13.f;
    const float lineH = 16.f;
    const float padX = 12.f;
    const float padY = 8.f;
    float maxW = 0.f;
    for (const std::string& line : lines) {
        const ImVec2 size = font ? font->CalcTextSizeA(px, 100000.f, 0.f, line.c_str())
                                 : ImGui::CalcTextSize(line.c_str());
        if (size.x > maxW) maxW = size.x;
    }
    const float w = maxW + padX * 2.f;
    const float h = activeListHeight(lines);
    // 1.66.0: when the event log sits in the same corner, the list moves
    // below it (top corners) or above it (bottom corners), so the two panels
    // never overlap.
    const wraith::LogPoint at = wraith::activeListOrigin(
        wraith::clampActiveCorner(gSet.activeCorner.load()), display.x, display.y, w, h, 16.f,
        gSet.eventLog.load(), gSet.eventLogCorner.load(), liveEventLogHeight());
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(ImVec2(at.x, at.y), ImVec2(at.x + w, at.y + h),
        IM_COL32(11, 14, 20, 200), 8.f);
    draw->AddRect(ImVec2(at.x, at.y), ImVec2(at.x + w, at.y + h),
        IM_COL32(148, 163, 184, 70), 8.f, 0, 1.f);
    for (size_t i = 0; i < lines.size(); ++i) {
        const ImVec2 pos(at.x + padX, at.y + padY + lineH * static_cast<float>(i));
        const ImU32 rowColor = IM_COL32(170, 184, 204, 235);
        if (font) draw->AddText(font, px, pos, rowColor, lines[i].c_str());
        else draw->AddText(pos, rowColor, lines[i].c_str());
    }
}

// 1.67.0: hit marker, damage numbers and session stats. The health map
// compares each snapshot with the last one, so a drop counts as a hit and a
// drop to zero counts as a down. The menu and panic clear the map and the
// short lived entries, so nothing stale shows when the overlay comes back.
// 1.68.0: clear the feedback state. The menu, panic, the overlay toggle and
// hide unfocused call this, so a hidden overlay never counts the health
// change that happened while it was gone as a fresh hit when it comes back.
void clearHitFeedback()
{
    gHealthBefore.clear();
    gHitMarkers.clear();
    gDamageNumbers.clear();
    gLowHpLatch = false;
}

void drawHitFeedback()
{
    if (gMenuOpen.load() || gPanic.load()) {
        clearHitFeedback();
        return;
    }
    if (!snapshotReady()) {
        clearHitFeedback();
        return;
    }
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    const State st = copyState();
    if (st.players.empty()) {
        clearHitFeedback();
        return;
    }
    wraith::Camera cam = st.camera;
    cam.width = static_cast<int>(display.x);
    cam.height = static_cast<int>(display.y);
    const int myTeam = gSet.teamCheck.load() ? wraith::teamOf(st.players, st.me) : 0;
    const double now = clipClock();
    std::unordered_map<uintptr_t, float> next;
    next.reserve(st.players.size());
    for (const wraith::Player& p : st.players) {
        if (p.root == st.me) continue;
        if (gSet.teamCheck.load() && p.team != 0 && p.team == myTeam) continue;
        if (!std::isfinite(p.health) || p.health < 0.f) continue;
        const auto it = gHealthBefore.find(p.root);
        if (it != gHealthBefore.end()) {
            const float drop = wraith::healthDrop(it->second, p.health);
            if (drop > 0.f) {
                gSessionHits = gSessionHits.load() + 1;
                gSessionDamage = gSessionDamage.load() + static_cast<int>(std::lround(drop));
                if (gSet.hitMarker.load()) {
                    HitMarkerEntry entry;
                    entry.at = now;
                    entry.lifeMs = wraith::clampHitMarkerTime(gSet.hitMarkerTime.load());
                    entry.style = wraith::clampHitMarkerStyle(gSet.hitMarkerStyle.load());
                    entry.size = wraith::clampHitMarkerSize(gSet.hitMarkerSize.load());
                    gHitMarkers.push_back(entry);
                    while (gHitMarkers.size() > kHitMarkerMax) gHitMarkers.pop_front();
                }
                if (gSet.damageNumbers.load()) {
                    float sx = 0.f, sy = 0.f;
                    const wraith::Vec3 point = p.hasHead ? p.head : p.body;
                    if (cam.valid && cam.width > 0 && cam.height > 0
                        && wraith::worldToScreen(cam, point, sx, sy)) {
                        DamageNumberEntry entry;
                        entry.x = sx;
                        entry.y = sy - 14.f;
                        entry.damage = drop;
                        entry.at = now;
                        entry.lifeMs = wraith::clampDamageTime(gSet.damageTime.load());
                        entry.size = wraith::clampDamageSize(gSet.damageSize.load());
                        entry.color = wraith::clampDamageColor(gSet.damageColor.load());
                        gDamageNumbers.push_back(entry);
                        while (gDamageNumbers.size() > kDamageNumberMax) gDamageNumbers.pop_front();
                    }
                }
                if (it->second > 0.f && p.health <= 0.f) {
                    gSessionDowns = gSessionDowns.load() + 1;
                    if (gSet.downAlert.load()) pushEventLog(wraith::downAlertText(p.distance));
                }
            }
        }
        next[p.root] = p.health;
    }
    gHealthBefore.swap(next);

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    ImFont* font = theme::fontSmall;
    const ImVec2 centre(display.x * 0.5f, display.y * 0.5f);
    // 1.68.0: the hit colour and the solid share of the fade join the
    // outline switch. 50 keeps the 1.67 look.
    const int solidPct = wraith::clampFeedbackFade(gSet.feedbackFade.load());
    const bool outline = gSet.feedbackOutline.load();
    const wraith::FeedbackColor hitRgb = wraith::hitColor(gSet.hitColor.load());
    for (const HitMarkerEntry& entry : gHitMarkers) {
        const double ageMs = (now - entry.at) * 1000.0;
        const int alpha = wraith::feedbackAlpha(ageMs, entry.lifeMs, solidPct);
        if (alpha <= 0) continue;
        const float size = static_cast<float>(entry.size);
        wraith::HitLine lines[4]{};
        const int count = wraith::hitMarkerLines(entry.style, centre.x, centre.y, size, lines, 4);
        const ImU32 edge = IM_COL32(0, 0, 0, alpha * 190 / 255);
        const ImU32 mark = IM_COL32(hitRgb.r, hitRgb.g, hitRgb.b, alpha);
        if (outline) {
            for (int i = 0; i < count; ++i) {
                draw->AddLine(ImVec2(lines[i].x1, lines[i].y1), ImVec2(lines[i].x2, lines[i].y2),
                    edge, 4.2f);
            }
        }
        for (int i = 0; i < count; ++i) {
            draw->AddLine(ImVec2(lines[i].x1, lines[i].y1), ImVec2(lines[i].x2, lines[i].y2),
                mark, 2.f);
        }
        if (entry.style == wraith::hitMarkerRing) {
            if (outline) draw->AddCircle(centre, size * 0.5f, edge, 20, 3.6f);
            draw->AddCircle(centre, size * 0.5f, mark, 20, 1.8f);
        }
    }
    gHitMarkers.erase(std::remove_if(gHitMarkers.begin(), gHitMarkers.end(),
        [now](const HitMarkerEntry& e) {
            return (now - e.at) * 1000.0 >= static_cast<double>(e.lifeMs);
        }), gHitMarkers.end());

    const float risePx = static_cast<float>(wraith::clampDamageRise(gSet.damageRise.load()));
    for (const DamageNumberEntry& entry : gDamageNumbers) {
        const double ageMs = (now - entry.at) * 1000.0;
        const int alpha = wraith::feedbackAlpha(ageMs, entry.lifeMs, solidPct);
        if (alpha <= 0) continue;
        const std::string text = wraith::damageNumberText(entry.damage);
        if (text.empty()) continue;
        const float rise = wraith::damageNumberRise(ageMs, entry.lifeMs, risePx);
        const float px = static_cast<float>(entry.size);
        const ImVec2 size = font ? font->CalcTextSizeA(px, 100000.f, 0.f, text.c_str())
                                 : ImGui::CalcTextSize(text.c_str());
        const float x = entry.x - size.x * 0.5f;
        const float y = entry.y - rise;
        const wraith::FeedbackColor col = wraith::damageColor(entry.color);
        const ImU32 edge = IM_COL32(0, 0, 0, alpha * 190 / 255);
        const ImU32 fill = IM_COL32(col.r, col.g, col.b, alpha);
        if (outline) {
            for (int ox = -1; ox <= 1; ++ox) {
                for (int oy = -1; oy <= 1; ++oy) {
                    if (ox == 0 && oy == 0) continue;
                    const ImVec2 pos(x + static_cast<float>(ox), y + static_cast<float>(oy));
                    if (font) draw->AddText(font, px, pos, edge, text.c_str());
                    else draw->AddText(pos, edge, text.c_str());
                }
            }
        }
        if (font) draw->AddText(font, px, ImVec2(x, y), fill, text.c_str());
        else draw->AddText(ImVec2(x, y), fill, text.c_str());
    }
    gDamageNumbers.erase(std::remove_if(gDamageNumbers.begin(), gDamageNumbers.end(),
        [now](const DamageNumberEntry& e) {
            return (now - e.at) * 1000.0 >= static_cast<double>(e.lifeMs);
        }), gDamageNumbers.end());

    if (!gSet.sessionStats.load()) return;
    double start = gSessionStart.load();
    if (!(start > 0.0)) {
        gSessionStart = now;
        start = now;
    }
    const std::string line1 = wraith::sessionDamageLine(gSessionHits.load(), gSessionDamage.load());
    const std::string line2 = wraith::sessionCountLine(gSessionDowns.load(), gSessionLocks.load(),
        gSessionShots.load());
    const bool clockOn = gSet.sessionClock.load();
    const std::string line3 = clockOn ? wraith::sessionClockLine(now - start) : std::string();
    const int scalePct = wraith::clampSessionScale(gSet.sessionScale.load());
    const float scale = wraith::sessionScaleFactor(scalePct);
    const int opacity = wraith::clampSessionOpacity(gSet.sessionOpacity.load());
    const float px = 13.f * scale;
    const float lineH = 16.f * scale;
    const float padX = 12.f * scale;
    const float padY = 8.f * scale;
    const std::string* lines[3] = { &line1, &line2, &line3 };
    const int lineCount = wraith::sessionLineCount(clockOn);
    float maxW = 0.f;
    for (int i = 0; i < lineCount; ++i) {
        const ImVec2 size = font ? font->CalcTextSizeA(px, 100000.f, 0.f, lines[i]->c_str())
                                 : ImGui::CalcTextSize(lines[i]->c_str());
        if (size.x > maxW) maxW = size.x;
    }
    const float w = maxW + padX * 2.f;
    const float h = wraith::sessionPanelHeight(clockOn, scalePct);
    const std::vector<std::string> listLines = gSet.activeList.load()
        ? activeListLinesNow() : std::vector<std::string>{};
    const wraith::LogPoint at = wraith::sessionOrigin(
        wraith::clampSessionCorner(gSet.sessionCorner.load()), display.x, display.y, w, h, 16.f,
        gSet.eventLog.load(), gSet.eventLogCorner.load(), liveEventLogHeight(),
        gSet.activeList.load(), gSet.activeCorner.load(), activeListHeight(listLines));
    const auto fade = [opacity](int alpha) { return alpha * opacity / 100; };
    draw->AddRectFilled(ImVec2(at.x, at.y), ImVec2(at.x + w, at.y + h),
        IM_COL32(11, 14, 20, fade(200)), 8.f);
    draw->AddRect(ImVec2(at.x, at.y), ImVec2(at.x + w, at.y + h),
        IM_COL32(148, 163, 184, fade(70)), 8.f, 0, 1.f);
    for (int i = 0; i < lineCount; ++i) {
        const ImVec2 pos(at.x + padX, at.y + padY + lineH * static_cast<float>(i));
        const bool clockLine = clockOn && i == 2;
        const ImU32 rowColor = clockLine ? IM_COL32(140, 152, 172, fade(235))
                                         : IM_COL32(170, 184, 204, fade(235));
        if (font) draw->AddText(font, px, pos, rowColor, lines[i]->c_str());
        else draw->AddText(pos, rowColor, lines[i]->c_str());
    }
}

// 1.68.0: low hp alert. When the local player health is known, positive and
// at or below the mark, four thin bars sit on the screen edges and a small
// pill near the top centre names the health. The event log gets one line per
// low health episode.
void drawAlerts()
{
    if (gMenuOpen.load() || gPanic.load()) {
        gLowHpLatch = false;
        return;
    }
    const int threshold = wraith::clampSelfHpAlert(gSet.selfHpAlert.load());
    if (threshold <= 0) {
        gLowHpLatch = false;
        return;
    }
    if (!snapshotReady()) {
        gLowHpLatch = false;
        return;
    }
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    const State st = copyState();
    bool known = false;
    float health = 0.f;
    if (st.me != 0) {
        for (const wraith::Player& p : st.players) {
            if (p.root != st.me) continue;
            if (std::isfinite(p.health)) {
                known = true;
                health = p.health;
            }
            break;
        }
    }
    const bool active = wraith::selfHpAlertActive(health, threshold, known);
    if (!active) {
        gLowHpLatch = false;
        return;
    }
    if (!gLowHpLatch) {
        gLowHpLatch = true;
        pushEventLog(wraith::lowHpAlertText(health));
    }
    const wraith::FeedbackColor rgb = wraith::alertColor(gSet.alertColor.load());
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    if (gSet.alertFrame.load()) {
        const float bar = 5.f;
        const ImU32 fill = IM_COL32(rgb.r, rgb.g, rgb.b, 170);
        draw->AddRectFilled(ImVec2(0.f, 0.f), ImVec2(display.x, bar), fill);
        draw->AddRectFilled(ImVec2(0.f, display.y - bar), ImVec2(display.x, display.y), fill);
        draw->AddRectFilled(ImVec2(0.f, bar), ImVec2(bar, display.y - bar), fill);
        draw->AddRectFilled(ImVec2(display.x - bar, bar), ImVec2(display.x, display.y - bar), fill);
    }
    if (!gSet.alertPill.load()) return;
    const std::string text = wraith::lowHpAlertText(health);
    if (text.empty()) return;
    ImFont* font = theme::fontSmall;
    const float px = 14.f;
    const ImVec2 size = font ? font->CalcTextSizeA(px, 100000.f, 0.f, text.c_str())
                             : ImGui::CalcTextSize(text.c_str());
    const float padX = 12.f;
    const float w = size.x + padX * 2.f + 10.f;
    const float h = 26.f;
    float y = 14.f;
    const bool watermarkTop = gSet.watermark.load() && gSet.watermarkSpot.load() == 0;
    if (watermarkTop) y = 44.f;
    if (gSet.compass.load()) {
        const float compassY = watermarkTop ? 44.f : 14.f;
        y = compassY + 26.f + 8.f;
    }
    const float x = (display.x - w) * 0.5f;
    draw->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(11, 14, 20, 215), 8.f);
    draw->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(rgb.r, rgb.g, rgb.b, 170), 8.f, 0,
        1.f);
    draw->AddRectFilled(ImVec2(x + 1.f, y + 6.f), ImVec2(x + 4.f, y + h - 6.f),
        IM_COL32(rgb.r, rgb.g, rgb.b, 230), 1.5f);
    const ImVec2 at(x + padX + 4.f, y + (h - px) * 0.5f - 1.f);
    if (font) draw->AddText(font, px, at, IM_COL32(rgb.r, rgb.g, rgb.b, 245), text.c_str());
    else draw->AddText(at, IM_COL32(rgb.r, rgb.g, rgb.b, 245), text.c_str());
}

// The live adapter for menu::Host. The menu itself never sees these types.
namespace {

// 1.51.0: clipboard text for the share buttons. No window is opened and no
// message box is shown; a busy clipboard is retried a few times and then the
// button reports a short status line.
bool clipboardWrite(const std::string& text)
{
    for (int attempt = 0; attempt < 5; ++attempt) {
        if (!OpenClipboard(nullptr)) {
            Sleep(5);
            continue;
        }
        EmptyClipboard();
        const std::wstring wide = app::widen(text);
        const size_t bytes = (wide.size() + 1) * sizeof(wchar_t);
        HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        bool ok = false;
        if (mem) {
            void* dst = GlobalLock(mem);
            if (dst) {
                std::memcpy(dst, wide.c_str(), bytes);
                GlobalUnlock(mem);
                if (SetClipboardData(CF_UNICODETEXT, mem)) ok = true;
                else GlobalFree(mem);
            } else {
                GlobalFree(mem);
            }
        }
        CloseClipboard();
        return ok;
    }
    return false;
}

std::string clipboardRead()
{
    for (int attempt = 0; attempt < 5; ++attempt) {
        if (!OpenClipboard(nullptr)) {
            Sleep(5);
            continue;
        }
        std::string out;
        if (IsClipboardFormatAvailable(CF_UNICODETEXT)) {
            HANDLE data = GetClipboardData(CF_UNICODETEXT);
            if (data) {
                const wchar_t* text = static_cast<const wchar_t*>(GlobalLock(data));
                if (text) {
                    out = app::toNarrow(text);
                    GlobalUnlock(data);
                }
            }
        }
        CloseClipboard();
        return out;
    }
    return {};
}

struct WinHost : menu::Host {
    wraith::Process& process;
    wraith::Game& game;
    std::string configPath;
    bool& quitRequested;

    WinHost(wraith::Process& processRef, wraith::Game& gameRef, const std::string& path,
        bool& quitRef)
        : process(processRef), game(gameRef), configPath(path), quitRequested(quitRef) {}

    bool live() const override { return process.pid() != 0; }
    unsigned long pid() const override { return static_cast<unsigned long>(process.pid()); }
    std::string moduleName() const override { return app::toNarrow(process.moduleName()); }
    uintptr_t base() const override { return process.base(); }
    uintptr_t staticBlock() const override { return game.staticBlock(); }
    uintptr_t localPlayer() const override { return game.localPlayer(); }
    uintptr_t aimTarget() const override { return gAimTarget.load(); }
    std::size_t playerCount() const override
    {
        std::lock_guard<std::mutex> lock(gSnapshot.mtx);
        return gSnapshot.state.players.size();
    }
    bool cameraMatrix() const override { return gCameraMatrix.load(); }
    std::size_t patchCount() const override { return gPatches.size(); }
    std::size_t appliedPatches() const override
    {
        std::size_t count = 0;
        for (const auto& patch : gPatches) if (patch.state == 1) ++count;
        return count;
    }
    menu::PatchRow patch(std::size_t index) const override
    {
        menu::PatchRow row;
        if (index >= gPatches.size()) return row;
        const Patch& patch = gPatches[index];
        row.name = patch.name;
        row.status = patch.status;
        row.state = patch.state;
        row.enabled = patch.enabled;
        row.canToggle = patch.rva != 0;
        return row;
    }
    std::string rescan() override
    {
        const std::vector<uint8_t> image = process.readImage();
        size_t resolved = 0;
        for (auto& patch : gPatches) {
            app::resolvePatch(process, image, patch);
            if (patch.rva) ++resolved;
        }
        return std::to_string(resolved) + " of " + std::to_string(gPatches.size())
            + " signatures resolved";
    }
    std::string restoreAll() override
    {
        for (auto& patch : gPatches) {
            if (!patch.enabled) continue;
            if (app::applyPatch(process, patch, false)) patch.enabled = false;
        }
        return "all patches restored";
    }
    std::string togglePatch(std::size_t index, bool enabled) override
    {
        if (index >= gPatches.size()) return {};
        Patch& patch = gPatches[index];
        if (app::applyPatch(process, patch, enabled)) {
            patch.enabled = enabled;
            return patch.name + (enabled ? " applied" : " restored");
        }
        return patch.name + " refused";
    }
    std::string save() override
    {
        return app::saveSettings(configPath) ? "settings saved" : "save failed";
    }
    void quit() override { quitRequested = true; }
    int captureSlot() const override { return capture().slot; }
    void startKeyCapture(int slot) override { capture().slot = slot; }
    int preset() const override { return app::detectPreset(); }
    void applyPreset(int preset) override { app::applyPreset(preset); }
    std::string resetSettings() override
    {
        app::resetSettings();
        return app::saveSettings(configPath) ? "settings reset to defaults" : "reset done, save failed";
    }
    // 1.67.0: reset the session stats counters.
    std::string resetSession() override
    {
        app::resetSessionStats();
        return "session stats reset";
    }
    bool angleWriteReady() const override { return game.offsets().hasWriteChains(); }
    float animationTime() const override { return theme::animationTime(); }
    std::string exportConfig() override
    {
        std::string status;
        app::exportSettingsToFile(app::exeDir() + "settings.export.json", status);
        return status;
    }
    std::string importConfig() override
    {
        std::string status;
        if (!app::importSettingsFromFile(app::exeDir() + "settings.export.json", status)) return status;
        theme::usePalette(app::gSet.dark.load(), app::gSet.accent.load(), theme::animationTime());
        const bool saved = app::saveSettings(configPath);
        return saved ? status + " · saved" : status + " · save failed";
    }
    // 1.51.0: share the config as text through the clipboard.
    std::string copyConfig() override
    {
        std::string text;
        std::string status;
        if (!app::exportSettingsText(text, status)) return status;
        if (!clipboardWrite(text)) return "copy failed: clipboard busy";
        return status;
    }
    std::string pasteConfig() override
    {
        std::string status;
        if (!app::importSettingsText(clipboardRead(), status)) return status;
        theme::usePalette(app::gSet.dark.load(), app::gSet.accent.load(), theme::animationTime());
        const bool saved = app::saveSettings(configPath);
        return saved ? status + " · saved" : status + " · save failed";
    }
    std::string copyText(const std::string& text) override
    {
        if (!clipboardWrite(text)) return "copy failed: clipboard busy";
        return "copied to clipboard";
    }
    // 1.52.0: read settings.json again, so a hand edit or a copied config
    // lands without a restart. The palette follows the loaded theme.
    std::string reloadConfig() override
    {
        std::string status;
        if (!app::reloadSettingsFromFile(configPath, status)) return status;
        theme::usePalette(app::gSet.dark.load(), app::gSet.accent.load(), theme::animationTime());
        return status;
    }

    wraith::update::Info updateInfo() const override { return wraith::update::snapshot(); }
    // 1.69.0: the repo agent line reads agent-memory.json once and re-reads it
    // only when the file changes, so the info page pays one stat per frame.
    std::string agentLine() const override
    {
        static std::string cachedPath;
        static std::string cachedLine;
        static std::filesystem::file_time_type cachedTime{};
        static bool cached = false;
        const std::string path = wraith::agent::defaultMemoryPath(app::exeDir());
        std::error_code ec;
        const std::filesystem::file_time_type time = std::filesystem::last_write_time(path, ec);
        if (!cached || cachedPath != path || ec || (!ec && time != cachedTime)) {
            cachedPath = path;
            cachedLine = wraith::agent::statusLine(path);
            cachedTime = ec ? std::filesystem::file_time_type{} : time;
            cached = true;
        }
        return cachedLine;
    }
    std::string saveClip() override { return app::saveHighlightClip(); }
    // 1.39.0: named profiles stored in settings.json.
    std::vector<std::string> profiles() const override { return app::profileNames(configPath); }
    std::string saveProfile(const std::string& name) override
    {
        const std::string clean = app::cleanProfileName(name);
        if (clean.empty()) return "type a profile name first";
        return app::saveProfile(configPath, clean) ? "saved profile " + clean : "save failed";
    }
    std::string loadProfile(const std::string& name) override
    {
        if (!app::loadProfile(configPath, name)) return "load failed";
        app::pushEventLog("profile " + name);
        return "loaded profile " + name;
    }
    std::string deleteProfile(const std::string& name) override
    {
        return app::deleteProfile(configPath, name) ? "deleted profile " + name : "delete failed";
    }
    // 1.55.0: rename or copy a saved profile.
    std::string renameProfile(const std::string& oldName, const std::string& newName) override
    {
        const std::string from = app::cleanProfileName(oldName);
        const std::string to = app::cleanProfileName(newName);
        if (from.empty() || to.empty()) return "type a profile name first";
        if (from == to) return "type a new name";
        const std::vector<std::string> names = app::profileNames(configPath);
        if (std::find(names.begin(), names.end(), to) != names.end()) return "name already used";
        if (!app::renameProfile(configPath, from, to)) return "rename failed";
        return "renamed " + from + " to " + to;
    }
    std::string duplicateProfile(const std::string& oldName, const std::string& newName) override
    {
        const std::string from = app::cleanProfileName(oldName);
        const std::string to = app::cleanProfileName(newName);
        if (from.empty() || to.empty()) return "type a profile name first";
        if (from == to) return "type a new name";
        const std::vector<std::string> names = app::profileNames(configPath);
        if (std::find(names.begin(), names.end(), to) != names.end()) return "name already used";
        if (!app::duplicateProfile(configPath, from, to)) return "duplicate failed";
        return "copied " + from + " to " + to;
    }
    // 1.49.0: the default profile, loaded at start.
    std::string defaultProfile() const override { return app::defaultProfileName(configPath); }
    std::string setDefaultProfile(const std::string& name) override
    {
        const int result = app::toggleDefaultProfile(configPath, name);
        if (result < 0) return "default profile failed";
        return result == 1 ? "default profile: " + name : "default profile cleared";
    }
    // 1.45.0: pinned rows on the search page.
    std::vector<std::string> favorites() const override { return app::favoriteNames(configPath); }
    std::string toggleFavorite(const std::string& name) override
    {
        const int state = app::toggleFavorite(configPath, name);
        if (state < 0) return "pin failed";
        return state > 0 ? "pinned " + name : "unpinned " + name;
    }
    bool refreshUpdate() override
    {
        if (wraith::update::snapshot().checking) return false;
        wraith::update::refresh(WRAITH_VERSION);
        return true;
    }
    void openReleasePage() override { wraith::update::openReleasePage(updateInfo().releaseUrl); }
    std::string downloadUpdate() override { return wraith::update::download(); }
    std::string installUpdate() override { return wraith::update::installNow(app::exeDir()); }
};

} // namespace

// Sampled once per second from the overlay loop. Players appearing or leaving
// the shared snapshot become timestamped events; the toast keeps the last
// save result for four seconds.
void highlightTick()
{
    const double now = clipClock();
    if (gClipSampled && now - gClipLastSample < 1.0) return;
    gClipSampled = true;
    gClipLastSample = now;

    const State st = copyState();
    wraith::highlight::Sample sample;
    sample.t = now;
    sample.players = static_cast<int>(st.players.size());
    sample.roots = static_cast<int>(st.roots);
    sample.camera = st.camera.valid;
    for (const auto& player : st.players) {
        if (player.team == 1) ++sample.blue;
        else if (player.team == 2) ++sample.red;
    }

    if (!gClipRing.samples.empty()) {
        const wraith::highlight::Sample prev = gClipRing.samples.back();
        if (sample.players > prev.players)
            gClipRing.pushEvent(now, "player appeared (" + std::to_string(prev.players)
                + " -> " + std::to_string(sample.players) + ")");
        if (sample.players < prev.players)
            gClipRing.pushEvent(now, "player gone (" + std::to_string(prev.players)
                + " -> " + std::to_string(sample.players) + ")");
        if (prev.camera && !sample.camera) gClipRing.pushEvent(now, "camera lost");
    } else if (sample.players > 0) {
        gClipRing.pushEvent(now, "match in view");
    }
    gClipRing.pushSample(sample);
}

// Writes clips/highlight-<local timestamp>.json beside the exe and returns the
// short status line the menu and the toast show. Never throws: a failed write
// comes back as text.
std::string saveHighlightClip()
{
    if (gClipRing.samples.empty()) return "no clip data yet - the overlay samples once per second";
    const std::string dir = exeDir() + "clips";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const std::string name = wraith::highlight::fileName(clipStamp());
    const std::string path = dir + "\\" + name;
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        const std::string failed = "clip not saved: cannot write " + name;
        gClipToast = failed;
        gClipToastAt = clipClock();
        return failed;
    }
    out << wraith::highlight::json(gClipRing, WRAITH_VERSION, clipSavedAt());
    out.close();
    if (!out) {
        const std::string failed = "clip not saved: write failed for " + name;
        gClipToast = failed;
        gClipToastAt = clipClock();
        return failed;
    }
    const std::string saved = "clip saved: clips/" + name + " (" + wraith::highlight::summaryLine(gClipRing) + ")";
    gClipToast = saved;
    gClipToastAt = clipClock();
    return saved;
}

// 1.39.0: the overlay window never takes focus, so typed letters are polled
// from the keyboard state. Only the profile name field uses them.
void pollTypedText(draw::Input& input)
{
    static bool previous[256]{};
    for (int vk = 0; vk < 256; ++vk) {
        const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        const bool pressed = down && !previous[vk];
        previous[vk] = down;
        if (!pressed) continue;
        if (vk >= 'A' && vk <= 'Z') input.typed.push_back(static_cast<char>('a' + (vk - 'A')));
        else if (vk >= '0' && vk <= '9') input.typed.push_back(static_cast<char>('0' + (vk - '0')));
        else if (vk == VK_SPACE) input.typed.push_back(' ');
        else if (vk == VK_OEM_MINUS) input.typed.push_back('-');
        else if (vk == VK_BACK) input.backspace = true;
        else if (vk == VK_RETURN) input.enter = true;
        else if (vk == VK_UP) input.arrowUp = true;
        else if (vk == VK_DOWN) input.arrowDown = true;
    }
}

void drawMenu(wraith::Process& process, wraith::Game& game, const std::string& configPath,
    bool& menuOpen, bool& quit)
{
    if (!menuOpen) return;
    pollKeyCapture();
    WinHost host(process, game, configPath, quit);

    // The menu is a plain list; this adapter only turns ImGui's mouse into its
    // input and replays the list on the foreground draw list.
    static menu::State state;
    state.page = gMenuPage;
    state.open = menuOpen;
    state.fps = ImGui::GetIO().Framerate;
    // 1.43.0: the shot mode can type a search query once.
    if (!gMenuQuery.empty()) {
        state.searchQuery = gMenuQuery;
        state.searchEdit = true;
        gMenuQuery.clear();
    }

    const ImGuiIO& io = ImGui::GetIO();
    const menu::Fit fit = menu::fitFor(io.DisplaySize.x, io.DisplaySize.y, 10.f,
        static_cast<float>(app::gSet.menuScale.load()));
    const ImVec2 origin(fit.x, fit.y);
    draw::Input input;
    input.mouseX = (io.MousePos.x - fit.x) / fit.scale;
    input.mouseY = (io.MousePos.y - fit.y) / fit.scale;
    input.clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    input.down = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    pollTypedText(input);

    draw::List list;
    menu::build(host, state, input, list);
    menu::transform(list, fit.scale);
    // 1.58.0: menu dim. A dark scrim sits behind the open menu so the panel
    // reads over a bright game; the menu list draws on top of it.
    if (app::gSet.menuDim.load()) {
        ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0.f, 0.f), io.DisplaySize,
            IM_COL32(4, 6, 10, 120));
    }
    menu::replay(list, origin, ImGui::GetForegroundDrawList());

    gMenuPage = state.page;
    menuOpen = state.open;
}

} // namespace app
