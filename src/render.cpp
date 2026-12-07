#include "app.hpp"
#include "theme.hpp"
#include "widgets.hpp"

#include <imgui.h>
#include <windows.h>

#include <cmath>
#include <cstdio>

namespace app {

int gMenuPage = 0;

namespace {

constexpr int kVkCount = 256;

// Aim method labels, shared by the menu combo.
const char* kMethods[] = { "mouse", "angle write" };

struct KeyCapture {
    int slot = -1; // 0 menu, 1 aim, 2 trigger
    bool previous[kVkCount]{};
};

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

ImU32 teamColor(int team)
{
    if (team == 1) return IM_COL32(255, 90, 90, 235);
    if (team == 2) return IM_COL32(90, 170, 255, 235);
    return IM_COL32(235, 235, 235, 235);
}

// Green at full health, amber near half, red when nearly dead.
ImU32 healthColor(float hp)
{
    const float t = hp <= 0.f ? 0.f : (hp >= 100.f ? 1.f : hp / 100.f);
    const int r = static_cast<int>(235.f * (1.f - t));
    const int g = static_cast<int>(200.f * t);
    return IM_COL32(r, g, 45, 240);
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
            if (vk != VK_ESCAPE) {
                if (state.slot == 0) gSet.menuKey = vk;
                else if (state.slot == 1) gSet.aimKey = vk;
                else if (state.slot == 2) gSet.triggerKey = vk;
            }
            state.slot = -1;
        }
        state.previous[vk] = down;
    }
}

} // namespace

