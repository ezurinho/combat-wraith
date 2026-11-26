#include "memory.hpp"
#include "sdk.hpp"
#include "overlay.hpp"

#include <imgui.h>
#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> g_stop{ false };
std::atomic<int> g_screenW{ 0 };
std::atomic<int> g_screenH{ 0 };

struct Settings {
    std::atomic<int> menuKey{ VK_INSERT };
    std::atomic<int> aimKey{ VK_RBUTTON };
    std::atomic<int> triggerKey{ VK_XBUTTON2 };
    std::atomic<bool> esp{ true };
    std::atomic<bool> box{ true };
    std::atomic<bool> healthBar{ true };
    std::atomic<bool> distance{ true };
    std::atomic<bool> snaplines{ false };
    std::atomic<bool> teamCheck{ true };
    std::atomic<bool> aimbot{ false };
    std::atomic<bool> triggerbot{ false };
    std::atomic<int> aimMethod{ 0 };
    std::atomic<float> aimFov{ 140.f };
    std::atomic<float> aimSmooth{ 8.f };
    std::atomic<float> maxDistance{ 400.f };
    std::atomic<float> triggerRadius{ 3.f };
    std::atomic<bool> dirty{ false };
};

struct Snapshot {
    std::mutex mtx;
    std::vector<wraith::Player> players;
    wraith::Camera camera{};
    uintptr_t me = 0;
    bool ready = false;
};

// Touched only from the UI thread, so plain fields are enough.
struct Patch {
    std::string name;
    uintptr_t rva = 0;
    std::vector<uint8_t> original;
    std::vector<uint8_t> patched;
    bool enabled = false;
    int state = 0; // 0 unknown, 1 applied, 2 mismatch
};

Settings g_set;
Snapshot g_snap;
std::vector<Patch> g_patches;

std::string toNarrow(const std::wstring& wide)
{
    if (wide.empty()) return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
        out.data(), needed, nullptr, nullptr);
    return out;
}

std::string exeDir()
{
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring wide(path);
    const size_t slash = wide.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::string(".");
    return toNarrow(wide.substr(0, slash + 1));
}

std::wstring widen(const std::string& text)
{
    if (text.empty()) return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, text.c_str(),
        static_cast<int>(text.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
        out.data(), needed);
    return out;
}

