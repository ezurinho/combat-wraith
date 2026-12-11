// Linux preview: builds the real menu list with fixed values and writes a PNG
// with the software backend. No ImGui, no Windows API, no game.
#include "drawlist.h"
#include "menu.hpp"
#include "settings.hpp"
#include "software.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct PreviewHost : menu::Host {
    std::vector<menu::PatchRow> rows{
        { "spread", "signature", 1, true, true },
        { "recoil", "signature", 0, false, true },
        { "fov", "no signature, no rva", 0, false, false },
    };
    bool quitRequested = false;
    int slot = -1;

    bool live() const override { return false; }
    unsigned long pid() const override { return 0; }
    std::string moduleName() const override { return "no game"; }
    uintptr_t base() const override { return 0; }
    uintptr_t staticBlock() const override { return 0; }
    uintptr_t localPlayer() const override { return 0; }
    uintptr_t aimTarget() const override { return 0; }
    std::size_t playerCount() const override { return 0; }
    bool cameraMatrix() const override { return false; }
    std::size_t patchCount() const override { return rows.size(); }
    std::size_t appliedPatches() const override
    {
        std::size_t count = 0;
        for (const auto& row : rows) if (row.state == 1) ++count;
        return count;
    }
    menu::PatchRow patch(std::size_t index) const override
    {
        return index < rows.size() ? rows[index] : menu::PatchRow{};
    }
    std::string rescan() override { return "preview: no process to scan"; }
    std::string restoreAll() override { return "preview: nothing to restore"; }
    std::string togglePatch(std::size_t index, bool enabled) override
    {
        if (index >= rows.size()) return {};
        rows[index].enabled = enabled;
        rows[index].state = enabled ? 1 : 0;
        return rows[index].name + (enabled ? " applied" : " restored");
    }
    std::string save() override { return "preview: settings not written"; }
    void quit() override { quitRequested = true; }
    int captureSlot() const override { return slot; }
    void startKeyCapture(int next) override { slot = next; }
    int preset() const override { return -1; }
    void applyPreset(int) override {}
};

int usage()
{
    std::printf("usage: combat-wraith-menu --shot <path> [--page 0..5] [--width N] [--height N]\n");
    return 2;
}

} // namespace

int main(int argc, char** argv)
{
    std::string path;
    int page = 0;
    int width = 720;
    int height = 680;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            path = argv[++i];
        } else if ((std::strcmp(argv[i], "--width") == 0 || std::strcmp(argv[i], "--height") == 0) && i + 1 < argc) {
            const bool isWidth = std::strcmp(argv[i], "--width") == 0;
            const char* text = argv[++i];
            char* end = nullptr;
            const long value = std::strtol(text, &end, 10);
            if (end == text || *end != '\0' || value < 200 || value > 4096) return usage();
            if (isWidth) width = static_cast<int>(value);
            else height = static_cast<int>(value);
        } else if (std::strcmp(argv[i], "--page") == 0 && i + 1 < argc) {
            const char* text = argv[++i];
            char* end = nullptr;
            const long value = std::strtol(text, &end, 10);
            if (end == text || *end != '\0' || value < 0 || value > 5) return usage();
            page = static_cast<int>(value);
        } else {
            return usage();
        }
    }
    if (path.empty()) return usage();

    PreviewHost host;
    menu::State state;
    state.page = page;
    state.fps = 60.f;
    draw::List list;
    menu::build(host, state, draw::Input{}, list);

    // A narrow window shows the whole menu. The old path centred the
    // 572 px menu and cut both sides off at 390 px.
    const float fit = std::min(1.f,
        std::min((width - 20.f) / menu::kWidth, (height - 20.f) / menu::kHeight));
    if (fit < 1.f) {
        for (draw::Rect& r : list.rects) {
            r.x *= fit; r.y *= fit; r.w *= fit; r.h *= fit;
            r.radius *= fit; r.strokeWidth *= fit;
        }
        for (draw::Line& l : list.lines) {
            l.x1 *= fit; l.y1 *= fit; l.x2 *= fit; l.y2 *= fit; l.width *= fit;
        }
        for (draw::Circle& c : list.circles) {
            c.x *= fit; c.y *= fit; c.radius *= fit;
        }
        for (draw::Text& t : list.texts) {
            t.x *= fit; t.y *= fit; t.size *= fit;
        }
    }
    const float drawnW = menu::kWidth * fit;
    const float drawnH = menu::kHeight * fit;
    const software::Image image = software::render(list, width, height,
        (width - drawnW) * 0.5f, (height - drawnH) * 0.5f);
    if (!software::writePng(path, image)) {
        std::printf("[shot] could not write %s (the folder is missing or the path is a directory)\n",
            path.c_str());
        return 1;
    }
    std::printf("[shot] %s %dx%d page %d\n", path.c_str(), width, height, page);
    return 0;
}
