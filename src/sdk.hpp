#pragma once

#include "memory.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace wraith {

struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f;
};

inline Vec3 operator+(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator*(const Vec3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b)
{
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(const Vec3& v)
{
    const float len = length(v);
    return len > 1e-6f ? v * (1.f / len) : Vec3{};
}
inline bool finite(const Vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// ---- pure predicates shared by detection and tests -------------------------

inline bool isUnitQuat(const float q[4], float tolerance = 0.05f)
{
    const float mag = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    return std::isfinite(mag) && std::fabs(mag - 1.f) <= tolerance;
}

inline bool isSaneScale(const float scale[3])
{
    for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(scale[i]) || scale[i] < 0.001f || scale[i] > 1000.f) return false;
    }
    return true;
}

inline bool isOrthonormalBasis(const Vec3& r, const Vec3& u, const Vec3& f, float tolerance = 0.02f)
{
    if (!finite(r) || !finite(u) || !finite(f)) return false;
    if (std::fabs(length(r) - 1.f) > tolerance) return false;
    if (std::fabs(length(u) - 1.f) > tolerance) return false;
    if (std::fabs(length(f) - 1.f) > tolerance) return false;
    if (std::fabs(dot(r, u)) > tolerance) return false;
    if (std::fabs(dot(r, f)) > tolerance) return false;
    if (std::fabs(dot(u, f)) > tolerance) return false;
    return true;
}

// A camera sits near the player it is following; anything else is a false
// positive from an unrelated 4x4 in memory.
inline bool plausibleCameraOrigin(const Vec3& origin, const Vec3& reference, float maxRange = 200.f)
{
    if (!finite(origin) || !finite(reference)) return false;
    const float distance = length(origin - reference);
    return distance > 0.05f && distance <= maxRange;
}

struct Quat {
    float x = 0.f, y = 0.f, z = 0.f, w = 1.f;
};

inline Vec3 rotate(const Quat& q, const Vec3& v)
{
    const Vec3 u{ q.x, q.y, q.z };
    const Vec3 t = cross(u, v) * 2.f;
    return v + t * q.w + cross(u, t);
}

// A camera is either matrix-backed (rows of a Unity world-to-camera matrix) or
// angle-backed (yaw/pitch derived from a transform), never both.
struct Camera {
    Vec3 origin{};
    Vec3 right{ 1.f, 0.f, 0.f };
    Vec3 up{ 0.f, 1.f, 0.f };
    Vec3 forward{ 0.f, 0.f, 1.f };
    float yaw = 0.f;
    float pitch = 0.f;
    float fovY = 60.f;
    int width = 0;
    int height = 0;
    bool hasBasis = false;
    bool valid = false;
    int source = 0; // 1 matrix, 2 transform, 3 PlayerMovement angles
};

inline Vec3 forwardOf(float yawDeg, float pitchDeg)
{
    const float yaw = yawDeg * 3.14159265f / 180.f;
    const float pitch = pitchDeg * 3.14159265f / 180.f;
    const float cp = std::cos(pitch);
    return { std::sin(yaw) * cp, -std::sin(pitch), std::cos(yaw) * cp };
}

inline void ensureBasis(Camera& cam)
{
    if (cam.hasBasis) return;
    cam.forward = forwardOf(cam.yaw, cam.pitch);
    const float yawRad = cam.yaw * 3.14159265f / 180.f;
    cam.right = { std::cos(yawRad), 0.f, -std::sin(yawRad) };
    cam.up = cross(cam.forward, cam.right);
    cam.hasBasis = true;
}

inline bool worldToScreen(const Camera& cam, const Vec3& world, float& sx, float& sy)
{
    if (!cam.valid || cam.width <= 0 || cam.height <= 0) return false;

    const Vec3 rel = world - cam.origin;
    const float z = dot(rel, cam.forward);
    if (z <= 0.05f) return false;

    const float tanHalf = std::tan(cam.fovY * 0.5f * 3.14159265f / 180.f);
    const float aspect = static_cast<float>(cam.width) / static_cast<float>(cam.height);

    const float ndcX = dot(rel, cam.right) / (z * tanHalf * aspect);
    const float ndcY = dot(rel, cam.up) / (z * tanHalf);

    sx = (0.5f + ndcX * 0.5f) * static_cast<float>(cam.width);
    sy = (0.5f - ndcY * 0.5f) * static_cast<float>(cam.height);
    return std::isfinite(sx) && std::isfinite(sy);
}

// Camera position from a world-to-camera matrix: C = -(t.x*R0 + t.y*R1 + t.z*R2).
inline Vec3 cameraOriginFromRows(const float rows[12])
{
    const Vec3 r{ rows[0], rows[1], rows[2] };
    const Vec3 u{ rows[4], rows[5], rows[6] };
    const Vec3 f{ rows[8], rows[9], rows[10] };
    return (r * rows[3] + u * rows[7] + f * rows[11]) * -1.f;
}

struct TransformLayout {
    uint32_t rotation = 0;
    uint32_t position = 0;
    uint32_t scale = 0;
    uint32_t father = 0;
    uintptr_t fatherPtr = 0;
};

struct Player {
    uintptr_t root = 0;
    Vec3 head{};
    Vec3 body{};
    float health = 0.f;
    int team = 0;
    float distance = 0.f;
    bool hasHead = false;
    bool hasBody = false;
    int source = 0; // 0 transform, 1 PlayerRoot+0x110 field
    int bodySource = 0; // the body's route: `source` describes the head
};

// A player's team comes from the same list that is drawn: the team filter
// and the tracer need the same value, and nobody passes it by hand.
inline int teamOf(const std::vector<Player>& players, uintptr_t root)
{
    for (const auto& p : players) {
        if (p.root == root) return p.team;
    }
    return 0;
}

struct Calibration {
    bool mobView = false;
    uintptr_t mobViewPtr = 0;
    bool transform = false;
    TransformLayout layout{};
    bool health = false;
    uint32_t healthField = 0;
    uint32_t healthValueOffset = 0;
    float healthSample = 0.f;
    bool team = false;
    uint32_t teamOffset = 0;
    std::vector<std::pair<int, int>> teamSample; // offset, value
    bool camera = false;
    uint32_t cameraControllerField = 0;
    uint32_t cameraObjectField = 0;
    uint32_t cameraMatrix = 0;
    uintptr_t cameraPtr = 0;
    Vec3 cameraOrigin{};
};

struct Offsets {
    std::string module = "GameAssembly.dll";

    // IL2CPP object model
    uint32_t listItems = 0x10;
    uint32_t listSize = 0x18;
    uint32_t arrayLength = 0x18;
    uint32_t arrayData = 0x20;

    // UnityEngine.Transform (scrambled by the client's protection, calibrate first)
    uint32_t trsRotation = 0x40;
    uint32_t trsPosition = 0x50;
    uint32_t trsScale = 0x5C;
    uint32_t trsFather = 0x70;
    int trsMaxDepth = 64;

    // PlayerRoot
    uintptr_t rootStaticRva = 0;
    uint32_t myPlayer = 0x8;
    uint32_t allPlayers = 0x18;
    uint32_t headHitbox = 0x58;
    uint32_t bodyHitbox = 0x50;
    uint32_t health = 0xB8;
    uint32_t teamId = 0xE0;
    uint32_t maxPlayers = 64;

    // PlayerMobView chain (preferred when it resolves)
    uint32_t mobView = 0x58;
    uint32_t mobHead = 0x40;
    uint32_t mobChest = 0x58;

    // Transform-free fallbacks, straight from the 21934483 dump:
    // PlayerRoot+0x110 (_lastMyPositionSpectatorHeard) and PlayerMovement.
    uint32_t positionField = 0;
    uint32_t playerMovement = 0xB0;
    uint32_t movementPitch = 0x60;
    uint32_t movementHead = 0x70;

    // PlayerRoot+0xB8 is a PlayerHealth*, and health lives inside it
    uint32_t playerHealth = 0xB8;
    uint32_t healthValue = 0;

    // Camera
    bool cameraHeadOrigin = true;
    float eyeHeight = 0.06f;
    float verticalFov = 60.f;
    uint32_t cameraController = 0x48;
    uint32_t cameraObject = 0;
    uint32_t cameraMatrix = 0;
    std::vector<uint32_t> yawChain;
    std::vector<uint32_t> pitchChain;
    std::vector<uint32_t> writeYawChain;
    std::vector<uint32_t> writePitchChain;

    static uint32_t u32(const nlohmann::json& j, const char* key, uint32_t fallback)
    {
        if (!j.contains(key) || !j[key].is_number()) return fallback;
        const auto value = j[key].get<int64_t>();
        return value < 0 ? fallback : static_cast<uint32_t>(value);
    }

    static std::vector<uint32_t> chain(const nlohmann::json& j, const char* key)
    {
        std::vector<uint32_t> out;
        if (!j.contains(key) || !j[key].is_array()) return out;
        for (const auto& v : j[key]) out.push_back(v.get<uint32_t>());
        return out;
    }

    // Parses an offsets document that is already in memory. The built-in copy
    // and offsets.json / offsets.default.json all go through this one parser.
    bool loadFromString(const std::string& text, std::string& error)
    {
        nlohmann::json j;
        try {
            j = nlohmann::json::parse(text);
        } catch (const std::exception& e) {
            error = std::string("bad json: ") + e.what();
            return false;
        }

        if (j.contains("meta") && j["meta"].contains("module"))
            module = j["meta"]["module"].get<std::string>();

        if (j.contains("il2cpp")) {
            const auto& n = j["il2cpp"];
            listItems = u32(n, "list_items", listItems);
            listSize = u32(n, "list_size", listSize);
            arrayLength = u32(n, "array_length", arrayLength);
            arrayData = u32(n, "array_data", arrayData);
        }
        if (j.contains("transform")) {
            const auto& t = j["transform"];
            trsRotation = u32(t, "local_rotation", trsRotation);
            trsPosition = u32(t, "local_position", trsPosition);
            trsScale = u32(t, "local_scale", trsScale);
            trsFather = u32(t, "father", trsFather);
            trsMaxDepth = static_cast<int>(u32(t, "max_depth", static_cast<uint32_t>(trsMaxDepth)));
        }
        if (j.contains("player")) {
            const auto& p = j["player"];
            if (p.contains("root_static") && p["root_static"].is_number_unsigned())
                rootStaticRva = static_cast<uintptr_t>(p["root_static"].get<uint64_t>());
            myPlayer = u32(p, "my_player", myPlayer);
            allPlayers = u32(p, "all_players", allPlayers);
            headHitbox = u32(p, "head_hitbox", headHitbox);
            bodyHitbox = u32(p, "body_hitbox", bodyHitbox);
            health = u32(p, "health", health);
            teamId = u32(p, "team_id", teamId);
            maxPlayers = u32(p, "max_players", maxPlayers);
            mobView = u32(p, "mob_view", mobView);
            mobHead = u32(p, "mob_head", mobHead);
            mobChest = u32(p, "mob_chest", mobChest);
            positionField = u32(p, "position_field", positionField);
            playerMovement = u32(p, "player_movement", playerMovement);
            movementPitch = u32(p, "movement_pitch", movementPitch);
            movementHead = u32(p, "movement_head", movementHead);
            playerHealth = u32(p, "player_health", playerHealth);
            healthValue = u32(p, "health_value", healthValue);
        }
        if (j.contains("camera")) {
            const auto& c = j["camera"];
            if (c.contains("use_head_origin")) cameraHeadOrigin = c["use_head_origin"].get<bool>();
            if (c.contains("eye_height")) eyeHeight = c["eye_height"].get<float>();
            if (c.contains("vertical_fov")) verticalFov = c["vertical_fov"].get<float>();
            cameraController = u32(c, "controller_field", cameraController);
            cameraObject = u32(c, "object_field", cameraObject);
            cameraMatrix = u32(c, "view_matrix", cameraMatrix);
            yawChain = chain(c, "yaw_chain");
            pitchChain = chain(c, "pitch_chain");
            writeYawChain = chain(c, "write_yaw_chain");
            writePitchChain = chain(c, "write_pitch_chain");
        }
        return true;
    }

    bool load(const std::string& path, std::string& error)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in) { error = "cannot open " + path; return false; }
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        return loadFromString(text, error);
    }

    // The angle-write aim method needs both chains; with either missing the
    // overlay keeps the mouse path and never asks for a writable handle.
    bool hasWriteChains() const
    {
        return !writeYawChain.empty() && !writePitchChain.empty();
    }
};