bool keyDown(int vk)
{
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool parseBool(const nlohmann::json& j, const char* key, bool fallback)
{
    if (!j.contains(key) || !j[key].is_boolean()) return fallback;
    return j[key].get<bool>();
}

float parseFloat(const nlohmann::json& j, const char* key, float fallback)
{
    if (!j.contains(key) || !j[key].is_number()) return fallback;
    return j[key].get<float>();
}

int parseInt(const nlohmann::json& j, const char* key, int fallback)
{
    if (!j.contains(key) || !j[key].is_number()) return fallback;
    return j[key].get<int>();
}

void loadSettings(const nlohmann::json& j)
{
    if (!j.contains("settings")) return;
    const auto& s = j["settings"];
    g_set.menuKey = parseInt(s, "menu_key", g_set.menuKey.load());
    g_set.aimKey = parseInt(s, "aim_key", g_set.aimKey.load());
    g_set.triggerKey = parseInt(s, "trigger_key", g_set.triggerKey.load());
    g_set.esp = parseBool(s, "esp_enabled", g_set.esp);
    g_set.box = parseBool(s, "box", g_set.box);
    g_set.healthBar = parseBool(s, "health_bar", g_set.healthBar);
    g_set.distance = parseBool(s, "distance", g_set.distance);
    g_set.snaplines = parseBool(s, "snaplines", g_set.snaplines);
    g_set.teamCheck = parseBool(s, "team_check", g_set.teamCheck);
    g_set.aimbot = parseBool(s, "aimbot", g_set.aimbot);
    g_set.aimMethod = parseInt(s, "aimbot_method", g_set.aimMethod.load());
    g_set.aimFov = parseFloat(s, "aim_fov", g_set.aimFov);
    g_set.aimSmooth = parseFloat(s, "aim_smooth", g_set.aimSmooth);
    g_set.maxDistance = parseFloat(s, "max_distance", g_set.maxDistance);
    g_set.triggerbot = parseBool(s, "triggerbot", g_set.triggerbot);
    g_set.triggerRadius = parseFloat(s, "trigger_radius", g_set.triggerRadius);
    g_set.dirty = false;
}

bool loadPatches(const nlohmann::json& j)
{
    g_patches.clear();
    if (!j.contains("patches") || !j["patches"].is_array()) return false;
    for (const auto& entry : j["patches"]) {
        Patch p;
        p.name = entry.value("name", std::string("unnamed"));
        p.rva = static_cast<uintptr_t>(entry.value("rva", static_cast<uint64_t>(0)));
        p.original = wraith::parseBytes(entry.value("original", std::string()));
        p.patched = wraith::parseBytes(entry.value("patched", std::string()));
        if (p.rva == 0 || p.original.empty() || p.patched.size() != p.original.size()) continue;
        g_patches.push_back(std::move(p));
    }
    return !g_patches.empty();
}

bool saveSettings(const std::string& path)
{
    std::ifstream in(path);
    if (!in) return false;
    nlohmann::json j;
    try {
        in >> j;
    } catch (const std::exception&) {
        return false;
    }
    in.close();

    j["settings"] = {
        { "menu_key", g_set.menuKey.load() },
        { "aim_key", g_set.aimKey.load() },
        { "trigger_key", g_set.triggerKey.load() },
        { "esp_enabled", g_set.esp.load() },
        { "box", g_set.box.load() },
        { "health_bar", g_set.healthBar.load() },
        { "distance", g_set.distance.load() },
        { "snaplines", g_set.snaplines.load() },
        { "team_check", g_set.teamCheck.load() },
        { "aimbot", g_set.aimbot.load() },
        { "aimbot_method", g_set.aimMethod.load() },
        { "aim_fov", g_set.aimFov.load() },
        { "aim_smooth", g_set.aimSmooth.load() },
        { "max_distance", g_set.maxDistance.load() },
        { "triggerbot", g_set.triggerbot.load() },
        { "trigger_radius", g_set.triggerRadius.load() }
    };

    std::ofstream out(path);
    if (!out) return false;
    out << j.dump(2);
    return true;
}

bool applyPatch(wraith::Process& process, Patch& patch, bool enable)
{
    std::vector<uint8_t> current(patch.original.size());
    if (!process.read(process.base() + patch.rva, current.data(), current.size())) {
        patch.state = 2;
        return false;
    }

    if (enable) {
        if (current != patch.original) {
            patch.state = 2;
            return false;
        }
        if (!process.write(process.base() + patch.rva, patch.patched.data(), patch.patched.size())) {
            patch.state = 2;
            return false;
        }
        patch.state = 1;
        return true;
    }

    if (current == patch.original) {
        patch.state = 0;
        return true;
    }
    if (current != patch.patched) {
        patch.state = 2;
        return false;
    }
    if (!process.write(process.base() + patch.rva, patch.original.data(), patch.original.size())) {
        patch.state = 2;
        return false;
    }
    patch.state = 0;
    return true;
}

float wrapDegrees(float value)
{
    while (value > 180.f) value -= 360.f;
    while (value < -180.f) value += 360.f;
    return value;
}

void moveMouse(int dx, int dy)
{
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dx = dx;
    input.mi.dy = dy;
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &input, sizeof(INPUT));
}

void click()
{
    INPUT down{};
    down.type = INPUT_MOUSE;
    down.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    SendInput(1, &down, sizeof(INPUT));

    std::this_thread::sleep_for(std::chrono::milliseconds(8));

    INPUT up{};
    up.type = INPUT_MOUSE;
    up.mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(1, &up, sizeof(INPUT));
}

struct Target {
    bool found = false;
    wraith::Vec3 head{};
    float px = 0.f;
    float py = 0.f;
    float screenDistance = 1e9f;
};

