#pragma once

#include "drawlist.h"

#include <cstddef>
#include <cstdint>
#include <string>

// The menu and its data source.
//
// This header and menu.cpp include no ImGui, no Windows and no D3D11 type. The
// overlay and the software preview both read the list menu::build produces.
namespace menu {

struct PatchRow {
    std::string name;
    std::string status;
    int state = 0; // 0 idle, 1 applied, 2 refused
    bool enabled = false;
    bool canToggle = false;
};

class Host {
public:
    virtual ~Host() = default;

    virtual bool live() const = 0;
    virtual unsigned long pid() const = 0;
    virtual std::string moduleName() const = 0;
    virtual uintptr_t base() const = 0;
    virtual uintptr_t staticBlock() const = 0;
    virtual uintptr_t localPlayer() const = 0;
    virtual uintptr_t aimTarget() const = 0;
    virtual std::size_t playerCount() const = 0;
    virtual bool cameraMatrix() const = 0;
    virtual std::size_t patchCount() const = 0;
    virtual std::size_t appliedPatches() const = 0;
    virtual PatchRow patch(std::size_t index) const = 0;

    virtual std::string rescan() = 0;
    virtual std::string restoreAll() = 0;
    virtual std::string togglePatch(std::size_t index, bool enabled) = 0;
    virtual std::string save() = 0;
    virtual void quit() = 0;

    virtual int captureSlot() const = 0;
    virtual void startKeyCapture(int slot) = 0;
    virtual int preset() const = 0;
    virtual void applyPreset(int preset) = 0;
};

struct State {
    int page = 0;
    bool open = true;
    bool quit = false;
    float fps = 60.f;
    std::string status;
};

constexpr float kWidth = 572.f;
constexpr float kHeight = 664.f;
constexpr float kHeader = 54.f;
constexpr float kRail = 158.f;
constexpr float kCloseSize = 26.f;

namespace layout {

draw::Rect close();
draw::Rect nav(int page);
draw::Rect quit();

} // namespace layout

// Fills one frame. `input` is in window-local pixels; the backend adds the
// window origin when it replays the list.
void build(Host& host, State& state, const draw::Input& input, draw::List& list);

} // namespace menu
