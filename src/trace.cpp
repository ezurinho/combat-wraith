#include "app.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <thread>

namespace app {

namespace {

// Hard ceilings: a corrupted player list must never turn a trace into a hang
// or a multi-gigabyte file.
constexpr size_t kMaxFrames = 20000;
constexpr size_t kMaxPlayersPerFrame = 32;
constexpr size_t kMaxTransformProbes = 4;
constexpr int kFrameIntervalMs = 16;
constexpr int kWaitPollMs = 500;
constexpr double kMatchWaitSeconds = 1800.0;

std::string hex(uintptr_t value)
{
    char buffer[32]{};
    std::snprintf(buffer, sizeof(buffer), "0x%llX", static_cast<unsigned long long>(value));
    return buffer;
}

std::string capturedAt()
{
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
    if (localtime_s(&parts, &now) != 0) return "unknown";
    char buffer[32]{};
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &parts) == 0) return "unknown";
    return buffer;
}

float round3(double value)
{
    return static_cast<float>(std::round(value * 1000.0) / 1000.0);
}

nlohmann::json vecJson(const wraith::Vec3& v)
{
    return nlohmann::json::array({ round3(v.x), round3(v.y), round3(v.z) });
}

nlohmann::json quatJson(const wraith::Quat& q)
{
    return nlohmann::json::array({ round3(q.x), round3(q.y), round3(q.z), round3(q.w) });
}

nlohmann::json cameraJson(const wraith::Camera& cam, const char* source)
{
    return {
        { "source", source },
        { "valid", cam.valid },
        { "has_basis", cam.hasBasis },
        { "origin", vecJson(cam.origin) },
        { "yaw", round3(cam.yaw) },
        { "pitch", round3(cam.pitch) },
        { "fov_y", round3(cam.fovY) },
        { "forward", vecJson(cam.forward) },
        { "right", vecJson(cam.right) },
        { "up", vecJson(cam.up) }
    };
}

// The layout is detected per transform, not taken from offsets.json, so a trace
// captured before calibration still carries usable numbers.
nlohmann::json transformJson(wraith::Process& process, wraith::Game& game, uintptr_t transform)
{
    nlohmann::json out;
    out["ptr"] = hex(transform);
    if (!wraith::Process::plausible(transform)) {
        out["state"] = "null";
        return out;
    }

    wraith::TransformLayout layout{};
    if (!game.detectTransformLayout(transform, &layout)) {
        out["state"] = "not_a_transform";
        return out;
    }

    out["state"] = "transform";
    out["layout"] = {
        { "rotation", layout.rotation },
        { "position", layout.position },
        { "scale", layout.scale },
        { "father", layout.father }
    };

    float pos[3]{};
    if (process.read(transform + layout.position, pos, sizeof(pos)))
        out["local_position"] = nlohmann::json::array({ round3(pos[0]), round3(pos[1]), round3(pos[2]) });

    float scale[3]{};
    if (process.read(transform + layout.scale, scale, sizeof(scale)))
        out["local_scale"] = nlohmann::json::array({ round3(scale[0]), round3(scale[1]), round3(scale[2]) });

    wraith::Quat rot{};
    if (process.read(transform + layout.rotation, &rot, sizeof(rot))) out["local_rotation"] = quatJson(rot);

    uintptr_t father = 0;
    if (process.read(transform + layout.father, &father, sizeof(father))) out["father"] = hex(father);
    return out;
}

nlohmann::json playerJson(wraith::Process& process, const wraith::Player& p, const wraith::Offsets& cfg)
{
    nlohmann::json j;
    j["root"] = hex(p.root);
    j["head"] = vecJson(p.head);
    j["body"] = vecJson(p.body);
    j["health"] = round3(p.health);
    j["team"] = p.team;
    j["distance"] = round3(p.distance);
    j["has_head"] = p.hasHead;
    j["has_body"] = p.hasBody;

    const uintptr_t mob = process.readOr<uintptr_t>(p.root + cfg.mobView, 0);
    j["mob_view"] = hex(mob);
    if (wraith::Process::plausible(mob)) {
        j["mob_head"] = hex(process.readOr<uintptr_t>(mob + cfg.mobHead, 0));
        j["mob_chest"] = hex(process.readOr<uintptr_t>(mob + cfg.mobChest, 0));
    }
    j["head_hitbox"] = hex(process.readOr<uintptr_t>(p.root + cfg.headHitbox, 0));
    j["body_hitbox"] = hex(process.readOr<uintptr_t>(p.root + cfg.bodyHitbox, 0));

    const uintptr_t healthObject = process.readOr<uintptr_t>(p.root + cfg.playerHealth, 0);
    j["health_object"] = hex(healthObject);
    if (wraith::Process::plausible(healthObject))
        j["health_value"] = round3(process.readOr<float>(healthObject + cfg.healthValue, -1.f));

    return j;
}