class Game {
public:
    Game(Process& process, Offsets offsets) : process_(process), offsets_(offsets) {}

    const Offsets& offsets() const { return offsets_; }
    uintptr_t staticBlock() const { return staticBlock_; }
    // Raw entries the all_players list held on the last readPlayers call, before
    // the transform filter: 0 with a live match means the list is wrong, more
    // than 0 means the roots are there but their transforms are not.
    size_t rootCount() const { return lastRoots_; }
    // Raw diagnostics from the last readPlayers call, valid even when the list
    // is rejected: the pointer and the size field the game reports.
    uintptr_t listPtr() const { return lastList_; }
    int32_t listSize() const { return lastListSize_; }

    bool bootstrap(const std::vector<uint8_t>& image)
    {
        staticBlock_ = 0;

        if (offsets_.rootStaticRva) {
            const uintptr_t slot = process_.base() + offsets_.rootStaticRva;
            const uintptr_t block = process_.readOr<uintptr_t>(slot, 0);
            if (validStaticBlock(block)) { staticBlock_ = block; return true; }
        }

        if (image.empty()) {
            std::fprintf(stderr, "[bootstrap] module image unreadable\n");
            return false;
        }
        const std::vector<SectionRange> sections = writableSections(image);
        std::fprintf(stderr, "[bootstrap] scanning %zu sections of 0x%zX bytes\n",
            sections.size(), image.size());
        if (sections.empty()) return false;

        constexpr size_t probeBudget = 2000000;
        size_t probes = 0;

        for (const auto& section : sections) {
            for (size_t off = section.offset; off + 8 <= section.offset + section.size; off += 8) {
                uint64_t candidate = 0;
                std::memcpy(&candidate, image.data() + off, sizeof(candidate));
                const uintptr_t block = static_cast<uintptr_t>(candidate);
                if (!Process::plausible(block)) continue;
                if (++probes > probeBudget) {
                    std::fprintf(stderr, "[bootstrap] probe budget exhausted\n");
                    return false;
                }
                if (!validStaticBlock(block)) continue;
                staticBlock_ = block;
                return true;
            }
        }
        std::fprintf(stderr, "[bootstrap] scanned %zu candidates in %zu sections\n", probes, sections.size());
        return false;
    }

