// Click path tests for the plain draw list. No ImGui, no window, no game.
#include "drawlist.h"
#include "menu.hpp"
#include "settings.hpp"

#include <cstdio>
#include <string>

namespace {

struct TestHost : menu::Host {
    bool quitCalled = false;
    bool rescanCalled = false;
    int startedCapture = -1;
    int appliedPreset = -1;
    bool updateChecked = false;
    bool releaseOpened = false;
    int exported = 0;
    int imported = 0;

    bool live() const override { return false; }
    unsigned long pid() const override { return 0; }
    std::string moduleName() const override { return "none"; }
    uintptr_t base() const override { return 0; }
    uintptr_t staticBlock() const override { return 0; }
    uintptr_t localPlayer() const override { return 0; }
    uintptr_t aimTarget() const override { return 0x1234ABCD; }
    std::size_t playerCount() const override { return 0; }
    bool cameraMatrix() const override { return false; }
    std::size_t patchCount() const override { return 0; }
    std::size_t appliedPatches() const override { return 0; }
    menu::PatchRow patch(std::size_t) const override { return {}; }
    std::string rescan() override { rescanCalled = true; return "scan"; }
    std::string restoreAll() override { return "restore"; }
    std::string togglePatch(std::size_t, bool) override { return "patch"; }
    std::string save() override { return "save"; }
    void quit() override { quitCalled = true; }
    int captureSlot() const override { return -1; }
    void startKeyCapture(int slot) override { startedCapture = slot; }
    int preset() const override { return -1; }
    void applyPreset(int preset) override { appliedPreset = preset; }
    bool refreshUpdate() override
    {
        updateChecked = true;
        return true;
    }
    void openReleasePage() override { releaseOpened = true; }
    std::string exportConfig() override { ++exported; return "exported config"; }
    std::string importConfig() override { ++imported; return "imported, 1 clamped"; }
};

int failures = 0;

void check(bool ok, const char* name)
{
    if (!ok) {
        std::printf("FAIL %s\n", name);
        ++failures;
    }
}

draw::Input clickAt(const draw::Rect& r)
{
    draw::Input input;
    input.mouseX = r.x + r.w * 0.5f;
    input.mouseY = r.y + r.h * 0.5f;
    input.clicked = true;
    input.down = true;
    return input;
}

// A click in a window painted at `scale`. The menu list keeps its design
// coordinates, so the backend hands it the point in window pixels.
draw::Input clickAt(const draw::Rect& r, float scale)
{
    draw::Input input = clickAt(r);
    input.mouseX *= scale;
    input.mouseY *= scale;
    return input;
}

} // namespace

