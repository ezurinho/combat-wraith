#include "aim_curve.hpp"
#include "agent.hpp"
#include "app.hpp"
#include "eventlog.hpp"
#include "feedback.hpp"
#include "flags.hpp"
#include "offsets_default_embedded.hpp"
#include "overlay.hpp"
#include "panic.hpp"
#include "replay.hpp"
#include "update.hpp"

#include <imgui.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>
#include <vector>

namespace {

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif


using wraith::cli::Flags;
using wraith::cli::parseFlags;

// A double-click on a console build gives the process a console of its own and
// that window flashes for a moment before the overlay appears. When this is the
// only process on that console (and output is not redirected) the window is
// hidden at once; a shell keeps its console because its count is above one.
void hideOwnConsoleIfSole()
{
    HWND console = GetConsoleWindow();
    if (!console) return;
    DWORD pids[2] = {0, 0};
    const DWORD count = GetConsoleProcessList(pids, 2);
    if (count != 1) return;
    ShowWindow(console, SW_HIDE);
}

std::string localDataDir()
{
    char buffer[MAX_PATH] = {0};
    const DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", buffer, MAX_PATH);
    std::string dir = (n > 0 && n < MAX_PATH) ? (std::string(buffer) + "\\combat-wraith") : app::exeDir();
    CreateDirectoryA(dir.c_str(), nullptr);
    return dir;
}

// Startup crashes used to leave nothing behind: the console closed and the
// user saw only a flash. Every unhandled exception now appends one line with
// the code and address to %LOCALAPPDATA%\combat-wraith\crash.log.
LONG WINAPI crashFilter(EXCEPTION_POINTERS* info)
{
    char line[512] = {0};
    const DWORD code = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionCode : 0;
    const void* where = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionAddress : nullptr;
    std::snprintf(line, sizeof(line), "crash version=%s code=0x%08lX address=%p\n",
        WRAITH_VERSION, static_cast<unsigned long>(code), where);
    const std::string path = localDataDir() + "\\crash.log";
    FILE* f = std::fopen(path.c_str(), "a");
    if (f) { std::fputs(line, f); std::fclose(f); }
    return EXCEPTION_EXECUTE_HANDLER;
}

void installCrashFilter() { SetUnhandledExceptionFilter(crashFilter); }

void appendLog(const std::string& name, const std::string& line)
{
    const std::string path = localDataDir() + "\\" + name;
    FILE* f = std::fopen(path.c_str(), "a");
    if (f) { std::fputs(line.c_str(), f); std::fclose(f); }
}

// Every launch writes its startup steps to startup.log. A double-click has no
// visible console, so a start that fails (or exits for any reason) has to
// leave a trace on disk that says how far it got.
void startupLog(const std::string& line)
{
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char stamp[40];
    std::snprintf(stamp, sizeof(stamp), "%04u-%02u-%02u %02u:%02u:%02u ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    appendLog("startup.log", std::string(stamp) + line + "\n");
}

// --selftest walks the startup path without a game and without an overlay
// window, so a broken install can be checked from any shell.
int runSelftest(const std::string& exeDir, const std::string& module, const std::string& settingsPath)
{
    std::string report;
    report += "selftest combat-wraith " WRAITH_VERSION "\n";
    report += "exe_dir " + exeDir + "\n";
    report += "offsets_module " + module + "\n";
    report += "settings_file " + settingsPath + "\n";
    const std::string offsetsFile = exeDir + "offsets.json";
    std::ifstream off(offsetsFile);
    report += std::string("offsets_json ") + (off ? "readable\n" : "missing\n");
    std::ifstream set(settingsPath);
    report += std::string("settings_json ") + (set ? "readable\n" : "defaults\n");
    // A probe write next to the exe proves calibration and settings can be saved.
    const std::string probe = exeDir + "selftest.tmp";
    bool writable = false;
    {
        std::ofstream out(probe, std::ios::binary);
        if (out) { out << "ok"; out.close(); writable = true; std::remove(probe.c_str()); }
    }
    report += std::string("exe_dir_writable ") + (writable ? "yes\n" : "no\n");
    {
        wraith::Offsets embedded;
        std::string embeddedError;
        report += std::string("embedded_offsets ") +
            (embedded.loadFromString(wraith::kEmbeddedOffsetsJson, embeddedError) ? "readable\n" : ("bad: " + embeddedError + "\n"));
    }
    report += "crash_log " + localDataDir() + "\\crash.log\n";
    report += "ok\n";
    appendLog("selftest.log", report);
    return 0;
}

// Holds the process until a match is actually running, so a calibration or a
// dump never records the menu's profile object.
bool waitForMatch(wraith::Game& game, double maxSeconds)
{
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    int announced = -1;
    std::printf("[wait] looking for a match (up to %.0f min)...\n", maxSeconds / 60.0);

    for (;;) {
        // The resolved player list stays empty until the transform offsets are
        // calibrated, which is exactly what a prepare run is here to fix. Match
        // detection therefore watches the raw all_players entries.
        const app::State st = app::readState(game);
        if (app::matchVisible(st.players.size(), st.roots)) {
            std::printf("[wait] match found: %zu players, %zu raw roots\n",
                st.players.size(), st.roots);
            return true;
        }

        const double elapsed = std::chrono::duration<double>(clock::now() - start).count();
        if (elapsed >= maxSeconds) {
            std::printf("[wait] no match after %.0fs\n", elapsed);
            return false;
        }

        const int slot = static_cast<int>(elapsed / 10.0);
        if (slot != announced) {
            announced = slot;
            std::printf("[wait] %.0fs - out of match, list 0x%llX size %d roots %zu players %zu\n",
                elapsed, static_cast<unsigned long long>(st.listPtr), st.listSize, st.roots,
                st.players.size());
        }
        Sleep(500);
    }
}

bool loadConfig(const std::string& path, nlohmann::json& out)
{
    std::ifstream in(path);
    if (!in) return false;
    try {
        in >> out;
    } catch (const std::exception&) {
        std::printf("[config] %s is not valid JSON; fix or delete it and run again.\n",
            path.c_str());
        return false;
    }
    return true;
}

LRESULT CALLBACK testWindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_PAINT) {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(hwnd, &paint);
        RECT r{};
        GetClientRect(hwnd, &r);
        HBRUSH brush = CreateSolidBrush(RGB(24, 33, 48));
        FillRect(dc, &r, brush);
        DeleteObject(brush);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(230, 236, 248));
        const wchar_t* label = L"overlay test window";
        DrawTextW(dc, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(hwnd, &paint);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void drawTestTargets()
{
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 1.f || display.y <= 1.f) return;
    struct Target { float x; float y; const char* label; };
    const Target targets[] = {
        {display.x * 0.18f, display.y * 0.30f, "target 1"},
        {display.x * 0.68f, display.y * 0.58f, "target 2"},
    };
    for (const Target& target : targets) {
        const ImVec2 top(target.x, target.y);
        const ImVec2 bottom(target.x + 110.f, target.y + 150.f);
        draw->AddRect(top, bottom, IM_COL32(230, 236, 248, 255), 2.f, 0, 2.f);
        draw->AddText(ImVec2(top.x, top.y - 20.f), IM_COL32(255, 176, 32, 255),
            target.label);
    }
    const ImVec2 centre(display.x * 0.5f, display.y * 0.5f);
    draw->AddCircle(centre, 7.f, IM_COL32(230, 236, 248, 200), 24, 1.5f);
    draw->AddLine(ImVec2(centre.x - 14.f, centre.y), ImVec2(centre.x + 14.f, centre.y),
        IM_COL32(230, 236, 248, 200), 1.5f);
    draw->AddLine(ImVec2(centre.x, centre.y - 14.f), ImVec2(centre.x, centre.y + 14.f),
        IM_COL32(230, 236, 248, 200), 1.5f);
}

HWND createTestWindow()
{
    const wchar_t* cls = L"UnityTestOverlay";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &testWindowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = cls;
    RegisterClassExW(&wc);
    const int width = GetSystemMetrics(SM_CXSCREEN);
    const int height = GetSystemMetrics(SM_CYSCREEN);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, cls, L"overlay test", WS_POPUP | WS_VISIBLE,
        0, 0, width, height, nullptr, nullptr, wc.hInstance, nullptr);
    if (hwnd) {
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
    }
    return hwnd;
}