    uintptr_t localPlayer() const
    {
        if (!staticBlock_) return 0;
        return process_.readOr<uintptr_t>(staticBlock_ + offsets_.myPlayer, 0);
    }

    bool readPlayers(std::vector<Player>& out)
    {
        out.clear();
        lastRoots_ = 0;
        if (!staticBlock_) return false;

        const uintptr_t list = process_.readOr<uintptr_t>(staticBlock_ + offsets_.allPlayers, 0);
        lastList_ = list;
        lastListSize_ = process_.readOr<int32_t>(list + offsets_.listSize, -1);
        std::vector<uintptr_t> roots;
        if (!readList(list, roots)) return false;
        lastRoots_ = roots.size();

        const uintptr_t me = localPlayer();
        Vec3 myPos{};
        const bool haveMe = me && headPosition(me, myPos);

        const uint32_t cap = offsets_.maxPlayers ? offsets_.maxPlayers : 64;
        if (roots.size() > cap) return false;

        for (uintptr_t root : roots) {
            if (!Process::plausible(root)) continue;

            Player p{};
            p.root = root;
            p.health = readHealth(root);
            p.team = offsets_.teamId
                ? static_cast<int>(process_.readOr<int32_t>(root + offsets_.teamId, 0))
                : 0;

            Vec3 head{};
            if (headPosition(root, head, &p.source)) { p.head = head; p.hasHead = true; }
            Vec3 body{};
            if (bodyPosition(root, body, &p.bodySource)) { p.body = body; p.hasBody = true; }

            if (!p.hasHead && !p.hasBody) continue;
            if (!p.hasBody) p.body = p.head;
            if (haveMe) p.distance = length(p.body - myPos);

            out.push_back(p);
        }
        return true;
    }

    Camera camera(const std::vector<Player>& players)
    {
        Camera cam{};
        cam.fovY = offsets_.verticalFov;
        (void)players;

        if (cameraBasis(cam)) {
            cam.valid = true;
            return cam;
        }

        const uintptr_t me = localPlayer();
        if (!me) return cam;

        Vec3 origin{};
        if (!headPosition(me, origin)) return cam;
        origin.y += offsets_.eyeHeight;
        cam.origin = origin;

        float yaw = 0.f, pitch = 0.f;
        int source = 2;
        const bool chainYaw = readAngle(offsets_.yawChain, me, yaw);
        const bool chainPitch = readAngle(offsets_.pitchChain, me, pitch);
        if (!chainYaw || !chainPitch) {
            const uintptr_t headTransform = transformFor(me, offsets_.headHitbox);
            Quat q{};
            if (headTransform && readQuat(headTransform, q)) {
                const Vec3 fwd = normalize(rotate(q, { 0.f, 0.f, 1.f }));
                if (!chainYaw) yaw = std::atan2(fwd.x, fwd.z) * 180.f / 3.14159265f;
                if (!chainPitch) pitch = -std::asin(fwd.y) * 180.f / 3.14159265f;
            } else {
                float movementYaw = 0.f, movementPitchAngle = 0.f;
                if (!movementAngles(me, movementYaw, movementPitchAngle)) return cam;
                if (!chainYaw) yaw = movementYaw;
                if (!chainPitch) pitch = movementPitchAngle;
                source = 3;
            }
        }

        cam.source = source;
        cam.yaw = yaw;
        cam.pitch = pitch;
        ensureBasis(cam);
        cam.valid = true;
        return cam;
    }

