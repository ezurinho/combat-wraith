#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// The menu and its data source.
//
// This header and menu.cpp include no Windows and no D3D11 type. The overlay
// fills a Host from the live process; the software preview fills one from fixed
// values, so both render the same menu code.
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
    virtual std::size_t playerCount() const = 0;
    virtual bool cameraMatrix() const = 0;
    virtual std::size_t patchCount() const = 0;
    virtual std::size_t appliedPatches() const = 0;
    virtual PatchRow patch(std::size_t index) const = 0;

    // Each action returns the status line to show, or an empty string.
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

// Draws one frame of the menu into the current ImGui window. `page` is the
// selected page, `open` becomes false when the close button is clicked.
void draw(Host& host, int& page, bool& open, bool& quit);

} // namespace menu
