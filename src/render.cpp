#include "app.hpp"
#include "theme.hpp"
#include "widgets.hpp"

#include <imgui.h>
#include <windows.h>

#include <cmath>
#include <cstdio>

namespace app {

namespace {

constexpr int kVkCount = 256;

struct KeyCapture {
    int slot = -1; // 0 menu, 1 aim, 2 trigger
    bool previous[kVkCount]{};
};

KeyCapture& capture()
{
    static KeyCapture state;
    return state;
}

// El equipo del jugador local, para que el filtro de equipo del menu descarte
// companeros tambien en el dibujo: antes solo se consultaba el checkbox.
int localTeam(const State& st)
{
    for (const auto& p : st.players) {
        if (p.root == st.me) return p.team;
    }
    return 0;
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

void rebindRow(const char* label, int slot, std::atomic<int>& binding)
{
    KeyCapture& state = capture();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(170.f);
    ImGui::TextColored(ImVec4(0.65f, 0.85f, 1.f, 1.f), "%s", keyName(binding.load()));
    ImGui::SameLine(300.f);
    char id[64]{};
    std::snprintf(id, sizeof(id), "rebind##%d", slot);
    if (state.slot == slot) {
        if (ImGui::Button("press a key...", ImVec2(140.f, 0.f))) state.slot = -1;
    } else if (ImGui::Button("set key", ImVec2(140.f, 0.f))) {
        state.slot = slot;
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
    const ImVec2 at(18.f, 14.f);
    // Drawn with an explicit font so the HUD does not depend on PushFont being
    // public in the vendored ImGui version.
    ImFont* font = theme::mediumFont;
    const ImVec2 size = font ? font->CalcTextSizeA(21.f, 100000.f, 0.f, text)
                             : ImGui::CalcTextSize(text);
    draw->AddRectFilled(ImVec2(at.x - 8.f, at.y - 5.f),
        ImVec2(at.x + size.x + 8.f, at.y + size.y + 5.f), IM_COL32(0, 0, 0, 140), 4.f);
    if (font) draw->AddText(font, 21.f, at, color, text);
    else draw->AddText(at, color, text);
    if (*hint) {
        const ImVec2 hintAt(at.x, at.y + size.y + 2.f);
        if (font) draw->AddText(font, 21.f, hintAt, color, hint);
        else draw->AddText(hintAt, color, hint);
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
    const int myTeam = skipMates ? localTeam(st) : 0;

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
    const int myTeam = skipMates ? localTeam(st) : 0;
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
    ImGui::SetNextWindowSize(ImVec2(500, 520), ImGuiCond_FirstUseEver);
    ImGui::Begin("combat wraith", nullptr, ImGuiWindowFlags_NoCollapse);

    static int page = 0;
    const char* pages[] = { "Visuals", "Aimbot", "Radar", "Patches", "Config", "Info" };
    for (int i = 0; i < 6; ++i) {
        if (i) ImGui::SameLine(0.f, 4.f);
        widgets::tab("menu", pages[i], &page, i);
    }
    widgets::tabUnderline("menu", page);
    ImGui::Dummy(ImVec2(0.f, 6.f));

    ImGui::BeginChild("page", ImVec2(0.f, 352.f));
    {
        if (page == 0) {
            bool esp = gSet.esp.load();
            if (ImGui::Checkbox("ESP", &esp)) gSet.esp = esp;
            bool box = gSet.box.load();
            if (ImGui::Checkbox("Boxes", &box)) gSet.box = box;
            bool hp = gSet.healthBar.load();
            if (ImGui::Checkbox("Health bars", &hp)) gSet.healthBar = hp;
            bool dist = gSet.distance.load();
            if (ImGui::Checkbox("Distance", &dist)) gSet.distance = dist;
            bool snap = gSet.snaplines.load();
            if (ImGui::Checkbox("Snaplines", &snap)) gSet.snaplines = snap;
            bool team = gSet.teamCheck.load();
            if (ImGui::Checkbox("Team filter", &team)) gSet.teamCheck = team;

            float maxDistance = gSet.maxDistance.load();
            if (ImGui::SliderFloat("Max distance", &maxDistance, 0.f, 1000.f, "%.0f m"))
                gSet.maxDistance = maxDistance;
            ImGui::TextDisabled("0 means no limit");
        }

        if (page == 1) {
            static const char* kPresets[] = { "Legit", "Semi-rage", "Rage" };
            const int activePreset = detectPreset();

            ImGui::TextDisabled("Presets");
            auto presetButton = [&](const char* label, int value, float width) {
                const bool active = activePreset == value;
                if (active) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.68f, 0.56f, 0.91f, 0.45f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.68f, 0.56f, 0.91f, 0.65f));
                }
                const bool clicked = ImGui::Button(label, ImVec2(width, 0.f));
                if (active) ImGui::PopStyleColor(2);
                return clicked;
            };
            if (presetButton(kPresets[0], 0, 80.f)) { applyPreset(0); status = "preset: legit (saved)"; }
            ImGui::SameLine();
            if (presetButton(kPresets[1], 1, 90.f)) { applyPreset(1); status = "preset: semi-rage (saved)"; }
            ImGui::SameLine();
            if (presetButton(kPresets[2], 2, 80.f)) { applyPreset(2); status = "preset: rage (saved)"; }
            ImGui::SameLine();
            if (activePreset >= 0)
                ImGui::TextColored(ImVec4(0.68f, 0.56f, 0.91f, 1.f), "active: %s", kPresets[activePreset]);
            else
                ImGui::TextDisabled("custom");
            ImGui::Separator();

            bool aim = gSet.aimbot.load();
            if (ImGui::Checkbox("Aimbot", &aim)) { gSet.aimbot = aim; if (!aim) gAimTarget = 0; }
            bool trig = gSet.triggerbot.load();
            if (ImGui::Checkbox("Triggerbot", &trig)) gSet.triggerbot = trig;
            bool circle = gSet.fovCircle.load();
            if (ImGui::Checkbox("FOV circle", &circle)) gSet.fovCircle = circle;

            int method = gSet.aimMethod.load();
            if (ImGui::Combo("Method", &method, "Mouse\0Angle write\0")) gSet.aimMethod = method;

            float fov = gSet.aimFov.load();
            if (ImGui::SliderFloat("FOV px", &fov, 10.f, 600.f, "%.0f")) gSet.aimFov = fov;
            float smooth = gSet.aimSmooth.load();
            if (ImGui::SliderFloat("Smoothing", &smooth, 1.f, 30.f, "%.1f")) gSet.aimSmooth = smooth;
            float radius = gSet.triggerRadius.load();
            if (ImGui::SliderFloat("Trigger radius", &radius, 1.f, 40.f, "%.1f"))
                gSet.triggerRadius = radius;

            int delay = gSet.triggerDelay.load();
            if (ImGui::SliderInt("Trigger delay", &delay, 0, 1000, "%d ms"))
                gSet.triggerDelay = delay;

            ImGui::Separator();
            ImGui::Text("Aim key: %s", keyName(gSet.aimKey.load()));
            ImGui::Text("Trigger key: %s", keyName(gSet.triggerKey.load()));
            ImGui::TextDisabled("Bind them in the Config tab");
        }

        if (page == 2) {
            bool radar = gSet.radar.load();
            if (ImGui::Checkbox("Radar", &radar)) gSet.radar = radar;
            bool cone = gSet.radarCone.load();
            if (ImGui::Checkbox("View cone", &cone)) gSet.radarCone = cone;
            float size = gSet.radarSize.load();
            if (ImGui::SliderFloat("Size", &size, 80.f, 360.f, "%.0f")) gSet.radarSize = size;
            float range = gSet.radarRange.load();
            if (ImGui::SliderFloat("Range m", &range, 20.f, 400.f, "%.0f")) gSet.radarRange = range;
            ImGui::TextDisabled("Rotates with your own yaw, needs no camera");
        }

        if (page == 3) {
            if (ImGui::Button("Rescan signatures", ImVec2(150.f, 0.f))) {
                const std::vector<uint8_t> image = process.readImage();
                size_t resolved = 0;
                for (auto& patch : gPatches) {
                    app::resolvePatch(process, image, patch);
                    if (patch.rva) ++resolved;
                }
                status = "rescan: " + std::to_string(resolved) + " of "
                    + std::to_string(gPatches.size()) + " resolved";
            }
            ImGui::SameLine();
            if (ImGui::Button("Restore all", ImVec2(120.f, 0.f))) {
                for (auto& patch : gPatches) {
                    if (!patch.enabled) continue;
                    if (app::applyPatch(process, patch, false)) patch.enabled = false;
                }
                status = "all patches restored";
            }

            ImGui::Separator();
            for (auto& patch : gPatches) {
                bool enabled = patch.enabled;
                const bool canToggle = patch.rva != 0;
                if (!canToggle) ImGui::BeginDisabled();
                if (ImGui::Checkbox(patch.name.c_str(), &enabled)) {
                    if (app::applyPatch(process, patch, enabled)) patch.enabled = enabled;
                }
                if (!canToggle) ImGui::EndDisabled();
                ImGui::SameLine();
                if (patch.state == 2)
                    ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.4f, 1.f), "refused");
                else if (patch.state == 1)
                    ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.5f, 1.f), "applied");
                else
                    ImGui::TextDisabled("%s", patch.status.c_str());
            }
            if (gPatches.empty()) ImGui::TextDisabled("no patches in offsets.json");
        }

        if (page == 4) {
            rebindRow("Menu key", 0, gSet.menuKey);
            rebindRow("Aim key", 1, gSet.aimKey);
            rebindRow("Trigger key", 2, gSet.triggerKey);
            ImGui::Separator();
            if (ImGui::Button("Save settings", ImVec2(150.f, 0.f))) {
                status = app::saveSettings(configPath) ? "settings saved" : "save failed";
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%s", configPath.c_str());
        }

        if (page == 5) {
            ImGui::Text("pid %lu", static_cast<unsigned long>(process.pid()));
            ImGui::Text("%s base 0x%llX", app::toNarrow(process.moduleName()).c_str(),
                static_cast<unsigned long long>(process.base()));
            ImGui::Text("static block 0x%llX", static_cast<unsigned long long>(game.staticBlock()));
            ImGui::Text("local player 0x%llX", static_cast<unsigned long long>(game.localPlayer()));
            {
                std::lock_guard<std::mutex> lock(gSnapshot.mtx);
                ImGui::Text("players %zu", gSnapshot.state.players.size());
            }
            ImGui::Text("camera %s", gCameraMatrix.load() ? "matrix" : "transform fallback");
            ImGui::Text("aim target 0x%llX", static_cast<unsigned long long>(gAimTarget.load()));
            ImGui::Text("fps %.0f", ImGui::GetIO().Framerate);

            size_t applied = 0;
            for (const auto& patch : gPatches) if (patch.state == 1) ++applied;
            ImGui::Text("patches applied %zu", applied);

            ImGui::Separator();
            if (ImGui::Button("Quit", ImVec2(120.f, 0.f))) quit = true;
        }
    }
    ImGui::EndChild();

    if (!status.empty()) {
        ImGui::Separator();
        ImGui::TextDisabled("%s", status.c_str());
    }
    ImGui::End();
}

} // namespace app
