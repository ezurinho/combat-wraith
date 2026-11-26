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

// ---- settings --------------------------------------------------------------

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
};

Settings g_set;

// ---- game state ------------------------------------------------------------

struct State {
    std::vector<wraith::Player> players;
    wraith::Camera camera{};
    uintptr_t me = 0;
    bool listOk = false;
};

struct Snapshot {
    std::mutex mtx;
    State state;
    bool ready = false;
};

Snapshot g_snap;

// ---- patches ---------------------------------------------------------------

struct Patch {
    std::string name;
    std::string signature;
    std::string note;
    uintptr_t rva = 0;
    std::vector<uint8_t> original;
    std::vector<uint8_t> patched;
    size_t matches = 0;
    std::vector<size_t> hits;
    std::string status = "unresolved";
    bool enabled = false;
    int state = 0; // 0 idle, 1 applied, 2 refused
};

std::vector<Patch> g_patches;

// ---- text helpers ----------------------------------------------------------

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

bool jsonBool(const nlohmann::json& j, const char* key, bool fallback)
{
    return j.contains(key) && j[key].is_boolean() ? j[key].get<bool>() : fallback;
}

float jsonFloat(const nlohmann::json& j, const char* key, float fallback)
{
    return j.contains(key) && j[key].is_number() ? j[key].get<float>() : fallback;
}

int jsonInt(const nlohmann::json& j, const char* key, int fallback)
{
    return j.contains(key) && j[key].is_number() ? j[key].get<int>() : fallback;
}

std::string jsonString(const nlohmann::json& j, const char* key, const std::string& fallback)
{
    return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : fallback;
}

// ---- config ----------------------------------------------------------------

