#include "app.hpp"
#include "overlay.hpp"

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


struct Flags {
    bool version = false;
    bool help = false;
    bool verify = false;
    bool dump = false;
    bool classes = false;
    bool calibrate = false;
    bool scanPatches = false;
    bool trace = false;
    bool wait = false;
    bool openMenu = false;
    bool prepare = false;
    bool capturable = false;
    bool solid = false;
    bool write = false;
    bool shot = false;
    bool preview = false;
    bool testOverlay = false;
    bool pageSet = false;
    int page = 0;
    double traceSeconds = 0.0;
    std::string outPath;
    std::string shotPath;
};

bool parseFlags(int argc, char** argv, Flags& flags)
{
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0) flags.version = true;
        else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) flags.help = true;
        else if (std::strcmp(argv[i], "--verify") == 0) flags.verify = true;
        else if (std::strcmp(argv[i], "--dump") == 0) flags.dump = true;
        else if (std::strcmp(argv[i], "--dump-classes") == 0) flags.classes = true;
        else if (std::strcmp(argv[i], "--calibrate") == 0) flags.calibrate = true;
        else if (std::strcmp(argv[i], "--scan-patches") == 0) flags.scanPatches = true;
        else if (std::strcmp(argv[i], "--write") == 0) flags.write = true;
        else if (std::strcmp(argv[i], "--wait") == 0) flags.wait = true;
        else if (std::strcmp(argv[i], "--menu") == 0) flags.openMenu = true;
        else if (std::strcmp(argv[i], "--preview") == 0) flags.preview = true;
        else if (std::strcmp(argv[i], "--test-overlay") == 0) flags.testOverlay = true;
        else if (std::strcmp(argv[i], "--prepare") == 0) { flags.prepare = true; flags.wait = true; }
        else if (std::strcmp(argv[i], "--capturable") == 0) flags.capturable = true;
        else if (std::strcmp(argv[i], "--solid") == 0) flags.solid = true;
        else if (std::strcmp(argv[i], "--shot") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --shot needs a path\n");
                return false;
            }
            flags.shot = true;
            flags.shotPath = argv[++i];
        } else if (std::strcmp(argv[i], "--page") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --page needs a number\n");
                return false;
            }
            const char* text = argv[++i];
            char* end = nullptr;
            const long value = std::strtol(text, &end, 10);
            if (end == text || (end && *end != '\0') || value < 0 || value > 5) {
                std::printf("[flags] --page wants 0..5, got %s\n", text);
                return false;
            }
            flags.pageSet = true;
            flags.page = static_cast<int>(value);
        } else if (std::strcmp(argv[i], "--trace") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --trace needs a duration in seconds\n");
                return false;
            }
            ++i;
            char* end = nullptr;
            const double value = std::strtod(argv[i], &end);
            if (end == argv[i] || (end && *end != '\0')) {
                std::printf("[flags] --trace value is not a number: %s\n", argv[i]);
                return false;
            }
            flags.trace = true;
            flags.traceSeconds = value;
        } else if (std::strcmp(argv[i], "--out") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --out needs a path\n");
                return false;
            }
            flags.outPath = argv[++i];
        } else {
            std::printf("[flags] unknown argument: %s\n", argv[i]);
            return false;
        }
    }

    if (!flags.outPath.empty() && !flags.trace) {
        std::printf("[flags] --out is only used by --trace\n");
        return false;
    }
    if (flags.write && !flags.calibrate) {
        std::printf("[flags] --write is only used with --calibrate\n");
        return false;
    }
    if (flags.pageSet && !flags.shot) {
        std::printf("[flags] --page is only used with --shot\n");
        return false;
    }
    return true;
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
        if (!st.players.empty() || st.roots >= 2) {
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
        return 1;
    }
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
    overlay.setInteractive(menuOpen);

    while (!quit && !app::gStop.load() && overlay.running()) {
        if (!overlay.beginFrame()) break;

        const bool menuDown = app::keyDown(app::gSet.menuKey.load());
        if (menuDown && !menuWasDown) {
            menuOpen = !menuOpen;
            overlay.setInteractive(menuOpen);
        }
        menuWasDown = menuDown;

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

        if (!idle) {
            app::drawHud(playerCount, rootCount, cameraValid || app::gCameraMatrix.load(), patchesApplied);
            app::drawEsp();
            app::drawRadar();
        }
        if (testTarget) drawTestTargets();
        app::drawMenu(process, game, settingsPath, menuOpen, quit);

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
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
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

    const std::string configPath = app::exeDir() + "offsets.json";
    std::string readPath = configPath;

    wraith::Offsets offsets;
    std::string error;
    if (!offsets.load(readPath, error)) {
        // The release archive ships offsets.default.json, not offsets.json, so
        // extracting over an old folder keeps the user's calibrated file. A
        // fresh install has no offsets.json and starts from the default.
        const std::string defaultPath = app::exeDir() + "offsets.default.json";
        std::ifstream existing(configPath);
        if (existing) {
            // A truncated file is a failed calibration, not a reason to leave
            // the user with a program that will not open. Keep the old bytes
            // beside the exe and start from the shipped defaults.
            std::rename(configPath.c_str(), (configPath + ".invalid").c_str());
            if (!offsets.load(defaultPath, error)) {
                std::printf("[config] offsets.json is unreadable and offsets.default.json is missing; reinstall the release.\n");
                return 1;
            }
            std::printf("[config] offsets.json was unreadable; moved it to offsets.json.invalid and loaded offsets.default.json.\n");
        } else if (!offsets.load(defaultPath, error)) {
            std::printf("[config] %s\n", error.c_str());
            return 1;
        }
        readPath = defaultPath;
    }

    // Calibration writes offsets.json, so a fresh install has to get one first.
    // Copy the default once; later archives still never carry offsets.json and
    // cannot overwrite a calibrated file.
    if (readPath != configPath) {
        std::ifstream src(readPath, std::ios::binary);
        std::ofstream dst(configPath, std::ios::binary);
        if (src && dst) {
            dst << src.rdbuf();
            dst.close();
        }
        if (src && dst) {
            readPath = configPath;
        } else {
            std::printf("[config] could not create offsets.json; calibration writes will fail\n");
        }
    }

    nlohmann::json config;
    if (!loadConfig(readPath, config)) return 1;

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

    // --shot renders the menu with no game attached: it needs the config for the
    // patch table but never opens a process or the overlay.
    if (flags.shot)
        return app::renderShot(flags.shotPath, flags.page, 720, 680) ? 0 : 1;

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