    // Reads the live camera's world-to-camera matrix and rebuilds the basis from
    // it, which is exact even when the transform chain is unavailable.
    bool cameraBasis(Camera& cam) const
    {
        if (!offsets_.cameraObject || !offsets_.cameraMatrix) return false;

        const uintptr_t me = localPlayer();
        if (!me) return false;

        const uintptr_t controller = process_.readOr<uintptr_t>(me + offsets_.cameraController, 0);
        if (!Process::plausible(controller)) return false;

        const uintptr_t camera = process_.readOr<uintptr_t>(controller + offsets_.cameraObject, 0);
        if (!Process::plausible(camera)) return false;

        float rows[12]{};
        if (!process_.read(camera + offsets_.cameraMatrix, rows, sizeof(rows))) return false;

        const Vec3 r{ rows[0], rows[1], rows[2] };
        const Vec3 u{ rows[4], rows[5], rows[6] };
        const Vec3 f{ rows[8], rows[9], rows[10] };
        if (!isOrthonormalBasis(r, u, f, 0.05f)) return false;

        cam.source = 1;
        cam.origin = cameraOriginFromRows(rows);
        cam.right = r;
        cam.up = u;
        cam.forward = f * -1.f;
        cam.yaw = std::atan2(cam.forward.x, cam.forward.z) * 180.f / 3.14159265f;
        cam.pitch = -std::asin(cam.forward.y) * 180.f / 3.14159265f;
        cam.hasBasis = true;
        return finite(cam.origin);
    }

    // ---- calibration -------------------------------------------------------

    Calibration calibrate(const std::vector<Player>& players)
    {
        Calibration cal{};
        const uintptr_t me = localPlayer();
        if (!me) return cal;

        if (offsets_.mobView) {
            const uintptr_t mob = process_.readOr<uintptr_t>(me + offsets_.mobView, 0);
            if (classify(mob) == SlotKind::GameObject) {
                cal.mobView = true;
                cal.mobViewPtr = mob;
                TransformLayout layout{};
                const uintptr_t head = process_.readOr<uintptr_t>(mob + offsets_.mobHead, 0);
                if (head && detectTransformLayout(head, &layout)) {
                    cal.transform = true;
                    cal.layout = layout;
                }
            }
        }

        // 0.30.2 keeps the hitbox transforms straight on PlayerRoot, so both are
        // worth probing when the mob chain is off.
        if (!cal.transform) {
            for (const uint32_t field : { offsets_.headHitbox, offsets_.bodyHitbox }) {
                TransformLayout layout{};
                const uintptr_t hitbox = transformFor(me, field);
                if (hitbox && detectTransformLayout(hitbox, &layout)) {
                    cal.transform = true;
                    cal.layout = layout;
                    break;
                }
            }
        }

        Vec3 reference{};
        const bool haveReference = headPosition(me, reference);

        cal.health = findHealth(me, cal.healthField, cal.healthValueOffset, cal.healthSample);
        cal.team = findTeam(players, me, cal.teamOffset, cal.teamSample);
        cal.camera = findCamera(me, reference, haveReference, cal.cameraControllerField,
            cal.cameraObjectField, cal.cameraMatrix, cal.cameraPtr, cal.cameraOrigin);
        return cal;
    }

    // ---- self-dump helpers -------------------------------------------------

    enum class SlotKind { Null, GameClass, GameObject, Other };

    static const char* kindName(SlotKind kind)
    {
        switch (kind) {
        case SlotKind::Null: return "null";
        case SlotKind::GameClass: return "class";
        case SlotKind::GameObject: return "object";
        default: return "pointer";
        }
    }

    SlotKind classify(uintptr_t value) const
    {
        if (value == 0) return SlotKind::Null;
        if (!Process::plausible(value)) return SlotKind::Other;
        const uintptr_t klass = process_.readOr<uintptr_t>(value, 0);
        return inModule(klass) ? SlotKind::GameObject : SlotKind::Other;
    }

    bool inModule(uintptr_t value) const
    {
        return value >= process_.base() && value < process_.base() + process_.size();
    }

    bool detectTransformLayout(uintptr_t transform, TransformLayout* out) const
    {
        if (classify(transform) != SlotKind::GameObject) return false;
        const uintptr_t klass = process_.readOr<uintptr_t>(transform, 0);

        std::vector<uint8_t> buffer(0x140, 0);
        if (!process_.read(transform, buffer.data(), buffer.size())) return false;

        for (uint32_t off = 0x10; off + 0x38 <= buffer.size(); off += 4) {
            float q[4]{};
            std::memcpy(q, buffer.data() + off, sizeof(q));
            if (!isUnitQuat(q)) continue;

            float pos[3]{};
            std::memcpy(pos, buffer.data() + off + 0x10, sizeof(pos));
            if (!finite({ pos[0], pos[1], pos[2] })) continue;

            float scale[3]{};
            std::memcpy(scale, buffer.data() + off + 0x1C, sizeof(scale));
            if (!isSaneScale(scale)) continue;

            // Unity's managed Transform keeps m_Father right after m_Children,
            // while other builds put it after the scale block. Accept either by
            // preferring a real same-class pointer, then a null parent (root).
            uint32_t fatherOffset = 0;
            uintptr_t fatherPtr = 0;
            bool fatherFound = false;
            for (int pass = 0; pass < 2 && !fatherFound; ++pass) {
                for (const int32_t delta : { 0x30, -8, 0x28, 0x38 }) {
                    const int32_t at = static_cast<int32_t>(off) + delta;
                    if (at < 0 || static_cast<size_t>(at) + sizeof(uint64_t) > buffer.size()) continue;
                    uint64_t raw = 0;
                    std::memcpy(&raw, buffer.data() + static_cast<size_t>(at), sizeof(raw));
                    if (raw == 0) {
                        if (pass == 0) continue;
                    } else {
                        if (pass == 1) continue;
                        const uintptr_t parent = static_cast<uintptr_t>(raw);
                        if (classify(parent) != SlotKind::GameObject) continue;
                        if (process_.readOr<uintptr_t>(parent, 0) != klass) continue;
                    }
                    fatherOffset = static_cast<uint32_t>(at);
                    fatherPtr = static_cast<uintptr_t>(raw);
                    fatherFound = true;
                    break;
                }
            }
            if (!fatherFound) continue;

            if (out) {
                out->rotation = off;
                out->position = off + 0x10;
                out->scale = off + 0x1C;
                out->father = fatherOffset;
                out->fatherPtr = fatherPtr;
            }
            return true;
        }
        return false;
    }