void loadSettings(const nlohmann::json& j)
{
    if (!j.contains("settings")) return;
    const auto& s = j["settings"];
    g_set.menuKey = jsonInt(s, "menu_key", g_set.menuKey.load());
    g_set.aimKey = jsonInt(s, "aim_key", g_set.aimKey.load());
    g_set.triggerKey = jsonInt(s, "trigger_key", g_set.triggerKey.load());
    g_set.esp = jsonBool(s, "esp_enabled", g_set.esp);
    g_set.box = jsonBool(s, "box", g_set.box);
    g_set.healthBar = jsonBool(s, "health_bar", g_set.healthBar);
    g_set.distance = jsonBool(s, "distance", g_set.distance);
    g_set.snaplines = jsonBool(s, "snaplines", g_set.snaplines);
    g_set.teamCheck = jsonBool(s, "team_check", g_set.teamCheck);
    g_set.aimbot = jsonBool(s, "aimbot", g_set.aimbot);
    g_set.aimMethod = jsonInt(s, "aimbot_method", g_set.aimMethod.load());
    g_set.aimFov = jsonFloat(s, "aim_fov", g_set.aimFov);
    g_set.aimSmooth = jsonFloat(s, "aim_smooth", g_set.aimSmooth);
    g_set.maxDistance = jsonFloat(s, "max_distance", g_set.maxDistance);
    g_set.triggerbot = jsonBool(s, "triggerbot", g_set.triggerbot);
    g_set.triggerRadius = jsonFloat(s, "trigger_radius", g_set.triggerRadius);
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

bool loadPatches(const nlohmann::json& j)
{
    g_patches.clear();
    if (!j.contains("patches") || !j["patches"].is_array()) return false;

    for (const auto& entry : j["patches"]) {
        Patch p;
        p.name = jsonString(entry, "name", "unnamed");
        p.signature = jsonString(entry, "signature", "");
        p.note = jsonString(entry, "note", "");
        p.rva = static_cast<uintptr_t>(jsonInt(entry, "rva", 0));
        p.original = wraith::parseBytes(jsonString(entry, "original", ""));
        p.patched = wraith::parseBytes(jsonString(entry, "patched", ""));
        if (p.original.empty() || p.patched.size() != p.original.size()) continue;
        g_patches.push_back(std::move(p));
    }
    return !g_patches.empty();
}

// A signature is authoritative; a lone RVA is trusted only while the bytes on
// disk still match the expected original.
bool resolvePatch(wraith::Process& process, const std::vector<uint8_t>& image, Patch& patch)
{
    if (!patch.signature.empty()) {
        const auto found = wraith::findPattern(image, patch.signature);
        patch.matches = found.size();
        patch.hits.assign(found.begin(), found.end());
        if (found.size() == 1) {
            patch.rva = found[0];
            patch.status = "signature";
            return true;
        }
        patch.status = found.empty() ? "signature: no match" : "signature: ambiguous";
        return false;
    }

    if (patch.rva == 0) {
        patch.status = "no signature, no rva";
        return false;
    }

    std::vector<uint8_t> current(patch.original.size());
    if (!process.read(process.base() + patch.rva, current.data(), current.size())) {
        patch.status = "rva unreadable";
        return false;
    }
    if (current != patch.original) {
        patch.status = "rva bytes changed";
        return false;
    }
    patch.status = "rva verified";
    return true;
}

bool applyPatch(wraith::Process& process, Patch& patch, bool enable)
{
    if (patch.rva == 0) {
        patch.state = 2;
        return false;
    }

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

// ---- state -----------------------------------------------------------------

State readState(wraith::Game& game)
{
    State st;
    st.me = game.localPlayer();
    st.listOk = game.readPlayers(st.players);
    st.camera = game.camera(st.players);
    return st;
}

void printState(const State& st)
{
    std::printf("[state] local 0x%llX list %s players %zu\n",
        static_cast<unsigned long long>(st.me), st.listOk ? "ok" : "unreadable", st.players.size());
    std::printf("[state] camera origin %.2f %.2f %.2f yaw %.1f pitch %.1f valid %d\n",
        st.camera.origin.x, st.camera.origin.y, st.camera.origin.z,
        st.camera.yaw, st.camera.pitch, st.camera.valid ? 1 : 0);

    for (size_t i = 0; i < st.players.size() && i < 16; ++i) {
        const auto& p = st.players[i];
        std::printf("[state] #%zu root 0x%llX hp %.0f team %d dist %.1f head %.2f %.2f %.2f\n",
            i, static_cast<unsigned long long>(p.root), p.health, p.team, p.distance,
            p.head.x, p.head.y, p.head.z);
    }
}

// ---- class dump ------------------------------------------------------------

void dumpObject(wraith::Process& process, wraith::Game& game, const char* label,
    uintptr_t object, size_t bytes)
{
    if (!object) {
        std::printf("\n[classes] %s: null\n", label);
        return;
    }

    std::printf("\n[classes] %s 0x%llX   (object bytes, non-null slots only)\n",
        label, static_cast<unsigned long long>(object));

    for (size_t off = 0; off + 8 <= bytes; off += 8) {
        uint64_t raw = 0;
        if (!process.read(object + off, &raw, sizeof(raw))) {
            std::printf("  0x%03zX  <unreadable>\n", off);
            break;
        }
        if (raw == 0) continue;

        const uintptr_t value = static_cast<uintptr_t>(raw);
        if (!wraith::Process::plausible(value)) {
            // Not pointer shaped: show both 32-bit halves, they are usually the
            // real fields (ints, floats, bools) packed in a qword.
            const int32_t lo = static_cast<int32_t>(raw & 0xFFFFFFFFu);
            const int32_t hi = static_cast<int32_t>(raw >> 32);
            float loF = 0.f, hiF = 0.f;
            std::memcpy(&loF, &lo, sizeof(loF));
            std::memcpy(&hiF, &hi, sizeof(hiF));
            std::printf("  0x%03zX  0x%012llX  int %d/%d  float %.3f/%.3f\n", off,
                static_cast<unsigned long long>(raw), lo, hi, loF, hiF);
            continue;
        }

        const auto kind = game.classify(value);
        const bool transform = kind == wraith::Game::SlotKind::GameObject && game.looksLikeTransform(value);
        std::printf("  0x%03zX  0x%012llX  %-7s%s\n", off,
            static_cast<unsigned long long>(raw), wraith::Game::kindName(kind),
            transform ? "  <- transform" : "");
    }
}

void dumpFloatCandidates(wraith::Process& process, uintptr_t object, size_t bytes,
    float low, float high, const char* label)
{
    if (!object) return;
    std::printf("\n[classes] %s: floats in [%.0f, %.0f]\n", label, low, high);

    for (size_t off = 0x10; off + 4 <= bytes; off += 4) {
        float value = 0.f;
        if (!process.read(object + off, &value, sizeof(value))) break;
        if (!std::isfinite(value) || value < low || value > high) continue;
        if (std::fabs(value) < 0.001f) continue; // padding zeros are noise
        std::printf("  0x%03zX  %.3f\n", off, value);
    }
}

void reportTransform(wraith::Process& process, wraith::Game& game, const char* label,
    uintptr_t owner, uint32_t fieldOffset)
{
    if (!owner) {
        std::printf("[classes] %s: no owner\n", label);
        return;
    }

    const uintptr_t transform = process.readOr<uintptr_t>(owner + fieldOffset, 0);
    if (!transform) {
        std::printf("[classes] %s: field 0x%X is null\n", label, fieldOffset);
        return;
    }

    wraith::TransformLayout layout{};
    if (!game.detectTransformLayout(transform, &layout)) {
        std::printf("[classes] %s: 0x%llX does not look like a Transform\n",
            label, static_cast<unsigned long long>(transform));
        return;
    }

    const auto& cfg = game.offsets();
    const bool matches = layout.rotation == cfg.trsRotation
        && layout.position == cfg.trsPosition
        && layout.scale == cfg.trsScale
        && layout.father == cfg.trsFather;

    std::printf("[classes] %s: transform 0x%llX rotation 0x%X position 0x%X scale 0x%X father 0x%X (%s)\n",
        label, static_cast<unsigned long long>(transform),
        layout.rotation, layout.position, layout.scale, layout.father,
        matches ? "matches offsets.json" : "DIFFERS from offsets.json");
}

void dumpClasses(wraith::Process& process, wraith::Game& game, const State& st)
{
    const auto& cfg = game.offsets();

    dumpObject(process, game, "PlayerRoot static block", game.staticBlock(), 0x40);
    dumpObject(process, game, "local player", st.me, 0x200);

    uintptr_t other = 0;
    for (const auto& p : st.players) {
        if (p.root != st.me && p.root) { other = p.root; break; }
    }
    if (other) dumpObject(process, game, "remote player", other, 0x200);

    std::printf("\n[classes] transform layout probe\n");
    reportTransform(process, game, "local head hitbox", st.me, cfg.headHitbox);
    reportTransform(process, game, "local body hitbox", st.me, cfg.bodyHitbox);
    if (other) reportTransform(process, game, "remote head hitbox", other, cfg.headHitbox);

    std::printf("\n[classes] note: outside a match the \"local player\" is a profile object,\n");
    std::printf("[classes]       so transform fields read null and the offsets only align in-game.\n");

    dumpFloatCandidates(process, st.me, 0x300, 1.f, 150.f, "possible health floats on local player");
    dumpFloatCandidates(process, st.me, 0x300, -1.f, 1.f, "possible rotation/aim floats (-1..1)");

    wraith::TransformLayout layout{};
    const uintptr_t headTransform = st.me ? process.readOr<uintptr_t>(st.me + cfg.headHitbox, 0) : 0;
    if (headTransform && game.detectTransformLayout(headTransform, &layout)) {
        std::printf("\n[classes] suggested offsets.json snippet\n");
        std::printf("  \"transform\": {\n"
                    "    \"local_rotation\": %u,\n"
                    "    \"local_position\": %u,\n"
                    "    \"local_scale\": %u,\n"
                    "    \"father\": %u\n"
                    "  }\n",
            layout.rotation, layout.position, layout.scale, layout.father);
    } else {
        std::printf("\n[classes] no transform layout detected - no offset suggestion written\n");
    }
}

void printPatchTable()
{
    std::printf("\n[patches] %zu entries\n", g_patches.size());
    for (const auto& p : g_patches) {
        std::printf("  %-22s rva 0x%08llX  matches %zu  %s\n", p.name.c_str(),
            static_cast<unsigned long long>(p.rva), p.matches, p.status.c_str());
        if (!p.note.empty()) std::printf("  %-22s note: %s\n", "", p.note.c_str());

        // Ambiguous signatures still name their candidates so a fresh window
        // can be built by hand.
        if (p.matches > 1) {
            std::printf("  %-22s candidates:", "");
            const size_t shown = p.hits.size() < 6 ? p.hits.size() : 6;
            for (size_t i = 0; i < shown; ++i)
                std::printf(" 0x%llX", static_cast<unsigned long long>(p.hits[i]));
            if (p.hits.size() > shown) std::printf(" ...");
            std::printf("\n");
        }
    }
}

// ---- gameplay --------------------------------------------------------------

struct Target {
    bool found = false;
    wraith::Vec3 head{};
    float screenDistance = 1e9f;
};

Target pickTarget(const std::vector<wraith::Player>& players, const wraith::Camera& cam,
    uintptr_t me, float maxScreenDistance, float maxDistance, int myTeam)
{
    Target best{};
    const float cx = static_cast<float>(cam.width) * 0.5f;
    const float cy = static_cast<float>(cam.height) * 0.5f;

    for (const auto& p : players) {
        if (p.root == me || !p.hasHead) continue;
        if (g_set.teamCheck.load() && p.team != 0 && p.team == myTeam) continue;
        if (maxDistance > 0.f && p.distance > maxDistance) continue;

        float sx = 0.f, sy = 0.f;
        if (!wraith::worldToScreen(cam, p.head, sx, sy)) continue;

        const float dx = sx - cx;
        const float dy = sy - cy;
        const float dist = std::sqrt(dx * dx + dy * dy);
        if (dist > maxScreenDistance || dist >= best.screenDistance) continue;

        best.found = true;
        best.head = p.head;
        best.screenDistance = dist;
    }
    return best;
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

float wrapDegrees(float value)
{
    while (value > 180.f) value -= 360.f;
    while (value < -180.f) value += 360.f;
    return value;
}

void aimStep(wraith::Game& game, wraith::Camera cam, uintptr_t me,
    const std::vector<wraith::Player>& players)
{
    if (!g_set.aimbot.load() || !keyDown(g_set.aimKey.load())) return;

    cam.width = g_screenW.load();
    cam.height = g_screenH.load();
    if (!cam.valid || cam.width <= 0) return;

    const Target target = pickTarget(players, cam, me, g_set.aimFov.load(),
        g_set.maxDistance.load(), 0);
    if (!target.found) return;

    const wraith::Vec3 dir = wraith::normalize(target.head - cam.origin);
    const float desiredYaw = std::atan2(dir.x, dir.z) * 180.f / 3.14159265f;
    const float desiredPitch = -std::asin(dir.y) * 180.f / 3.14159265f;

    if (g_set.aimMethod.load() == 1) {
        const auto& offsets = game.offsets();
        if (game.writeAngle(offsets.writeYawChain, me, desiredYaw)
            && game.writeAngle(offsets.writePitchChain, me, desiredPitch)) {
            return;
        }
    }

    const float aspect = static_cast<float>(cam.width) / static_cast<float>(cam.height);
    const float tanHalfY = std::tan(cam.fovY * 0.5f * 3.14159265f / 180.f);
    const float tanHalfX = tanHalfY * aspect;
    const float smooth = g_set.aimSmooth.load() < 1.f ? 1.f : g_set.aimSmooth.load();

    const float px = std::tan(wrapDegrees(desiredYaw - cam.yaw) * 3.14159265f / 180.f)
        / tanHalfX * (static_cast<float>(cam.width) * 0.5f) / smooth;
    const float py = std::tan(wrapDegrees(desiredPitch - cam.pitch) * 3.14159265f / 180.f)
        / tanHalfY * (static_cast<float>(cam.height) * 0.5f) / smooth;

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

    if (pickTarget(players, cam, me, g_set.triggerRadius.load(),
            g_set.maxDistance.load(), 0).found) {
        click();
    }
}

void cheatLoop(wraith::Game& game)
{
    auto next = std::chrono::steady_clock::now();
    while (!g_stop.load()) {
        next += std::chrono::milliseconds(8);

        State st = readState(game);
        if (st.listOk) {
            {
                std::lock_guard<std::mutex> lock(g_snap.mtx);
                g_snap.state = st;
                g_snap.ready = true;
            }
            aimStep(game, st.camera, st.me, st.players);
            triggerStep(st.camera, st.me, st.players);
        }

        std::this_thread::sleep_until(next);
    }
}

// ---- rendering -------------------------------------------------------------

void drawEsp()
{
    if (!g_set.esp.load()) return;

    State st;
    {
        std::lock_guard<std::mutex> lock(g_snap.mtx);
        if (!g_snap.ready) return;
        st = g_snap.state;
    }

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    wraith::Camera cam = st.camera;
    cam.width = static_cast<int>(display.x);
    cam.height = static_cast<int>(display.y);
    if (!cam.valid || cam.width <= 0) return;

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const float cx = display.x * 0.5f;

    for (const auto& p : st.players) {
        if (p.root == st.me) continue;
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
            const float barX = hx - width * 0.5f - 6.f;
            draw->AddRectFilled(ImVec2(barX, hy), ImVec2(barX + 3.f, hy + height),
                IM_COL32(0, 0, 0, 170));
            draw->AddRectFilled(ImVec2(barX, hy + height * (1.f - hp / 100.f)),
                ImVec2(barX + 3.f, hy + height), IM_COL32(80, 220, 120, 235));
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

    ImGui::SetNextWindowSize(ImVec2(460, 440), ImGuiCond_FirstUseEver);
    ImGui::Begin("combat wraith", nullptr, ImGuiWindowFlags_NoCollapse);

    if (ImGui::BeginTabBar("tabs")) {
        if (ImGui::BeginTabItem("Visuals")) {
            bool esp = g_set.esp.load();
            if (ImGui::Checkbox("ESP", &esp)) g_set.esp = esp;
            bool box = g_set.box.load();
            if (ImGui::Checkbox("Boxes", &box)) g_set.box = box;
            bool hp = g_set.healthBar.load();
            if (ImGui::Checkbox("Health bars", &hp)) g_set.healthBar = hp;
            bool dist = g_set.distance.load();
            if (ImGui::Checkbox("Distance", &dist)) g_set.distance = dist;
            bool snap = g_set.snaplines.load();
            if (ImGui::Checkbox("Snaplines", &snap)) g_set.snaplines = snap;
            bool team = g_set.teamCheck.load();
            if (ImGui::Checkbox("Team filter", &team)) g_set.teamCheck = team;

            float maxDistance = g_set.maxDistance.load();
            if (ImGui::SliderFloat("Max distance", &maxDistance, 0.f, 1000.f, "%.0f"))
                g_set.maxDistance = maxDistance;
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Aimbot")) {
            bool aim = g_set.aimbot.load();
            if (ImGui::Checkbox("Aimbot", &aim)) g_set.aimbot = aim;
            bool trig = g_set.triggerbot.load();
            if (ImGui::Checkbox("Triggerbot", &trig)) g_set.triggerbot = trig;

            int method = g_set.aimMethod.load();
            if (ImGui::Combo("Method", &method, "Mouse\0Angle write\0")) g_set.aimMethod = method;

            float fov = g_set.aimFov.load();
            if (ImGui::SliderFloat("FOV px", &fov, 10.f, 600.f, "%.0f")) g_set.aimFov = fov;
            float smooth = g_set.aimSmooth.load();
            if (ImGui::SliderFloat("Smoothing", &smooth, 1.f, 30.f, "%.1f")) g_set.aimSmooth = smooth;
            float radius = g_set.triggerRadius.load();
            if (ImGui::SliderFloat("Trigger radius", &radius, 1.f, 40.f, "%.1f"))
                g_set.triggerRadius = radius;

            ImGui::TextDisabled("Hold the bound keys to aim / trigger");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Patches")) {
            for (auto& patch : g_patches) {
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
            if (g_patches.empty()) ImGui::TextDisabled("no patches in offsets.json");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Info")) {
            ImGui::Text("pid %lu", static_cast<unsigned long>(process.pid()));
            ImGui::Text("%ls base 0x%llX", process.moduleName().c_str(),
                static_cast<unsigned long long>(process.base()));
            ImGui::Text("static block 0x%llX", static_cast<unsigned long long>(game.staticBlock()));
            ImGui::Text("local player 0x%llX", static_cast<unsigned long long>(game.localPlayer()));
            {
                std::lock_guard<std::mutex> lock(g_snap.mtx);
                ImGui::Text("players %zu", g_snap.state.players.size());
            }
            ImGui::Separator();
            if (ImGui::Button("Quit")) quit = true;
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

// ---- entry -----------------------------------------------------------------

void printUsage()
{
    std::printf("combat-wraith [mode]\n");
    std::printf("  --verify        check every chain and exit\n");
    std::printf("  --dump          print the player list once\n");
    std::printf("  --dump-classes  walk reachable IL2CPP objects and report real offsets\n");
    std::printf("  --scan-patches  resolve the patch table against the live module\n");
    std::printf("  (no mode)       overlay + menu\n");
}

} // namespace

int main(int argc, char** argv)
{
    SetProcessDPIAware();

    bool verify = false, dump = false, classes = false, scanPatches = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--verify") == 0) verify = true;
        else if (std::strcmp(argv[i], "--dump") == 0) dump = true;
        else if (std::strcmp(argv[i], "--dump-classes") == 0) classes = true;
        else if (std::strcmp(argv[i], "--scan-patches") == 0) scanPatches = true;
        else { printUsage(); return 1; }
    }

    const std::string configPath = exeDir() + "offsets.json";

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
        std::printf("[bootstrap] PlayerRoot static block not found - refresh offsets.json\n");
        return 2;
    }
    std::printf("[bootstrap] static block 0x%llX\n", static_cast<unsigned long long>(game.staticBlock()));

    for (auto& patch : g_patches) resolvePatch(process, image, patch);

    const State state = readState(game);

    if (verify) {
        printState(state);
        printPatchTable();
        return state.listOk && !state.players.empty() ? 0 : 3;
    }

    if (dump) {
        printState(state);
        return 0;
    }

    if (classes) {
        dumpClasses(process, game, state);
        return 0;
    }

    if (scanPatches) {
        printPatchTable();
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
