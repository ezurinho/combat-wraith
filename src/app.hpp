#pragma once

#include "memory.hpp"
#include "settings.hpp"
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

// Current aimbot target root, 0 when nothing is locked. Read by the renderer.
extern std::atomic<uintptr_t> gAimTarget;

// 1.35.0: true while the aim key is held or latched and the aimbot is on.
// The FOV circle can follow it so it only shows while aiming.
extern std::atomic<bool> gAimActive;

// 1.63.0: the aim bone the aim loop is using this tick, so the marker, the
// aim line, the prediction dot and the trigger follow a bone cycle.
extern std::atomic<int> gAimBone;
// 1.64.0: bone blend state shared with the renderer. gAimBonePrev is the
// bone the aim is blending from (-1 when no blend) and gAimBoneBlend is the
// blend percent 0..100.
extern std::atomic<int> gAimBonePrev;
extern std::atomic<int> gAimBoneBlend;
// 1.65.0: raw mouse movement from the overlay window, for mouse blend. The
// counters only grow; the aim loop compares them with the steps it sent.
extern std::atomic<long long> gRawMouseDx;
extern std::atomic<long long> gRawMouseDy;

// True when the camera basis came from the game matrix instead of a transform.
extern std::atomic<bool> gCameraMatrix;

// Set while the menu is open so input never leaks into aim or trigger.
extern std::atomic<bool> gMenuOpen;

// Set while panic hide is on: the overlay draws nothing and aim and trigger
// stay off until the panic key is pressed again.
extern std::atomic<bool> gPanic;

extern Settings gSet;

// 1.67.0: session stats counters. Hits and damage come from health drops,
// downs from a drop to zero, locks from a new aim lock and shots from the
// trigger. The renderer draws them in the chosen corner.
extern std::atomic<int> gSessionHits;
extern std::atomic<int> gSessionDamage;
extern std::atomic<int> gSessionDowns;
extern std::atomic<int> gSessionLocks;
extern std::atomic<int> gSessionShots;
extern std::atomic<double> gSessionStart;
void resetSessionStats();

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

// A match is visible when the resolved list has a player or the raw list has
// at least two roots. The raw count covers a fresh install whose transform
// offsets are not calibrated yet.
inline bool matchVisible(std::size_t players, std::size_t roots)
{
    return players > 0 || roots >= 2;
}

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

// `report` lists values clamped to the menu range; `ignored` lists keys the
// loader skipped because their type is wrong. A wrong type keeps the current
// value, so a check that only read `report` used to call such a file clean.
void loadSettings(const nlohmann::json& j, std::string* report = nullptr,
    std::string* ignored = nullptr);
// One line per key under `settings` that this build does not read.
std::string unknownSettingKeys(const nlohmann::json& j);
bool saveSettings(const std::string& path);
// Export the current settings as a portable JSON document, and import one
// back with the same validation and clamping the loader uses. Both return a
// short status line the config page can show as-is.
bool exportSettingsToFile(const std::string& path, std::string& status);
bool importSettingsFromFile(const std::string& path, std::string& status);
// 1.51.0: the same export and import as text, for the clipboard buttons.
bool exportSettingsText(std::string& out, std::string& status);
bool importSettingsText(const std::string& text, std::string& status);
// 1.52.0: read settings.json again while the app runs, for the reload button.
bool reloadSettingsFromFile(const std::string& path, std::string& status);

// Two actions on one key do both at once: opening the menu while aiming, or
// aiming while the trigger fires. Return one line per pair, or an empty string.
// overlayKey and panicKey are optional so an older caller still compiles;
// 0 means unset. 1.50.0: the five feature keys join the same check.
std::string keyConflictReport(int menuKey, int aimKey, int triggerKey,
    int overlayKey = 0, int panicKey = 0, int blockKey = 0, int espKey = 0,
    int aimbotKey = 0, int triggerbotKey = 0, int radarKey = 0, int crosshairKey = 0,
    int profileKey = 0, int aimKey2 = 0, int precisionKey = 0, int triggerKey2 = 0,
    int resetKey = 0);
