#pragma once

#include "memory.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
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

struct Quat {
    float x = 0.f, y = 0.f, z = 0.f, w = 1.f;
};

// Row-vector style accumulation: caller owns the ordering.
inline Vec3 rotate(const Quat& q, const Vec3& v)
{
    const Vec3 u{ q.x, q.y, q.z };
    const Vec3 t = cross(u, v) * 2.f;
    return v + t * q.w + cross(u, t);
}

struct Camera {
    Vec3 origin{};
    float yaw = 0.f;    // degrees, 0 = +Z
    float pitch = 0.f;  // degrees, positive = looking down
    float fovY = 60.f;  // degrees, vertical
    int width = 0;
    int height = 0;
    bool valid = false;
};

// Unity forward basis for yaw/pitch in degrees, pitch positive = down.
inline Vec3 forwardOf(float yawDeg, float pitchDeg)
{
    const float yaw = yawDeg * 3.14159265f / 180.f;
    const float pitch = pitchDeg * 3.14159265f / 180.f;
    const float cp = std::cos(pitch);
    return { std::sin(yaw) * cp, -std::sin(pitch), std::cos(yaw) * cp };
}

inline bool worldToScreen(const Camera& cam, const Vec3& world, float& sx, float& sy)
{
    if (!cam.valid || cam.width <= 0 || cam.height <= 0) return false;

    const Vec3 fwd = forwardOf(cam.yaw, cam.pitch);
    const float yawRad = cam.yaw * 3.14159265f / 180.f;
    const Vec3 right{ std::cos(yawRad), 0.f, -std::sin(yawRad) };
    const Vec3 up = cross(fwd, right);

    const Vec3 rel = world - cam.origin;
    const float z = dot(rel, fwd);
    if (z <= 0.05f) return false;

    const float tanHalf = std::tan(cam.fovY * 0.5f * 3.14159265f / 180.f);
    const float aspect = static_cast<float>(cam.width) / static_cast<float>(cam.height);

    const float ndcX = dot(rel, right) / (z * tanHalf * aspect);
    const float ndcY = dot(rel, up) / (z * tanHalf);

    sx = (0.5f + ndcX * 0.5f) * static_cast<float>(cam.width);
    sy = (0.5f - ndcY * 0.5f) * static_cast<float>(cam.height);
    return std::isfinite(sx) && std::isfinite(sy);
}

struct Offsets {
    std::string module = "Project.dll";

    // IL2CPP object model
    uint32_t listItems = 0x10;
    uint32_t listSize = 0x18;
    uint32_t arrayLength = 0x18;
    uint32_t arrayData = 0x20;

    // UnityEngine.Transform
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

    // Camera
    bool cameraHeadOrigin = true;
    float eyeHeight = 0.06f;
    float verticalFov = 60.f;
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

    bool load(const std::string& path, std::string& error)
    {
        std::ifstream in(path);
        if (!in) { error = "cannot open " + path; return false; }

        nlohmann::json j;
        try {
            in >> j;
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
        }
        if (j.contains("camera")) {
            const auto& c = j["camera"];
            if (c.contains("use_head_origin")) cameraHeadOrigin = c["use_head_origin"].get<bool>();
            if (c.contains("eye_height")) eyeHeight = c["eye_height"].get<float>();
            if (c.contains("vertical_fov")) verticalFov = c["vertical_fov"].get<float>();
            yawChain = chain(c, "yaw_chain");
            pitchChain = chain(c, "pitch_chain");
            writeYawChain = chain(c, "write_yaw_chain");
            writePitchChain = chain(c, "write_pitch_chain");
        }
        return true;
    }
};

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
};

class Game {
public:
    Game(Process& process, Offsets offsets) : process_(process), offsets_(offsets) {}

    const Offsets& offsets() const { return offsets_; }
    uintptr_t staticBlock() const { return staticBlock_; }
    bool bootstrapped() const { return staticBlock_ != 0; }

    // Fast path when the dump RVA is known, otherwise walk the writable image
    // sections for the PlayerRoot static_fields block.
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

        // One read per candidate, so cap the sweep and report if it runs dry.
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
        if (!staticBlock_) return false;

        const uintptr_t list = process_.readOr<uintptr_t>(staticBlock_ + offsets_.allPlayers, 0);
        std::vector<uintptr_t> roots;
        if (!readList(list, roots)) return false;

        const uintptr_t me = localPlayer();
        Vec3 myPos{};
        const bool haveMe = me && worldPosition(me, offsets_.headHitbox, myPos);

