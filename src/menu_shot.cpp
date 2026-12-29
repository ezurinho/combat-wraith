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
    wraith::update::Info updateInfo() const override
    {
        wraith::update::Info info;
        info.installed = WRAITH_VERSION;
        info.latest = WRAITH_VERSION;
        info.status = wraith::update::Status::Current;
        info.releaseUrl = wraith::update::kReleasePage;
        return info;
    }
    // 1.39.0: two sample profiles, so the profiles page render shows the list.
    std::vector<std::string> profiles() const override { return { "legit", "main" }; }
    std::string saveProfile(const std::string& name) override
    {
        return "preview: profile " + name + " not written";
    }
    std::string loadProfile(const std::string& name) override
    {
        return "preview: profile " + name + " not loaded";
    }
    std::string deleteProfile(const std::string& name) override
    {
        return "preview: profile " + name + " not deleted";
    }
    // 1.55.0: rename and duplicate stay read-only in the preview.
    std::string renameProfile(const std::string& oldName, const std::string& newName) override
    {
        return "preview: profile " + oldName + " not renamed to " + newName;
    }
    std::string duplicateProfile(const std::string& oldName, const std::string& newName) override
    {
        return "preview: profile " + oldName + " not copied to " + newName;
    }
    // 1.45.0: two sample pins, so the search page render shows the star and
    // the pinned rows first.
    std::vector<std::string> pinned{ "aim jitter", "box outline" };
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
    // 1.67.0: reset stays read-only in the preview.
    std::string resetSession() override { return "preview: session stats not reset"; }
    // 1.69.0: the info page render shows the repo agent line.
    std::string agentLine() const override
    {
        return "agent: fix version docs · hit rate 67% (4/6) · 1 blocked";
    }
};

int usage()
{
    std::printf("usage: combat-wraith-menu --shot <path> [--page 0..31] [--query text] [--mode simple|advanced] [--width N] [--height N]\n");
    return 2;
}

} // namespace

int main(int argc, char** argv)
{
    std::string path;
    std::string query;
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
        } else if (std::strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            const char* text = argv[++i];
            if (std::strcmp(text, "simple") == 0) app::gSet.uiMode = 0;
            else if (std::strcmp(text, "advanced") == 0) app::gSet.uiMode = 1;
            else return usage();
        } else if (std::strcmp(argv[i], "--page") == 0 && i + 1 < argc) {
            const char* text = argv[++i];
            char* end = nullptr;
            const long value = std::strtol(text, &end, 10);
            if (end == text || *end != '\0' || value < 0 || value > 31) return usage();
            page = static_cast<int>(value);
        } else if (std::strcmp(argv[i], "--query") == 0 && i + 1 < argc) {
            query = argv[++i];
        } else {
            return usage();
        }
    }
    if (path.empty()) return usage();

    PreviewHost host;
    menu::State state;
    state.page = page;
    state.fps = 60.f;
    state.searchQuery = query;
    state.searchEdit = !query.empty();
    draw::List list;
    menu::build(host, state, draw::Input{}, list);

    const menu::Fit fit = menu::fitFor(static_cast<float>(width),
        static_cast<float>(height), 10.f, static_cast<float>(app::gSet.menuScale.load()));
    menu::transform(list, fit.scale);
    const software::Image image = software::render(list, width, height,
        fit.x, fit.y);
    if (!software::writePng(path, image)) {
        std::printf("[shot] could not write %s (the folder is missing or the path is a directory)\n",
            path.c_str());
        return 1;
    }
    std::printf("[shot] %s %dx%d page %d\n", path.c_str(), width, height, page);
    return 0;
}