int main()
{
    TestHost host;
    draw::List list;

    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::close()), list);
        check(!state.open, "close button closes the menu");
        check(!list.rects.empty() && !list.texts.empty(), "the menu produced a list");
    }

    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(2)), list);
        check(state.page == 2, "the rail switches to radar");
    }

    // The header arrows are the shortest path between neighbouring pages and
    // wrap at both ends, like the rail's own order.
    {
        const draw::Rect prev = menu::layout::pageStep(-1);
        const draw::Rect next = menu::layout::pageStep(1);
        const draw::Rect pill = menu::layout::statusPill(false);
        check(prev.x + prev.w <= next.x, "the page arrows do not overlap");
        check(next.x + next.w <= pill.x, "the next arrow stays left of the status pill");
    }

    {
        const draw::Rect btn = menu::layout::updateButton("update 9.9.9");
        const draw::Rect next = menu::layout::pageStep(1);
        check(btn.x + btn.w <= next.x, "the update button never overlaps the page arrows");
        check(btn.y >= 0.f && btn.y + btn.h <= menu::kHeader, "the update button stays in the header");
    }

    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 1, "the next arrow opens aimbot");
        state.page = 6;
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 0, "the next arrow wraps to visuals");
        state.page = 0;
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 6, "the previous arrow wraps to release");
    }

    // 1.4.0: the update button is visible in the header on every page, names the
    // release state and opens the update page without going through the rail.
    {
        const draw::Rect btn = menu::layout::updateButton("update 1.4.0");
        const draw::Rect pill = menu::layout::statusPill(false);
        check(btn.x + btn.w <= pill.x, "the update button stays left of the status pill");
        check(btn.x > 0.f, "the update button lives in the header");
        menu::State state;
        state.page = 0;
        menu::build(host, state, clickAt(menu::layout::updateButton("update 1.4.0")), list);
        check(state.page == 6, "the header update button opens the update page");
    }

    // The update page reads GitHub only on demand and never installs behind
    // the user's back; the open button hands the page to the browser.
    {
        menu::State state;
        state.page = 6;
        menu::build(host, state, clickAt(menu::layout::releaseCheck()), list);
        check(host.updateChecked, "the update page checks github on click");
        bool sawInstalled = false, sawLatest = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "installed") sawInstalled = true;
            if (text.text == "unknown") sawLatest = true;
        }
        check(sawInstalled, "the update page paints the installed row");
        check(sawLatest, "the update page says when the latest tag is unknown");
        menu::build(host, state, clickAt(menu::layout::releaseOpen()), list);
        check(host.releaseOpened, "the open button opens the release page");
        const draw::Rect checkRect = menu::layout::releaseCheck();
        const draw::Rect openRect = menu::layout::releaseOpen();
        check(checkRect.x + checkRect.w <= openRect.x,
            "the update controls do not overlap");
    }

    {
        menu::State state;
        const bool before = app::gSet.esp.load();
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 34.f }), list);
        check(app::gSet.esp.load() != before, "clicking a row flips its toggle");
    }

    // The elements card stacks toggle rows with no gap. A click exactly on the
    // line between two rows was inside both, so one click flipped two
    // settings. Only the lower row may take the shared edge.
    {
        menu::State state;
        const bool espBefore = app::gSet.esp.load();
        const bool boxBefore = app::gSet.box.load();
        draw::Input edge;
        edge.mouseX = 200.f;
        edge.mouseY = 195.f; // the line between "ESP master" and "Boxes"
        edge.clicked = true;
        edge.down = true;
        menu::build(host, state, edge, list);
        check(app::gSet.esp.load() == espBefore,
            "a click on a row edge leaves the row above alone");
        check(app::gSet.box.load() != boxBefore,
            "a click on a row edge flips the row below once");
    }

    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(1)), list);
        // The last segment cell starts at 178 + 13 + 2 * 116. Its centre is
        // 481; 539 is the far edge of the track and belongs to no cell.
        menu::build(host, state, clickAt(draw::Rect{ 423.f, 122.f, 116.f, 28.f }), list);
        check(host.appliedPreset == 2, "the aim preset segment applies rage");
    }

    // Uneven rows: a 34 px row, a 44 px row and a 28 px row. At 150% the
    // window point must be converted back before the row is chosen, and a
    // click on a shared edge belongs to one row only.
    {
        const menu::RowBand rows[] = { { 100.f, 34.f }, { 134.f, 44.f }, { 178.f, 28.f } };
        check(menu::rowAt(rows, 3, 110.f) == 0, "rows: the first row is hot at 100%");
        check(menu::rowAt(rows, 3, 134.f) == 1, "rows: a shared edge belongs to the lower row");
        check(menu::rowAt(rows, 3, 177.9f) == 1, "rows: the tall row ends at its own edge");
        check(menu::rowAt(rows, 3, 178.f) == 2, "rows: the short row starts at its own top");
        check(menu::rowAt(rows, 3, 206.f) == -1, "rows: past the last row is cold");
        check(menu::rowAt(rows, 3, 201.f, 1.5f) == 1, "rows: 150% lands on the tall row");
        check(menu::rowAt(rows, 3, 267.f, 1.5f) == 2, "rows: 150% lands on the short row");
        check(menu::rowAt(rows, 3, 160.5f, 1.5f) == 0, "rows: 150% keeps the first row");
        check(menu::rowAt(rows, 3, 252.f, 1.5f) == 1, "rows: 150% keeps the shared edge below");
        check(menu::rowAt(rows, 3, 150.f, 0.f) == -1, "rows: no scale is not a valid hit");
    }

    // The Method row holds a 24 px combo but the row is 34 px high. At 150% a
    // click on the label must still flip the method once, and the neighbor
    // rows must stay put. This is the hit band that used to be dead.
    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(1), 1.5f), list, 1.5f);
        const int before = app::gSet.aimMethod.load();
        const bool espBefore = app::gSet.esp.load();
        const bool radarBefore = app::gSet.radar.load();
        menu::build(host, state, clickAt(draw::Rect{ 180.f, 253.f, 120.f, 34.f }, 1.5f), list, 1.5f);
        check(app::gSet.aimMethod.load() == (before + 1) % 2,
            "aim: a click on the Method label flips the method once at 150%");
        check(app::gSet.esp.load() == espBefore && app::gSet.radar.load() == radarBefore,
            "aim: the Method click leaves the other rows alone");
        menu::build(host, state, clickAt(draw::Rect{ 180.f, 287.f, 120.f, 34.f }, 1.5f), list, 1.5f);
        check(app::gSet.aimMethod.load() == (before + 1) % 2,
            "aim: a click on the FOV row does not flip the method");
        menu::build(host, state, clickAt(draw::Rect{ 407.f, 253.f, 132.f, 34.f }, 1.5f), list, 1.5f);
        check(app::gSet.aimMethod.load() == before,
            "aim: the combo flips the method once, not twice");
    }

    // Aim page: the aim toggle row flips the saved aim key mode once.
    {
        app::gSet.aimToggle = false;
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(1)), list);
        menu::build(host, state, clickAt(draw::Rect{ 180.f, 389.f, 120.f, 34.f }), list);
        check(app::gSet.aimToggle.load(), "aim: the aim toggle row turns the toggle mode on");
        menu::build(host, state, clickAt(draw::Rect{ 180.f, 389.f, 120.f, 34.f }), list);
        check(!app::gSet.aimToggle.load(), "aim: a second click turns the toggle mode off");
    }

    // A slider drag at 150% must use the same converted point as the hit
    // test. The old code treated window pixels as design pixels and jumped
    // straight to the far end.
    {
        menu::State state;
        draw::Input drag;
        drag.mouseX = 385.f * 1.5f;
        // The limits card sits under eight element rows, so its slider moved
        // down when box style and box fill were added.
        drag.mouseY = 511.f * 1.5f;
        drag.down = true;
        menu::build(host, state, drag, list, 1.5f);
        const float value = app::gSet.maxDistance.load();
        check(value > 450.f && value < 550.f,
            "slider: a 150% drag lands at the same fraction as 100%");
    }

    // Box style segment on the visuals page: the second cell picks corners.
    {
        app::gSet.boxStyle = 0;
        menu::State state;
        menu::build(host, state, clickAt(draw::Rect{ 440.f, 229.f, 80.f, 28.f }), list);
        check(app::gSet.boxStyle.load() == 1, "visuals: the corners cell sets box style 1");
        menu::build(host, state, clickAt(draw::Rect{ 250.f, 229.f, 80.f, 28.f }), list);
        check(app::gSet.boxStyle.load() == 0, "visuals: the full cell sets box style 0");
    }

    // Config page: accent segment and the export/import buttons call the host.
    {
        app::gSet.accent = 0;
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(4)), list);
        const int savesBefore = 0;
        menu::build(host, state, clickAt(draw::Rect{ 250.f, 449.f, 50.f, 28.f }), list);
        check(app::gSet.accent.load() == 1, "config: the amber cell sets accent 1");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 449.f, 30.f, 28.f }), list);
        check(app::gSet.accent.load() == 5, "config: the rgb cell sets accent 5");
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 519.f, 170.f, 28.f }), list);
        check(host.exported == 1 && state.status == "exported config", "config: export config calls the host");
        menu::build(host, state, clickAt(draw::Rect{ 369.f, 519.f, 170.f, 28.f }), list);
        check(host.imported == 1 && state.status.find("imported") == 0, "config: import config calls the host");
        app::gSet.accent = 0;
        (void)savesBefore;
    }

    {
        menu::State state;
        const bool before = app::gSet.radar.load();
        menu::build(host, state, clickAt(menu::layout::nav(2)), list);
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 34.f }), list);
        check(app::gSet.radar.load() != before, "the radar row toggles from the label");
    }

    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(3)), list);
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 122.f, 104.f, 30.f }), list);
        check(host.rescanCalled, "the patch page rescan button runs");
    }

    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(4)), list);
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 161.f, 132.f, 24.f }), list);
        check(host.startedCapture == 0, "the config page starts key capture");
        check(state.status.find("press a key") != std::string::npos, "key capture explains the next step");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 263.f, 132.f, 24.f }), list);
        check(host.startedCapture == 3, "the overlay key chip starts the fourth capture slot");
        check(state.status.find("overlay toggle") != std::string::npos,
            "the overlay key chip names the overlay toggle");
    }

    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(5)), list);
        check(state.page == 5, "the rail switches to info");
        bool showsTarget = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "0x1234ABCD") showsTarget = true;
        check(showsTarget, "info: aim target reports the live pointer");
        menu::build(host, state, clickAt(menu::layout::quit()), list);
        check(host.quitCalled, "the quit button asks the host to quit");
    }

    // The game status pill is a shortcut to the process page, not decoration.
    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::statusPill(false)), list);
        check(state.page == 5, "the game status pill opens the process page");
        menu::State closed;
        menu::build(host, closed, clickAt(menu::layout::close()), list);
        check(!closed.open && closed.page == 0,
            "the close button does not open the process page");
    }

    // The real renderer uses this same fit and transform. At 390 the panel
    // used to start at -91 px; now every primitive is inside the frame.
    {
        menu::State state;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        const menu::Fit fit = menu::fitFor(390.f, 844.f);
        check(fit.scale > 0.6f && fit.scale < 1.f, "fit: 390 px scales the menu down");
        check(fit.x >= 9.f && fit.x + menu::kWidth * fit.scale <= 381.f,
            "fit: the scaled panel is inside the narrow width");
        check(fit.y >= 9.f && fit.y + menu::kHeight * fit.scale <= 835.f,
            "fit: the scaled panel is inside the narrow height");
        menu::transform(list, fit.scale);
        for (const draw::Rect& r : list.rects) {
            check(r.x >= 0.f && r.y >= 0.f && r.x + r.w <= 390.f
                    && r.y + r.h <= 844.f,
                "fit: a rectangle left the 390 px frame");
        }
        for (const draw::Circle& c : list.circles) {
            check(c.x - c.radius >= 0.f && c.x + c.radius <= 390.f
                    && c.y - c.radius >= 0.f && c.y + c.radius <= 844.f,
                "fit: a circle left the 390 px frame");
        }
        for (const draw::Text& t : list.texts) {
            const float w = static_cast<float>(t.text.size()) * t.size * 0.52f;
            check(t.x >= 0.f && t.y >= 0.f && t.x + w <= 390.f
                    && t.y + t.size <= 844.f,
                "fit: a label left the 390 px frame");
        }
        const menu::Fit wide = menu::fitFor(1440.f, 900.f);
        check(wide.scale == 1.f, "fit: a wide window keeps 100%");
        check(wide.x > 0.f && wide.y > 0.f, "fit: a wide window centres the panel");
    }

    if (failures) {
        std::printf("%d menu test(s) failed\n", failures);
        return 1;
    }
    std::printf("menu tests: close, rail, toggles, preset, rescan, key capture, info and quit pass\n");
    return 0;
}
