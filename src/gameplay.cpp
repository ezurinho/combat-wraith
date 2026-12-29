#include "aim_curve.hpp"
#include "app.hpp"
#include "targetinfo.hpp"

#include <windows.h>

#include <chrono>
#include <cmath>
#include <thread>
#include <unordered_map>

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

// 1.65.0: mouse blend. The aim loop subtracts the steps it sent from the raw
// mouse counters, so only the hand movement is left.
long long gSentMouseX = 0;
long long gSentMouseY = 0;

void moveMouse(int dx, int dy)
{
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dx = dx;
    input.mi.dy = dy;
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &input, sizeof(INPUT));
    gSentMouseX += dx;
    gSentMouseY += dy;
}

void mouseDown()
{
    INPUT down{};
    down.type = INPUT_MOUSE;
    down.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    SendInput(1, &down, sizeof(INPUT));
}

void mouseUp()
{
    INPUT up{};
    up.type = INPUT_MOUSE;
    up.mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(1, &up, sizeof(INPUT));
}

// 1.43.0: the held mouse button and the time it goes up. The trigger hold
// time keeps the button down across ticks, so the aim never waits on a sleep.
bool gMouseHeld = false;
std::chrono::steady_clock::time_point gMouseReleaseAt{};

double msSinceEpoch(std::chrono::steady_clock::time_point at)
{
    return std::chrono::duration<double, std::milli>(at.time_since_epoch()).count();
}

void releaseMouseIfDue(std::chrono::steady_clock::time_point now)
{
    if (!gMouseHeld) return;
    if (!wraith::triggerReleaseDue(msSinceEpoch(now), msSinceEpoch(gMouseReleaseAt))) return;
    mouseUp();
    gMouseHeld = false;
}

float wrapDegrees(float value)
{
    while (value > 180.f) value -= 360.f;
    while (value < -180.f) value += 360.f;
    return value;
}

// 1.36.0: a small random value from -1 to 1 for the smooth variation. The
// sequence is fixed, so the aim never depends on the system clock.
float nextAimRoll()
{
    static unsigned int state = 0x9E3779B9u;
    state = state * 1664525u + 1013904223u;
    return static_cast<float>((state >> 8) & 0xFFFFu) / 32767.5f - 1.f;
}

} // namespace