nlohmann::json offsetsJson(const wraith::Offsets& cfg)
{
    return {
        { "mob_view", cfg.mobView },
        { "mob_head", cfg.mobHead },
        { "mob_chest", cfg.mobChest },
        { "head_hitbox", cfg.headHitbox },
        { "body_hitbox", cfg.bodyHitbox },
        { "player_health", cfg.playerHealth },
        { "health_value", cfg.healthValue },
        { "team_id", cfg.teamId },
        { "trs_rotation", cfg.trsRotation },
        { "trs_position", cfg.trsPosition },
        { "trs_scale", cfg.trsScale },
        { "trs_father", cfg.trsFather },
        { "camera_controller", cfg.cameraController },
        { "camera_object", cfg.cameraObject },
        { "camera_matrix", cfg.cameraMatrix },
        { "vertical_fov", cfg.verticalFov },
        { "eye_height", cfg.eyeHeight }
    };
}

} // namespace

bool runTrace(wraith::Process& process, wraith::Game& game, double seconds,
    const std::string& outPath, bool waitForMatch)
{
    if (!(seconds >= 1.0 && seconds <= 3600.0)) {
        std::printf("[trace] duration must be between 1 and 3600 seconds\n");
        return false;
    }

    double waited = 0.0;
    if (waitForMatch) {
        const auto waitStart = std::chrono::steady_clock::now();
        std::printf("[trace] waiting for a match (up to %.0fs)...\n", kMatchWaitSeconds);
        int announcedWait = -1;
        for (;;) {
            const State probe = readState(game);
            if (matchVisible(probe.players.size(), probe.roots)) break;

            waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - waitStart).count();
            if (waited >= kMatchWaitSeconds) {
                std::printf("[trace] no match appeared in %.0fs, nothing recorded\n", waited);
                return false;
            }
            // The poll runs twice a second; announce each ten-second mark once.
            const int slot = static_cast<int>(waited / 10.0);
            if (slot > 0 && slot != announcedWait) {
                announcedWait = slot;
                std::fprintf(stderr, "[trace] still waiting %.0fs\n", waited);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(kWaitPollMs));
        }
        std::printf("[trace] match detected after %.1fs, recording\n", waited);
    }

    std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::printf("[trace] cannot open %s for writing\n", outPath.c_str());
        return false;
    }

    const wraith::Offsets& cfg = game.offsets();
    const auto started = std::chrono::steady_clock::now();

    out << "{\n";
    out << "  \"schema\": 1,\n";
    out << "  \"captured\": " << nlohmann::json(capturedAt()).dump() << ",\n";
    out << "  \"requested_seconds\": " << seconds << ",\n";
    out << "  \"frame_interval_ms\": " << kFrameIntervalMs << ",\n";
    out << "  \"pid\": " << process.pid() << ",\n";
    out << "  \"module\": " << nlohmann::json(cfg.module).dump() << ",\n";
    out << "  \"base\": \"" << hex(process.base()) << "\",\n";
    out << "  \"image_size\": " << process.size() << ",\n";
    out << "  \"static_block\": \"" << hex(game.staticBlock()) << "\",\n";
    out << "  \"waited_seconds\": " << round3(waited) << ",\n";
    out << "  \"offsets\": " << offsetsJson(cfg).dump() << ",\n";
    out << "  \"frames\": [\n";

    size_t frames = 0;
    size_t framesWithPlayers = 0;
    size_t framesWithCamera = 0;
    size_t maxPlayers = 0;
    double playerSum = 0.0;
    double elapsed = 0.0;
    bool writeFailed = false;
    bool firstFrame = true;

    while (frames < kMaxFrames) {
        const auto tick = std::chrono::steady_clock::now();
        elapsed = std::chrono::duration<double>(tick - started).count();
        if (elapsed >= seconds) break;

        State st = readState(game);

        wraith::Camera matrixCam{};
        const bool matrixOk = game.cameraBasis(matrixCam);
        const wraith::Camera& cam = matrixOk ? matrixCam : st.camera;

        nlohmann::json frame;
        frame["t"] = round3(elapsed);
        frame["local"] = hex(st.me);
        frame["list_ok"] = st.listOk;
        frame["player_count"] = st.players.size();
        frame["camera"] = cameraJson(cam, matrixOk ? "matrix" : "fallback");

        nlohmann::json players = nlohmann::json::array();
        for (size_t i = 0; i < st.players.size() && i < kMaxPlayersPerFrame; ++i)
            players.push_back(playerJson(process, st.players[i], cfg));
        frame["players"] = std::move(players);

        nlohmann::json local;
        const uintptr_t mob = st.me ? process.readOr<uintptr_t>(st.me + cfg.mobView, 0) : 0;
        local["mob_view"] = hex(mob);
        local["head"] = transformJson(process, game,
            st.me ? process.readOr<uintptr_t>(st.me + cfg.headHitbox, 0) : 0);
        local["body"] = transformJson(process, game,
            st.me ? process.readOr<uintptr_t>(st.me + cfg.bodyHitbox, 0) : 0);
        frame["local_transform"] = std::move(local);

        nlohmann::json probes = nlohmann::json::array();
        for (size_t i = 0; i < st.players.size() && i < kMaxTransformProbes; ++i) {
            const auto& p = st.players[i];
            if (p.root == st.me) continue;
            nlohmann::json probe;
            probe["root"] = hex(p.root);
            const uintptr_t otherMob = process.readOr<uintptr_t>(p.root + cfg.mobView, 0);
            probe["mob_view"] = hex(otherMob);
            probe["head"] = transformJson(process, game,
                wraith::Process::plausible(otherMob)
                    ? process.readOr<uintptr_t>(otherMob + cfg.mobHead, 0)
                    : process.readOr<uintptr_t>(p.root + cfg.headHitbox, 0));
            probes.push_back(std::move(probe));
        }
        frame["transform_probes"] = std::move(probes);

        if (!firstFrame) out << ",\n";
        firstFrame = false;
        out << "    " << frame.dump();
        if (!out.good()) {
            writeFailed = true;
            break;
        }

        ++frames;
        if (!st.players.empty()) ++framesWithPlayers;
        if (cam.valid) ++framesWithCamera;
        if (st.players.size() > maxPlayers) maxPlayers = st.players.size();
        playerSum += static_cast<double>(st.players.size());

        if (frames % 62 == 0)
            std::fprintf(stderr, "[trace] %.1fs frames=%zu players=%zu\n", elapsed, frames,
                st.players.size());

        std::this_thread::sleep_for(std::chrono::milliseconds(kFrameIntervalMs));
    }

    const nlohmann::json summary = {
        { "frames", frames },
        { "seconds", round3(elapsed) },
        { "frames_with_players", framesWithPlayers },
        { "frames_with_camera", framesWithCamera },
        { "max_players", maxPlayers },
        { "mean_players", frames ? round3(playerSum / static_cast<double>(frames)) : 0.f },
        { "complete", !writeFailed },
        { "capped", frames >= kMaxFrames }
    };

    out << "\n  ],\n";
    out << "  \"summary\": " << summary.dump() << "\n";
    out << "}\n";
    out.flush();

    if (!out.good() || writeFailed) {
        std::printf("[trace] write failed at frame %zu, file truncated\n", frames);
        return false;
    }

    std::printf("[trace] wrote %zu frames in %.1fs to %s\n", frames, elapsed, outPath.c_str());
    std::printf("[trace] frames with players %zu, with camera %zu, max players %zu\n",
        framesWithPlayers, framesWithCamera, maxPlayers);
    if (framesWithPlayers == 0)
        std::printf("[trace] no players were visible: start a match and run it again\n");
    if (frames >= kMaxFrames)
        std::printf("[trace] frame ceiling hit, trace shortened\n");

    return frames > 0;
}

} // namespace app
