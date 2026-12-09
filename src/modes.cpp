#include "app.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace app {

void printState(const State& st)
{
    std::printf("[state] local 0x%llX list %s 0x%llX size %d players %zu roots %zu\n",
        static_cast<unsigned long long>(st.me), st.listOk ? "ok" : "unreadable",
        static_cast<unsigned long long>(st.listPtr), st.listSize, st.players.size(), st.roots);
    const char* aim = "none";
    if (st.camera.valid)
        aim = st.camera.source == 1 ? "matrix" : st.camera.source == 3 ? "movement" : "transform";
    std::printf("[state] camera origin %.2f %.2f %.2f yaw %.1f pitch %.1f valid %d aim %s\n",
        st.camera.origin.x, st.camera.origin.y, st.camera.origin.z,
        st.camera.yaw, st.camera.pitch, st.camera.valid ? 1 : 0, aim);

    for (size_t i = 0; i < st.players.size() && i < 16; ++i) {
        const auto& p = st.players[i];
        std::printf("[state] #%zu root 0x%llX hp %.0f team %d dist %.1f head %.2f %.2f %.2f pos %s\n",
            i, static_cast<unsigned long long>(p.root), p.health, p.team, p.distance,
            p.head.x, p.head.y, p.head.z,
            p.source == 1 ? "field" : p.source == 2 ? "hierarchy" : "transform");
    }
}

namespace {

void dumpObject(wraith::Process& process, wraith::Game& game, const char* label,
    uintptr_t object, size_t bytes)
{
    if (!object) {
        std::printf("\n[classes] %s: null\n", label);
        return;
    }

    std::printf("\n[classes] %s 0x%llX   (object bytes, non-null slots only)\n",
        label, static_cast<unsigned long long>(object));

    for (size_t off = 0; off + 8 <= bytes; off += 8) {
        uint64_t raw = 0;
        if (!process.read(object + off, &raw, sizeof(raw))) {
            std::printf("  0x%03zX  <unreadable>\n", off);
            break;
        }
        if (raw == 0) continue;

        const uintptr_t value = static_cast<uintptr_t>(raw);
        if (!wraith::Process::plausible(value)) {
            // Not pointer shaped: show both 32-bit halves, they are usually the
            // real fields (ints, floats, bools) packed in a qword.
            const int32_t lo = static_cast<int32_t>(raw & 0xFFFFFFFFu);
            const int32_t hi = static_cast<int32_t>(raw >> 32);
            float loF = 0.f, hiF = 0.f;
            std::memcpy(&loF, &lo, sizeof(loF));
            std::memcpy(&hiF, &hi, sizeof(hiF));
            std::printf("  0x%03zX  0x%012llX  int %d/%d  float %.3f/%.3f\n", off,
                static_cast<unsigned long long>(raw), lo, hi, loF, hiF);
            continue;
        }

        const auto kind = game.classify(value);
        const bool transform = kind == wraith::Game::SlotKind::GameObject
            && game.looksLikeTransform(value);
        std::printf("  0x%03zX  0x%012llX  %-7s%s\n", off,
            static_cast<unsigned long long>(raw), wraith::Game::kindName(kind),
            transform ? "  <- transform" : "");
    }
}

void dumpFloatCandidates(wraith::Process& process, uintptr_t object, size_t bytes,
    float low, float high, const char* label)
{
    if (!object) return;
    std::printf("\n[classes] %s: floats in [%.0f, %.0f]\n", label, low, high);

    for (size_t off = 0x10; off + 4 <= bytes; off += 4) {
        float value = 0.f;
        if (!process.read(object + off, &value, sizeof(value))) break;
        if (!std::isfinite(value) || value < low || value > high) continue;
        if (std::fabs(value) < 0.001f) continue; // padding zeros are noise
        std::printf("  0x%03zX  %.3f\n", off, value);
    }
}

void reportTransform(wraith::Process& process, wraith::Game& game, const char* label,
    uintptr_t owner, uint32_t fieldOffset)
{
    if (!owner) {
        std::printf("[classes] %s: no owner\n", label);
        return;
    }

    const uintptr_t transform = process.readOr<uintptr_t>(owner + fieldOffset, 0);
    if (!transform) {
        std::printf("[classes] %s: field 0x%X is null\n", label, fieldOffset);
        return;
    }

    wraith::TransformLayout layout{};
    if (!game.detectTransformLayout(transform, &layout)) {
        std::printf("[classes] %s: 0x%llX does not look like a Transform\n",
            label, static_cast<unsigned long long>(transform));
        return;
    }

    const auto& cfg = game.offsets();
    const bool matches = layout.rotation == cfg.trsRotation
        && layout.position == cfg.trsPosition
        && layout.scale == cfg.trsScale
        && layout.father == cfg.trsFather;

    std::printf("[classes] %s: transform 0x%llX rotation 0x%X position 0x%X scale 0x%X father 0x%X (%s)\n",
        label, static_cast<unsigned long long>(transform),
        layout.rotation, layout.position, layout.scale, layout.father,
        matches ? "matches offsets.json" : "DIFFERS from offsets.json");
}

} // namespace