    bool looksLikeTransform(uintptr_t value) const
    {
        return detectTransformLayout(value, nullptr);
    }

    // 0 disables the chain: on 0.30.2 PlayerRoot+0x58 is the head hitbox itself,
    // so reading it as a container pointer only produces garbage.
    uintptr_t mobTransform(uintptr_t root, uint32_t mobField) const
    {
        if (!offsets_.mobView || !mobField) return 0;
        const uintptr_t mob = process_.readOr<uintptr_t>(root + offsets_.mobView, 0);
        if (!Process::plausible(mob)) return 0;
        return process_.readOr<uintptr_t>(mob + mobField, 0);
    }

    // PlayerRoot+0x50/0x58 may be a Transform directly or a hitbox component
    // that owns one. Probe both once and remember which shape the build uses.
    static int hitboxSlot(uint32_t field, uint32_t head, uint32_t body)
    {
        if (field == head) return 0;
        if (field == body) return 1;
        return -1;
    }

    uintptr_t transformFor(uintptr_t owner, uint32_t field) const
    {
        const uintptr_t direct = process_.readOr<uintptr_t>(owner + field, 0);
        if (!Process::plausible(direct)) return 0;

        const int slot = hitboxSlot(field, offsets_.headHitbox, offsets_.bodyHitbox);
        const int32_t cached = slot >= 0 ? componentTransform_[slot] : -2;

        if (cached == -1) return direct;
        if (cached >= 0) {
            const uintptr_t nested = process_.readOr<uintptr_t>(
                direct + static_cast<uint32_t>(cached), 0);
            return Process::plausible(nested) ? nested : direct;
        }

        if (detectTransformLayout(direct, nullptr)) {
            if (slot >= 0) componentTransform_[slot] = -1;
            return direct;
        }
        for (uint32_t off = 0x10; off < 0x80; off += 8) {
            const uintptr_t nested = process_.readOr<uintptr_t>(direct + off, 0);
            if (!Process::plausible(nested) || nested == direct) continue;
            if (!detectTransformLayout(nested, nullptr)) continue;
            if (slot >= 0) componentTransform_[slot] = static_cast<int32_t>(off);
            return nested;
        }
        // Leave the slot unknown on failure: the next frame retries instead of
        // sticking to a path that never resolved.
        return direct;
    }

    bool fieldPosition(uintptr_t root, Vec3& out) const
    {
        if (!offsets_.positionField) return false;
        float raw[3]{};
        if (!process_.read(root + offsets_.positionField, raw, sizeof(raw))) return false;
        const Vec3 p{ raw[0], raw[1], raw[2] };
        if (!finite(p)) return false;
        if (std::fabs(p.x) > 20000.f || std::fabs(p.y) > 20000.f || std::fabs(p.z) > 20000.f)
            return false;
        if (p.x == 0.f && p.y == 0.f && p.z == 0.f) return false;
        out = p;
        return true;
    }

    // PlayerMovement keeps the look angles, so aim survives when the transform
    // chain does not resolve. _verticalRotation is the pitch; _headRotation is a
    // quaternion at 0x70 in this build, so yaw comes from its forward axis.
    bool movementAngles(uintptr_t root, float& yaw, float& pitch) const
    {
        if (!offsets_.playerMovement) return false;
        const uintptr_t movement = process_.readOr<uintptr_t>(root + offsets_.playerMovement, 0);
        if (!Process::plausible(movement)) return false;

        float rawPitch = 0.f;
        if (!process_.readT(movement + offsets_.movementPitch, rawPitch)) return false;
        const auto toDegrees = [](float v) {
            return (std::fabs(v) <= 6.3f ? v * 57.2957795f : v);
        };
        const float p = toDegrees(rawPitch);
        if (!std::isfinite(p) || std::fabs(p) > 89.5f) return false;

        float y = 0.f;
        bool haveYaw = false;
        float headQuat[4]{};
        if (process_.read(movement + offsets_.movementHead, headQuat, sizeof(headQuat))
            && isUnitQuat(headQuat)) {
            const Quat q{ headQuat[0], headQuat[1], headQuat[2], headQuat[3] };
            const Vec3 fwd = normalize(rotate(q, { 0.f, 0.f, 1.f }));
            if (finite(fwd)) {
                y = std::atan2(fwd.x, fwd.z) * 57.2957795f;
                haveYaw = true;
            }
        }
        if (!haveYaw) {
            float horiz[2]{};
            if (!process_.read(movement + offsets_.movementHead - 8, horiz, sizeof(horiz))) return false;
            y = toDegrees(horiz[0]);
            if (std::fabs(y) < 0.001f) y = toDegrees(horiz[1]);
            if (!std::isfinite(y) || std::fabs(y) > 360.f) return false;
        }

        pitch = p;
        yaw = y;
        return true;
    }

