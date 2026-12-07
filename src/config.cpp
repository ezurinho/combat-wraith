#include "app.hpp"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <fstream>

namespace app {

std::atomic<bool> gStop{ false };
std::atomic<int> gScreenWidth{ 0 };
std::atomic<int> gScreenHeight{ 0 };
std::atomic<uintptr_t> gAimTarget{ 0 };
std::atomic<bool> gCameraMatrix{ false };
std::atomic<bool> gMenuOpen{ false };

Settings gSet;
Snapshot gSnapshot;
std::vector<Patch> gPatches;

// ---- util ------------------------------------------------------------------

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

namespace {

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

} // namespace

// ---- settings --------------------------------------------------------------

void loadSettings(const nlohmann::json& j)
{
    if (!j.contains("settings")) return;
    const auto& s = j["settings"];
    gSet.menuKey = jsonInt(s, "menu_key", gSet.menuKey.load());
    gSet.aimKey = jsonInt(s, "aim_key", gSet.aimKey.load());
    gSet.triggerKey = jsonInt(s, "trigger_key", gSet.triggerKey.load());
    gSet.esp = jsonBool(s, "esp_enabled", gSet.esp);
    gSet.box = jsonBool(s, "box", gSet.box);
    gSet.healthBar = jsonBool(s, "health_bar", gSet.healthBar);
    gSet.distance = jsonBool(s, "distance", gSet.distance);
    gSet.snaplines = jsonBool(s, "snaplines", gSet.snaplines);
    gSet.teamCheck = jsonBool(s, "team_check", gSet.teamCheck);
    gSet.aimbot = jsonBool(s, "aimbot", gSet.aimbot);
    gSet.aimMethod = jsonInt(s, "aimbot_method", gSet.aimMethod.load());
    gSet.aimFov = jsonFloat(s, "aim_fov", gSet.aimFov);
    gSet.aimSmooth = jsonFloat(s, "aim_smooth", gSet.aimSmooth);
    gSet.maxDistance = jsonFloat(s, "max_distance", gSet.maxDistance);
    gSet.triggerbot = jsonBool(s, "triggerbot", gSet.triggerbot);
    gSet.triggerRadius = jsonFloat(s, "trigger_radius", gSet.triggerRadius);
    gSet.radar = jsonBool(s, "radar", gSet.radar);
    gSet.radarSize = jsonFloat(s, "radar_size", gSet.radarSize);
    gSet.radarRange = jsonFloat(s, "radar_range", gSet.radarRange);
    gSet.radarCone = jsonBool(s, "radar_cone", gSet.radarCone);
    gSet.fovCircle = jsonBool(s, "fov_circle", gSet.fovCircle);
    gSet.triggerDelay = jsonInt(s, "trigger_delay_ms", gSet.triggerDelay.load());
    gSet.hud = jsonBool(s, "hud", gSet.hud);
}

bool saveSettings(const std::string& path)
{
    // Settings live beside offsets.json, not inside it: extracting a release
    // over the folder must not take the user's keys and sliders with it. A
    // missing file is the first save, not an error.
    nlohmann::json j = nlohmann::json::object();
    std::ifstream in(path);
    if (in) {
        try {
            in >> j;
        } catch (const std::exception&) {
            return false;
        }
    }

    j["settings"] = {
        { "menu_key", gSet.menuKey.load() },
        { "aim_key", gSet.aimKey.load() },
        { "trigger_key", gSet.triggerKey.load() },
        { "esp_enabled", gSet.esp.load() },
        { "box", gSet.box.load() },
        { "health_bar", gSet.healthBar.load() },
        { "distance", gSet.distance.load() },
        { "snaplines", gSet.snaplines.load() },
        { "team_check", gSet.teamCheck.load() },
        { "aimbot", gSet.aimbot.load() },
        { "aimbot_method", gSet.aimMethod.load() },
        { "aim_fov", gSet.aimFov.load() },
        { "aim_smooth", gSet.aimSmooth.load() },
        { "max_distance", gSet.maxDistance.load() },
        { "triggerbot", gSet.triggerbot.load() },
        { "trigger_radius", gSet.triggerRadius.load() },
        { "radar", gSet.radar.load() },
        { "radar_size", gSet.radarSize.load() },
        { "radar_range", gSet.radarRange.load() },
        { "radar_cone", gSet.radarCone.load() },
        { "fov_circle", gSet.fovCircle.load() },
        { "trigger_delay_ms", gSet.triggerDelay.load() },
        { "hud", gSet.hud.load() }
    };

    std::ofstream out(path);
    if (!out) return false;
    out << j.dump(2);
    return true;
}

// ---- presets ---------------------------------------------------------------

// Three starting points, not magic: each one only moves the sliders that exist
// today. "Legit" keeps the aim slow and the ESP lean, "rage" spends everything.
void applyPreset(int preset)
{
    gSet.esp = true;
    gSet.box = true;
    gSet.teamCheck = preset != 2;

    switch (preset) {
    case 0: // legit
        gSet.aimbot = true;
        gSet.aimMethod = 0;
        gSet.aimFov = 90.f;
        gSet.aimSmooth = 14.f;
        gSet.fovCircle = false;
        gSet.triggerbot = false;
        gSet.triggerDelay = 200;
        gSet.triggerRadius = 2.5f;
        gSet.healthBar = false;
        gSet.distance = true;
        gSet.snaplines = false;
        gSet.maxDistance = 250.f;
        gSet.radar = true;
        gSet.radarRange = 60.f;
        gSet.radarCone = true;
        break;
    case 1: // semi-rage
        gSet.aimbot = true;
        gSet.aimMethod = 0;
        gSet.aimFov = 200.f;
        gSet.aimSmooth = 6.f;
        gSet.fovCircle = true;
        gSet.triggerbot = true;
        gSet.triggerDelay = 80;
        gSet.triggerRadius = 4.f;
        gSet.healthBar = true;
        gSet.distance = true;
        gSet.snaplines = false;
        gSet.maxDistance = 400.f;
        gSet.radar = true;
        gSet.radarRange = 120.f;
        gSet.radarCone = true;
        break;
    default: // rage
        gSet.aimbot = true;
        gSet.aimMethod = 0;
        gSet.aimFov = 420.f;
        gSet.aimSmooth = 1.5f;
        gSet.fovCircle = true;
        gSet.triggerbot = true;
        gSet.triggerDelay = 0;
        gSet.triggerRadius = 8.f;
        gSet.healthBar = true;
        gSet.distance = true;
        gSet.snaplines = true;
        gSet.maxDistance = 1000.f;
        gSet.radar = true;
        gSet.radarRange = 200.f;
        gSet.radarCone = true;
        break;
    }

    // A preset is just a batch of ordinary settings, so saving here is enough for
    // the next launch to come back on the same profile.
    saveSettings(exeDir() + "settings.json");
}

int detectPreset()
{
    // Not "near": windef.h leaves that as an empty macro.
    const auto closeTo = [](float a, float b) { return std::fabs(a - b) < 0.01f; };

    if (!gSet.esp.load() || !gSet.box.load() || !gSet.aimbot.load()) return -1;

    const float fov = gSet.aimFov.load();
    const float smooth = gSet.aimSmooth.load();
    const float radius = gSet.triggerRadius.load();
    const int delay = gSet.triggerDelay.load();
    const bool trigger = gSet.triggerbot.load();
    const bool health = gSet.healthBar.load();
    const bool snaplines = gSet.snaplines.load();
    const float distance = gSet.maxDistance.load();
    const float radarRange = gSet.radarRange.load();

    if (!trigger && closeTo(fov, 90.f) && closeTo(smooth, 14.f) && delay == 200 && closeTo(radius, 2.5f)
        && !health && !snaplines && gSet.distance.load() && closeTo(distance, 250.f)
        && closeTo(radarRange, 60.f) && gSet.teamCheck.load())
        return 0;

    if (trigger && closeTo(fov, 200.f) && closeTo(smooth, 6.f) && delay == 80 && closeTo(radius, 4.f)
        && health && !snaplines && gSet.distance.load() && closeTo(distance, 400.f)
        && closeTo(radarRange, 120.f) && gSet.teamCheck.load() && gSet.fovCircle.load())
        return 1;

    if (trigger && closeTo(fov, 420.f) && closeTo(smooth, 1.5f) && delay == 0 && closeTo(radius, 8.f)
        && health && snaplines && gSet.distance.load() && closeTo(distance, 1000.f)
        && closeTo(radarRange, 200.f) && !gSet.teamCheck.load() && gSet.fovCircle.load())
        return 2;

    return -1;
}

// ---- patches ---------------------------------------------------------------

bool loadPatches(const nlohmann::json& j)
{
    gPatches.clear();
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
        gPatches.push_back(std::move(p));
    }
    return !gPatches.empty();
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
        if (!process.enableWrite()) {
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
    if (!process.enableWrite()) {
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

} // namespace app