void dumpClasses(wraith::Process& process, wraith::Game& game, const State& st)
{
    const auto& cfg = game.offsets();

    dumpObject(process, game, "PlayerRoot static block", game.staticBlock(), 0x40);
    dumpObject(process, game, "local player", st.me, 0x200);

    uintptr_t other = 0;
    for (const auto& p : st.players) {
        if (p.root != st.me && p.root) { other = p.root; break; }
    }
    if (other) dumpObject(process, game, "remote player", other, 0x200);

    std::printf("\n[classes] transform layout probe\n");
    reportTransform(process, game, "local head hitbox", st.me, cfg.headHitbox);
    reportTransform(process, game, "local body hitbox", st.me, cfg.bodyHitbox);
    if (other) reportTransform(process, game, "remote head hitbox", other, cfg.headHitbox);

    std::printf("\n[classes] note: outside a match the \"local player\" is a profile object,\n");
    std::printf("[classes]       so transform fields read null and the offsets only align in-game.\n");

    dumpFloatCandidates(process, st.me, 0x300, 1.f, 150.f, "possible health floats on local player");
    dumpFloatCandidates(process, st.me, 0x300, -1.f, 1.f, "possible rotation/aim floats (-1..1)");

    wraith::TransformLayout layout{};
    const uintptr_t headTransform = st.me ? process.readOr<uintptr_t>(st.me + cfg.headHitbox, 0) : 0;
    if (headTransform && game.detectTransformLayout(headTransform, &layout)) {
        std::printf("\n[classes] suggested offsets.json snippet\n");
        std::printf("  \"transform\": {\n"
                    "    \"local_rotation\": %u,\n"
                    "    \"local_position\": %u,\n"
                    "    \"local_scale\": %u,\n"
                    "    \"father\": %u\n"
                    "  }\n",
            layout.rotation, layout.position, layout.scale, layout.father);
    } else {
        std::printf("\n[classes] no transform layout detected - no offset suggestion written\n");
    }
}

void printPatchTable()
{
    std::printf("\n[patches] %zu entries\n", gPatches.size());
    for (const auto& p : gPatches) {
        std::printf("  %-22s rva 0x%08llX  matches %zu  %s\n", p.name.c_str(),
            static_cast<unsigned long long>(p.rva), p.matches, p.status.c_str());
        if (!p.note.empty()) std::printf("  %-22s note: %s\n", "", p.note.c_str());

        // Ambiguous signatures still name their candidates so a fresh window
        // can be built by hand.
        if (p.matches > 1) {
            std::printf("  %-22s candidates:", "");
            const size_t shown = p.hits.size() < 6 ? p.hits.size() : 6;
            for (size_t i = 0; i < shown; ++i)
                std::printf(" 0x%llX", static_cast<unsigned long long>(p.hits[i]));
            if (p.hits.size() > shown) std::printf(" ...");
            std::printf("\n");
        }
    }
}

void printCalibration(const wraith::Calibration& cal, const wraith::Offsets& cfg)
{
    std::printf("\n[calibrate] mob view: %s 0x%llX (field 0x%X)\n",
        cal.mobView ? "found" : "missing",
        static_cast<unsigned long long>(cal.mobViewPtr), cfg.mobView);

    if (cal.transform) {
        const bool matches = cal.layout.rotation == cfg.trsRotation
            && cal.layout.position == cfg.trsPosition
            && cal.layout.scale == cfg.trsScale
            && cal.layout.father == cfg.trsFather;
        std::printf("[calibrate] transform: rotation 0x%X position 0x%X scale 0x%X father 0x%X (%s)\n",
            cal.layout.rotation, cal.layout.position, cal.layout.scale, cal.layout.father,
            matches ? "matches offsets.json" : "DIFFERS - run with --write");
    } else {
        std::printf("[calibrate] transform: no transform recognised (join a match first)\n");
    }

    if (cal.health)
        std::printf("[calibrate] health: PlayerRoot+0x%X -> +0x%X = %.1f\n",
            cal.healthField, cal.healthValueOffset, cal.healthSample);
    else
        std::printf("[calibrate] health: not found\n");

    if (cal.team) {
        std::printf("[calibrate] team: 0x%X sample", cal.teamOffset);
        for (const auto& [offset, value] : cal.teamSample) {
            (void)offset;
            std::printf(" %d", value);
        }
        std::printf("\n");
    } else {
        std::printf("[calibrate] team: not found (needs at least two players)\n");
    }

    if (cal.camera)
        std::printf("[calibrate] camera: controller+0x%X -> 0x%llX, view matrix +0x%X, origin %.1f %.1f %.1f\n",
            cal.cameraObjectField, static_cast<unsigned long long>(cal.cameraPtr),
            cal.cameraMatrix, cal.cameraOrigin.x, cal.cameraOrigin.y, cal.cameraOrigin.z);
    else
        std::printf("[calibrate] camera: matrix not found, ESP keeps the head-rotation fallback\n");

    std::printf("\n[calibrate] offsets.json block\n");
    if (cal.transform)
        std::printf("  \"transform\": { \"local_rotation\": %u, \"local_position\": %u, \"local_scale\": %u, \"father\": %u },\n",
            cal.layout.rotation, cal.layout.position, cal.layout.scale, cal.layout.father);
    if (cal.health)
        std::printf("  \"player\": { \"player_health\": %u, \"health_value\": %u },\n",
            cal.healthField, cal.healthValueOffset);
    if (cal.team)
        std::printf("  \"player\": { \"team_id\": %u },\n", cal.teamOffset);
    if (cal.camera)
        std::printf("  \"camera\": { \"controller_field\": %u, \"object_field\": %u, \"view_matrix\": %u }\n",
            cal.cameraControllerField, cal.cameraObjectField, cal.cameraMatrix);
}

