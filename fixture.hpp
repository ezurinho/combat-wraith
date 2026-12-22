#pragma once

#include "memory.hpp"
#include "sdk.hpp"

#include <cstdint>
#include <string>

// A second copy of the test binary hosts an arena shaped like an IL2CPP process:
// a module-resident static block slot, a List<Player> with an array object, mob
// views, transforms with quaternion/position/scale, a PlayerHealth object and a
// camera controller whose matrix derives the camera origin. The parent attaches
// with the real Process code, so bootstrap/readPlayers/findHealth/findCamera run
// against ReadProcessMemory instead of a mock.
namespace fixture {

struct Answers {
    uintptr_t staticBlock = 0;
    uintptr_t local = 0;
    uintptr_t headTransform = 0;
    uintptr_t cameraObject = 0;
    uintptr_t healthObject = 0;
    wraith::Vec3 cameraOrigin{};
    wraith::Vec3 localHead{};
    size_t players = 0;
    uint32_t patchRva = 0;
};

// Same numbers for both sides: the child lays memory out with these and the
// parent reads it back with the same set.
wraith::Offsets makeOffsets(uint32_t rootStaticRva);

// Child entry: builds the arena, writes the handshake, waits for the stop file.
int serve(const std::string& handshakePath, bool farCamera);

struct FixtureProcess {
    wraith::Process process;
    wraith::Offsets offsets;
    Answers answers;
    void* child = nullptr;
    std::string handshakePath;
    std::string stopPath;
};

bool start(FixtureProcess& arena, const std::string& tag, bool farCamera);
void stop(FixtureProcess& arena);

} // namespace fixture
