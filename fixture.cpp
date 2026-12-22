#include "fixture.hpp"

#include <windows.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>

namespace fixture {

namespace {

// Module-resident fake Il2CppClass: every object points its first qword here so
// isGameObject() sees a klass inside the module image, like the real game.
uint64_t g_klass_slot = 0;

// The static block slot the offsets' root_static points at; lives in the module
// image so bootstrap can read it as base + rva.
uintptr_t g_static_block = 0;

// A known byte window the parent finds in the module image and patches through
// the real Process write path. The bytes are unusual on purpose so the
// signature matches once.
uint8_t g_patch_bytes[16] = {
    0xDE, 0xAD, 0xBE, 0xEF, 0x13, 0x37, 0xC0, 0xDE,
    0x42, 0x99, 0x5A, 0xA5, 0x7E, 0xE7, 0x3C, 0xC3
};

constexpr size_t kArenaBlock = 0x200;
constexpr size_t kProbeTimeoutMs = 20000;
constexpr size_t kChildLifeSeconds = 120;

uintptr_t moduleBase()
{
    return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
}

uintptr_t klassAddress()
{
    return reinterpret_cast<uintptr_t>(&g_klass_slot);
}

uintptr_t allocBlock(size_t bytes)
{
    void* block = VirtualAlloc(nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!block) return 0;
    std::memset(block, 0, bytes);
    *static_cast<uintptr_t*>(block) = klassAddress();
    return reinterpret_cast<uintptr_t>(block);
}

void pokePtr(uintptr_t at, uintptr_t value)
{
    *reinterpret_cast<uintptr_t*>(at) = value;
}

void pokeI32(uintptr_t at, int32_t value)
{
    *reinterpret_cast<int32_t*>(at) = value;
}

void pokeF32(uintptr_t at, float value)
{
    *reinterpret_cast<float*>(at) = value;
}

void pokeVec(uintptr_t at, wraith::Vec3 v)
{
    pokeF32(at, v.x);
    pokeF32(at + 4, v.y);
    pokeF32(at + 8, v.z);
}

uintptr_t makeTransform(const wraith::Offsets& ofs, wraith::Vec3 position)
{
    const uintptr_t transform = allocBlock(kArenaBlock);
    if (!transform) return 0;
    pokeF32(transform + ofs.trsRotation, 0.f);
    pokeF32(transform + ofs.trsRotation + 4, 0.f);
    pokeF32(transform + ofs.trsRotation + 8, 0.f);
    pokeF32(transform + ofs.trsRotation + 12, 1.f);
    pokeVec(transform + ofs.trsPosition, position);
    pokeVec(transform + ofs.trsScale, { 1.f, 1.f, 1.f });
    pokePtr(transform + ofs.trsFather, 0);
    return transform;
}

struct PlayerSpec {
    wraith::Vec3 head;
    wraith::Vec3 chest;
    float health = 100.f;
    int team = 0;
};

uintptr_t makePlayer(const wraith::Offsets& ofs, const PlayerSpec& spec, uintptr_t& headOut,
    uintptr_t& healthOut)
{
    const uintptr_t root = allocBlock(kArenaBlock);
    const uintptr_t mob = allocBlock(kArenaBlock);
    const uintptr_t head = makeTransform(ofs, spec.head);
    const uintptr_t chest = makeTransform(ofs, spec.chest);
    const uintptr_t health = allocBlock(kArenaBlock);
    if (!root || !mob || !head || !chest || !health) return 0;

    pokePtr(root + ofs.mobView, mob);
    pokePtr(mob + ofs.mobHead, head);
    pokePtr(mob + ofs.mobChest, chest);
    pokePtr(root + ofs.playerHealth, health);
    pokeF32(health + ofs.healthValue, spec.health);
    pokeI32(root + ofs.teamId, spec.team);

    headOut = head;
    healthOut = health;
    return root;
}

std::string narrow(const std::wstring& wide)
{
    if (wide.empty()) return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
        out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring widen(const std::string& text)
{
    if (text.empty()) return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, text.c_str(),
        static_cast<int>(text.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
        out.data(), needed);
    return out;
}

std::string exeDir()
{
    wchar_t path[MAX_PATH]{};
    if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) return ".";
    std::wstring wide(path);
    const size_t slash = wide.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return ".";
    return narrow(wide.substr(0, slash + 1));
}

std::map<std::string, std::string> readHandshake(const std::string& path)
{
    std::map<std::string, std::string> values;
    std::ifstream in(path);
    if (!in) return values;

    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        values[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return values;
}

uintptr_t parseHex(const std::map<std::string, std::string>& values, const char* key)
{
    const auto it = values.find(key);
    if (it == values.end()) return 0;
    return static_cast<uintptr_t>(std::strtoull(it->second.c_str(), nullptr, 0));
}

bool parseVec(const std::map<std::string, std::string>& values, const char* key, wraith::Vec3& out)
{
    const auto it = values.find(key);
    if (it == values.end()) return false;
    std::istringstream stream(it->second);
    return static_cast<bool>(stream >> out.x >> out.y >> out.z);
}

} // namespace

wraith::Offsets makeOffsets(uint32_t rootStaticRva)
{
    wraith::Offsets ofs;
    ofs.module = "combat-wraith-tests.exe";
    ofs.rootStaticRva = rootStaticRva;

    ofs.myPlayer = 0x08;
    ofs.allPlayers = 0x18;
    ofs.listItems = 0x10;
    ofs.listSize = 0x18;
    ofs.arrayLength = 0x18;
    ofs.arrayData = 0x20;

    ofs.mobView = 0x58;
    ofs.mobHead = 0x40;
    ofs.mobChest = 0x58;
    ofs.headHitbox = 0x58; // collides with mob_view on purpose, like the real dump
    ofs.bodyHitbox = 0x50;
    ofs.playerHealth = 0xB8;
    ofs.health = 0xB8;
    ofs.healthValue = 0x10;
    ofs.teamId = 0xE0;
    ofs.maxPlayers = 64;

    ofs.trsRotation = 0x40;
    ofs.trsPosition = 0x50;
    ofs.trsScale = 0x5C;
    ofs.trsFather = 0x70;
    ofs.trsMaxDepth = 64;

    ofs.cameraController = 0x48;
    ofs.cameraObject = 0x18;
    ofs.cameraMatrix = 0x180;
    ofs.verticalFov = 60.f;
    ofs.eyeHeight = 1.6f;
    return ofs;
}

int serve(const std::string& handshakePath, bool farCamera)
{
    const uintptr_t base = moduleBase();
    if (!base) return 1;

    const uint32_t rva = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(&g_static_block) - base);
    const wraith::Offsets ofs = makeOffsets(rva);