bool writeCalibration(const std::string& path, const wraith::Calibration& cal)
{
    std::ifstream in(path);
    if (!in) return false;
    nlohmann::json j;
    try {
        in >> j;
    } catch (const std::exception&) {
        return false;
    }
    in.close();

    if (cal.transform) {
        j["transform"]["local_rotation"] = cal.layout.rotation;
        j["transform"]["local_position"] = cal.layout.position;
        j["transform"]["local_scale"] = cal.layout.scale;
        j["transform"]["father"] = cal.layout.father;
    }
    if (cal.health) {
        j["player"]["player_health"] = cal.healthField;
        j["player"]["health_value"] = cal.healthValueOffset;
    }
    if (cal.team) j["player"]["team_id"] = cal.teamOffset;
    if (cal.camera) {
        j["camera"]["controller_field"] = cal.cameraControllerField;
        j["camera"]["object_field"] = cal.cameraObjectField;
        j["camera"]["view_matrix"] = cal.cameraMatrix;
    }

    std::ofstream out(path);
    if (!out) return false;
    out << j.dump(2);
    return true;
}

// Grows an ambiguous hit into a window that matches exactly once, printed ready
// to paste. Which candidate is the right instruction still needs a live test.
void printWidened(const std::vector<uint8_t>& image, const Patch& patch)
{
    if (patch.hits.empty() || patch.hits.size() > 16) return;
    const size_t limit = patch.hits.size() < 3 ? patch.hits.size() : 3;

    for (size_t i = 0; i < limit; ++i) {
        const size_t hit = patch.hits[i];
        for (size_t len : { size_t{ 32 }, size_t{ 48 } }) {
            const size_t start = hit > 8 ? hit - 8 : 0;
            if (start + len > image.size()) break;

            std::string signature;
            char byte[4]{};
            for (size_t k = 0; k < len; ++k) {
                std::snprintf(byte, sizeof(byte), "%02X ", image[start + k]);
                signature += byte;
            }

            const auto found = wraith::findPattern(image, signature);
            if (found.size() != 1) continue;

            std::printf("      hit 0x%llX -> unique %zu-byte window:\n        \"%s\"\n",
                static_cast<unsigned long long>(hit), len, signature.c_str());
            break;
        }
    }
}

void printUsage()
{
    std::printf("combat-wraith [mode] [options]\n");
    std::printf("  --help, -h      print this usage and exit\n");
    std::printf("  --version       print the packaged version and exit\n");
    std::printf("  --verify        check every chain and exit\n");
    std::printf("  --dump          print the player list once\n");
    std::printf("  --dump-classes  walk reachable IL2CPP objects and report real offsets\n");
    std::printf("  --prepare       wait for a match, dump classes, calibrate and write offsets.json\n");
    std::printf("  --calibrate     solve transform / health / team / camera offsets live\n");
    std::printf("  --scan-patches  resolve the patch table and widen ambiguous signatures\n");
    std::printf("  --trace <secs>  record players, camera and transform per frame to --out\n");
    std::printf("  --out <path>    with --trace: destination file (default trace.json)\n");
    std::printf("  --wait          wait for a match: with --trace, --verify, --dump or --calibrate\n");
    std::printf("  --write         with --calibrate: persist the result into offsets.json\n");
    std::printf("  --menu          open the overlay with the menu visible\n"
        "  --preview       open the menu in a plain window, with no game\n"
        "  --test-overlay  draw the overlay over a plain full-screen test window\n");
    std::printf("  --capturable    let a screen recorder capture the overlay\n");
    std::printf("  --solid         draw an opaque overlay background\n");
    std::printf("  --shot <path>   render the menu offscreen to a PNG, no game needed\n");
    std::printf("  --page <0-5>    with --shot: which menu page to render\n");
    std::printf("  (no mode)       overlay + menu\n");
}

} // namespace app