Target pickTarget(const std::vector<wraith::Player>& players, const wraith::Camera& cam, uintptr_t me,
    float maxScreenDistance, bool teamCheck, int myTeam, float maxDistance)
{
    Target best{};
    const float cx = static_cast<float>(cam.width) * 0.5f;
    const float cy = static_cast<float>(cam.height) * 0.5f;

    for (const auto& p : players) {
        if (p.root == me || !p.hasHead) continue;
        if (teamCheck && p.team != 0 && p.team == myTeam) continue;
        if (maxDistance > 0.f && p.distance > maxDistance) continue;

        float sx = 0.f, sy = 0.f;
        if (!wraith::worldToScreen(cam, p.head, sx, sy)) continue;

        const float dx = sx - cx;
        const float dy = sy - cy;
        const float dist = std::sqrt(dx * dx + dy * dy);
        if (dist > maxScreenDistance || dist >= best.screenDistance) continue;

        best.found = true;
        best.head = p.head;
        best.px = sx;
        best.py = sy;
        best.screenDistance = dist;
    }
    return best;
}

void aimStep(wraith::Game& game, wraith::Camera cam, uintptr_t me, const std::vector<wraith::Player>& players)
{
    if (!g_set.aimbot.load() || !keyDown(g_set.aimKey.load())) return;

    cam.width = g_screenW.load();
    cam.height = g_screenH.load();
    if (!cam.valid || cam.width <= 0) return;

    const int myTeam = 0;
    const Target target = pickTarget(players, cam, me,
        g_set.aimFov.load(), g_set.teamCheck.load(), myTeam, g_set.maxDistance.load());
    if (!target.found) return;

    if (g_set.aimMethod.load() == 1) {
        const auto& offsets = game.offsets();
        const wraith::Vec3 dir = wraith::normalize(target.head - cam.origin);
        const float yaw = std::atan2(dir.x, dir.z) * 180.f / 3.14159265f;
        const float pitch = -std::asin(dir.y) * 180.f / 3.14159265f;
        if (game.writeAngle(offsets.writeYawChain, me, yaw)
            && game.writeAngle(offsets.writePitchChain, me, pitch)) {
            return;
        }
    }

    const wraith::Vec3 dir = wraith::normalize(target.head - cam.origin);
    const float desiredYaw = std::atan2(dir.x, dir.z) * 180.f / 3.14159265f;
    const float desiredPitch = -std::asin(dir.y) * 180.f / 3.14159265f;

    const float dYaw = wrapDegrees(desiredYaw - cam.yaw);
    const float dPitch = wrapDegrees(desiredPitch - cam.pitch);

    const float aspect = static_cast<float>(cam.width) / static_cast<float>(cam.height);
    const float tanHalfY = std::tan(cam.fovY * 0.5f * 3.14159265f / 180.f);
    const float tanHalfX = tanHalfY * aspect;

    const float smooth = g_set.aimSmooth.load() < 1.f ? 1.f : g_set.aimSmooth.load();
    float px = std::tan(dYaw * 3.14159265f / 180.f) / tanHalfX * (static_cast<float>(cam.width) * 0.5f);
    float py = std::tan(dPitch * 3.14159265f / 180.f) / tanHalfY * (static_cast<float>(cam.height) * 0.5f);

    px /= smooth;
    py /= smooth;

    const int dx = static_cast<int>(std::lround(px));
    const int dy = static_cast<int>(std::lround(py));
    if (dx != 0 || dy != 0) moveMouse(dx, dy);
}

void triggerStep(wraith::Camera cam, uintptr_t me, const std::vector<wraith::Player>& players)
{
    if (!g_set.triggerbot.load() || !keyDown(g_set.triggerKey.load())) return;

    cam.width = g_screenW.load();
    cam.height = g_screenH.load();
    if (!cam.valid) return;

    const Target target = pickTarget(players, cam, me,
        g_set.triggerRadius.load(), g_set.teamCheck.load(), 0, g_set.maxDistance.load());
    if (target.found) click();
}