void aimStep(wraith::Game& game, wraith::Camera cam, uintptr_t me,
    const std::vector<wraith::Player>& players)
{
    gAimTarget = 0;
    static bool aimLatched = false;
    static bool aimKeyWasDown = false;
    static bool aimWasActive = false;
    static auto aimStart = std::chrono::steady_clock::now();
    // 1.48.0: aim hold and the rolled start delay for this activation.
    static bool aimHolding = false;
    static std::chrono::steady_clock::time_point aimReleaseAt{};
    static int aimWaitMs = 0;
    static wraith::StickyTarget sticky{};
    // 1.45.0: the last locked target, so a new lock can roll a fast flick.
    static uintptr_t lastTarget = 0;
    // 1.46.0: when the locked target last changed, for the switch pause.
    static double switchAtMs = 0.0;
    // 1.61.0: aim spring speed and the last tick time, so the spring step
    // knows how much time passed.
    static float springVelX = 0.f;
    static float springVelY = 0.f;
    static double lastTickMs = 0.0;
    // 1.64.0: bone blend. When the bone changes, the aim point moves from the
    // old bone point to the new one over bone blend ms.
    static int lastBone = -1;
    static int blendFromBone = -1;
    static uintptr_t boneRoot = 0;
    static double boneChangedMs = 0.0;
    static wraith::Vec3 boneFrom{};
    // 1.65.0: lock page state. aim once stops after one pull; lock one keeps
    // the first target of the press; loss grace keeps the last target for a
    // moment after it drops; mouse blend watches the hand movement.
    static bool aimOnceDone = false;
    static uintptr_t lockRoot = 0;
    static uintptr_t lostRoot = 0;
    static double lostAtMs = 0.0;
    static long long lastUserX = 0;
    static long long lastUserY = 0;
    static double lastUserMoveMs = 0.0;
    // 1.39.0: aim prediction. Keep the last body point and time of every
    // player, so the aim can lead a moving target. The table updates on every
    // tick, even while the menu is open, so the first aim tick has a speed.
    struct Track {
        wraith::Vec3 pos{};
        double ms = 0.0;
    };
    static std::unordered_map<uintptr_t, Track> tracks;
    static std::unordered_map<uintptr_t, wraith::Vec3> speeds;
    const auto now = std::chrono::steady_clock::now();
    const double nowMs = std::chrono::duration<double, std::milli>(now.time_since_epoch()).count();
    // 1.63.0: bone cycle. The aim bone steps through head, neck and chest
    // every bone cycle ms; 0 keeps the picked bone. The renderer and the
    // trigger read the same bone from gAimBone.
    const int aimBone = wraith::boneCycleIndex(gSet.aimPoint.load(), gSet.boneCycle.load(), nowMs);
    gAimBone = aimBone;
    speeds.clear();
    // 1.59.0: drop old tracks, so the table never grows across matches.
    for (auto it = tracks.begin(); it != tracks.end();) {
        if (nowMs - it->second.ms > 10000.0) it = tracks.erase(it);
        else ++it;
    }
    for (const auto& p : players) {
        if (p.root == 0 || p.root == me) continue;
        const auto it = tracks.find(p.root);
        if (it != tracks.end()) {
            const wraith::LeadVec v = wraith::aimVelocity(
                { it->second.pos.x, it->second.pos.y, it->second.pos.z },
                { p.body.x, p.body.y, p.body.z }, nowMs - it->second.ms);
            if (v.x != 0.f || v.y != 0.f || v.z != 0.f)
                speeds[p.root] = wraith::Vec3{ v.x, v.y, v.z };
        }
        tracks[p.root] = Track{ p.body, nowMs };
    }
    // 1.64.0: aim key 2 works like the aim key.
    const int aimKey2 = gSet.aimKey2.load();
    const bool aimKeyDown = keyDown(gSet.aimKey.load())
        || (aimKey2 > 0 && keyDown(aimKey2));
    // 1.66.0: trigger key 2 works like the trigger key.
    const int triggerKey2 = gSet.triggerKey2.load();
    const bool triggerKeyDown = keyDown(gSet.triggerKey.load())
        || (triggerKey2 > 0 && keyDown(triggerKey2));
    // The menu, panic hide and the aimbot switch all drop the toggle latch,
    // so closing the menu never resumes an aim the user did not ask for. The
    // key state keeps tracking, so a held key does not count as a new press.
    if (gMenuOpen.load() || gPanic.load() || !gSet.aimbot.load()) {
        aimLatched = false;
        aimKeyWasDown = aimKeyDown;
        aimWasActive = false;
        aimHolding = false;
        gAimActive = false;
        sticky = wraith::StickyTarget{};
        lastTarget = 0;
        springVelX = 0.f;
        springVelY = 0.f;
        lastBone = -1;
        blendFromBone = -1;
        boneRoot = 0;
        gAimBonePrev = -1;
        gAimBoneBlend = 100;
        aimOnceDone = false;
        lockRoot = 0;
        lostRoot = 0;
        lostAtMs = 0.0;
        return;
    }
    // 1.41.0: activation mode. 0 aim key (hold or toggle), 1 either key,
    // 2 always on. Toggle mode flips the latch on each aim key press.
    const bool active = wraith::aimActive(gSet.aimMode.load(), gSet.aimToggle.load(),
        aimKeyDown, triggerKeyDown, aimLatched, aimKeyWasDown);
    aimKeyWasDown = aimKeyDown;
    // 1.48.0: aim hold. After the key goes up the aim keeps moving for a
    // moment, so a quick tap still lands a short correction.
    if (!active && aimWasActive && gSet.aimHoldMs.load() > 0) {
        if (!aimHolding) {
            aimHolding = true;
            aimReleaseAt = now + std::chrono::milliseconds(
                wraith::clampAimHold(gSet.aimHoldMs.load()));
        }
    }
    const bool holding = !active && aimHolding
        && wraith::aimHoldReady(nowMs, msSinceEpoch(aimReleaseAt));
    if (!active && !holding) {
        aimHolding = false;
        aimWasActive = false;
        gAimActive = false;
        sticky = wraith::StickyTarget{};
        lastTarget = 0;
        springVelX = 0.f;
        springVelY = 0.f;
        lastBone = -1;
        blendFromBone = -1;
        boneRoot = 0;
        gAimBonePrev = -1;
        gAimBoneBlend = 100;
        aimOnceDone = false;
        lockRoot = 0;
        lostRoot = 0;
        lostAtMs = 0.0;
        return;
    }
    if (active) aimHolding = false;
    gAimActive = true;
    if (!aimWasActive) {
        aimWasActive = true;
        aimStart = now;
        sticky = wraith::StickyTarget{};
        springVelX = 0.f;
        springVelY = 0.f;
        lastTickMs = nowMs;
        aimOnceDone = false;
        lockRoot = 0;
        lostRoot = 0;
        lostAtMs = 0.0;
        // 1.48.0: start delay variance. Each start rolls its own extra wait.
        aimWaitMs = wraith::aimDelayWaitMs(gSet.aimDelayMs.load(), gSet.aimDelayVar.load(),
            (nextAimRoll() + 1.f) * 0.5f);
    }
    // 1.65.0: mouse blend. Compare the raw mouse counters with the steps the
    // aim sent, so only the hand movement is left. Any change counts as a
    // move and keeps the aim awake for the blend window.
    {
        const long long userX = gRawMouseDx.load() - gSentMouseX;
        const long long userY = gRawMouseDy.load() - gSentMouseY;
        if (userX != lastUserX || userY != lastUserY) lastUserMoveMs = nowMs;
        lastUserX = userX;
        lastUserY = userY;
    }
    // 1.35.0: start delay. The aim waits a moment after the key goes down.
    const double elapsedMs = std::chrono::duration<double, std::milli>(now - aimStart).count();
    if (!wraith::aimDelayReady(elapsedMs, aimWaitMs)) return;
    // 1.65.0: aim time. The aim corrects for this long after the key goes
    // down, then stops until the next press. 0 keeps the whole press.
    if (!wraith::aimTimeReady(elapsedMs, gSet.aimTime.load())) return;

    cam.width = gScreenWidth.load();
    cam.height = gScreenHeight.load();
    if (!cam.valid || cam.width <= 0) return;

    const int myTeam = gSet.teamCheck.load() ? wraith::teamOf(players, me) : 0;
    // 1.41.0: aim range. 0 uses the ESP max distance.
    const float range = wraith::aimRange(gSet.aimDistance.load(), gSet.maxDistance.load());
    // 1.35.0: aim point and sticky target. The sticky hold keeps the current
    // target for a moment before it switches to a better one.
    // 1.44.0: the sticky FOV keeps the locked target past the FOV edge.
    // 1.47.0: lock strictness and closest bone.
    // 1.50.0: aim 360 ignores the FOV circle and picks any target on screen.
    // 1.58.0: aim fov scale keeps the same angle when the camera fov changes.
    const float baseFov = gSet.aimFov.load();
    // 1.63.0: target filters and dynamic fov. The filter is shared with the
    // trigger; the dynamic fov grows when an enemy is close.
    // 1.64.0: the precision key shrinks the fov while it is held.
    wraith::TargetFilter filter;
    filter.focusDowned = gSet.focusDowned.load();
    filter.minDistance = static_cast<float>(gSet.minDistance.load());
    filter.healthFilter = gSet.healthFilter.load();
    filter.filterHealth = gSet.filterHealth.load();
    const int precisionKey = gSet.precisionKey.load();
    const bool precisionHeld = precisionKey > 0 && keyDown(precisionKey);
    const float nearest = gSet.dynamicFov.load()
        ? wraith::nearestEnemyDistance(players, me, myTeam, gSet.focusDowned.load()) : 0.f;
    const float aimFov = wraith::effectiveAimFov(baseFov, cam.fovY, gSet.aimFovScale.load(),
        gSet.dynamicFov.load(), nearest, gSet.dynamicRange.load(), gSet.dynamicMax.load(),
        precisionHeld, gSet.precisionFov.load());
    // 1.59.0: the fov centre can move and the fov can be an ellipse; the aim
    // pick uses the same centre and shape the ring draws.
    // 1.65.0: lock one keeps the first target of the press; loss grace keeps
    // the last target for a moment after it drops and blocks other targets.
    const int graceMs = gSet.lossGrace.load();
    uintptr_t onlyRoot = 0;
    if (gSet.lockOne.load() && lockRoot != 0) {
        onlyRoot = lockRoot;
    } else if (lostRoot != 0) {
        if (wraith::lossGraceActive(graceMs, nowMs, lostAtMs)) onlyRoot = lostRoot;
        else { lostRoot = 0; lostAtMs = 0.0; }
    }
    const wraith::AimPick target = wraith::pickAimTargetSticky(players, cam, me,
        wraith::aimFovFor(gSet.aim360.load(), aimFov), range, myTeam,
        gSet.aimPriority.load(),
        aimBone, sticky, nowMs, gSet.aimStickyMs.load(),
        gSet.aimStickPct.load(), gSet.aimLockPct.load(), gSet.aimClosest.load(),
        static_cast<float>(gSet.fovOffsetX.load()), static_cast<float>(gSet.fovOffsetY.load()),
        gSet.fovHeight.load(), filter, static_cast<float>(gSet.closeLock.load()), onlyRoot);
    if (!target.found) {
        if (lastTarget != 0 && lostRoot == 0 && graceMs > 0) {
            lostRoot = lastTarget;
            lostAtMs = nowMs;
        }
        lastTarget = 0;
        lastBone = -1;
        blendFromBone = -1;
        boneRoot = 0;
        gAimBonePrev = -1;
        gAimBoneBlend = 100;
        return;
    }
    if (lostRoot != 0) { lostRoot = 0; lostAtMs = 0.0; }
    if (gSet.lockOne.load() && lockRoot == 0) lockRoot = target.root;
    gAimTarget = target.root;
    // 1.45.0: a new target lock can roll a fast flick for this tick.
    // 1.46.0: a switch from one target to another can pause the aim first.
    const bool newLock = target.root != lastTarget;
    const bool switched = lastTarget != 0 && newLock;
    if (newLock) gSessionLocks = gSessionLocks.load() + 1;
    if (switched) switchAtMs = nowMs;
    lastTarget = target.root;
    if (switched && !wraith::aimSwitchReady(nowMs - switchAtMs, gSet.aimSwitchMs.load())) {
        // 1.62.0: a switch pause drops the old spring speed, so the new target
        // starts from rest instead of carrying the last target's momentum.
        springVelX = 0.f;
        springVelY = 0.f;
        return;
    }

    // 1.39.0: lead a moving target by its speed times the prediction time.
    wraith::Vec3 aimPoint = target.point;
    // 1.49.0: random bone. Each new lock picks one of the five bones, so the
    // aim point moves around the body. Closest bone still wins when it is on.
    if (newLock && gSet.aimRandomBone.load() && !gSet.aimClosest.load()
        && gSet.boneCycle.load() <= 0) {
        const int bone = wraith::randomBone((nextAimRoll() + 1.f) * 0.5f);
        for (const auto& p : players) {
            if (p.root != target.root) continue;
            if (!p.hasHead && !p.hasBody) break;
            const wraith::Vec3 head = p.hasHead ? p.head : p.body;
            const wraith::Vec3 body = p.hasBody ? p.body : p.head;
            aimPoint = wraith::aimBonePoint(head, body, bone);
            // 1.64.0: the marks and the trigger follow the random bone too.
            gAimBone = bone;
            break;
        }
    }
    const int leadMs = gSet.aimPrediction.load();
    if (leadMs > 0) {
        const auto it = speeds.find(target.root);
        if (it != speeds.end()) {
            const wraith::LeadVec lead = wraith::aimLeadPoint(
                { aimPoint.x, aimPoint.y, aimPoint.z },
                { it->second.x, it->second.y, it->second.z }, leadMs);
            aimPoint = wraith::Vec3{ lead.x, lead.y, lead.z };
        }
    }
    // 1.64.0: bone blend. A bone change starts a blend from the old bone
    // point to the new one, so the aim glides between bones.
    if (aimBone != lastBone || target.root != boneRoot) {
        if (lastBone >= 0 && target.root == boneRoot && lastBone != aimBone) {
            blendFromBone = lastBone;
            for (const auto& p : players) {
                if (p.root != target.root) continue;
                if (!p.hasHead && !p.hasBody) break;
                const wraith::Vec3 head = p.hasHead ? p.head : p.body;
                const wraith::Vec3 body = p.hasBody ? p.body : p.head;
                boneFrom = wraith::aimBonePoint(head, body, lastBone);
                break;
            }
        } else {
            blendFromBone = -1;
            boneFrom = aimPoint;
        }
        boneChangedMs = nowMs;
        lastBone = aimBone;
        boneRoot = target.root;
    }
    const float blendT = wraith::boneBlendT(nowMs - boneChangedMs, gSet.boneBlend.load());
    if (blendT < 1.f) {
        aimPoint.x = boneFrom.x + (aimPoint.x - boneFrom.x) * blendT;
        aimPoint.y = boneFrom.y + (aimPoint.y - boneFrom.y) * blendT;
        aimPoint.z = boneFrom.z + (aimPoint.z - boneFrom.z) * blendT;
    }
    gAimBonePrev = blendT < 1.f ? blendFromBone : -1;
    gAimBoneBlend = static_cast<int>(std::lround(blendT * 100.f));

    const wraith::Vec3 dir = wraith::normalize(aimPoint - cam.origin);
    const float desiredYaw = std::atan2(dir.x, dir.z) * 180.f / 3.14159265f;
    const float desiredPitch = -std::asin(dir.y) * 180.f / 3.14159265f;

    if (gSet.aimMethod.load() == 1) {
        const auto& offsets = game.offsets();
        // Both chains must exist before either write, so a half-configured
        // offsets.json never writes yaw and then falls back to the mouse.
        if (offsets.hasWriteChains()
            && game.writeAngles(offsets.writeYawChain, offsets.writePitchChain, me,
                desiredYaw, desiredPitch)) {
            return;
        }
    }

    const float aspect = static_cast<float>(cam.width) / static_cast<float>(cam.height);
    const float tanHalfY = std::tan(cam.fovY * 0.5f * 3.14159265f / 180.f);
    const float tanHalfX = tanHalfY * aspect;
    // 1.36.0: smooth variation moves the smoothing value up or down a little
    // each tick, so the aim path is not a perfect line.
    const int smoothVar = gSet.aimSmoothVar.load();
    float smoothX = wraith::aimSmoothWithVariation(gSet.aimSmooth.load(), smoothVar, nextAimRoll());
    float smoothY = wraith::aimSmoothWithVariation(gSet.aimSmoothY.load(), smoothVar, nextAimRoll());
    // 1.45.0: aim flick. On a new target lock a roll can snap with smooth 1
    // for this tick, so the aim jumps to the target instead of gliding.
    const bool flick = newLock && wraith::aimFlickRoll(gSet.aimFlick.load(),
        (nextAimRoll() + 1.f) * 0.5f);
    if (flick) {
        smoothX = 1.f;
        smoothY = 1.f;
    }

    // 1.43.0: aim jitter adds a small random offset to both axes, so the
    // path is not a perfect line. 0 keeps the old error.
    // 1.47.0: aim tremor adds a slow hand wobble on both axes.
    const int jitterPx = gSet.aimJitter.load();
    const int tremorPx = gSet.aimTremor.load();
    // 1.49.0: the horizontal offset shifts the horizontal error: positive
    // aims right.
    const float errorX = wraith::aimOffsetError(
        std::tan(wrapDegrees(desiredYaw - cam.yaw) * 3.14159265f / 180.f)
            / tanHalfX * (static_cast<float>(cam.width) * 0.5f),
        gSet.aimOffsetX.load())
        + wraith::aimJitterPx(jitterPx, nextAimRoll())
        + wraith::aimTremorPx(tremorPx, nowMs, 0.f);
    // 1.36.0: the aim offset shifts the vertical error: positive aims lower.
    const float errorY = wraith::aimOffsetError(
        std::tan(wrapDegrees(desiredPitch - cam.pitch) * 3.14159265f / 180.f)
            / tanHalfY * (static_cast<float>(cam.height) * 0.5f),
        gSet.aimOffsetY.load())
        + wraith::aimJitterPx(jitterPx, nextAimRoll())
        + wraith::aimTremorPx(tremorPx, nowMs, 1.5707963f);
    // 1.65.0: aim once. After the aim reaches the target it stops until the
    // key goes up and down again.
    const float errorLen = std::sqrt(errorX * errorX + errorY * errorY);
    if (wraith::aimOnceBlocks(gSet.aimOnce.load(), aimOnceDone)) return;
    if (gSet.aimOnce.load()
        && wraith::aimOnceReached(errorLen, static_cast<float>(gSet.aimDeadzone.load()))) {
        aimOnceDone = true;
        return;
    }
    // 1.65.0: mouse blend. The aim only corrects while the hand moves the
    // mouse, so a still hand leaves the crosshair alone.
    if (!wraith::mouseBlendReady(gSet.mouseBlend.load(), nowMs, lastUserMoveMs)) return;
    // 1.42.0: the smoothing curve picks how much of the error one tick moves.
    // 1.61.0: aim spring moves the aim with a damped spring instead; the
    // speed carries across ticks and starts from rest on a new lock or a
    // flick. The old smooth step stays for every other case.
    const double tickDtMs = lastTickMs > 0.0 ? nowMs - lastTickMs : 8.0;
    lastTickMs = nowMs;
    if (newLock || !gSet.aimSpring.load()) {
        springVelX = 0.f;
        springVelY = 0.f;
    }
    // 1.61.0: aim strength scales the whole step and vertical scale scales
    // the vertical step, so the pull can be softer or leave the vertical
    // to the hand.
    // 1.62.0: the spring gets the scaled error, so its speed matches the real
    // mouse step and strength below 100 no longer makes it overshoot.
    const float strength = wraith::aimStrengthFactor(gSet.aimStrength.load());
    const float vertical = wraith::aimVerticalFactor(gSet.aimVertical.load());
    wraith::AimStep step;
    bool springScaled = false;
    if (gSet.aimSpring.load() && !flick) {
        const wraith::AimVec spring = wraith::aimSpringStep(errorX * strength,
            errorY * strength * vertical, springVelX, springVelY,
            static_cast<float>(tickDtMs), gSet.aimSettle.load(), gSet.aimDamping.load(),
            gSet.aimMaxStep.load(), gSet.aimDeadzone.load());
        step.dx = spring.dx;
        step.dy = spring.dy;
        springScaled = true;
    } else {
        step = wraith::aimStepPixels(errorX, errorY, smoothX, smoothY,
            gSet.aimMaxStep.load(), gSet.aimDeadzone.load(), gSet.aimSmoothMode.load(),
            gSet.aimEase.load());
    }
    // 1.41.0: aim curve bends the step while the error is large.
    const wraith::AimVec curved = wraith::aimCurveStep(step.dx, step.dy, gSet.aimCurve.load());
    // 1.44.0: overshoot. On a big snap the step can pass the target by a
    // small share, so the next tick corrects back.
    const float over = wraith::aimOvershootFactor(gSet.aimOvershoot.load(), errorLen,
        (nextAimRoll() + 1.f) * 0.5f);

    // 1.45.0: aim axis. Horizontal or vertical only drops the other axis.
    const wraith::AimStep axisStep = wraith::aimAxisStep(curved.dx * over,
        curved.dy * over, gSet.aimAxis.load());
    // 1.59.0: aim edge. The step fades near the fov ring; 100 keeps full
    // strength everywhere.
    float edgeFactor = 1.f;
    const int edgePct = gSet.aimEdge.load();
    if (edgePct < 100) {
        float tx = 0.f, ty = 0.f;
        if (wraith::worldToScreen(cam, aimPoint, tx, ty)) {
            const float fcx = static_cast<float>(cam.width) * 0.5f
                + static_cast<float>(gSet.fovOffsetX.load());
            const float fcy = static_cast<float>(cam.height) * 0.5f
                + static_cast<float>(gSet.fovOffsetY.load());
            const float rx = aimFov > 0.f ? aimFov : 1.f;
            const float ry = wraith::fovRadiusY(rx, gSet.fovHeight.load());
            const float norm = wraith::fovNormDistance(tx - fcx, ty - fcy, rx, ry);
            edgeFactor = wraith::aimEdgeFactor(norm, edgePct, gSet.aimEdgeCurve.load());
        }
    }
    // 1.61.0: aim strength scales the whole step and vertical scale scales
    // the vertical step, so the pull can be softer or leave the vertical
    // to the hand. The spring path already got the scaled error.
    const float dxScale = springScaled ? 1.f : strength;
    const float dyScale = springScaled ? 1.f : strength * vertical;
    // 1.65.0: max speed. A hard cap on the step in pixels per second, so a
    // big error can never move the mouse faster than a hand could.
    const wraith::AimStep capped = wraith::aimSpeedCap(
        axisStep.dx * edgeFactor * dxScale, axisStep.dy * edgeFactor * dyScale,
        gSet.aimSpeed.load(), tickDtMs);
    const int dx = static_cast<int>(std::lround(capped.dx));
    const int dy = static_cast<int>(std::lround(capped.dy));
    if (dx != 0 || dy != 0) moveMouse(dx, dy);
}