// 0 legit, 1 semi-rage, 2 rage: rewrites the aim/trigger/ESP sliders in one go
// and saves them straight away. -1 means the sliders match no preset.
void applyPreset(int preset);
// 1.38.0: reset every setting to its default. The simple / advanced view
// mode stays, so the menu does not jump away from the info page.
void resetSettings();
// 1.39.0: named profiles stored in settings.json under "profiles". A name is
// 1..16 characters: letters, digits, space, dash or underscore.
std::string cleanProfileName(const std::string& raw);
std::vector<std::string> profileNames(const std::string& path);
// 1.53.0: the profile after `current` in the sorted list, wrapping at the end.
// An unknown or empty name starts at the first profile.
std::string nextProfileName(const std::vector<std::string>& names,
    const std::string& current);
bool saveProfile(const std::string& path, const std::string& name);
bool loadProfile(const std::string& path, const std::string& name);
bool deleteProfile(const std::string& path, const std::string& name);
// 1.55.0: rename or copy a saved profile. The old name must exist and the new
// name must be free; a rename also moves the default profile to the new name.
bool renameProfile(const std::string& path, const std::string& oldName,
    const std::string& newName);
bool duplicateProfile(const std::string& path, const std::string& oldName,
    const std::string& newName);
// 1.49.0: the default profile, stored in settings.json under "default_profile".
// toggleDefaultProfile returns 1 when the profile is now the default, 0 when
// the default is cleared and -1 when the file could not be written.
// applyDefaultProfile loads the default at start and returns true when it did.
std::string defaultProfileName(const std::string& path);
int toggleDefaultProfile(const std::string& path, const std::string& name);
bool applyDefaultProfile(const std::string& path);
// 1.45.0: pinned rows on the search page, stored in settings.json under
// "favorites" as a list of row names. toggleFavorite returns 1 when the row
// is now pinned, 0 when it is unpinned and -1 when the file could not be
// written.
std::vector<std::string> favoriteNames(const std::string& path);
int toggleFavorite(const std::string& path, const std::string& name);
int detectPreset();
// Why the sliders match no preset, in one short phrase; empty when they do.
std::string presetCustomReason();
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
// 1.43.0: search text the shot mode types into the search page once.
extern std::string gMenuQuery;

// The patch line names the real table size: a custom offsets.json can hold
// three or six patches, and the old text always said "/4".
inline std::string patchProgressText(std::size_t applied, std::size_t total)
{
    return "patches " + std::to_string(applied) + "/" + std::to_string(total);
}

void drawHud(size_t players, size_t roots, bool cameraValid, size_t patchesApplied,
    size_t patchesTotal);
// 1.52.0: small brand line on screen: name, version, and optional fps and
// local time. Drawn at the top or bottom centre.
void drawWatermark();
// 1.55.0: compass strip at the top centre with the main directions and a
// mark for every shown enemy.
void drawCompass();
// 1.56.0: small target pill near the crosshair with distance and health.
void drawTargetHud();
// 1.57.0: short feed of recent events in a screen corner.
void drawEventLog();
// 1.62.0: trigger mark: the trigger target in green when the trigger sees it.
void drawTriggerMark();
// 1.67.0: hit marker, damage numbers and session stats.
void drawHitFeedback();
// 1.68.0: drop the health map, the short lived feedback entries and the low
// hp latch, so a hidden overlay never fires stale hits when it comes back.
void clearHitFeedback();
// 1.68.0: low hp alert: edge frame and a low hp pill when the local player
// health is at or below the mark.
void drawAlerts();
// 1.65.0: active list: the enabled features in a screen corner.
void drawActiveList();
void pushEventLog(const std::string& text);
// 1.53.0: short line near the bottom of the overlay, e.g. "profile main".
void pushOverlayToast(const std::string& text);

// Name of the profile the current sliders match, or "custom".
const char* presetName(int preset);
void drawEsp();
void drawRadar();
// Custom crosshair at the centre of the overlay (style, size, gap, colour).
void drawCrosshair();
// Highlight clips: sample the shared snapshot once per second into the
// 30-second ring, and write clips/highlight-<timestamp>.json on F9 or from
// the config page button. Both return the status line the toast shows.
void highlightTick();
std::string saveHighlightClip();
void drawMenu(wraith::Process& process, wraith::Game& game, const std::string& configPath,
    bool& menuOpen, bool& quit);
// 1.50.0: true while the menu waits for a key press, so a feature key never
// flips a switch while it is being bound.
bool keyCaptureActive();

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