// One line that answers "is this thing even reading the game?". Without it a
// silent ESP is indistinguishable from an overlay that never started.
void drawHud(size_t players, size_t roots, bool cameraValid, size_t patchesApplied)
{
    if (!gSet.hud.load()) return;

    const bool inMatch = roots > 0 || players > 0;
    char text[224]{};
    std::snprintf(text, sizeof(text),
        "wraith  players %zu/%zu  camera %s  patches %zu/4  %.0f fps",
        players, roots,
        cameraValid ? (gCameraMatrix.load() ? "matrix" : "transform") : "none",
        patchesApplied, ImGui::GetIO().Framerate);

    const ImU32 color = !inMatch ? IM_COL32(255, 190, 80, 235)
                                 : (cameraValid ? IM_COL32(120, 230, 150, 235)
                                                : IM_COL32(255, 120, 110, 235));
    const char* hint = "";
    if (!inMatch) hint = "waiting for a match";
    else if (players == 0) hint = "list read, transforms rejected - run --dump-classes";
    else if (!cameraValid) hint = "camera unresolved - run --calibrate --write";

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    // Drawn with an explicit font so the HUD does not depend on PushFont.
    ImFont* font = theme::fontSmall;
    const float textSize = 15.f;
    const ImVec2 size = font ? font->CalcTextSizeA(textSize, 100000.f, 0.f, text)
                             : ImGui::CalcTextSize(text);
    const ImVec2 at(20.f, 16.f);
    const float height = size.y + 14.f;
    const ImVec2 pillMin(at.x, at.y);
    const ImVec2 pillMax(at.x + size.x + 32.f, at.y + height);

    draw->AddRectFilled(pillMin, pillMax, IM_COL32(0, 0, 0, 150), theme::radiusPill);
    draw->AddRect(pillMin, pillMax, ImGui::GetColorU32(theme::border), theme::radiusPill, 0, 1.f);
    draw->AddCircleFilled(ImVec2(pillMin.x + 13.f, (pillMin.y + pillMax.y) * 0.5f), 3.2f, color, 12);
    if (font) draw->AddText(font, textSize, ImVec2(pillMin.x + 23.f, pillMin.y + 7.f), color, text);
    else draw->AddText(ImVec2(pillMin.x + 23.f, pillMin.y + 7.f), color, text);

    if (*hint) {
        const ImVec2 hintAt(pillMin.x + 2.f, pillMax.y + 5.f);
        if (font) draw->AddText(font, textSize, hintAt, ImGui::GetColorU32(theme::textDim), hint);
        else draw->AddText(hintAt, ImGui::GetColorU32(theme::textDim), hint);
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
    const uintptr_t target = gAimTarget.load();
    const bool skipMates = gSet.teamCheck.load();
    const int myTeam = skipMates ? wraith::teamOf(st.players, st.me) : 0;

    if (gSet.aimbot.load() && gSet.fovCircle.load()) {
        draw->AddCircle(ImVec2(cx, cy), gSet.aimFov.load(), IM_COL32(255, 200, 60, 55), 64, 1.4f);
        draw->AddCircleFilled(ImVec2(cx, cy), 2.f, IM_COL32(255, 200, 60, 180));
    }

    for (const auto& p : st.players) {
        if (p.root == st.me) continue;
        if (skipMates && p.team != 0 && p.team == myTeam) continue;
        if (gSet.maxDistance.load() > 0.f && p.distance > gSet.maxDistance.load()) continue;

        const wraith::Vec3 top = p.hasHead ? p.head : p.body;
        float hx = 0.f, hy = 0.f, bx = 0.f, by = 0.f;
        if (!wraith::worldToScreen(cam, top, hx, hy)) continue;
        if (!wraith::worldToScreen(cam, p.body, bx, by)) continue;

        float height = std::fabs(by - hy) * 2.2f;
        if (height < 12.f) height = 12.f;
        float width = height * 0.42f;
        if (width < 6.f) width = 6.f;

        const bool locked = target != 0 && p.root == target;
        const ImU32 color = locked ? IM_COL32(255, 205, 70, 255) : teamColor(p.team);

        if (gSet.box.load()) {
            draw->AddRect(ImVec2(hx - width * 0.5f, hy), ImVec2(hx + width * 0.5f, hy + height),
                color, 0.f, 0, locked ? 2.4f : 1.6f);
            // Corner ticks keep the box readable against bright scenery.
            const float tick = width * 0.28f;
            const ImU32 edge = IM_COL32(0, 0, 0, 120);
            draw->AddLine(ImVec2(hx - width * 0.5f, hy), ImVec2(hx - width * 0.5f + tick, hy), edge, 1.f);
            draw->AddLine(ImVec2(hx + width * 0.5f - tick, hy + height),
                ImVec2(hx + width * 0.5f, hy + height), edge, 1.f);
        }

        if (gSet.healthBar.load() && p.health >= 0.f) {
            const float hp = p.health > 100.f ? 100.f : p.health;
            const float barX = hx - width * 0.5f - 7.f;
            draw->AddRectFilled(ImVec2(barX, hy), ImVec2(barX + 3.f, hy + height),
                IM_COL32(0, 0, 0, 170));
            draw->AddRectFilled(ImVec2(barX, hy + height * (1.f - hp / 100.f)),
                ImVec2(barX + 3.f, hy + height), healthColor(hp));
        }

        if (gSet.snaplines.load()) {
            draw->AddLine(ImVec2(cx, display.y), ImVec2(hx, hy + height), color, 1.2f);
        }

        if (gSet.distance.load()) {
            char text[64]{};
            std::snprintf(text, sizeof(text), "%.0f m", p.distance);
            draw->AddText(ImVec2(hx - width * 0.5f, hy + height + 3.f), color, text);
        }

        if (locked && p.hasHead) {
            draw->AddCircle(ImVec2(hx, hy), 4.f, IM_COL32(255, 205, 70, 220), 12, 1.6f);
        }
    }
}

void drawRadar()
{
    if (!gSet.radar.load() || !snapshotReady()) return;

    const State st = copyState();

    wraith::Vec3 origin{};
    bool haveOrigin = false;
    for (const auto& p : st.players) {
        if (p.root == st.me && p.hasBody) { origin = p.body; haveOrigin = true; break; }
    }
    if (!haveOrigin && st.camera.valid) { origin = st.camera.origin; haveOrigin = true; }
    if (!haveOrigin) return;

    const float rad = st.camera.yaw * 3.14159265f / 180.f;
    const wraith::Vec3 forward{ std::sin(rad), 0.f, std::cos(rad) };
    const wraith::Vec3 right{ std::cos(rad), 0.f, -std::sin(rad) };

    const float size = gSet.radarSize.load();
    const float range = gSet.radarRange.load() <= 0.f ? 100.f : gSet.radarRange.load();
    const float radius = size * 0.5f;
    const float scale = radius / range;

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const ImVec2 center(24.f + radius, display.y - 24.f - radius);

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    draw->AddCircleFilled(center, radius, IM_COL32(8, 10, 12, 150), 64);
    draw->AddCircle(center, radius, IM_COL32(235, 235, 235, 70), 64, 1.5f);
    draw->AddCircle(center, radius * 0.5f, IM_COL32(235, 235, 235, 35), 64, 1.f);

    if (gSet.radarCone.load() && st.camera.valid && st.camera.fovY > 1.f) {
        const float aspect = display.y > 1.f ? display.x / display.y : 1.6f;
        const float halfY = st.camera.fovY * 0.5f * 3.14159265f / 180.f;
        float halfAngle = std::atan(std::tan(halfY) * aspect);
        if (halfAngle > 1.5f) halfAngle = 1.5f;
        if (halfAngle < 0.1f) halfAngle = 0.1f;

        const ImVec2 left(center.x - std::sin(halfAngle) * radius,
            center.y - std::cos(halfAngle) * radius);
        const ImVec2 rightEdge(center.x + std::sin(halfAngle) * radius,
            center.y - std::cos(halfAngle) * radius);
        draw->AddTriangleFilled(center, left, rightEdge, IM_COL32(120, 190, 255, 26));
        draw->AddLine(center, left, IM_COL32(120, 190, 255, 90), 1.f);
        draw->AddLine(center, rightEdge, IM_COL32(120, 190, 255, 90), 1.f);
    }

    const bool skipMates = gSet.teamCheck.load();
    const int myTeam = skipMates ? wraith::teamOf(st.players, st.me) : 0;
    for (const auto& p : st.players) {
        if (p.root == st.me) continue;
        if (skipMates && p.team != 0 && p.team == myTeam) continue;
        const wraith::Vec3 delta = p.body - origin;
        const float lx = wraith::dot(delta, right);
        const float lz = wraith::dot(delta, forward);
        if (std::fabs(lx) > range || std::fabs(lz) > range) continue;

        const bool locked = gAimTarget.load() != 0 && p.root == gAimTarget.load();
        draw->AddCircleFilled(ImVec2(center.x + lx * scale, center.y - lz * scale),
            locked ? 5.f : 3.5f, locked ? IM_COL32(255, 205, 70, 255) : teamColor(p.team));
    }

    // Own facing marker, always straight up because the radar is rotated by yaw.
    draw->AddTriangleFilled(ImVec2(center.x, center.y - 7.f),
        ImVec2(center.x - 5.f, center.y + 5.f),
        ImVec2(center.x + 5.f, center.y + 5.f), IM_COL32(255, 255, 255, 220));
}

void drawMenu(wraith::Process& process, wraith::Game& game, const std::string& configPath,
    bool& menuOpen, bool& quit)
{
    if (!menuOpen) return;
    pollKeyCapture();

    static std::string status;
    static widgets::StatusToast toastState;
    int& page = gMenuPage;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowSize(ImVec2(572.f, 616.f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
        ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));

    // The menu fades in instead of appearing, but only on the first frames after
    // INSERT: anim() settles at 1 and costs nothing afterwards.
    const float revealed = widgets::anim(ImGui::GetID("##menu_reveal"), 1.f, 14.f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, revealed);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
    ImGui::Begin("##wraith", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar
            | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse);
    ImGui::PopStyleVar();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const bool live = process.pid() != 0;

    // ---- header ------------------------------------------------------------
    const float headerH = theme::headerHeight;
    dl->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + headerH), widgets::col(theme::headerBg));
    dl->AddRectFilled(ImVec2(origin.x, origin.y + headerH - 1.f),
        ImVec2(origin.x + size.x, origin.y + headerH), widgets::col(theme::border));

    const ImVec2 logoMin(origin.x + 18.f, origin.y + 14.f);
    const ImVec2 logoMax(logoMin.x + 26.f, logoMin.y + 26.f);
    dl->AddRectFilledMultiColor(logoMin, logoMax, widgets::col(theme::accentDeep),
        widgets::col(theme::accent), widgets::col(theme::accent), widgets::col(theme::accentDeep), 9.f);
    dl->AddRect(logoMin, logoMax, widgets::col(theme::accentLine), 9.f, 0, 1.f);
    widgets::icon(widgets::Icon::Bolt,
        ImVec2((logoMin.x + logoMax.x) * 0.5f, (logoMin.y + logoMax.y) * 0.5f), 15.f,
        widgets::col(theme::rgba(18, 14, 28)), 1.7f);

    widgets::drawText(dl, theme::fontTitle, 21.f, ImVec2(origin.x + 54.f, origin.y + 8.f),
        widgets::col(theme::text), "combat wraith");
    char subtitle[72]{};
    std::snprintf(subtitle, sizeof(subtitle), "external overlay  ·  v%s", WRAITH_VERSION);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(origin.x + 55.f, origin.y + 31.f),
        widgets::col(theme::textDim), subtitle);

    const float closeSize = 26.f;
    const ImVec2 closeMin(origin.x + size.x - 18.f - closeSize, origin.y + 14.f);
    const ImVec2 closeMax(closeMin.x + closeSize, closeMin.y + closeSize);
    bool closeHovered = false;
    if (widgets::hit("##close", closeMin, closeMax, &closeHovered)) menuOpen = false;
    if (closeHovered)
        dl->AddRectFilled(closeMin, closeMax, widgets::col(theme::danger, 0.16f), 8.f);
    widgets::icon(widgets::Icon::Close, ImVec2((closeMin.x + closeMax.x) * 0.5f, (closeMin.y + closeMax.y) * 0.5f),
        12.f, widgets::col(closeHovered ? theme::danger : theme::textDim), 1.5f);

    const char* stateText = live ? "live" : "no game";
    const ImVec4 stateColor = live ? theme::live : theme::warning;
    const float stateWidth = widgets::textWidth(theme::fontSmall, 15.f, stateText) + 26.f;
    const ImVec2 pillMax(closeMin.x - 10.f, origin.y + 14.f + 20.f);
    const ImVec2 pillMin(pillMax.x - stateWidth, origin.y + 14.f);
    dl->AddRectFilled(pillMin, pillMax, widgets::col(stateColor, 0.12f), theme::radiusPill);
    const float pulse = 0.55f + 0.45f * std::sin(static_cast<float>(ImGui::GetTime()) * 2.6f);
    dl->AddCircleFilled(ImVec2(pillMin.x + 11.f, (pillMin.y + pillMax.y) * 0.5f), 3.2f,
        widgets::col(stateColor, live ? pulse : 1.f), 12);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(pillMin.x + 18.f, (pillMin.y + pillMax.y) * 0.5f - 7.f),
        widgets::col(stateColor), stateText);

    // ---- sidebar -----------------------------------------------------------
    const float bodyTop = origin.y + headerH;
    dl->AddRectFilled(ImVec2(origin.x, bodyTop), ImVec2(origin.x + theme::sidebarWidth, origin.y + size.y),
        widgets::col(theme::sidebarBg));
    dl->AddRectFilled(ImVec2(origin.x + theme::sidebarWidth - 1.f, bodyTop),
        ImVec2(origin.x + theme::sidebarWidth, origin.y + size.y), widgets::col(theme::border));

    static const char* kPages[] = { "visuals", "aimbot", "radar", "patches", "config", "info" };
    static const char* kHints[] = { "what is drawn over the game", "how the crosshair moves",
        "blip map, camera free", "signature driven byte edits", "keys and persistence",
        "live process state" };
    static const widgets::Icon kNavIcons[] = { widgets::Icon::Eye, widgets::Icon::Crosshair,
        widgets::Icon::Radar, widgets::Icon::Nut, widgets::Icon::Sliders, widgets::Icon::Info };
    constexpr int kPageCount = 6;

    ImGui::SetCursorScreenPos(ImVec2(origin.x + 12.f, bodyTop + 16.f));
    widgets::navBegin("##nav", kPageCount, theme::sidebarWidth - 24.f);
    for (int i = 0; i < kPageCount; ++i)
        widgets::navItem("##nav", kNavIcons[i], kPages[i], i, &page);
    widgets::navEnd("##nav", &page);

    char footer[72]{};
    std::snprintf(footer, sizeof(footer), "v%s", WRAITH_VERSION);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(origin.x + 16.f, origin.y + size.y - 46.f),
        widgets::col(theme::textDim), footer);
    std::snprintf(footer, sizeof(footer), "%.0f fps", io.Framerate);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(origin.x + 16.f, origin.y + size.y - 26.f),
        widgets::col(theme::textDim), footer);
    widgets::drawText(dl, theme::fontSmall, 15.f,
        ImVec2(origin.x + 16.f + widgets::textWidth(theme::fontSmall, 15.f, footer) + 10.f,
            origin.y + size.y - 26.f),
        widgets::col(stateColor), live ? "live" : "offline");

    // ---- content -----------------------------------------------------------
    const float contentX = origin.x + theme::sidebarWidth + 20.f;
    const float contentW = origin.x + size.x - 20.f - contentX;
    const float pageTop = bodyTop + 16.f;

    widgets::drawText(dl, theme::fontTitle, 21.f, ImVec2(contentX, pageTop), widgets::col(theme::text),
        kPages[page]);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(contentX, pageTop + 27.f),
        widgets::col(theme::textDim), kHints[page]);

    const float childTop = pageTop + 52.f;
    const float childBottom = origin.y + size.y - 12.f;
    ImGui::SetCursorScreenPos(ImVec2(contentX, childTop));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.f, 6.f));
    ImGui::BeginChild("##page", ImVec2(contentW, childBottom - childTop - 32.f), false);
    {
        if (page == 0) {
            bool esp = gSet.esp.load();
            bool box = gSet.box.load();
            bool health = gSet.healthBar.load();
            bool distance = gSet.distance.load();
            bool snaplines = gSet.snaplines.load();
            bool team = gSet.teamCheck.load();

            widgets::Card card = widgets::beginCard("##elements", "elements", widgets::Icon::Eye,
                "per-player drawing");
            widgets::toggle("##esp", "ESP master", &esp);
            widgets::toggle("##box", "Boxes", &box);
            widgets::toggle("##health", "Health bars", &health);
            widgets::toggle("##distance", "Distance", &distance);
            widgets::toggle("##snaplines", "Snaplines", &snaplines);
            widgets::toggle("##team", "Team filter", &team);
            widgets::endCard(card);

            float maxDistance = gSet.maxDistance.load();
            widgets::Card limits = widgets::beginCard("##limits", "limits", widgets::Icon::Sliders);
            if (widgets::slider("##maxdist", "Max distance", &maxDistance, 0.f, 1000.f, "m", 0, 10.f))
                gSet.maxDistance = maxDistance;
            widgets::note("0 m draws every player the list holds");
            widgets::endCard(limits);

            gSet.esp = esp;
            gSet.box = box;
            gSet.healthBar = health;
            gSet.distance = distance;
            gSet.snaplines = snaplines;
            gSet.teamCheck = team;
        }

        if (page == 1) {
            static const char* kPresetNames[] = { "legit", "semi-rage", "rage" };
            int preset = detectPreset();
            if (widgets::segment("##preset", kPresetNames, 3, &preset, contentW)) {
                applyPreset(preset);
                status = std::string("preset applied: ") + kPresetNames[preset];
            }
            if (detectPreset() < 0) widgets::note("custom: the sliders match no preset");

            bool aim = gSet.aimbot.load();
            int method = gSet.aimMethod.load();
            float fov = gSet.aimFov.load();
            float smooth = gSet.aimSmooth.load();

            widgets::Card aimCard = widgets::beginCard("##aim", "aim", widgets::Icon::Crosshair);
            widgets::toggle("##aimbot", "Aimbot", &aim);
            widgets::combo("##method", "Method", &method, kMethods, 2);
            widgets::slider("##fov", "FOV", &fov, 10.f, 600.f, "px", 0, 1.f);
            widgets::slider("##smooth", "Smoothing", &smooth, 1.f, 30.f, nullptr, 1, 0.1f);
            widgets::endCard(aimCard);

            bool trigger = gSet.triggerbot.load();
            float radius = gSet.triggerRadius.load();
            int delay = gSet.triggerDelay.load();

            widgets::Card triggerCard = widgets::beginCard("##trigger", "trigger", widgets::Icon::Bolt);
            widgets::toggle("##triggerbot", "Triggerbot", &trigger);
            widgets::slider("##radius", "Pixel radius", &radius, 1.f, 40.f, "px", 1, 0.5f);
            widgets::sliderInt("##delay", "Delay", &delay, 0, 1000, "ms");
            widgets::endCard(triggerCard);

            if (!aim) gAimTarget = 0;
            gSet.aimbot = aim;
            gSet.aimMethod = method;
            gSet.aimFov = fov;
            gSet.aimSmooth = smooth;
            gSet.triggerbot = trigger;
            gSet.triggerRadius = radius;
            gSet.triggerDelay = delay;

            widgets::Card keys = widgets::beginCard("##keys", "keys", widgets::Icon::Sliders);
            widgets::keyChip("##aimkey", "Aim key", keyName(gSet.aimKey.load()), capture().slot == 1);
            widgets::keyChip("##triggerkey", "Trigger key", keyName(gSet.triggerKey.load()),
                capture().slot == 2);
            widgets::endCard(keys);
        }

        if (page == 2) {
            bool radar = gSet.radar.load();
            bool cone = gSet.radarCone.load();
            float radarSize = gSet.radarSize.load();
            float range = gSet.radarRange.load();
            bool fovCircle = gSet.fovCircle.load();

            widgets::Card card = widgets::beginCard("##radar", "radar", widgets::Icon::Radar,
                "no camera needed");
            widgets::toggle("##radaron", "Radar", &radar);
            widgets::toggle("##cone", "View cone", &cone);
            widgets::slider("##rsize", "Size", &radarSize, 80.f, 360.f, "px", 0, 2.f);
            widgets::slider("##rrange", "Range", &range, 20.f, 400.f, "m", 0, 5.f);
            widgets::endCard(card);

            widgets::Card extras = widgets::beginCard("##extras", "world", widgets::Icon::Crosshair);
            widgets::toggle("##fovcircle", "FOV circle", &fovCircle);
            widgets::note("rotates with your own yaw, drawn from the player list alone");
            widgets::endCard(extras);

            gSet.radar = radar;
            gSet.radarCone = cone;
            gSet.radarSize = radarSize;
            gSet.radarRange = range;
            gSet.fovCircle = fovCircle;
        }

        if (page == 3) {
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (widgets::accentButton("##rescan", "Rescan", at, ImVec2(104.f, 30.f))) {
                const std::vector<uint8_t> image = process.readImage();
                size_t resolved = 0;
                for (auto& patch : gPatches) {
                    app::resolvePatch(process, image, patch);
                    if (patch.rva) ++resolved;
                }
                status = std::to_string(resolved) + " of " + std::to_string(gPatches.size())
                    + " signatures resolved";
            }
            if (widgets::ghostButton("##restore", "Restore all", ImVec2(at.x + 112.f, at.y),
                    ImVec2(104.f, 30.f))) {
                for (auto& patch : gPatches) {
                    if (!patch.enabled) continue;
                    if (app::applyPatch(process, patch, false)) patch.enabled = false;
                }
                status = "all patches restored";
            }
            widgets::drawText(ImGui::GetWindowDrawList(), theme::fontSmall, 15.f,
                ImVec2(at.x, at.y + 38.f), widgets::col(theme::textDim),
                "byte verified before every write");
            ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + 58.f));

            widgets::Card card = widgets::beginCard("##patchlist", "patch table", widgets::Icon::Nut);
            if (gPatches.empty()) {
                widgets::note("no patches in offsets.json");
            }
            for (size_t i = 0; i < gPatches.size(); ++i) {
                app::Patch& patch = gPatches[i];
                ImGui::PushID(static_cast<int>(i));
                widgets::Row row = widgets::beginRow();
                const bool canToggle = patch.rva != 0;
                widgets::label(row, patch.name.c_str(), !canToggle);

                const char* stateText2 = patch.state == 2 ? "refused"
                    : patch.state == 1 ? "applied"
                                      : patch.status.c_str();
                const ImVec4 stateTint = patch.state == 2 ? theme::danger
                    : patch.state == 1 ? theme::success
                                       : theme::textDim;
                widgets::drawText(row.dl, theme::fontSmall, 15.f,
                    ImVec2(row.min.x + widgets::labelWidth, row.centerY - 8.f),
                    widgets::col(stateTint), stateText2);

                bool enabled = patch.enabled;
                if (widgets::toggleAt("##patch", row, &enabled)) {
                    if (app::applyPatch(process, patch, enabled)) {
                        patch.enabled = enabled;
                        status = patch.name + (enabled ? " applied" : " restored");
                    } else {
                        status = patch.name + " refused";
                    }
                }
                ImGui::PopID();
            }
            widgets::endCard(card);
        }

        if (page == 4) {
            widgets::Card keys = widgets::beginCard("##bind", "keys", widgets::Icon::Sliders);
            widgets::keyChip("##menukey", "Menu key", keyName(gSet.menuKey.load()), capture().slot == 0);
            widgets::keyChip("##aimkey2", "Aim key", keyName(gSet.aimKey.load()), capture().slot == 1);
            widgets::keyChip("##triggerkey2", "Trigger key", keyName(gSet.triggerKey.load()),
                capture().slot == 2);
            widgets::note("click a chip, then press the key you want");
            widgets::endCard(keys);

            widgets::Card save = widgets::beginCard("##persist", "persistence", widgets::Icon::Info);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (widgets::accentButton("##save", "Save settings", at, ImVec2(132.f, 30.f)))
                status = app::saveSettings(configPath) ? "settings saved" : "save failed";
            widgets::drawText(ImGui::GetWindowDrawList(), theme::fontSmall, 15.f,
                ImVec2(at.x + 144.f, at.y + 8.f), widgets::col(theme::textDim), "writes settings.json");
            ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + 40.f));
            widgets::note("offsets.json stays untouched by a version jump");
            widgets::endCard(save);
        }

        if (page == 5) {
            widgets::Card card = widgets::beginCard("##state", "process", widgets::Icon::Info);
            char buffer[96]{};

            std::snprintf(buffer, sizeof(buffer), "%lu", static_cast<unsigned long>(process.pid()));
            widgets::infoRow("pid", buffer, theme::text);

            widgets::infoRow("module", app::toNarrow(process.moduleName()).c_str(), theme::text);

            std::snprintf(buffer, sizeof(buffer), "0x%llX",
                static_cast<unsigned long long>(process.base()));
            widgets::infoRow("base", buffer, theme::text);

            std::snprintf(buffer, sizeof(buffer), "0x%llX",
                static_cast<unsigned long long>(game.staticBlock()));
            widgets::infoRow("static block", buffer, theme::text);

            std::snprintf(buffer, sizeof(buffer), "0x%llX",
                static_cast<unsigned long long>(game.localPlayer()));
            widgets::infoRow("local player", buffer, theme::text);

            size_t players = 0;
            {
                std::lock_guard<std::mutex> lock(gSnapshot.mtx);
                players = gSnapshot.state.players.size();
            }
            std::snprintf(buffer, sizeof(buffer), "%zu", players);
            widgets::infoRow("players", buffer, players ? theme::live : theme::textDim);

            widgets::infoRow("camera", gCameraMatrix.load() ? "matrix" : "transform fallback",
                gCameraMatrix.load() ? theme::live : theme::warning);

            std::snprintf(buffer, sizeof(buffer), "0x%llX",
                static_cast<unsigned long long>(gAimTarget.load()));
            widgets::infoRow("aim target", buffer, gAimTarget.load() ? theme::accent : theme::textDim);

            size_t applied = 0;
            for (const auto& patch : gPatches)
                if (patch.state == 1) ++applied;
            std::snprintf(buffer, sizeof(buffer), "%zu / %zu", applied, gPatches.size());
            widgets::infoRow("patches", buffer, theme::text);

            std::snprintf(buffer, sizeof(buffer), "%.0f", io.Framerate);
            widgets::infoRow("fps", buffer, theme::text);
            widgets::endCard(card);

            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (widgets::ghostButton("##quit", "Quit overlay", at, ImVec2(120.f, 30.f))) quit = true;
            ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + 38.f));
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);

    // Bottom line: the status of the last action on the left, the current keys on
    // the right. One of them is always there, so the page never ends in dead space.
    {
        char menuKey[24]{};
        char aimKey[24]{};
        char triggerKey[24]{};
        std::snprintf(menuKey, sizeof(menuKey), "%s", keyName(gSet.menuKey.load()));
        std::snprintf(aimKey, sizeof(aimKey), "%s", keyName(gSet.aimKey.load()));
        std::snprintf(triggerKey, sizeof(triggerKey), "%s", keyName(gSet.triggerKey.load()));
        char hints[96]{};
        std::snprintf(hints, sizeof(hints), "%s menu   %s aim   %s trigger", menuKey, aimKey, triggerKey);
        const float hintsWidth = widgets::textWidth(theme::fontSmall, 15.f, hints);
        widgets::drawText(dl, theme::fontSmall, 15.f,
            ImVec2(origin.x + size.x - 20.f - hintsWidth, childBottom - 20.f),
            widgets::col(theme::textDim), hints);
    }
    // The toast sits one line above the key hints so a long status and the key
    // list can never collide.
    ImGui::SetCursorScreenPos(ImVec2(contentX, childBottom - 60.f));
    widgets::toast(toastState, status.c_str());

    ImGui::End();
    ImGui::PopStyleVar();
}

} // namespace app