        const uint32_t cap = offsets_.maxPlayers ? offsets_.maxPlayers : 64;
        if (roots.size() > cap) return false;
        for (uintptr_t root : roots) {
            if (!Process::plausible(root)) continue;

            Player p{};
            p.root = root;
            p.health = process_.readOr<float>(root + offsets_.health, 0.f);
            p.team = static_cast<int>(process_.readOr<int32_t>(root + offsets_.teamId, 0));

            Vec3 head{};
            if (worldPosition(root, offsets_.headHitbox, head)) { p.head = head; p.hasHead = true; }
            Vec3 body{};
            if (worldPosition(root, offsets_.bodyHitbox, body)) { p.body = body; p.hasBody = true; }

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

        const uintptr_t me = localPlayer();
        if (!me) return cam;

        Vec3 origin{};
        if (!worldPosition(me, offsets_.headHitbox, origin)) return cam;
        origin.y += offsets_.eyeHeight;
        cam.origin = origin;

        float yaw = 0.f, pitch = 0.f;
        const bool chainYaw = readAngle(offsets_.yawChain, me, yaw);
        const bool chainPitch = readAngle(offsets_.pitchChain, me, pitch);
        if (!chainYaw || !chainPitch) {
            Quat q{};
            const uintptr_t head = process_.readOr<uintptr_t>(me + offsets_.headHitbox, 0);
            if (!head || !readQuat(head, q)) return cam;
            const Vec3 fwd = normalize(rotate(q, { 0.f, 0.f, 1.f }));
            if (!chainYaw) yaw = std::atan2(fwd.x, fwd.z) * 180.f / 3.14159265f;
            if (!chainPitch) pitch = -std::asin(fwd.y) * 180.f / 3.14159265f;
        }

        (void)players;
        cam.yaw = yaw;
        cam.pitch = pitch;
        cam.valid = true;
        return cam;
    }

    // Chain semantics: every entry but the last is a pointer hop, the last is
    // the field offset inside the final object. Empty chain = unsupported.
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

    // A Transform is recognised by a unit quaternion followed by a finite
    // position, a sane scale and a father that shares its class.
    bool detectTransformLayout(uintptr_t transform, TransformLayout* out) const
    {
        if (classify(transform) != SlotKind::GameObject) return false;
        const uintptr_t klass = process_.readOr<uintptr_t>(transform, 0);

        std::vector<uint8_t> buffer(0x140, 0);
        if (!process_.read(transform, buffer.data(), buffer.size())) return false;

        for (uint32_t off = 0x10; off + 0x38 <= buffer.size(); off += 4) {
            float q[4]{};
            std::memcpy(q, buffer.data() + off, sizeof(q));
            const float mag = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
            if (!(mag > 0.95f && mag < 1.05f)) continue;

            float pos[3]{};
            std::memcpy(pos, buffer.data() + off + 0x10, sizeof(pos));
            if (!finite({ pos[0], pos[1], pos[2] })) continue;

            float scale[3]{};
            std::memcpy(scale, buffer.data() + off + 0x1C, sizeof(scale));
            bool scaleOk = true;
            for (float s : scale) {
                if (!std::isfinite(s) || s < 0.001f || s > 1000.f) { scaleOk = false; break; }
            }
            if (!scaleOk) continue;

            uint64_t father = 0;
            std::memcpy(&father, buffer.data() + off + 0x30, sizeof(father));
            if (father != 0) {
                const uintptr_t parent = static_cast<uintptr_t>(father);
                if (classify(parent) != SlotKind::GameObject) continue;
                if (process_.readOr<uintptr_t>(parent, 0) != klass) continue;
            }

            if (out) {
                out->rotation = off;
                out->position = off + 0x10;
                out->scale = off + 0x1C;
                out->father = off + 0x30;
                out->fatherPtr = static_cast<uintptr_t>(father);
            }
            return true;
        }
        return false;
    }

    bool looksLikeTransform(uintptr_t value) const
    {
        return detectTransformLayout(value, nullptr);
    }

    bool writeAngle(const std::vector<uint32_t>& chain, uintptr_t root, float value) const
    {
        if (chain.empty() || !std::isfinite(value)) return false;
        uintptr_t node = root;
        for (size_t i = 0; i + 1 < chain.size(); ++i) {
            node = process_.readOr<uintptr_t>(node + chain[i], 0);
            if (!Process::plausible(node)) return false;
        }
        return process_.writeT(node + chain.back(), value);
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
            // Static field slots live in .data, but some builds park the codegen
            // guard in .rdata, so every initialised section is fair game.
            if (!(s.Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA)) continue;
            const size_t off = static_cast<size_t>(s.VirtualAddress);
            if (off >= image.size()) continue;
            size_t size = static_cast<size_t>(s.Misc.VirtualSize);
            if (off + size > image.size()) size = image.size() - off;
            if (size >= 8) out.push_back({ off, size });
        }
        return out;
    }

    // An IL2CPP object's first word is its class pointer, and classes live in
    // the game module. That is the cheapest reliable shape test we have.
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

        // The player list must be walkable right now.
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
                const uintptr_t item = process_.readOr<uintptr_t>(items + offsets_.arrayData + sizeof(uintptr_t) * static_cast<size_t>(i), 0);
                if (Process::plausible(item)) out.push_back(item);
            }
            return true;
        }

        const int32_t arrayLen = process_.readOr<int32_t>(list + offsets_.arrayLength, -1);
        if (arrayLen < 0 || arrayLen > static_cast<int32_t>(offsets_.maxPlayers)) return false;
        out.reserve(static_cast<size_t>(arrayLen));
        for (int32_t i = 0; i < arrayLen; ++i) {
            const uintptr_t item = process_.readOr<uintptr_t>(list + offsets_.arrayData + sizeof(uintptr_t) * static_cast<size_t>(i), 0);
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

    // PlayerRoot -> hitbox transform field -> world position via the parent chain.
    bool worldPosition(uintptr_t owner, uint32_t fieldOffset, Vec3& out) const
    {
        const uintptr_t transform = process_.readOr<uintptr_t>(owner + fieldOffset, 0);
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

            if (chain.size() == 1) {
                // First node contributes its own position only.
            }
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

    Process& process_;
    Offsets offsets_;
    uintptr_t staticBlock_ = 0;
};

} // namespace wraith
