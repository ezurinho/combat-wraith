#pragma once

#include "memory.hpp"
#include "sdk.hpp"

#include <nlohmann/json.hpp>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace app {

extern std::atomic<bool> gStop;
extern std::atomic<int> gScreenWidth;
extern std::atomic<int> gScreenHeight;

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
    std::atomic<bool> radar{ true };
    std::atomic<float> radarSize{ 160.f };
    std::atomic<float> radarRange{ 120.f };
    std::atomic<bool> radarCone{ true };
    std::atomic<bool> hud{ true };
    std::atomic<bool> fovCircle{ true };
    std::atomic<int> triggerDelay{ 120 };
};

// Current aimbot target root, 0 when nothing is locked. Read by the renderer.
extern std::atomic<uintptr_t> gAimTarget;

// True when the camera basis came from the game matrix instead of a transform.
extern std::atomic<bool> gCameraMatrix;

// Set while the menu is open so input never leaks into aim or trigger.
extern std::atomic<bool> gMenuOpen;

extern Settings gSet;

// ---- game state ------------------------------------------------------------

struct State {
    std::vector<wraith::Player> players;
    wraith::Camera camera{};
    uintptr_t me = 0;
    size_t roots = 0; // raw all_players entries before the transform filter
    bool listOk = false;
    uintptr_t listPtr = 0;
    int32_t listSize = -1;
};

struct Snapshot {
    std::mutex mtx;
    State state;
    bool ready = false;
};

extern Snapshot gSnapshot;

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

extern std::vector<Patch> gPatches;

// ---- util ------------------------------------------------------------------

std::string toNarrow(const std::wstring& wide);
std::string exeDir();
std::wstring widen(const std::string& text);
bool keyDown(int vk);

// ---- config ----------------------------------------------------------------

void loadSettings(const nlohmann::json& j);
bool saveSettings(const std::string& path);
// 0 legit, 1 semi-rage, 2 rage: rewrites the aim/trigger/ESP sliders in one go
// and saves them straight away. -1 means the sliders match no preset.
void applyPreset(int preset);
int detectPreset();
bool loadPatches(const nlohmann::json& j);
bool resolvePatch(wraith::Process& process, const std::vector<uint8_t>& image, Patch& patch);
bool applyPatch(wraith::Process& process, Patch& patch, bool enable);

// ---- gameplay --------------------------------------------------------------

State readState(wraith::Game& game);
void cheatLoop(wraith::Game& game);
void aimStep(wraith::Game& game, wraith::Camera cam, uintptr_t me,
    const std::vector<wraith::Player>& players);
void triggerStep(wraith::Camera cam, uintptr_t me,
    const std::vector<wraith::Player>& players);

// ---- render ----------------------------------------------------------------

// Menu page the overlay opens on. The shot mode sets it before rendering.
extern int gMenuPage;

void drawHud(size_t players, size_t roots, bool cameraValid, size_t patchesApplied);
void drawEsp();
void drawRadar();
void drawMenu(wraith::Process& process, wraith::Game& game, const std::string& configPath,
    bool& menuOpen, bool& quit);

// ---- modes -----------------------------------------------------------------

void printState(const State& state);
void dumpClasses(wraith::Process& process, wraith::Game& game, const State& state);
void printPatchTable();
void printCalibration(const wraith::Calibration& cal, const wraith::Offsets& cfg);
bool writeCalibration(const std::string& path, const wraith::Calibration& cal);
void printWidened(const std::vector<uint8_t>& image, const Patch& patch);
void printUsage();
// Renders the menu offscreen to a PNG without the game. Used by --shot and by
// the visual check in CI.
bool renderShot(const std::string& path, int page, int width, int height);
bool runTrace(wraith::Process& process, wraith::Game& game, double seconds,
    const std::string& outPath, bool waitForMatch);

} // namespace app
