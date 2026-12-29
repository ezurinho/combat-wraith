// Click path tests for the plain draw list. No ImGui, no window, no game.
#include "drawlist.h"
#include "keys.hpp"
#include "menu.hpp"
#include "settings.hpp"
#include "xhair.hpp"

#include <algorithm>
#include <cmath>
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
    bool installCalled = false;
    int exported = 0;
    int imported = 0;
    int saves = 0;
    int resets = 0;
    int sessionResets = 0;
    bool writeReady = false;
    wraith::update::Info info;
    // 1.69.0: the repo agent line drawn on the info page.
    std::string agent = "agent: fix version docs · hit rate 67% (4/6) · 1 blocked";
    std::string agentLine() const override { return agent; }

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
    std::string save() override { ++saves; return "save"; }
    wraith::update::Info updateInfo() const override { return info; }
    void quit() override { quitCalled = true; }
    int captureSlot() const override { return -1; }
    void startKeyCapture(int slot) override { startedCapture = slot; }
    int preset() const override { return -1; }
    void applyPreset(int preset) override { appliedPreset = preset; }
    bool angleWriteReady() const override { return writeReady; }
    bool refreshUpdate() override
    {
        updateChecked = true;
        return true;
    }
    void openReleasePage() override { releaseOpened = true; }
    std::string installUpdate() override { installCalled = true; return "installing"; }
    std::string exportConfig() override { ++exported; return "exported config"; }
    std::string importConfig() override { ++imported; return "imported, 1 clamped"; }
    // 1.51.0: clipboard share and the copied report text.
    int copiedConfig = 0;
    int pastedConfig = 0;
    std::string copiedText;
    std::string copyConfig() override { ++copiedConfig; return "copied config"; }
    std::string pasteConfig() override { ++pastedConfig; return "pasted config · saved"; }
    std::string copyText(const std::string& text) override
    {
        copiedText = text;
        return "copied to clipboard";
    }
    // 1.52.0: reload reads settings.json again.
    int reloadedConfig = 0;
    std::string reloadConfig() override { ++reloadedConfig; return "config reloaded"; }
    std::string resetSettings() override { ++resets; return "settings reset to defaults"; }
    std::string resetSession() override { ++sessionResets; return "session stats reset"; }
    // 1.39.0: named profiles in memory.
    std::vector<std::string> names;
    std::vector<std::string> profiles() const override { return names; }
    std::string saveProfile(const std::string& name) override
    {
        if (name.empty()) return "type a profile name first";
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
        std::sort(names.begin(), names.end());
        return "saved profile " + name;
    }
    std::string loadProfile(const std::string& name) override { return "loaded profile " + name; }
    std::string deleteProfile(const std::string& name) override
    {
        names.erase(std::remove(names.begin(), names.end(), name), names.end());
        return "deleted profile " + name;
    }
    // 1.55.0: rename and duplicate in memory.
    std::string renameProfile(const std::string& oldName, const std::string& newName) override
    {
        if (oldName.empty() || newName.empty()) return "type a profile name first";
        if (oldName == newName) return "type a new name";
        const auto it = std::find(names.begin(), names.end(), oldName);
        if (it == names.end()) return "rename failed";
        if (std::find(names.begin(), names.end(), newName) != names.end())
            return "name already used";
        *it = newName;
        std::sort(names.begin(), names.end());
        if (defaultName == oldName) defaultName = newName;
        return "renamed " + oldName + " to " + newName;
    }
    std::string duplicateProfile(const std::string& oldName, const std::string& newName) override
    {
        if (oldName.empty() || newName.empty()) return "type a profile name first";
        if (oldName == newName) return "type a new name";
        if (std::find(names.begin(), names.end(), oldName) == names.end())
            return "duplicate failed";
        if (std::find(names.begin(), names.end(), newName) != names.end())
            return "name already used";
        names.push_back(newName);
        std::sort(names.begin(), names.end());
        return "copied " + oldName + " to " + newName;
    }
    // 1.49.0: the default profile in memory.
    std::string defaultName;
    std::string defaultProfile() const override { return defaultName; }
    std::string setDefaultProfile(const std::string& name) override
    {
        if (defaultName == name) {
            defaultName.clear();
            return "default profile cleared";
        }
        defaultName = name;
        return "default profile: " + name;
    }
    // 1.45.0: pinned rows in memory.
    std::vector<std::string> pinned;
    std::vector<std::string> favorites() const override { return pinned; }
    std::string toggleFavorite(const std::string& name) override
    {
        const auto it = std::find(pinned.begin(), pinned.end(), name);
        if (it == pinned.end()) {
            pinned.push_back(name);
            return "pinned " + name;
        }
        pinned.erase(it);
        return "unpinned " + name;
    }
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
    // The click tests below were written for the full menu. Simple mode is the
    // default now, so they run in advanced mode and the simple checks set
    // uiMode themselves.
    app::gSet.uiMode = 1;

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

    // 1.66.0: the rail names the page slot and the pager carries words.
    // 1.67.0: the feedback page adds a slot, so the counter reads 31.
    // 1.68.0: the alerts page adds a slot, so the counter reads 32.
    {
        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawPos = false, sawPrev = false, sawNext = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "1 / 32") sawPos = true;
            if (t.text == "prev") sawPrev = true;
            if (t.text == "next") sawNext = true;
        }
        check(sawPos && sawPrev && sawNext, "rail: the page counter and the pager words are drawn");
        state.page = 31;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawLast = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "32 / 32") sawLast = true;
        check(sawLast, "rail: the page counter follows the page");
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
        check(btn.y + btn.h <= next.y, "the update button sits above the page pager");
        check(btn.x >= 0.f && btn.x + btn.w <= menu::kRail && btn.y + btn.h <= menu::kHeight,
            "the update button lives in the rail");
    }

    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 1, "the next arrow opens aimbot");
        state.page = 7;
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 8, "the next arrow moves from binds to crosshair");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 9, "the next arrow moves from crosshair to tuning");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 10, "the next arrow moves from tuning to profiles");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 11, "the next arrow moves from profiles to esp");
        // 1.43.0: the overlay and search pages follow extras.
        // 1.45.0: the more page sits between overlay and search.
        // 1.48.0: the hud page sits between more and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 12, "the next arrow moves from esp to extras");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 13, "the next arrow moves from extras to overlay");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 14, "the next arrow moves from overlay to more");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 15, "the next arrow moves from more to hud");
        // 1.49.0: the misc page sits between hud and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 16, "the next arrow moves from hud to misc");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 17, "the next arrow moves from misc to hotkeys");
        // 1.50.0: the hotkeys page sits between misc and search.
        // 1.52.0: the layout page sits between hotkeys and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 18, "the next arrow moves from hotkeys to layout");
        // 1.54.0: the screen page sits between layout and search.
        // 1.57.0: the look page sits between screen and search.
        // 1.58.0: the view page sits between look and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 19, "the next arrow moves from layout to screen");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 20, "the next arrow moves from screen to look");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 21, "the next arrow moves from look to view");
        // 1.59.0: the fov page sits between view and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 22, "the next arrow moves from view to fov");
        // 1.60.0: the trail page sits between fov and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 23, "the next arrow moves from fov to trail");
        // 1.61.0: the feel page sits between trail and search.
        // 1.62.0: the colors page sits between feel and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 24, "the next arrow moves from trail to feel");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 25, "the next arrow moves from feel to colors");
        // 1.63.0: the filters page sits between colors and search.
        // 1.64.0: the human page sits between filters and search.
        // 1.65.0: the lock page sits between human and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 26, "the next arrow moves from colors to filters");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 27, "the next arrow moves from filters to human");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 28, "the next arrow moves from human to lock");
        // 1.67.0: the feedback page sits between lock and search.
        // 1.68.0: the alerts page sits between feedback and search.
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 29, "the next arrow moves from lock to feedback");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 30, "the next arrow moves from feedback to alerts");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 31, "the next arrow moves from alerts to search");
        menu::build(host, state, clickAt(menu::layout::pageStep(1)), list);
        check(state.page == 0, "the next arrow wraps to visuals");
        state.page = 0;
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 31, "the previous arrow wraps to search");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 30, "the previous arrow moves from search to alerts");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 29, "the previous arrow moves from alerts to feedback");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 28, "the previous arrow moves from feedback to lock");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 27, "the previous arrow moves from lock to human");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 26, "the previous arrow moves from human to filters");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 25, "the previous arrow moves from filters to colors");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 24, "the previous arrow moves from colors to feel");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 23, "the previous arrow moves from feel to trail");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 22, "the previous arrow moves from trail to fov");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 21, "the previous arrow moves from fov to view");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 20, "the previous arrow moves from view to look");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 19, "the previous arrow moves from look to screen");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 18, "the previous arrow moves from screen to layout");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 17, "the previous arrow moves from layout to hotkeys");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 16, "the previous arrow moves from hotkeys to misc");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 15, "the previous arrow moves from misc to hud");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 14, "the previous arrow moves from hud to more");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 13, "the previous arrow moves from more to overlay");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 12, "the previous arrow moves from overlay to extras");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 11, "the previous arrow moves from extras to esp");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 10, "the previous arrow moves from esp to profiles");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 9, "the previous arrow moves from profiles to tuning");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 8, "the previous arrow moves from tuning to crosshair");
        menu::build(host, state, clickAt(menu::layout::pageStep(-1)), list);
        check(state.page == 7, "the previous arrow moves from crosshair to binds");
    }

    // 1.8.0: the header update button shows only when a newer release truly
    // exists. Up to date, checking or a failed check draw no button at all.
    {
        const draw::Rect btn = menu::layout::updateButton("update 1.4.0");
        const draw::Rect pill = menu::layout::statusPill(false);
        check(btn.x + btn.w <= pill.x, "the update button stays left of the status pill");
        check(btn.x > 0.f, "the update button lives in the rail");
        host.info = wraith::update::Info{};
        host.info.status = wraith::update::Status::Available;
        host.info.latest = "1.4.0";
        menu::State state;
        state.page = 0;
        menu::build(host, state, clickAt(menu::layout::updateButton("update 1.4.0")), list);
        check(state.page == 6, "the update button opens the update page");
        bool sawUpdate = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "update 1.4.0") sawUpdate = true;
        check(sawUpdate, "a newer release paints the update button");

        host.info.status = wraith::update::Status::Current;
        state.page = 0;
        list.clear();
        menu::build(host, state, clickAt(menu::layout::updateButton("update 1.4.0")), list);
        check(state.page == 0, "up to date: the update button does nothing");
        bool sawCurrent = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "up to date" || text.text == "check update") sawCurrent = true;
        check(!sawCurrent, "up to date: no update button is drawn");

        host.info.status = wraith::update::Status::Unknown;
        host.info.error = "network down";
        list.clear();
        menu::build(host, state, clickAt(menu::layout::updateButton("update 1.4.0")), list);
        check(state.page == 0, "a failed check: the update button does nothing");
        bool sawRetry = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "retry update" || text.text == "checking") sawRetry = true;
        check(!sawRetry, "a failed check: no update button is drawn");
        host.info = wraith::update::Info{};
    }

    // 1.8.0: simple mode is the default. It lists visuals, aimbot and config,
    // hides the other pages and the advanced rows, and the rail switch saves
    // the choice at once.
    {
        app::gSet.uiMode = 0;
        check(menu::simpleMode(), "simple mode is the default");
        check(menu::pageVisible(0) && menu::pageVisible(1) && menu::pageVisible(4),
            "simple mode lists visuals, aimbot and config");
        check(!menu::pageVisible(2) && !menu::pageVisible(3) && !menu::pageVisible(5)
                && !menu::pageVisible(6) && !menu::pageVisible(7) && !menu::pageVisible(8)
                && !menu::pageVisible(9) && !menu::pageVisible(10) && !menu::pageVisible(11)
                && !menu::pageVisible(12) && !menu::pageVisible(13) && !menu::pageVisible(14)
                && !menu::pageVisible(15) && !menu::pageVisible(16) && !menu::pageVisible(17)
                && !menu::pageVisible(18) && !menu::pageVisible(19) && !menu::pageVisible(20)
                && !menu::pageVisible(21) && !menu::pageVisible(22)
                && !menu::pageVisible(23) && !menu::pageVisible(24)
                && !menu::pageVisible(25) && !menu::pageVisible(26)
                && !menu::pageVisible(27) && !menu::pageVisible(28) && !menu::pageVisible(29)
                && !menu::pageVisible(30) && !menu::pageVisible(31),
            "simple mode hides radar, patches, info, update, binds, crosshair, tuning, profiles, esp, extras, overlay, more, hud, misc, hotkeys, layout, screen, look, view, fov, trail, feel, colors, filters, human, lock, feedback, alerts and search");
        menu::State state;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        int navCount = 0;
        bool sawRadar = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "radar" || text.text == "patches" || text.text == "info"
                || text.text == "update")
                sawRadar = true;
        }
        check(!sawRadar, "simple mode draws no advanced page names in the rail");
        for (int slot = 0; slot < 3; ++slot) {
            menu::State probe;
            list.clear();
            menu::build(host, probe, clickAt(menu::layout::nav(slot)), list);
            ++navCount;
            const int expected = slot == 0 ? 0 : (slot == 1 ? 1 : 4);
            check(probe.page == expected, "simple mode rail slot opens its page");
        }
        check(navCount == 3, "simple mode rail has three slots");

        // 1.66.0: the simple rail note explains the mode and switches to advanced.
        menu::State noteState;
        list.clear();
        menu::build(host, noteState, draw::Input{}, list);
        bool sawNote = false, sawNoteSwitch = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "simple mode") sawNote = true;
            if (t.text == "shows all pages.") sawNoteSwitch = true;
        }
        check(sawNote && sawNoteSwitch, "simple mode: the rail note explains the mode");
        const int noteSaves = host.saves;
        menu::build(host, noteState, clickAt(draw::Rect{ 40.f, 150.f, 4.f, 4.f }), list);
        check(app::gSet.uiMode.load() == 1, "simple mode: the rail note switches to advanced");
        check(host.saves == noteSaves + 1, "simple mode: the rail note saves the mode");
        app::gSet.uiMode = 0;

        // Simple visuals: four switches, no style segment and no limits card.
        menu::State vis;
        list.clear();
        menu::build(host, vis, draw::Input{}, list);
        bool sawStyle = false, sawLimits = false, sawEsp = false, sawHealth = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "box style") sawStyle = true;
            if (text.text == "limits") sawLimits = true;
            if (text.text == "esp master") sawEsp = true;
            if (text.text == "health bars") sawHealth = true;
        }
        check(sawEsp && sawHealth, "simple visuals keeps the essential switches");
        check(!sawStyle && !sawLimits, "simple visuals hides box style and limits");

        // Simple aim: no presets and no trigger card.
        menu::State aim;
        aim.page = 1;
        list.clear();
        menu::build(host, aim, draw::Input{}, list);
        bool sawTrigger = false, sawLegit = false, sawAimbot = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "triggerbot") sawTrigger = true;
            if (text.text == "legit") sawLegit = true;
            if (text.text == "aimbot") sawAimbot = true;
        }
        check(sawAimbot, "simple aim keeps the aimbot switch");
        check(!sawTrigger && !sawLegit, "simple aim hides presets and trigger");

        // Simple config: keys, dark theme, accent and save; no export buttons.
        menu::State cfg;
        cfg.page = 4;
        list.clear();
        menu::build(host, cfg, draw::Input{}, list);
        bool sawExport = false, sawCopy = false, sawKeys = false, sawSave = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "export config") sawExport = true;
            if (text.text == "copy config") sawCopy = true;
            if (text.text == "menu key") sawKeys = true;
            if (text.text == "save settings") sawSave = true;
        }
        check(sawKeys && sawSave, "simple config keeps keys and save");
        check(!sawExport && !sawCopy, "simple config hides export, import, copy and paste");

        // A hidden page falls back to visuals.
        menu::State hidden;
        hidden.page = 3;
        list.clear();
        menu::build(host, hidden, draw::Input{}, list);
        check(hidden.page == 0, "simple mode falls back to visuals from a hidden page");

        // The advanced cell switches mode, saves and lists every page.
        const int savesBefore = host.saves;
        menu::State sw;
        sw.page = 4;
        list.clear();
        menu::build(host, sw, clickAt(menu::layout::modeCell(1)), list);
        check(app::gSet.uiMode.load() == 1, "the advanced cell turns advanced mode on");
        check(host.saves == savesBefore + 1, "the mode switch saves at once");
        check(sw.page == 4, "a visible page stays open after the switch");
        check(menu::pageVisible(6) && menu::pageVisible(7) && menu::pageVisible(11),
            "advanced mode lists every page");
        menu::State back;
        list.clear();
        menu::build(host, back, clickAt(menu::layout::modeCell(0)), list);
        check(app::gSet.uiMode.load() == 0, "the simple cell turns simple mode back on");
        menu::State fromUpdate;
        fromUpdate.page = 6;
        list.clear();
        menu::build(host, fromUpdate, draw::Input{}, list);
        check(fromUpdate.page == 0, "switching to simple from update lands on visuals");
        app::gSet.uiMode = 1;
    }

    // The angle-write aim method needs both chains in offsets.json; while they
    // are missing the aim card says so instead of offering a dead option.
    {
        app::gSet.uiMode = 1;
        app::gSet.aimMethod = 1;
        host.writeReady = false;
        menu::State state;
        state.page = 1;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawHint = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "needs write chains") sawHint = true;
        check(sawHint, "aim: angle write without chains shows the hint");
        host.writeReady = true;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawHintReady = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "needs write chains") sawHintReady = true;
        check(!sawHintReady, "aim: angle write with chains hides the hint");
        host.writeReady = false;
        app::gSet.aimMethod = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawHintMouse = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "needs write chains") sawHintMouse = true;
        check(!sawHintMouse, "aim: the mouse method never shows the write-chain hint");
    }

    // The appearance card in simple mode holds the save buttons: its height
    // must cover row 3, not stop at row 2.
    {
        app::gSet.uiMode = 0;
        menu::State state;
        state.page = 4;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        const draw::Text* title = nullptr;
        const draw::Text* save = nullptr;
        const draw::Text* clip = nullptr;
        for (const draw::Text& text : list.texts) {
            if (text.text == "appearance") title = &text;
            if (text.text == "save settings") save = &text;
            if (text.text == "save highlight clip") clip = &text;
        }
        check(title && save && clip,
            "simple config: the appearance card and both save buttons are drawn");
        if (title && save && clip) {
            const draw::Rect* card = nullptr;
            for (const draw::Rect& r : list.rects) {
                if (r.x == 178.f && r.w == 374.f && r.y <= title->y
                    && r.y + r.h >= title->y + title->size) {
                    card = &r;
                    break;
                }
            }
            check(card != nullptr, "simple config: the appearance card rectangle is found");
            if (card) {
                check(save->y + save->size <= card->y + card->h,
                    "simple config: the save settings button sits inside the card");
                check(clip->y + clip->size <= card->y + card->h,
                    "simple config: the save clip button sits inside the card");
            }
        }
        app::gSet.uiMode = 1;
    }

    // The patch table reserves its note row, so the empty-state note stays
    // inside the card instead of hanging below its bottom edge.
    {
        app::gSet.uiMode = 1;
        menu::State state;
        state.page = 3;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        const draw::Text* title = nullptr;
        const draw::Text* note = nullptr;
        for (const draw::Text& text : list.texts) {
            if (text.text == "patch table") title = &text;
            if (text.text == "no patches in offsets.json") note = &text;
        }
        check(title && note, "patches: the empty table draws its note");
        if (title && note) {
            const draw::Rect* card = nullptr;
            for (const draw::Rect& r : list.rects) {
                if (r.x == 178.f && r.w == 374.f && r.y <= title->y
                    && r.y + r.h >= title->y + title->size) {
                    card = &r;
                    break;
                }
            }
            check(card != nullptr, "patches: the patch table card rectangle is found");
            if (card)
                check(note->y + note->size <= card->y + card->h,
                    "patches: the empty-state note sits inside the card");
        }
    }

    // 1.8.0: the page fade runs for 180 ms while the host clock advances and
    // snaps to the end state when the host has no clock.
    {
        struct ClockHost : TestHost {
            float t = 0.f;
            float animationTime() const override { return t; }
        };
        ClockHost clock;
        clock.t = 10.f;
        menu::State state;
        state.page = 0;
        menu::build(clock, state, draw::Input{}, list);
        check(state.pageFade == 0.f, "a page change starts the fade at zero");
        clock.t = 10.09f;
        menu::build(clock, state, draw::Input{}, list);
        check(state.pageFade > 0.4f && state.pageFade < 0.6f, "the fade is halfway at 90 ms");
        clock.t = 10.2f;
        menu::build(clock, state, draw::Input{}, list);
        check(state.pageFade == 1.f, "the fade ends after 180 ms");
        clock.t = 0.f;
        menu::State still;
        still.page = 1;
        menu::build(clock, still, draw::Input{}, list);
        check(still.pageFade == 1.f, "a host with no clock snaps the fade to the end");
    }

    // The update page checks GitHub on click, shows the staged build and
    // only installs when the user presses the button; the open button hands
    // the page to the browser.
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

        // A staged build shows the install button and the ready note. A click
        // on the button calls the host; the page never installs without it.
        host.info = wraith::update::Info{};
        host.info.installed = "1.0.0";
        host.info.latest = "v9.9.9";
        host.info.status = wraith::update::Status::Available;
        host.info.assetName = "CombatWraith-9.9.9-windows-x64.zip";
        host.info.assetUrl = "https://github.com/ezurinho/combat-wraith/releases/download/v9.9.9/CombatWraith-9.9.9-windows-x64.zip";
        host.info.sumsUrl = "https://github.com/ezurinho/combat-wraith/releases/download/v9.9.9/SHA256SUMS.txt";
        host.info.staged = "ready";
        host.info.stagedDir = "C:\\Temp\\staging\\9.9.9";
        bool sawReady = false, sawInstall = false;
        menu::build(host, state, draw::Input{}, list);
        for (const draw::Text& text : list.texts) {
            if (text.text.find("update ready") != std::string::npos) sawReady = true;
            if (text.text == "Install now and restart") sawInstall = true;
        }
        check(sawReady, "a staged update paints the ready note");
        check(sawInstall, "a staged update paints the install button");
        check(!host.installCalled, "the update page does not install without a click");
        const draw::Rect installRect = menu::layout::releaseInstall();
        const draw::Rect downloadRect{ 178.f, 380.f, 374.f, 32.f };
        check(installRect.y >= downloadRect.y + downloadRect.h,
            "the install button sits under the download button");
        menu::build(host, state, clickAt(installRect), list);
        check(host.installCalled, "the install button asks the host to install");
        host.info = wraith::update::Info{};
    }

    // A staged build turns the header button into "update ready" and still
    // opens the update page from any page.
    {
        menu::State state;
        host.info.status = wraith::update::Status::Available;
        host.info.latest = "v9.9.9";
        host.info.staged = "ready";
        host.info.stagedDir = "C:\\Temp\\staging\\9.9.9";
        menu::build(host, state, clickAt(menu::layout::updateButton("update ready")), list);
        check(state.page == 6, "the ready update button opens the update page");
        bool sawReady = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "update ready") sawReady = true;
        }
        check(sawReady, "a staged build paints update ready in the header");
        host.info = wraith::update::Info{};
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
        // 1.41.0: the preset segment is row 0 inside the aim card, y 161..189.
        // The last segment cell starts at 178 + 13 + 2 * 116. Its centre is
        // 481; 539 is the far edge of the track and belongs to no cell.
        menu::build(host, state, clickAt(draw::Rect{ 423.f, 161.f, 116.f, 28.f }), list);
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

    // The Method row holds a 24 px combo but the row is 28 px high. At 150% a
    // click on the label must still flip the method once, and the neighbor
    // rows must stay put. This is the hit band that used to be dead.
    {
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(1), 1.5f), list, 1.5f);
        const int before = app::gSet.aimMethod.load();
        const bool espBefore = app::gSet.esp.load();
        const bool radarBefore = app::gSet.radar.load();
        // 1.41.0: the preset row moved in, so the method row is row 2 at
        // y 217..245 and the fov row is row 3 at y 245..273.
        menu::build(host, state, clickAt(draw::Rect{ 180.f, 217.f, 120.f, 28.f }, 1.5f), list, 1.5f);
        check(app::gSet.aimMethod.load() == (before + 1) % 2,
            "aim: a click on the Method label flips the method once at 150%");
        check(app::gSet.esp.load() == espBefore && app::gSet.radar.load() == radarBefore,
            "aim: the Method click leaves the other rows alone");
        menu::build(host, state, clickAt(draw::Rect{ 180.f, 245.f, 120.f, 28.f }, 1.5f), list, 1.5f);
        check(app::gSet.aimMethod.load() == (before + 1) % 2,
            "aim: a click on the FOV row does not flip the method");
        menu::build(host, state, clickAt(draw::Rect{ 407.f, 217.f, 132.f, 28.f }, 1.5f), list, 1.5f);
        check(app::gSet.aimMethod.load() == before,
            "aim: the combo flips the method once, not twice");
    }

    // 1.41.0: the activation segment replaces the aim toggle row. Four cells
    // of 59 px at x 303..539, row 6 at y 329..357.
    {
        app::gSet.aimMode = 0;
        app::gSet.aimToggle = false;
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(1)), list);
        bool sawActivation = false, sawHold = false, sawToggle = false, sawEither = false, sawAlways = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "activation") sawActivation = true;
            if (t.text == "hold" && t.size == 13.f) sawHold = true;
            if (t.text == "toggle" && t.size == 13.f) sawToggle = true;
            if (t.text == "either" && t.size == 13.f) sawEither = true;
            if (t.text == "always" && t.size == 13.f) sawAlways = true;
        }
        check(sawActivation && sawHold && sawToggle && sawEither && sawAlways,
            "aim: the activation segment lists hold, toggle, either and always");
        menu::build(host, state, clickAt(draw::Rect{ 362.f, 329.f, 59.f, 28.f }), list);
        check(app::gSet.aimToggle.load() && app::gSet.aimMode.load() == 0,
            "aim: the toggle cell turns the toggle mode on");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 329.f, 59.f, 28.f }), list);
        check(!app::gSet.aimToggle.load() && app::gSet.aimMode.load() == 0,
            "aim: the hold cell turns the toggle mode off");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 329.f, 59.f, 28.f }), list);
        check(app::gSet.aimMode.load() == 1 && !app::gSet.aimToggle.load(),
            "aim: the either cell picks aim mode 1");
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 329.f, 59.f, 28.f }), list);
        check(app::gSet.aimMode.load() == 2 && !app::gSet.aimToggle.load(),
            "aim: the always cell picks aim mode 2");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 329.f, 59.f, 28.f }), list);
        check(app::gSet.aimMode.load() == 0 && !app::gSet.aimToggle.load(),
            "aim: the hold cell returns to aim mode 0");
    }

    // 1.41.0: the aim curve slider sits on row 8 of the aim card, track
    // y 396..402. Half way is 50 %.
    {
        app::gSet.aimCurve = 0;
        menu::State state;
        state.page = 1;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawCurve = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "aim curve") sawCurve = true;
        check(sawCurve, "aim: the aim curve row is drawn");
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 399.f, 4.f, 4.f }), list);
        check(app::gSet.aimCurve.load() > 40 && app::gSet.aimCurve.load() < 60,
            "aim: the aim curve slider sets a percent");
        app::gSet.aimCurve = 0;
    }

    // A slider drag at 150% must use the same converted point as the hit
    // test. The old code treated window pixels as design pixels and jumped
    // straight to the far end.
    {
        menu::State state;
        draw::Input drag;
        drag.mouseX = 385.f * 1.5f;
        // 1.41.0: the elements card uses 28 px rows; health text moved in, so
        // max distance is row 11, track y 480..486.
        // 1.48.0: rows are 27 px high, so max distance is row 11, track y
        // 468.5..474.5.
        drag.mouseY = 471.5f * 1.5f;
        drag.down = true;
        menu::build(host, state, drag, list, 1.5f);
        const float value = app::gSet.maxDistance.load();
        check(value > 450.f && value < 550.f,
            "slider: a 150% drag lands at the same fraction as 100%");
    }

    // 1.38.0: box thickness slider on the visuals page (row 3).
    {
        app::gSet.uiMode = 1;
        app::gSet.boxThickness = 2;
        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawThickness = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "box thickness") sawThickness = true;
        check(sawThickness, "visuals: the box thickness row is drawn");
        // Row 3 track: x 303..467, y 252.5..258.5. Three quarters is 3 px.
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 255.5f, 4.f, 4.f }), list);
        check(app::gSet.boxThickness.load() == 3, "visuals: the box thickness slider sets 3 px");
        float bottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 122.f) bottom = r.y + r.h;
        check(bottom > 0.f && bottom <= 596.f, "visuals: the elements card ends above the toast");
        app::gSet.boxThickness = 2;
    }

    // 1.39.0: the head dot switch and the head size slider live on the
    // visuals elements card now.
    {
        app::gSet.uiMode = 1;
        app::gSet.headDot = false;
        app::gSet.headDotSize = 4;
        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawDot = false, sawSize = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "head dot") sawDot = true;
            if (t.text == "head size") sawSize = true;
        }
        check(sawDot && sawSize, "visuals: the head dot and head size rows are drawn");
        // 1.41.0: health text moved in, so head dot is row 12 at y 497..525
        // and head size is row 13, track y 536..542.
        // 1.48.0: rows are 27 px high, so head dot is row 12 at y 485..512 and
        // head size is row 13, track y 522.5..528.5.
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 485.f, 374.f, 27.f }), list);
        check(app::gSet.headDot.load(), "visuals: the head dot row flips the switch");
        // Row 13 track: x 303..467, y 522.5..528.5. Half is 5 px.
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 525.5f, 4.f, 4.f }), list);
        check(app::gSet.headDotSize.load() == 5, "visuals: the head size slider sets 5 px");
        // 1.48.0: row 14 is the head ring switch at y 539..566.
        app::gSet.headRing = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 539.f, 374.f, 27.f }), list);
        check(app::gSet.headRing.load(), "visuals: the head ring row flips the switch");
        app::gSet.headDot = false;
        app::gSet.headDotSize = 4;
        app::gSet.headRing = false;
    }

    // 1.41.0: the health text switch moved from the tuning page to the
    // visuals elements card, row 6 at y 323..350.
    // 1.53.0: the row is a four-cell segment: off, num, % or both.
    {
        app::gSet.uiMode = 1;
        app::gSet.healthText = false;
        app::gSet.healthStyle = 0;
        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawHealthText = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "health text") sawHealthText = true;
        check(sawHealthText, "visuals: the health text row is drawn");
        // Row 6 segment: x 303..539, four cells of 59 px at y 323..349.
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 323.f, 59.f, 26.f }), list);
        check(app::gSet.healthText.load() && app::gSet.healthStyle.load() == 1,
            "visuals: the health text percent cell turns the percent on");
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 323.f, 59.f, 26.f }), list);
        check(app::gSet.healthText.load() && app::gSet.healthStyle.load() == 2,
            "visuals: the health text both cell shows the number and percent");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 323.f, 59.f, 26.f }), list);
        check(!app::gSet.healthText.load(), "visuals: the health text off cell turns it off");
        app::gSet.healthText = false;
        app::gSet.healthStyle = 0;
    }

    // 1.53.0: the distance row is a three-cell segment: off, bottom or top.
    {
        app::gSet.uiMode = 1;
        app::gSet.distance = true;
        app::gSet.distanceSide = 0;
        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawDistance = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "distance") sawDistance = true;
        check(sawDistance, "visuals: the distance row is drawn");
        // Row 7 segment: x 303..539, three cells of 78 px at y 350..376.
        menu::build(host, state, clickAt(draw::Rect{ 460.f, 350.f, 78.f, 26.f }), list);
        check(app::gSet.distance.load() && app::gSet.distanceSide.load() == 1,
            "visuals: the distance top cell moves the text above the box");
        menu::build(host, state, clickAt(draw::Rect{ 382.f, 350.f, 78.f, 26.f }), list);
        check(app::gSet.distance.load() && app::gSet.distanceSide.load() == 0,
            "visuals: the distance bottom cell moves the text below the box");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 350.f, 78.f, 26.f }), list);
        check(!app::gSet.distance.load(), "visuals: the distance off cell hides the text");
        app::gSet.distance = true;
        app::gSet.distanceSide = 0;
    }

    // Box style segment on the visuals page: the label sits on the left and
    // the two-cell segment on the right, so the label stays readable.
    {
        app::gSet.boxStyle = 0;
        menu::State state;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawLabel = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "box style" && t.x == 191.f) sawLabel = true;
        check(sawLabel, "visuals: the box style label sits on the left");
        // 1.48.0: rows are 27 px high, so box style is row 2 at y 215..241.
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 215.f, 118.f, 26.f }), list);
        check(app::gSet.boxStyle.load() == 1, "visuals: the corners cell sets box style 1");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 215.f, 118.f, 26.f }), list);
        check(app::gSet.boxStyle.load() == 0, "visuals: the full cell sets box style 0");
    }

    // Config page: accent segment and the export/import buttons call the host.
    {
        app::gSet.accent = 0;
        menu::State state;
        menu::build(host, state, clickAt(menu::layout::nav(4)), list);
        const int savesBefore = 0;
        menu::build(host, state, clickAt(draw::Rect{ 250.f, 459.f, 50.f, 28.f }), list);
        check(app::gSet.accent.load() == 1, "config: the amber cell sets accent 1");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 459.f, 30.f, 28.f }), list);
        check(app::gSet.accent.load() == 5, "config: the rgb cell sets accent 5");
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 529.f, 170.f, 28.f }), list);
        check(host.exported == 1 && state.status == "exported config", "config: export config calls the host");
        menu::build(host, state, clickAt(draw::Rect{ 369.f, 529.f, 170.f, 28.f }), list);
        check(host.imported == 1 && state.status.find("imported") == 0, "config: import config calls the host");
        // 1.51.0: copy and paste share the config as text through the clipboard.
        // 1.52.0: reload reads the file again from a third button in the row.
        bool sawShareHint = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "copy, paste and reload") sawShareHint = true;
        check(sawShareHint, "config: the appearance card names the share hint");
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 551.f, 112.f, 24.f }), list);
        check(host.copiedConfig == 1 && state.status == "copied config",
            "config: copy config calls the host");
        menu::build(host, state, clickAt(draw::Rect{ 309.f, 551.f, 112.f, 24.f }), list);
        check(host.pastedConfig == 1 && state.status == "pasted config · saved",
            "config: paste config calls the host");
        menu::build(host, state, clickAt(draw::Rect{ 427.f, 551.f, 112.f, 24.f }), list);
        check(host.reloadedConfig == 1 && state.status == "config reloaded",
            "config: reload config calls the host");
        float appearanceBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 344.f) appearanceBottom = r.y + r.h;
        check(appearanceBottom > 0.f && appearanceBottom <= 596.f,
            "config: the appearance card ends above the status toast");
        app::gSet.accent = 0;
        (void)savesBefore;
    }

    {
        menu::State state;
        const bool before = app::gSet.radar.load();
        menu::build(host, state, clickAt(menu::layout::nav(2)), list);
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 34.f }), list);
        check(app::gSet.radar.load() != before, "the radar row toggles from the label");
        // 1.36.0: the world card on the radar page holds fov circle, fov only
        // aim and radar north up.
        // 1.39.0: the world card uses 28 px rows and gains radar square.
        // 1.40.0: the radar card uses 28 px rows too, and the world card gains
        // the radar corner segment and the radar background switch.
        // 1.47.0: the radar card gains radar trail (five rows at 28 px) and
        // the world card uses 27 px rows without a note.
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawFov = false, sawOnly = false, sawNorth = false, sawMates = false;
        bool sawSquare = false, sawCorner = false, sawBg = false, sawTrail = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "fov circle") sawFov = true;
            if (t.text == "fov only aim") sawOnly = true;
            if (t.text == "radar north up") sawNorth = true;
            if (t.text == "radar mates") sawMates = true;
            if (t.text == "radar square") sawSquare = true;
            if (t.text == "corner") sawCorner = true;
            if (t.text == "radar background") sawBg = true;
            if (t.text == "radar trail") sawTrail = true;
        }
        check(sawFov && sawOnly && sawNorth && sawMates && sawSquare && sawCorner && sawBg,
            "radar: the world card lists the seven world rows");
        check(sawTrail, "radar: the radar card lists the radar trail row");
        float worldBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 326.f) worldBottom = r.y + r.h;
        check(worldBottom > 0.f && worldBottom <= 596.f,
            "radar: the world card ends above the status toast");
        app::gSet.radarTrail = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 273.f, 374.f, 28.f }), list);
        check(app::gSet.radarTrail.load(), "radar: the radar trail row flips the switch");
        app::gSet.fovOnlyAim = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 392.f, 374.f, 27.f }), list);
        check(app::gSet.fovOnlyAim.load(), "radar: the fov only aim row flips the switch");
        app::gSet.radarNorth = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 419.f, 374.f, 27.f }), list);
        check(app::gSet.radarNorth.load(), "radar: the radar north up row flips the switch");
        app::gSet.radarMates = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 446.f, 374.f, 27.f }), list);
        check(app::gSet.radarMates.load(), "radar: the radar mates row flips the switch");
        app::gSet.radarSquare = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 473.f, 374.f, 27.f }), list);
        check(app::gSet.radarSquare.load(), "radar: the radar square row flips the switch");
        // 1.47.0: row 5 is the dot size slider, track y 510.5..516.5. Half is 5 px.
        app::gSet.radarDotSize = 3;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 511.f, 4.f, 4.f }), list);
        check(app::gSet.radarDotSize.load() == 5, "radar: the dot size slider sets 5 px");
        // 1.47.0: row 6 is the corner segment, four cells of 59 px, 26 px tall.
        app::gSet.radarCorner = 0;
        menu::build(host, state, clickAt(draw::Rect{ 362.f, 530.f, 59.f, 26.f }), list);
        check(app::gSet.radarCorner.load() == 1, "radar: the right cell sets corner 1");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 530.f, 59.f, 26.f }), list);
        check(app::gSet.radarCorner.load() == 2, "radar: the top cell sets corner 2");
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 530.f, 59.f, 26.f }), list);
        check(app::gSet.radarCorner.load() == 3, "radar: the bottom cell sets corner 3");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 530.f, 59.f, 26.f }), list);
        check(app::gSet.radarCorner.load() == 0, "radar: the left cell sets corner 0");
        // 1.47.0: row 7 is the radar background switch.
        app::gSet.radarBg = true;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 554.f, 374.f, 27.f }), list);
        check(!app::gSet.radarBg.load(), "radar: the radar background row flips the switch");
        app::gSet.fovOnlyAim = false;
        app::gSet.radarNorth = false;
        app::gSet.radarMates = false;
        app::gSet.radarSquare = false;
        app::gSet.radarDotSize = 3;
        app::gSet.radarCorner = 0;
        app::gSet.radarBg = true;
        app::gSet.radarTrail = false;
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
        // 1.49.0: six chips at 27 px rows.
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 163.f, 132.f, 24.f }), list);
        check(host.startedCapture == 0, "the config page starts key capture");
        check(state.status.find("press a key") != std::string::npos, "key capture explains the next step");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 244.f, 132.f, 24.f }), list);
        check(host.startedCapture == 3, "the overlay key chip starts the fourth capture slot");
        check(state.status.find("overlay toggle") != std::string::npos,
            "the overlay key chip names the overlay toggle");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 271.f, 132.f, 24.f }), list);
        check(host.startedCapture == 4, "the panic key chip starts the fifth capture slot");
        check(state.status.find("panic") != std::string::npos,
            "the panic key chip names panic hide");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 298.f, 132.f, 24.f }), list);
        check(host.startedCapture == 5, "the block key chip starts the sixth capture slot");
        check(state.status.find("block") != std::string::npos,
            "the block key chip names the trigger block");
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
        // 1.38.0: the reset button arms on the first click and resets on the
        // second; leaving the page disarms it.
        const int resetsBefore = host.resets;
        state.resetArmed = false;
        menu::build(host, state, clickAt(menu::layout::reset()), list);
        check(host.resets == resetsBefore && state.resetArmed,
            "info: the first reset click only arms the button");
        check(state.status.find("click reset again") != std::string::npos,
            "info: the armed reset button explains the second click");
        menu::build(host, state, clickAt(menu::layout::reset()), list);
        check(host.resets == resetsBefore + 1 && !state.resetArmed,
            "info: the second reset click resets the settings");
        check(state.status == "settings reset to defaults", "info: the reset status is shown");
        menu::build(host, state, clickAt(menu::layout::reset()), list);
        check(state.resetArmed, "info: the reset button arms again after a reset");
        // 1.51.0: copy report copies a short text for a bug report.
        bool sawReportNote = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "version and process state") sawReportNote = true;
        check(sawReportNote, "info: the copy report note is drawn");
        host.copiedText.clear();
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 528.f, 170.f, 28.f }), list);
        check(state.status == "copied to clipboard", "info: copy report shows the copy status");
        check(host.copiedText.find("combat-wraith") != std::string::npos
                && host.copiedText.find("players 0") != std::string::npos
                && host.copiedText.find("patches 0/0") != std::string::npos
                && host.copiedText.find("aim 0x1234ABCD") != std::string::npos,
            "info: the copied report names the version, players, patches and aim target");
        menu::build(host, state, clickAt(menu::layout::nav(0)), list);
        check(!state.resetArmed, "info: leaving the page disarms the reset button");
    }

    // 1.69.0: the info page shows one repo agent line in dark and light mode.
    {
        app::gSet.uiMode = 1;
        menu::State state;
        state.page = 5;
        app::gSet.dark = true;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawAgent = false;
        for (const draw::Text& text : list.texts)
            if (text.text == host.agent) sawAgent = true;
        check(sawAgent, "info: the repo agent line is drawn in dark mode");
        app::gSet.dark = false;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        sawAgent = false;
        for (const draw::Text& text : list.texts)
            if (text.text == host.agent) sawAgent = true;
        check(sawAgent, "info: the repo agent line is drawn in light mode");
        app::gSet.dark = true;
        // A long line is elided to the strip width instead of running off it.
        host.agent = "agent: " + std::string(90, 'x') + " · hit rate 50% (1/2) · 0 blocked";
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawShort = false;
        for (const draw::Text& text : list.texts)
            if (text.text.size() > 6 && text.text.substr(text.text.size() - 3) == "...") sawShort = true;
        check(sawShort, "info: a long repo agent line is elided");
        host.agent = "agent: fix version docs · hit rate 67% (4/6) · 1 blocked";
    }

    // 1.12.0: the binds page lists every overlay key and the replay keys a
    // viewer reaches for first. It lives in advanced mode only.
    {
        menu::State state;
        list.clear();
        menu::build(host, state, clickAt(menu::layout::nav(7)), list);
        check(state.page == 7, "the rail switches to binds");
        bool sawTitle = false, sawOverlayKey = false, sawPanic = false, sawSpace = false, sawHeat = false;
        bool sawBlock = false, sawKeyList = false, sawProfile = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "binds") sawTitle = true;
            if (text.text == "overlay toggle") sawOverlayKey = true;
            if (text.text == "panic hide") sawPanic = true;
            if (text.text == "block") sawBlock = true;
            if (text.text == "profile") sawProfile = true;
            if (text.text == "key list") sawKeyList = true;
            if (text.text == "Space") sawSpace = true;
            if (text.text == "damage heatmap") sawHeat = true;
        }
        check(sawTitle, "the binds page paints its title");
        check(sawOverlayKey, "the binds page lists the overlay toggle key");
        check(sawPanic, "the binds page lists the panic hide key");
        check(sawBlock, "the binds page lists the block key");
        check(sawProfile, "the binds page lists the profile key row");
        check(sawKeyList, "the binds page lists the key list switch");
        check(sawSpace && sawHeat, "the binds page lists the replay keys");
        // 1.54.0: the profile row joins the overlay card, so the key list
        // switch is row 7 at y 350..377 and the replay card sits at 398..594.
        float bindsBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 398.f) bindsBottom = r.y + r.h;
        check(bindsBottom > 0.f && bindsBottom <= 596.f,
            "binds: the replay card ends above the status toast");
        app::gSet.keyList = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 350.f, 374.f, 27.f }), list);
        check(app::gSet.keyList.load(), "binds: the key list row turns the panel on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 350.f, 374.f, 27.f }), list);
        check(!app::gSet.keyList.load(), "binds: the key list row turns the panel off");
        const draw::Rect last = menu::layout::nav(7);
        const draw::Rect pager = menu::layout::pager();
        check(last.y + last.h <= pager.y, "the eighth rail slot stays above the page pager");
        for (const draw::Text& text : list.texts)
            check(text.y + text.size <= menu::kHeight, "binds: a label left the panel");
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

    // 1.20.0: the crosshair page. Advanced mode lists it in the rail, simple
    // mode hides the page and keeps one crosshair card on the visuals page.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(8), "crosshair: advanced mode lists the crosshair page");
        app::gSet.crosshair = true; app::gSet.crosshairStyle = 0; app::gSet.crosshairColor = 0;
        app::gSet.crosshairLength = 8.f; app::gSet.crosshairGap = 4.f;
        app::gSet.crosshairThickness = 2.f; app::gSet.crosshairDot = true; app::gSet.crosshairOutline = true;
        app::gSet.crosshairBreathe = false; app::gSet.crosshairEdge = 2;
        app::gSet.crosshairShadow = false; app::gSet.crosshairOpacity = 100.f;
        menu::State state;
        state.page = 8;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        check(state.page == 8, "crosshair: the crosshair page stays open");
        bool sawTitle = false, sawLength = false, sawOutline = false, sawStyles = false, sawOpacity = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "crosshair") sawTitle = true;
            if (text.text == "length") sawLength = true;
            if (text.text == "outline") sawOutline = true;
            if (text.text == "opacity") sawOpacity = true;
            if (text.text == "circle" && text.y > 190.f && text.y < 225.f) sawStyles = true;
        }
        check(sawTitle && sawLength && sawOutline, "crosshair: the page draws the master and shape cards");
        check(sawOpacity, "crosshair: the shape card draws the opacity row");
        check(sawStyles, "crosshair: the style segment lists circle in the look card");
        // 1.28.0: ten shape rows at 28 px end at 620, above the footer hints at 624.
        float shapeBottom = 0.f;
        for (const draw::Rect& r : list.rects) {
            if (r.x == 178.f && r.w == 374.f && r.y >= 280.f && r.y + r.h > shapeBottom)
                shapeBottom = r.y + r.h;
        }
        check(shapeBottom > 600.f && shapeBottom <= 622.f,
            "crosshair: the shape card keeps ten rows above the footer hints");
        // Rail slot 8 opens the page.
        menu::State fromRail;
        list.clear();
        menu::build(host, fromRail, clickAt(menu::layout::nav(8)), list);
        check(fromRail.page == 8, "crosshair: the rail slot opens the crosshair page");
        // Row 0 toggle: off, then on again.
        menu::build(host, state, clickAt(draw::Rect{ 190.f, 164.f, 200.f, 28.f }), list);
        check(!app::gSet.crosshair.load(), "crosshair: the toggle turns the crosshair off");
        menu::build(host, state, clickAt(draw::Rect{ 190.f, 164.f, 200.f, 28.f }), list);
        check(app::gSet.crosshair.load(), "crosshair: a second click turns it back on");
        // Row 1 style segment: second cell is dot.
        menu::build(host, state, clickAt(draw::Rect{ 285.f, 200.f, 40.f, 18.f }), list);
        check(app::gSet.crosshairStyle.load() == 1, "crosshair: the style segment picks dot");
        // Row 2 colour segment: last cell is yellow.
        // 1.22.1: seven cells of 348/7 px; yellow is the sixth cell, rgb the seventh.
        menu::build(host, state, clickAt(draw::Rect{ 460.f, 234.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairColor.load() == 5, "crosshair: the colour segment picks yellow");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 234.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairColor.load() == 6, "crosshair: the colour segment picks rgb");
        // 1.26.0: pressing the rgb cell again cycles the hue speed normal -> fast -> slow.
        check(app::gSet.crosshairRgbSpeed.load() == 0, "crosshair: rgb speed starts normal");
        bool sawSpeedHint = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "rgb speed: normal (click rgb)") sawSpeedHint = true;
        }
        check(sawSpeedHint, "crosshair: the look card hint names the rgb speed when rgb is armed");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 234.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairColor.load() == 6 && app::gSet.crosshairRgbSpeed.load() == 1,
            "crosshair: a second press on rgb switches the speed to fast");
        // 1.27.0: the hint previews this frame's click, so the fast speed shows
        // on the press frame and not one repaint later.
        bool sawFastHint = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "rgb speed: fast (click rgb)") sawFastHint = true;
        }
        check(sawFastHint, "crosshair: the fast hint shows on the same frame as the press");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 234.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairRgbSpeed.load() == 2, "crosshair: a third press switches the speed to slow");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 234.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairRgbSpeed.load() == 0, "crosshair: a fourth press returns the speed to normal");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 234.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairRgbSpeed.load() == 1, "crosshair: the rgb speed can be left on fast");
        app::gSet.crosshairColor = 6; app::gSet.crosshairRgbSpeed = 0;
        // 1.28.0: the shape card rows are 28 px high starting at y=327; the tenth
        // row is the opacity slider (row 9, y 579..607).
        // Shape card: drag the length slider to the right end, gap and thickness to the left end.
        menu::build(host, state, clickAt(draw::Rect{ 452.f, 338.f, 10.f, 6.f }), list);
        check(app::gSet.crosshairLength.load() > 25.f, "crosshair: dragging the length slider raises the arm length");
        menu::build(host, state, clickAt(draw::Rect{ 304.f, 366.f, 6.f, 6.f }), list);
        check(app::gSet.crosshairGap.load() < 1.f, "crosshair: dragging the gap slider lowers the gap");
        menu::build(host, state, clickAt(draw::Rect{ 304.f, 394.f, 6.f, 6.f }), list);
        check(app::gSet.crosshairThickness.load() < 1.5f, "crosshair: dragging the thickness slider lowers the thickness");
        // Toggles on rows 3 and 4 of the shape card: the centre dot and the outline.
        menu::build(host, state, clickAt(draw::Rect{ 190.f, 411.f, 200.f, 28.f }), list);
        check(!app::gSet.crosshairDot.load(), "crosshair: the centre dot row turns the dot off");
        menu::build(host, state, clickAt(draw::Rect{ 190.f, 439.f, 200.f, 28.f }), list);
        check(!app::gSet.crosshairOutline.load(), "crosshair: the outline row turns the outline off");

        // 1.21.0: the preset segment (row 5 of the shape card) sets every value at once.
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 472.f, 46.f, 18.f }), list);
        check(app::gSet.crosshairStyle.load() == 2, "crosshair: the ring preset picks the circle style");
        check(app::gSet.crosshairColor.load() == 2, "crosshair: the ring preset picks cyan");
        check(app::gSet.crosshairLength.load() == 6.f && app::gSet.crosshairGap.load() == 6.f,
            "crosshair: the ring preset sets length and gap");
        check(app::gSet.crosshairDot.load() && app::gSet.crosshairOutline.load(),
            "crosshair: the ring preset keeps the dot and the outline on");
        // 1.23.0: row 6 of the shape card is the breathe switch; a preset leaves it alone.
        check(!app::gSet.crosshairBreathe.load(), "crosshair: breathe starts off");
        bool sawBreathe = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "breathe") sawBreathe = true;
        }
        check(sawBreathe, "crosshair: the shape card draws the breathe row");
        // 1.24.0: row 7 of the shape card is the outline edge slider.
        bool sawEdge = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "outline px") sawEdge = true;
        }
        check(sawEdge, "crosshair: the shape card draws the outline px row");
        check(app::gSet.crosshairEdge.load() == 2, "crosshair: the outline edge starts at two pixels");
        menu::build(host, state, clickAt(draw::Rect{ 452.f, 534.f, 10.f, 6.f }), list);
        check(app::gSet.crosshairEdge.load() >= 5, "crosshair: dragging the outline slider to the right raises the edge");
        menu::build(host, state, clickAt(draw::Rect{ 304.f, 534.f, 6.f, 6.f }), list);
        check(app::gSet.crosshairEdge.load() <= 2, "crosshair: dragging the outline slider to the left lowers the edge");
        app::gSet.crosshairEdge = 2;
        // 1.25.0: row 8 of the shape card is the shadow switch; a preset leaves it alone.
        check(!app::gSet.crosshairShadow.load(), "crosshair: shadow starts off");
        bool sawShadow = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "shadow") sawShadow = true;
        }
        check(sawShadow, "crosshair: the shape card draws the shadow row");
        menu::build(host, state, clickAt(draw::Rect{ 190.f, 551.f, 200.f, 28.f }), list);
        check(app::gSet.crosshairShadow.load(), "crosshair: the shadow row turns the shadow on");
        menu::build(host, state, clickAt(draw::Rect{ 190.f, 551.f, 200.f, 28.f }), list);
        check(!app::gSet.crosshairShadow.load(), "crosshair: a second click turns the shadow off");
        menu::build(host, state, clickAt(draw::Rect{ 190.f, 495.f, 200.f, 28.f }), list);
        check(app::gSet.crosshairBreathe.load(), "crosshair: the breathe row turns the breathe on");
        menu::build(host, state, clickAt(draw::Rect{ 190.f, 495.f, 200.f, 28.f }), list);
        check(!app::gSet.crosshairBreathe.load(), "crosshair: a second click turns the breathe off");
        // 1.28.0: row 9 is the opacity slider, 20..100 percent, 100 by default.
        check(app::gSet.crosshairOpacity.load() == 100.f, "crosshair: opacity starts at 100 percent");
        menu::build(host, state, clickAt(draw::Rect{ 304.f, 590.f, 6.f, 6.f }), list);
        check(app::gSet.crosshairOpacity.load() >= 20.f && app::gSet.crosshairOpacity.load() < 25.f,
            "crosshair: dragging the opacity slider to the left lowers it to about 20 percent");
        menu::build(host, state, clickAt(draw::Rect{ 452.f, 590.f, 10.f, 6.f }), list);
        check(app::gSet.crosshairOpacity.load() > 90.f && app::gSet.crosshairOpacity.load() <= 100.f,
            "crosshair: dragging the opacity slider to the right raises it near 100 percent");
        app::gSet.crosshairOpacity = 100.f;
        check(app::gSet.crosshairOpacity.load() == 100.f, "crosshair: opacity resets to 100 percent");
        // The same edits at 150% must land on the same controls.
        app::gSet.crosshairStyle = 0;
        menu::State zoomed;
        zoomed.page = 8;
        menu::build(host, zoomed, clickAt(draw::Rect{ 285.f, 200.f, 40.f, 18.f }, 1.5f), list, 1.5f);
        check(app::gSet.crosshairStyle.load() == 1, "crosshair: the style segment works at 150%");

        // Reset the crosshair to its defaults for the simple-mode checks below.
        app::gSet.crosshair = true; app::gSet.crosshairStyle = 0; app::gSet.crosshairColor = 0;
        app::gSet.crosshairLength = 8.f; app::gSet.crosshairGap = 4.f;
        app::gSet.crosshairThickness = 2.f; app::gSet.crosshairDot = true; app::gSet.crosshairOutline = true;
        app::gSet.crosshairBreathe = false; app::gSet.crosshairEdge = 2; app::gSet.crosshairShadow = false; app::gSet.crosshairOpacity = 100.f; app::gSet.crosshairRgbSpeed = 0;
    }

    // 1.20.0: simple mode hides the page but keeps one crosshair card on visuals.
    {
        app::gSet.uiMode = 0;
        check(!menu::pageVisible(8), "crosshair: simple mode hides the crosshair page");
        menu::State fallback;
        fallback.page = 8;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "crosshair: simple mode falls back to visuals from page 8");
        menu::State simple;
        list.clear();
        menu::build(host, simple, draw::Input{}, list);
        bool sawCard = false, sawDot = false, sawYellow = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "crosshair") sawCard = true;
            if (text.text == "dot" && text.y > 380.f) sawDot = true;
            if (text.text == "yellow" && text.y > 420.f) sawYellow = true;
        }
        check(sawCard && sawDot && sawYellow, "crosshair: simple visuals shows the crosshair card with style and colour");
        // Row 1 style cell (dot) and row 2 colour cell (yellow) of the simple card.
        menu::build(host, simple, clickAt(draw::Rect{ 285.f, 400.f, 40.f, 18.f }), list);
        check(app::gSet.crosshairStyle.load() == 1, "crosshair: simple card picks the dot style");
        menu::build(host, simple, clickAt(draw::Rect{ 460.f, 434.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairColor.load() == 5, "crosshair: simple card picks yellow");
        menu::build(host, simple, clickAt(draw::Rect{ 500.f, 434.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairColor.load() == 6, "crosshair: simple card picks rgb");
        // 1.27.0: the simple card names the rgb speed on the same frame rgb is
        // armed, and pressing rgb again cycles it like the advanced look card.
        auto simpleHint = [&](const char* wanted) {
            for (const draw::Text& text : list.texts) {
                if (text.text == wanted) return true;
            }
            return false;
        };
        check(simpleHint("rgb speed: normal (click rgb)"),
            "crosshair: simple card hint names the rgb speed when rgb is armed");
        check(app::gSet.crosshairRgbSpeed.load() == 0, "crosshair: simple card rgb speed starts normal");
        menu::build(host, simple, clickAt(draw::Rect{ 500.f, 434.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairRgbSpeed.load() == 1, "crosshair: simple card second rgb press switches the speed to fast");
        check(simpleHint("rgb speed: fast (click rgb)"),
            "crosshair: simple card hint names the fast speed on the press frame");
        menu::build(host, simple, clickAt(draw::Rect{ 500.f, 434.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairRgbSpeed.load() == 2, "crosshair: simple card third rgb press switches the speed to slow");
        menu::build(host, simple, clickAt(draw::Rect{ 500.f, 434.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairRgbSpeed.load() == 0, "crosshair: simple card fourth rgb press returns to normal");
        // A fixed colour keeps the speed untouched and drops the speed hint.
        menu::build(host, simple, clickAt(draw::Rect{ 500.f, 434.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairRgbSpeed.load() == 1, "crosshair: simple card leaves the speed on fast");
        menu::build(host, simple, clickAt(draw::Rect{ 460.f, 434.f, 24.f, 18.f }), list);
        check(app::gSet.crosshairColor.load() == 5 && app::gSet.crosshairRgbSpeed.load() == 1,
            "crosshair: simple card fixed colour keeps the rgb speed");
        list.clear();
        menu::build(host, simple, draw::Input{}, list);
        check(!simpleHint("rgb speed: fast (click rgb)"),
            "crosshair: simple card fixed colour hides the speed hint");
        app::gSet.crosshairRgbSpeed = 0;
        app::gSet.crosshairColor = 6;
        // The card sits below the elements card and does not overlap it.
        menu::build(host, simple, clickAt(draw::Rect{ 190.f, 364.f, 200.f, 28.f }), list);
        check(!app::gSet.crosshair.load(), "crosshair: simple card toggle turns the crosshair off");
        app::gSet.crosshair = true; app::gSet.crosshairStyle = 0; app::gSet.crosshairColor = 0;
        app::gSet.uiMode = 1;
    }

    // 1.20.0: the crosshair page and the simple visuals card fit the 390 px frame.
    {
        for (int mode = 0; mode < 2; ++mode) {
            app::gSet.uiMode = mode;
            menu::State state;
            state.page = mode == 1 ? 8 : 0;
            list.clear();
            menu::build(host, state, draw::Input{}, list);
            const menu::Fit fit = menu::fitFor(390.f, 844.f);
            menu::transform(list, fit.scale);
            for (const draw::Rect& r : list.rects)
                check(r.x >= 0.f && r.y >= 0.f && r.x + r.w <= 390.f && r.y + r.h <= 844.f,
                    "crosshair: a rectangle left the 390 px frame");
            for (const draw::Text& t : list.texts) {
                const float w = static_cast<float>(t.text.size()) * t.size * 0.52f;
                check(t.x >= 0.f && t.y >= 0.f && t.x + w <= 390.f && t.y + t.size <= 844.f,
                    "crosshair: a label left the 390 px frame");
            }
            list.clear();
        }
        app::gSet.uiMode = 1;
    }

    // UI refresh: keycap footer, 24 px page title, accent selected state,
    // card top edge, brand mark, solid toast and the sliding rail bar.
    {
        app::gSet.uiMode = 1;
        app::gSet.dark = true;
        app::gSet.accent = 0;
        app::gSet.crosshair = true;
        app::gSet.crosshairStyle = 0;
        app::gSet.crosshairColor = 0;
        app::gSet.crosshairRgbSpeed = 0;
        menu::State state;
        state.page = 8;
        list.clear();
        menu::build(host, state, draw::Input{}, list);

        bool sawTitle24 = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "crosshair" && text.size == 24.f) sawTitle24 = true;
        check(sawTitle24, "ui: the page title uses the 24 px step");

        bool sawKeycapMenu = false, sawKeycapAim = false, sawKeycapTrigger = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "menu" && text.y >= menu::kHeight - 24.f) sawKeycapMenu = true;
            if (text.text == "aim" && text.y >= menu::kHeight - 24.f) sawKeycapAim = true;
            if (text.text == "trigger" && text.y >= menu::kHeight - 24.f) sawKeycapTrigger = true;
        }
        check(sawKeycapMenu && sawKeycapAim && sawKeycapTrigger,
            "ui: the footer paints the three keycap labels");

        bool darkSelected = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "cross" && text.color.r < 40 && text.color.g < 40 && text.color.b < 40)
                darkSelected = true;
        check(darkSelected, "ui: the selected segment uses dark ink on the accent fill");

        bool accentCell = false;
        for (const draw::Rect& r : list.rects)
            if (r.fill.r == 203 && r.fill.g == 213 && r.fill.b == 225 && r.h == 24.f)
                accentCell = true;
        check(accentCell, "ui: the selected segment cell is filled with the accent");

        bool topEdge = false;
        for (const draw::Line& l : list.lines)
            if (l.y1 == 123.5f && l.y2 == 123.5f && l.x1 == 188.f) topEdge = true;
        check(topEdge, "ui: cards draw the one pixel top edge");

        int brandLines = 0;
        for (const draw::Line& l : list.lines) {
            if (l.x1 >= 20.f && l.x1 <= 44.f && l.x2 >= 20.f && l.x2 <= 44.f
                && l.y1 >= 15.f && l.y1 <= 39.f && l.y2 >= 15.f && l.y2 <= 39.f)
                ++brandLines;
        }
        check(brandLines >= 4, "ui: the brand tile draws the W mark");

        state.status = "settings saved";
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool solidToast = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.y == menu::kHeight - 68.f && r.fill.a == 255) solidToast = true;
        check(solidToast, "ui: the status toast is opaque over a card");

        // 1.43.0: the toast hides after four seconds on a running clock, so it
        // never sits over the bottom rows forever.
        struct ToastClock : TestHost {
            float t = 0.f;
            float animationTime() const override { return t; }
        };
        ToastClock toastClock;
        menu::State toastState;
        toastState.page = 0;
        toastClock.t = 10.f;
        toastState.status = "settings saved";
        list.clear();
        menu::build(toastClock, toastState, draw::Input{}, list);
        bool toastAt10 = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.y == menu::kHeight - 68.f && r.fill.a == 255) toastAt10 = true;
        check(toastAt10, "toast: a fresh status shows");
        toastClock.t = 15.f;
        list.clear();
        menu::build(toastClock, toastState, draw::Input{}, list);
        bool toastAt15 = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.y == menu::kHeight - 68.f && r.fill.a == 255) toastAt15 = true;
        check(!toastAt15, "toast: the status hides after four seconds");
        toastClock.t = 20.f;
        toastState.status = "settings saved";
        list.clear();
        menu::build(toastClock, toastState, draw::Input{}, list);
        bool toastAgain = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.y == menu::kHeight - 68.f && r.fill.a == 255) toastAgain = true;
        check(toastAgain, "toast: the same status shows again after it hides");

        struct RailClock : TestHost {
            float t = 0.f;
            float animationTime() const override { return t; }
        };
        RailClock clock;
        const auto barY = [](const draw::List& l) {
            for (const draw::Rect& r : l.rects)
                if (r.x == 12.f && r.w == 3.f && r.h == 3.f) return r.y;
            return -1.f;
        };
        clock.t = 10.f;
        menu::State railState;
        railState.page = 0;
        list.clear();
        menu::build(clock, railState, draw::Input{}, list);
        const float atVisuals = barY(list);
        railState.page = 1;
        list.clear();
        menu::build(clock, railState, draw::Input{}, list);
        const float start = barY(list);
        clock.t = 10.09f;
        list.clear();
        menu::build(clock, railState, draw::Input{}, list);
        const float mid = barY(list);
        clock.t = 10.2f;
        list.clear();
        menu::build(clock, railState, draw::Input{}, list);
        const float end = barY(list);
        const float barInset = (menu::layout::nav(0).h - 3.f) * 0.5f;
        check(atVisuals == menu::layout::nav(0).y + barInset, "ui: the rail bar starts on visuals");
        check(start == menu::layout::nav(0).y + barInset, "ui: the rail bar leaves from the old slot");
        check(mid > start && mid < end, "ui: the rail bar slides between slots");
        check(end == menu::layout::nav(1).y + barInset, "ui: the rail bar lands on the new slot");
    }

    // 1.30.0: offscreen arrows toggle on the visuals page.
    {
        app::gSet.uiMode = 1;
        app::gSet.offscreen = false;
        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawOffscreen = false;
        for (const draw::Text& text : list.texts)
            if (text.text == "offscreen arrows") sawOffscreen = true;
        check(sawOffscreen, "visuals: the offscreen arrows row is drawn");
        // 1.41.0: health text moved in, so offscreen arrows is row 10 at
        // y 441..469.
        menu::build(host, state, clickAt(draw::Rect{ 200.f, 441.f, 120.f, 28.f }), list);
        check(app::gSet.offscreen.load(), "visuals: the offscreen arrows row turns the arrows on");
        menu::build(host, state, clickAt(draw::Rect{ 200.f, 441.f, 120.f, 28.f }), list);
        check(!app::gSet.offscreen.load(), "visuals: a second click turns the arrows off");
    }

    // 1.30.0: aim priority segment on the aim page, in simple and advanced
    // mode, and the aim and trigger cards still end above the footer.
    {
        app::gSet.uiMode = 1;
        app::gSet.aimPriority = 0;
        menu::State state;
        state.page = 1;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawCross = false, sawNearest = false, sawHealth = false, sawCustom = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "crosshair" && text.size == 15.f && text.y > 360.f) sawCross = true;
            if (text.text == "nearest") sawNearest = true;
            if (text.text == "health") sawHealth = true;
            if (text.text == "custom: no preset") sawCustom = true;
        }
        check(sawCross && sawNearest && sawHealth,
            "aim: the priority segment lists crosshair, nearest and health");
        check(sawCustom, "aim: the custom preset note sits in the card hint");
        float bottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.h > 100.f && r.y + r.h > bottom)
                bottom = r.y + r.h;
        check(bottom <= 640.f, "aim: the aim and trigger cards end above the footer");
        // 1.41.0: priority segment row 7: x 191..539, three cells of 116;
        // y 357..385. 1.65.0: four cells of 87, the last one is combined.
        menu::build(host, state, clickAt(draw::Rect{ 278.f, 357.f, 87.f, 28.f }), list);
        check(app::gSet.aimPriority.load() == 1, "aim: the nearest cell picks priority 1");
        menu::build(host, state, clickAt(draw::Rect{ 365.f, 357.f, 87.f, 28.f }), list);
        check(app::gSet.aimPriority.load() == 2, "aim: the health cell picks priority 2");
        menu::build(host, state, clickAt(draw::Rect{ 452.f, 357.f, 87.f, 28.f }), list);
        check(app::gSet.aimPriority.load() == 3, "aim: the combined cell picks priority 3");
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 357.f, 87.f, 28.f }), list);
        check(app::gSet.aimPriority.load() == 0, "aim: the crosshair cell picks priority 0");

        app::gSet.uiMode = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool simpleHealth = false, simpleCombined = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "health") simpleHealth = true;
            if (text.text == "combined") simpleCombined = true;
        }
        check(simpleHealth && simpleCombined, "simple aim: the priority segment is drawn");
        // Aim card at 122, row 4 segment at 297..325.
        menu::build(host, state, clickAt(draw::Rect{ 365.f, 297.f, 87.f, 28.f }), list);
        check(app::gSet.aimPriority.load() == 2, "simple aim: the health cell picks priority 2");
        menu::build(host, state, clickAt(draw::Rect{ 452.f, 297.f, 87.f, 28.f }), list);
        check(app::gSet.aimPriority.load() == 3, "simple aim: the combined cell picks priority 3");
        app::gSet.aimPriority = 0;
        app::gSet.uiMode = 1;
    }

    // 1.37.0: max step and deadzone moved to the tuning page (advanced).
    {
        app::gSet.uiMode = 1;
        app::gSet.aimMaxStep = 0.f;
        app::gSet.aimDeadzone = 0.f;
        menu::State state;
        state.page = 1;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawStep = false, sawZone = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "max step") sawStep = true;
            if (text.text == "deadzone") sawZone = true;
        }
        check(!sawStep && !sawZone, "aim: max step and deadzone moved off the aim page");
        state.page = 9;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        sawStep = false;
        sawZone = false;
        for (const draw::Text& text : list.texts) {
            if (text.text == "max step") sawStep = true;
            if (text.text == "deadzone") sawZone = true;
        }
        check(sawStep && sawZone, "tuning: the max step and deadzone rows are drawn");
        // 1.39.0: rows are 28 px high. Row 5 track: x 303..467, y 312..318.
        // Half way is 100 px.
        // 1.48.0: rows are 27 px high, so max step is row 6 at track y
        // 333.5..339.5 and deadzone is row 7 at track y 360.5..366.5.
        draw::Input drag;
        drag.mouseX = 385.f;
        drag.mouseY = 336.5f;
        drag.down = true;
        menu::build(host, state, drag, list);
        check(app::gSet.aimMaxStep.load() > 90.f && app::gSet.aimMaxStep.load() < 110.f,
            "tuning: a drag on the max step track sets the cap");
        // Row 7 track: y 360.5..366.5. Half way is 10 px.
        drag.mouseY = 363.5f;
        menu::build(host, state, drag, list);
        check(app::gSet.aimDeadzone.load() > 9.f && app::gSet.aimDeadzone.load() < 11.f,
            "tuning: a drag on the deadzone track sets the radius");
        app::gSet.aimMaxStep = 0.f;
        app::gSet.aimDeadzone = 0.f;
    }

    // 1.30.0: live crosshair preview. It draws the sight in the simple visuals
    // panel and in the crosshair page header, with the colour, opacity, drop
    // shade and breathe the overlay uses.
    {
        app::gSet.uiMode = 0;
        app::gSet.crosshair = true;
        app::gSet.crosshairStyle = 0;
        app::gSet.crosshairLength = 8.f;
        app::gSet.crosshairGap = 4.f;
        app::gSet.crosshairThickness = 2.f;
        app::gSet.crosshairDot = true;
        app::gSet.crosshairOutline = true;
        app::gSet.crosshairBreathe = false;
        app::gSet.crosshairShadow = false;
        app::gSet.crosshairOpacity = 100.f;
        app::gSet.crosshairRgbSpeed = 0;
        app::gSet.crosshairColor = 3; // red

        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool band = false;
        int redArms = 0;
        int redDots = 0;
        bool label = false;
        for (const draw::Rect& r : list.rects)
            if (r.fill.r == 214 && r.fill.g == 220 && r.fill.b == 230
                && r.y >= 488.f && r.y <= 608.f)
                band = true;
        for (const draw::Line& l : list.lines) {
            if (l.y1 < 488.f || l.y1 > 608.f || l.y2 < 488.f || l.y2 > 608.f) continue;
            if (l.color.r == 255 && l.color.g == 80 && l.color.b == 80 && l.color.a == 255)
                ++redArms;
        }
        for (const draw::Circle& c : list.circles)
            if (c.filled && c.color.r == 255 && c.color.g == 80 && c.color.b == 80
                && c.y >= 488.f && c.y <= 608.f)
                ++redDots;
        for (const draw::Text& t : list.texts)
            if (t.y >= 488.f && t.y < 520.f && t.text.rfind("preview", 0) == 0) label = true;
        check(band, "preview: the simple visuals page draws the bright band");
        check(redArms >= 4, "preview: the simple visuals page draws all four red arms");
        check(redDots >= 1, "preview: the centre dot follows the colour");
        check(label, "preview: the simple visuals page names the panel");
        bool panelFits = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 488.f && r.h == 104.f)
                panelFits = r.y + r.h <= 596.f;
        check(panelFits, "preview: the simple visuals panel ends above the status toast");

        // Opacity scales the preview alpha the same way the overlay does.
        app::gSet.crosshairOpacity = 20.f;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        int dimArms = 0;
        for (const draw::Line& l : list.lines) {
            if (l.y1 < 488.f || l.y1 > 608.f || l.y2 < 488.f || l.y2 > 608.f) continue;
            if (l.color.r == 255 && l.color.g == 80 && l.color.b == 80 && l.color.a == 51)
                ++dimArms;
        }
        check(dimArms >= 4, "preview: opacity scales the preview arms");
        app::gSet.crosshairOpacity = 100.f;

        // Shadow draws a wider dark copy under the arms.
        app::gSet.crosshairShadow = true;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool shade = false;
        for (const draw::Line& l : list.lines) {
            if (l.y1 < 488.f || l.y1 > 608.f || l.y2 < 488.f || l.y2 > 608.f) continue;
            if (l.color.r == 0 && l.color.g == 0 && l.color.b == 0
                && l.color.a == xhair::shadowAlpha && l.width > xhair::outlineWidth(2.f, 2))
                shade = true;
        }
        check(shade, "preview: the shadow draws under the arms");
        app::gSet.crosshairShadow = false;

        // Advanced crosshair page: the same preview sits in the header band.
        app::gSet.uiMode = 1;
        state.page = 8;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        int headerArms = 0;
        bool previewText = false;
        for (const draw::Line& l : list.lines) {
            if (l.x1 < 404.f || l.x1 > 552.f || l.x2 < 404.f || l.x2 > 552.f) continue;
            if (l.y1 < 60.f || l.y1 > 118.f || l.y2 < 60.f || l.y2 > 118.f) continue;
            if (l.color.r == 255 && l.color.g == 80 && l.color.b == 80 && l.color.a == 255)
                ++headerArms;
        }
        for (const draw::Text& t : list.texts)
            if (t.text == "preview" && t.x >= 404.f && t.y >= 60.f && t.y <= 118.f)
                previewText = true;
        check(headerArms >= 4, "preview: the crosshair page draws the arms in the header");
        check(previewText, "preview: the crosshair page labels the header preview");

        // Breathe follows the host clock: at the half period the arms are
        // shorter than at the start.
        struct PreviewClock : TestHost {
            float t = 0.f;
            float animationTime() const override { return t; }
        };
        PreviewClock clock;
        app::gSet.uiMode = 0;
        state = menu::State{};
        state.page = 0;
        app::gSet.crosshairBreathe = true;
        app::gSet.crosshairColor = 0;
        clock.t = 10.f;
        list.clear();
        menu::build(clock, state, draw::Input{}, list);
        clock.t = 10.4f; // 10.4 / 1.6 = 6.5 -> shortest arm
        list.clear();
        menu::build(clock, state, draw::Input{}, list);
        float shortArm = 0.f;
        for (const draw::Line& l : list.lines) {
            if (l.y1 < 488.f || l.y1 > 608.f || l.y2 < 488.f || l.y2 > 608.f) continue;
            if (l.color.r == 245 && l.color.g == 245 && l.color.b == 245 && l.color.a == 255)
                shortArm = std::max(shortArm, std::fabs(l.x2 - l.x1));
        }
        clock.t = 11.2f; // 11.2 / 1.6 = 7 -> full arm
        list.clear();
        menu::build(clock, state, draw::Input{}, list);
        float fullArm = 0.f;
        for (const draw::Line& l : list.lines) {
            if (l.y1 < 488.f || l.y1 > 608.f || l.y2 < 488.f || l.y2 > 608.f) continue;
            if (l.color.r == 245 && l.color.g == 245 && l.color.b == 245 && l.color.a == 255)
                fullArm = std::max(fullArm, std::fabs(l.x2 - l.x1));
        }
        check(shortArm > 6.f && shortArm < 7.5f && fullArm > 7.5f && fullArm <= 8.1f,
            "preview: breathe shortens the preview arms with the clock");
        app::gSet.crosshairBreathe = false;
        app::gSet.crosshairColor = 0;
        app::gSet.uiMode = 1;
    }

    // 1.33.0 UI polish: the rail label, the dividers, the status pill, the
    // update steps, the busy bar, the hover lift and the slider knob. All of
    // this is visual; the logic stays the same.
    {
        app::gSet.uiMode = 1;
        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool pagesLabel = false, railLine = false, footerLine = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "pages" && t.x == 16.f && t.y == 57.f && t.size == 11.f) pagesLabel = true;
        for (const draw::Line& l : list.lines) {
            if (l.y1 == 580.f && l.y2 == 580.f && l.x1 == 12.f && l.x2 == 146.f) railLine = true;
            if (l.y1 == 632.f && l.y2 == 632.f && l.x1 == 178.f && l.x2 == 552.f) footerLine = true;
        }
        check(pagesLabel, "rail: a small label names the page list");
        check(railLine, "rail: a hairline separates the list from the mode switch");
        check(footerLine, "footer: a hairline separates the body from the footer");
    }

    {
        app::gSet.uiMode = 1;
        menu::State state;
        state.page = 0;
        draw::Input drag;
        drag.mouseX = 385.f;
        // 1.41.0: the visuals elements card uses 28 px rows; max distance is
        // row 11, track y 480..486.
        // 1.48.0: rows are 27 px high, so max distance is row 11 at track y
        // 468.5..474.5.
        drag.mouseY = 471.5f;
        drag.down = true;
        list.clear();
        menu::build(host, state, drag, list);
        bool bigKnob = false;
        for (const draw::Circle& dot : list.circles)
            if (dot.radius == 7.4f) bigKnob = true;
        check(bigKnob, "slider: the knob grows while it is dragged");
    }

    {
        app::gSet.uiMode = 1;
        menu::State state;
        state.page = 6;
        host.info = wraith::update::Info{};
        host.info.installed = "1.0.0";
        host.info.latest = "v9.9.9";
        host.info.status = wraith::update::Status::Available;
        host.info.assetName = "CombatWraith-9.9.9-windows-x64.zip";
        host.info.assetUrl = "https://github.com/ezurinho/combat-wraith/releases/download/v9.9.9/CombatWraith-9.9.9-windows-x64.zip";
        host.info.sumsUrl = "https://github.com/ezurinho/combat-wraith/releases/download/v9.9.9/SHA256SUMS.txt";
        host.info.staged = "ready";
        host.info.stagedDir = "C:\\Temp\\staging\\9.9.9";
        list.clear();
        menu::build(host, state, draw::Input{}, list);

        bool sawPill = false, sawCheck = false, sawVerify = false, sawInstall = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "update available" && t.size == 13.f) sawPill = true;
            if (t.text == "1 check") sawCheck = true;
            if (t.text == "2 verify") sawVerify = true;
            if (t.text == "3 install") sawInstall = true;
        }
        check(sawPill, "update: the status is a pill with a dot");
        check(sawCheck && sawVerify && sawInstall, "update: the steps strip names the three steps");

        bool pillRect = false;
        for (const draw::Rect& r : list.rects)
            if (r.radius == 11.f && r.h == 22.f && r.y > 180.f && r.y < 260.f) pillRect = true;
        check(pillRect, "update: the status pill draws a rounded chip");

        bool headerLine = false;
        for (const draw::Line& l : list.lines)
            if (l.y1 == 160.5f && l.y2 == 160.5f && l.x1 == 191.f && l.x2 == 539.f) headerLine = true;
        check(headerLine, "cards: a hairline sits under the card header");

        int greenDots = 0, amberDots = 0;
        for (const draw::Circle& dot : list.circles) {
            if (dot.y != 538.f || dot.radius != 4.f) continue;
            if (dot.color.r == 74 && dot.color.g == 222 && dot.color.b == 128) ++greenDots;
            if (dot.color.r == 245 && dot.color.g == 185 && dot.color.b == 66) ++amberDots;
        }
        check(greenDots == 2 && amberDots == 1, "update: the steps strip colors done and next steps");

        const draw::Rect install = menu::layout::releaseInstall();
        draw::Input hover;
        hover.mouseX = install.x + install.w * 0.5f;
        hover.mouseY = install.y + install.h * 0.5f;
        list.clear();
        menu::build(host, state, hover, list);
        bool lifted = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == install.x && r.w == install.w && r.h == install.h && r.y == install.y - 1.f)
                lifted = true;
        check(lifted, "buttons: a hovered button lifts one pixel");

        host.info.staged = "";
        host.info.stagedDir = "";
        host.info.download = "downloading";
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool barTrack = false, barSeg = false;
        for (const draw::Rect& r : list.rects) {
            if (r.y == 410.f && r.h == 4.f && r.w == 374.f) barTrack = true;
            if (r.y == 410.f && r.h == 4.f && r.w > 100.f && r.w < 120.f) barSeg = true;
        }
        check(barTrack && barSeg, "update: a busy download draws the progress bar");

        struct BarClock : TestHost {
            float t = 0.f;
            float animationTime() const override { return t; }
        };
        BarClock barHost;
        barHost.info = host.info;
        barHost.t = 0.f;
        list.clear();
        menu::build(barHost, state, draw::Input{}, list);
        float x0 = -1.f;
        for (const draw::Rect& r : list.rects)
            if (r.y == 410.f && r.h == 4.f && r.w > 100.f && r.w < 120.f) x0 = r.x;
        barHost.t = 0.9f;
        list.clear();
        menu::build(barHost, state, draw::Input{}, list);
        float x1 = -1.f;
        for (const draw::Rect& r : list.rects)
            if (r.y == 410.f && r.h == 4.f && r.w > 100.f && r.w < 120.f) x1 = r.x;
        check(x0 >= 178.f && x1 > x0, "update: the progress bar moves with the clock");
        host.info = wraith::update::Info{};
    }

    // 1.34.0: the simple / advanced switch lives in the header, the page pager
    // and the update button live in the rail, and the choice is saved.
    {
        app::gSet.uiMode = 1;
        const draw::Rect mode = menu::layout::modeToggle();
        const draw::Rect pill = menu::layout::statusPill(false);
        const draw::Rect pager = menu::layout::pager();
        check(mode.y >= 0.f && mode.y + mode.h <= menu::kHeader, "mode: the switch lives in the header");
        check(mode.x + mode.w <= pill.x, "mode: the switch stays left of the status pill");
        check(pager.y >= menu::kHeader && pager.y + pager.h <= menu::kHeight, "pager: the arrows live in the rail");
        menu::State state;
        state.page = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawSimple = false, sawAdvanced = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "simple" && t.y >= 13.f && t.y <= 41.f) sawSimple = true;
            if (t.text == "advanced" && t.y >= 13.f && t.y <= 41.f) sawAdvanced = true;
        }
        check(sawSimple && sawAdvanced, "mode: the header paints both mode cells");

        app::gSet.uiMode = 0;
        host.info = wraith::update::Info{};
        host.info.status = wraith::update::Status::Available;
        host.info.latest = "v9.9.9";
        const int savesBefore = host.saves;
        menu::State simple;
        simple.page = 0;
        list.clear();
        menu::build(host, simple, clickAt(menu::layout::updateButton("update v9.9.9")), list);
        check(app::gSet.uiMode.load() == 1, "update: the rail button turns advanced mode on from simple");
        check(simple.page == 6, "update: the rail button opens the update page from simple");
        check(host.saves == savesBefore + 1, "update: the mode switch saves at once");
        host.info = wraith::update::Info{};
        app::gSet.uiMode = 1;
    }

    // 1.36.0: the tuning page holds the aim offset, smooth variation and head
    // dot rows; fov only aim and radar north up moved to the radar page.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(9), "tuning: advanced mode lists the tuning page");
        menu::State state;
        state.page = 9;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawPoint = false, sawSticky = false, sawStart = false;
        bool sawDelayVar = false;
        bool sawOffset = false, sawSmooth = false, sawStep = false, sawZone = false;
        bool sawPrediction = false, sawDistance = false, sawStick = false;
        bool sawSide = false, sawThickness = false;
        bool sawOrigin = false, sawHealth = false, sawDot = false, sawFov = false, sawNorth = false;
        bool sawNote = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "tuning") sawTitle = true;
            if (t.text == "aim point") sawPoint = true;
            if (t.text == "switch delay") sawSticky = true;
            if (t.text == "start delay") sawStart = true;
            if (t.text == "aim delay var") sawDelayVar = true;
            if (t.text == "aim offset") sawOffset = true;
            if (t.text == "smooth variation") sawSmooth = true;
            if (t.text == "max step") sawStep = true;
            if (t.text == "deadzone") sawZone = true;
            if (t.text == "prediction") sawPrediction = true;
            if (t.text == "aim distance") sawDistance = true;
            if (t.text == "aim stick") sawStick = true;
            if (t.text == "health side") sawSide = true;
            if (t.text == "bar thickness") sawThickness = true;
            if (t.text == "snapline from") sawOrigin = true;
            if (t.text == "health text") sawHealth = true;
            if (t.text == "head dot") sawDot = true;
            if (t.text == "fov only aim") sawFov = true;
            if (t.text == "radar north up") sawNorth = true;
            if (t.text == "fine tuning; 0 m uses max distance") sawNote = true;
        }
        check(sawTitle, "tuning: the page paints its title");
        check(sawPoint && sawSticky && sawStart && sawDelayVar && sawOffset && sawSmooth && sawStep
                && sawZone && sawPrediction && sawDistance && sawStick,
            "tuning: the aim card lists the eleven aim rows");
        check(sawNote, "tuning: the aim card hint names the max distance rule");
        check(sawOrigin && sawSide,
            "tuning: the esp card lists the two esp rows");
        check(!sawThickness, "tuning: the bar thickness row moved to the overlay page");
        check(!sawHealth, "tuning: the health text row moved to the visuals page");
        check(!sawDot, "tuning: the head dot row moved to the visuals page");
        check(!sawFov && !sawNorth, "tuning: the world rows moved to the radar page");
        float tuningBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 479.f) tuningBottom = r.y + r.h;
        check(tuningBottom > 0.f && tuningBottom <= 596.f,
            "tuning: the esp card ends above the status toast");

        // 1.46.0: five aim point cells in top-to-bottom order: head, neck,
        // chest, waist and legs. Chest keeps the old body value 1.
        app::gSet.aimPoint = 0;
        menu::build(host, state, clickAt(draw::Rect{ 397.4f, 161.f, 47.2f, 28.f }), list);
        check(app::gSet.aimPoint.load() == 1, "tuning: the chest cell sets aim point 1");
        menu::build(host, state, clickAt(draw::Rect{ 350.2f, 161.f, 47.2f, 28.f }), list);
        check(app::gSet.aimPoint.load() == 2, "tuning: the neck cell sets aim point 2");
        menu::build(host, state, clickAt(draw::Rect{ 444.6f, 161.f, 47.2f, 28.f }), list);
        check(app::gSet.aimPoint.load() == 3, "tuning: the waist cell sets aim point 3");
        menu::build(host, state, clickAt(draw::Rect{ 491.8f, 161.f, 47.2f, 28.f }), list);
        check(app::gSet.aimPoint.load() == 4, "tuning: the legs cell sets aim point 4");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 161.f, 47.2f, 28.f }), list);
        check(app::gSet.aimPoint.load() == 0, "tuning: the head cell sets aim point 0");

        // 1.48.0: rows are 27 px high, so aim delay var is row 3, track y
        // 252.5..258.5. Half is 100 ms.
        app::gSet.aimDelayVar = 0;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 255.5f, 4.f, 4.f }), list);
        check(app::gSet.aimDelayVar.load() > 90 && app::gSet.aimDelayVar.load() < 110,
            "tuning: the aim delay var slider sets a variance");
        app::gSet.aimOffsetY = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 282.5f, 4.f, 4.f }), list);
        check(app::gSet.aimOffsetY.load() > 10 && app::gSet.aimOffsetY.load() < 30,
            "tuning: the aim offset slider sets a lower aim");
        app::gSet.aimSmoothVar = 0;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 309.5f, 4.f, 4.f }), list);
        check(app::gSet.aimSmoothVar.load() > 15 && app::gSet.aimSmoothVar.load() < 35,
            "tuning: the smooth variation slider sets a percent");
        app::gSet.aimPrediction = 0;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 390.5f, 4.f, 4.f }), list);
        check(app::gSet.aimPrediction.load() > 80 && app::gSet.aimPrediction.load() < 120,
            "tuning: the prediction slider sets a lead time");
        // 1.41.0: row 8 is the aim distance slider, track y 396..402. Half is
        // 500 m.
        // 1.48.0: row 9, track y 414.5..420.5.
        app::gSet.aimDistance = 0.f;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 417.5f, 4.f, 4.f }), list);
        check(app::gSet.aimDistance.load() > 450.f && app::gSet.aimDistance.load() < 550.f,
            "tuning: the aim distance slider sets a range");
        // 1.44.0: row 9 is the aim stick slider, track y 424..430. Half is
        // 150 %.
        // 1.48.0: row 10, track y 441.5..447.5.
        app::gSet.aimStickPct = 100;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 444.5f, 4.f, 4.f }), list);
        check(app::gSet.aimStickPct.load() > 100 && app::gSet.aimStickPct.load() < 200,
            "tuning: the aim stick slider sets a wider sticky fov");
        app::gSet.aimDelayVar = 0;
        app::gSet.aimOffsetY = 0;
        app::gSet.aimSmoothVar = 0;
        app::gSet.aimPrediction = 0;
        app::gSet.aimDistance = 0.f;
        app::gSet.aimStickPct = 100;

        // 1.44.0: the esp card sits at 486, so the snapline origin segment is
        // row 0 at y 525..553.
        // 1.48.0: the esp card sits at 479, so the snapline origin segment is
        // row 0 at y 518..544.
        app::gSet.snaplineOrigin = 0;
        menu::build(host, state, clickAt(draw::Rect{ 470.f, 518.f, 60.f, 26.f }), list);
        check(app::gSet.snaplineOrigin.load() == 2, "tuning: the top cell sets snapline origin 2");
        menu::build(host, state, clickAt(draw::Rect{ 390.f, 518.f, 60.f, 26.f }), list);
        check(app::gSet.snaplineOrigin.load() == 1, "tuning: the center cell sets snapline origin 1");
        menu::build(host, state, clickAt(draw::Rect{ 310.f, 518.f, 60.f, 26.f }), list);
        check(app::gSet.snaplineOrigin.load() == 0, "tuning: the bottom cell sets snapline origin 0");

        app::gSet.healthSide = 0;
        // 1.44.0: the health side segment is row 1 at y 553..581, four cells
        // of 59 px.
        // 1.48.0: row 1 at y 545..571.
        menu::build(host, state, clickAt(draw::Rect{ 362.f, 545.f, 59.f, 26.f }), list);
        check(app::gSet.healthSide.load() == 1, "tuning: the right cell sets health side 1");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 545.f, 59.f, 26.f }), list);
        check(app::gSet.healthSide.load() == 2, "tuning: the top cell sets health side 2");
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 545.f, 59.f, 26.f }), list);
        check(app::gSet.healthSide.load() == 3, "tuning: the bottom cell sets health side 3");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 545.f, 59.f, 26.f }), list);
        check(app::gSet.healthSide.load() == 0, "tuning: the left cell sets health side 0");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(9), "tuning: simple mode hides the tuning page");
        menu::State fallback;
        fallback.page = 9;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "tuning: simple mode falls back to visuals from tuning");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(9);
        const draw::Rect pager = menu::layout::pager();
        check(last.y + last.h <= pager.y, "the tenth rail slot stays above the page pager");
    }

    // 1.37.0: the trigger card gains the trigger toggle row and the jitter
    // slider; the trigger delay slider still uses the shared row.
    // 1.42.0: the trigger toggle switch becomes the trigger mode segment
    // (hold, toggle, always) on the same row.
    {
        app::gSet.uiMode = 1;
        app::gSet.triggerMode = 0;
        app::gSet.triggerToggle = false;
        app::gSet.triggerJitterMs = 0;
        app::gSet.triggerDelay = 0;
        menu::State state;
        state.page = 1;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawMode = false, sawJitter = false, sawHold = false, sawToggle = false, sawAlways = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "trigger mode") sawMode = true;
            if (t.text == "jitter") sawJitter = true;
            if (t.text == "hold" && t.size == 13.f) sawHold = true;
            if (t.text == "toggle" && t.size == 13.f) sawToggle = true;
            if (t.text == "always" && t.size == 13.f) sawAlways = true;
        }
        check(sawMode && sawJitter, "trigger: the mode and jitter rows are drawn");
        check(sawHold && sawToggle && sawAlways,
            "trigger: the mode segment lists hold, toggle and always");
        // 1.41.0: the trigger card sits at 434, so the trigger mode row is
        // row 1 at y 501..529. Three cells of 78 px at x 303..539.
        menu::build(host, state, clickAt(draw::Rect{ 382.f, 501.f, 78.f, 28.f }), list);
        check(app::gSet.triggerMode.load() == 1 && app::gSet.triggerToggle.load(),
            "trigger: the toggle cell picks trigger mode 1");
        menu::build(host, state, clickAt(draw::Rect{ 461.f, 501.f, 78.f, 28.f }), list);
        check(app::gSet.triggerMode.load() == 2 && !app::gSet.triggerToggle.load(),
            "trigger: the always cell picks trigger mode 2");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 501.f, 78.f, 28.f }), list);
        check(app::gSet.triggerMode.load() == 0 && !app::gSet.triggerToggle.load(),
            "trigger: the hold cell picks trigger mode 0");
        // Jitter row 4 track: x 303..467, y 596..602. Half way is 100 ms.
        draw::Input drag;
        drag.mouseX = 385.f;
        drag.mouseY = 599.f;
        drag.down = true;
        menu::build(host, state, drag, list);
        check(app::gSet.triggerJitterMs.load() > 90 && app::gSet.triggerJitterMs.load() < 110,
            "trigger: a drag on the jitter track sets the jitter");
        app::gSet.triggerToggle = false;
        app::gSet.triggerJitterMs = 0;
        // Delay row 3 track: y 568..574. A 150% drag lands at the same fraction.
        drag.mouseX = 385.f * 1.5f;
        drag.mouseY = 571.f * 1.5f;
        drag.down = true;
        list.clear();
        menu::build(host, state, drag, list, 1.5f);
        const int delay = app::gSet.triggerDelay.load();
        check(delay > 400 && delay < 600, "trigger delay: a 150% drag lands at the same fraction");
        app::gSet.triggerDelay = 120;
    }

    // 1.39.0: the profiles page holds the name field, the save and clear
    // buttons and the saved profile list with load and delete.
    // 1.55.0: the name card gains rename and duplicate buttons and a click
    // on a list name picks the profile.
    {
        app::gSet.uiMode = 1;
        host.names.clear();
        host.defaultName.clear();
        check(menu::pageVisible(10), "profiles: advanced mode lists the profiles page");
        menu::State state;
        state.page = 10;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawField = false, sawSave = false, sawQuick = false;
        bool sawClear = false, sawList = false, sawProfileKey = false;
        bool sawRename = false, sawDuplicate = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "profiles") sawTitle = true;
            if (t.text == "profile name") sawField = true;
            if (t.text == "save profile") sawSave = true;
            if (t.text == "quick save") sawQuick = true;
            if (t.text == "clear name") sawClear = true;
            if (t.text == "saved profiles") sawList = true;
            if (t.text == "profile key") sawProfileKey = true;
            if (t.text == "rename") sawRename = true;
            if (t.text == "duplicate") sawDuplicate = true;
        }
        check(sawTitle && sawField && sawSave && sawQuick && sawClear && sawList,
            "profiles: the page paints the name card and the list card");
        check(sawProfileKey, "profiles: the name card holds the profile key chip");
        check(sawRename && sawDuplicate,
            "profiles: the name card holds the rename and duplicate buttons");
        // 1.53.0: the profile key chip starts capture slot 11 at y 234..258.
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 407.f, 234.f, 132.f, 24.f }), list);
        check(host.startedCapture == 11,
            "profiles: the profile key chip starts capture slot 11");
        check(state.status == "press a key to load the next profile",
            "profiles: the profile key chip says what the key does");
        bool sawEmpty = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "no saved profiles yet") sawEmpty = true;
        check(sawEmpty, "profiles: an empty list explains itself");

        // Click the field, type a name with a bad character, then backspace.
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 164.f, 348.f, 28.f }), list);
        check(state.profileEdit, "profiles: a click on the field focuses it");
        draw::Input typed;
        typed.typed = "Main!";
        menu::build(host, state, typed, list);
        check(state.profileName == "Main", "profiles: typed letters land in the field");
        draw::Input back;
        back.backspace = true;
        menu::build(host, state, back, list);
        check(state.profileName == "Mai", "profiles: backspace removes the last letter");
        draw::Input enter;
        enter.enter = true;
        menu::build(host, state, enter, list);
        check(host.names.size() == 1 && host.names[0] == "Mai" && state.status == "saved profile Mai",
            "profiles: enter saves the typed name");
        check(!state.profileEdit, "profiles: saving drops the field focus");

        // Clear the name, then save an empty name: the page asks for a name.
        menu::build(host, state, clickAt(draw::Rect{ 427.f, 198.f, 112.f, 28.f }), list);
        check(state.profileName.empty(), "profiles: clear name empties the field");
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 198.f, 112.f, 28.f }), list);
        check(state.status == "type a profile name first",
            "profiles: saving an empty name asks for a name");
        // 1.51.0: quick save needs a default profile first.
        host.defaultName.clear();
        menu::build(host, state, clickAt(draw::Rect{ 309.f, 198.f, 112.f, 28.f }), list);
        check(state.status == "star a profile first", "profiles: quick save asks for a star first");

        // Type a second name and save it with the button.
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 164.f, 348.f, 28.f }), list);
        draw::Input typed2;
        typed2.typed = "second";
        menu::build(host, state, typed2, list);
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 198.f, 112.f, 28.f }), list);
        check(host.names.size() == 2 && host.names[0] == "Mai" && host.names[1] == "second",
            "profiles: the save button saves the second name");

        // The list now shows two rows; load and delete the first one.
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawMai = false, sawSecond = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "Mai") sawMai = true;
            if (t.text == "second") sawSecond = true;
        }
        check(sawMai && sawSecond, "profiles: the list shows both saved names");
        // 1.55.0: the name card has four rows, so the list starts at 322 and
        // row 0 sits at y 361..394.
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 361.f, 182.f, 33.f }), list);
        check(state.profilePick == "Mai" && state.profileName == "Mai"
                && state.status == "picked Mai",
            "profiles: a click on a name picks the row and fills the field");
        // Rename refuses the same name.
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 266.f, 170.f, 28.f }), list);
        check(state.status == "type a new name" && host.names.size() == 2,
            "profiles: rename refuses the same name");
        // Rename the picked profile and keep the default on the new name.
        host.defaultName = "Mai";
        menu::build(host, state, clickAt(draw::Rect{ 427.f, 198.f, 112.f, 28.f }), list);
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 164.f, 348.f, 28.f }), list);
        draw::Input typedRename;
        typedRename.typed = "Main";
        menu::build(host, state, typedRename, list);
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 266.f, 170.f, 28.f }), list);
        check(host.names.size() == 2 && host.names[0] == "Main" && host.names[1] == "second"
                && state.status == "renamed Mai to Main" && state.profilePick == "Main"
                && host.defaultName == "Main",
            "profiles: the rename button renames the picked profile");
        // Duplicate the picked profile under a new name.
        menu::build(host, state, clickAt(draw::Rect{ 427.f, 198.f, 112.f, 28.f }), list);
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 164.f, 348.f, 28.f }), list);
        draw::Input typedCopy;
        typedCopy.typed = "copy";
        menu::build(host, state, typedCopy, list);
        menu::build(host, state, clickAt(draw::Rect{ 369.f, 266.f, 170.f, 28.f }), list);
        check(host.names.size() == 3 && host.names[0] == "Main" && host.names[1] == "copy"
                && host.names[2] == "second" && state.status == "copied Main to copy"
                && state.profilePick == "copy",
            "profiles: the duplicate button copies the picked profile");
        // Duplicate to a name that is already used is refused.
        menu::build(host, state, clickAt(draw::Rect{ 427.f, 198.f, 112.f, 28.f }), list);
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 164.f, 348.f, 28.f }), list);
        draw::Input typedUsed;
        typedUsed.typed = "second";
        menu::build(host, state, typedUsed, list);
        menu::build(host, state, clickAt(draw::Rect{ 369.f, 266.f, 170.f, 28.f }), list);
        check(state.status == "name already used" && host.names.size() == 3,
            "profiles: duplicate refuses a name that is already used");
        // Rename with no pick asks for a pick first.
        state.profilePick.clear();
        menu::build(host, state, clickAt(draw::Rect{ 191.f, 266.f, 170.f, 28.f }), list);
        check(state.status == "pick a profile first",
            "profiles: rename asks for a picked profile first");
        // Remove the copy so the rest of the block keeps two rows.
        host.names.erase(std::remove(host.names.begin(), host.names.end(), "copy"),
            host.names.end());
        state.profilePick.clear();
        // 1.49.0: the star marks the default profile, loaded at start.
        host.defaultName.clear();
        menu::build(host, state, clickAt(draw::Rect{ 373.f, 365.f, 26.f, 26.f }), list);
        check(host.defaultName == "Main" && state.status == "default profile: Main",
            "profiles: the star sets the default profile");
        // 1.51.0: quick save writes the current sliders into the default profile.
        menu::build(host, state, clickAt(draw::Rect{ 309.f, 198.f, 112.f, 28.f }), list);
        check(state.status == "saved profile Main", "profiles: quick save writes the default profile");
        menu::build(host, state, clickAt(draw::Rect{ 373.f, 365.f, 26.f, 26.f }), list);
        check(host.defaultName.empty() && state.status == "default profile cleared",
            "profiles: a second star click clears the default");
        menu::build(host, state, clickAt(draw::Rect{ 407.f, 365.f, 62.f, 26.f }), list);
        check(state.status == "loaded profile Main", "profiles: the load button loads the row");
        menu::build(host, state, clickAt(draw::Rect{ 477.f, 365.f, 62.f, 26.f }), list);
        check(host.names.size() == 1 && host.names[0] == "second"
                && state.status == "deleted profile Main",
            "profiles: the delete button removes the row");

        // Six rows and the note still end above the status toast.
        host.names = { "a", "b", "c", "d", "e", "f" };
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        float listBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y > 310.f) listBottom = r.y + r.h;
        check(listBottom > 0.f && listBottom <= 596.f,
            "profiles: the six row list ends above the status toast");
        host.names.clear();

        // Leaving the page drops the field focus and the pick.
        state.profileEdit = true;
        state.profilePick = "a";
        menu::build(host, state, clickAt(menu::layout::nav(0)), list);
        check(!state.profileEdit && state.profilePick.empty(),
            "profiles: leaving the page drops the field focus");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(10), "profiles: simple mode hides the profiles page");
        menu::State fallback;
        fallback.page = 10;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "profiles: simple mode falls back to visuals from profiles");
        app::gSet.uiMode = 1;
        host.names.clear();

        const draw::Rect last = menu::layout::nav(10);
        const draw::Rect pager = menu::layout::pager();
        check(last.y + last.h <= pager.y, "the eleventh rail slot stays above the page pager");
    }

    // 1.40.0: the esp page holds the target rows and the box rows.
    // 1.41.0: the box card gains the enemy colour row and a live preview
    // card sits under it.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(11), "esp: advanced mode lists the esp page");
        menu::State state;
        state.page = 11;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawTargets = false, sawBox = false;
        bool sawMax = false, sawDead = false, sawFade = false, sawUnit = false;
        bool sawCorner = false, sawFill = false, sawSnap = false, sawColor = false;
        bool sawAll = false, sawPreview = false, sawLive = false;
        bool sawTeam = false, sawRed = false, sawGreen = false, sawCyan = false;
        bool sawWhite = false, sawRgb = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "esp") sawTitle = true;
            if (t.text == "targets, box and distance options") sawHint = true;
            if (t.text == "targets") sawTargets = true;
            if (t.text == "box and lines") sawBox = true;
            if (t.text == "max targets") sawMax = true;
            if (t.text == "hide dead") sawDead = true;
            if (t.text == "fade with distance") sawFade = true;
            if (t.text == "distance unit") sawUnit = true;
            if (t.text == "corner size") sawCorner = true;
            if (t.text == "fill strength") sawFill = true;
            if (t.text == "snapline width") sawSnap = true;
            if (t.text == "enemy color") sawColor = true;
            if (t.text == "0 draws all") sawAll = true;
            if (t.text == "preview") sawPreview = true;
            if (t.text == "live") sawLive = true;
            if (t.text == "team" && t.size == 13.f) sawTeam = true;
            if (t.text == "red" && t.size == 13.f) sawRed = true;
            if (t.text == "green" && t.size == 13.f) sawGreen = true;
            if (t.text == "cyan" && t.size == 13.f) sawCyan = true;
            if (t.text == "white" && t.size == 13.f) sawWhite = true;
            if (t.text == "rgb" && t.size == 13.f) sawRgb = true;
        }
        check(sawTitle && sawHint, "esp: the page paints its title and hint");
        check(sawTargets && sawBox, "esp: the page paints the targets and box cards");
        check(sawAll, "esp: the targets card hint says 0 draws all");
        check(sawMax && sawDead && sawFade && sawUnit,
            "esp: the targets card lists the four target rows");
        check(sawCorner && sawFill && sawSnap && sawColor,
            "esp: the box card lists the four box rows");
        check(sawTeam && sawRed && sawGreen && sawCyan && sawWhite && sawRgb,
            "esp: the enemy color segment lists the six cells");
        check(sawPreview && sawLive, "esp: the preview card paints its title and live tag");
        float boxBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 294.f) boxBottom = r.y + r.h;
        check(boxBottom > 0.f && boxBottom <= 596.f,
            "esp: the box card ends above the status toast");
        float previewBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 466.f) previewBottom = r.y + r.h;
        check(previewBottom > 0.f && previewBottom <= 596.f,
            "esp: the preview card ends above the status toast");

        // Row 0 is the max targets slider, track y 172..178. Half is 16.
        app::gSet.maxTargets = 0;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 175.f, 4.f, 4.f }), list);
        check(app::gSet.maxTargets.load() > 14 && app::gSet.maxTargets.load() < 18,
            "esp: the max targets slider sets a cap");
        app::gSet.hideDead = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 189.f, 374.f, 28.f }), list);
        check(app::gSet.hideDead.load(), "esp: the hide dead row flips the switch");
        app::gSet.fadeDistance = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 217.f, 374.f, 28.f }), list);
        check(app::gSet.fadeDistance.load(), "esp: the fade with distance row flips the switch");
        // Row 3 is the distance unit segment, two cells of 118 px.
        app::gSet.distanceUnit = 0;
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 245.f, 118.f, 28.f }), list);
        check(app::gSet.distanceUnit.load() == 1, "esp: the ft cell sets distance unit 1");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 245.f, 118.f, 28.f }), list);
        check(app::gSet.distanceUnit.load() == 0, "esp: the m cell sets distance unit 0");

        // Box card row 0 is the corner size slider, track y 344..350.
        app::gSet.cornerSize = 28;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 347.f, 4.f, 4.f }), list);
        check(app::gSet.cornerSize.load() > 32 && app::gSet.cornerSize.load() < 38,
            "esp: the corner size slider sets a percent");
        // Row 1 is the fill strength slider, track y 372..378.
        app::gSet.boxFillAlpha = 11;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 375.f, 4.f, 4.f }), list);
        check(app::gSet.boxFillAlpha.load() > 30 && app::gSet.boxFillAlpha.load() < 36,
            "esp: the fill strength slider sets a percent");
        // Row 2 is the snapline width slider, track y 400..406. Half is 2.5.
        app::gSet.snaplineWidth = 1;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 403.f, 4.f, 4.f }), list);
        check(app::gSet.snaplineWidth.load() == 2 || app::gSet.snaplineWidth.load() == 3,
            "esp: the snapline width slider sets a width");
        // Row 3 is the enemy color segment, six cells of 39 px at x 303..539,
        // y 417..445.
        app::gSet.espColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 342.f, 417.f, 39.f, 28.f }), list);
        check(app::gSet.espColor.load() == 1, "esp: the red cell sets enemy color 1");
        menu::build(host, state, clickAt(draw::Rect{ 382.f, 417.f, 39.f, 28.f }), list);
        check(app::gSet.espColor.load() == 2, "esp: the green cell sets enemy color 2");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 417.f, 39.f, 28.f }), list);
        check(app::gSet.espColor.load() == 3, "esp: the cyan cell sets enemy color 3");
        menu::build(host, state, clickAt(draw::Rect{ 460.f, 417.f, 39.f, 28.f }), list);
        check(app::gSet.espColor.load() == 4, "esp: the white cell sets enemy color 4");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 417.f, 39.f, 28.f }), list);
        check(app::gSet.espColor.load() == 5, "esp: the rgb cell sets enemy color 5");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 417.f, 39.f, 28.f }), list);
        check(app::gSet.espColor.load() == 0, "esp: the team cell sets enemy color 0");

        // 1.41.0: the preview draws the box, the health bar, the distance
        // text and the head dot with the current settings.
        app::gSet.espColor = 0;
        app::gSet.esp = true;
        app::gSet.box = true;
        app::gSet.boxFilled = false;
        app::gSet.boxStyle = 0;
        app::gSet.healthBar = true;
        app::gSet.healthSide = 0;
        app::gSet.healthThickness = 3;
        app::gSet.distance = true;
        app::gSet.distanceUnit = 0;
        app::gSet.snaplines = false;
        app::gSet.headDot = true;
        app::gSet.headDotSize = 4;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool previewBox = false, previewBar = false, previewText = false, previewDot = false;
        for (const draw::Line& l : list.lines)
            if (l.x1 == 354.f && l.y1 == 516.f && l.x2 == 376.f && l.y2 == 516.f
                && l.color.r == 255 && l.color.g == 90 && l.color.b == 90)
                previewBox = true;
        for (const draw::Rect& r : list.rects)
            if (r.x == 345.f && r.y == 515.f && r.w == 5.f && r.h == 46.f) previewBar = true;
        for (const draw::Text& t : list.texts)
            if (t.text == "42 m" && t.x == 354.f && t.y == 563.f && t.size == 17.f) previewText = true;
        for (const draw::Circle& dot : list.circles)
            if (dot.x == 365.f && dot.y == 516.f && std::fabs(dot.radius - 2.8f) < 0.01f)
                previewDot = true;
        check(previewBox, "esp preview: the box is drawn at the preview spot");
        check(previewBar, "esp preview: the health bar sits on the left of the box");
        check(previewText, "esp preview: the distance text sits under the box");
        check(previewDot, "esp preview: the head dot sits on the top of the box");

        // The preview follows the settings: a bottom bar pushes the text
        // down, a top bar sits above the box, and the ft unit changes the
        // label.
        app::gSet.healthSide = 3;
        app::gSet.distanceUnit = 1;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool bottomBar = false, ftText = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 353.f && r.y == 564.f && r.w == 24.f && r.h == 5.f) bottomBar = true;
        for (const draw::Text& t : list.texts)
            if (t.text == "138 ft" && t.y == 571.f) ftText = true;
        check(bottomBar, "esp preview: a bottom health bar sits under the box");
        check(ftText, "esp preview: the ft unit moves the text below the bar");
        app::gSet.healthSide = 2;
        app::gSet.distanceUnit = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool topBar = false, topText = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 353.f && r.y == 507.f && r.w == 24.f && r.h == 5.f) topBar = true;
        for (const draw::Text& t : list.texts)
            if (t.text == "42 m" && t.y == 563.f) topText = true;
        check(topBar, "esp preview: a top health bar sits above the box");
        check(topText, "esp preview: the text stays under the box for a top bar");

        // The snapline starts at the bottom origin under the box.
        app::gSet.healthSide = 0;
        app::gSet.snaplines = true;
        app::gSet.snaplineOrigin = 0;
        app::gSet.snaplineWidth = 2;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool previewSnap = false;
        for (const draw::Line& l : list.lines)
            if (l.x1 == 365.f && l.y1 == 581.f && l.x2 == 365.f && l.y2 == 560.f) previewSnap = true;
        check(previewSnap, "esp preview: the snapline starts under the box");

        // The enemy color cell changes the preview box colour.
        app::gSet.espColor = 2;
        app::gSet.snaplines = false;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool greenBox = false;
        for (const draw::Line& l : list.lines)
            if (l.x1 == 354.f && l.y1 == 516.f && l.x2 == 376.f && l.y2 == 516.f
                && l.color.r == 90 && l.color.g == 235 && l.color.b == 130)
                greenBox = true;
        check(greenBox, "esp preview: the green enemy color tints the box");

        app::gSet.maxTargets = 0;
        app::gSet.hideDead = false;
        app::gSet.fadeDistance = false;
        app::gSet.distanceUnit = 0;
        app::gSet.cornerSize = 28;
        app::gSet.boxFillAlpha = 11;
        app::gSet.snaplineWidth = 1;
        app::gSet.espColor = 0;
        app::gSet.healthSide = 0;
        app::gSet.healthThickness = 3;
        app::gSet.snaplines = false;
        app::gSet.headDot = false;
        app::gSet.headDotSize = 4;
        app::gSet.boxStyle = 0;
        app::gSet.boxFilled = false;

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(11), "esp: simple mode hides the esp page");
        menu::State fallback;
        fallback.page = 11;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "esp: simple mode falls back to visuals from esp");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(11);
        const draw::Rect pager = menu::layout::pager();
        check(last.y + last.h <= pager.y, "the twelfth rail slot stays above the page pager");
    }

    // 1.43.0: the extras page holds the aim line, target marker, smoothing
    // curve, aim jitter and the trigger timing rows. The overlay rows moved
    // to the overlay page.
    // 1.44.0: the aim card gains aim overshoot and the trigger card gains
    // shot cooldown and hit chance.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(12), "extras: advanced mode lists the extras page");
        menu::State state;
        state.page = 12;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawAimCard = false, sawTriggerCard = false;
        bool sawLine = false, sawFrom = false, sawWidth = false, sawMarker = false;
        bool sawSmooth = false, sawJitter = false, sawOvershoot = false;
        bool sawEntry = false, sawReact = false, sawHold = false;
        bool sawHoldVar = false;
        bool sawCooldown = false, sawChance = false;
        bool sawBottom = false, sawCrosshair = false, sawTop = false;
        bool sawLinear = false, sawExp = false, sawSmoothMode = false, sawEase = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "extras") sawTitle = true;
            if (t.text == "aim line, marker, jitter and trigger timing") sawHint = true;
            if (t.text == "aim") sawAimCard = true;
            if (t.text == "trigger") sawTriggerCard = true;
            if (t.text == "aim line") sawLine = true;
            if (t.text == "line from") sawFrom = true;
            if (t.text == "line width") sawWidth = true;
            if (t.text == "target marker") sawMarker = true;
            if (t.text == "smoothing") sawSmooth = true;
            if (t.text == "aim jitter") sawJitter = true;
            if (t.text == "aim overshoot") sawOvershoot = true;
            if (t.text == "trigger on entry") sawEntry = true;
            if (t.text == "react delay") sawReact = true;
            if (t.text == "hold time") sawHold = true;
            if (t.text == "hold variance") sawHoldVar = true;
            if (t.text == "shot cooldown") sawCooldown = true;
            if (t.text == "hit chance") sawChance = true;
            if (t.text == "bottom" && t.size == 13.f) sawBottom = true;
            if (t.text == "crosshair" && t.size == 13.f) sawCrosshair = true;
            if (t.text == "top" && t.size == 13.f) sawTop = true;
            if (t.text == "linear" && t.size == 13.f) sawLinear = true;
            if (t.text == "exp" && t.size == 13.f) sawExp = true;
            if (t.text == "smooth" && t.size == 13.f) sawSmoothMode = true;
            if (t.text == "ease" && t.size == 13.f) sawEase = true;
        }
        check(sawTitle && sawHint, "extras: the page paints its title and hint");
        check(sawAimCard && sawTriggerCard, "extras: the page paints the aim and trigger cards");
        check(sawLine && sawFrom && sawWidth && sawMarker && sawSmooth && sawJitter && sawOvershoot,
            "extras: the aim card lists the seven aim rows");
        check(sawEntry && sawReact && sawHold && sawHoldVar && sawCooldown && sawChance,
            "extras: the trigger card lists the six trigger rows");
        check(sawBottom && sawCrosshair && sawTop,
            "extras: the line from segment lists bottom, crosshair and top");
        check(sawLinear && sawExp && sawSmoothMode && sawEase,
            "extras: the smoothing segment lists linear, exp, smooth and ease");
        float aimBottom = 0.f, triggerBottom = 0.f;
        for (const draw::Rect& r : list.rects) {
            if (r.x == 178.f && r.w == 374.f && r.y == 122.f) aimBottom = r.y + r.h;
            if (r.x == 178.f && r.w == 374.f && r.y == 371.f) triggerBottom = r.y + r.h;
        }
        check(aimBottom > 0.f && aimBottom <= 596.f, "extras: the aim card ends above the toast");
        check(triggerBottom > 0.f && triggerBottom <= 596.f,
            "extras: the trigger card ends above the status toast");

        // 1.48.0: rows are 27 px high. Aim card rows at 161 + i * 27: aim line
        // 161, line from 188, line width 215 (track y 225.5..231.5), target
        // marker 242, smoothing 269, aim jitter 296 (track y 306.5..312.5),
        // aim overshoot 323 (track y 333.5..339.5).
        app::gSet.aimLine = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 27.f }), list);
        check(app::gSet.aimLine.load(), "extras: the aim line row flips the switch");
        app::gSet.aimLineFrom = 1;
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 188.f, 78.f, 26.f }), list);
        check(app::gSet.aimLineFrom.load() == 0, "extras: the bottom cell picks line from 0");
        menu::build(host, state, clickAt(draw::Rect{ 461.f, 188.f, 78.f, 26.f }), list);
        check(app::gSet.aimLineFrom.load() == 2, "extras: the top cell picks line from 2");
        menu::build(host, state, clickAt(draw::Rect{ 382.f, 188.f, 78.f, 26.f }), list);
        check(app::gSet.aimLineFrom.load() == 1, "extras: the crosshair cell picks line from 1");
        app::gSet.aimLineWidth = 1;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 228.5f, 4.f, 4.f }), list);
        check(app::gSet.aimLineWidth.load() == 3, "extras: the line width slider sets 3 px");
        app::gSet.targetMarker = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 242.f, 374.f, 27.f }), list);
        check(app::gSet.targetMarker.load(), "extras: the target marker row flips the switch");
        app::gSet.aimSmoothMode = 0;
        menu::build(host, state, clickAt(draw::Rect{ 362.f, 269.f, 59.f, 26.f }), list);
        check(app::gSet.aimSmoothMode.load() == 1, "extras: the exp cell picks smoothing 1");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 269.f, 59.f, 26.f }), list);
        check(app::gSet.aimSmoothMode.load() == 2, "extras: the smooth cell picks smoothing 2");
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 269.f, 59.f, 26.f }), list);
        check(app::gSet.aimSmoothMode.load() == 3, "extras: the ease cell picks smoothing 3");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 269.f, 59.f, 26.f }), list);
        check(app::gSet.aimSmoothMode.load() == 0, "extras: the linear cell picks smoothing 0");
        app::gSet.aimJitter = 0;
        menu::build(host, state, clickAt(draw::Rect{ 383.f, 309.5f, 4.f, 4.f }), list);
        check(app::gSet.aimJitter.load() == 5, "extras: the aim jitter slider sets 5 px");
        app::gSet.aimOvershoot = 0;
        menu::build(host, state, clickAt(draw::Rect{ 383.f, 336.5f, 4.f, 4.f }), list);
        check(app::gSet.aimOvershoot.load() == 15, "extras: the aim overshoot slider sets 15 %");

        // 1.48.0: the trigger card sits at 371, so rows start at 410 + i * 27:
        // trigger on entry 410, react delay 437 (track y 447.5..453.5), hold
        // time 464 (track y 474.5..480.5), hold variance 491 (track y
        // 501.5..507.5), shot cooldown 518 (track y 528.5..534.5), hit chance
        // 545 (track y 555.5..561.5).
        app::gSet.triggerEntry = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 410.f, 374.f, 27.f }), list);
        check(app::gSet.triggerEntry.load(), "extras: the trigger on entry row flips the switch");
        app::gSet.triggerReactMs = 0;
        menu::build(host, state, clickAt(draw::Rect{ 383.f, 450.5f, 4.f, 4.f }), list);
        check(app::gSet.triggerReactMs.load() == 250, "extras: the react delay slider sets 250 ms");
        app::gSet.triggerHoldMs = 0;
        menu::build(host, state, clickAt(draw::Rect{ 383.f, 477.5f, 4.f, 4.f }), list);
        check(app::gSet.triggerHoldMs.load() == 100, "extras: the hold time slider sets 100 ms");
        app::gSet.triggerHoldVar = 0;
        menu::build(host, state, clickAt(draw::Rect{ 383.f, 504.5f, 4.f, 4.f }), list);
        check(app::gSet.triggerHoldVar.load() == 50, "extras: the hold variance slider sets 50 ms");
        app::gSet.triggerCooldownMs = 0;
        menu::build(host, state, clickAt(draw::Rect{ 383.f, 531.5f, 4.f, 4.f }), list);
        check(app::gSet.triggerCooldownMs.load() == 500,
            "extras: the shot cooldown slider sets 500 ms");
        app::gSet.triggerChance = 100;
        menu::build(host, state, clickAt(draw::Rect{ 383.f, 558.5f, 4.f, 4.f }), list);
        check(app::gSet.triggerChance.load() == 50, "extras: the hit chance slider sets 50 %");

        app::gSet.aimLine = false;
        app::gSet.aimLineFrom = 1;
        app::gSet.aimLineWidth = 1;
        app::gSet.targetMarker = false;
        app::gSet.aimSmoothMode = 0;
        app::gSet.aimJitter = 0;
        app::gSet.aimOvershoot = 0;
        app::gSet.triggerEntry = false;
        app::gSet.triggerReactMs = 0;
        app::gSet.triggerHoldMs = 0;
        app::gSet.triggerHoldVar = 0;
        app::gSet.triggerCooldownMs = 0;
        app::gSet.triggerChance = 100;

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(12), "extras: simple mode hides the extras page");
        menu::State fallback;
        fallback.page = 12;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "extras: simple mode falls back to visuals from extras");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(12);
        const draw::Rect pager = menu::layout::pager();
        check(last.y + last.h <= pager.y, "the thirteenth rail slot stays above the page pager");
    }

    // 1.43.0: the overlay page holds the box size, offset and rounding, the
    // health colour, the text size and scale, and the FOV ring options.
    // 1.44.0: the box card gains box outline and bar thickness; the text
    // card gains text outline.
    // 1.47.0: the box card gains low hp mark (eight rows at 27 px) and the
    // text and fov card uses 27 px rows with the scale hint in the title.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(13), "overlay: advanced mode lists the overlay page");
        menu::State state;
        state.page = 13;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawBoxCard = false, sawTextCard = false;
        bool sawHeight = false, sawBoxWidth = false, sawOffset = false, sawRounding = false;
        bool sawBoxOutline = false, sawBarThick = false, sawLowHp = false;
        bool sawHealth = false, sawText = false, sawScale = false, sawTextOutline = false;
        bool sawFovW = false, sawFovFill = false, sawScaleHint = false;
        bool sawAuto = false, sawGreen = false, sawRed = false, sawWhite = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "overlay") sawTitle = true;
            if (t.text == "box, text, health and fov ring") sawHint = true;
            if (t.text == "box and health") sawBoxCard = true;
            if (t.text == "text and fov") sawTextCard = true;
            if (t.text == "box height") sawHeight = true;
            if (t.text == "box width") sawBoxWidth = true;
            if (t.text == "box offset") sawOffset = true;
            if (t.text == "box rounding") sawRounding = true;
            if (t.text == "box outline") sawBoxOutline = true;
            if (t.text == "bar thickness") sawBarThick = true;
            if (t.text == "low hp mark") sawLowHp = true;
            if (t.text == "health color") sawHealth = true;
            if (t.text == "text size") sawText = true;
            if (t.text == "text scale") sawScale = true;
            if (t.text == "text outline") sawTextOutline = true;
            if (t.text == "fov thickness") sawFovW = true;
            if (t.text == "fov fill") sawFovFill = true;
            if (t.text == "scale shrinks text") sawScaleHint = true;
            if (t.text == "auto" && t.size == 13.f) sawAuto = true;
            if (t.text == "green" && t.size == 13.f) sawGreen = true;
            if (t.text == "red" && t.size == 13.f) sawRed = true;
            if (t.text == "white" && t.size == 13.f) sawWhite = true;
        }
        check(sawTitle && sawHint, "overlay: the page paints its title and hint");
        check(sawBoxCard && sawTextCard, "overlay: the page paints the box and text cards");
        check(sawHeight && sawBoxWidth && sawOffset && sawRounding && sawBoxOutline
                && sawHealth && sawBarThick && sawLowHp,
            "overlay: the box card lists the eight box rows");
        check(sawText && sawScale && sawTextOutline && sawFovW && sawFovFill && sawScaleHint,
            "overlay: the text and fov card lists the five rows and the scale hint");
        check(sawAuto && sawGreen && sawRed && sawWhite,
            "overlay: the health color segment lists auto, green, red and white");
        float boxBottom = 0.f, textBottom = 0.f;
        for (const draw::Rect& r : list.rects) {
            if (r.x == 178.f && r.w == 374.f && r.y == 122.f) boxBottom = r.y + r.h;
            if (r.x == 178.f && r.w == 374.f && r.y == 398.f) textBottom = r.y + r.h;
        }
        check(boxBottom > 0.f && boxBottom <= 596.f, "overlay: the box card ends above the toast");
        check(textBottom > 0.f && textBottom <= 596.f,
            "overlay: the text card ends above the status toast");

        // Box card rows at 161 + i * 27: box height 161 (track y 171.5..177.5),
        // box width 188 (198.5..204.5), box offset 215 (225.5..231.5), box
        // rounding 242 (252.5..258.5), box outline 269, health color 296
        // (26 px segment), bar thickness 323 (333.5..339.5), low hp mark 350
        // (360.5..366.5).
        app::gSet.boxHeight = 100;
        menu::build(host, state, clickAt(draw::Rect{ 424.f, 174.f, 4.f, 4.f }), list);
        check(app::gSet.boxHeight.load() == 125, "overlay: the box height slider sets 125 %");
        app::gSet.boxWidth = 100;
        menu::build(host, state, clickAt(draw::Rect{ 342.f, 201.f, 4.f, 4.f }), list);
        check(app::gSet.boxWidth.load() == 75, "overlay: the box width slider sets 75 %");
        app::gSet.boxOffsetY = 0;
        menu::build(host, state, clickAt(draw::Rect{ 424.f, 228.f, 4.f, 4.f }), list);
        check(app::gSet.boxOffsetY.load() == 20, "overlay: the box offset slider sets 20 px");
        app::gSet.boxRounding = 0;
        menu::build(host, state, clickAt(draw::Rect{ 383.f, 255.f, 4.f, 4.f }), list);
        check(app::gSet.boxRounding.load() == 6, "overlay: the box rounding slider sets 6 px");
        app::gSet.boxOutline = true;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 269.f, 374.f, 27.f }), list);
        check(!app::gSet.boxOutline.load(), "overlay: the box outline row flips the switch");
        app::gSet.healthColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 362.f, 299.f, 59.f, 26.f }), list);
        check(app::gSet.healthColor.load() == 1, "overlay: the green cell picks health color 1");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 299.f, 59.f, 26.f }), list);
        check(app::gSet.healthColor.load() == 2, "overlay: the red cell picks health color 2");
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 299.f, 59.f, 26.f }), list);
        check(app::gSet.healthColor.load() == 3, "overlay: the white cell picks health color 3");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 299.f, 59.f, 26.f }), list);
        check(app::gSet.healthColor.load() == 0, "overlay: the auto cell picks health color 0");
        app::gSet.healthThickness = 3;
        menu::build(host, state, clickAt(draw::Rect{ 342.f, 336.f, 4.f, 4.f }), list);
        check(app::gSet.healthThickness.load() == 2, "overlay: the bar thickness slider sets 2 px");
        app::gSet.lowHp = 0;
        menu::build(host, state, clickAt(draw::Rect{ 424.f, 363.f, 4.f, 4.f }), list);
        check(app::gSet.lowHp.load() == 75, "overlay: the low hp mark slider sets 75 %");

        // Text card rows at 437 + i * 27: text size 437 (track y 447.5..453.5),
        // text scale 464, text outline 491, fov thickness 518 (528.5..534.5),
        // fov fill 545.
        app::gSet.textSize = 17;
        menu::build(host, state, clickAt(draw::Rect{ 424.f, 450.f, 4.f, 4.f }), list);
        check(app::gSet.textSize.load() == 21, "overlay: the text size slider sets 21 px");
        app::gSet.textScale = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 464.f, 374.f, 27.f }), list);
        check(app::gSet.textScale.load(), "overlay: the text scale row flips the switch");
        app::gSet.textOutline = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 491.f, 374.f, 27.f }), list);
        check(app::gSet.textOutline.load(), "overlay: the text outline row flips the switch");
        app::gSet.fovThickness = 1;
        menu::build(host, state, clickAt(draw::Rect{ 424.f, 531.f, 4.f, 4.f }), list);
        check(app::gSet.fovThickness.load() == 3, "overlay: the fov thickness slider sets 3 px");
        app::gSet.fovFill = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 545.f, 374.f, 27.f }), list);
        check(app::gSet.fovFill.load(), "overlay: the fov fill row flips the switch");

        app::gSet.boxHeight = 100;
        app::gSet.boxWidth = 100;
        app::gSet.boxOffsetY = 0;
        app::gSet.boxRounding = 0;
        app::gSet.boxOutline = true;
        app::gSet.healthColor = 0;
        app::gSet.healthThickness = 3;
        app::gSet.lowHp = 0;
        app::gSet.textSize = 17;
        app::gSet.textScale = false;
        app::gSet.textOutline = false;
        app::gSet.fovThickness = 1;
        app::gSet.fovFill = false;

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(13), "overlay: simple mode hides the overlay page");
        menu::State fallback;
        fallback.page = 13;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "overlay: simple mode falls back to visuals from overlay");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(13);
        const draw::Rect pager = menu::layout::pager();
        check(last.y + last.h <= pager.y, "the fourteenth rail slot stays above the page pager");
    }

    // 1.45.0: the more page holds aim axis, aim flick, trigger still, fov
    // color and radar opacity.
    // 1.46.0: two cards: aim (axis, flick, switch pause) and trigger and look
    // (still, grounded, fov color, fov opacity, radar opacity).
    // 1.47.0: the aim card gains lock strictness, aim tremor and closest bone
    // (six rows); the trigger and look card gains recoil pull (six rows plus
    // the note).
    {
        app::gSet.uiMode = 1;
        app::gSet.aimAxis = 0;
        app::gSet.aimFlick = 0;
        app::gSet.aimSwitchMs = 0;
        app::gSet.aimLockPct = 100;
        app::gSet.aimTremor = 0;
        app::gSet.aimClosest = false;
        app::gSet.aimHoldMs = 0;
        app::gSet.triggerStill = false;
        app::gSet.triggerGround = false;
        app::gSet.fovColor = 0;
        app::gSet.fovOpacity = 100;
        app::gSet.radarOpacity = 100;
        app::gSet.recoilPull = 0;
        app::gSet.recoilReturn = 0;
        check(menu::pageVisible(14), "more: advanced mode lists the more page");
        menu::State state;
        state.page = 14;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawAimCard = false, sawLookCard = false, sawNote = false;
        bool sawAxis = false, sawFlick = false, sawSwitch = false, sawStill = false;
        bool sawGround = false, sawColor = false, sawFovOpacity = false, sawOpacity = false;
        bool sawLock = false, sawTremor = false, sawClosest = false, sawRecoil = false;
        bool sawHold = false, sawRecoilBack = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "more") sawTitle = true;
            if (t.text == "flick, lock, tremor, trigger, recoil, fov, radar") sawHint = true;
            if (t.text == "aim") sawAimCard = true;
            if (t.text == "trigger and look") sawLookCard = true;
            if (t.text == "still, grounded, fov, radar") sawNote = true;
            if (t.text == "aim axis") sawAxis = true;
            if (t.text == "aim flick") sawFlick = true;
            if (t.text == "switch pause") sawSwitch = true;
            if (t.text == "lock strictness") sawLock = true;
            if (t.text == "aim tremor") sawTremor = true;
            if (t.text == "closest bone") sawClosest = true;
            if (t.text == "aim hold") sawHold = true;
            if (t.text == "trigger still") sawStill = true;
            if (t.text == "trigger grounded") sawGround = true;
            if (t.text == "fov color") sawColor = true;
            if (t.text == "fov opacity") sawFovOpacity = true;
            if (t.text == "radar opacity") sawOpacity = true;
            if (t.text == "recoil pull") sawRecoil = true;
            if (t.text == "recoil return") sawRecoilBack = true;
        }
        check(sawTitle && sawHint, "more: the page paints its title and hint");
        check(sawAimCard && sawLookCard && sawNote, "more: the page paints both cards and the look hint");
        check(sawAxis && sawFlick && sawSwitch && sawLock && sawTremor && sawClosest && sawHold
                && sawStill && sawGround && sawColor && sawFovOpacity && sawOpacity && sawRecoil
                && sawRecoilBack,
            "more: the cards paint all fourteen rows");
        float lookBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 371.f) lookBottom = r.y + r.h;
        check(lookBottom > 0.f && lookBottom <= 596.f,
            "more: the trigger and look card ends above the status toast");

        // 1.48.0: rows are 27 px high. Aim card rows at 161 + i * 27: aim axis
        // 161, aim flick 188 (track y 198.5..204.5), switch pause 215 (track y
        // 225.5..231.5), lock strictness 242 (track y 252.5..258.5), aim
        // tremor 269 (track y 279.5..285.5), closest bone 296, aim hold 323
        // (track y 333.5..339.5).
        // aim axis: the third cell picks vertical.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 460.33f, 161.f, 78.67f, 26.f }), list);
        check(app::gSet.aimAxis.load() == 2, "more: the aim axis segment picks vertical");
        // aim flick: a click at the middle of the track sets about 50 %.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 198.5f, 1.f, 6.f }), list);
        check(app::gSet.aimFlick.load() >= 49 && app::gSet.aimFlick.load() <= 51,
            "more: the aim flick slider sets about half");
        // switch pause: a click at a third of the track sets about 100 ms.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 357.67f, 225.5f, 1.f, 6.f }), list);
        check(app::gSet.aimSwitchMs.load() >= 98 && app::gSet.aimSwitchMs.load() <= 102,
            "more: the switch pause slider sets about 100 ms");
        // lock strictness: a click at the middle of the track sets about 225 %.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 252.5f, 1.f, 6.f }), list);
        check(app::gSet.aimLockPct.load() >= 224 && app::gSet.aimLockPct.load() <= 226,
            "more: the lock strictness slider sets about 225 %");
        // aim tremor: a click at three quarters of the track sets 4 px.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 424.f, 279.5f, 1.f, 6.f }), list);
        check(app::gSet.aimTremor.load() == 4, "more: the aim tremor slider sets 4 px");
        // closest bone: a click on the row flips the switch.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 296.f, 374.f, 27.f }), list);
        check(app::gSet.aimClosest.load(), "more: the closest bone switch turns on");
        // aim hold: a click at the middle of the track sets about 150 ms.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 333.5f, 1.f, 6.f }), list);
        check(app::gSet.aimHoldMs.load() >= 148 && app::gSet.aimHoldMs.load() <= 152,
            "more: the aim hold slider sets about 150 ms");
        // 1.66.0: the trigger and look card sits at 371 with 24 px rows, so
        // rows start at 410 + i * 24: trigger still 410, trigger grounded 434,
        // fov color 458 (24 px tall), fov opacity 482 (track y 491..497),
        // radar opacity 506 (track y 515..521), recoil pull 530 (track y
        // 539..545), recoil return 554 (track y 563..569).
        // trigger still and grounded: a click on the row flips each switch.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 410.f, 374.f, 24.f }), list);
        check(app::gSet.triggerStill.load(), "more: the trigger still switch turns on");
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 434.f, 374.f, 24.f }), list);
        check(app::gSet.triggerGround.load(), "more: the trigger grounded switch turns on");
        // fov color: the fourth cell picks cyan.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 458.f, 59.f, 24.f }), list);
        check(app::gSet.fovColor.load() == 3, "more: the fov color segment picks cyan");
        // fov opacity: a click at a quarter of the track sets about 40 %.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 344.f, 491.f, 1.f, 6.f }), list);
        check(app::gSet.fovOpacity.load() >= 39 && app::gSet.fovOpacity.load() <= 41,
            "more: the fov opacity slider sets about 40 %");
        // radar opacity: a click at a quarter of the track sets about 40 %.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 344.f, 515.f, 1.f, 6.f }), list);
        check(app::gSet.radarOpacity.load() >= 39 && app::gSet.radarOpacity.load() <= 41,
            "more: the radar opacity slider sets about 40 %");
        // recoil pull: a click at the middle of the track sets about 50 %.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 539.f, 1.f, 6.f }), list);
        check(app::gSet.recoilPull.load() >= 49 && app::gSet.recoilPull.load() <= 51,
            "more: the recoil pull slider sets about half");
        // recoil return: a click at the middle of the track sets about 50 %.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 563.f, 1.f, 6.f }), list);
        check(app::gSet.recoilReturn.load() >= 49 && app::gSet.recoilReturn.load() <= 51,
            "more: the recoil return slider sets about half");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(14), "more: simple mode hides the more page");
        menu::State fallback;
        fallback.page = 14;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "more: simple mode falls back to visuals from more");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(14);
        const draw::Rect btn = menu::layout::updateButton("update 9.9.9");
        check(last.y + last.h <= btn.y, "the fifteenth rail slot stays above the update button");
        app::gSet.aimAxis = 0;
        app::gSet.aimFlick = 0;
        app::gSet.aimSwitchMs = 0;
        app::gSet.aimLockPct = 100;
        app::gSet.aimTremor = 0;
        app::gSet.aimClosest = false;
        app::gSet.aimHoldMs = 0;
        app::gSet.triggerStill = false;
        app::gSet.triggerGround = false;
        app::gSet.fovColor = 0;
        app::gSet.fovOpacity = 100;
        app::gSet.radarOpacity = 100;
        app::gSet.recoilPull = 0;
        app::gSet.recoilReturn = 0;
    }

    // 1.48.0: the hud page holds the status pill options and a live preview.
    // 1.55.0: the compass row joins as row 9 and rows are 24 px high.
    {
        app::gSet.uiMode = 1;
        app::gSet.hud = true;
        app::gSet.hudCorner = 0;
        app::gSet.hudTarget = true;
        app::gSet.hudSpeed = false;
        app::gSet.hudKeys = false;
        app::gSet.hudEnemies = false;
        app::gSet.nearAlert = 0;
        app::gSet.hudScale = 100;
        app::gSet.compass = false;
        check(menu::pageVisible(15), "hud: advanced mode lists the hud page");
        menu::State state;
        state.page = 15;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawCard = false, sawPreview = false;
        bool sawCorner = false, sawSide = false, sawTarget = false, sawSpeed = false;
        bool sawKeys = false, sawEnemies = false, sawNear = false, sawScale = false;
        bool sawCompass = false;
        bool sawMove = false;
        bool sawTop = false, sawBottom = false, sawLeft = false, sawRight = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "hud" && t.size == 24.f) sawTitle = true;
            if (t.text == "the status line over the game") sawHint = true;
            if (t.text == "hud" && t.size == 15.f) sawCard = true;
            if (t.text == "preview") sawPreview = true;
            if (t.text == "hud corner") sawCorner = true;
            if (t.text == "hud side") sawSide = true;
            if (t.text == "hud target") sawTarget = true;
            if (t.text == "hud speed") sawSpeed = true;
            if (t.text == "hud keys") sawKeys = true;
            if (t.text == "hud enemies") sawEnemies = true;
            if (t.text == "near alert") sawNear = true;
            if (t.text == "hud scale") sawScale = true;
            if (t.text == "compass") sawCompass = true;
            if (t.text == "moves with the corner") sawMove = true;
            if (t.text == "top" && t.size == 13.f) sawTop = true;
            if (t.text == "bottom" && t.size == 13.f) sawBottom = true;
            if (t.text == "left" && t.size == 13.f) sawLeft = true;
            if (t.text == "right" && t.size == 13.f) sawRight = true;
        }
        check(sawTitle && sawHint, "hud: the page paints its title and hint");
        check(sawCard && sawPreview && sawMove, "hud: the page paints the card and the preview");
        check(sawCorner && sawSide && sawTarget && sawSpeed && sawKeys && sawEnemies && sawNear
                && sawScale && sawCompass,
            "hud: the card lists all ten rows");
        check(sawTop && sawBottom && sawLeft && sawRight,
            "hud: the corner and side segments list both cells");
        float cardBottom = 0.f, previewBottom = 0.f;
        for (const draw::Rect& r : list.rects) {
            if (r.x == 178.f && r.w == 374.f && r.y == 122.f) cardBottom = r.y + r.h;
            if (r.x == 178.f && r.w == 374.f && r.y == 422.f) previewBottom = r.y + r.h;
        }
        check(cardBottom > 0.f && cardBottom <= 596.f, "hud: the card ends above the toast");
        check(previewBottom > 0.f && previewBottom <= 596.f,
            "hud: the preview card ends above the toast");

        // 1.55.0: rows at 161 + i * 24: hud 161, hud corner 185 (24 px tall),
        // hud side 209 (24 px tall), hud target 233, hud speed 257, hud keys
        // 281, hud enemies 305, near alert 329 (track y 338..344), hud scale
        // 353 (track y 362..368), compass 377.
        app::gSet.hud = true;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 24.f }), list);
        check(!app::gSet.hud.load(), "hud: the hud row flips the switch");
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawOff = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "hud off") sawOff = true;
        check(sawOff, "hud: the preview names the off state");
        app::gSet.hud = true;
        app::gSet.hudCorner = 0;
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 185.f, 118.f, 24.f }), list);
        check(app::gSet.hudCorner.load() == 2, "hud: the bottom cell picks corner 2");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 185.f, 118.f, 24.f }), list);
        check(app::gSet.hudCorner.load() == 0, "hud: the top cell picks corner 0");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 209.f, 118.f, 24.f }), list);
        check(app::gSet.hudCorner.load() == 1, "hud: the right cell picks corner 1");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 209.f, 118.f, 24.f }), list);
        check(app::gSet.hudCorner.load() == 0, "hud: the left cell picks corner 0");
        app::gSet.hudTarget = true;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 233.f, 374.f, 24.f }), list);
        check(!app::gSet.hudTarget.load(), "hud: the hud target row flips the switch");
        app::gSet.hudSpeed = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 257.f, 374.f, 24.f }), list);
        check(app::gSet.hudSpeed.load(), "hud: the hud speed row flips the switch");
        app::gSet.hudKeys = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 281.f, 374.f, 24.f }), list);
        check(app::gSet.hudKeys.load(), "hud: the hud keys row flips the switch");
        app::gSet.hudEnemies = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 305.f, 374.f, 24.f }), list);
        check(app::gSet.hudEnemies.load(), "hud: the hud enemies row flips the switch");
        app::gSet.nearAlert = 0;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 339.f, 4.f, 4.f }), list);
        check(app::gSet.nearAlert.load() > 40 && app::gSet.nearAlert.load() < 60,
            "hud: the near alert slider sets about 50 m");
        app::gSet.hudScale = 100;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 363.f, 4.f, 4.f }), list);
        check(app::gSet.hudScale.load() > 100 && app::gSet.hudScale.load() < 120,
            "hud: the hud scale slider sets a bigger size");
        app::gSet.compass = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 377.f, 374.f, 24.f }), list);
        check(app::gSet.compass.load(), "hud: the compass row turns the compass on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 377.f, 374.f, 24.f }), list);
        check(!app::gSet.compass.load(), "hud: the compass row turns the compass off");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(15), "hud: simple mode hides the hud page");
        menu::State fallback;
        fallback.page = 15;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "hud: simple mode falls back to visuals from hud");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(15);
        const draw::Rect btn = menu::layout::updateButton("update 9.9.9");
        check(last.y + last.h <= btn.y, "the sixteenth rail slot stays above the update button");
        app::gSet.hud = true;
        app::gSet.hudCorner = 0;
        app::gSet.hudTarget = true;
        app::gSet.hudSpeed = false;
        app::gSet.hudKeys = false;
        app::gSet.hudEnemies = false;
        app::gSet.nearAlert = 0;
        app::gSet.hudScale = 100;
        app::gSet.compass = false;
    }

    // 1.49.0: the misc page holds the trigger burst, magnet and circle rows,
    // the aim marks and the team ESP switch.
    // 1.56.0: rows are 26 px and the aim marks card gains the target hud row.
    {
        app::gSet.uiMode = 1;
        app::gSet.triggerBurst = 1;
        app::gSet.triggerBurstPause = 0;
        app::gSet.triggerMagnet = 0;
        app::gSet.triggerCircle = false;
        app::gSet.aimOffsetX = 0;
        app::gSet.predictionDot = false;
        app::gSet.aimRandomBone = false;
        app::gSet.aim360 = false;
        app::gSet.targetHud = false;
        app::gSet.teamEsp = false;
        app::gSet.teamColor = 0;
        check(menu::pageVisible(16), "misc: advanced mode lists the misc page");
        menu::State state;
        state.page = 16;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawTrigger = false, sawMarks = false, sawTeam = false;
        bool sawBurst = false, sawPause = false, sawMagnet = false, sawCircle = false;
        bool sawOffset = false, sawDot = false, sawBone = false, sawAim360 = false;
        bool sawTargetHud = false;
        bool sawTeamEsp = false, sawTeamColor = false;
        bool sawBlue = false, sawGreen = false, sawCyan = false, sawYellow = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "misc" && t.size == 24.f) sawTitle = true;
            if (t.text == "trigger burst, magnet, circle and aim marks") sawHint = true;
            if (t.text == "trigger" && t.size == 15.f) sawTrigger = true;
            if (t.text == "aim marks" && t.size == 15.f) sawMarks = true;
            if (t.text == "team" && t.size == 15.f) sawTeam = true;
            if (t.text == "burst shots") sawBurst = true;
            if (t.text == "burst pause") sawPause = true;
            if (t.text == "magnet") sawMagnet = true;
            if (t.text == "trigger circle") sawCircle = true;
            if (t.text == "aim offset x") sawOffset = true;
            if (t.text == "prediction dot") sawDot = true;
            if (t.text == "random bone") sawBone = true;
            if (t.text == "aim 360") sawAim360 = true;
            if (t.text == "target hud") sawTargetHud = true;
            if (t.text == "team esp") sawTeamEsp = true;
            if (t.text == "team color") sawTeamColor = true;
            if (t.text == "blue" && t.size == 13.f) sawBlue = true;
            if (t.text == "green" && t.size == 13.f) sawGreen = true;
            if (t.text == "cyan" && t.size == 13.f) sawCyan = true;
            if (t.text == "yellow" && t.size == 13.f) sawYellow = true;
        }
        check(sawTitle && sawHint, "misc: the page paints its title and hint");
        check(sawTrigger && sawMarks && sawTeam, "misc: the page paints its three cards");
        check(sawBurst && sawPause && sawMagnet && sawCircle && sawOffset && sawDot && sawBone
                && sawAim360 && sawTargetHud && sawTeamEsp && sawTeamColor,
            "misc: the cards list all eleven rows");
        check(sawBlue && sawGreen && sawCyan && sawYellow,
            "misc: the team color segment lists the four cells");
        float teamBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 476.f) teamBottom = r.y + r.h;
        check(teamBottom > 0.f && teamBottom <= 596.f, "misc: the last card ends above the toast");

        // 1.56.0: rows at 26 px: trigger card at 122 (rows 161, 187, 213, 239),
        // aim marks at 286 (rows 325, 351, 377, 403, 429), team at 476 (rows
        // 515, 541).
        app::gSet.triggerBurst = 1;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 172.f, 4.f, 4.f }), list);
        check(app::gSet.triggerBurst.load() > 1 && app::gSet.triggerBurst.load() < 5,
            "misc: the burst shots slider adds shots");
        app::gSet.triggerBurstPause = 0;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 198.f, 4.f, 4.f }), list);
        check(app::gSet.triggerBurstPause.load() > 300 && app::gSet.triggerBurstPause.load() < 700,
            "misc: the burst pause slider sets a pause");
        app::gSet.triggerMagnet = 0;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 224.f, 4.f, 4.f }), list);
        check(app::gSet.triggerMagnet.load() > 30 && app::gSet.triggerMagnet.load() < 70,
            "misc: the magnet slider sets a pull");
        app::gSet.triggerCircle = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 239.f, 374.f, 26.f }), list);
        check(app::gSet.triggerCircle.load(), "misc: the trigger circle row flips the switch");
        app::gSet.aimOffsetX = 0;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 336.f, 4.f, 4.f }), list);
        check(app::gSet.aimOffsetX.load() > 0, "misc: the aim offset x slider aims right");
        app::gSet.predictionDot = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 351.f, 374.f, 26.f }), list);
        check(app::gSet.predictionDot.load(), "misc: the prediction dot row flips the switch");
        app::gSet.aimRandomBone = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 377.f, 374.f, 26.f }), list);
        check(app::gSet.aimRandomBone.load(), "misc: the random bone row flips the switch");
        app::gSet.aim360 = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 403.f, 374.f, 26.f }), list);
        check(app::gSet.aim360.load(), "misc: the aim 360 row flips the switch");
        app::gSet.targetHud = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 429.f, 374.f, 26.f }), list);
        check(app::gSet.targetHud.load(), "misc: the target hud row flips the switch");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 429.f, 374.f, 26.f }), list);
        check(!app::gSet.targetHud.load(), "misc: the target hud row flips it back");
        app::gSet.teamEsp = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 515.f, 374.f, 26.f }), list);
        check(app::gSet.teamEsp.load(), "misc: the team esp row flips the switch");
        app::gSet.teamColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 362.f, 541.f, 59.f, 26.f }), list);
        check(app::gSet.teamColor.load() == 1, "misc: the green cell sets team color 1");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 541.f, 59.f, 26.f }), list);
        check(app::gSet.teamColor.load() == 2, "misc: the cyan cell sets team color 2");
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 541.f, 59.f, 26.f }), list);
        check(app::gSet.teamColor.load() == 3, "misc: the yellow cell sets team color 3");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 541.f, 59.f, 26.f }), list);
        check(app::gSet.teamColor.load() == 0, "misc: the blue cell sets team color 0");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(16), "misc: simple mode hides the misc page");
        menu::State fallback;
        fallback.page = 16;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "misc: simple mode falls back to visuals from misc");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(16);
        const draw::Rect btn = menu::layout::updateButton("update 9.9.9");
        check(last.y + last.h <= btn.y, "the seventeenth rail slot stays above the update button");
        app::gSet.triggerBurst = 1;
        app::gSet.triggerBurstPause = 0;
        app::gSet.triggerMagnet = 0;
        app::gSet.triggerCircle = false;
        app::gSet.aimOffsetX = 0;
        app::gSet.predictionDot = false;
        app::gSet.aimRandomBone = false;
        app::gSet.aim360 = false;
        app::gSet.targetHud = false;
        app::gSet.teamEsp = false;
        app::gSet.teamColor = 0;
    }

    // 1.50.0: the hotkeys page holds the five feature toggle keys.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(17), "hotkeys: advanced mode lists the hotkeys page");
        menu::State state;
        state.page = 17;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawCard = false, sawNote = false;
        bool sawEsp = false, sawAimbot = false, sawTriggerbot = false, sawRadar = false;
        bool sawCrosshair = false, sawMode = false, sawHold = false, sawModeNote = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "hotkeys" && t.size == 24.f) sawTitle = true;
            if (t.text == "flip or hold switches with a key") sawHint = true;
            if (t.text == "feature keys") sawCard = true;
            if (t.text == "press a key; delete clears; 0 means no key") sawNote = true;
            if (t.text == "esp key") sawEsp = true;
            if (t.text == "aimbot key") sawAimbot = true;
            if (t.text == "triggerbot key") sawTriggerbot = true;
            if (t.text == "radar key") sawRadar = true;
            if (t.text == "crosshair key") sawCrosshair = true;
            if (t.text == "key mode") sawMode = true;
            if (t.text == "hold feature keys") sawHold = true;
            if (t.text == "hold keeps a switch on while the key is down") sawModeNote = true;
        }
        check(sawTitle && sawHint, "hotkeys: the page paints its title and hint");
        check(sawCard && sawNote, "hotkeys: the page paints the card and the note");
        check(sawEsp && sawAimbot && sawTriggerbot && sawRadar && sawCrosshair,
            "hotkeys: the card lists all five feature keys");
        check(sawMode && sawHold && sawModeNote,
            "hotkeys: the key mode card holds the hold switch and its note");
        float cardBottom = 0.f;
        float modeBottom = 0.f;
        for (const draw::Rect& r : list.rects) {
            if (r.x == 178.f && r.w == 374.f && r.y == 122.f) cardBottom = r.y + r.h;
            if (r.x == 178.f && r.w == 374.f && r.y == 342.f) modeBottom = r.y + r.h;
        }
        check(cardBottom > 0.f && cardBottom <= 596.f, "hotkeys: the card ends above the toast");
        check(modeBottom > 0.f && modeBottom <= 596.f, "hotkeys: the key mode card ends above the toast");
        // 1.51.0: the hold row sits at 381..415.
        app::gSet.featureKeysHold = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 381.f, 374.f, 34.f }), list);
        check(app::gSet.featureKeysHold.load(), "hotkeys: the hold row turns hold mode on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 381.f, 374.f, 34.f }), list);
        check(!app::gSet.featureKeysHold.load(), "hotkeys: the hold row turns hold mode off");

        // 1.52.0: the key check card lists no shared key by default and
        // names a pair when two actions share one key.
        bool sawCheckCard = false, sawSharedNone = false, sawCleanNote = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "key check") sawCheckCard = true;
            if (t.text == "shared keys") sawSharedNone = true;
            if (t.text == "every key is used once") sawCleanNote = true;
        }
        check(sawCheckCard && sawSharedNone, "hotkeys: the key check card shows the shared key row");
        check(sawCleanNote, "hotkeys: a clean key set says every key is used once");
        float checkBottom = 0.f;
        for (const draw::Rect& r : list.rects)
            if (r.x == 178.f && r.w == 374.f && r.y == 456.f) checkBottom = r.y + r.h;
        check(checkBottom > 0.f && checkBottom <= 596.f,
            "hotkeys: the key check card ends above the toast");
        const int savedEspKey = app::gSet.espKey.load();
        const int savedRadarKey = app::gSet.radarKey.load();
        app::gSet.espKey = 0x76;
        app::gSet.radarKey = 0x76;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawPair = false, sawPairKey = false, sawPairNote = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "esp key + radar key") sawPair = true;
            if (t.text == "F7") sawPairKey = true;
            if (t.text == "two switches on one key") sawPairNote = true;
        }
        check(sawPair && sawPairKey, "hotkeys: a shared key pair is named with its key");
        check(sawPairNote, "hotkeys: a shared key explains the clash");
        // A third pair is counted in the note: three keys on one key is 3 pairs.
        app::gSet.aimbotKey = 0x76;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawMore = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "and 1 more pairs") sawMore = true;
        check(sawMore, "hotkeys: extra shared key pairs are counted in the note");
        app::gSet.espKey = savedEspKey;
        app::gSet.radarKey = savedRadarKey;
        app::gSet.aimbotKey = 0;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawCleanAgain = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "every key is used once") sawCleanAgain = true;
        check(sawCleanAgain, "hotkeys: clearing the shared keys restores the clean note");

        // Rows at 161 + i * 28; the chip is 132 x 24 at the right edge.
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 163.f, 132.f, 24.f }), list);
        check(host.startedCapture == 6, "hotkeys: the esp key chip starts capture slot 6");
        check(state.status == "press a key for the esp switch",
            "hotkeys: the esp key chip names the esp switch");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 191.f, 132.f, 24.f }), list);
        check(host.startedCapture == 7, "hotkeys: the aimbot key chip starts capture slot 7");
        check(state.status == "press a key for the aimbot switch",
            "hotkeys: the aimbot key chip names the aimbot switch");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 219.f, 132.f, 24.f }), list);
        check(host.startedCapture == 8, "hotkeys: the triggerbot key chip starts capture slot 8");
        check(state.status == "press a key for the triggerbot switch",
            "hotkeys: the triggerbot key chip names the triggerbot switch");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 247.f, 132.f, 24.f }), list);
        check(host.startedCapture == 9, "hotkeys: the radar key chip starts capture slot 9");
        check(state.status == "press a key for the radar switch",
            "hotkeys: the radar key chip names the radar switch");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 401.f, 275.f, 132.f, 24.f }), list);
        check(host.startedCapture == 10, "hotkeys: the crosshair key chip starts capture slot 10");
        check(state.status == "press a key for the crosshair switch",
            "hotkeys: the crosshair key chip names the crosshair switch");

        // 1.52.0: while a chip waits, escape cancels, delete clears the bind
        // and any other key becomes the new bind.
        check(keys::captureAction(0x1B) == 0, "keys: escape cancels a key wait");
        check(keys::captureAction(0x2E) == -1, "keys: delete clears a key bind");
        check(keys::captureAction('K') == 'K', "keys: any other key becomes the new bind");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(17), "hotkeys: simple mode hides the hotkeys page");
        menu::State fallback;
        fallback.page = 17;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "hotkeys: simple mode falls back to visuals from hotkeys");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(17);
        const draw::Rect btn = menu::layout::updateButton("update 9.9.9");
        check(last.y + last.h <= btn.y, "the eighteenth rail slot stays above the update button");
    }

    // 1.52.0: the layout page holds the watermark, radar spot and screen
    // cards, and every row changes its setting.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(18), "layout: advanced mode lists the layout page");
        menu::State state;
        state.page = 18;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawMark = false, sawSpot = false;
        bool sawScreen = false, sawFps = false, sawClock = false, sawRadar = false;
        bool sawOffsetX = false, sawOffsetY = false, sawCross = false, sawArrow = false;
        bool sawMenuScale = false, sawOverlayFps = false, sawHeading = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "layout" && t.size == 24.f) sawTitle = true;
            if (t.text == "watermark, radar spot and menu size") sawHint = true;
            if (t.text == "watermark") sawMark = true;
            if (t.text == "watermark spot") sawSpot = true;
            if (t.text == "screen") sawScreen = true;
            if (t.text == "watermark fps") sawFps = true;
            if (t.text == "watermark clock") sawClock = true;
            if (t.text == "radar spot") sawRadar = true;
            if (t.text == "radar offset x") sawOffsetX = true;
            if (t.text == "radar offset y") sawOffsetY = true;
            if (t.text == "radar crosshair") sawCross = true;
            if (t.text == "radar heading") sawHeading = true;
            if (t.text == "arrow radius") sawArrow = true;
            if (t.text == "menu scale") sawMenuScale = true;
            if (t.text == "overlay fps") sawOverlayFps = true;
        }
        check(sawTitle && sawHint, "layout: the page paints its title and hint");
        check(sawMark && sawSpot && sawFps && sawClock,
            "layout: the watermark card lists its four rows");
        check(sawRadar && sawOffsetX && sawOffsetY && sawCross && sawHeading,
            "layout: the radar spot card lists its four rows");
        check(sawScreen && sawArrow && sawMenuScale && sawOverlayFps,
            "layout: the screen card lists its three rows");
        float markBottom = 0.f, radarBottom = 0.f, screenBottom = 0.f;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f) continue;
            if (r.y == 122.f) markBottom = r.y + r.h;
            if (r.y == 290.f) radarBottom = r.y + r.h;
            if (r.y == 458.f) screenBottom = r.y + r.h;
        }
        check(markBottom > 0.f && markBottom <= 596.f,
            "layout: the watermark card ends above the toast");
        check(radarBottom > 0.f && radarBottom <= 596.f,
            "layout: the radar spot card ends above the toast");
        check(screenBottom > 0.f && screenBottom <= 596.f,
            "layout: the screen card ends above the toast");

        app::gSet.watermark = false;
        app::gSet.watermarkFps = true;
        app::gSet.watermarkClock = true;
        app::gSet.watermarkSpot = 0;
        app::gSet.radarOffsetX = 0;
        app::gSet.radarOffsetY = 0;
        app::gSet.radarCross = false;
        app::gSet.radarHeading = false;
        app::gSet.arrowRadius = 0;
        app::gSet.menuScale = 100;
        app::gSet.overlayFps = 60;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 27.f }), list);
        check(app::gSet.watermark.load(), "layout: the watermark row turns the watermark on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 27.f }), list);
        check(!app::gSet.watermark.load(), "layout: the watermark row turns the watermark off");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 188.f, 374.f, 27.f }), list);
        check(!app::gSet.watermarkFps.load(), "layout: the watermark fps row turns fps off");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 215.f, 374.f, 27.f }), list);
        check(!app::gSet.watermarkClock.load(), "layout: the watermark clock row turns the clock off");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 242.f, 118.f, 26.f }), list);
        check(app::gSet.watermarkSpot.load() == 1,
            "layout: the bottom spot cell moves the watermark down");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 242.f, 118.f, 26.f }), list);
        check(app::gSet.watermarkSpot.load() == 0, "layout: the top spot cell moves the watermark up");
        app::gSet.watermarkFps = true;
        app::gSet.watermarkClock = true;

        // Slider tracks: x 303, width 164, centred in the 27 px row.
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 339.5f, 82.f, 6.f }), list);
        check(app::gSet.radarOffsetX.load() == -200, "layout: the radar offset x slider moves the radar");
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 366.5f, 82.f, 6.f }), list);
        check(app::gSet.radarOffsetY.load() == 150, "layout: the radar offset y slider moves the radar");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 383.f, 374.f, 27.f }), list);
        check(app::gSet.radarCross.load(), "layout: the radar crosshair row turns the crosshair on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 383.f, 374.f, 27.f }), list);
        check(!app::gSet.radarCross.load(), "layout: the radar crosshair row turns the crosshair off");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 410.f, 374.f, 27.f }), list);
        check(app::gSet.radarHeading.load(), "layout: the radar heading row turns the arrows on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 410.f, 374.f, 27.f }), list);
        check(!app::gSet.radarHeading.load(), "layout: the radar heading row turns the arrows off");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 507.5f, 164.f, 6.f }), list);
        check(app::gSet.arrowRadius.load() == 300, "layout: the arrow radius slider sets the ring radius");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 534.5f, 164.f, 6.f }), list);
        check(app::gSet.menuScale.load() == 110, "layout: the menu scale slider sets the menu size");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 551.f, 118.f, 26.f }), list);
        check(app::gSet.overlayFps.load() == 30, "layout: the 30 fps cell lowers the overlay fps");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 551.f, 118.f, 26.f }), list);
        check(app::gSet.overlayFps.load() == 60, "layout: the 60 fps cell raises the overlay fps");
        app::gSet.watermark = false;
        app::gSet.watermarkFps = true;
        app::gSet.watermarkClock = true;
        app::gSet.watermarkSpot = 0;
        app::gSet.radarOffsetX = 0;
        app::gSet.radarOffsetY = 0;
        app::gSet.radarCross = false;
        app::gSet.radarHeading = false;
        app::gSet.arrowRadius = 0;
        app::gSet.menuScale = 100;
        app::gSet.overlayFps = 60;

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(18), "layout: simple mode hides the layout page");
        menu::State fallback;
        fallback.page = 18;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "layout: simple mode falls back to visuals from layout");
        app::gSet.uiMode = 1;

        const draw::Rect viewSlot = menu::layout::nav(21);
        const draw::Rect last = menu::layout::nav(22);
        const draw::Rect btn = menu::layout::updateButton("update 9.9.9");
        const draw::Rect pager = menu::layout::pager();
        check(viewSlot.y + viewSlot.h <= last.y, "the view rail slot stays above the search slot");
        check(last.y + last.h <= btn.y, "the twenty-third rail slot stays above the update button");
        check(last.y + last.h <= pager.y, "the twenty-third rail slot stays above the page pager");
    }

    // 1.54.0: the screen page holds capture, menu, aim view and radar marks.
    // 1.55.0: the radar marks card gains a second row with the icon style.
    // 1.56.0: it gains radar rings and radar sweep as rows 2 and 3.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(19), "screen: advanced mode lists the screen page");
        menu::State state;
        state.page = 19;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawCapture = false, sawMenu = false, sawView = false;
        bool sawMarks = false, sawStream = false, sawHold = false, sawHide = false;
        bool sawRadarHealth = false, sawRadarIcon = false, sawRings = false, sawSweep = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "screen") sawTitle = true;
            if (t.text == "capture") sawCapture = true;
            if (t.text == "menu") sawMenu = true;
            if (t.text == "aim view") sawView = true;
            if (t.text == "radar marks") sawMarks = true;
            if (t.text == "stream proof") sawStream = true;
            if (t.text == "hold menu key") sawHold = true;
            if (t.text == "hide crosshair") sawHide = true;
            if (t.text == "radar health") sawRadarHealth = true;
            if (t.text == "radar icon") sawRadarIcon = true;
            if (t.text == "radar rings") sawRings = true;
            if (t.text == "radar sweep") sawSweep = true;
        }
        check(sawTitle && sawCapture && sawMenu && sawView && sawMarks,
            "screen: the page paints four cards");
        check(sawStream && sawHold && sawHide && sawRadarHealth && sawRadarIcon && sawRings
                && sawSweep,
            "screen: every card holds its rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 4, "screen: four cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "screen: the last card ends above the status toast");

        // Cards start at 122, 229, 336 and 443; each row sits 39 px down.
        app::gSet.streamProof = true;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 27.f }), list);
        check(!app::gSet.streamProof.load(), "screen: the stream proof row lets capture see the overlay");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 27.f }), list);
        check(app::gSet.streamProof.load(), "screen: the stream proof row hides it again");
        app::gSet.menuHold = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 268.f, 374.f, 27.f }), list);
        check(app::gSet.menuHold.load(), "screen: the hold menu key row turns hold on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 268.f, 374.f, 27.f }), list);
        check(!app::gSet.menuHold.load(), "screen: the hold menu key row turns hold off");
        app::gSet.crosshairAimHide = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 375.f, 374.f, 27.f }), list);
        check(app::gSet.crosshairAimHide.load(), "screen: the hide crosshair row turns hiding on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 375.f, 374.f, 27.f }), list);
        check(!app::gSet.crosshairAimHide.load(), "screen: the hide crosshair row turns hiding off");
        // 1.56.0: marks rows at 482, 506, 530 and 554, 24 px high.
        app::gSet.radarHealth = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 482.f, 374.f, 24.f }), list);
        check(app::gSet.radarHealth.load(), "screen: the radar health row turns the ring on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 482.f, 374.f, 24.f }), list);
        check(!app::gSet.radarHealth.load(), "screen: the radar health row turns the ring off");
        // Radar icon segment at y 506, x 303, three 78 px cells.
        app::gSet.radarIcon = 0;
        menu::build(host, state, clickAt(draw::Rect{ 382.f, 506.f, 78.f, 24.f }), list);
        check(app::gSet.radarIcon.load() == 1, "screen: the arrow cell picks the arrow icon");
        menu::build(host, state, clickAt(draw::Rect{ 461.f, 506.f, 78.f, 24.f }), list);
        check(app::gSet.radarIcon.load() == 2, "screen: the ring cell picks the ring icon");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 506.f, 78.f, 24.f }), list);
        check(app::gSet.radarIcon.load() == 0, "screen: the dot cell picks the dot icon");
        app::gSet.radarRings = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 530.f, 374.f, 24.f }), list);
        check(app::gSet.radarRings.load(), "screen: the radar rings row turns the rings on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 530.f, 374.f, 24.f }), list);
        check(!app::gSet.radarRings.load(), "screen: the radar rings row turns the rings off");
        app::gSet.radarSweep = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 554.f, 374.f, 24.f }), list);
        check(app::gSet.radarSweep.load(), "screen: the radar sweep row turns the sweep on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 554.f, 374.f, 24.f }), list);
        check(!app::gSet.radarSweep.load(), "screen: the radar sweep row turns the sweep off");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(19), "screen: simple mode hides the screen page");
        menu::State fallback;
        fallback.page = 19;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "screen: simple mode falls back to visuals from screen");
        app::gSet.uiMode = 1;
    }

    // 1.57.0: the look page holds radar look, target look and the event log.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(20), "look: advanced mode lists the look page");
        menu::State state;
        state.page = 20;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawRadar = false, sawTarget = false, sawLog = false;
        bool sawAuto = false, sawRangeLabel = false, sawNorth = false, sawScale = false;
        bool sawColor = false, sawBar = false, sawLocked = false;
        bool sawCorner = false, sawSide = false, sawTime = false, sawOpacity = false;
        bool sawGold = false, sawWhite = false, sawRed = false, sawCyan = false;
        bool sawTop = false, sawBottom = false, sawLeft = false, sawRight = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "look") sawTitle = true;
            if (t.text == "radar look") sawRadar = true;
            if (t.text == "target look") sawTarget = true;
            if (t.text == "event log") sawLog = true;
            if (t.text == "radar auto") sawAuto = true;
            if (t.text == "radar range label") sawRangeLabel = true;
            if (t.text == "radar north mark") sawNorth = true;
            if (t.text == "radar dot scale") sawScale = true;
            if (t.text == "target color") sawColor = true;
            if (t.text == "target hud bar") sawBar = true;
            if (t.text == "target hud locked") sawLocked = true;
            if (t.text == "log corner") sawCorner = true;
            if (t.text == "log side") sawSide = true;
            if (t.text == "log time") sawTime = true;
            if (t.text == "log opacity") sawOpacity = true;
            if (t.text == "gold" && t.size == 13.f) sawGold = true;
            if (t.text == "white" && t.size == 13.f) sawWhite = true;
            if (t.text == "red" && t.size == 13.f) sawRed = true;
            if (t.text == "cyan" && t.size == 13.f) sawCyan = true;
            if (t.text == "top" && t.size == 13.f) sawTop = true;
            if (t.text == "bottom" && t.size == 13.f) sawBottom = true;
            if (t.text == "left" && t.size == 13.f) sawLeft = true;
            if (t.text == "right" && t.size == 13.f) sawRight = true;
        }
        check(sawTitle && sawRadar && sawTarget && sawLog,
            "look: the page paints its title and three cards");
        check(sawAuto && sawRangeLabel && sawNorth && sawScale && sawColor && sawBar && sawLocked
                && sawLog && sawCorner && sawSide && sawTime && sawOpacity,
            "look: the cards list all twelve rows");
        check(sawGold && sawWhite && sawRed && sawCyan,
            "look: the target color segment lists the four cells");
        check(sawTop && sawBottom && sawLeft && sawRight,
            "look: the log corner and side segments list their cells");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "look: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "look: the last card ends above the status toast");

        // Cards start at 122, 278 and 410; rows are 24 px: radar rows at 161,
        // 185, 209 and 233; target rows at 317, 341 and 365; log rows at 449,
        // 473, 497, 521 and 545.
        app::gSet.radarAuto = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 24.f }), list);
        check(app::gSet.radarAuto.load(), "look: the radar auto row turns auto range on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 24.f }), list);
        check(!app::gSet.radarAuto.load(), "look: the radar auto row turns auto range off");
        app::gSet.radarRangeLabel = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 185.f, 374.f, 24.f }), list);
        check(app::gSet.radarRangeLabel.load(), "look: the radar range label row turns the label on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 185.f, 374.f, 24.f }), list);
        check(!app::gSet.radarRangeLabel.load(), "look: the radar range label row turns the label off");
        app::gSet.radarNorthMark = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 209.f, 374.f, 24.f }), list);
        check(app::gSet.radarNorthMark.load(), "look: the radar north mark row turns the mark on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 209.f, 374.f, 24.f }), list);
        check(!app::gSet.radarNorthMark.load(), "look: the radar north mark row turns the mark off");
        app::gSet.radarDotScale = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 233.f, 374.f, 24.f }), list);
        check(app::gSet.radarDotScale.load(), "look: the radar dot scale row turns dot scale on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 233.f, 374.f, 24.f }), list);
        check(!app::gSet.radarDotScale.load(), "look: the radar dot scale row turns dot scale off");
        // Target color segment at y 317, x 303, four 59 px cells.
        app::gSet.targetColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 382.f, 317.f, 59.f, 24.f }), list);
        check(app::gSet.targetColor.load() == 1, "look: the white cell picks the white target color");
        menu::build(host, state, clickAt(draw::Rect{ 441.f, 317.f, 59.f, 24.f }), list);
        check(app::gSet.targetColor.load() == 2, "look: the red cell picks the red target color");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 317.f, 59.f, 24.f }), list);
        check(app::gSet.targetColor.load() == 3, "look: the cyan cell picks the cyan target color");
        menu::build(host, state, clickAt(draw::Rect{ 323.f, 317.f, 59.f, 24.f }), list);
        check(app::gSet.targetColor.load() == 0, "look: the gold cell picks the gold target color");
        app::gSet.targetHudBar = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 341.f, 374.f, 24.f }), list);
        check(app::gSet.targetHudBar.load(), "look: the target hud bar row turns the bar on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 341.f, 374.f, 24.f }), list);
        check(!app::gSet.targetHudBar.load(), "look: the target hud bar row turns the bar off");
        app::gSet.targetHudLocked = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 365.f, 374.f, 24.f }), list);
        check(app::gSet.targetHudLocked.load(), "look: the target hud locked row turns locked only on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 365.f, 374.f, 24.f }), list);
        check(!app::gSet.targetHudLocked.load(), "look: the target hud locked row turns locked only off");
        app::gSet.eventLog = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 449.f, 374.f, 24.f }), list);
        check(app::gSet.eventLog.load(), "look: the event log row turns the log on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 449.f, 374.f, 24.f }), list);
        check(!app::gSet.eventLog.load(), "look: the event log row turns the log off");
        // Log corner segment at y 473 and side segment at y 497, two 118 px cells.
        app::gSet.eventLogCorner = 0;
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 473.f, 118.f, 24.f }), list);
        check(app::gSet.eventLogCorner.load() == 2, "look: the bottom cell moves the log to the bottom");
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 497.f, 118.f, 24.f }), list);
        check(app::gSet.eventLogCorner.load() == 3, "look: the right cell moves the log to the right");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 473.f, 118.f, 24.f }), list);
        check(app::gSet.eventLogCorner.load() == 1, "look: the top cell moves the log to the top");
        menu::build(host, state, clickAt(draw::Rect{ 303.f, 497.f, 118.f, 24.f }), list);
        check(app::gSet.eventLogCorner.load() == 0, "look: the left cell moves the log to the left");
        app::gSet.eventLogSeconds = 6;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 530.f, 4.f, 4.f }), list);
        check(app::gSet.eventLogSeconds.load() > 10 && app::gSet.eventLogSeconds.load() < 22,
            "look: the log time slider sets a longer life");
        app::gSet.eventLogOpacity = 100;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 554.f, 4.f, 4.f }), list);
        check(app::gSet.eventLogOpacity.load() > 40 && app::gSet.eventLogOpacity.load() < 70,
            "look: the log opacity slider sets a lower opacity");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(20), "look: simple mode hides the look page");
        menu::State fallback;
        fallback.page = 20;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "look: simple mode falls back to visuals from look");
        app::gSet.uiMode = 1;

        app::gSet.radarAuto = false;
        app::gSet.radarRangeLabel = false;
        app::gSet.radarNorthMark = false;
        app::gSet.radarDotScale = false;
        app::gSet.targetColor = 0;
        app::gSet.targetHudBar = false;
        app::gSet.targetHudLocked = false;
        app::gSet.eventLog = false;
        app::gSet.eventLogCorner = 0;
        app::gSet.eventLogSeconds = 6;
        app::gSet.eventLogOpacity = 100;
    }

    // 1.58.0: the view page holds tracking marks, readouts and look extras.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(21), "view: advanced mode lists the view page");
        menu::State state;
        state.page = 21;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawTracking = false, sawReadouts = false, sawExtras = false;
        bool sawLastSeen = false, sawDeath = false, sawMarkTime = false;
        bool sawSpeed = false, sawFov = false, sawOffsetX = false, sawOffsetY = false;
        bool sawScale = false, sawDim = false, sawAimFov = false, sawTrigger = false;
        bool sawMenuOpacity = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "view") sawTitle = true;
            if (t.text == "tracking") sawTracking = true;
            if (t.text == "readouts") sawReadouts = true;
            if (t.text == "look extras") sawExtras = true;
            if (t.text == "radar last seen") sawLastSeen = true;
            if (t.text == "death mark") sawDeath = true;
            if (t.text == "mark time") sawMarkTime = true;
            if (t.text == "target speed") sawSpeed = true;
            if (t.text == "hud fov") sawFov = true;
            if (t.text == "hud offset x") sawOffsetX = true;
            if (t.text == "hud offset y") sawOffsetY = true;
            if (t.text == "watermark scale") sawScale = true;
            if (t.text == "menu dim") sawDim = true;
            if (t.text == "aim fov scale") sawAimFov = true;
            if (t.text == "trigger distance") sawTrigger = true;
            if (t.text == "menu opacity") sawMenuOpacity = true;
        }
        check(sawTitle && sawTracking && sawReadouts && sawExtras,
            "view: the page paints its title and three cards");
        check(sawLastSeen && sawDeath && sawMarkTime && sawSpeed && sawFov && sawOffsetX
                && sawOffsetY && sawScale && sawDim && sawAimFov && sawTrigger && sawMenuOpacity,
            "view: the cards list all twelve rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "view: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "view: the last card ends above the status toast");

        // Cards start at 122, 254 and 410; rows are 24 px: tracking rows at
        // 161, 185 and 209; readout rows at 293, 317, 341 and 365; extra rows
        // at 449, 473, 497 and 521.
        app::gSet.radarLastSeen = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 24.f }), list);
        check(app::gSet.radarLastSeen.load(), "view: the radar last seen row turns the ring on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 161.f, 374.f, 24.f }), list);
        check(!app::gSet.radarLastSeen.load(), "view: the radar last seen row turns the ring off");
        app::gSet.deathMark = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 185.f, 374.f, 24.f }), list);
        check(app::gSet.deathMark.load(), "view: the death mark row turns the mark on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 185.f, 374.f, 24.f }), list);
        check(!app::gSet.deathMark.load(), "view: the death mark row turns the mark off");
        app::gSet.markSeconds = 4;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 218.f, 4.f, 4.f }), list);
        check(app::gSet.markSeconds.load() > 4 && app::gSet.markSeconds.load() < 8,
            "view: the mark time slider sets a longer life");
        app::gSet.targetHudSpeed = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 293.f, 374.f, 24.f }), list);
        check(app::gSet.targetHudSpeed.load(), "view: the target speed row turns the speed on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 293.f, 374.f, 24.f }), list);
        check(!app::gSet.targetHudSpeed.load(), "view: the target speed row turns the speed off");
        app::gSet.hudFov = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 317.f, 374.f, 24.f }), list);
        check(app::gSet.hudFov.load(), "view: the hud fov row turns the fov line on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 317.f, 374.f, 24.f }), list);
        check(!app::gSet.hudFov.load(), "view: the hud fov row turns the fov line off");
        app::gSet.hudOffsetX = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 350.f, 4.f, 4.f }), list);
        check(app::gSet.hudOffsetX.load() > 100 && app::gSet.hudOffsetX.load() < 300,
            "view: the hud offset x slider moves the pill right");
        app::gSet.hudOffsetY = 0;
        menu::build(host, state, clickAt(draw::Rect{ 344.f, 374.f, 4.f, 4.f }), list);
        check(app::gSet.hudOffsetY.load() < -50 && app::gSet.hudOffsetY.load() > -250,
            "view: the hud offset y slider moves the pill up");
        app::gSet.watermarkScale = 100;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 458.f, 4.f, 4.f }), list);
        check(app::gSet.watermarkScale.load() > 100 && app::gSet.watermarkScale.load() < 120,
            "view: the watermark scale slider grows the watermark");
        app::gSet.menuDim = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 473.f, 374.f, 24.f }), list);
        check(app::gSet.menuDim.load(), "view: the menu dim row turns the dim on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 473.f, 374.f, 24.f }), list);
        check(!app::gSet.menuDim.load(), "view: the menu dim row turns the dim off");
        app::gSet.aimFovScale = false;
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 497.f, 374.f, 24.f }), list);
        check(app::gSet.aimFovScale.load(), "view: the aim fov scale row turns the scale on");
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 497.f, 374.f, 24.f }), list);
        check(!app::gSet.aimFovScale.load(), "view: the aim fov scale row turns the scale off");
        app::gSet.triggerDistance = 0;
        menu::build(host, state, clickAt(draw::Rect{ 344.f, 530.f, 4.f, 4.f }), list);
        check(app::gSet.triggerDistance.load() > 20 && app::gSet.triggerDistance.load() < 80,
            "view: the trigger distance slider sets a shorter range");
        // 1.59.0: menu opacity is row 4 of the extras card, track y 554..560.
        app::gSet.menuOpacity = 100;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 557.f, 4.f, 4.f }), list);
        check(app::gSet.menuOpacity.load() > 60 && app::gSet.menuOpacity.load() < 100,
            "view: the menu opacity slider fades the menu");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(21), "view: simple mode hides the view page");
        menu::State fallback;
        fallback.page = 21;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "view: simple mode falls back to visuals from view");
        app::gSet.uiMode = 1;

        app::gSet.radarLastSeen = false;
        app::gSet.deathMark = false;
        app::gSet.markSeconds = 4;
        app::gSet.targetHudSpeed = false;
        app::gSet.hudFov = false;
        app::gSet.hudOffsetX = 0;
        app::gSet.hudOffsetY = 0;
        app::gSet.watermarkScale = 100;
        app::gSet.menuDim = false;
        app::gSet.aimFovScale = false;
        app::gSet.triggerDistance = 0;
        app::gSet.menuOpacity = 100;
    }

    // 1.59.0: the fov page holds the fov ring shape, the aim line look and
    // the target marks.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(22), "fov: advanced mode lists the fov page");
        menu::State state;
        state.page = 22;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawRing = false, sawLine = false, sawMarks = false;
        bool sawOffsetX = false, sawOffsetY = false, sawHeight = false, sawEdge = false;
        bool sawColor = false, sawOpacity = false, sawDot = false;
        bool sawSize = false, sawThickness = false, sawScale = false, sawFilled = false;
        bool sawSelf = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "fov") sawTitle = true;
            if (t.text == "fov circle") sawRing = true;
            if (t.text == "aim line") sawLine = true;
            if (t.text == "markers") sawMarks = true;
            if (t.text == "fov offset x") sawOffsetX = true;
            if (t.text == "fov offset y") sawOffsetY = true;
            if (t.text == "fov height") sawHeight = true;
            if (t.text == "aim edge") sawEdge = true;
            if (t.text == "line color") sawColor = true;
            if (t.text == "line opacity") sawOpacity = true;
            if (t.text == "line dot") sawDot = true;
            if (t.text == "marker size") sawSize = true;
            if (t.text == "marker thickness") sawThickness = true;
            if (t.text == "arrow scale") sawScale = true;
            if (t.text == "arrow filled") sawFilled = true;
            if (t.text == "radar self") sawSelf = true;
        }
        check(sawTitle && sawRing && sawLine && sawMarks,
            "fov: the page paints its title and three cards");
        check(sawOffsetX && sawOffsetY && sawHeight && sawEdge && sawColor && sawOpacity
                && sawDot && sawSize && sawThickness && sawScale && sawFilled && sawSelf,
            "fov: the cards list all twelve rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "fov: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "fov: the last card ends above the status toast");

        // Cards start at 122, 278 and 410; rows are 24 px: ring rows at 161,
        // 185, 209 and 233; line rows at 317, 341 and 365; mark rows at 449,
        // 473, 497, 521 and 545.
        app::gSet.fovOffsetX = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.fovOffsetX.load() > 100 && app::gSet.fovOffsetX.load() < 300,
            "fov: the fov offset x slider moves the ring right");
        app::gSet.fovOffsetY = 0;
        menu::build(host, state, clickAt(draw::Rect{ 344.f, 197.f, 4.f, 4.f }), list);
        check(app::gSet.fovOffsetY.load() < -50 && app::gSet.fovOffsetY.load() > -250,
            "fov: the fov offset y slider moves the ring up");
        app::gSet.fovHeight = 100;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.fovHeight.load() > 100 && app::gSet.fovHeight.load() < 150,
            "fov: the fov height slider makes the ring taller");
        app::gSet.aimEdge = 100;
        menu::build(host, state, clickAt(draw::Rect{ 344.f, 245.f, 4.f, 4.f }), list);
        check(app::gSet.aimEdge.load() > 0 && app::gSet.aimEdge.load() < 100,
            "fov: the aim edge slider fades the aim near the ring");
        app::gSet.aimLineColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 509.f, 330.f, 4.f, 4.f }), list);
        check(app::gSet.aimLineColor.load() == 3, "fov: the line color segment picks cyan");
        app::gSet.aimLineOpacity = 100;
        menu::build(host, state, clickAt(draw::Rect{ 385.f, 353.f, 4.f, 4.f }), list);
        check(app::gSet.aimLineOpacity.load() > 20 && app::gSet.aimLineOpacity.load() < 100,
            "fov: the line opacity slider fades the aim line");
        app::gSet.aimLineDot = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 377.f, 4.f, 4.f }), list);
        check(app::gSet.aimLineDot.load(), "fov: the line dot row turns the dot on");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 377.f, 4.f, 4.f }), list);
        check(!app::gSet.aimLineDot.load(), "fov: the line dot row turns the dot off");
        app::gSet.markerSize = 12;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 461.f, 4.f, 4.f }), list);
        check(app::gSet.markerSize.load() > 12 && app::gSet.markerSize.load() < 20,
            "fov: the marker size slider grows the marker");
        app::gSet.markerThickness = 2;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 485.f, 4.f, 4.f }), list);
        check(app::gSet.markerThickness.load() > 2 && app::gSet.markerThickness.load() <= 4,
            "fov: the marker thickness slider thickens the marker");
        app::gSet.arrowScale = 100;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 509.f, 4.f, 4.f }), list);
        check(app::gSet.arrowScale.load() > 100 && app::gSet.arrowScale.load() < 150,
            "fov: the arrow scale slider grows the edge arrows");
        app::gSet.arrowFilled = true;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 533.f, 4.f, 4.f }), list);
        check(!app::gSet.arrowFilled.load(), "fov: the arrow filled row turns the fill off");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 533.f, 4.f, 4.f }), list);
        check(app::gSet.arrowFilled.load(), "fov: the arrow filled row turns the fill on");
        app::gSet.radarSelf = true;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 557.f, 4.f, 4.f }), list);
        check(!app::gSet.radarSelf.load(), "fov: the radar self row hides the self mark");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 557.f, 4.f, 4.f }), list);
        check(app::gSet.radarSelf.load(), "fov: the radar self row shows the self mark");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(22), "fov: simple mode hides the fov page");
        menu::State fallback;
        fallback.page = 22;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "fov: simple mode falls back to visuals from fov");
        app::gSet.uiMode = 1;

        app::gSet.fovOffsetX = 0;
        app::gSet.fovOffsetY = 0;
        app::gSet.fovHeight = 100;
        app::gSet.aimEdge = 100;
        app::gSet.aimLineColor = 0;
        app::gSet.aimLineOpacity = 100;
        app::gSet.aimLineDot = false;
        app::gSet.markerSize = 12;
        app::gSet.markerThickness = 2;
        app::gSet.arrowScale = 100;
        app::gSet.arrowFilled = true;
        app::gSet.radarSelf = true;
    }

    // 1.60.0: the trail page holds the esp trail, the move arrow and the
    // radar colour.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(23), "trail: advanced mode lists the trail page");
        menu::State state;
        state.page = 23;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawTrail = false, sawArrow = false, sawRadar = false;
        bool sawEspTrail = false, sawDots = false, sawTime = false, sawWidth = false;
        bool sawMoveArrow = false, sawLen = false, sawColor = false, sawMoving = false;
        bool sawRadarColor = false, sawFrame = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "trail") sawTitle = true;
            if (t.text == "esp trail") sawEspTrail = true;
            if (t.text == "move arrow") sawMoveArrow = true;
            if (t.text == "radar color") sawRadarColor = true;
            if (t.text == "trail dots") sawDots = true;
            if (t.text == "trail time") sawTime = true;
            if (t.text == "trail width") sawWidth = true;
            if (t.text == "arrow length") sawLen = true;
            if (t.text == "arrow color") sawColor = true;
            if (t.text == "arrow only moving") sawMoving = true;
            if (t.text == "radar frame") sawFrame = true;
        }
        check(sawTitle && sawEspTrail && sawMoveArrow && sawRadarColor,
            "trail: the page paints its title and three cards");
        check(sawDots && sawTime && sawWidth && sawLen && sawColor && sawMoving && sawFrame,
            "trail: the cards list all ten rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "trail: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "trail: the last card ends above the status toast");

        // Cards start at 122, 278 and 434; rows are 24 px: trail rows at 161,
        // 185, 209 and 233; arrow rows at 317, 341, 365 and 389; radar rows
        // at 473 and 497.
        app::gSet.espTrail = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.espTrail.load(), "trail: the esp trail row turns the trail on");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 173.f, 4.f, 4.f }), list);
        check(!app::gSet.espTrail.load(), "trail: the esp trail row turns the trail off");
        app::gSet.trailDots = 6;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 197.f, 4.f, 4.f }), list);
        check(app::gSet.trailDots.load() > 6 && app::gSet.trailDots.load() < 12,
            "trail: the trail dots slider adds dots");
        app::gSet.trailTime = 1.5f;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.trailTime.load() > 1.5f && app::gSet.trailTime.load() < 4.f,
            "trail: the trail time slider makes the trail longer");
        app::gSet.trailWidth = 2;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 245.f, 4.f, 4.f }), list);
        check(app::gSet.trailWidth.load() > 2 && app::gSet.trailWidth.load() <= 4,
            "trail: the trail width slider thickens the trail");
        app::gSet.moveArrow = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 329.f, 4.f, 4.f }), list);
        check(app::gSet.moveArrow.load(), "trail: the move arrow row turns the arrow on");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 329.f, 4.f, 4.f }), list);
        check(!app::gSet.moveArrow.load(), "trail: the move arrow row turns the arrow off");
        app::gSet.moveArrowLen = 10;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 353.f, 4.f, 4.f }), list);
        check(app::gSet.moveArrowLen.load() > 10 && app::gSet.moveArrowLen.load() < 20,
            "trail: the arrow length slider grows the arrow");
        app::gSet.moveArrowColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 450.f, 377.f, 4.f, 4.f }), list);
        check(app::gSet.moveArrowColor.load() == 2, "trail: the arrow color segment picks cyan");
        app::gSet.moveArrowMove = true;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 401.f, 4.f, 4.f }), list);
        check(!app::gSet.moveArrowMove.load(), "trail: the arrow only moving row turns the filter off");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 401.f, 4.f, 4.f }), list);
        check(app::gSet.moveArrowMove.load(), "trail: the arrow only moving row turns the filter on");
        app::gSet.radarColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 485.f, 4.f, 4.f }), list);
        check(app::gSet.radarColor.load() == 4, "trail: the radar color segment picks red");
        app::gSet.radarFrame = true;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 509.f, 4.f, 4.f }), list);
        check(!app::gSet.radarFrame.load(), "trail: the radar frame row hides the frame");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 509.f, 4.f, 4.f }), list);
        check(app::gSet.radarFrame.load(), "trail: the radar frame row shows the frame");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(23), "trail: simple mode hides the trail page");
        menu::State fallback;
        fallback.page = 23;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "trail: simple mode falls back to visuals from trail");
        app::gSet.uiMode = 1;

        app::gSet.espTrail = false;
        app::gSet.trailDots = 6;
        app::gSet.trailTime = 1.5f;
        app::gSet.trailWidth = 2;
        app::gSet.moveArrow = false;
        app::gSet.moveArrowLen = 10;
        app::gSet.moveArrowColor = 0;
        app::gSet.moveArrowMove = true;
        app::gSet.radarColor = 0;
        app::gSet.radarFrame = true;
    }

    // 1.61.0: the feel page holds the aim pull, the aim spring and the
    // trigger target.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(24), "feel: advanced mode lists the feel page");
        menu::State state;
        state.page = 24;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawPull = false, sawSpring = false, sawTrigger = false;
        bool sawStrength = false, sawVertical = false, sawCurve = false;
        bool sawSpringRow = false, sawSettle = false, sawDamping = false;
        bool sawSlack = false, sawReactVar = false, sawMark = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "feel") sawTitle = true;
            if (t.text == "aim pull") sawPull = true;
            if (t.text == "aim spring") sawSpring = true;
            if (t.text == "trigger target") sawTrigger = true;
            if (t.text == "aim strength") sawStrength = true;
            if (t.text == "vertical scale") sawVertical = true;
            if (t.text == "edge curve") sawCurve = true;
            if (t.text == "spring") sawSpringRow = true;
            if (t.text == "settle time") sawSettle = true;
            if (t.text == "damping") sawDamping = true;
            if (t.text == "box slack") sawSlack = true;
            if (t.text == "react var") sawReactVar = true;
            if (t.text == "trigger mark") sawMark = true;
        }
        check(sawTitle && sawPull && sawSpring && sawTrigger,
            "feel: the page paints its title and three cards");
        check(sawStrength && sawVertical && sawCurve && sawSpringRow && sawSettle && sawDamping
                && sawSlack && sawReactVar && sawMark,
            "feel: the cards list all ten rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "feel: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "feel: the last card ends above the status toast");

        // Cards start at 122, 254 and 386; rows are 24 px: pull rows at 161,
        // 185 and 209; spring rows at 293, 317 and 341; trigger rows at 425,
        // 449 and 473.
        app::gSet.aimStrength = 100;
        menu::build(host, state, clickAt(draw::Rect{ 344.f, 170.f, 4.f, 4.f }), list);
        check(app::gSet.aimStrength.load() < 100 && app::gSet.aimStrength.load() >= 10,
            "feel: the aim strength slider lowers the pull");
        app::gSet.aimVertical = 100;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 194.f, 4.f, 4.f }), list);
        check(app::gSet.aimVertical.load() > 100 && app::gSet.aimVertical.load() <= 200,
            "feel: the vertical scale slider raises the vertical step");
        app::gSet.aimEdgeCurve = 0;
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.aimEdgeCurve.load() == 1, "feel: the edge curve segment picks linear");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.aimEdgeCurve.load() == 2, "feel: the edge curve segment picks sharp");
        app::gSet.aimSpring = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 305.f, 4.f, 4.f }), list);
        check(app::gSet.aimSpring.load(), "feel: the spring row turns the spring on");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 305.f, 4.f, 4.f }), list);
        check(!app::gSet.aimSpring.load(), "feel: the spring row turns the spring off");
        app::gSet.aimSettle = 160;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 329.f, 4.f, 4.f }), list);
        check(app::gSet.aimSettle.load() > 160 && app::gSet.aimSettle.load() <= 600,
            "feel: the settle time slider makes the spring slower");
        app::gSet.aimDamping = 100;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 353.f, 4.f, 4.f }), list);
        check(app::gSet.aimDamping.load() > 100 && app::gSet.aimDamping.load() <= 150,
            "feel: the damping slider raises the damping");
        app::gSet.triggerTarget = 0;
        menu::build(host, state, clickAt(draw::Rect{ 450.f, 437.f, 4.f, 4.f }), list);
        check(app::gSet.triggerTarget.load() == 2, "feel: the trigger target segment picks chest");
        menu::build(host, state, clickAt(draw::Rect{ 510.f, 437.f, 4.f, 4.f }), list);
        check(app::gSet.triggerTarget.load() == 3, "feel: the trigger target segment picks box");
        app::gSet.triggerSlack = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 461.f, 4.f, 4.f }), list);
        check(app::gSet.triggerSlack.load() > 0 && app::gSet.triggerSlack.load() <= 20,
            "feel: the box slack slider adds slack");
        app::gSet.triggerReactVar = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 485.f, 4.f, 4.f }), list);
        check(app::gSet.triggerReactVar.load() > 0 && app::gSet.triggerReactVar.load() <= 200,
            "feel: the react var slider adds a random wait");
        // 1.62.0: the trigger mark row sits at 497..521.
        app::gSet.triggerMark = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 509.f, 4.f, 4.f }), list);
        check(app::gSet.triggerMark.load(), "feel: the trigger mark row turns the mark on");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 509.f, 4.f, 4.f }), list);
        check(!app::gSet.triggerMark.load(), "feel: the trigger mark row turns the mark off");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(24), "feel: simple mode hides the feel page");
        menu::State fallback;
        fallback.page = 24;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "feel: simple mode falls back to visuals from feel");
        app::gSet.uiMode = 1;

        app::gSet.aimStrength = 100;
        app::gSet.aimVertical = 100;
        app::gSet.aimEdgeCurve = 0;
        app::gSet.aimSpring = false;
        app::gSet.aimSettle = 160;
        app::gSet.aimDamping = 100;
        app::gSet.triggerTarget = 0;
        app::gSet.triggerSlack = 0;
        app::gSet.triggerReactVar = 0;
        app::gSet.triggerMark = false;
    }

    // 1.62.0: the colors page holds the per-element colours and the rgb speed.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(25), "colors: advanced mode lists the colors page");
        menu::State state;
        state.page = 25;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawBox = false, sawMarks = false, sawWorld = false;
        bool sawBoxColor = false, sawSnap = false, sawText = false;
        bool sawHead = false, sawRadarDot = false, sawOff = false;
        bool sawTrail = false, sawCompass = false, sawRgb = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "colors") sawTitle = true;
            if (t.text == "box and lines") sawBox = true;
            if (t.text == "marks") sawMarks = true;
            if (t.text == "world") sawWorld = true;
            if (t.text == "box color") sawBoxColor = true;
            if (t.text == "snapline color") sawSnap = true;
            if (t.text == "text color") sawText = true;
            if (t.text == "head color") sawHead = true;
            if (t.text == "radar dot color") sawRadarDot = true;
            if (t.text == "offscreen color") sawOff = true;
            if (t.text == "trail color") sawTrail = true;
            if (t.text == "compass color") sawCompass = true;
            if (t.text == "rgb speed") sawRgb = true;
        }
        check(sawTitle && sawBox && sawMarks && sawWorld,
            "colors: the page paints its title and three cards");
        check(sawBoxColor && sawSnap && sawText && sawHead && sawRadarDot && sawOff
                && sawTrail && sawCompass && sawRgb,
            "colors: the cards list all nine rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "colors: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "colors: the last card ends above the status toast");

        // Cards start at 122, 254 and 386; rows are 24 px: box rows at 161,
        // 185 and 209; marks rows at 293, 317 and 341; world rows at 425,
        // 449 and 473. The five tint cells are 47.2 px wide from x 303.
        app::gSet.boxColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 420.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.boxColor.load() == 2, "colors: the box color segment picks cyan");
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.boxColor.load() == 4, "colors: the box color segment picks pink");
        app::gSet.snaplineColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 470.f, 197.f, 4.f, 4.f }), list);
        check(app::gSet.snaplineColor.load() == 3, "colors: the snapline color segment picks gold");
        app::gSet.textColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 370.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.textColor.load() == 1, "colors: the text color segment picks white");
        app::gSet.headColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 420.f, 305.f, 4.f, 4.f }), list);
        check(app::gSet.headColor.load() == 2, "colors: the head color segment picks cyan");
        app::gSet.radarDotColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 470.f, 329.f, 4.f, 4.f }), list);
        check(app::gSet.radarDotColor.load() == 3, "colors: the radar dot color segment picks gold");
        app::gSet.offscreenColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 353.f, 4.f, 4.f }), list);
        check(app::gSet.offscreenColor.load() == 4, "colors: the offscreen color segment picks pink");
        app::gSet.trailColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 370.f, 437.f, 4.f, 4.f }), list);
        check(app::gSet.trailColor.load() == 1, "colors: the trail color segment picks white");
        app::gSet.compassColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 420.f, 461.f, 4.f, 4.f }), list);
        check(app::gSet.compassColor.load() == 2, "colors: the compass color segment picks cyan");
        app::gSet.rgbSpeed = 100;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 485.f, 4.f, 4.f }), list);
        check(app::gSet.rgbSpeed.load() > 100 && app::gSet.rgbSpeed.load() <= 400,
            "colors: the rgb speed slider turns the rainbow faster");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(25), "colors: simple mode hides the colors page");
        menu::State fallback;
        fallback.page = 25;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "colors: simple mode falls back to visuals from colors");
        app::gSet.uiMode = 1;

        app::gSet.boxColor = 0;
        app::gSet.snaplineColor = 0;
        app::gSet.textColor = 0;
        app::gSet.headColor = 0;
        app::gSet.radarDotColor = 0;
        app::gSet.offscreenColor = 0;
        app::gSet.trailColor = 0;
        app::gSet.compassColor = 0;
        app::gSet.rgbSpeed = 100;
    }

    // 1.63.0: the filters page holds the target filters, the dynamic fov and
    // the aim marks.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(26), "filters: advanced mode lists the filters page");
        menu::State state;
        state.page = 26;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawTarget = false, sawDyn = false, sawMarks = false;
        bool sawFocus = false, sawMin = false, sawHealth = false, sawFilterHealth = false;
        bool sawDynFov = false, sawDynRange = false, sawDynMax = false;
        bool sawDeadzone = false, sawBone = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "filters") sawTitle = true;
            if (t.text == "target") sawTarget = true;
            if (t.text == "dynamic fov") sawDyn = true;
            if (t.text == "aim marks") sawMarks = true;
            if (t.text == "focus downed") sawFocus = true;
            if (t.text == "min distance") sawMin = true;
            if (t.text == "health filter") sawHealth = true;
            if (t.text == "filter health") sawFilterHealth = true;
            if (t.text == "dynamic range") sawDynRange = true;
            if (t.text == "dynamic max") sawDynMax = true;
            if (t.text == "deadzone ring") sawDeadzone = true;
            if (t.text == "bone cycle") sawBone = true;
        }
        // "dynamic fov" is both the card title and the toggle row label.
        for (const draw::Text& t : list.texts)
            if (t.text == "dynamic fov" && t.y > 300.f) sawDynFov = true;
        check(sawTitle && sawTarget && sawDyn && sawMarks,
            "filters: the page paints its title and three cards");
        check(sawFocus && sawMin && sawHealth && sawFilterHealth && sawDynFov
                && sawDynRange && sawDynMax && sawDeadzone && sawBone,
            "filters: the cards list all nine rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "filters: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "filters: the last card ends above the status toast");

        // Cards start at 122, 278 and 410; rows are 24 px: target rows at
        // 161, 185, 209 and 233; dynamic fov rows at 317, 341 and 365; aim
        // marks rows at 449 and 473.
        app::gSet.focusDowned = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.focusDowned.load(), "filters: the focus downed row flips the switch");
        app::gSet.focusDowned = false;
        app::gSet.minDistance = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 197.f, 4.f, 4.f }), list);
        check(app::gSet.minDistance.load() > 0 && app::gSet.minDistance.load() <= 200,
            "filters: the min distance slider raises the limit");
        app::gSet.healthFilter = 0;
        menu::build(host, state, clickAt(draw::Rect{ 420.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.healthFilter.load() == 1, "filters: the health filter segment picks low");
        menu::build(host, state, clickAt(draw::Rect{ 470.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.healthFilter.load() == 2, "filters: the health filter segment picks high");
        app::gSet.filterHealth = 50;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 245.f, 4.f, 4.f }), list);
        check(app::gSet.filterHealth.load() != 50, "filters: the filter health slider moves");
        app::gSet.dynamicFov = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 329.f, 4.f, 4.f }), list);
        check(app::gSet.dynamicFov.load(), "filters: the dynamic fov row flips the switch");
        app::gSet.dynamicFov = false;
        app::gSet.dynamicRange = 40;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 353.f, 4.f, 4.f }), list);
        check(app::gSet.dynamicRange.load() != 40, "filters: the dynamic range slider moves");
        app::gSet.dynamicMax = 150;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 377.f, 4.f, 4.f }), list);
        check(app::gSet.dynamicMax.load() != 150, "filters: the dynamic max slider moves");
        app::gSet.deadzoneRing = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 461.f, 4.f, 4.f }), list);
        check(app::gSet.deadzoneRing.load(), "filters: the deadzone ring row flips the switch");
        app::gSet.deadzoneRing = false;
        app::gSet.boneCycle = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 485.f, 4.f, 4.f }), list);
        check(app::gSet.boneCycle.load() > 0 && app::gSet.boneCycle.load() <= 2000,
            "filters: the bone cycle slider raises the cycle");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(26), "filters: simple mode hides the filters page");
        menu::State fallback;
        fallback.page = 26;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "filters: simple mode falls back to visuals from filters");
        app::gSet.uiMode = 1;

        app::gSet.focusDowned = false;
        app::gSet.minDistance = 0;
        app::gSet.healthFilter = 0;
        app::gSet.filterHealth = 50;
        app::gSet.dynamicFov = false;
        app::gSet.dynamicRange = 40;
        app::gSet.dynamicMax = 150;
        app::gSet.deadzoneRing = false;
        app::gSet.boneCycle = 0;
    }

    // 1.64.0: the human page holds the aim ease, the bone blend, the
    // precision key and fov, close lock and the second aim key.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(27), "human: advanced mode lists the human page");
        menu::State state;
        state.page = 27;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawEase = false, sawPrecision = false, sawKeys = false;
        bool sawEaseCurve = false, sawBlend = false, sawPrecKey = false;
        bool sawPrecFov = false, sawClose = false, sawAim2 = false, sawTrig2 = false;
        bool sawPreview = false, sawPreviewHint = false, sawKeysHint = false;
        bool sawStart = false, sawTarget = false, sawSummary = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "human") sawTitle = true;
            if (t.text == "ease") sawEase = true;
            if (t.text == "precision") sawPrecision = true;
            if (t.text == "keys") sawKeys = true;
            if (t.text == "ease curve") sawEaseCurve = true;
            if (t.text == "bone blend") sawBlend = true;
            if (t.text == "precision key") sawPrecKey = true;
            if (t.text == "precision fov") sawPrecFov = true;
            if (t.text == "close lock") sawClose = true;
            if (t.text == "aim key 2") sawAim2 = true;
            if (t.text == "trigger key 2") sawTrig2 = true;
            if (t.text == "aim path preview") sawPreview = true;
            if (t.text == "current aim settings") sawPreviewHint = true;
            if (t.text == "a second aim and trigger key") sawKeysHint = true;
            if (t.text == "start") sawStart = true;
            if (t.text == "target") sawTarget = true;
            if (t.text.find("curve ") != std::string::npos
                || t.text.find("spring on") != std::string::npos)
                sawSummary = true;
        }
        check(sawTitle && sawEase && sawPrecision && sawKeys && sawPreview,
            "human: the page paints its title, three cards and the preview");
        check(sawEaseCurve && sawBlend && sawPrecKey && sawPrecFov && sawClose && sawAim2
                && sawTrig2 && sawKeysHint,
            "human: the cards list all seven rows");
        check(sawPreviewHint, "human: the preview names the current aim settings");
        check(sawStart && sawTarget, "human: the preview marks the start and the target");
        check(sawSummary, "human: the preview names the curve or spring settings");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 4, "human: three cards and the preview panel are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "human: the last card ends above the status toast");

        // Cards start at 122, 230 and 362; rows are 24 px: ease rows at 161
        // and 185; precision rows at 269, 293 and 317; keys row at 401.
        app::gSet.aimEase = 0;
        menu::build(host, state, clickAt(draw::Rect{ 390.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.aimEase.load() == 1, "human: the ease curve segment picks in");
        menu::build(host, state, clickAt(draw::Rect{ 450.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.aimEase.load() == 2, "human: the ease curve segment picks out");
        menu::build(host, state, clickAt(draw::Rect{ 510.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.aimEase.load() == 3, "human: the ease curve segment picks in-out");
        app::gSet.boneBlend = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 197.f, 4.f, 4.f }), list);
        check(app::gSet.boneBlend.load() > 0 && app::gSet.boneBlend.load() <= 300,
            "human: the bone blend slider raises the blend");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 470.f, 281.f, 4.f, 4.f }), list);
        check(host.startedCapture == 12, "human: the precision key chip starts the capture slot");
        app::gSet.precisionFov = 120;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 305.f, 4.f, 4.f }), list);
        check(app::gSet.precisionFov.load() != 120, "human: the precision fov slider moves");
        app::gSet.closeLock = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 329.f, 4.f, 4.f }), list);
        check(app::gSet.closeLock.load() > 0 && app::gSet.closeLock.load() <= 50,
            "human: the close lock slider raises the close lock");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 470.f, 413.f, 4.f, 4.f }), list);
        check(host.startedCapture == 13, "human: the aim key 2 chip starts the capture slot");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 470.f, 437.f, 4.f, 4.f }), list);
        check(host.startedCapture == 14, "human: the trigger key 2 chip starts the capture slot");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(27), "human: simple mode hides the human page");
        menu::State fallback;
        fallback.page = 27;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "human: simple mode falls back to visuals from human");
        app::gSet.uiMode = 1;

        app::gSet.aimEase = 0;
        app::gSet.boneBlend = 0;
        app::gSet.precisionKey = 0;
        app::gSet.precisionFov = 120;
        app::gSet.closeLock = 0;
        app::gSet.aimKey2 = 0;
        app::gSet.triggerKey2 = 0;
    }

    // 1.65.0: the lock page holds aim once, lock one, mouse blend, loss
    // grace, max speed, aim time, hide unfocused and the active list.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(28), "lock: advanced mode lists the lock page");
        menu::State state;
        state.page = 28;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHold = false, sawLimit = false, sawOverlay = false;
        bool sawOnce = false, sawOne = false, sawBlend = false, sawGrace = false;
        bool sawSpeed = false, sawTime = false, sawHide = false, sawList = false;
        bool sawCorner = false, sawSide = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "lock") sawTitle = true;
            if (t.text == "hold") sawHold = true;
            if (t.text == "limit") sawLimit = true;
            if (t.text == "overlay") sawOverlay = true;
            if (t.text == "aim once") sawOnce = true;
            if (t.text == "lock one") sawOne = true;
            if (t.text == "mouse blend") sawBlend = true;
            if (t.text == "loss grace") sawGrace = true;
            if (t.text == "max speed") sawSpeed = true;
            if (t.text == "aim time") sawTime = true;
            if (t.text == "hide unfocused") sawHide = true;
            if (t.text == "active list") sawList = true;
            if (t.text == "list corner") sawCorner = true;
            if (t.text == "list side") sawSide = true;
        }
        check(sawTitle && sawHold && sawLimit && sawOverlay,
            "lock: the page paints its title and three cards");
        check(sawOnce && sawOne && sawBlend && sawGrace && sawSpeed && sawTime && sawHide
                && sawList && sawCorner && sawSide,
            "lock: the cards list all ten rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "lock: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "lock: the last card ends above the status toast");

        // Cards start at 122, 278 and 386; rows are 24 px: hold rows at 161,
        // 185, 209 and 233; limit rows at 317 and 341; overlay rows at 425,
        // 449, 473 and 497.
        app::gSet.aimOnce = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.aimOnce.load(), "lock: the aim once row flips the switch");
        app::gSet.lockOne = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 197.f, 4.f, 4.f }), list);
        check(app::gSet.lockOne.load(), "lock: the lock one row flips the switch");
        app::gSet.mouseBlend = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.mouseBlend.load(), "lock: the mouse blend row flips the switch");
        app::gSet.lossGrace = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 245.f, 4.f, 4.f }), list);
        check(app::gSet.lossGrace.load() > 0 && app::gSet.lossGrace.load() <= 1000,
            "lock: the loss grace slider raises the grace");
        app::gSet.aimSpeed = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 329.f, 4.f, 4.f }), list);
        check(app::gSet.aimSpeed.load() > 0 && app::gSet.aimSpeed.load() <= 2000,
            "lock: the max speed slider raises the cap");
        app::gSet.aimTime = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 353.f, 4.f, 4.f }), list);
        check(app::gSet.aimTime.load() > 0 && app::gSet.aimTime.load() <= 2000,
            "lock: the aim time slider raises the limit");
        app::gSet.hideUnfocused = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 437.f, 4.f, 4.f }), list);
        check(app::gSet.hideUnfocused.load(), "lock: the hide unfocused row flips the switch");
        app::gSet.activeList = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 461.f, 4.f, 4.f }), list);
        check(app::gSet.activeList.load(), "lock: the active list row flips the switch");
        app::gSet.activeCorner = 0;
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 485.f, 4.f, 4.f }), list);
        check(app::gSet.activeCorner.load() == 2, "lock: the list corner segment picks bottom");
        menu::build(host, state, clickAt(draw::Rect{ 480.f, 509.f, 4.f, 4.f }), list);
        check(app::gSet.activeCorner.load() == 3, "lock: the list side segment picks right");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(28), "lock: simple mode hides the lock page");
        menu::State fallback;
        fallback.page = 28;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "lock: simple mode falls back to visuals from lock");
        app::gSet.uiMode = 1;

        app::gSet.aimOnce = false;
        app::gSet.lockOne = false;
        app::gSet.mouseBlend = false;
        app::gSet.lossGrace = 0;
        app::gSet.aimSpeed = 0;
        app::gSet.aimTime = 0;
        app::gSet.hideUnfocused = false;
        app::gSet.activeList = false;
        app::gSet.activeCorner = 0;
    }

    // 1.67.0: the feedback page holds the hit marker, damage numbers and
    // session stats.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(29), "feedback: advanced mode lists the feedback page");
        menu::State state;
        state.page = 29;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false;
        bool sawHitCard = false, sawDamageCard = false, sawSessionCard = false;
        bool sawStyle = false, sawHitSize = false, sawHitTime = false;
        bool sawDamageSize = false, sawDamageTime = false;
        bool sawDamageColor = false, sawSession = false, sawCorner = false;
        bool sawDown = false, sawReset = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "feedback") sawTitle = true;
            if (t.text == "hit marker, damage numbers and session stats") sawHint = true;
            if (t.text == "hit marker") sawHitCard = true;
            if (t.text == "damage numbers") sawDamageCard = true;
            if (t.text == "session") sawSessionCard = true;
            if (t.text == "hit style") sawStyle = true;
            if (t.text == "hit size") sawHitSize = true;
            if (t.text == "hit time") sawHitTime = true;
            if (t.text == "damage size") sawDamageSize = true;
            if (t.text == "damage time") sawDamageTime = true;
            if (t.text == "damage color") sawDamageColor = true;
            if (t.text == "session stats") sawSession = true;
            if (t.text == "session corner") sawCorner = true;
            if (t.text == "down alert") sawDown = true;
            if (t.text == "reset stats") sawReset = true;
        }
        check(sawTitle && sawHint, "feedback: the page paints its title and hint");
        check(sawHitCard && sawDamageCard && sawSessionCard,
            "feedback: the page paints three cards");
        check(sawStyle && sawHitSize && sawHitTime && sawDamageSize && sawDamageTime
                && sawDamageColor && sawSession && sawCorner && sawDown && sawReset,
            "feedback: the cards list all rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "feedback: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "feedback: the last card ends above the status toast");

        // Cards start at 122, 278 and 434; rows are 24 px: hit rows at 161,
        // 185, 209 and 233; damage rows at 317, 341, 365 and 389; session
        // rows at 473, 497, 521 and 545.
        app::gSet.hitMarker = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.hitMarker.load(), "feedback: the hit marker row flips the switch");
        app::gSet.hitMarkerStyle = 0;
        menu::build(host, state, clickAt(draw::Rect{ 421.f, 197.f, 4.f, 4.f }), list);
        check(app::gSet.hitMarkerStyle.load() == 1, "feedback: the hit style segment picks cross");
        menu::build(host, state, clickAt(draw::Rect{ 500.f, 197.f, 4.f, 4.f }), list);
        check(app::gSet.hitMarkerStyle.load() == 2, "feedback: the hit style segment picks ring");
        app::gSet.hitMarkerSize = 10;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 221.f, 4.f, 4.f }), list);
        check(app::gSet.hitMarkerSize.load() > 10 && app::gSet.hitMarkerSize.load() <= 24,
            "feedback: the hit size slider raises the size");
        app::gSet.hitMarkerTime = 220;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 245.f, 4.f, 4.f }), list);
        check(app::gSet.hitMarkerTime.load() > 220 && app::gSet.hitMarkerTime.load() <= 1000,
            "feedback: the hit time slider raises the time");
        app::gSet.damageNumbers = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 329.f, 4.f, 4.f }), list);
        check(app::gSet.damageNumbers.load(), "feedback: the damage numbers row flips the switch");
        app::gSet.damageSize = 14;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 353.f, 4.f, 4.f }), list);
        check(app::gSet.damageSize.load() > 14 && app::gSet.damageSize.load() <= 24,
            "feedback: the damage size slider raises the size");
        app::gSet.damageTime = 700;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 377.f, 4.f, 4.f }), list);
        check(app::gSet.damageTime.load() > 700 && app::gSet.damageTime.load() <= 2000,
            "feedback: the damage time slider raises the time");
        app::gSet.damageColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 515.f, 401.f, 4.f, 4.f }), list);
        check(app::gSet.damageColor.load() == 4, "feedback: the damage color segment picks gold");
        app::gSet.sessionStats = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 485.f, 4.f, 4.f }), list);
        check(app::gSet.sessionStats.load(), "feedback: the session stats row flips the switch");
        app::gSet.sessionCorner = 0;
        menu::build(host, state, clickAt(draw::Rect{ 388.f, 509.f, 4.f, 4.f }), list);
        check(app::gSet.sessionCorner.load() == 2, "feedback: the session corner picks bottom");
        menu::build(host, state, clickAt(draw::Rect{ 510.f, 509.f, 4.f, 4.f }), list);
        check(app::gSet.sessionCorner.load() == 3, "feedback: the session corner picks right");
        app::gSet.downAlert = false;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 533.f, 4.f, 4.f }), list);
        check(app::gSet.downAlert.load(), "feedback: the down alert row flips the switch");
        const int beforeReset = host.sessionResets;
        menu::build(host, state, clickAt(draw::Rect{ 300.f, 557.f, 4.f, 4.f }), list);
        check(host.sessionResets == beforeReset + 1, "feedback: the reset stats button resets");
        check(state.status == "session stats reset", "feedback: the reset status is shown");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(29), "feedback: simple mode hides the feedback page");
        menu::State fallback;
        fallback.page = 29;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "feedback: simple mode falls back to visuals from feedback");
        app::gSet.uiMode = 1;

        app::gSet.hitMarker = false;
        app::gSet.hitMarkerStyle = 0;
        app::gSet.hitMarkerSize = 10;
        app::gSet.hitMarkerTime = 220;
        app::gSet.damageNumbers = false;
        app::gSet.damageSize = 14;
        app::gSet.damageTime = 700;
        app::gSet.damageColor = 0;
        app::gSet.sessionStats = false;
        app::gSet.sessionCorner = 0;
        app::gSet.downAlert = false;
    }

    // 1.68.0: the alerts page holds the low hp alert, hit look and session
    // panel look.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(30), "alerts: advanced mode lists the alerts page");
        menu::State state;
        state.page = 30;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false;
        bool sawLowCard = false, sawHitCard = false, sawSessionCard = false;
        bool sawSelfHp = false, sawAlertFrame = false, sawAlertPill = false;
        bool sawAlertColor = false, sawHitColor = false, sawFade = false;
        bool sawRise = false, sawOutline = false, sawResetKey = false;
        bool sawClock = false, sawOpacity = false, sawScale = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "alerts") sawTitle = true;
            if (t.text == "low hp alert, hit color and reset key") sawHint = true;
            if (t.text == "low hp") sawLowCard = true;
            if (t.text == "hit look") sawHitCard = true;
            if (t.text == "session") sawSessionCard = true;
            if (t.text == "self hp alert") sawSelfHp = true;
            if (t.text == "alert frame") sawAlertFrame = true;
            if (t.text == "alert pill") sawAlertPill = true;
            if (t.text == "alert color") sawAlertColor = true;
            if (t.text == "hit color") sawHitColor = true;
            if (t.text == "fade start") sawFade = true;
            if (t.text == "damage rise") sawRise = true;
            if (t.text == "feedback outline") sawOutline = true;
            if (t.text == "reset key") sawResetKey = true;
            if (t.text == "session clock") sawClock = true;
            if (t.text == "session opacity") sawOpacity = true;
            if (t.text == "session scale") sawScale = true;
        }
        check(sawTitle && sawHint, "alerts: the page paints its title and hint");
        check(sawLowCard && sawHitCard && sawSessionCard,
            "alerts: the page paints three cards");
        check(sawSelfHp && sawAlertFrame && sawAlertPill && sawAlertColor && sawHitColor
                && sawFade && sawRise && sawOutline && sawResetKey && sawClock
                && sawOpacity && sawScale,
            "alerts: the cards list all rows");
        float bottom = 0.f;
        int cards = 0;
        for (const draw::Rect& r : list.rects) {
            if (r.x != 178.f || r.w != 374.f || r.y < 122.f) continue;
            ++cards;
            if (r.y + r.h > bottom) bottom = r.y + r.h;
        }
        check(cards == 3, "alerts: three cards are drawn");
        check(bottom > 0.f && bottom <= 596.f,
            "alerts: the last card ends above the status toast");

        // Cards start at 122, 278 and 434; rows are 24 px: low rows at 161,
        // 185, 209 and 233; hit rows at 317, 341, 365 and 389; session rows
        // at 473, 497, 521 and 545.
        app::gSet.selfHpAlert = 0;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 173.f, 4.f, 4.f }), list);
        check(app::gSet.selfHpAlert.load() > 0 && app::gSet.selfHpAlert.load() <= 100,
            "alerts: the self hp alert slider raises the threshold");
        app::gSet.alertFrame = true;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 197.f, 4.f, 4.f }), list);
        check(!app::gSet.alertFrame.load(), "alerts: the alert frame row flips the switch");
        app::gSet.alertPill = true;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 221.f, 4.f, 4.f }), list);
        check(!app::gSet.alertPill.load(), "alerts: the alert pill row flips the switch");
        app::gSet.alertColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 380.f, 245.f, 4.f, 4.f }), list);
        check(app::gSet.alertColor.load() == 1, "alerts: the alert color segment picks amber");
        menu::build(host, state, clickAt(draw::Rect{ 510.f, 245.f, 4.f, 4.f }), list);
        check(app::gSet.alertColor.load() == 3, "alerts: the alert color segment picks cyan");
        app::gSet.hitColor = 0;
        menu::build(host, state, clickAt(draw::Rect{ 515.f, 329.f, 4.f, 4.f }), list);
        check(app::gSet.hitColor.load() == 4, "alerts: the hit color segment picks gold");
        app::gSet.feedbackFade = 50;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 353.f, 4.f, 4.f }), list);
        check(app::gSet.feedbackFade.load() > 50 && app::gSet.feedbackFade.load() <= 100,
            "alerts: the fade start slider raises the fade start");
        app::gSet.damageRise = 18;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 377.f, 4.f, 4.f }), list);
        check(app::gSet.damageRise.load() > 18 && app::gSet.damageRise.load() <= 40,
            "alerts: the damage rise slider raises the rise");
        app::gSet.feedbackOutline = true;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 401.f, 4.f, 4.f }), list);
        check(!app::gSet.feedbackOutline.load(),
            "alerts: the feedback outline row flips the switch");
        host.startedCapture = -1;
        menu::build(host, state, clickAt(draw::Rect{ 470.f, 485.f, 4.f, 4.f }), list);
        check(host.startedCapture == 15, "alerts: the reset key chip starts capture slot 15");
        check(state.status == "press a key for reset stats",
            "alerts: the reset key chip names the next step");
        app::gSet.sessionClock = true;
        menu::build(host, state, clickAt(draw::Rect{ 520.f, 509.f, 4.f, 4.f }), list);
        check(!app::gSet.sessionClock.load(),
            "alerts: the session clock row flips the switch");
        app::gSet.sessionOpacity = 100;
        menu::build(host, state, clickAt(draw::Rect{ 340.f, 533.f, 4.f, 4.f }), list);
        check(app::gSet.sessionOpacity.load() >= 20 && app::gSet.sessionOpacity.load() < 100,
            "alerts: the session opacity slider lowers the opacity");
        app::gSet.sessionScale = 100;
        menu::build(host, state, clickAt(draw::Rect{ 426.f, 557.f, 4.f, 4.f }), list);
        check(app::gSet.sessionScale.load() > 100 && app::gSet.sessionScale.load() <= 140,
            "alerts: the session scale slider raises the scale");

        struct WaitingHost : TestHost {
            int captureSlot() const override { return 15; }
        };
        WaitingHost waitingHost;
        list.clear();
        menu::build(waitingHost, state, draw::Input{}, list);
        bool sawWaiting = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "press a key") sawWaiting = true;
        check(sawWaiting, "alerts: the reset key chip shows the waiting label");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(30), "alerts: simple mode hides the alerts page");
        menu::State fallback;
        fallback.page = 30;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "alerts: simple mode falls back to visuals from alerts");
        app::gSet.uiMode = 1;

        app::gSet.selfHpAlert = 0;
        app::gSet.alertFrame = true;
        app::gSet.alertPill = true;
        app::gSet.alertColor = 0;
        app::gSet.hitColor = 0;
        app::gSet.feedbackFade = 50;
        app::gSet.damageRise = 18;
        app::gSet.feedbackOutline = true;
        app::gSet.resetKey = 0;
        app::gSet.sessionClock = true;
        app::gSet.sessionOpacity = 100;
        app::gSet.sessionScale = 100;
    }

    // 1.52.0: the menu scale zooms the panel and a small window still wins.
    {
        const menu::Fit normal = menu::fitFor(1920.f, 1080.f, 10.f, 100.f);
        const menu::Fit big = menu::fitFor(1920.f, 1080.f, 10.f, 140.f);
        const menu::Fit small = menu::fitFor(1920.f, 1080.f, 10.f, 80.f);
        check(normal.scale == 1.f, "menu scale: 100 % keeps the old fit");
        check(big.scale == 1.4f, "menu scale: 140 % zooms the menu");
        check(small.scale == 0.8f, "menu scale: 80 % shrinks the menu");
        check(big.x + menu::kWidth * big.scale <= 1920.f
                && big.y + menu::kHeight * big.scale <= 1080.f,
            "menu scale: the zoomed menu stays on screen");
        const menu::Fit clamped = menu::fitFor(390.f, 844.f, 10.f, 140.f);
        const menu::Fit plain = menu::fitFor(390.f, 844.f, 10.f, 100.f);
        check(clamped.scale == plain.scale,
            "menu scale: a small window still wins over the zoom");
        const menu::Fit bad = menu::fitFor(1920.f, 1080.f, 10.f, 0.f);
        check(bad.scale == 1.f, "menu scale: a zero value keeps 100 %");
    }

    // 1.43.0: the search page finds any row by name and jumps to its page.
    {
        app::gSet.uiMode = 1;
        check(menu::pageVisible(31), "search: advanced mode lists the search page");
        const std::vector<menu::SearchHit> all = menu::searchRows("");
        check(all.size() >= 120, "search: an empty query lists every row");
        const std::vector<menu::SearchHit> line = menu::searchRows("aim line");
        check(!line.empty() && line[0].name == "aim line" && line[0].page == 12,
            "search: aim line is on the extras page");
        const std::vector<menu::SearchHit> rounding = menu::searchRows("box rounding");
        check(!rounding.empty() && rounding[0].name == "box rounding" && rounding[0].page == 13,
            "search: box rounding is on the overlay page");
        const std::vector<menu::SearchHit> fov = menu::searchRows("FOV");
        bool sawFovAim = false, sawFovCircle = false, sawFovThick = false, sawFovFill = false;
        for (const menu::SearchHit& hit : fov) {
            if (hit.name == "fov" && hit.page == 1) sawFovAim = true;
            if (hit.name == "fov circle" && hit.page == 2) sawFovCircle = true;
            if (hit.name == "fov thickness" && hit.page == 13) sawFovThick = true;
            if (hit.name == "fov fill" && hit.page == 13) sawFovFill = true;
        }
        check(sawFovAim && sawFovCircle && sawFovThick && sawFovFill,
            "search: a query finds rows on every page and ignores case");
        const std::vector<menu::SearchHit> radar = menu::searchRows("radar");
        bool sawDotSize = false;
        for (const menu::SearchHit& hit : radar)
            if (hit.name == "dot size" && hit.page == 2) sawDotSize = true;
        check(sawDotSize, "search: a page name finds the rows on that page");
        check(menu::searchRows("zzzz").empty(), "search: an unknown query finds nothing");

        // 1.46.0: a settings key finds its row. Underscores and dashes count
        // as spaces and the alias table maps the keys whose row name differs.
        const std::vector<menu::SearchHit> keyFlick = menu::searchRows("aim_flick");
        check(!keyFlick.empty() && keyFlick[0].name == "aim flick" && keyFlick[0].page == 14,
            "search: aim_flick finds the aim flick row");
        const std::vector<menu::SearchHit> keyOutline = menu::searchRows("box_outline");
        check(!keyOutline.empty() && keyOutline[0].name == "box outline"
                && keyOutline[0].page == 13,
            "search: box_outline finds the box outline row");
        const std::vector<menu::SearchHit> keyCooldown = menu::searchRows("trigger_cooldown_ms");
        check(!keyCooldown.empty() && keyCooldown[0].name == "shot cooldown"
                && keyCooldown[0].page == 12,
            "search: trigger_cooldown_ms finds the shot cooldown row");
        const std::vector<menu::SearchHit> keyStick = menu::searchRows("aim_stick_pct");
        check(!keyStick.empty() && keyStick[0].name == "aim stick" && keyStick[0].page == 9,
            "search: aim_stick_pct finds the aim stick row");
        const std::vector<menu::SearchHit> keyBg = menu::searchRows("radar_bg");
        check(!keyBg.empty() && keyBg[0].name == "radar background" && keyBg[0].page == 2,
            "search: radar_bg finds the radar background row");
        const std::vector<menu::SearchHit> keySwitch = menu::searchRows("aim_switch_ms");
        check(!keySwitch.empty() && keySwitch[0].name == "switch pause" && keySwitch[0].page == 14,
            "search: aim_switch_ms finds the switch pause row");
        const std::vector<menu::SearchHit> keyGround = menu::searchRows("trigger_ground");
        check(!keyGround.empty() && keyGround[0].name == "trigger grounded"
                && keyGround[0].page == 14,
            "search: trigger_ground finds the trigger grounded row");
        const std::vector<menu::SearchHit> keyFovOpacity = menu::searchRows("fov_opacity");
        check(!keyFovOpacity.empty() && keyFovOpacity[0].name == "fov opacity"
                && keyFovOpacity[0].page == 14,
            "search: fov_opacity finds the fov opacity row");
        // 1.47.0: the new keys find their rows too.
        const std::vector<menu::SearchHit> keyLock = menu::searchRows("aim_lock_pct");
        check(!keyLock.empty() && keyLock[0].name == "lock strictness"
                && keyLock[0].page == 14,
            "search: aim_lock_pct finds the lock strictness row");
        const std::vector<menu::SearchHit> keyTremor = menu::searchRows("aim_tremor");
        check(!keyTremor.empty() && keyTremor[0].name == "aim tremor" && keyTremor[0].page == 14,
            "search: aim_tremor finds the aim tremor row");
        const std::vector<menu::SearchHit> keyClosest = menu::searchRows("aim_closest");
        check(!keyClosest.empty() && keyClosest[0].name == "closest bone"
                && keyClosest[0].page == 14,
            "search: aim_closest finds the closest bone row");
        const std::vector<menu::SearchHit> keyRecoil = menu::searchRows("recoil_pull");
        check(!keyRecoil.empty() && keyRecoil[0].name == "recoil pull" && keyRecoil[0].page == 14,
            "search: recoil_pull finds the recoil pull row");
        const std::vector<menu::SearchHit> keyTrail = menu::searchRows("radar_trail");
        check(!keyTrail.empty() && keyTrail[0].name == "radar trail" && keyTrail[0].page == 2,
            "search: radar_trail finds the radar trail row");
        const std::vector<menu::SearchHit> keyLowHp = menu::searchRows("low_hp");
        check(!keyLowHp.empty() && keyLowHp[0].name == "low hp mark" && keyLowHp[0].page == 13,
            "search: low_hp finds the low hp mark row");
        // 1.48.0: the new keys find their rows too.
        const std::vector<menu::SearchHit> keyDelayVar = menu::searchRows("aim_delay_var");
        check(!keyDelayVar.empty() && keyDelayVar[0].name == "aim delay var"
                && keyDelayVar[0].page == 9,
            "search: aim_delay_var finds the aim delay var row");
        const std::vector<menu::SearchHit> keyHold = menu::searchRows("aim_hold_ms");
        check(!keyHold.empty() && keyHold[0].name == "aim hold" && keyHold[0].page == 14,
            "search: aim_hold_ms finds the aim hold row");
        const std::vector<menu::SearchHit> keyHoldVar = menu::searchRows("trigger_hold_var");
        check(!keyHoldVar.empty() && keyHoldVar[0].name == "hold variance"
                && keyHoldVar[0].page == 12,
            "search: trigger_hold_var finds the hold variance row");
        const std::vector<menu::SearchHit> keyHudCorner = menu::searchRows("hud_corner");
        check(!keyHudCorner.empty() && keyHudCorner[0].name == "hud corner"
                && keyHudCorner[0].page == 15,
            "search: hud_corner finds the hud corner row");
        const std::vector<menu::SearchHit> keyNear = menu::searchRows("near_alert");
        check(!keyNear.empty() && keyNear[0].name == "near alert" && keyNear[0].page == 15,
            "search: near_alert finds the near alert row");
        const std::vector<menu::SearchHit> keyHudScale = menu::searchRows("hud_scale");
        check(!keyHudScale.empty() && keyHudScale[0].name == "hud scale" && keyHudScale[0].page == 15,
            "search: hud_scale finds the hud scale row");
        const std::vector<menu::SearchHit> keyHeadRing = menu::searchRows("head_ring");
        check(!keyHeadRing.empty() && keyHeadRing[0].name == "head ring" && keyHeadRing[0].page == 0,
            "search: head_ring finds the head ring row");
        // 1.49.0: the new keys find their rows too.
        const std::vector<menu::SearchHit> keyBlock = menu::searchRows("block_key");
        check(!keyBlock.empty() && keyBlock[0].name == "block key" && keyBlock[0].page == 4,
            "search: block_key finds the block key row");
        const std::vector<menu::SearchHit> keyBurst = menu::searchRows("trigger_burst");
        check(!keyBurst.empty() && keyBurst[0].name == "burst shots" && keyBurst[0].page == 16,
            "search: trigger_burst finds the burst shots row");
        const std::vector<menu::SearchHit> keyBurstPause = menu::searchRows("trigger_burst_pause");
        check(!keyBurstPause.empty() && keyBurstPause[0].name == "burst pause"
                && keyBurstPause[0].page == 16,
            "search: trigger_burst_pause finds the burst pause row");
        const std::vector<menu::SearchHit> keyMagnet = menu::searchRows("trigger_magnet");
        check(!keyMagnet.empty() && keyMagnet[0].name == "magnet" && keyMagnet[0].page == 16,
            "search: trigger_magnet finds the magnet row");
        const std::vector<menu::SearchHit> keyCircle = menu::searchRows("trigger_circle");
        check(!keyCircle.empty() && keyCircle[0].name == "trigger circle"
                && keyCircle[0].page == 16,
            "search: trigger_circle finds the trigger circle row");
        const std::vector<menu::SearchHit> keyOffsetX = menu::searchRows("aim_offset_x");
        check(!keyOffsetX.empty() && keyOffsetX[0].name == "aim offset x"
                && keyOffsetX[0].page == 16,
            "search: aim_offset_x finds the aim offset x row");
        const std::vector<menu::SearchHit> keyPredDot = menu::searchRows("prediction_dot");
        check(!keyPredDot.empty() && keyPredDot[0].name == "prediction dot"
                && keyPredDot[0].page == 16,
            "search: prediction_dot finds the prediction dot row");
        const std::vector<menu::SearchHit> keyRandomBone = menu::searchRows("aim_random_bone");
        check(!keyRandomBone.empty() && keyRandomBone[0].name == "random bone"
                && keyRandomBone[0].page == 16,
            "search: aim_random_bone finds the random bone row");
        const std::vector<menu::SearchHit> keyTeamEsp = menu::searchRows("team_esp");
        check(!keyTeamEsp.empty() && keyTeamEsp[0].name == "team esp" && keyTeamEsp[0].page == 16,
            "search: team_esp finds the team esp row");
        // 1.50.0: the new keys find their rows too.
        const std::vector<menu::SearchHit> keyAim360 = menu::searchRows("aim_360");
        check(!keyAim360.empty() && keyAim360[0].name == "aim 360" && keyAim360[0].page == 16,
            "search: aim_360 finds the aim 360 row");
        const std::vector<menu::SearchHit> keyTeamColor = menu::searchRows("team_color");
        check(!keyTeamColor.empty() && keyTeamColor[0].name == "team color"
                && keyTeamColor[0].page == 16,
            "search: team_color finds the team color row");
        const std::vector<menu::SearchHit> keyHudEnemies = menu::searchRows("hud_enemies");
        check(!keyHudEnemies.empty() && keyHudEnemies[0].name == "hud enemies"
                && keyHudEnemies[0].page == 15,
            "search: hud_enemies finds the hud enemies row");
        const std::vector<menu::SearchHit> keyEsp = menu::searchRows("esp_key");
        check(!keyEsp.empty() && keyEsp[0].name == "esp key" && keyEsp[0].page == 17,
            "search: esp_key finds the esp key row");
        const std::vector<menu::SearchHit> keyAimbot = menu::searchRows("aimbot_key");
        check(!keyAimbot.empty() && keyAimbot[0].name == "aimbot key" && keyAimbot[0].page == 17,
            "search: aimbot_key finds the aimbot key row");
        const std::vector<menu::SearchHit> keyTriggerbot = menu::searchRows("triggerbot_key");
        check(!keyTriggerbot.empty() && keyTriggerbot[0].name == "triggerbot key"
                && keyTriggerbot[0].page == 17,
            "search: triggerbot_key finds the triggerbot key row");
        const std::vector<menu::SearchHit> keyRadar = menu::searchRows("radar_key");
        check(!keyRadar.empty() && keyRadar[0].name == "radar key" && keyRadar[0].page == 17,
            "search: radar_key finds the radar key row");
        const std::vector<menu::SearchHit> keyCrosshair = menu::searchRows("crosshair_key");
        check(!keyCrosshair.empty() && keyCrosshair[0].name == "crosshair key"
                && keyCrosshair[0].page == 17,
            "search: crosshair_key finds the crosshair key row");
        // 1.51.0: the hold switch and the share buttons are in the index too.
        const std::vector<menu::SearchHit> keyHoldMode = menu::searchRows("feature_keys_hold");
        check(!keyHoldMode.empty() && keyHoldMode[0].name == "hold feature keys"
                && keyHoldMode[0].page == 17,
            "search: feature_keys_hold finds the hold feature keys row");
        const std::vector<menu::SearchHit> copyCfg = menu::searchRows("copy config");
        check(!copyCfg.empty() && copyCfg[0].name == "copy config" && copyCfg[0].page == 4,
            "search: copy config finds the config page");
        const std::vector<menu::SearchHit> quickSave = menu::searchRows("quick save");
        check(!quickSave.empty() && quickSave[0].name == "quick save" && quickSave[0].page == 10,
            "search: quick save finds the profiles page");
        const std::vector<menu::SearchHit> copyReport = menu::searchRows("copy report");
        check(!copyReport.empty() && copyReport[0].name == "copy report" && copyReport[0].page == 5,
            "search: copy report finds the info page");
        const std::vector<menu::SearchHit> reloadCfg = menu::searchRows("reload config");
        check(!reloadCfg.empty() && reloadCfg[0].name == "reload config" && reloadCfg[0].page == 4,
            "search: reload config finds the config page");
        const std::vector<menu::SearchHit> sharedKeys = menu::searchRows("shared keys");
        check(!sharedKeys.empty() && sharedKeys[0].name == "shared keys" && sharedKeys[0].page == 17,
            "search: shared keys finds the hotkeys page");
        const std::vector<menu::SearchHit> watermark = menu::searchRows("watermark");
        bool sawWatermark = false, sawWmFps = false, sawWmClock = false, sawWmSpot = false;
        for (const menu::SearchHit& hit : watermark) {
            if (hit.name == "watermark" && hit.page == 18) sawWatermark = true;
            if (hit.name == "watermark fps" && hit.page == 18) sawWmFps = true;
            if (hit.name == "watermark clock" && hit.page == 18) sawWmClock = true;
            if (hit.name == "watermark spot" && hit.page == 18) sawWmSpot = true;
        }
        check(sawWatermark && sawWmFps && sawWmClock && sawWmSpot,
            "search: watermark rows land on the layout page");
        const std::vector<menu::SearchHit> radarCross = menu::searchRows("radar_cross");
        check(!radarCross.empty() && radarCross[0].name == "radar crosshair"
                && radarCross[0].page == 18,
            "search: radar_cross finds the radar crosshair row");
        const std::vector<menu::SearchHit> layoutScale = menu::searchRows("menu_scale");
        check(!layoutScale.empty() && layoutScale[0].name == "menu scale"
                && layoutScale[0].page == 18,
            "search: menu_scale finds the menu scale row");
        const std::vector<menu::SearchHit> arrowRows = menu::searchRows("arrow radius");
        check(!arrowRows.empty() && arrowRows[0].name == "arrow radius" && arrowRows[0].page == 18,
            "search: arrow radius lands on the layout page");
        const std::vector<menu::SearchHit> fpsRows = menu::searchRows("overlay fps");
        check(!fpsRows.empty() && fpsRows[0].name == "overlay fps" && fpsRows[0].page == 18,
            "search: overlay fps lands on the layout page");
        // 1.53.0: key list, profile key and radar heading are in the index.
        const std::vector<menu::SearchHit> keyListRows = menu::searchRows("key list");
        check(!keyListRows.empty() && keyListRows[0].name == "key list"
                && keyListRows[0].page == 7,
            "search: key list finds the binds page");
        const std::vector<menu::SearchHit> profileKeyRows = menu::searchRows("profile key");
        check(!profileKeyRows.empty() && profileKeyRows[0].name == "profile key"
                && profileKeyRows[0].page == 10,
            "search: profile key finds the profiles page");
        const std::vector<menu::SearchHit> headingRows = menu::searchRows("radar heading");
        check(!headingRows.empty() && headingRows[0].name == "radar heading"
                && headingRows[0].page == 18,
            "search: radar heading finds the layout page");
        const std::vector<menu::SearchHit> healthStyleRows = menu::searchRows("health_style");
        check(!healthStyleRows.empty() && healthStyleRows[0].name == "health text"
                && healthStyleRows[0].page == 0,
            "search: health_style finds the health text row");
        const std::vector<menu::SearchHit> distanceSideRows = menu::searchRows("distance_side");
        check(!distanceSideRows.empty() && distanceSideRows[0].name == "distance"
                && distanceSideRows[0].page == 0,
            "search: distance_side finds the distance row");
        // 1.54.0: the screen page rows and their settings keys.
        const std::vector<menu::SearchHit> streamRows = menu::searchRows("stream proof");
        check(!streamRows.empty() && streamRows[0].name == "stream proof"
                && streamRows[0].page == 19,
            "search: stream proof lands on the screen page");
        const std::vector<menu::SearchHit> holdRows = menu::searchRows("menu_hold");
        check(!holdRows.empty() && holdRows[0].name == "hold menu key"
                && holdRows[0].page == 19,
            "search: menu_hold finds the hold menu key row");
        const std::vector<menu::SearchHit> aimHideRows = menu::searchRows("crosshair_aim_hide");
        check(!aimHideRows.empty() && aimHideRows[0].name == "hide crosshair"
                && aimHideRows[0].page == 19,
            "search: crosshair_aim_hide finds the hide crosshair row");
        const std::vector<menu::SearchHit> radarHealthRows = menu::searchRows("radar_health");
        check(!radarHealthRows.empty() && radarHealthRows[0].name == "radar health"
                && radarHealthRows[0].page == 19,
            "search: radar_health finds the radar health row");
        // 1.55.0: the radar icon, compass and profile buttons.
        const std::vector<menu::SearchHit> radarIconRows = menu::searchRows("radar_icon");
        check(!radarIconRows.empty() && radarIconRows[0].name == "radar icon"
                && radarIconRows[0].page == 19,
            "search: radar_icon finds the radar icon row");
        const std::vector<menu::SearchHit> compassRows = menu::searchRows("compass");
        check(!compassRows.empty() && compassRows[0].name == "compass"
                && compassRows[0].page == 15,
            "search: compass finds the hud compass row");
        const std::vector<menu::SearchHit> renameRows = menu::searchRows("rename");
        check(!renameRows.empty() && renameRows[0].name == "rename"
                && renameRows[0].page == 10,
            "search: rename finds the profiles rename button");
        const std::vector<menu::SearchHit> duplicateRows = menu::searchRows("duplicate");
        check(!duplicateRows.empty() && duplicateRows[0].name == "duplicate"
                && duplicateRows[0].page == 10,
            "search: duplicate finds the profiles duplicate button");
        // 1.56.0: radar rings, radar sweep and target hud.
        const std::vector<menu::SearchHit> radarRingsRows = menu::searchRows("radar_rings");
        check(!radarRingsRows.empty() && radarRingsRows[0].name == "radar rings"
                && radarRingsRows[0].page == 19,
            "search: radar_rings finds the radar rings row");
        const std::vector<menu::SearchHit> radarSweepRows = menu::searchRows("radar_sweep");
        check(!radarSweepRows.empty() && radarSweepRows[0].name == "radar sweep"
                && radarSweepRows[0].page == 19,
            "search: radar_sweep finds the radar sweep row");
        const std::vector<menu::SearchHit> targetHudRows = menu::searchRows("target_hud");
        check(!targetHudRows.empty() && targetHudRows[0].name == "target hud"
                && targetHudRows[0].page == 16,
            "search: target_hud finds the target hud row");
        // 1.57.0: the look page rows and their settings keys.
        const std::vector<menu::SearchHit> radarAutoRows = menu::searchRows("radar_auto");
        check(!radarAutoRows.empty() && radarAutoRows[0].name == "radar auto"
                && radarAutoRows[0].page == 20,
            "search: radar_auto finds the radar auto row");
        const std::vector<menu::SearchHit> rangeLabelRows = menu::searchRows("radar_range_label");
        check(!rangeLabelRows.empty() && rangeLabelRows[0].name == "radar range label"
                && rangeLabelRows[0].page == 20,
            "search: radar_range_label finds the radar range label row");
        const std::vector<menu::SearchHit> northMarkRows = menu::searchRows("radar_north_mark");
        check(!northMarkRows.empty() && northMarkRows[0].name == "radar north mark"
                && northMarkRows[0].page == 20,
            "search: radar_north_mark finds the radar north mark row");
        const std::vector<menu::SearchHit> dotScaleRows = menu::searchRows("radar_dot_scale");
        check(!dotScaleRows.empty() && dotScaleRows[0].name == "radar dot scale"
                && dotScaleRows[0].page == 20,
            "search: radar_dot_scale finds the radar dot scale row");
        const std::vector<menu::SearchHit> targetColorRows = menu::searchRows("target_color");
        check(!targetColorRows.empty() && targetColorRows[0].name == "target color"
                && targetColorRows[0].page == 20,
            "search: target_color finds the target color row");
        const std::vector<menu::SearchHit> hudBarRows = menu::searchRows("target_hud_bar");
        check(!hudBarRows.empty() && hudBarRows[0].name == "target hud bar"
                && hudBarRows[0].page == 20,
            "search: target_hud_bar finds the target hud bar row");
        const std::vector<menu::SearchHit> hudLockedRows = menu::searchRows("target_hud_locked");
        check(!hudLockedRows.empty() && hudLockedRows[0].name == "target hud locked"
                && hudLockedRows[0].page == 20,
            "search: target_hud_locked finds the target hud locked row");
        const std::vector<menu::SearchHit> logRows = menu::searchRows("event_log");
        check(!logRows.empty() && logRows[0].name == "event log" && logRows[0].page == 20,
            "search: event_log finds the event log row");
        const std::vector<menu::SearchHit> logCornerRows = menu::searchRows("event_log_corner");
        check(!logCornerRows.empty() && logCornerRows[0].name == "log corner"
                && logCornerRows[0].page == 20,
            "search: event_log_corner finds the log corner row");
        const std::vector<menu::SearchHit> logTimeRows = menu::searchRows("event_log_seconds");
        check(!logTimeRows.empty() && logTimeRows[0].name == "log time"
                && logTimeRows[0].page == 20,
            "search: event_log_seconds finds the log time row");
        const std::vector<menu::SearchHit> logOpacityRows = menu::searchRows("event_log_opacity");
        check(!logOpacityRows.empty() && logOpacityRows[0].name == "log opacity"
                && logOpacityRows[0].page == 20,
            "search: event_log_opacity finds the log opacity row");
        // 1.58.0: the view page rows and their settings keys.
        const std::vector<menu::SearchHit> lastSeenRows = menu::searchRows("radar_last_seen");
        check(!lastSeenRows.empty() && lastSeenRows[0].name == "radar last seen"
                && lastSeenRows[0].page == 21,
            "search: radar_last_seen finds the radar last seen row");
        const std::vector<menu::SearchHit> deathMarkRows = menu::searchRows("death_mark");
        check(!deathMarkRows.empty() && deathMarkRows[0].name == "death mark"
                && deathMarkRows[0].page == 21,
            "search: death_mark finds the death mark row");
        const std::vector<menu::SearchHit> markTimeRows = menu::searchRows("mark_seconds");
        check(!markTimeRows.empty() && markTimeRows[0].name == "mark time"
                && markTimeRows[0].page == 21,
            "search: mark_seconds finds the mark time row");
        const std::vector<menu::SearchHit> speedRows = menu::searchRows("target_hud_speed");
        check(!speedRows.empty() && speedRows[0].name == "target speed"
                && speedRows[0].page == 21,
            "search: target_hud_speed finds the target speed row");
        const std::vector<menu::SearchHit> hudFovRows = menu::searchRows("hud_fov");
        check(!hudFovRows.empty() && hudFovRows[0].name == "hud fov"
                && hudFovRows[0].page == 21,
            "search: hud_fov finds the hud fov row");
        const std::vector<menu::SearchHit> offsetXRows = menu::searchRows("hud_offset_x");
        check(!offsetXRows.empty() && offsetXRows[0].name == "hud offset x"
                && offsetXRows[0].page == 21,
            "search: hud_offset_x finds the hud offset x row");
        const std::vector<menu::SearchHit> offsetYRows = menu::searchRows("hud_offset_y");
        check(!offsetYRows.empty() && offsetYRows[0].name == "hud offset y"
                && offsetYRows[0].page == 21,
            "search: hud_offset_y finds the hud offset y row");
        const std::vector<menu::SearchHit> scaleRows = menu::searchRows("watermark_scale");
        check(!scaleRows.empty() && scaleRows[0].name == "watermark scale"
                && scaleRows[0].page == 21,
            "search: watermark_scale finds the watermark scale row");
        const std::vector<menu::SearchHit> dimRows = menu::searchRows("menu_dim");
        check(!dimRows.empty() && dimRows[0].name == "menu dim" && dimRows[0].page == 21,
            "search: menu_dim finds the menu dim row");
        const std::vector<menu::SearchHit> aimFovRows = menu::searchRows("aim_fov_scale");
        check(!aimFovRows.empty() && aimFovRows[0].name == "aim fov scale"
                && aimFovRows[0].page == 21,
            "search: aim_fov_scale finds the aim fov scale row");
        const std::vector<menu::SearchHit> triggerDistRows = menu::searchRows("trigger_distance");
        check(!triggerDistRows.empty() && triggerDistRows[0].name == "trigger distance"
                && triggerDistRows[0].page == 21,
            "search: trigger_distance finds the trigger distance row");
        // 1.59.0: the fov page rows, menu opacity and their settings keys.
        const std::vector<menu::SearchHit> menuOpacityRows = menu::searchRows("menu_opacity");
        check(!menuOpacityRows.empty() && menuOpacityRows[0].name == "menu opacity"
                && menuOpacityRows[0].page == 21,
            "search: menu_opacity finds the menu opacity row");
        const std::vector<menu::SearchHit> fovOffsetXRows = menu::searchRows("fov_offset_x");
        check(!fovOffsetXRows.empty() && fovOffsetXRows[0].name == "fov offset x"
                && fovOffsetXRows[0].page == 22,
            "search: fov_offset_x finds the fov offset x row");
        const std::vector<menu::SearchHit> fovOffsetYRows = menu::searchRows("fov_offset_y");
        check(!fovOffsetYRows.empty() && fovOffsetYRows[0].name == "fov offset y"
                && fovOffsetYRows[0].page == 22,
            "search: fov_offset_y finds the fov offset y row");
        const std::vector<menu::SearchHit> fovHeightRows = menu::searchRows("fov_height");
        check(!fovHeightRows.empty() && fovHeightRows[0].name == "fov height"
                && fovHeightRows[0].page == 22,
            "search: fov_height finds the fov height row");
        const std::vector<menu::SearchHit> aimEdgeRows = menu::searchRows("aim_edge");
        check(!aimEdgeRows.empty() && aimEdgeRows[0].name == "aim edge"
                && aimEdgeRows[0].page == 22,
            "search: aim_edge finds the aim edge row");
        const std::vector<menu::SearchHit> lineColorRows = menu::searchRows("aim_line_color");
        check(!lineColorRows.empty() && lineColorRows[0].name == "line color"
                && lineColorRows[0].page == 22,
            "search: aim_line_color finds the line color row");
        const std::vector<menu::SearchHit> lineOpacityRows = menu::searchRows("aim_line_opacity");
        check(!lineOpacityRows.empty() && lineOpacityRows[0].name == "line opacity"
                && lineOpacityRows[0].page == 22,
            "search: aim_line_opacity finds the line opacity row");
        const std::vector<menu::SearchHit> lineDotRows = menu::searchRows("aim_line_dot");
        check(!lineDotRows.empty() && lineDotRows[0].name == "line dot"
                && lineDotRows[0].page == 22,
            "search: aim_line_dot finds the line dot row");
        const std::vector<menu::SearchHit> markerSizeRows = menu::searchRows("marker_size");
        check(!markerSizeRows.empty() && markerSizeRows[0].name == "marker size"
                && markerSizeRows[0].page == 22,
            "search: marker_size finds the marker size row");
        const std::vector<menu::SearchHit> markerThickRows = menu::searchRows("marker_thickness");
        check(!markerThickRows.empty() && markerThickRows[0].name == "marker thickness"
                && markerThickRows[0].page == 22,
            "search: marker_thickness finds the marker thickness row");
        const std::vector<menu::SearchHit> arrowScaleRows = menu::searchRows("arrow_scale");
        check(!arrowScaleRows.empty() && arrowScaleRows[0].name == "arrow scale"
                && arrowScaleRows[0].page == 22,
            "search: arrow_scale finds the arrow scale row");
        const std::vector<menu::SearchHit> arrowFilledRows = menu::searchRows("arrow_filled");
        check(!arrowFilledRows.empty() && arrowFilledRows[0].name == "arrow filled"
                && arrowFilledRows[0].page == 22,
            "search: arrow_filled finds the arrow filled row");
        const std::vector<menu::SearchHit> radarSelfRows = menu::searchRows("radar_self");
        check(!radarSelfRows.empty() && radarSelfRows[0].name == "radar self"
                && radarSelfRows[0].page == 22,
            "search: radar_self finds the radar self row");
        // 1.60.0: the trail page rows and their settings keys.
        const std::vector<menu::SearchHit> espTrailRows = menu::searchRows("esp_trail");
        check(!espTrailRows.empty() && espTrailRows[0].name == "esp trail"
                && espTrailRows[0].page == 23,
            "search: esp_trail finds the esp trail row");
        const std::vector<menu::SearchHit> trailDotsRows = menu::searchRows("trail_dots");
        check(!trailDotsRows.empty() && trailDotsRows[0].name == "trail dots"
                && trailDotsRows[0].page == 23,
            "search: trail_dots finds the trail dots row");
        const std::vector<menu::SearchHit> trailTimeRows = menu::searchRows("trail_time");
        check(!trailTimeRows.empty() && trailTimeRows[0].name == "trail time"
                && trailTimeRows[0].page == 23,
            "search: trail_time finds the trail time row");
        const std::vector<menu::SearchHit> trailWidthRows = menu::searchRows("trail_width");
        check(!trailWidthRows.empty() && trailWidthRows[0].name == "trail width"
                && trailWidthRows[0].page == 23,
            "search: trail_width finds the trail width row");
        const std::vector<menu::SearchHit> moveArrowRows = menu::searchRows("move_arrow");
        check(!moveArrowRows.empty() && moveArrowRows[0].name == "move arrow"
                && moveArrowRows[0].page == 23,
            "search: move_arrow finds the move arrow row");
        const std::vector<menu::SearchHit> arrowLenRows = menu::searchRows("move_arrow_len");
        check(!arrowLenRows.empty() && arrowLenRows[0].name == "arrow length"
                && arrowLenRows[0].page == 23,
            "search: move_arrow_len finds the arrow length row");
        const std::vector<menu::SearchHit> arrowColorRows = menu::searchRows("move_arrow_color");
        check(!arrowColorRows.empty() && arrowColorRows[0].name == "arrow color"
                && arrowColorRows[0].page == 23,
            "search: move_arrow_color finds the arrow color row");
        const std::vector<menu::SearchHit> arrowMoveRows = menu::searchRows("move_arrow_move");
        check(!arrowMoveRows.empty() && arrowMoveRows[0].name == "arrow only moving"
                && arrowMoveRows[0].page == 23,
            "search: move_arrow_move finds the arrow only moving row");
        const std::vector<menu::SearchHit> radarColorRows = menu::searchRows("radar_color");
        check(!radarColorRows.empty() && radarColorRows[0].name == "radar color"
                && radarColorRows[0].page == 23,
            "search: radar_color finds the radar color row");
        const std::vector<menu::SearchHit> radarFrameRows = menu::searchRows("radar_frame");
        check(!radarFrameRows.empty() && radarFrameRows[0].name == "radar frame"
                && radarFrameRows[0].page == 23,
            "search: radar_frame finds the radar frame row");
        // 1.61.0: the feel page rows and their settings keys.
        const std::vector<menu::SearchHit> aimStrengthRows = menu::searchRows("aim_strength");
        check(!aimStrengthRows.empty() && aimStrengthRows[0].name == "aim strength"
                && aimStrengthRows[0].page == 24,
            "search: aim_strength finds the aim strength row");
        const std::vector<menu::SearchHit> aimVerticalRows = menu::searchRows("aim_vertical");
        check(!aimVerticalRows.empty() && aimVerticalRows[0].name == "vertical scale"
                && aimVerticalRows[0].page == 24,
            "search: aim_vertical finds the vertical scale row");
        const std::vector<menu::SearchHit> edgeCurveRows = menu::searchRows("aim_edge_curve");
        check(!edgeCurveRows.empty() && edgeCurveRows[0].name == "edge curve"
                && edgeCurveRows[0].page == 24,
            "search: aim_edge_curve finds the edge curve row");
        const std::vector<menu::SearchHit> aimSpringRows = menu::searchRows("aim_spring");
        check(!aimSpringRows.empty() && aimSpringRows[0].name == "spring"
                && aimSpringRows[0].page == 24,
            "search: aim_spring finds the spring row");
        const std::vector<menu::SearchHit> aimSettleRows = menu::searchRows("aim_settle");
        check(!aimSettleRows.empty() && aimSettleRows[0].name == "settle time"
                && aimSettleRows[0].page == 24,
            "search: aim_settle finds the settle time row");
        const std::vector<menu::SearchHit> aimDampingRows = menu::searchRows("aim_damping");
        check(!aimDampingRows.empty() && aimDampingRows[0].name == "damping"
                && aimDampingRows[0].page == 24,
            "search: aim_damping finds the damping row");
        const std::vector<menu::SearchHit> triggerTargetRows = menu::searchRows("trigger_target");
        check(!triggerTargetRows.empty() && triggerTargetRows[0].name == "trigger target"
                && triggerTargetRows[0].page == 24,
            "search: trigger_target finds the trigger target row");
        const std::vector<menu::SearchHit> triggerSlackRows = menu::searchRows("trigger_slack");
        check(!triggerSlackRows.empty() && triggerSlackRows[0].name == "box slack"
                && triggerSlackRows[0].page == 24,
            "search: trigger_slack finds the box slack row");
        const std::vector<menu::SearchHit> triggerReactVarRows = menu::searchRows("trigger_react_var");
        check(!triggerReactVarRows.empty() && triggerReactVarRows[0].name == "react var"
                && triggerReactVarRows[0].page == 24,
            "search: trigger_react_var finds the react var row");
        const std::vector<menu::SearchHit> triggerMarkRows = menu::searchRows("trigger_mark");
        check(!triggerMarkRows.empty() && triggerMarkRows[0].name == "trigger mark"
                && triggerMarkRows[0].page == 24,
            "search: trigger_mark finds the trigger mark row");
        // 1.62.0: the colors page rows and their settings keys.
        const std::vector<menu::SearchHit> boxColorRows = menu::searchRows("box_color");
        check(!boxColorRows.empty() && boxColorRows[0].name == "box color"
                && boxColorRows[0].page == 25,
            "search: box_color finds the box color row");
        const std::vector<menu::SearchHit> snapColorRows = menu::searchRows("snapline_color");
        check(!snapColorRows.empty() && snapColorRows[0].name == "snapline color"
                && snapColorRows[0].page == 25,
            "search: snapline_color finds the snapline color row");
        const std::vector<menu::SearchHit> textColorRows = menu::searchRows("text_color");
        check(!textColorRows.empty() && textColorRows[0].name == "text color"
                && textColorRows[0].page == 25,
            "search: text_color finds the text color row");
        const std::vector<menu::SearchHit> headColorRows = menu::searchRows("head_color");
        check(!headColorRows.empty() && headColorRows[0].name == "head color"
                && headColorRows[0].page == 25,
            "search: head_color finds the head color row");
        const std::vector<menu::SearchHit> radarDotRows = menu::searchRows("radar_dot_color");
        check(!radarDotRows.empty() && radarDotRows[0].name == "radar dot color"
                && radarDotRows[0].page == 25,
            "search: radar_dot_color finds the radar dot color row");
        const std::vector<menu::SearchHit> offColorRows = menu::searchRows("offscreen_color");
        check(!offColorRows.empty() && offColorRows[0].name == "offscreen color"
                && offColorRows[0].page == 25,
            "search: offscreen_color finds the offscreen color row");
        const std::vector<menu::SearchHit> trailColorRows = menu::searchRows("trail_color");
        check(!trailColorRows.empty() && trailColorRows[0].name == "trail color"
                && trailColorRows[0].page == 25,
            "search: trail_color finds the trail color row");
        const std::vector<menu::SearchHit> compassColorRows = menu::searchRows("compass_color");
        check(!compassColorRows.empty() && compassColorRows[0].name == "compass color"
                && compassColorRows[0].page == 25,
            "search: compass_color finds the compass color row");
        const std::vector<menu::SearchHit> rgbSpeedRows = menu::searchRows("rgb_speed");
        check(!rgbSpeedRows.empty() && rgbSpeedRows[0].name == "rgb speed"
                && rgbSpeedRows[0].page == 25,
            "search: rgb_speed finds the rgb speed row");
        // 1.63.0: the filters page rows and their settings keys.
        const std::vector<menu::SearchHit> focusRows = menu::searchRows("focus_downed");
        check(!focusRows.empty() && focusRows[0].name == "focus downed"
                && focusRows[0].page == 26,
            "search: focus_downed finds the focus downed row");
        const std::vector<menu::SearchHit> minDistRows = menu::searchRows("min_distance");
        check(!minDistRows.empty() && minDistRows[0].name == "min distance"
                && minDistRows[0].page == 26,
            "search: min_distance finds the min distance row");
        const std::vector<menu::SearchHit> healthFilterRows = menu::searchRows("health_filter");
        check(!healthFilterRows.empty() && healthFilterRows[0].name == "health filter"
                && healthFilterRows[0].page == 26,
            "search: health_filter finds the health filter row");
        const std::vector<menu::SearchHit> filterHealthRows = menu::searchRows("filter_health");
        check(!filterHealthRows.empty() && filterHealthRows[0].name == "filter health"
                && filterHealthRows[0].page == 26,
            "search: filter_health finds the filter health row");
        const std::vector<menu::SearchHit> dynFovRows = menu::searchRows("dynamic_fov");
        check(!dynFovRows.empty() && dynFovRows[0].name == "dynamic fov"
                && dynFovRows[0].page == 26,
            "search: dynamic_fov finds the dynamic fov row");
        const std::vector<menu::SearchHit> dynRangeRows = menu::searchRows("dynamic_range");
        check(!dynRangeRows.empty() && dynRangeRows[0].name == "dynamic range"
                && dynRangeRows[0].page == 26,
            "search: dynamic_range finds the dynamic range row");
        const std::vector<menu::SearchHit> dynMaxRows = menu::searchRows("dynamic_max");
        check(!dynMaxRows.empty() && dynMaxRows[0].name == "dynamic max"
                && dynMaxRows[0].page == 26,
            "search: dynamic_max finds the dynamic max row");
        const std::vector<menu::SearchHit> deadzoneRows = menu::searchRows("deadzone_ring");
        check(!deadzoneRows.empty() && deadzoneRows[0].name == "deadzone ring"
                && deadzoneRows[0].page == 26,
            "search: deadzone_ring finds the deadzone ring row");
        const std::vector<menu::SearchHit> boneCycleRows = menu::searchRows("bone_cycle");
        check(!boneCycleRows.empty() && boneCycleRows[0].name == "bone cycle"
                && boneCycleRows[0].page == 26,
            "search: bone_cycle finds the bone cycle row");
        // 1.64.0: the human page rows and their settings keys.
        const std::vector<menu::SearchHit> easeRows = menu::searchRows("aim_ease");
        check(!easeRows.empty() && easeRows[0].name == "ease curve" && easeRows[0].page == 27,
            "search: aim_ease finds the ease curve row");
        const std::vector<menu::SearchHit> blendRows = menu::searchRows("bone_blend");
        check(!blendRows.empty() && blendRows[0].name == "bone blend" && blendRows[0].page == 27,
            "search: bone_blend finds the bone blend row");
        const std::vector<menu::SearchHit> precKeyRows = menu::searchRows("precision_key");
        check(!precKeyRows.empty() && precKeyRows[0].name == "precision key"
                && precKeyRows[0].page == 27,
            "search: precision_key finds the precision key row");
        const std::vector<menu::SearchHit> precFovRows = menu::searchRows("precision_fov");
        check(!precFovRows.empty() && precFovRows[0].name == "precision fov"
                && precFovRows[0].page == 27,
            "search: precision_fov finds the precision fov row");
        const std::vector<menu::SearchHit> closeRows = menu::searchRows("close_lock");
        check(!closeRows.empty() && closeRows[0].name == "close lock" && closeRows[0].page == 27,
            "search: close_lock finds the close lock row");
        const std::vector<menu::SearchHit> aim2Rows = menu::searchRows("aim_key2");
        check(!aim2Rows.empty() && aim2Rows[0].name == "aim key 2" && aim2Rows[0].page == 27,
            "search: aim_key2 finds the aim key 2 row");
        // 1.66.0: trigger key 2 and recoil return.
        const std::vector<menu::SearchHit> trig2Rows = menu::searchRows("trigger_key2");
        check(!trig2Rows.empty() && trig2Rows[0].name == "trigger key 2"
                && trig2Rows[0].page == 27,
            "search: trigger_key2 finds the trigger key 2 row");
        const std::vector<menu::SearchHit> recoilBackRows = menu::searchRows("recoil_return");
        check(!recoilBackRows.empty() && recoilBackRows[0].name == "recoil return"
                && recoilBackRows[0].page == 14,
            "search: recoil_return finds the recoil return row");
        // 1.65.0: the lock page rows and their settings keys.
        const std::vector<menu::SearchHit> lockOnceRows = menu::searchRows("aim_once");
        check(!lockOnceRows.empty() && lockOnceRows[0].name == "aim once"
                && lockOnceRows[0].page == 28,
            "search: aim_once finds the aim once row");
        const std::vector<menu::SearchHit> lockOneRows = menu::searchRows("lock_one");
        check(!lockOneRows.empty() && lockOneRows[0].name == "lock one"
                && lockOneRows[0].page == 28,
            "search: lock_one finds the lock one row");
        const std::vector<menu::SearchHit> lockBlendRows = menu::searchRows("mouse_blend");
        check(!lockBlendRows.empty() && lockBlendRows[0].name == "mouse blend"
                && lockBlendRows[0].page == 28,
            "search: mouse_blend finds the mouse blend row");
        const std::vector<menu::SearchHit> lockGraceRows = menu::searchRows("loss_grace");
        check(!lockGraceRows.empty() && lockGraceRows[0].name == "loss grace"
                && lockGraceRows[0].page == 28,
            "search: loss_grace finds the loss grace row");
        const std::vector<menu::SearchHit> lockSpeedRows = menu::searchRows("aim_speed");
        check(!lockSpeedRows.empty() && lockSpeedRows[0].name == "max speed"
                && lockSpeedRows[0].page == 28,
            "search: aim_speed finds the max speed row");
        const std::vector<menu::SearchHit> lockTimeRows = menu::searchRows("aim_time");
        check(!lockTimeRows.empty() && lockTimeRows[0].name == "aim time"
                && lockTimeRows[0].page == 28,
            "search: aim_time finds the aim time row");
        const std::vector<menu::SearchHit> lockHideRows = menu::searchRows("hide_unfocused");
        check(!lockHideRows.empty() && lockHideRows[0].name == "hide unfocused"
                && lockHideRows[0].page == 28,
            "search: hide_unfocused finds the hide unfocused row");
        const std::vector<menu::SearchHit> lockListRows = menu::searchRows("active_list");
        check(!lockListRows.empty() && lockListRows[0].name == "active list"
                && lockListRows[0].page == 28,
            "search: active_list finds the active list row");
        const std::vector<menu::SearchHit> lockCornerRows = menu::searchRows("active_corner");
        check(!lockCornerRows.empty() && lockCornerRows[0].name == "list corner"
                && lockCornerRows[0].page == 28,
            "search: active_corner finds the list corner row");
        // Every alias names a row that exists, and a key hit never repeats.
        bool aliasRowsOk = true;
        for (const char* key : { "aimbot_method", "aim_fov", "aim_smooth", "aim_smooth_y",
                 "aim_mode", "aim_priority", "trigger_radius", "trigger_delay_ms",
                 "trigger_jitter_ms", "radar_cone", "radar_size", "radar_range", "radar_north",
                 "radar_dot_size", "radar_corner", "radar_bg", "dark", "crosshair_style",
                 "crosshair_color", "crosshair_length", "crosshair_gap", "crosshair_thickness",
                 "crosshair_dot", "crosshair_outline", "crosshair_breathe", "crosshair_edge",
                 "crosshair_shadow", "crosshair_opacity", "aim_sticky_ms", "aim_delay_ms",
                 "aim_offset_y", "aim_smooth_var", "aim_max_step", "aim_deadzone",
                 "aim_prediction", "aim_stick_pct", "snapline_origin", "fade_distance",
                 "box_fill_alpha", "esp_color", "aim_line_from", "aim_line_width",
                 "aim_smooth_mode", "trigger_entry", "trigger_react_ms", "trigger_hold_ms",
                 "trigger_cooldown_ms", "trigger_chance", "box_offset_y", "health_thickness",
                 "aim_switch_ms", "trigger_ground", "aim_lock_pct", "aim_tremor", "aim_closest",
                 "recoil_pull", "radar_trail", "low_hp",
                 "aim_delay_var", "aim_hold_ms", "trigger_hold_var", "hud_corner", "hud_target",
                 "hud_speed", "hud_keys", "near_alert", "hud_scale", "head_ring",
                 "block_key", "trigger_burst", "trigger_burst_pause", "trigger_magnet",
                 "trigger_circle", "aim_offset_x", "prediction_dot", "aim_random_bone",
                 "team_esp", "aim_360", "team_color", "hud_enemies", "esp_key", "aimbot_key",
                 "triggerbot_key", "radar_key", "crosshair_key", "feature_keys_hold",
                 "watermark_fps", "watermark_clock", "watermark_spot", "radar_offset_x",
                 "radar_offset_y", "radar_cross", "arrow_radius", "menu_scale",
                 "overlay_fps", "health_style", "distance_side", "radar_heading",
                 "key_list", "profile_key", "stream_proof", "menu_hold",
                 "crosshair_aim_hide", "radar_health", "radar_icon", "compass",
                 "radar_rings", "radar_sweep", "target_hud",
                 "radar_auto", "radar_range_label", "radar_north_mark", "radar_dot_scale",
                 "target_color", "target_hud_bar", "target_hud_locked", "event_log",
                 "event_log_corner", "event_log_seconds", "event_log_opacity",
                 "radar_last_seen", "death_mark", "mark_seconds", "target_hud_speed",
                 "hud_fov", "hud_offset_x", "hud_offset_y", "watermark_scale", "menu_dim",
                 "aim_fov_scale", "trigger_distance", "menu_opacity", "fov_offset_x",
                 "fov_offset_y", "fov_height", "aim_edge", "aim_line_color", "aim_line_opacity",
                 "aim_line_dot", "marker_size", "marker_thickness", "arrow_scale",
                 "arrow_filled", "radar_self", "esp_trail", "trail_dots", "trail_time",
                 "trail_width", "move_arrow", "move_arrow_len", "move_arrow_color",
                 "move_arrow_move", "radar_color", "radar_frame",
                 "aim_strength", "aim_vertical", "aim_edge_curve", "aim_spring",
                 "aim_settle", "aim_damping", "trigger_target", "trigger_slack",
                 "trigger_react_var", "trigger_mark", "box_color", "snapline_color",
                 "text_color", "head_color", "radar_dot_color", "offscreen_color",
                 "trail_color", "compass_color", "rgb_speed",
                 "focus_downed", "min_distance", "health_filter", "filter_health",
                 "dynamic_fov", "dynamic_range", "dynamic_max", "deadzone_ring",
                 "bone_cycle", "aim_ease", "bone_blend", "precision_key", "precision_fov",
                 "close_lock", "aim_key2", "trigger_key2", "recoil_return",
                 "aim_once", "lock_one", "mouse_blend",
                 "loss_grace", "aim_speed", "aim_time", "hide_unfocused", "active_list",
                 "active_corner",
                 "hit_marker", "hit_marker_style", "hit_marker_size", "hit_marker_time",
                 "damage_numbers", "damage_size", "damage_time", "damage_color",
                 "session_stats", "session_corner", "down_alert",
                 "self_hp_alert", "alert_frame", "alert_pill", "alert_color",
                 "hit_color", "feedback_fade", "damage_rise", "feedback_outline",
                 "reset_key", "session_clock", "session_opacity", "session_scale" }) {
            const std::vector<menu::SearchHit> hits = menu::searchRows(key);
            if (hits.empty()) {
                std::printf("FAIL search alias '%s' finds no row\n", key);
                ++failures;
                aliasRowsOk = false;
            }
            for (size_t i = 0; i < hits.size(); ++i)
                for (size_t j = i + 1; j < hits.size(); ++j)
                    if (hits[i].name == hits[j].name) {
                        std::printf("FAIL search alias '%s' repeats row '%s'\n", key,
                            hits[i].name.c_str());
                        ++failures;
                        aliasRowsOk = false;
                    }
        }
        check(aliasRowsOk, "search: every settings key alias finds its row once");

        // 1.67.0: the feedback rows and their settings key aliases.
        const std::vector<menu::SearchHit> hitMarkerRows = menu::searchRows("hit_marker");
        check(!hitMarkerRows.empty() && hitMarkerRows[0].name == "hit marker"
                && hitMarkerRows[0].page == 29,
            "search: hit_marker finds the hit marker row");
        const std::vector<menu::SearchHit> hitStyleRows = menu::searchRows("hit_marker_style");
        check(hitStyleRows.size() == 1 && hitStyleRows[0].name == "hit style"
                && hitStyleRows[0].page == 29,
            "search: hit_marker_style finds the hit style row");
        const std::vector<menu::SearchHit> hitSizeRows = menu::searchRows("hit_marker_size");
        check(hitSizeRows.size() == 1 && hitSizeRows[0].name == "hit size"
                && hitSizeRows[0].page == 29,
            "search: hit_marker_size finds the hit size row");
        const std::vector<menu::SearchHit> hitTimeRows = menu::searchRows("hit_marker_time");
        check(hitTimeRows.size() == 1 && hitTimeRows[0].name == "hit time"
                && hitTimeRows[0].page == 29,
            "search: hit_marker_time finds the hit time row");
        const std::vector<menu::SearchHit> damageRows = menu::searchRows("damage_numbers");
        check(damageRows.size() == 1 && damageRows[0].name == "damage numbers"
                && damageRows[0].page == 29,
            "search: damage_numbers finds the damage numbers row");
        const std::vector<menu::SearchHit> damageSizeRows = menu::searchRows("damage_size");
        check(damageSizeRows.size() == 1 && damageSizeRows[0].name == "damage size"
                && damageSizeRows[0].page == 29,
            "search: damage_size finds the damage size row");
        const std::vector<menu::SearchHit> damageTimeRows = menu::searchRows("damage_time");
        check(damageTimeRows.size() == 1 && damageTimeRows[0].name == "damage time"
                && damageTimeRows[0].page == 29,
            "search: damage_time finds the damage time row");
        const std::vector<menu::SearchHit> damageColorRows = menu::searchRows("damage_color");
        check(damageColorRows.size() == 1 && damageColorRows[0].name == "damage color"
                && damageColorRows[0].page == 29,
            "search: damage_color finds the damage color row");
        const std::vector<menu::SearchHit> sessionRows = menu::searchRows("session_stats");
        check(sessionRows.size() == 1 && sessionRows[0].name == "session stats"
                && sessionRows[0].page == 29,
            "search: session_stats finds the session stats row");
        const std::vector<menu::SearchHit> cornerRows = menu::searchRows("session_corner");
        check(cornerRows.size() == 1 && cornerRows[0].name == "session corner"
                && cornerRows[0].page == 29,
            "search: session_corner finds the session corner row");
        const std::vector<menu::SearchHit> downRows = menu::searchRows("down_alert");
        check(downRows.size() == 1 && downRows[0].name == "down alert"
                && downRows[0].page == 29,
            "search: down_alert finds the down alert row");

        // 1.68.0: the alerts rows and their settings key aliases.
        const std::vector<menu::SearchHit> selfHpRows = menu::searchRows("self_hp_alert");
        check(selfHpRows.size() == 1 && selfHpRows[0].name == "self hp alert"
                && selfHpRows[0].page == 30,
            "search: self_hp_alert finds the self hp alert row");
        const std::vector<menu::SearchHit> alertFrameRows = menu::searchRows("alert_frame");
        check(alertFrameRows.size() == 1 && alertFrameRows[0].name == "alert frame"
                && alertFrameRows[0].page == 30,
            "search: alert_frame finds the alert frame row");
        const std::vector<menu::SearchHit> alertPillRows = menu::searchRows("alert_pill");
        check(alertPillRows.size() == 1 && alertPillRows[0].name == "alert pill"
                && alertPillRows[0].page == 30,
            "search: alert_pill finds the alert pill row");
        const std::vector<menu::SearchHit> alertColorRows = menu::searchRows("alert_color");
        check(alertColorRows.size() == 1 && alertColorRows[0].name == "alert color"
                && alertColorRows[0].page == 30,
            "search: alert_color finds the alert color row");
        const std::vector<menu::SearchHit> hitColorRows = menu::searchRows("hit_color");
        check(hitColorRows.size() == 1 && hitColorRows[0].name == "hit color"
                && hitColorRows[0].page == 30,
            "search: hit_color finds the hit color row");
        const std::vector<menu::SearchHit> fadeRows = menu::searchRows("feedback_fade");
        check(fadeRows.size() == 1 && fadeRows[0].name == "fade start"
                && fadeRows[0].page == 30,
            "search: feedback_fade finds the fade start row");
        const std::vector<menu::SearchHit> riseRows = menu::searchRows("damage_rise");
        check(riseRows.size() == 1 && riseRows[0].name == "damage rise"
                && riseRows[0].page == 30,
            "search: damage_rise finds the damage rise row");
        const std::vector<menu::SearchHit> outlineRows = menu::searchRows("feedback_outline");
        check(outlineRows.size() == 1 && outlineRows[0].name == "feedback outline"
                && outlineRows[0].page == 30,
            "search: feedback_outline finds the feedback outline row");
        const std::vector<menu::SearchHit> resetKeyRows = menu::searchRows("reset_key");
        check(resetKeyRows.size() == 1 && resetKeyRows[0].name == "reset key"
                && resetKeyRows[0].page == 30,
            "search: reset_key finds the reset key row");
        const std::vector<menu::SearchHit> clockRows = menu::searchRows("session_clock");
        check(clockRows.size() == 1 && clockRows[0].name == "session clock"
                && clockRows[0].page == 30,
            "search: session_clock finds the session clock row");
        const std::vector<menu::SearchHit> opacityRows = menu::searchRows("session_opacity");
        check(opacityRows.size() == 1 && opacityRows[0].name == "session opacity"
                && opacityRows[0].page == 30,
            "search: session_opacity finds the session opacity row");
        const std::vector<menu::SearchHit> alertScaleRows = menu::searchRows("session_scale");
        check(alertScaleRows.size() == 1 && alertScaleRows[0].name == "session scale"
                && alertScaleRows[0].page == 30,
            "search: session_scale finds the session scale row");

        menu::State state;
        state.page = 31;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawTitle = false, sawHint = false, sawCard = false, sawResults = false;
        bool sawPlaceholder = false, sawNote = false;
        for (const draw::Text& t : list.texts) {
            if (t.text == "search") sawTitle = true;
            if (t.text == "find any row by name") sawHint = true;
            if (t.text == "find a setting") sawCard = true;
            if (t.text == "results") sawResults = true;
            if (t.text == "type a row name") sawPlaceholder = true;
            if (t.text.rfind("showing 10 of ", 0) == 0) sawNote = true;
        }
        check(sawTitle && sawHint, "search: the page paints its title and hint");
        check(sawCard && sawResults, "search: the page paints the find and results cards");
        check(sawPlaceholder, "search: an empty field shows the placeholder");
        check(sawNote, "search: the results card names the shown count");

        // The field sits at 178 + 13, 161 + 3, 348 x 28. A click focuses it,
        // typed letters fill the query and backspace removes the last letter.
        draw::Input typed;
        typed.mouseX = 300.f;
        typed.mouseY = 175.f;
        typed.clicked = true;
        typed.down = true;
        typed.typed = "Fov";
        list.clear();
        menu::build(host, state, typed, list);
        check(state.searchEdit && state.searchQuery == "fov",
            "search: a click focuses the field and typed letters fill the query");
        draw::Input back;
        back.backspace = true;
        list.clear();
        menu::build(host, state, back, list);
        check(state.searchQuery == "fo", "search: backspace removes the last letter");

        // A short result list explains the click; a click on the first result
        // opens its page.
        state.searchQuery = "aim jitter";
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawClickNote = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "up/down picks a row; click or Enter opens it") sawClickNote = true;
        check(sawClickNote, "search: a short result list explains the click");
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 249.f, 374.f, 28.f }), list);
        check(state.page == 12, "search: a click on a result opens its page");
        check(state.status == "opened extras", "search: the status names the opened page");
        check(!state.searchEdit, "search: opening a result drops the field focus");
        // 1.47.0: the row opened from the search page is highlighted on its page.
        check(state.highlightRow == "aim jitter",
            "search: the opened row is remembered for the highlight");
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawHighlight = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 182.f && r.w == 366.f && r.y == 297.f && r.h == 26.f
                && r.strokeWidth == 1.5f)
                sawHighlight = true;
        check(sawHighlight, "search: the opened row gets an accent outline on its page");

        // 1.44.0: the up and down keys pick a row; Enter opens the picked row.
        state.page = 31;
        state.searchQuery = "fov";
        state.searchEdit = false;
        state.searchPick = 0;
        draw::Input arrowDown;
        arrowDown.arrowDown = true;
        list.clear();
        menu::build(host, state, arrowDown, list);
        check(state.searchPick == 1, "search: the down key moves the picked row");
        draw::Input arrowUp;
        arrowUp.arrowUp = true;
        list.clear();
        menu::build(host, state, arrowUp, list);
        check(state.searchPick == 0, "search: the up key moves the picked row back");
        list.clear();
        menu::build(host, state, arrowDown, list);
        draw::Input pickEnter;
        pickEnter.enter = true;
        list.clear();
        menu::build(host, state, pickEnter, list);
        check(state.page == 2 && state.status == "opened radar",
            "search: enter opens the picked row");

        // Enter opens the first match too.
        state.page = 31;
        state.searchQuery = "box rounding";
        state.searchEdit = true;
        state.searchPick = 0;
        draw::Input enter;
        enter.enter = true;
        list.clear();
        menu::build(host, state, enter, list);
        check(state.page == 13, "search: enter opens the first match");
        check(state.status == "opened overlay", "search: enter names the opened page");
        check(state.highlightRow == "box rounding", "search: enter remembers the opened row");
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawRoundingHighlight = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 182.f && r.w == 366.f && r.y == 243.f && r.h == 26.f
                && r.strokeWidth == 1.5f)
                sawRoundingHighlight = true;
        check(sawRoundingHighlight, "search: enter highlights the row on the overlay page");

        // 1.47.0: the highlight fades after 1.6 s on a running clock.
        struct HighlightClock : TestHost {
            float t = 0.f;
            float animationTime() const override { return t; }
        };
        HighlightClock clockHost;
        menu::State hs;
        hs.page = 31;
        hs.searchQuery = "aim jitter";
        hs.searchEdit = false;
        hs.searchPick = 0;
        list.clear();
        menu::build(clockHost, hs, clickAt(draw::Rect{ 178.f, 249.f, 374.f, 28.f }), list);
        check(hs.page == 12 && hs.highlightRow == "aim jitter",
            "highlight: the click sets the row");
        clockHost.t = 0.5f;
        list.clear();
        menu::build(clockHost, hs, draw::Input{}, list);
        bool stillLit = false;
        for (const draw::Rect& r : list.rects)
            if (r.x == 182.f && r.w == 366.f && r.strokeWidth == 1.5f) stillLit = true;
        check(stillLit, "highlight: the outline stays for a moment");
        clockHost.t = 2.0f;
        list.clear();
        menu::build(clockHost, hs, draw::Input{}, list);
        bool gone = true;
        for (const draw::Rect& r : list.rects)
            if (r.x == 182.f && r.w == 366.f && r.strokeWidth == 1.5f) gone = false;
        check(gone && hs.highlightRow.empty(), "highlight: the outline fades after 1.6 s");

        // 1.45.0: a star on every row pins it; pinned rows show first when
        // the field is empty.
        host.pinned.clear();
        const std::vector<menu::SearchHit> pinnedFirst = menu::searchRows("",
            { "box outline", "aim jitter" });
        check(pinnedFirst.size() == all.size() && pinnedFirst[0].name == "box outline"
                && pinnedFirst[0].page == 13 && pinnedFirst[1].name == "aim jitter"
                && pinnedFirst[1].page == 12,
            "search: pinned rows show first when the query is empty");
        check(pinnedFirst[2].name == "esp master" && pinnedFirst[2].page == 0,
            "search: the other rows follow the pins in page order");
        const std::vector<menu::SearchHit> pinnedDup = menu::searchRows("",
            { "box outline", "box outline", "missing row" });
        check(pinnedDup.size() == all.size() && pinnedDup[0].name == "box outline",
            "search: a pin shows once and an unknown pin is skipped");
        const std::vector<menu::SearchHit> pinnedQuery = menu::searchRows("fov",
            { "box outline" });
        check(!pinnedQuery.empty() && pinnedQuery[0].name == "fov",
            "search: pins do not change a typed query");

        state.page = 31;
        state.searchQuery.clear();
        state.searchEdit = false;
        state.searchPick = 0;
        state.favoritesLoaded = false;
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        // The first result row sits at y 249; its star is the 24 x 22 box at
        // the right edge of the row.
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 515.f, 252.f, 24.f, 22.f }), list);
        check(host.pinned.size() == 1 && host.pinned[0] == "esp master",
            "search: a click on the star pins the row");
        check(state.status == "pinned esp master", "search: the status names the pinned row");
        check(state.favorites.size() == 1 && state.favorites[0] == "esp master",
            "search: the pinned list refreshes at once");
        list.clear();
        menu::build(host, state, draw::Input{}, list);
        bool sawPinNote = false;
        for (const draw::Text& t : list.texts)
            if (t.text == "pinned rows show first; click a star to pin or unpin") sawPinNote = true;
        check(sawPinNote, "search: the results card explains the pins");
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 515.f, 252.f, 24.f, 22.f }), list);
        check(host.pinned.empty() && state.status == "unpinned esp master",
            "search: a second click on the star unpins the row");
        list.clear();
        menu::build(host, state, clickAt(draw::Rect{ 178.f, 249.f, 374.f, 28.f }), list);
        check(state.page == 0 && state.status == "opened visuals",
            "search: a click on the row still opens its page");

        app::gSet.uiMode = 0;
        check(!menu::pageVisible(31), "search: simple mode hides the search page");
        menu::State fallback;
        fallback.page = 31;
        list.clear();
        menu::build(host, fallback, draw::Input{}, list);
        check(fallback.page == 0, "search: simple mode falls back to visuals from search");
        app::gSet.uiMode = 1;

        const draw::Rect last = menu::layout::nav(31);
        const draw::Rect btn = menu::layout::updateButton("update 9.9.9");
        const draw::Rect pager = menu::layout::pager();
        check(last.y + last.h <= btn.y, "the thirty-second rail slot stays above the update button");
        check(last.y + last.h <= pager.y, "the thirty-second rail slot stays above the page pager");
    }

    // 1.43.0: every row label a page paints is listed in the search index, so
    // a new row can never be missing from the search page.
    {
        app::gSet.uiMode = 1;
        for (int page = 0; page <= 30; ++page) {
            menu::State state;
            state.page = page;
            list.clear();
            menu::build(host, state, draw::Input{}, list);
            for (const draw::Text& t : list.texts) {
                if (t.x != 191.f || t.size != 15.f || t.bold) continue;
                const std::vector<menu::SearchHit> hits = menu::searchRows(t.text);
                bool found = false;
                for (const menu::SearchHit& hit : hits)
                    if (hit.name == t.text && hit.page == page) found = true;
                if (!found) {
                    std::printf("FAIL search index misses row '%s' on page %d\n",
                        t.text.c_str(), page);
                    ++failures;
                }
            }
        }
    }

    if (failures) {
        std::printf("%d menu test(s) failed\n", failures);
        return 1;
    }
    std::printf("menu tests: close, rail, toggles, preset, rescan, key capture, info and quit pass\n");
    return 0;
}