int runOverlay(wraith::Process& process, wraith::Game& game, const std::string& settingsPath,
    bool startWithMenu, bool capturable, bool solid, bool preview = false, bool testTarget = false)
{
    wraith::Overlay overlay;
    const bool ready = preview ? overlay.initPreview(capturable)
        : (testTarget ? overlay.init(GetCurrentProcessId(), capturable, solid)
            : overlay.init(process.pid(), capturable, solid));
    if (!ready) {
        std::printf("[overlay] init failed\n");
        startupLog(std::string("fatal: overlay init failed (") + (preview ? "preview" : "overlay") + ")");
        return 1;
    }
    startupLog(preview ? "overlay preview ready" : "overlay ready");
    const unsigned long attachedPid = testTarget
        ? static_cast<unsigned long>(GetCurrentProcessId())
        : static_cast<unsigned long>(process.pid());
    std::printf("[overlay] window 0x%llX attached to pid %lu\n",
        static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(overlay.hwnd())),
        attachedPid);

    const bool idle = preview || testTarget;
    std::thread worker;
    if (!idle) worker = std::thread(app::cheatLoop, std::ref(game));

    bool menuOpen = startWithMenu;
    bool quit = false;
    bool menuWasDown = false;
    bool menuWasOpen = startWithMenu;
    // The overlay toggle key hides the boxes, the radar and the HUD without
    // closing the window, so one key press gets the screen clear while the
    // menu key still brings the panel back.
    bool overlayHidden = false;
    bool overlayWasDown = false;
    // Panic hide: one press hides the window, closes the menu and stops aim
    // and trigger. The next press brings the overlay back the way it was.
    wraith::panic::State panic;
    bool panicWasDown = false;
    bool clipWasDown = false;
    // 1.50.0: feature toggle keys. A press flips the matching switch.
    bool espKeyWasDown = false;
    bool aimbotKeyWasDown = false;
    bool triggerbotKeyWasDown = false;
    bool radarKeyWasDown = false;
    bool crosshairKeyWasDown = false;
    // 1.53.0: profile key. A press loads the next saved profile.
    bool profileWasDown = false;
    // 1.68.0: reset key. A press clears the session stats.
    bool resetWasDown = false;
    std::string profileCycle;
    // 1.57.0: last aim target root, so a new lock adds one event log line.
    uintptr_t lastAimTarget = 0;
    HWND lastForeground = GetForegroundWindow();
    overlay.setInteractive(menuOpen);

    while (!quit && !app::gStop.load() && overlay.running()
        && !wraith::update::exitRequested()) {
        if (!overlay.beginFrame()) break;

        // Automatic release check: the startup lookup ran before this loop;
        // after that the overlay asks every ten minutes and when its own
        // window comes back to the foreground. A different window taking the
        // focus is not a reason to ask GitHub.
        const HWND foreground = GetForegroundWindow();
        DWORD foregroundPid = 0;
        if (foreground) GetWindowThreadProcessId(foreground, &foregroundPid);
        bool overlayFocused = false;
        if (foreground != lastForeground) {
            overlayFocused = foregroundPid == GetCurrentProcessId();
            lastForeground = foreground;
        }
        // 1.65.0: hide unfocused. The overlay hides while the game window is
        // not in front, so an alt-tab never leaves the boxes over other apps.
        const bool gameFocused = process.pid() != 0 && foregroundPid == process.pid();
        wraith::update::autoTick(WRAITH_VERSION, overlayFocused);

        // F9 saves a highlight clip of the last 30 seconds of match state.
        const bool clipDown = app::keyDown(VK_F9);
        if (clipDown && !clipWasDown) app::saveHighlightClip();
        clipWasDown = clipDown;
        app::highlightTick();

        const bool menuDown = app::keyDown(app::gSet.menuKey.load());
        const bool nextMenu = wraith::menuNext(app::gSet.menuHold.load(), menuDown,
            menuWasDown, menuOpen);
        if (nextMenu != menuOpen) {
            menuOpen = nextMenu;
            overlay.setInteractive(menuOpen);
        }
        menuWasDown = menuDown;

        const bool overlayDown = app::keyDown(app::gSet.overlayKey.load());
        if (overlayDown && !overlayWasDown) {
            overlayHidden = !overlayHidden;
            app::pushEventLog(overlayHidden ? "overlay hidden" : "overlay shown");
        }
        overlayWasDown = overlayDown;

        const bool panicDown = app::keyDown(app::gSet.panicKey.load());
        if (panicDown && !panicWasDown) {
            if (wraith::panic::press(panic, overlayHidden)) {
                menuOpen = false;
                overlay.setInteractive(false);
                overlay.setVisible(false);
                app::pushEventLog("panic on");
            } else {
                overlayHidden = panic.overlayHiddenBefore;
                overlay.setVisible(true);
                app::pushEventLog("panic off");
            }
        }
        panicWasDown = panicDown;
        app::gPanic = wraith::panic::blocksInput(panic);
        // 1.54.0: stream proof follows its switch while the overlay runs.
        overlay.setCaptureSafe(app::gSet.streamProof.load());

        // 1.50.0: feature keys flip their switch on press. A key capture or
        // panic hide skips them, so a bind never flips a switch by accident.
        // 1.51.0: hold mode keeps a switch on only while its key is down.
        {
            const bool keysBlocked = app::keyCaptureActive() || app::gPanic.load();
            const bool hold = app::gSet.featureKeysHold.load();
            const auto flipKey = [&](int vk, std::atomic<bool>& flag, bool& wasDown,
                                  const char* name) {
                const bool down = vk > 0 && app::keyDown(vk);
                const bool before = flag.load();
                if (!keysBlocked && vk > 0)
                    flag = wraith::featureKeyNext(hold, down, wasDown, before);
                wasDown = down;
                if (flag.load() != before)
                    app::pushEventLog(wraith::eventLogToggle(name, flag.load()));
            };
            flipKey(app::gSet.espKey.load(), app::gSet.esp, espKeyWasDown, "esp");
            flipKey(app::gSet.aimbotKey.load(), app::gSet.aimbot, aimbotKeyWasDown, "aimbot");
            flipKey(app::gSet.triggerbotKey.load(), app::gSet.triggerbot, triggerbotKeyWasDown,
                "triggerbot");
            flipKey(app::gSet.radarKey.load(), app::gSet.radar, radarKeyWasDown, "radar");
            flipKey(app::gSet.crosshairKey.load(), app::gSet.crosshair, crosshairKeyWasDown,
                "crosshair");
        }

        // 1.53.0: profile key. A press loads the next saved profile and shows
        // its name in the overlay toast. A key capture or panic skips it.
        {
            const int profileVk = app::gSet.profileKey.load();
            const bool profileDown = profileVk > 0 && app::keyDown(profileVk);
            if (profileDown && !profileWasDown && !app::keyCaptureActive()
                && !app::gPanic.load()) {
                const std::vector<std::string> names = app::profileNames(settingsPath);
                if (names.empty()) {
                    app::pushOverlayToast("no saved profiles");
                } else {
                    const std::string start = profileCycle.empty()
                        ? app::defaultProfileName(settingsPath) : profileCycle;
                    const std::string next = app::nextProfileName(names, start);
                    if (!next.empty() && app::loadProfile(settingsPath, next)) {
                        profileCycle = next;
                        app::pushOverlayToast("profile " + next);
                        app::pushEventLog("profile " + next);
                    } else {
                        app::pushOverlayToast("profile load failed");
                    }
                }
            }
            profileWasDown = profileDown;
        }

        // 1.68.0: reset key. A press clears the session stats and names it
        // in the toast and the event log. A key capture or panic skips it.
        {
            const int resetVk = app::gSet.resetKey.load();
            const bool resetDown = resetVk > 0 && app::keyDown(resetVk);
            if (wraith::resetKeyPressed(resetVk, resetDown, resetWasDown)
                && !app::keyCaptureActive() && !app::gPanic.load()) {
                app::resetSessionStats();
                app::pushOverlayToast("session stats reset");
                app::pushEventLog("stats reset");
            }
            resetWasDown = resetDown;
        }

        // The game hides its cursor, so the menu draws its own and input stops
        // reaching the aim and trigger paths while it is open.
        ImGui::GetIO().MouseDrawCursor = menuOpen;
        app::gMenuOpen = menuOpen;

        const ImVec2 display = ImGui::GetIO().DisplaySize;
        app::gScreenWidth = static_cast<int>(display.x);
        app::gScreenHeight = static_cast<int>(display.y);

        size_t playerCount = 0;
        size_t rootCount = 0;
        bool cameraValid = false;
        size_t patchesApplied = 0;
        {
            std::lock_guard<std::mutex> lock(app::gSnapshot.mtx);
            playerCount = app::gSnapshot.state.players.size();
            rootCount = app::gSnapshot.state.roots;
            cameraValid = app::gSnapshot.state.camera.valid;
        }
        for (const auto& patch : app::gPatches) if (patch.state == 1) ++patchesApplied;

        const bool hideUnfocused = app::gSet.hideUnfocused.load() && !preview && !testTarget
            && process.pid() != 0 && !gameFocused;
        const bool drawHidden = wraith::panic::hidesDraw(panic, overlayHidden) || hideUnfocused;
        // 1.57.0: a new aim lock adds one event log line with its distance.
        {
            const uintptr_t aimTarget = app::gAimTarget.load();
            if (aimTarget != lastAimTarget) {
                if (aimTarget != 0) {
                    float distance = -1.f;
                    {
                        std::lock_guard<std::mutex> lock(app::gSnapshot.mtx);
                        for (const auto& p : app::gSnapshot.state.players) {
                            if (p.root != aimTarget) continue;
                            distance = p.distance;
                            break;
                        }
                    }
                    const std::string line = wraith::eventLogAimLock(distance);
                    if (!line.empty()) app::pushEventLog(line);
                }
                lastAimTarget = aimTarget;
            }
        }
        if (!idle && !drawHidden) {
            app::drawHud(playerCount, rootCount, cameraValid || app::gCameraMatrix.load(),
                patchesApplied, app::gPatches.size());
            app::drawEsp();
            app::drawRadar();
        }
        // 1.52.0: the watermark line is a brand mark, so it also shows over
        // the test target and the preview window.
        if (!drawHidden) app::drawWatermark();
        if (!drawHidden) app::drawCompass();
        if (!drawHidden) app::drawTargetHud();
        if (!drawHidden) app::drawTriggerMark();
        if (!drawHidden) app::drawHitFeedback();
        if (!drawHidden) app::drawAlerts();
        if (drawHidden) app::clearHitFeedback();
        if (!drawHidden) app::drawEventLog();
        if (!drawHidden) app::drawActiveList();
        if (!drawHidden) app::drawCrosshair();
        if (testTarget && !drawHidden) drawTestTargets();
        if (!hideUnfocused) app::drawMenu(process, game, settingsPath, menuOpen, quit);
        // 1.38.0: closing the menu saves the settings, so a crash or a kill
        // never loses the changes made in the menu.
        if (menuWasOpen && !menuOpen) app::saveSettings(settingsPath);
        menuWasOpen = menuOpen;

        overlay.endFrame();
    }

    app::gStop = true;
    if (worker.joinable()) worker.join();

    if (!idle) {
        for (auto& patch : app::gPatches) {
            if (patch.enabled) app::applyPatch(process, patch, false);
        }
    }
    app::saveSettings(settingsPath);

    overlay.shutdown();
    std::printf("[exit] clean\n");
    startupLog("exit clean");
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    installCrashFilter();
    hideOwnConsoleIfSole();
    SetProcessDPIAware();
    // Redirected logs must show the wait loop as it happens, not at exit.
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    Flags flags;
    if (!parseFlags(argc, argv, flags)) {
        app::printUsage();
        return 2;
    }
    if (flags.help) {
        app::printUsage();
        return 0;
    }
    if (flags.version) {
        std::printf("combat-wraith %s\n", WRAITH_VERSION);
        return 0;
    }
    // 1.69.0: the repo agent runs headless before any game or window opens.
    if (flags.agentRun || flags.agentStatus || flags.agentResetMemory) {
        wraith::agent::Options options;
        options.dryRun = flags.agentDryRun;
        const std::string root = wraith::agent::findRepoRoot(app::exeDir());
        options.repoRoot = root.empty() ? app::exeDir() : root;
        if (flags.agentResetMemory) {
            std::string archived, error;
            if (!wraith::agent::resetMemory(options, archived, error)) {
                std::printf("[agent] %s\n", error.c_str());
                return 1;
            }
            if (archived.empty()) std::printf("[agent] memory reset; no archive was needed\n");
            else std::printf("[agent] memory archived to %s and reset\n", archived.c_str());
            return 0;
        }
        if (flags.agentStatus) {
            const wraith::agent::MemorySummary summary = wraith::agent::status(options);
            if (flags.agentJson) std::printf("%s", wraith::agent::formatStatusJson(summary).c_str());
            else std::printf("%s", wraith::agent::formatStatusText(summary).c_str());
            return 0;
        }
        const wraith::agent::CycleReport report = wraith::agent::run_cycle(options);
        if (flags.agentJson) std::printf("%s", wraith::agent::formatCycleJson(report).c_str());
        else std::printf("%s\n", report.reportLine.c_str());
        return 0;
    }
    if (flags.settingsCheck) {
        // A hand-edited file is common after a bad copy or an old version. The
        // check reads it without opening the game, the overlay or offsets.json,
        // and names every field the loader had to clamp.
        // A path lets a user inspect a backup, or the settings.json.invalid the
        // save path keeps, without moving it over the live file first.
        const std::string path = flags.settingsFile.empty()
            ? app::exeDir() + "settings.json" : flags.settingsFile;
        std::ifstream in(path);
        if (!in) {
            std::printf("[settings] no settings.json; the built-in defaults are in use\n");
            return 0;
        }
        nlohmann::json doc;
        try {
            in >> doc;
        } catch (const std::exception& exc) {
            std::printf("[settings] %s is not valid JSON: %s\n", path.c_str(), exc.what());
            return 5;
        }
        std::string report;
        std::string ignored;
        app::loadSettings(doc, &report, &ignored);
        const std::string unknown = app::unknownSettingKeys(doc);
        std::printf("[settings] %s\n", path.c_str());
        if (report.empty() && ignored.empty() && unknown.empty()) {
            std::printf("[settings] every value is inside the range the menu offers\n");
        }
        if (!report.empty()) {
            int fields = 0;
            for (char c : report) if (c == '\n') ++fields;
            std::printf("[settings] %d value(s) clamped:\n%s", fields, report.c_str());
        }
        if (!ignored.empty()) {
            int fields = 0;
            for (char c : ignored) if (c == '\n') ++fields;
            std::printf("[settings] %d value(s) ignored for the wrong type:\n%s",
                fields, ignored.c_str());
        }
        std::printf("[settings] keys: menu 0x%02X · aim 0x%02X · trigger 0x%02X · overlay 0x%02X · panic 0x%02X · block 0x%02X · esp 0x%02X · aimbot 0x%02X · triggerbot 0x%02X · radar 0x%02X · crosshair 0x%02X · profile 0x%02X · trigger2 0x%02X · reset 0x%02X\n",
            app::gSet.menuKey.load(), app::gSet.aimKey.load(), app::gSet.triggerKey.load(),
            app::gSet.overlayKey.load(), app::gSet.panicKey.load(), app::gSet.blockKey.load(),
            app::gSet.espKey.load(), app::gSet.aimbotKey.load(), app::gSet.triggerbotKey.load(),
            app::gSet.radarKey.load(), app::gSet.crosshairKey.load(), app::gSet.profileKey.load(),
            app::gSet.triggerKey2.load(), app::gSet.resetKey.load());
        const std::string why = app::presetCustomReason();
        std::printf("[settings] preset: %s%s\n", app::presetName(app::detectPreset()),
            why.empty() ? "" : (" (" + why + ")").c_str());
        if (!unknown.empty()) {
            int fields = 0;
            for (char c : unknown) if (c == '\n') ++fields;
            std::printf("[settings] %d key(s) this build does not read:\n%s",
                fields, unknown.c_str());
        }
        const std::string conflicts = app::keyConflictReport(
            app::gSet.menuKey.load(), app::gSet.aimKey.load(), app::gSet.triggerKey.load(),
            app::gSet.overlayKey.load(), app::gSet.panicKey.load(), app::gSet.blockKey.load(),
            app::gSet.espKey.load(), app::gSet.aimbotKey.load(), app::gSet.triggerbotKey.load(),
            app::gSet.radarKey.load(), app::gSet.crosshairKey.load(),
            app::gSet.profileKey.load(), app::gSet.aimKey2.load(),
            app::gSet.precisionKey.load(), app::gSet.triggerKey2.load(),
            app::gSet.resetKey.load());
        if (!conflicts.empty()) {
            std::printf("[settings] keys that do two things:\n%s", conflicts.c_str());
            return 6;
        }
        if (unknown.empty()) return 0;
        return 7;
    }

    if (flags.checkUpdates) {
        const wraith::update::Info info = wraith::update::checkNow(WRAITH_VERSION);
        std::printf("[update] %s\n", wraith::update::consoleLine(info).c_str());
        if (info.status == wraith::update::Status::Available)
            std::printf("[update] open the page, or start the overlay and use the update page\n");
        return wraith::update::checkExitCode(info.status);
    }

    const std::string configPath = app::exeDir() + "offsets.json";
    std::string readPath = configPath;

    startupLog("start version=" WRAITH_VERSION " exe=" + app::exeDir());
    wraith::Offsets offsets;
    std::string error;
    // The offsets come from the user's offsets.json, then the shipped
    // offsets.default.json, then the copy built into this exe. A lone
    // combat-wraith.exe (downloaded without the zip) therefore starts too:
    // before this fallback existed it printed one line and closed at once.
    std::string offsetsSource;
    if (offsets.load(readPath, error)) {
        offsetsSource = readPath;
    } else {
        const std::string defaultPath = app::exeDir() + "offsets.default.json";
        std::ifstream existing(configPath);
        if (existing) {
            // A truncated file is a failed calibration, not a reason to leave
            // the user with a program that will not open. Keep the old bytes
            // beside the exe and start from the defaults.
            existing.close();
            std::rename(configPath.c_str(), (configPath + ".invalid").c_str());
            std::printf("[config] offsets.json was unreadable; moved it to offsets.json.invalid\n");
            startupLog("offsets.json unreadable; moved to offsets.json.invalid");
        }
        std::string defaultError;
        std::ifstream shipped(defaultPath, std::ios::binary);
        if (shipped && offsets.load(defaultPath, defaultError)) {
            offsetsSource = defaultPath;
        } else {
            std::string embeddedError;
            if (!offsets.loadFromString(wraith::kEmbeddedOffsetsJson, embeddedError)) {
                std::printf("[config] built-in offsets are unreadable: %s\n", embeddedError.c_str());
                startupLog("fatal: built-in offsets unreadable: " + embeddedError);
                return 1;
            }
            offsetsSource = "built-in";
            std::printf("[config] offsets.default.json not found; using the built-in offsets\n");
        }
    }
    startupLog("offsets source=" + offsetsSource + " module=" + offsets.module);

    // Calibration writes offsets.json, so a fresh install has to get one first.
    // Copy the default once; later archives still never carry offsets.json and
    // cannot overwrite a calibrated file.
    if (offsetsSource != configPath) {
        std::ofstream dst(configPath, std::ios::binary);
        if (offsetsSource == "built-in") {
            dst << wraith::kEmbeddedOffsetsJson;
        } else {
            std::ifstream src(offsetsSource, std::ios::binary);
            if (src) dst << src.rdbuf();
        }
        dst.close();
        if (dst) {
            readPath = configPath;
        } else {
            std::printf("[config] could not create offsets.json; calibration writes will fail\n");
            startupLog("warning: could not create offsets.json beside the exe");
        }
    }

    nlohmann::json config;
    if (!loadConfig(readPath, config)) {
        startupLog("fatal: offsets config is not valid JSON: " + readPath);
        return 1;
    }
    startupLog("config ok");

    // 1.1.3 and older kept settings inside offsets.json, which the old
    // release archive replaced. Read that shape once, then keep the user's
    // values in a file the archive does not carry.
    const std::string settingsPath = app::exeDir() + "settings.json";
    nlohmann::json settings;
    if (loadConfig(settingsPath, settings)) {
        app::loadSettings(settings);
    } else {
        app::loadSettings(config);
        app::saveSettings(settingsPath);
    }
    app::loadPatches(config);
    // 1.49.0: a profile marked as the default loads at start.
    app::applyDefaultProfile(settingsPath);

    // --shot renders the menu with no game attached: it needs the config for the
    // patch table but never opens a process or the overlay.
    if (flags.shot) {
        app::gMenuQuery = flags.query;
        return app::renderShot(flags.shotPath, flags.page,
            flags.shotWidth > 0 ? flags.shotWidth : 720,
            flags.shotHeight > 0 ? flags.shotHeight : 680) ? 0 : 1;
    }

    // --replay-summary reads the same file and prints one line, so a trace can
    // be checked before a page is written.
    if (flags.replaySummary) {
        std::ifstream in(flags.replaySummaryPath);
        if (!in) {
            std::printf("[replay] cannot read %s\n", flags.replaySummaryPath.c_str());
            return 5;
        }
        nlohmann::json trace;
        try {
            in >> trace;
        } catch (const std::exception& exc) {
            std::printf("[replay] %s is not valid JSON: %s\n",
                flags.replaySummaryPath.c_str(), exc.what());
            return 5;
        }
        std::printf("%s\n", app::replaySummary(trace).c_str());
        return 0;
    }

    // --replay reads a trace file only: no process, game or overlay is needed.
    if (flags.replay) {
        const std::string path = flags.outPath.empty() ? (app::exeDir() + "replay.html") : flags.outPath;
        return app::writeReplay(flags.replayPath, path) ? 0 : 5;
    }

    // --selftest checks the install without a game, a console or a window.
    if (flags.selftest)
        return runSelftest(app::exeDir(), offsets.module, settingsPath);

    // Interactive modes get one release check at startup: a cached answer is
    // printed at once, a fresh one arrives on a worker with an 8 s budget.
    // A staged update installs before the overlay starts; the hidden helper
    // waits for this process to exit, swaps the exe and starts the new build.
    const bool interactive = !(flags.verify || flags.dump || flags.classes || flags.calibrate
        || flags.prepare || flags.trace || flags.scanPatches || flags.preview || flags.testOverlay);
    std::string restartArgs;
    if (flags.openMenu) restartArgs += " --menu";
    if (flags.capturable) restartArgs += " --capturable";
    if (flags.solid) restartArgs += " --solid";
    if (!restartArgs.empty()) restartArgs.erase(0, 1);
    if (interactive && wraith::update::applyPendingAtStartup(app::exeDir(), restartArgs)) {
        std::printf("[update] installing the staged update; the app restarts now\n");
        return 0;
    }
    wraith::update::start(WRAITH_VERSION, restartArgs, interactive);

    startupLog("mode: preview");
    if (flags.preview) {
        wraith::Process process;
        wraith::Game game(process, offsets);
        return runOverlay(process, game, settingsPath, true, true, false, true);
    }

    if (flags.testOverlay) {
        HWND target = createTestWindow();
        if (!target) {
            std::printf("[test-overlay] could not create the test window\n");
            return 1;
        }
        wraith::Process process;
        wraith::Game game(process, offsets);
        const int rc = runOverlay(process, game, settingsPath, false, true, false, false, true);
        DestroyWindow(target);
        return rc;
    }

    wraith::Process process;
    if (!process.attach(app::widen(offsets.module).c_str())) {
        // Inspection flags still need the game and fail loudly. A plain launch
        // (double-click, --menu) opens the menu without a game instead of
        // closing the console on the user: the game can start later.
        const bool needsGame = flags.verify || flags.dump || flags.classes || flags.calibrate
            || flags.prepare || flags.trace || flags.scanPatches;
        startupLog("attach: no game; opening the preview menu");
        if (!needsGame) {
            std::printf("[attach] no process with %s loaded; opening the menu without a game\n",
                offsets.module.c_str());
            wraith::Game game(process, offsets);
            return runOverlay(process, game, settingsPath, true, true, false, true);
        }
        std::printf("[attach] no process with %s loaded\n", offsets.module.c_str());
        return 1;
    }
    std::printf("[attach] pid %lu base 0x%llX size 0x%zX (write access %s)\n",
        static_cast<unsigned long>(process.pid()),
        static_cast<unsigned long long>(process.base()), process.size(),
        process.writable() ? "held" : "on demand");

    const std::vector<uint8_t> image = process.readImage();

    wraith::Game game(process, offsets);
    if (!game.bootstrap(image)) {
        std::printf("[bootstrap] PlayerRoot static block not found - refresh offsets.json\n");
        return 2;
    }
    std::printf("[bootstrap] static block 0x%llX\n", static_cast<unsigned long long>(game.staticBlock()));

    for (auto& patch : app::gPatches) app::resolvePatch(process, image, patch);

    if (flags.wait && !flags.trace
        && (flags.verify || flags.dump || flags.calibrate || flags.classes || flags.prepare)) {
        if (!waitForMatch(game, 1800.0)) return 3;
    }

    const app::State state = app::readState(game);

    if (flags.verify) {
        app::printState(state);
        app::printPatchTable();
        return state.listOk && !state.players.empty() ? 0 : 3;
    }

    if (flags.dump) {
        app::printState(state);
        return 0;
    }

    if (flags.classes) {
        app::dumpClasses(process, game, state);
        return 0;
    }

    // One shot for a live match: walk the objects, solve every offset, persist
    // what was found. Redirect the output to a file and it is the whole report.
    if (flags.prepare) {
        app::printState(state);
        app::dumpClasses(process, game, state);
        const wraith::Calibration cal = game.calibrate(state.players);
        app::printCalibration(cal, game.offsets());
        if (app::writeCalibration(configPath, cal))
            std::printf("\n[prepare] offsets.json updated (%s)\n", configPath.c_str());
        else
            std::printf("\n[prepare] nothing written, offsets.json untouched\n");
        return 0;
    }

    if (flags.trace) {
        const std::string path = flags.outPath.empty() ? (app::exeDir() + "trace.json") : flags.outPath;
        return app::runTrace(process, game, flags.traceSeconds, path, flags.wait) ? 0 : 4;
    }

    if (flags.calibrate) {
        const wraith::Calibration cal = game.calibrate(state.players);
        app::printCalibration(cal, game.offsets());
        if (flags.write) {
            if (app::writeCalibration(configPath, cal))
                std::printf("\n[calibrate] written to %s\n", configPath.c_str());
            else
                std::printf("\n[calibrate] write failed, offsets.json untouched\n");
        }
        return 0;
    }

    if (flags.scanPatches) {
        app::printPatchTable();
        for (const auto& patch : app::gPatches) app::printWidened(image, patch);
        return 0;
    }

    return runOverlay(process, game, settingsPath, flags.openMenu, flags.capturable, flags.solid);
}