void cheatLoop(wraith::Game& game)
{
    auto next = std::chrono::steady_clock::now();
    while (!g_stop.load()) {
        next += std::chrono::milliseconds(8);

        std::vector<wraith::Player> players;
        if (game.readPlayers(players)) {
            wraith::Camera cam = game.camera(players);
            const uintptr_t me = game.localPlayer();

            std::vector<wraith::Player> copy = players;
            {
                std::lock_guard<std::mutex> lock(g_snap.mtx);
                g_snap.players = std::move(players);
                g_snap.camera = cam;
                g_snap.me = me;
                g_snap.ready = true;
            }
            aimStep(game, cam, me, copy);
            triggerStep(cam, me, copy);
        }

        std::this_thread::sleep_until(next);
    }
}

void drawEsp()
{
    if (!g_set.esp.load()) return;

    std::vector<wraith::Player> players;
    wraith::Camera cam;
    uintptr_t me = 0;
    {
        std::lock_guard<std::mutex> lock(g_snap.mtx);
        if (!g_snap.ready) return;
        players = g_snap.players;
        cam = g_snap.camera;
        me = g_snap.me;
    }

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    cam.width = static_cast<int>(display.x);
    cam.height = static_cast<int>(display.y);
    if (!cam.valid || cam.width <= 0) return;

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const float cx = display.x * 0.5f;

    for (const auto& p : players) {
        if (p.root == me) continue;
        if (g_set.maxDistance.load() > 0.f && p.distance > g_set.maxDistance.load()) continue;

        const wraith::Vec3 top = p.hasHead ? p.head : p.body;
        float hx = 0.f, hy = 0.f, bx = 0.f, by = 0.f;
        if (!wraith::worldToScreen(cam, top, hx, hy)) continue;
        if (!wraith::worldToScreen(cam, p.body, bx, by)) continue;

        float height = std::fabs(by - hy) * 2.2f;
        if (height < 12.f) height = 12.f;
        float width = height * 0.42f;
        if (width < 6.f) width = 6.f;

        const ImU32 color = p.team == 1 ? IM_COL32(255, 90, 90, 235)
            : p.team == 2 ? IM_COL32(90, 170, 255, 235)
            : IM_COL32(235, 235, 235, 235);

        if (g_set.box.load()) {
            draw->AddRect(ImVec2(hx - width * 0.5f, hy), ImVec2(hx + width * 0.5f, hy + height),
                color, 0.f, 0, 1.6f);
        }

        if (g_set.healthBar.load()) {
            const float hp = p.health < 0.f ? 0.f : (p.health > 100.f ? 100.f : p.health);
            const float barW = 3.f;
            draw->AddRectFilled(ImVec2(hx - width * 0.5f - 6.f, hy),
                ImVec2(hx - width * 0.5f - 6.f + barW, hy + height),
                IM_COL32(0, 0, 0, 170));
            draw->AddRectFilled(
                ImVec2(hx - width * 0.5f - 6.f, hy + height * (1.f - hp / 100.f)),
                ImVec2(hx - width * 0.5f - 6.f + barW, hy + height),
                IM_COL32(80, 220, 120, 235));
        }

        if (g_set.snaplines.load()) {
            draw->AddLine(ImVec2(cx, display.y), ImVec2(hx, hy + height), color, 1.2f);
        }

        if (g_set.distance.load()) {
            char text[64]{};
            std::snprintf(text, sizeof(text), "%.0f m", p.distance);
            draw->AddText(ImVec2(hx - width * 0.5f, hy + height + 2.f), color, text);
        }
    }
}

