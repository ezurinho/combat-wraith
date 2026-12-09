// Linux preview: builds the real menu list with fixed values and writes a PNG
// with the software backend. No Windows API, no D3D11, no game.
#include "drawlist.h"
#include "menu.hpp"
#include "menu_imgui.hpp"
#include "settings.hpp"
#include "software.hpp"
#include "theme.hpp"

#include <imgui.h>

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
    std::printf("usage: combat-wraith-menu --shot <path> [--page 0..5]\n");
    return 2;
}

} // namespace

int main(int argc, char** argv)
{
    std::string path;
    int page = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            path = argv[++i];
        } else if (std::strcmp(argv[i], "--page") == 0 && i + 1 < argc) {
            page = std::atoi(argv[++i]);
            if (page < 0 || page > 5) return usage();
        } else {
            return usage();
        }
    }
    if (path.empty()) return usage();

    const int width = 720;
    const int height = 680;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    io.DeltaTime = 1.f / 60.f;
    ImGui::StyleColorsDark();
    theme::applyStyle();
    theme::loadFonts();

    // No platform backend builds the atlas, so build it here and give it an id.
    unsigned char* atlasPixels = nullptr;
    int atlasWidth = 0;
    int atlasHeight = 0;
    io.Fonts->GetTexDataAsRGBA32(&atlasPixels, &atlasWidth, &atlasHeight);
    io.Fonts->SetTexID(reinterpret_cast<ImTextureID>(static_cast<intptr_t>(1)));

    PreviewHost host;
    menu::State state;
    state.page = page;
    state.fps = 60.f;
    draw::List list;

    ImGui::NewFrame();
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    menu::build(host, state, draw::Input{}, list);
    menu::replay(list, ImVec2((width - menu::kWidth) * 0.5f, (height - menu::kHeight) * 0.5f),
        ImGui::GetBackgroundDrawList());
    ImGui::Render();

    const software::Image image = software::render(*ImGui::GetDrawData(), width, height);
    const bool written = software::writePng(path, image);
    ImGui::DestroyContext();

    if (!written) {
        std::printf("[shot] could not write %s\n", path.c_str());
        return 1;
    }
    std::printf("[shot] %s %dx%d page %d\n", path.c_str(), width, height, page);
    return 0;
}