    bool headPosition(uintptr_t root, Vec3& out, int* source = nullptr) const
    {
        int route = 1;
        const uintptr_t direct = mobTransform(root, offsets_.mobHead);
        if (direct && worldPositionOf(direct, out, &route)) {
            if (source) *source = route == 2 ? 2 : 0;
            return true;
        }
        if (worldPositionOf(transformFor(root, offsets_.headHitbox), out, &route)) {
            if (source) *source = route == 2 ? 2 : 0;
            return true;
        }
        Vec3 body{};
        if (!fieldPosition(root, body)) return false;
        out = Vec3{ body.x, body.y + 1.7f, body.z };
        if (source) *source = 1;
        return true;
    }

    bool bodyPosition(uintptr_t root, Vec3& out, int* source = nullptr) const
    {
        int route = 1;
        const uintptr_t direct = mobTransform(root, offsets_.mobChest);
        if (direct && worldPositionOf(direct, out, &route)) {
            if (source) *source = route == 2 ? 2 : 0;
            return true;
        }
        if (worldPositionOf(transformFor(root, offsets_.bodyHitbox), out, &route)) {
            if (source) *source = route == 2 ? 2 : 0;
            return true;
        }
        if (fieldPosition(root, out)) {
            if (source) *source = 1;
            return true;
        }
        return false;
    }

    float readHealth(uintptr_t root) const
    {
        if (offsets_.healthValue) {
            const uintptr_t healthObject = process_.readOr<uintptr_t>(root + offsets_.playerHealth, 0);
            if (Process::plausible(healthObject)) {
                const float value = process_.readOr<float>(healthObject + offsets_.healthValue, -1.f);
                if (std::isfinite(value) && value >= 0.f && value <= 100000.f) return value;
            }
        }
        return process_.readOr<float>(root + offsets_.health, 0.f);
    }

    bool readAngle(const std::vector<uint32_t>& chain, uintptr_t root, float& out) const
    {
        if (chain.empty()) return false;
        uintptr_t node = root;
        for (size_t i = 0; i + 1 < chain.size(); ++i) {
            node = process_.readOr<uintptr_t>(node + chain[i], 0);
            if (!Process::plausible(node)) return false;
        }
        float value = 0.f;
        if (!process_.readT(node + chain.back(), value)) return false;
        if (!std::isfinite(value) || std::fabs(value) > 720.f) return false;
        out = value;
        return true;
    }

    bool writeAngle(const std::vector<uint32_t>& chain, uintptr_t root, float value) const
    {
        if (chain.empty() || !std::isfinite(value)) return false;
        uintptr_t node = root;
        for (size_t i = 0; i + 1 < chain.size(); ++i) {
            node = process_.readOr<uintptr_t>(node + chain[i], 0);
            if (!Process::plausible(node)) return false;
        }
        // The handle starts read-only; escalate only once the chain resolved,
        // the same on-demand path applyPatch uses.
        if (!process_.enableWrite()) return false;
        return process_.writeT(node + chain.back(), value);
    }

    // Writes yaw and pitch together. Both chains must resolve before the
    // handle escalates to write access, so a half-configured offsets.json
    // never writes one angle and leaves the other behind. If the second write
    // fails, the first value is put back.
    bool writeAngles(const std::vector<uint32_t>& yawChain,
        const std::vector<uint32_t>& pitchChain, uintptr_t root, float yaw, float pitch) const
    {
        if (yawChain.empty() || pitchChain.empty()) return false;
        if (!std::isfinite(yaw) || !std::isfinite(pitch)) return false;

        uintptr_t yawNode = root;
        for (size_t i = 0; i + 1 < yawChain.size(); ++i) {
            yawNode = process_.readOr<uintptr_t>(yawNode + yawChain[i], 0);
            if (!Process::plausible(yawNode)) return false;
        }
        uintptr_t pitchNode = root;
        for (size_t i = 0; i + 1 < pitchChain.size(); ++i) {
            pitchNode = process_.readOr<uintptr_t>(pitchNode + pitchChain[i], 0);
            if (!Process::plausible(pitchNode)) return false;
        }

        const uintptr_t yawAt = yawNode + yawChain.back();
        const uintptr_t pitchAt = pitchNode + pitchChain.back();
        if (yawAt == pitchAt) return false;

        float oldYaw = 0.f;
        float oldPitch = 0.f;
        if (!process_.readT(yawAt, oldYaw) || !process_.readT(pitchAt, oldPitch)) return false;
        if (!process_.enableWrite()) return false;
        if (!process_.writeT(yawAt, yaw)) return false;
        if (!process_.writeT(pitchAt, pitch)) {
            process_.writeT(yawAt, oldYaw);
            return false;
        }
        return true;
    }

    bool worldPosition(uintptr_t owner, uint32_t fieldOffset, Vec3& out) const
    {
        const uintptr_t transform = process_.readOr<uintptr_t>(owner + fieldOffset, 0);
        return worldPositionOf(transform, out);
    }

    struct TrsNode { Vec3 pos; Quat rot; Vec3 scale; };

    bool readTrsNode(uintptr_t base, int32_t index, TrsNode& n) const
    {
        if (index < 0 || index > 1000000) return false;
        const uintptr_t at = base + static_cast<uintptr_t>(index) * 0x30;
        float raw[12]{};
        if (!process_.read(at, raw, sizeof(raw))) return false;
        if (!finite({ raw[0], raw[1], raw[2] })) return false;
        if (!isUnitQuat(&raw[4])) return false;
        if (!isSaneScale(&raw[8])) return false;
        n.pos = { raw[0], raw[1], raw[2] };
        n.rot = { raw[4], raw[5], raw[6], raw[7] };
        n.scale = { raw[8], raw[9], raw[10] };
        return true;
    }

