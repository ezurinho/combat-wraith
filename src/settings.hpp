#pragma once

#include <atomic>

// Settings and virtual-key numbers with no Windows header. The menu, the
// settings loader and the software preview all use this file, so a Linux build
// can read the same values the overlay uses.

namespace app {

namespace key {
inline constexpr int mouseLeft = 0x01;
inline constexpr int mouseRight = 0x02;
inline constexpr int mouseMiddle = 0x04;
inline constexpr int mouse4 = 0x05;
inline constexpr int mouse5 = 0x06;
inline constexpr int escape = 0x1B;
inline constexpr int insert = 0x2D;
} // namespace key

struct Settings {
    std::atomic<int> menuKey{ key::insert };
    std::atomic<int> aimKey{ key::mouseRight };
    std::atomic<int> triggerKey{ key::mouse5 };
    std::atomic<bool> esp{ true };
    std::atomic<bool> box{ true };
    std::atomic<bool> healthBar{ true };
    std::atomic<bool> distance{ true };
    std::atomic<bool> snaplines{ false };
    std::atomic<bool> teamCheck{ true };
    std::atomic<bool> aimbot{ false };
    std::atomic<bool> triggerbot{ false };
    std::atomic<int> aimMethod{ 0 };
    std::atomic<float> aimFov{ 140.f };
    std::atomic<float> aimSmooth{ 8.f };
    std::atomic<float> maxDistance{ 400.f };
    std::atomic<float> triggerRadius{ 3.f };
    std::atomic<bool> radar{ true };
    std::atomic<float> radarSize{ 160.f };
    std::atomic<float> radarRange{ 120.f };
    std::atomic<bool> radarCone{ true };
    std::atomic<bool> hud{ true };
    std::atomic<bool> fovCircle{ true };
    std::atomic<int> triggerDelay{ 120 };
};

extern Settings gSet;

} // namespace app