    const PlayerSpec specs[3] = {
        { { 10.f, 0.f, 10.f }, { 10.f, -0.6f, 10.f }, 100.f, 1 },
        { { 10.f, 0.f, 25.f }, { 10.f, -0.6f, 25.f }, 45.f, 2 },
        { { 30.f, 0.f, 10.f }, { 30.f, -0.6f, 10.f }, 80.f, 2 }
    };

    const uintptr_t block = allocBlock(0x40);
    const uintptr_t list = allocBlock(0x100);
    const uintptr_t array = allocBlock(0x100);
    if (!block || !list || !array) return 2;

    uintptr_t roots[3]{};
    uintptr_t heads[3]{};
    uintptr_t healths[3]{};
    for (size_t i = 0; i < 3; ++i) {
        roots[i] = makePlayer(ofs, specs[i], heads[i], healths[i]);
        if (!roots[i]) return 2;
    }

    pokePtr(block + ofs.myPlayer, roots[0]);
    pokePtr(block + ofs.allPlayers, list);
    pokePtr(list + ofs.listItems, array);
    pokeI32(list + ofs.listSize, 3);
    pokeI32(array + ofs.arrayLength, 3);
    for (size_t i = 0; i < 3; ++i)
        pokePtr(array + ofs.arrayData + sizeof(uintptr_t) * i, roots[i]);

    // PlayerMovement fallback: pitch in radians and a yaw-90 head quaternion,
    // plus the PlayerRoot position field, so the camera can resolve without a
    // matrix or a transform chain.
    const uintptr_t movement = allocBlock(0x100);
    if (!movement) return 2;
    pokePtr(roots[0] + ofs.playerMovement, movement);
    pokeF32(movement + ofs.movementPitch, 0.2f);
    pokeF32(movement + ofs.movementHead, 0.f);
    pokeF32(movement + ofs.movementHead + 4, 0.70710678f);
    pokeF32(movement + ofs.movementHead + 8, 0.f);
    pokeF32(movement + ofs.movementHead + 12, 0.70710678f);
    pokeVec(roots[0] + 0x110, { 10.f, 0.f, 10.f });

    const uintptr_t controller = allocBlock(0x100);
    const uintptr_t camera = allocBlock(kArenaBlock);
    if (!controller || !camera) return 2;

    pokePtr(roots[0] + ofs.cameraController, controller);
    pokePtr(controller + ofs.cameraObject, camera);

    // Rows of a Unity world-to-camera matrix. The origin is R^T negated, so the
    // translation column is -R * origin and the basis stays orthonormal.
    const wraith::Vec3 origin = farCamera ? wraith::Vec3{ 900.f, 500.f, 900.f }
                                          : wraith::Vec3{ 10.f, 1.6f, 10.f };
    const float r[3]{ 1.f, 0.f, 0.f };
    const float u[3]{ 0.f, 1.f, 0.f };
    const float f[3]{ 0.f, 0.f, -1.f };
    const float tx = -(r[0] * origin.x + u[0] * origin.y + f[0] * origin.z);
    const float ty = -(r[1] * origin.x + u[1] * origin.y + f[1] * origin.z);
    const float tz = -(r[2] * origin.x + u[2] * origin.y + f[2] * origin.z);