    // Unity 6 does not expose TRS fields on the managed Transform: the object
    // holds a hierarchy pointer plus an index, and the node arrays live behind
    // it. Walking that chain gives the world position without injection.
    bool hierarchyPosition(uintptr_t transform, Vec3& out) const
    {
        struct Layout { uint32_t hierarchy; uint32_t index; uint32_t nodes; uint32_t parents; };
        const Layout layouts[] = {
            { 0x28, 0x30, 0x18, 0x20 }, // Unity 6 hierarchy state
            { 0x10, 0x18, 0x18, 0x20 }, // hierarchy pointer embedded in the Transform
            { 0x28, 0x30, 0x08, 0x10 }, // older transform data arrays
        };

        for (const auto& layout : layouts) {
            const uintptr_t state = process_.readOr<uintptr_t>(transform + layout.hierarchy, 0);
            if (!Process::plausible(state)) continue;

            int32_t index = -1;
            if (!process_.readT(transform + layout.index, index) || index < 0) continue;

            const uintptr_t nodes = process_.readOr<uintptr_t>(state + layout.nodes, 0);
            const uintptr_t parents = process_.readOr<uintptr_t>(state + layout.parents, 0);
            if (!Process::plausible(nodes) || !Process::plausible(parents)) continue;

            TrsNode node{};
            if (!readTrsNode(nodes, index, node)) continue;

            Vec3 p = node.pos;
            int32_t cursor = index;
            bool ok = true;
            for (int depth = 0; depth < 64; ++depth) {
                int32_t parent = -1;
                if (!process_.readT(parents + static_cast<uintptr_t>(cursor) * 4, parent)) {
                    ok = false;
                    break;
                }
                if (parent < 0) break;
                TrsNode up{};
                if (!readTrsNode(nodes, parent, up)) {
                    ok = false;
                    break;
                }
                const Vec3 scaled{ p.x * up.scale.x, p.y * up.scale.y, p.z * up.scale.z };
                p = rotate(up.rot, scaled) + up.pos;
                cursor = parent;
            }
            if (!ok || !finite(p)) continue;
            if (std::fabs(p.x) > 20000.f || std::fabs(p.y) > 20000.f || std::fabs(p.z) > 20000.f)
                continue;

            out = p;
            return true;
        }
        return false;
    }

    bool worldPositionOf(uintptr_t transform, Vec3& out, int* route = nullptr) const
    {
        if (standardPosition(transform, out)) {
            if (route) *route = 1;
            return true;
        }
        if (hierarchyPosition(transform, out)) {
            if (route) *route = 2;
            return true;
        }
        return false;
    }

    bool standardPosition(uintptr_t transform, Vec3& out) const
    {
        if (!Process::plausible(transform)) return false;

        struct Node { Vec3 pos; Quat rot; Vec3 scale; };
        std::vector<Node> chain;
        chain.reserve(16);

        uintptr_t node = transform;
        for (int depth = 0; depth < offsets_.trsMaxDepth && Process::plausible(node); ++depth) {
            float pos[3]{};
            float scale[3]{};
            if (!process_.read(node + offsets_.trsPosition, pos, sizeof(pos))) return false;
            if (!process_.read(node + offsets_.trsScale, scale, sizeof(scale))) return false;

            Quat rot{};
            if (!readQuat(node, rot)) return false;

            Node n{};
            n.pos = { pos[0], pos[1], pos[2] };
            n.rot = rot;
            n.scale = { scale[0], scale[1], scale[2] };
            if (!finite(n.pos) || !finite(n.scale)) return false;
            chain.push_back(n);

            node = process_.readOr<uintptr_t>(node + offsets_.trsFather, 0);
        }
        if (chain.empty()) return false;

        Vec3 p = chain.front().pos;
        for (size_t i = 1; i < chain.size(); ++i) {
            const Vec3 scaled{ p.x * chain[i].scale.x, p.y * chain[i].scale.y, p.z * chain[i].scale.z };
            p = rotate(chain[i].rot, scaled) + chain[i].pos;
        }

        out = p;
        return finite(p);
    }

private:
    struct SectionRange {
        size_t offset = 0;
        size_t size = 0;
    };

