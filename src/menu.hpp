#pragma once

#include "drawlist.h"
#include "update.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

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
    // 1.38.0: reset every setting to its default and save.
    virtual std::string resetSettings() { return "reset unavailable"; }
    // 1.67.0: reset the session stats counters.
    virtual std::string resetSession() { return "reset unavailable"; }
    // True when offsets.json carries both angle-write chains, so the aim
    // method can write the view angles instead of falling back to the mouse.
    virtual bool angleWriteReady() const { return false; }

    // RGB accent clock in seconds; 0 holds the hue still (previews, tests,
    // reduced motion).
    virtual float animationTime() const { return 0.f; }
    virtual std::string exportConfig() { return "export unavailable"; }
    virtual std::string importConfig() { return "import unavailable"; }
    // 1.51.0: share the config as text through the clipboard, and copy a
    // short report for a bug report.
    virtual std::string copyConfig() { return "copy unavailable"; }
    virtual std::string pasteConfig() { return "paste unavailable"; }
    virtual std::string copyText(const std::string&) { return "copy unavailable"; }
    // 1.52.0: read settings.json again while the app runs.
    virtual std::string reloadConfig() { return "reload unavailable"; }

    // Update check. The defaults keep previews and tests headless; the live
    // WinHost overrides them with WinHTTP, the cache and ShellExecuteW.
    virtual wraith::update::Info updateInfo() const { return {}; }
    virtual bool refreshUpdate() { return false; }
    virtual void openReleasePage() {}
    virtual std::string downloadUpdate() { return "no download offer"; }
    virtual std::string installUpdate() { return "no staged update"; }

    // Saves the last 30 s highlight clip (F9 does the same from the overlay).
    virtual std::string saveClip() { return "clips unavailable"; }

    // 1.39.0: named profiles stored in settings.json.
    virtual std::vector<std::string> profiles() const { return {}; }
    virtual std::string saveProfile(const std::string&) { return "profiles unavailable"; }
    virtual std::string loadProfile(const std::string&) { return "profiles unavailable"; }
    virtual std::string deleteProfile(const std::string&) { return "profiles unavailable"; }
    // 1.55.0: rename or copy a saved profile.
    virtual std::string renameProfile(const std::string&, const std::string&)
    {
        return "profiles unavailable";
    }
    virtual std::string duplicateProfile(const std::string&, const std::string&)
    {
        return "profiles unavailable";
    }
    // 1.49.0: the default profile, loaded at start.
    virtual std::string defaultProfile() const { return {}; }
    virtual std::string setDefaultProfile(const std::string&) { return "default profile unavailable"; }

    // 1.45.0: pinned rows on the search page, stored in settings.json.
    virtual std::vector<std::string> favorites() const { return {}; }
    virtual std::string toggleFavorite(const std::string&) { return "favorites unavailable"; }

    // 1.69.0: one line for the repo agent on the info page.
    virtual std::string agentLine() const
    {
        return "agent: nothing to do · hit rate 0% (0/0) · 0 blocked";
    }
};

struct State {
    int page = 0;
    bool open = true;
    bool quit = false;
    float fps = 60.f;
    std::string status;
    // Page fade: 0 -> 1 over 180 ms while the host clock advances. A host with
    // no clock (previews, tests, reduced motion) snaps straight to 1.
    float pageFade = 1.f;
    int lastPage = -1;
    int prevPage = -1;
    float lastTime = 0.f;
    // 1.38.0: the reset button on the info page arms on the first click and
    // resets on the second, so one click never clears the config.
    bool resetArmed = false;
    // 1.39.0: the profile name field on the profiles page.
    bool profileEdit = false;
    std::string profileName;
    // 1.55.0: the profile picked in the list for rename or duplicate.
    std::string profilePick;
    // 1.43.0: the search field on the search page.
    bool searchEdit = false;
    std::string searchQuery;
    // 1.44.0: the row picked with the up and down keys on the search page.
    int searchPick = 0;
    // 1.45.0: pinned rows on the search page, loaded when the page opens.
    std::vector<std::string> favorites;
    bool favoritesLoaded = false;
    // 1.43.0: the status toast hides after four seconds on a running clock.
    std::string lastStatus;
    float statusTime = 0.f;
    // 1.47.0: the row opened from the search page is highlighted for a moment
    // on its own page, so the eye lands on it at once.
    std::string highlightRow;
    float highlightTime = 0.f;
};

// 1.43.0: one row the search page can find. `page` is the menu page that
// holds the row.
struct SearchHit {
    std::string name;
    int page = 0;
};

// 1.43.0: every row whose name or page name holds `query`, name matches
// first. An empty query lists every row in page order.
// 1.45.0: pinned row names come first when the query is empty.
std::vector<SearchHit> searchRows(const std::string& query,
    const std::vector<std::string>& pinned = {});

constexpr float kWidth = 572.f;
constexpr float kHeight = 664.f;
constexpr float kHeader = 54.f;
constexpr float kRail = 158.f;
constexpr float kCloseSize = 26.f;

namespace layout {

draw::Rect close();
draw::Rect nav(int page);
draw::Rect quit();
// 1.38.0: the reset settings button next to quit on the info page.
draw::Rect reset();
// The game live/offline pill in the header. It opens the process page.
draw::Rect statusPill(bool live);
// One rail pager arrow: -1 is previous, +1 is next. The pair wraps the rail.
draw::Rect pageStep(int delta);
// The pager track at the bottom of the rail: the union of the two arrows.
draw::Rect pager();
// Visible update button in the rail: shows the newest release state from any
// page and opens the update page.
draw::Rect updateButton(const std::string& label);
// Release page controls: check GitHub, open the release page and install the
// staged update.
draw::Rect releaseCheck();
draw::Rect releaseOpen();
draw::Rect releaseInstall();
// Simple / Advanced switch in the header. Cell 0 is simple, 1 is advanced;
// the whole track is the union of the two cells.
draw::Rect modeToggle();
draw::Rect modeCell(int index);

} // namespace layout

// True while the menu is in simple mode (the default).
bool simpleMode();
// True when `page` is listed in the rail for the current mode.
bool pageVisible(int page);

// One row of a card. Rows do not all have the same height: a control can be
// shorter than the row that holds it, and a note row is taller than a label.
struct RowBand {
    float top = 0.f;
    float height = 0.f;
};

// The one row under a click. `y` is in window pixels and `scale` is the zoom
// the list was painted at (1 = 100%, 1.5 = 150%). The point is converted to
// list space first, so a 150% window does not land on the row below. Returns
// -1 when the point is in no row.
int rowAt(const RowBand* rows, int count, float y, float scale = 1.f);

// Fills one frame. `input` is in window-local pixels; the backend adds the
// window origin when it replays the list. `scale` is the zoom the list is
// painted at; 1 is the design size.
void build(Host& host, State& state, const draw::Input& input, draw::List& list,
    float scale = 1.f);

// The one fit rule for the real overlay and the software preview. A narrow
// window scales the whole 572 x 664 menu down and keeps a 10 px margin; a
// window that fits keeps 100%. `x` and `y` are the top-left paint origin.
struct Fit {
    float scale = 1.f;
    float x = 0.f;
    float y = 0.f;
};

// 1.52.0: menuScale is the menu size in percent (80..140). 100 keeps the old
// fit; a smaller window still wins when the scaled menu would not fit.
Fit fitFor(float width, float height, float margin = 10.f, float menuScale = 100.f);

// Scale every primitive in place, around the list origin. The caller adds
// Fit::x and Fit::y when it replays the list.
void transform(draw::List& list, float scale);

} // namespace menu