void drawMenu(wraith::Process& process, wraith::Game& game, bool& menuOpen, bool& quit)
{
    if (!menuOpen) return;

    ImGui::SetNextWindowSize(ImVec2(430, 420), ImGuiCond_FirstUseEver);
    ImGui::Begin("cm external", nullptr, ImGuiWindowFlags_NoCollapse);

    if (ImGui::BeginTabBar("tabs")) {
        if (ImGui::BeginTabItem("Visuals")) {
            bool esp = g_set.esp.load();
            if (ImGui::Checkbox("ESP", &esp)) { g_set.esp = esp; g_set.dirty = true; }
            bool box = g_set.box.load();
            if (ImGui::Checkbox("Boxes", &box)) { g_set.box = box; g_set.dirty = true; }
            bool hp = g_set.healthBar.load();
            if (ImGui::Checkbox("Health bars", &hp)) { g_set.healthBar = hp; g_set.dirty = true; }
            bool dist = g_set.distance.load();
            if (ImGui::Checkbox("Distance", &dist)) { g_set.distance = dist; g_set.dirty = true; }
            bool snap = g_set.snaplines.load();
            if (ImGui::Checkbox("Snaplines", &snap)) { g_set.snaplines = snap; g_set.dirty = true; }
            bool team = g_set.teamCheck.load();
            if (ImGui::Checkbox("Team filter", &team)) { g_set.teamCheck = team; g_set.dirty = true; }

            float maxDistance = g_set.maxDistance.load();
            if (ImGui::SliderFloat("Max distance", &maxDistance, 0.f, 1000.f, "%.0f")) {
                g_set.maxDistance = maxDistance;
                g_set.dirty = true;
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Aimbot")) {
            bool aim = g_set.aimbot.load();
            if (ImGui::Checkbox("Aimbot", &aim)) { g_set.aimbot = aim; g_set.dirty = true; }
            bool trig = g_set.triggerbot.load();
            if (ImGui::Checkbox("Triggerbot", &trig)) { g_set.triggerbot = trig; g_set.dirty = true; }

            int method = g_set.aimMethod.load();
            if (ImGui::Combo("Method", &method, "Mouse\0Angle write\0")) {
                g_set.aimMethod = method;
                g_set.dirty = true;
            }

            float fov = g_set.aimFov.load();
            if (ImGui::SliderFloat("FOV px", &fov, 10.f, 600.f, "%.0f")) {
                g_set.aimFov = fov;
                g_set.dirty = true;
            }
            float smooth = g_set.aimSmooth.load();
            if (ImGui::SliderFloat("Smoothing", &smooth, 1.f, 30.f, "%.1f")) {
                g_set.aimSmooth = smooth;
                g_set.dirty = true;
            }
            float radius = g_set.triggerRadius.load();
            if (ImGui::SliderFloat("Trigger radius", &radius, 1.f, 40.f, "%.1f")) {
                g_set.triggerRadius = radius;
                g_set.dirty = true;
            }
            ImGui::TextDisabled("Hold %s to aim, %s to trigger",
                g_set.aimKey.load() == VK_RBUTTON ? "RMB" : "the bound key",
                g_set.triggerKey.load() == VK_XBUTTON2 ? "MB4" : "the bound key");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Patches")) {
            for (auto& patch : g_patches) {
                bool enabled = patch.enabled;
                if (ImGui::Checkbox(patch.name.c_str(), &enabled)) {
                    if (applyPatch(process, patch, enabled)) {
                        patch.enabled = enabled;
                    } else {
                        g_set.dirty = true;
                    }
                }
                ImGui::SameLine();
                switch (patch.state) {
                case 1: ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.5f, 1.f), "applied"); break;
                case 2: ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.4f, 1.f), "bytes changed - reload offsets"); break;
                default: ImGui::TextDisabled("ready"); break;
                }
            }
            if (g_patches.empty()) ImGui::TextDisabled("no patches in offsets.json");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Info")) {
            ImGui::Text("pid %lu", static_cast<unsigned long>(process.pid()));
            ImGui::Text("%ls base 0x%llX", process.moduleName().c_str(),
                static_cast<unsigned long long>(process.base()));
            ImGui::Text("static block 0x%llX", static_cast<unsigned long long>(game.staticBlock()));
            ImGui::Text("local player 0x%llX", static_cast<unsigned long long>(game.localPlayer()));

            size_t count = 0;
            {
                std::lock_guard<std::mutex> lock(g_snap.mtx);
                count = g_snap.players.size();
            }
            ImGui::Text("players %zu", count);
            ImGui::Separator();
            if (ImGui::Button("Save settings")) {
                saveSettings(exeDir() + "offsets.json");
                g_set.dirty = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("Quit")) quit = true;
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

void printUsage()
{
    std::printf("combat-wraith [--verify] [--dump]\n");
    std::printf("  --verify  check every chain and exit\n");
    std::printf("  --dump    print the player list once and exit\n");
}

} // namespace