    static std::vector<SectionRange> writableSections(const std::vector<uint8_t>& image)
    {
        std::vector<SectionRange> out;
        if (image.size() < 0x200) return out;
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image.data());
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return out;
        const size_t ntOff = static_cast<size_t>(dos->e_lfanew);
        if (ntOff + sizeof(IMAGE_NT_HEADERS64) > image.size()) return out;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image.data() + ntOff);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return out;

        const auto* sections = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
            const auto& s = sections[i];
            if (!(s.Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA)) continue;
            const size_t off = static_cast<size_t>(s.VirtualAddress);
            if (off >= image.size()) continue;
            size_t size = static_cast<size_t>(s.Misc.VirtualSize);
            if (off + size > image.size()) size = image.size() - off;
            if (size >= 8) out.push_back({ off, size });
        }
        return out;
    }

    bool isGameObject(uintptr_t object) const
    {
        if (!Process::plausible(object)) return false;
        const uintptr_t klass = process_.readOr<uintptr_t>(object, 0);
        return klass >= process_.base() && klass < process_.base() + process_.size();
    }

    bool validStaticBlock(uintptr_t block) const
    {
        if (!Process::plausible(block)) return false;

        const uintptr_t all = process_.readOr<uintptr_t>(block + offsets_.allPlayers, 0);
        if (!isGameObject(all)) return false;

        const uintptr_t me = process_.readOr<uintptr_t>(block + offsets_.myPlayer, 0);
        if (me && !isGameObject(me)) return false;

        const uintptr_t spectator = process_.readOr<uintptr_t>(block + 0x10, 0);
        if (spectator && !isGameObject(spectator)) return false;

        std::vector<uintptr_t> roots;
        if (!readList(all, roots)) return false;
        return roots.size() <= offsets_.maxPlayers;
    }

    bool readList(uintptr_t list, std::vector<uintptr_t>& out) const
    {
        out.clear();
        if (!Process::plausible(list)) return false;

        const uintptr_t items = process_.readOr<uintptr_t>(list + offsets_.listItems, 0);
        const int32_t size = process_.readOr<int32_t>(list + offsets_.listSize, -1);

        if (Process::plausible(items) && size >= 0 && size <= static_cast<int32_t>(offsets_.maxPlayers)) {
            out.reserve(static_cast<size_t>(size));
            for (int32_t i = 0; i < size; ++i) {
                const uintptr_t item = process_.readOr<uintptr_t>(
                    items + offsets_.arrayData + sizeof(uintptr_t) * static_cast<size_t>(i), 0);
                if (Process::plausible(item)) out.push_back(item);
            }
            return true;
        }

        const int32_t arrayLen = process_.readOr<int32_t>(list + offsets_.arrayLength, -1);
        if (arrayLen < 0 || arrayLen > static_cast<int32_t>(offsets_.maxPlayers)) return false;
        out.reserve(static_cast<size_t>(arrayLen));
        for (int32_t i = 0; i < arrayLen; ++i) {
            const uintptr_t item = process_.readOr<uintptr_t>(
                list + offsets_.arrayData + sizeof(uintptr_t) * static_cast<size_t>(i), 0);
            if (Process::plausible(item)) out.push_back(item);
        }
        return true;
    }

    bool readQuat(uintptr_t transform, Quat& q) const
    {
        if (!Process::plausible(transform)) return false;
        float raw[4]{};
        if (!process_.read(transform + offsets_.trsRotation, raw, sizeof(raw))) return false;
        q = { raw[0], raw[1], raw[2], raw[3] };
        const float mag = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
        return std::isfinite(mag) && mag > 0.5f && mag < 1.5f;
    }

    bool findHealth(uintptr_t me, uint32_t& field, uint32_t& valueOffset, float& sample) const
    {
        const uintptr_t healthObject = process_.readOr<uintptr_t>(me + offsets_.playerHealth, 0);
        if (!isGameObject(healthObject)) return false;

        field = offsets_.playerHealth;
        float best = -1.f;
        uint32_t bestOffset = 0;

        for (uint32_t off = 0x10; off < 0x200; off += 4) {
            float value = 0.f;
            if (!process_.read(healthObject + off, &value, sizeof(value))) break;
            if (!std::isfinite(value) || value <= 0.f || value > 1000.f) continue;
            if (std::fabs(value - 100.f) < 0.01f) { valueOffset = off; sample = value; return true; }
            if (value > best && value <= 100.f) { best = value; bestOffset = off; }
        }

        if (best <= 0.f) return false;
        valueOffset = bestOffset;
        sample = best;
        return true;
    }

    bool findTeam(const std::vector<Player>& players, uintptr_t me, uint32_t& offset,
        std::vector<std::pair<int, int>>& sample) const
    {
        sample.clear();
        if (players.size() < 2) return false;

        for (uint32_t off = 0x10; off < 0x300; off += 4) {
            int32_t mine = 0;
            if (!process_.read(me + off, &mine, sizeof(mine))) break;
            if (mine < 0 || mine > 4) continue;

            bool plausibleTeam = true;
            bool sawDifferent = false;
            std::vector<std::pair<int, int>> values;
            values.emplace_back(static_cast<int>(off), static_cast<int>(mine));

            for (const auto& p : players) {
                if (p.root == me) continue;
                int32_t theirs = 0;
                if (!process_.read(p.root + off, &theirs, sizeof(theirs))) { plausibleTeam = false; break; }
                if (theirs < 0 || theirs > 4) { plausibleTeam = false; break; }
                if (theirs != mine) sawDifferent = true;
                if (values.size() < 8) values.emplace_back(static_cast<int>(off), static_cast<int>(theirs));
            }
            if (!plausibleTeam || !sawDifferent) continue;

            offset = off;
            sample = values;
            return true;
        }
        return false;
    }

    // An orthonormal 12-float window alone is far too common (quaternion+pos
    // pairs pass it), so the derived origin must also sit near the player.
    bool findCamera(uintptr_t me, const Vec3& reference, bool haveReference,
        uint32_t& controllerField, uint32_t& objectField, uint32_t& matrixOffset,
        uintptr_t& cameraPtrOut, Vec3& originOut) const
    {
        controllerField = offsets_.cameraController;
        const uintptr_t controller = process_.readOr<uintptr_t>(me + controllerField, 0);
        if (!isGameObject(controller)) return false;

        for (uint32_t field = 0x10; field < 0x200; field += 8) {
            const uintptr_t candidate = process_.readOr<uintptr_t>(controller + field, 0);
            if (!isGameObject(candidate)) continue;

            for (uint32_t matrix = 0x100; matrix < 0x400; matrix += 4) {
                float rows[12]{};
                if (!process_.read(candidate + matrix, rows, sizeof(rows))) break;

                const Vec3 r{ rows[0], rows[1], rows[2] };
                const Vec3 u{ rows[4], rows[5], rows[6] };
                const Vec3 f{ rows[8], rows[9], rows[10] };
                if (!isOrthonormalBasis(r, u, f)) continue;

                const Vec3 origin = cameraOriginFromRows(rows);
                if (haveReference) {
                    if (!plausibleCameraOrigin(origin, reference)) continue;
                } else if (!finite(origin) || length(origin) < 1.f || length(origin) > 100000.f) {
                    continue;
                }

                objectField = field;
                matrixOffset = matrix;
                cameraPtrOut = candidate;
                originOut = origin;
                return true;
            }
        }
        return false;
    }

    Process& process_;
    Offsets offsets_;
    uintptr_t staticBlock_ = 0;
    size_t lastRoots_ = 0;
    uintptr_t lastList_ = 0;
    int32_t lastListSize_ = -1;
    // Per hitbox slot (head, body): -2 unknown, -1 the field is already a
    // Transform, >=0 offset inside the hitbox component that owns the Transform.
    // Head and body can resolve through different shapes, so they never share it.
    mutable int32_t componentTransform_[2] = { -2, -2 };
};

} // namespace wraith
