#include "app.hpp"

#include <imgui.h>

#include <cmath>
#include <cstdio>

namespace app {

namespace {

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

} // namespace

void drawEsp()
{
    if (!gSet.esp.load() || !snapshotReady()) return;

    const State st = copyState();
    const ImVec2 display = ImGui::GetIO().DisplaySize;

    wraith::Camera cam = st.camera;
    cam.width = static_cast<int>(display.x);
    cam.height = static_cast<int>(display.y);
    if (!cam.valid || cam.width <= 0) return;

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const float cx = display.x * 0.5f;

    for (const auto& p : st.players) {
        if (p.root == st.me) continue;
        if (gSet.maxDistance.load() > 0.f && p.distance > gSet.maxDistance.load()) continue;

        const wraith::Vec3 top = p.hasHead ? p.head : p.body;
        float hx = 0.f, hy = 0.f, bx = 0.f, by = 0.f;
        if (!wraith::worldToScreen(cam, top, hx, hy)) continue;
        if (!wraith::worldToScreen(cam, p.body, bx, by)) continue;

        float height = std::fabs(by - hy) * 2.2f;
        if (height < 12.f) height = 12.f;
        float width = height * 0.42f;
        if (width < 6.f) width = 6.f;

        const ImU32 color = teamColor(p.team);

        if (gSet.box.load()) {
            draw->AddRect(ImVec2(hx - width * 0.5f, hy), ImVec2(hx + width * 0.5f, hy + height),
                color, 0.f, 0, 1.6f);
        }

        if (gSet.healthBar.load()) {
            const float hp = p.health < 0.f ? 0.f : (p.health > 100.f ? 100.f : p.health);
            const float barX = hx - width * 0.5f - 6.f;
            draw->AddRectFilled(ImVec2(barX, hy), ImVec2(barX + 3.f, hy + height),
                IM_COL32(0, 0, 0, 170));
            draw->AddRectFilled(ImVec2(barX, hy + height * (1.f - hp / 100.f)),
                ImVec2(barX + 3.f, hy + height), IM_COL32(80, 220, 120, 235));
        }

        if (gSet.snaplines.load()) {
            draw->AddLine(ImVec2(cx, display.y), ImVec2(hx, hy + height), color, 1.2f);
        }

        if (gSet.distance.load()) {
            char text[64]{};
            std::snprintf(text, sizeof(text), "%.0f m", p.distance);
            draw->AddText(ImVec2(hx - width * 0.5f, hy + height + 2.f), color, text);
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

    for (const auto& p : st.players) {
        if (p.root == st.me) continue;
        const wraith::Vec3 delta = p.body - origin;
        const float lx = wraith::dot(delta, right);
        const float lz = wraith::dot(delta, forward);
        if (std::fabs(lx) > range || std::fabs(lz) > range) continue;

        draw->AddCircleFilled(ImVec2(center.x + lx * scale, center.y - lz * scale), 3.5f,
            teamColor(p.team));
    }

    // Own facing marker, always straight up because the radar is rotated by yaw.
    draw->AddTriangleFilled(ImVec2(center.x, center.y - 7.f),
        ImVec2(center.x - 5.f, center.y + 5.f),
        ImVec2(center.x + 5.f, center.y + 5.f), IM_COL32(255, 255, 255, 220));
}

void drawMenu(wraith::Process& process, wraith::Game& game, bool& menuOpen, bool& quit)
{
    if (!menuOpen) return;

    ImGui::SetNextWindowSize(ImVec2(460, 440), ImGuiCond_FirstUseEver);
    ImGui::Begin("combat wraith", nullptr, ImGuiWindowFlags_NoCollapse);

    if (ImGui::BeginTabBar("tabs")) {
        if (ImGui::BeginTabItem("Visuals")) {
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
            if (ImGui::SliderFloat("Max distance", &maxDistance, 0.f, 1000.f, "%.0f"))
                gSet.maxDistance = maxDistance;
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Aimbot")) {
            bool aim = gSet.aimbot.load();
            if (ImGui::Checkbox("Aimbot", &aim)) gSet.aimbot = aim;
            bool trig = gSet.triggerbot.load();
            if (ImGui::Checkbox("Triggerbot", &trig)) gSet.triggerbot = trig;

            int method = gSet.aimMethod.load();
            if (ImGui::Combo("Method", &method, "Mouse\0Angle write\0")) gSet.aimMethod = method;

            float fov = gSet.aimFov.load();
            if (ImGui::SliderFloat("FOV px", &fov, 10.f, 600.f, "%.0f")) gSet.aimFov = fov;
            float smooth = gSet.aimSmooth.load();
            if (ImGui::SliderFloat("Smoothing", &smooth, 1.f, 30.f, "%.1f")) gSet.aimSmooth = smooth;
            float radius = gSet.triggerRadius.load();
            if (ImGui::SliderFloat("Trigger radius", &radius, 1.f, 40.f, "%.1f"))
                gSet.triggerRadius = radius;

            ImGui::TextDisabled("Hold the bound keys to aim / trigger");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Radar")) {
            bool radar = gSet.radar.load();
            if (ImGui::Checkbox("Radar", &radar)) gSet.radar = radar;
            float size = gSet.radarSize.load();
            if (ImGui::SliderFloat("Size", &size, 80.f, 360.f, "%.0f")) gSet.radarSize = size;
            float range = gSet.radarRange.load();
            if (ImGui::SliderFloat("Range m", &range, 20.f, 400.f, "%.0f")) gSet.radarRange = range;
            ImGui::TextDisabled("Rotates with your own yaw, no camera needed");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Patches")) {
            for (auto& patch : gPatches) {
                bool enabled = patch.enabled;
                if (ImGui::Checkbox(patch.name.c_str(), &enabled)) {
                    if (applyPatch(process, patch, enabled)) patch.enabled = enabled;
                }
                ImGui::SameLine();
                if (patch.state == 2)
                    ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.4f, 1.f), "refused");
                else if (patch.state == 1)
                    ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.5f, 1.f), "applied");
                else
                    ImGui::TextDisabled("%s", patch.status.c_str());
            }
            if (gPatches.empty()) ImGui::TextDisabled("no patches in offsets.json");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Info")) {
            ImGui::Text("pid %lu", static_cast<unsigned long>(process.pid()));
            ImGui::Text("%ls base 0x%llX", process.moduleName().c_str(),
                static_cast<unsigned long long>(process.base()));
            ImGui::Text("static block 0x%llX", static_cast<unsigned long long>(game.staticBlock()));
            ImGui::Text("local player 0x%llX", static_cast<unsigned long long>(game.localPlayer()));
            {
                std::lock_guard<std::mutex> lock(gSnapshot.mtx);
                ImGui::Text("players %zu", gSnapshot.state.players.size());
            }
            ImGui::Separator();
            if (ImGui::Button("Quit")) quit = true;
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

} // namespace app
