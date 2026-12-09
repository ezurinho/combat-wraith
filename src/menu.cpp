#include "menu.hpp"

#include "keys.hpp"
#include "settings.hpp"
#include "theme.hpp"
#include "widgets.hpp"

#include <imgui.h>

#include <cstdio>
#include <string>

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

// The menu draws only through ImGui's draw list and reads only through Host.
// Nothing here includes windows.h or d3d11.h, so the same file builds the live
// overlay and the software preview that CI turns into a PNG.
namespace menu {

namespace {

const char* kMethods[] = { "mouse", "angle write" };

const char* kPages[] = { "visuals", "aimbot", "radar", "patches", "config", "info" };
const char* kHints[] = { "what is drawn over the game", "how the crosshair moves",
    "blip map, camera free", "signature driven byte edits", "keys and persistence",
    "live process state" };
const widgets::Icon kNavIcons[] = { widgets::Icon::Eye, widgets::Icon::Crosshair,
    widgets::Icon::Radar, widgets::Icon::Nut, widgets::Icon::Sliders, widgets::Icon::Info };
constexpr int kPageCount = 6;

} // namespace

void draw(Host& host, int& page, bool& open, bool& quit)
{
    (void)quit; // quit goes through Host::quit
    static std::string status;
    static widgets::StatusToast toastState;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowSize(ImVec2(572.f, 664.f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
        ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));

    // The menu fades in instead of appearing, but only on the first frames after
    // INSERT: anim() settles at 1 and costs nothing afterwards.
    const float revealed = widgets::anim(ImGui::GetID("##menu_reveal"), 1.f, 14.f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, revealed);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
    ImGui::Begin("##wraith", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar
            | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse);
    ImGui::PopStyleVar();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const bool live = host.live();

    // ---- header ------------------------------------------------------------
    const float headerH = theme::headerHeight;
    dl->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + headerH), widgets::col(theme::headerBg));
    dl->AddRectFilled(ImVec2(origin.x, origin.y + headerH - 1.f),
        ImVec2(origin.x + size.x, origin.y + headerH), widgets::col(theme::border));

    const ImVec2 logoMin(origin.x + 18.f, origin.y + 14.f);
    const ImVec2 logoMax(logoMin.x + 26.f, logoMin.y + 26.f);
    dl->AddRectFilled(logoMin, logoMax, widgets::col(theme::accentDeep), 9.f);
    dl->AddRect(logoMin, logoMax, widgets::col(theme::accentLine), 9.f, 0, 1.f);
    widgets::icon(widgets::Icon::Bolt,
        ImVec2((logoMin.x + logoMax.x) * 0.5f, (logoMin.y + logoMax.y) * 0.5f), 15.f,
        widgets::col(theme::rgba(18, 14, 28)), 1.7f);

    widgets::drawText(dl, theme::fontTitle, 21.f, ImVec2(origin.x + 54.f, origin.y + 8.f),
        widgets::col(theme::text), "combat wraith");
    char subtitle[72]{};
    std::snprintf(subtitle, sizeof(subtitle), "external overlay  ·  v%s", WRAITH_VERSION);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(origin.x + 54.f, origin.y + 31.f),
        widgets::col(theme::textDim), subtitle);

    const float closeSize = 26.f;
    const ImVec2 closeMin(origin.x + size.x - 18.f - closeSize, origin.y + 14.f);
    const ImVec2 closeMax(closeMin.x + closeSize, closeMin.y + closeSize);
    bool closeHovered = false;
    if (widgets::hit("##close", closeMin, closeMax, &closeHovered)) open = false;
    if (closeHovered)
        dl->AddRectFilled(closeMin, closeMax, widgets::col(theme::danger, 0.16f), 8.f);
    widgets::icon(widgets::Icon::Close, ImVec2((closeMin.x + closeMax.x) * 0.5f, (closeMin.y + closeMax.y) * 0.5f),
        12.f, widgets::col(closeHovered ? theme::danger : theme::textDim), 1.5f);

    const char* stateText = live ? "live" : "no game";
    const ImVec4 stateColor = live ? theme::live : theme::warning;
    const float stateWidth = widgets::textWidth(theme::fontSmall, 15.f, stateText) + 26.f;
    const ImVec2 pillMax(closeMin.x - 10.f, origin.y + 14.f + 20.f);
    const ImVec2 pillMin(pillMax.x - stateWidth, origin.y + 14.f);
    dl->AddRectFilled(pillMin, pillMax, widgets::col(stateColor, 0.12f), theme::radiusPill);
    dl->AddCircleFilled(ImVec2(pillMin.x + 11.f, (pillMin.y + pillMax.y) * 0.5f), 3.2f,
        widgets::col(stateColor), 12);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(pillMin.x + 18.f, (pillMin.y + pillMax.y) * 0.5f - 7.f),
        widgets::col(stateColor), stateText);

    // ---- sidebar -----------------------------------------------------------
    const float bodyTop = origin.y + headerH;
    dl->AddRectFilled(ImVec2(origin.x, bodyTop), ImVec2(origin.x + theme::sidebarWidth, origin.y + size.y),
        widgets::col(theme::sidebarBg));
    dl->AddRectFilled(ImVec2(origin.x + theme::sidebarWidth - 1.f, bodyTop),
        ImVec2(origin.x + theme::sidebarWidth, origin.y + size.y), widgets::col(theme::border));

    ImGui::SetCursorScreenPos(ImVec2(origin.x + 12.f, bodyTop + 16.f));
    widgets::navBegin("##nav", kPageCount, theme::sidebarWidth - 24.f);
    for (int i = 0; i < kPageCount; ++i)
        widgets::navItem("##nav", kNavIcons[i], kPages[i], i, &page);
    widgets::navEnd("##nav", &page);

    char footer[72]{};
    std::snprintf(footer, sizeof(footer), "%.0f fps", io.Framerate);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(origin.x + 16.f, origin.y + size.y - 26.f),
        widgets::col(theme::textDim), footer);

    // ---- content -----------------------------------------------------------
    const float contentX = origin.x + theme::sidebarWidth + 20.f;
    const float contentW = origin.x + size.x - 20.f - contentX;
    const float pageTop = bodyTop + 16.f;

    widgets::drawText(dl, theme::fontTitle, 21.f, ImVec2(contentX, pageTop), widgets::col(theme::text),
        kPages[page]);
    widgets::drawText(dl, theme::fontSmall, 15.f, ImVec2(contentX, pageTop + 27.f),
        widgets::col(theme::textDim), kHints[page]);

    const float childTop = pageTop + 52.f;
    const float childBottom = origin.y + size.y - 12.f;
    ImGui::SetCursorScreenPos(ImVec2(contentX, childTop));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.f, 6.f));
    ImGui::BeginChild("##page", ImVec2(contentW, childBottom - childTop - 32.f), false);
    {
        if (page == 0) {
            bool esp = app::gSet.esp.load();
            bool box = app::gSet.box.load();
            bool health = app::gSet.healthBar.load();
            bool distance = app::gSet.distance.load();
            bool snaplines = app::gSet.snaplines.load();
            bool team = app::gSet.teamCheck.load();

            widgets::Card card = widgets::beginCard("##elements", "elements", widgets::Icon::Eye,
                "per-player drawing");
            widgets::toggle("##esp", "ESP master", &esp);
            widgets::toggle("##box", "Boxes", &box);
            widgets::toggle("##health", "Health bars", &health);
            widgets::toggle("##distance", "Distance", &distance);
            widgets::toggle("##snaplines", "Snaplines", &snaplines);
            widgets::toggle("##team", "Team filter", &team);
            widgets::endCard(card);

            float maxDistance = app::gSet.maxDistance.load();
            widgets::Card limits = widgets::beginCard("##limits", "limits", widgets::Icon::Sliders);
            if (widgets::slider("##maxdist", "Max distance", &maxDistance, 0.f, 1000.f, "m", 0, 10.f))
                app::gSet.maxDistance = maxDistance;
            widgets::note("0 m draws every player the list holds");
            widgets::endCard(limits);

            app::gSet.esp = esp;
            app::gSet.box = box;
            app::gSet.healthBar = health;
            app::gSet.distance = distance;
            app::gSet.snaplines = snaplines;
            app::gSet.teamCheck = team;
        }

        if (page == 1) {
            static const char* kPresetNames[] = { "legit", "semi-rage", "rage" };
            int preset = host.preset();
            if (widgets::segment("##preset", kPresetNames, 3, &preset, contentW)) {
                host.applyPreset(preset);
                status = std::string("preset applied: ") + kPresetNames[preset];
            }
            if (host.preset() < 0) widgets::note("custom: the sliders match no preset");

            bool aim = app::gSet.aimbot.load();
            int method = app::gSet.aimMethod.load();
            float fov = app::gSet.aimFov.load();
            float smooth = app::gSet.aimSmooth.load();

            widgets::Card aimCard = widgets::beginCard("##aim", "aim", widgets::Icon::Crosshair);
            widgets::toggle("##aimbot", "Aimbot", &aim);
            widgets::combo("##method", "Method", &method, kMethods, 2);
            widgets::slider("##fov", "FOV", &fov, 10.f, 600.f, "px", 0, 1.f);
            widgets::slider("##smooth", "Smoothing", &smooth, 1.f, 30.f, nullptr, 1, 0.1f);
            widgets::endCard(aimCard);

            bool trigger = app::gSet.triggerbot.load();
            float radius = app::gSet.triggerRadius.load();
            int delay = app::gSet.triggerDelay.load();

            widgets::Card triggerCard = widgets::beginCard("##trigger", "trigger", widgets::Icon::Bolt);
            widgets::toggle("##triggerbot", "Triggerbot", &trigger);
            widgets::slider("##radius", "Pixel radius", &radius, 1.f, 40.f, "px", 1, 0.5f);
            widgets::sliderInt("##delay", "Delay", &delay, 0, 1000, "ms");
            widgets::endCard(triggerCard);

            app::gSet.aimbot = aim;
            app::gSet.aimMethod = method;
            app::gSet.aimFov = fov;
            app::gSet.aimSmooth = smooth;
            app::gSet.triggerbot = trigger;
            app::gSet.triggerRadius = radius;
            app::gSet.triggerDelay = delay;

            // The key chips live on the config page only; a second copy here
            // pushed the last row under the footer at 664 px.
        }

        if (page == 2) {
            bool radar = app::gSet.radar.load();
            bool cone = app::gSet.radarCone.load();
            float radarSize = app::gSet.radarSize.load();
            float range = app::gSet.radarRange.load();
            bool fovCircle = app::gSet.fovCircle.load();

            widgets::Card card = widgets::beginCard("##radar", "radar", widgets::Icon::Radar,
                "no camera needed");
            widgets::toggle("##radaron", "Radar", &radar);
            widgets::toggle("##cone", "View cone", &cone);
            widgets::slider("##rsize", "Size", &radarSize, 80.f, 360.f, "px", 0, 2.f);
            widgets::slider("##rrange", "Range", &range, 20.f, 400.f, "m", 0, 5.f);
            widgets::endCard(card);

            widgets::Card extras = widgets::beginCard("##extras", "world", widgets::Icon::Crosshair);
            widgets::toggle("##fovcircle", "FOV circle", &fovCircle);
            widgets::note("rotates with your own yaw, drawn from the player list alone");
            widgets::endCard(extras);

            app::gSet.radar = radar;
            app::gSet.radarCone = cone;
            app::gSet.radarSize = radarSize;
            app::gSet.radarRange = range;
            app::gSet.fovCircle = fovCircle;
        }

        if (page == 3) {
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (widgets::accentButton("##rescan", "Rescan", at, ImVec2(104.f, 30.f)))
                status = host.rescan();
            if (widgets::ghostButton("##restore", "Restore all", ImVec2(at.x + 112.f, at.y),
                    ImVec2(104.f, 30.f)))
                status = host.restoreAll();
            widgets::drawText(ImGui::GetWindowDrawList(), theme::fontSmall, 15.f,
                ImVec2(at.x, at.y + 38.f), widgets::col(theme::textDim),
                "byte verified before every write");
            ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + 58.f));

            widgets::Card card = widgets::beginCard("##patchlist", "patch table", widgets::Icon::Nut);
            if (host.patchCount() == 0) {
                widgets::note("no patches in offsets.json");
            }
            for (std::size_t i = 0; i < host.patchCount(); ++i) {
                const PatchRow patch = host.patch(i);
                ImGui::PushID(static_cast<int>(i));
                widgets::Row row = widgets::beginRow();
                widgets::label(row, patch.name.c_str(), !patch.canToggle);

                const char* stateText2 = patch.state == 2 ? "refused"
                    : patch.state == 1 ? "applied"
                                      : patch.status.c_str();
                const ImVec4 stateTint = patch.state == 2 ? theme::danger
                    : patch.state == 1 ? theme::success
                                       : theme::textDim;
                widgets::drawText(row.dl, theme::fontSmall, 15.f,
                    ImVec2(row.min.x + widgets::labelWidth, row.centerY - 8.f),
                    widgets::col(stateTint), stateText2);

                bool enabled = patch.enabled;
                if (widgets::toggleAt("##patch", row, &enabled))
                    status = host.togglePatch(i, enabled);
                ImGui::PopID();
            }
            widgets::endCard(card);
        }

        if (page == 4) {
            widgets::Card keysCard = widgets::beginCard("##bind", "keys", widgets::Icon::Sliders);
            if (widgets::keyChip("##menukey", "Menu key", keys::label(app::gSet.menuKey.load()),
                    host.captureSlot() == 0)) {
                host.startKeyCapture(0);
                status = "press a key for the menu";
            }
            if (widgets::keyChip("##aimkey2", "Aim key", keys::label(app::gSet.aimKey.load()),
                    host.captureSlot() == 1)) {
                host.startKeyCapture(1);
                status = "press a key for aim";
            }
            if (widgets::keyChip("##triggerkey2", "Trigger key", keys::label(app::gSet.triggerKey.load()),
                    host.captureSlot() == 2)) {
                host.startKeyCapture(2);
                status = "press a key for trigger";
            }
            widgets::note("click a chip, then press the key you want");
            widgets::endCard(keysCard);

            widgets::Card save = widgets::beginCard("##persist", "persistence", widgets::Icon::Info);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (widgets::accentButton("##save", "Save settings", at, ImVec2(132.f, 30.f)))
                status = host.save();
            widgets::drawText(ImGui::GetWindowDrawList(), theme::fontSmall, 15.f,
                ImVec2(at.x + 144.f, at.y + 8.f), widgets::col(theme::textDim), "writes settings.json");
            ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + 40.f));
            widgets::note("offsets.json stays untouched by a version jump");
            widgets::endCard(save);
        }

        if (page == 5) {
            widgets::Card card = widgets::beginCard("##state", "process", widgets::Icon::Info);
            char buffer[96]{};

            std::snprintf(buffer, sizeof(buffer), "%lu", host.pid());
            widgets::infoRow("pid", buffer, theme::text);

            widgets::infoRow("module", host.moduleName().c_str(), theme::text);

            std::snprintf(buffer, sizeof(buffer), "0x%llX",
                static_cast<unsigned long long>(host.base()));
            widgets::infoRow("base", buffer, theme::text);

            std::snprintf(buffer, sizeof(buffer), "0x%llX",
                static_cast<unsigned long long>(host.staticBlock()));
            widgets::infoRow("static block", buffer, theme::text);

            std::snprintf(buffer, sizeof(buffer), "0x%llX",
                static_cast<unsigned long long>(host.localPlayer()));
            widgets::infoRow("local player", buffer, theme::text);

            std::snprintf(buffer, sizeof(buffer), "%zu", host.playerCount());
            widgets::infoRow("players", buffer, host.playerCount() ? theme::live : theme::textDim);

            widgets::infoRow("camera", host.cameraMatrix() ? "matrix" : "transform fallback",
                host.cameraMatrix() ? theme::live : theme::warning);

            std::snprintf(buffer, sizeof(buffer), "0x%llX",
                static_cast<unsigned long long>(0));
            widgets::infoRow("aim target", buffer, theme::textDim);

            std::snprintf(buffer, sizeof(buffer), "%zu / %zu", host.appliedPatches(), host.patchCount());
            widgets::infoRow("patches", buffer, theme::text);

            std::snprintf(buffer, sizeof(buffer), "%.0f", io.Framerate);
            widgets::infoRow("fps", buffer, theme::text);
            widgets::endCard(card);

            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (widgets::ghostButton("##quit", "Quit overlay", at, ImVec2(120.f, 30.f))) host.quit();
            ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + 38.f));
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);

    // Bottom line: the status of the last action on the left, the current keys on
    // the right. One of them is always there, so the page never ends in dead space.
    {
        char hints[96]{};
        std::snprintf(hints, sizeof(hints), "%s menu   %s aim   %s trigger",
            keys::label(app::gSet.menuKey.load()), keys::label(app::gSet.aimKey.load()),
            keys::label(app::gSet.triggerKey.load()));
        const float hintsWidth = widgets::textWidth(theme::fontSmall, 15.f, hints);
        widgets::drawText(dl, theme::fontSmall, 15.f,
            ImVec2(origin.x + size.x - 20.f - hintsWidth, childBottom - 20.f),
            widgets::col(theme::textDim), hints);
    }
    // The toast sits one line above the key hints so a long status and the key
    // list can never collide.
    ImGui::SetCursorScreenPos(ImVec2(contentX, childBottom - 60.f));
    widgets::toast(toastState, status.c_str());

    ImGui::End();
    ImGui::PopStyleVar();
}

} // namespace menu
