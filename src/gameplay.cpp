#include "app.hpp"

#include <windows.h>

#include <chrono>
#include <cmath>
#include <thread>

namespace app {

State readState(wraith::Game& game)
{
    State st;
    st.me = game.localPlayer();
    st.listOk = game.readPlayers(st.players);
    st.roots = game.rootCount();
    st.listPtr = game.listPtr();
    st.listSize = game.listSize();
    st.camera = game.camera(st.players);
    return st;
}

namespace {

struct Target {
    bool found = false;
    uintptr_t root = 0;
    wraith::Vec3 head{};
    float screenDistance = 1e9f;
};

Target pickTarget(const std::vector<wraith::Player>& players, const wraith::Camera& cam,
    uintptr_t me, float maxScreenDistance, float maxDistance, int myTeam)
{
    Target best{};
    const float cx = static_cast<float>(cam.width) * 0.5f;
    const float cy = static_cast<float>(cam.height) * 0.5f;

    for (const auto& p : players) {
        if (p.root == me || !p.hasHead) continue;
        if (gSet.teamCheck.load() && p.team != 0 && p.team == myTeam) continue;
        if (maxDistance > 0.f && p.distance > maxDistance) continue;

        float sx = 0.f, sy = 0.f;
        if (!wraith::worldToScreen(cam, p.head, sx, sy)) continue;

        const float dx = sx - cx;
        const float dy = sy - cy;
        const float dist = std::sqrt(dx * dx + dy * dy);
        if (dist > maxScreenDistance || dist >= best.screenDistance) continue;

        best.found = true;
        best.root = p.root;
        best.head = p.head;
        best.screenDistance = dist;
    }
    return best;
}

void moveMouse(int dx, int dy)
{
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dx = dx;
    input.mi.dy = dy;
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &input, sizeof(INPUT));
}

void click()
{
    INPUT down{};
    down.type = INPUT_MOUSE;
    down.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    SendInput(1, &down, sizeof(INPUT));

    std::this_thread::sleep_for(std::chrono::milliseconds(8));

    INPUT up{};
    up.type = INPUT_MOUSE;
    up.mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(1, &up, sizeof(INPUT));
}

float wrapDegrees(float value)
{
    while (value > 180.f) value -= 360.f;
    while (value < -180.f) value += 360.f;
    return value;
}

} // namespace

void aimStep(wraith::Game& game, wraith::Camera cam, uintptr_t me,
    const std::vector<wraith::Player>& players)
{
    gAimTarget = 0;
    if (gMenuOpen.load()) return;
    if (!gSet.aimbot.load()) return;
    const bool aimKeyDown = keyDown(gSet.aimKey.load());
    if (gSet.aimToggle.load()) {
        // Toggle mode: each press flips the aim latch, the key does not need
        // to stay down while the mouse moves.
        static bool aimLatched = false;
        static bool aimKeyWasDown = false;
        if (aimKeyDown && !aimKeyWasDown) aimLatched = !aimLatched;
        aimKeyWasDown = aimKeyDown;
        if (!aimLatched) return;
    } else {
        if (!aimKeyDown) return;
    }

    cam.width = gScreenWidth.load();
    cam.height = gScreenHeight.load();
    if (!cam.valid || cam.width <= 0) return;

    const Target target = pickTarget(players, cam, me, gSet.aimFov.load(),
        gSet.maxDistance.load(), wraith::teamOf(players, me));
    if (!target.found) return;
    gAimTarget = target.root;

    const wraith::Vec3 dir = wraith::normalize(target.head - cam.origin);
    const float desiredYaw = std::atan2(dir.x, dir.z) * 180.f / 3.14159265f;
    const float desiredPitch = -std::asin(dir.y) * 180.f / 3.14159265f;

    if (gSet.aimMethod.load() == 1) {
        const auto& offsets = game.offsets();
        // Both chains must exist before either write, so a half-configured
        // offsets.json never writes yaw and then falls back to the mouse.
        if (offsets.hasWriteChains()
            && game.writeAngle(offsets.writeYawChain, me, desiredYaw)
            && game.writeAngle(offsets.writePitchChain, me, desiredPitch)) {
            return;
        }
    }

    const float aspect = static_cast<float>(cam.width) / static_cast<float>(cam.height);
    const float tanHalfY = std::tan(cam.fovY * 0.5f * 3.14159265f / 180.f);
    const float tanHalfX = tanHalfY * aspect;
    const float smoothX = gSet.aimSmooth.load() < 1.f ? 1.f : gSet.aimSmooth.load();
    const float smoothY = gSet.aimSmoothY.load() < 1.f ? 1.f : gSet.aimSmoothY.load();

    const float px = std::tan(wrapDegrees(desiredYaw - cam.yaw) * 3.14159265f / 180.f)
        / tanHalfX * (static_cast<float>(cam.width) * 0.5f) / smoothX;
    const float py = std::tan(wrapDegrees(desiredPitch - cam.pitch) * 3.14159265f / 180.f)
        / tanHalfY * (static_cast<float>(cam.height) * 0.5f) / smoothY;

    const int dx = static_cast<int>(std::lround(px));
    const int dy = static_cast<int>(std::lround(py));
    if (dx != 0 || dy != 0) moveMouse(dx, dy);
}

void triggerStep(wraith::Camera cam, uintptr_t me, const std::vector<wraith::Player>& players)
{
    if (gMenuOpen.load()) return;
    if (!gSet.triggerbot.load() || !keyDown(gSet.triggerKey.load())) return;

    cam.width = gScreenWidth.load();
    cam.height = gScreenHeight.load();
    if (!cam.valid) return;

    static auto lastShot = std::chrono::steady_clock::now()
        - std::chrono::seconds(10);
    const int delay = gSet.triggerDelay.load() < 0 ? 0 : gSet.triggerDelay.load();
    if (std::chrono::steady_clock::now() - lastShot < std::chrono::milliseconds(delay)) return;

    if (pickTarget(players, cam, me, gSet.triggerRadius.load(),
            gSet.maxDistance.load(), wraith::teamOf(players, me)).found) {
        click();
        lastShot = std::chrono::steady_clock::now();
    }
}

void cheatLoop(wraith::Game& game)
{
    auto next = std::chrono::steady_clock::now();
    while (!gStop.load()) {
        // The overlay is the only consumer while the menu is open, and it draws
        // at 60 fps. Polling memory at 125 Hz there only burns CPU; keep the
        // fast path for aim and trigger when the menu is closed.
        const auto interval = std::chrono::milliseconds(gMenuOpen.load() ? 40 : 8);
        const auto now = std::chrono::steady_clock::now();
        if (next < now) next = now;
        next += interval;

        State st = readState(game);
        {
            wraith::Camera probe{};
            gCameraMatrix = game.cameraBasis(probe);
        }
        if (st.listOk) {
            {
                std::lock_guard<std::mutex> lock(gSnapshot.mtx);
                gSnapshot.state = st;
                gSnapshot.ready = true;
            }
            aimStep(game, st.camera, st.me, st.players);
            triggerStep(st.camera, st.me, st.players);
        }

        std::this_thread::sleep_until(next);
    }
}

} // namespace app