int main(int argc, char** argv)
{
    SetProcessDPIAware();

    bool verify = false;
    bool dump = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--verify") == 0) verify = true;
        else if (std::strcmp(argv[i], "--dump") == 0) dump = true;
        else { printUsage(); return 1; }
    }

    const std::string dir = exeDir();
    const std::string configPath = dir + "offsets.json";

    wraith::Offsets offsets;
    std::string error;
    if (!offsets.load(configPath, error)) {
        std::printf("[config] %s\n", error.c_str());
        return 1;
    }

    std::ifstream configIn(configPath);
    nlohmann::json config;
    try {
        configIn >> config;
    } catch (const std::exception& e) {
        std::printf("[config] %s\n", e.what());
        return 1;
    }
    configIn.close();

    loadSettings(config);
    loadPatches(config);

    wraith::Process process;
    if (!process.attach(widen(offsets.module).c_str())) {
        std::printf("[attach] no process with %s loaded\n", offsets.module.c_str());
        return 1;
    }
    std::printf("[attach] pid %lu base 0x%llX size 0x%zX\n",
        static_cast<unsigned long>(process.pid()),
        static_cast<unsigned long long>(process.base()), process.size());

    const std::vector<uint8_t> image = process.readImage();
    wraith::Game game(process, offsets);
    if (!game.bootstrap(image)) {
        std::printf("[bootstrap] PlayerRoot static block not found - refresh offsets.json from a fresh dump\n");
        return 2;
    }
    std::printf("[bootstrap] static block 0x%llX\n", static_cast<unsigned long long>(game.staticBlock()));

    std::vector<wraith::Player> players;
    game.readPlayers(players);
    const wraith::Camera cam = game.camera(players);

    if (verify) {
        std::printf("[verify] local player 0x%llX\n", static_cast<unsigned long long>(game.localPlayer()));
        std::printf("[verify] players %zu\n", players.size());
        std::printf("[verify] camera origin %.2f %.2f %.2f yaw %.1f pitch %.1f valid %d\n",
            cam.origin.x, cam.origin.y, cam.origin.z, cam.yaw, cam.pitch, cam.valid ? 1 : 0);
        for (size_t i = 0; i < players.size() && i < 8; ++i) {
            const auto& p = players[i];
            std::printf("[verify] #%zu hp %.0f team %d dist %.1f head %.1f %.1f %.1f\n",
                i, p.health, p.team, p.distance, p.head.x, p.head.y, p.head.z);
        }
        return players.empty() ? 3 : 0;
    }

    if (dump) {
        for (size_t i = 0; i < players.size(); ++i) {
            const auto& p = players[i];
            std::printf("#%zu root 0x%llX hp %.0f team %d dist %.1f head(%.2f %.2f %.2f) body(%.2f %.2f %.2f)\n",
                i, static_cast<unsigned long long>(p.root), p.health, p.team, p.distance,
                p.head.x, p.head.y, p.head.z, p.body.x, p.body.y, p.body.z);
        }
        return 0;
    }

    wraith::Overlay overlay;
    if (!overlay.init(process.pid())) {
        std::printf("[overlay] init failed\n");
        return 1;
    }

    std::thread worker(cheatLoop, std::ref(game));

    bool menuOpen = false;
    bool quit = false;
    bool menuWasDown = false;

    while (!quit && !g_stop.load() && overlay.running()) {
        if (!overlay.beginFrame()) break;

        const bool menuDown = keyDown(g_set.menuKey.load());
        if (menuDown && !menuWasDown) {
            menuOpen = !menuOpen;
            overlay.setInteractive(menuOpen);
        }
        menuWasDown = menuDown;

        const ImVec2 display = ImGui::GetIO().DisplaySize;
        g_screenW = static_cast<int>(display.x);
        g_screenH = static_cast<int>(display.y);

        drawEsp();
        drawMenu(process, game, menuOpen, quit);

        overlay.endFrame();
    }

    quit = true;
    g_stop = true;
    if (worker.joinable()) worker.join();

    for (auto& patch : g_patches) {
        if (patch.enabled) applyPatch(process, patch, false);
    }
    saveSettings(configPath);

    overlay.shutdown();
    std::printf("[exit] clean\n");
    return 0;
}
