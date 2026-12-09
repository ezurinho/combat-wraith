// Click path tests for the plain draw list. No ImGui, no window, no game.
#include "drawlist.h"
#include "menu.hpp"

#include <cstdio>
#include <string>

namespace {

struct TestHost : menu::Host {
    bool quitCalled = false;
    int startedCapture = -1;
    int appliedPreset = -1;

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
    std::string rescan() override { return "scan"; }
    std::string restoreAll() override { return "restore"; }
    std::string togglePatch(std::size_t, bool) override { return "patch"; }
    std::string save() override { return "save"; }
    void quit() override { quitCalled = true; }
    int captureSlot() const override { return -1; }
    void startKeyCapture(int slot) override { startedCapture = slot; }
    int preset() const override { return -1; }
    void applyPreset(int preset) override { appliedPreset = preset; }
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

    if (failures) {
        std::printf("%d menu test(s) failed\n", failures);
        return 1;
    }
    std::printf("menu tests: close, rail, info target and quit pass\n");
    return 0;
}