void triggerStep(wraith::Camera cam, uintptr_t me, const std::vector<wraith::Player>& players)
{
    static bool triggerLatched = false;
    static bool triggerKeyWasDown = false;
    static bool triggerWasReady = false;
    static bool triggerInside = false;
    static std::chrono::steady_clock::time_point insideSince{};
    // 1.61.0: the rolled react wait for the current entry.
    static int reactWaitMs = 0;
    // 1.63.0: the root the react wait was rolled for, so a new target under
    // the crosshair rolls a fresh wait even when the box never went empty.
    static uintptr_t reactRoot = 0;
    // 1.49.0: burst shots fired in the current burst and the pause end time.
    static int burstShots = 0;
    static std::chrono::steady_clock::time_point burstPauseUntil{};
    const auto now = std::chrono::steady_clock::now();
    // 1.43.0: the hold time keeps the button down across ticks. Release it
    // here first, so a trigger that turns off never leaves the button down.
    releaseMouseIfDue(now);
    // 1.66.0: trigger key 2 works like the trigger key.
    const int triggerKey2 = gSet.triggerKey2.load();
    const bool triggerKeyDown = keyDown(gSet.triggerKey.load())
        || (triggerKey2 > 0 && keyDown(triggerKey2));
    // 1.37.0: the menu, panic hide and the triggerbot switch all drop the
    // toggle latch, so closing the menu never resumes a trigger the user did
    // not ask for. The key state keeps tracking, so a held key is not a press.
    if (gMenuOpen.load() || gPanic.load() || !gSet.triggerbot.load()) {
        triggerLatched = false;
        triggerKeyWasDown = triggerKeyDown;
        triggerWasReady = false;
        triggerInside = false;
        burstShots = 0;
        burstPauseUntil = {};
        return;
    }
    // 1.42.0: trigger mode: 0 hold (or toggle per triggerToggle), 1 toggle,
    // 2 always on.
    const bool active = wraith::triggerActive(gSet.triggerMode.load(), gSet.triggerToggle.load(),
        triggerKeyDown, triggerLatched, triggerKeyWasDown);
    triggerKeyWasDown = triggerKeyDown;
    if (!active) {
        triggerWasReady = false;
        triggerInside = false;
        burstShots = 0;
        burstPauseUntil = {};
        return;
    }
    // 1.49.0: trigger block key. While the block key is held the trigger
    // holds its fire.
    const int blockVk = gSet.blockKey.load();
    if (wraith::triggerBlocked(blockVk, blockVk > 0 && keyDown(blockVk))) return;

    cam.width = gScreenWidth.load();
    cam.height = gScreenHeight.load();
    if (!cam.valid) return;

    // 1.45.0: trigger still. Fire only while the local player stands still.
    // The body point comes from the player list, or the camera origin when
    // the list has no local body.
    static wraith::LeadVec lastLocal{};
    static double lastLocalMs = 0.0;
    static bool haveLocal = false;
    wraith::LeadVec local{ cam.origin.x, cam.origin.y, cam.origin.z };
    for (const auto& p : players) {
        if (p.root == me) { local = { p.body.x, p.body.y, p.body.z }; break; }
    }
    const double localMs = msSinceEpoch(now);
    const bool still = !gSet.triggerStill.load() || !haveLocal
        || wraith::localStill(lastLocal, local, localMs - lastLocalMs);
    // 1.46.0: trigger grounded. A jump or a fall holds the shot.
    const bool grounded = !gSet.triggerGround.load() || !haveLocal
        || wraith::localGrounded(lastLocal, local, localMs - lastLocalMs);
    lastLocal = local;
    lastLocalMs = localMs;
    haveLocal = true;

    static auto lastShot = std::chrono::steady_clock::now()
        - std::chrono::seconds(10);
    // 1.37.0: the trigger jitter adds a random share of the jitter to the
    // delay, so the click timing is not fixed.
    const int delay = gSet.triggerDelay.load() < 0 ? 0 : gSet.triggerDelay.load();
    const float roll01 = (nextAimRoll() + 1.f) * 0.5f;
    const int wait = wraith::triggerWaitMs(delay, gSet.triggerJitterMs.load(), roll01);
    const int myTeam = gSet.teamCheck.load() ? wraith::teamOf(players, me) : 0;
    // 1.58.0: trigger distance caps the trigger range in meters.
    const float range = wraith::triggerRange(static_cast<float>(gSet.triggerDistance.load()),
        wraith::aimRange(gSet.aimDistance.load(), gSet.maxDistance.load()));
    // 1.61.0: trigger target. The trigger tests the aim point, the head, the
    // chest or the whole screen box the ESP draws, plus the box slack.
    wraith::TargetFilter filter;
    filter.focusDowned = gSet.focusDowned.load();
    filter.minDistance = static_cast<float>(gSet.minDistance.load());
    filter.healthFilter = gSet.healthFilter.load();
    filter.filterHealth = gSet.filterHealth.load();
    // 1.64.0: the trigger uses the shared bone, so the bone cycle and the
    // random bone both move the trigger point with the aim.
    const int aimBone = gAimBone.load();
    const wraith::AimPick pick = wraith::pickTriggerTarget(players, cam, me,
        gSet.triggerRadius.load(), range, myTeam, gSet.triggerTarget.load(),
        aimBone, gSet.triggerSlack.load(), gSet.boxHeight.load(),
        gSet.boxWidth.load(), gSet.boxOffsetY.load(), filter);
    const bool inside = pick.found;
    // 1.49.0: trigger magnet. While a target is inside the trigger radius the
    // mouse pulls a little toward it.
    const int magnet = gSet.triggerMagnet.load();
    if (inside && magnet > 0) {
        float tx = 0.f, ty = 0.f;
        if (wraith::worldToScreen(cam, pick.point, tx, ty)) {
            const float cx = static_cast<float>(cam.width) * 0.5f;
            const float cy = static_cast<float>(cam.height) * 0.5f;
            const wraith::AimVec step = wraith::magnetStep(tx - cx, ty - cy, magnet);
            const int dx = static_cast<int>(std::lround(step.dx));
            const int dy = static_cast<int>(std::lround(step.dy));
            if (dx != 0 || dy != 0) moveMouse(dx, dy);
        }
    }
    // 1.43.0: react delay. The trigger waits after a target enters the box
    // before the first shot. 0 fires at once, like before.
    // 1.61.0: react variance rolls its own extra wait on each entry.
    if (inside && (!triggerInside || pick.root != reactRoot)) {
        insideSince = now;
        reactWaitMs = wraith::triggerReactWaitMs(gSet.triggerReactMs.load(),
            gSet.triggerReactVar.load(), (nextAimRoll() + 1.f) * 0.5f);
        reactRoot = pick.root;
    }
    if (!inside) reactRoot = 0;
    triggerInside = inside;
    const double insideMs = inside
        ? std::chrono::duration<double, std::milli>(now - insideSince).count() : 0.0;
    const bool ready = inside && wraith::triggerReactReady(insideMs, reactWaitMs);
    // 1.42.0: on box entry fires only on the tick a target enters the box.
    const bool fire = wraith::triggerEntry(ready, triggerWasReady, gSet.triggerEntry.load());
    triggerWasReady = ready;
    if (!fire) return;
    // 1.49.0: burst pause. After a full burst the trigger waits this long
    // before the next shot.
    const int burst = wraith::clampBurst(gSet.triggerBurst.load());
    if (burst > 1 && !wraith::triggerBurstReady(msSinceEpoch(now), msSinceEpoch(burstPauseUntil)))
        return;
    // 1.45.0: trigger still. A moving local player holds the shot.
    // 1.46.0: trigger grounded. A jump or a fall holds the shot.
    if (!still || !grounded) return;
    // 1.44.0: shot cooldown. The trigger waits this long after the last shot
    // before the next one, so two shots never land on the same tick.
    if (!wraith::triggerCooldownReady(msSinceEpoch(now), msSinceEpoch(lastShot),
            gSet.triggerCooldownMs.load()))
        return;
    if (now - lastShot < std::chrono::milliseconds(wait)) return;
    if (gMouseHeld) return;
    // 1.44.0: hit chance. A roll above the chance skips this shot and the
    // next tick rolls again.
    const float chanceRoll = (nextAimRoll() + 1.f) * 0.5f;
    if (!wraith::triggerChanceRoll(gSet.triggerChance.load(), chanceRoll)) return;
    // 1.43.0: hold time. 0 keeps the old quick tap; above 0 the button stays
    // down until the release check at the top of a later tick.
    // 1.48.0: hold variance adds a random share to the hold time.
    const int holdMs = wraith::triggerHoldWithVar(gSet.triggerHoldMs.load(),
        gSet.triggerHoldVar.load(), (nextAimRoll() + 1.f) * 0.5f);
    mouseDown();
    gSessionShots = gSessionShots.load() + 1;
    if (holdMs <= 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
        mouseUp();
    } else {
        gMouseHeld = true;
        gMouseReleaseAt = now + std::chrono::milliseconds(holdMs);
    }
    lastShot = now;
    // 1.49.0: count the shot in the burst; a full burst starts the pause.
    if (burst > 1) {
        ++burstShots;
        if (wraith::triggerBurstDone(burstShots, burst)) {
            burstShots = 0;
            burstPauseUntil = now + std::chrono::milliseconds(
                wraith::clampBurstPause(gSet.triggerBurstPause.load()));
        }
    }
}