    const uintptr_t matrix = camera + ofs.cameraMatrix;
    const float rows[12] = {
        r[0], r[1], r[2], tx,
        u[0], u[1], u[2], ty,
        f[0], f[1], f[2], tz
    };
    for (int i = 0; i < 12; ++i) pokeF32(matrix + static_cast<uintptr_t>(i) * 4, rows[i]);

    g_static_block = block;

    std::ofstream handshake(handshakePath, std::ios::binary | std::ios::trunc);
    if (!handshake) return 3;
    handshake << "version=1\n";
    handshake << "pid=" << GetCurrentProcessId() << "\n";
    handshake << "base=" << base << "\n";
    handshake << "rva=" << rva << "\n";
    handshake << "static_block=" << block << "\n";
    handshake << "local=" << roots[0] << "\n";
    handshake << "head=" << heads[0] << "\n";
    handshake << "camera_object=" << camera << "\n";
    handshake << "health_object=" << healths[0] << "\n";
    handshake << "camera_origin=" << origin.x << " " << origin.y << " " << origin.z << "\n";
    handshake << "local_head=" << specs[0].head.x << " " << specs[0].head.y << " "
              << specs[0].head.z << "\n";
    handshake << "patch_rva="
              << static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&g_patch_bytes[0]) - base)
              << "\n";
    handshake << "players=3\n";
    handshake << "ready=1\n";
    handshake.close();

    // Stay alive until the parent drops the stop file, with a hard ceiling so a
    // crashed test never leaves a fixture process behind.
    const std::string stopPath = handshakePath + ".stop";
    for (size_t i = 0; i < kChildLifeSeconds * 20; ++i) {
        const DWORD attributes = GetFileAttributesA(stopPath.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return 0;
}

bool start(FixtureProcess& arena, const std::string& tag, bool farCamera)
{
    arena.handshakePath = exeDir() + "fixture_" + tag + ".handshake";
    arena.stopPath = arena.handshakePath + ".stop";
    DeleteFileW(widen(arena.handshakePath).c_str());
    DeleteFileW(widen(arena.stopPath).c_str());

    wchar_t exe[MAX_PATH]{};
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH)) return false;

    std::wstring command = L"\"" + std::wstring(exe) + L"\" --fixture \""
        + widen(arena.handshakePath) + L"\" " + (farCamera ? L"far" : L"near");

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION info{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW, nullptr, nullptr, &startup, &info)) {
        std::printf("[fixture] CreateProcess failed (%lu)\n", GetLastError());
        return false;
    }

    std::map<std::string, std::string> values;
    for (size_t i = 0; i < kProbeTimeoutMs / 50; ++i) {
        values = readHandshake(arena.handshakePath);
        if (values.count("ready")) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    if (!values.count("ready")) {
        std::printf("[fixture] no handshake after %zums\n", kProbeTimeoutMs);
        TerminateProcess(info.hProcess, 1);
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
        return false;
    }

    arena.child = info.hProcess;
    arena.offsets = makeOffsets(static_cast<uint32_t>(parseHex(values, "rva")));

    const DWORD pid = static_cast<DWORD>(parseHex(values, "pid"));
    if (!arena.process.attachPid(pid)) {
        std::printf("[fixture] attach to pid %lu failed (%lu)\n",
            static_cast<unsigned long>(pid), GetLastError());
        TerminateProcess(info.hProcess, 1);
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
        arena.child = nullptr;
        return false;
    }
    CloseHandle(info.hThread);

    arena.answers.staticBlock = parseHex(values, "static_block");
    arena.answers.local = parseHex(values, "local");
    arena.answers.headTransform = parseHex(values, "head");
    arena.answers.cameraObject = parseHex(values, "camera_object");
    arena.answers.healthObject = parseHex(values, "health_object");
    arena.answers.players = static_cast<size_t>(std::strtoul(values["players"].c_str(), nullptr, 10));
    arena.answers.patchRva = static_cast<uint32_t>(parseHex(values, "patch_rva"));
    parseVec(values, "camera_origin", arena.answers.cameraOrigin);
    parseVec(values, "local_head", arena.answers.localHead);

    return arena.answers.staticBlock != 0 && arena.answers.local != 0;
}

void stop(FixtureProcess& arena)
{
    if (!arena.child) return;

    std::ofstream stop(arena.stopPath, std::ios::binary | std::ios::trunc);
    stop.close();

    const HANDLE child = static_cast<HANDLE>(arena.child);
    if (WaitForSingleObject(child, 5000) != WAIT_OBJECT_0) TerminateProcess(child, 0);
    CloseHandle(child);
    arena.child = nullptr;

    arena.process.detach();
    DeleteFileW(widen(arena.handshakePath).c_str());
    DeleteFileW(widen(arena.stopPath).c_str());
}

} // namespace fixture