void recoilStep()
{
    static double lastMs = 0.0;
    // 1.66.0: pulled pixels and the return remainder, so the mouse comes back
    // up by the pulled amount after the button goes up.
    static float pulledPx = 0.f;
    static float returnAcc = 0.f;
    const auto now = std::chrono::steady_clock::now();
    const double nowMs = msSinceEpoch(now);
    const double dtMs = lastMs > 0.0 ? nowMs - lastMs : 8.0;
    lastMs = nowMs;
    const int pull = gSet.recoilPull.load();
    const int back = gSet.recoilReturn.load();
    if (gMenuOpen.load() || gPanic.load()) {
        pulledPx = 0.f;
        returnAcc = 0.f;
        return;
    }
    if (pull <= 0 && back <= 0) {
        pulledPx = 0.f;
        returnAcc = 0.f;
        return;
    }
    // 1.47.0: recoil pull. The left button is down while the trigger fires or
    // while the player shoots by hand, so one check covers both.
    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
        if (pull <= 0) return;
        const float roll = (nextAimRoll() + 1.f) * 0.5f;
        const float dy = wraith::recoilStep(pull, roll, static_cast<float>(dtMs));
        const int move = static_cast<int>(std::lround(dy));
        if (move != 0) {
            moveMouse(0, move);
            pulledPx += static_cast<float>(move);
        }
        return;
    }
    // 1.66.0: recoil return. After the button goes up the mouse moves back up
    // by the pulled amount over about 250 ms, so the crosshair comes home.
    if (back <= 0 || pulledPx <= 0.f) {
        pulledPx = 0.f;
        returnAcc = 0.f;
        return;
    }
    returnAcc += wraith::recoilReturnStep(pulledPx, back, static_cast<float>(dtMs));
    const int move = static_cast<int>(std::lround(returnAcc));
    if (move != 0) {
        moveMouse(0, move);
        returnAcc -= static_cast<float>(move);
        pulledPx += static_cast<float>(move);
        if (pulledPx < 0.5f) {
            pulledPx = 0.f;
            returnAcc = 0.f;
        }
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
            recoilStep();
        }

        std::this_thread::sleep_until(next);
    }
    // 1.43.0: never leave the mouse button down when the loop stops.
    if (gMouseHeld) {
        mouseUp();
        gMouseHeld = false;
    }
}

} // namespace app
