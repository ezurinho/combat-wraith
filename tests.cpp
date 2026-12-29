// No framework: a handful of asserts over the pure helpers, runnable without
// the game or the overlay. Exit code 0 means everything passed.

#include "accent.hpp"
#include "aim_curve.hpp"
#include "app.hpp"
#include "compass.hpp"
#include "esp_color.hpp"
#include "esp_shape.hpp"
#include "eventlog.hpp"
#include "feedback.hpp"
#include "fileio.hpp"
#include "fixture.hpp"
#include "hud.hpp"
#include "jsonfields.hpp"
#include "keys.hpp"
#include "marks.hpp"
#include "memory.hpp"
#include "offscreen.hpp"
#include "offsets_default_embedded.hpp"
#include "panic.hpp"
#include "radar.hpp"
#include "sdk.hpp"
#include "targetinfo.hpp"
#include "trail.hpp"
#include "xhair.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <iterator>
#include <string>
#include <vector>

namespace {

int gFailures = 0;

void check(bool condition, const char* name)
{
    if (condition) {
        std::printf("  ok   %s\n", name);
        std::fflush(stdout);
        return;
    }
    ++gFailures;
    std::printf("  FAIL %s\n", name);
    std::fflush(stdout);
}

bool approx(float a, float b, float tolerance = 0.001f)
{
    return std::fabs(a - b) <= tolerance;
}

wraith::Camera makeCamera(float yaw = 0.f, float pitch = 0.f, int width = 1920, int height = 1080)
{
    wraith::Camera cam{};
    cam.origin = { 0.f, 0.f, 0.f };
    cam.yaw = yaw;
    cam.pitch = pitch;
    cam.fovY = 60.f;
    cam.width = width;
    cam.height = height;
    cam.valid = true;
    wraith::ensureBasis(cam);
    return cam;
}

void testGeometry()
{
    const wraith::Camera cam = makeCamera();

    float x = 0.f, y = 0.f;
    check(wraith::worldToScreen(cam, { 0.f, 0.f, 10.f }, x, y), "worldToScreen: forward point projects");
    check(approx(x, 960.f, 0.5f) && approx(y, 540.f, 0.5f), "worldToScreen: forward point lands on centre");

    check(!wraith::worldToScreen(cam, { 0.f, 0.f, -10.f }, x, y), "worldToScreen: behind camera rejected");

    check(wraith::worldToScreen(cam, { 2.f, 0.f, 10.f }, x, y) && x > 960.f, "worldToScreen: +X goes right");
    check(wraith::worldToScreen(cam, { 0.f, 2.f, 10.f }, x, y) && y < 540.f, "worldToScreen: +Y goes up");

    const wraith::Vec3 fwd = wraith::forwardOf(0.f, 0.f);
    check(approx(fwd.x, 0.f) && approx(fwd.y, 0.f) && approx(fwd.z, 1.f), "forwardOf: yaw 0 pitch 0 is +Z");

    const wraith::Vec3 right = wraith::forwardOf(90.f, 0.f);
    check(approx(right.x, 1.f, 0.001f) && approx(right.z, 0.f, 0.001f), "forwardOf: yaw 90 is +X");

    const wraith::Vec3 down = wraith::forwardOf(0.f, 90.f);
    check(approx(down.y, -1.f, 0.001f), "forwardOf: pitch 90 looks down");

    const wraith::Vec3 zero = wraith::normalize({ 0.f, 0.f, 0.f });
    check(approx(zero.x, 0.f) && approx(zero.y, 0.f) && approx(zero.z, 0.f), "normalize: zero vector stays zero");
}

void testCameraOrigin()
{
    const float identity[12] = {
        1.f, 0.f, 0.f, 0.f,
        0.f, 1.f, 0.f, 0.f,
        0.f, 0.f, 1.f, 0.f
    };
    const wraith::Vec3 origin = wraith::cameraOriginFromRows(identity);
    check(approx(origin.x, 0.f) && approx(origin.y, 0.f) && approx(origin.z, 0.f),
        "cameraOriginFromRows: identity gives origin at zero");

    const float translated[12] = {
        1.f, 0.f, 0.f, -1.f,
        0.f, 1.f, 0.f, -2.f,
        0.f, 0.f, 1.f, -3.f
    };
    const wraith::Vec3 moved = wraith::cameraOriginFromRows(translated);
    check(approx(moved.x, 1.f) && approx(moved.y, 2.f) && approx(moved.z, 3.f),
        "cameraOriginFromRows: recovers the translated position");

    // A camera 90 degrees to the right of +Z sits at +X looking down -X.
    const float rotated[12] = {
        0.f, 0.f, 1.f, -5.f,
        0.f, 1.f, 0.f, 0.f,
        -1.f, 0.f, 0.f, 0.f
    };
    const wraith::Vec3 turned = wraith::cameraOriginFromRows(rotated);
    check(approx(turned.x, 0.f) && approx(turned.y, 0.f) && approx(turned.z, 5.f),
        "cameraOriginFromRows: rotated basis still solves the origin");
}

void testPredicates()
{
    const float unit[4]{ 0.f, 0.f, 0.f, 1.f };
    check(wraith::isUnitQuat(unit), "isUnitQuat: identity accepted");

    const float doubled[4]{ 0.f, 0.f, 0.f, 2.f };
    check(!wraith::isUnitQuat(doubled), "isUnitQuat: scaled quaternion rejected");

    const float nanQuat[4]{ 0.f, NAN, 0.f, 1.f };
    check(!wraith::isUnitQuat(nanQuat), "isUnitQuat: NaN rejected");

    const float scale[3]{ 1.f, 1.f, 1.f };
    check(wraith::isSaneScale(scale), "isSaneScale: unit scale accepted");

    const float zeroScale[3]{ 1.f, 0.f, 1.f };
    check(!wraith::isSaneScale(zeroScale), "isSaneScale: zero axis rejected");

    const wraith::Vec3 r{ 1.f, 0.f, 0.f };
    const wraith::Vec3 u{ 0.f, 1.f, 0.f };
    const wraith::Vec3 f{ 0.f, 0.f, 1.f };
    check(wraith::isOrthonormalBasis(r, u, f), "isOrthonormalBasis: identity accepted");
    check(!wraith::isOrthonormalBasis(r, u, r), "isOrthonormalBasis: duplicate row rejected");

    const wraith::Vec3 skewed{ 0.7f, 0.7f, 0.f };
    check(!wraith::isOrthonormalBasis(r, skewed, f), "isOrthonormalBasis: non-orthogonal row rejected");

    const wraith::Vec3 tilted{ 0.f, 0.5f, 0.8660254f };
    check(!wraith::isOrthonormalBasis(r, u, tilted),
        "isOrthonormalBasis: up and forward must be orthogonal");

    check(wraith::plausibleCameraOrigin({ 0.f, 0.f, 2.f }, { 0.f, 0.f, 0.f }),
        "plausibleCameraOrigin: near origin accepted");
    check(!wraith::plausibleCameraOrigin({ 0.f, 0.f, 900.f }, { 0.f, 0.f, 0.f }),
        "plausibleCameraOrigin: absurd distance rejected");
    check(!wraith::plausibleCameraOrigin({ 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }),
        "plausibleCameraOrigin: zero distance rejected");
}

void testParsing()
{
    const auto bytes = wraith::parseBytes("90 90 C3");
    check(bytes.size() == 3, "parseBytes: three bytes decoded");
    check(bytes[0] == 0x90 && bytes[1] == 0x90 && bytes[2] == 0xC3, "parseBytes: values decoded");

    check(wraith::parseBytes("").empty(), "parseBytes: empty string yields nothing");
    check(wraith::parseBytes("zz").empty(), "parseBytes: bad hex yields nothing");
    check(wraith::parseBytes("4").empty(), "parseBytes: odd nibble yields nothing");
}

void testOffsetsLoading()
{
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "combat-wraith-offsets-test.json";

    {
        std::ofstream out(path);
        out << "{not json";
    }
    wraith::Offsets bad;
    std::string error;
    check(!bad.load(path.string(), error), "offsets: invalid JSON rejected");
    check(error.find("bad json") != std::string::npos, "offsets: invalid JSON names the parse failure");

    {
        std::ofstream out(path);
        out << "{}";
    }
    wraith::Offsets good;
    check(good.load(path.string(), error), "offsets: a valid object loads");
    std::filesystem::remove(path);
}

void testFindPattern()
{
    const std::vector<uint8_t> image{
        0x48, 0x8B, 0x05, 0x10, 0x20, 0x00, 0x00,
        0x42, 0x89, 0x7C, 0xC2, 0x20,
        0x42, 0x89, 0x7C, 0xC2, 0x20
    };

    const auto exact = wraith::findPattern(image, "42 89 7C C2 20");
    check(exact.size() == 2, "findPattern: exact signature finds both copies");
    check(exact[0] == 7 && exact[1] == 12, "findPattern: offsets are correct");

    const auto wildcard = wraith::findPattern(image, "42 89 ?? C2 20");
    check(wildcard.size() == 2, "findPattern: wildcard still matches");

    const auto anchored = wraith::findPattern(image, "48 8B 05 ?? ?? 00 00");
    check(anchored.size() == 1 && anchored[0] == 0, "findPattern: memchr path finds the prefix");

    const auto missing = wraith::findPattern(image, "DE AD BE EF");
    check(missing.empty(), "findPattern: absent signature returns nothing");

    check(wraith::findPattern({}, "90").empty(), "findPattern: empty image safe");
    check(wraith::findPattern(image, "").empty(), "findPattern: empty pattern safe");

    const std::vector<uint8_t> single{ 0xAA };
    check(wraith::findPattern(single, "AA").size() == 1, "findPattern: single byte image");
}

} // namespace

void testFixtureIntegration()
{
    fixture::FixtureProcess fake_game;
    if (!fixture::start(fake_game, "near", false)) {
        check(false, "fixture: child process started and handshake parsed");
        return;
    }
    check(true, "fixture: child process started and handshake parsed");

    wraith::Game game(fake_game.process, fake_game.offsets);
    check(game.bootstrap({}), "bootstrap: static block found through root_static (no scan)");
    check(game.staticBlock() == fake_game.answers.staticBlock, "bootstrap: block matches the fixture");
    check(game.localPlayer() == fake_game.answers.local, "localPlayer: matches the fixture");

    wraith::Offsets scanOffsets = fake_game.offsets;
    scanOffsets.rootStaticRva = 0;
    wraith::Game scanGame(fake_game.process, scanOffsets);
    const std::vector<uint8_t> image = fake_game.process.readImage();
    check(!image.empty(), "bootstrap: module image readable through the handle");
    check(scanGame.bootstrap(image) && scanGame.staticBlock() == fake_game.answers.staticBlock,
        "bootstrap: section scan finds the static block without root_static");

    std::vector<wraith::Player> players;
    check(game.readPlayers(players), "readPlayers: List<Player> walked");
    check(players.size() == fake_game.answers.players, "readPlayers: three players returned");

    bool sawLocal = false;
    bool sawHealth = false;
    bool sawTeam = false;
    bool sawDistance = false;
    for (const auto& p : players) {
        if (p.root == fake_game.answers.local) {
            sawLocal = true;
            if (approx(p.health, 100.f) && approx(p.head.x, 10.f) && p.hasHead && p.hasBody)
                sawHealth = true;
            if (p.team == 1) sawTeam = true;
        } else if (approx(p.distance, 15.f, 0.05f) || approx(p.distance, 20.f, 0.05f)) {
            sawDistance = true;
        }
    }
    check(sawLocal, "readPlayers: local player is in the list");
    check(sawHealth, "readPlayers: local head position and health read");
    check(sawTeam, "readPlayers: team field read");
    check(sawDistance, "readPlayers: distance derived from the player position");

    const wraith::Camera cam = game.camera(players);
    check(cam.valid && cam.hasBasis, "camera: matrix basis resolved from the controller chain");
    check(approx(cam.origin.x, fake_game.answers.cameraOrigin.x, 0.01f)
            && approx(cam.origin.y, fake_game.answers.cameraOrigin.y, 0.01f)
            && approx(cam.origin.z, fake_game.answers.cameraOrigin.z, 0.01f),
        "camera: origin matches the fixture matrix");
    check(approx(cam.yaw, 0.f, 0.01f) && approx(cam.pitch, 0.f, 0.01f),
        "camera: yaw and pitch match the matrix rows");

    const wraith::Calibration cal = game.calibrate(players);
    check(cal.health && cal.healthValueOffset == fake_game.offsets.healthValue
            && approx(cal.healthSample, 100.f),
        "findHealth: locates the health value inside PlayerHealth");
    check(cal.team && cal.teamOffset == fake_game.offsets.teamId,
        "findTeam: locates the differing team field");
    check(cal.camera && cal.cameraMatrix == fake_game.offsets.cameraMatrix
            && cal.cameraObjectField == fake_game.offsets.cameraObject,
        "findCamera: recovers the object field and matrix offset");
    check(approx(cal.cameraOrigin.z, fake_game.answers.cameraOrigin.z, 0.01f),
        "findCamera: derived origin matches the fixture");
    check(cal.transform && cal.layout.rotation == fake_game.offsets.trsRotation
            && cal.layout.position == fake_game.offsets.trsPosition
            && cal.layout.scale == fake_game.offsets.trsScale
            && cal.layout.father == fake_game.offsets.trsFather,
        "detectTransformLayout: recovers quaternion, position, scale and father");

    // Angle write: the handle starts read-only, an empty chain does nothing,
    // and a configured chain escalates to write access and lands the value.
    check(!fake_game.process.writable(), "writeAngle: the attach handle starts read-only");
    check(!game.writeAngle({}, fake_game.answers.local, 1.f),
        "writeAngle: an empty chain is refused");
    check(!fake_game.process.writable(), "writeAngle: an empty chain never asks for write access");
    const std::vector<uint32_t> yawChain{ 0x1F0 };
    const std::vector<uint32_t> pitchChain{ 0x1F8 };
    check(game.writeAngle(yawChain, fake_game.answers.local, 12.5f),
        "writeAngle: a configured chain writes the yaw field");
    check(fake_game.process.writable(), "writeAngle: the handle escalates to write access on demand");
    check(game.writeAngle(pitchChain, fake_game.answers.local, -3.25f),
        "writeAngle: the pitch chain writes too");
    float yawWritten = 0.f, pitchWritten = 0.f;
    check(fake_game.process.readT<float>(fake_game.answers.local + 0x1F0, yawWritten)
            && approx(yawWritten, 12.5f),
        "writeAngle: the yaw value is readable back from the fixture");
    check(fake_game.process.readT<float>(fake_game.answers.local + 0x1F8, pitchWritten)
            && approx(pitchWritten, -3.25f),
        "writeAngle: the pitch value is readable back from the fixture");

    wraith::Offsets writeOffsets = fake_game.offsets;
    writeOffsets.writeYawChain = yawChain;
    writeOffsets.writePitchChain = pitchChain;
    check(writeOffsets.hasWriteChains(), "hasWriteChains: both chains count as ready");
    writeOffsets.writePitchChain.clear();
    check(!writeOffsets.hasWriteChains(), "hasWriteChains: one missing chain is not ready");

    // Paired angle write: a bad chain writes nothing, and a good pair lands
    // both values in one call.
    const std::vector<uint32_t> badPitchChain{ 0x1F8, 0x10 };
    check(!game.writeAngles(yawChain, badPitchChain, fake_game.answers.local, 44.f, 5.f),
        "writeAngles: a bad pitch chain is refused");
    check(fake_game.process.readT<float>(fake_game.answers.local + 0x1F0, yawWritten)
            && approx(yawWritten, 12.5f),
        "writeAngles: a bad pitch chain leaves the yaw value alone");
    check(game.writeAngles(yawChain, pitchChain, fake_game.answers.local, 33.f, -7.f),
        "writeAngles: both chains write together");
    check(fake_game.process.readT<float>(fake_game.answers.local + 0x1F0, yawWritten)
            && approx(yawWritten, 33.f)
            && fake_game.process.readT<float>(fake_game.answers.local + 0x1F8, pitchWritten)
            && approx(pitchWritten, -7.f),
        "writeAngles: yaw and pitch read back from the fixture");
    check(!game.writeAngles({}, pitchChain, fake_game.answers.local, 1.f, 2.f),
        "writeAngles: an empty chain is refused");

    // A matrix with unit-length rows that are not orthogonal is not a camera.
    float rows[12]{};
    const uintptr_t matrixAt = fake_game.answers.cameraObject + fake_game.offsets.cameraMatrix;
    check(fake_game.process.read(matrixAt, rows, sizeof(rows)),
        "cameraBasis: the fixture matrix is readable");
    float skewedRows[12]{};
    std::memcpy(skewedRows, rows, sizeof(rows));
    skewedRows[4] = 0.f;
    skewedRows[5] = 0.5f;
    skewedRows[6] = 0.8660254f;
    check(fake_game.process.write(matrixAt, skewedRows, sizeof(skewedRows)),
        "cameraBasis: the fixture matrix can be skewed for the probe");
    wraith::Camera skewedCam{};
    check(!game.cameraBasis(skewedCam), "cameraBasis: a non-orthogonal matrix is rejected");
    check(fake_game.process.write(matrixAt, rows, sizeof(rows)),
        "cameraBasis: the fixture matrix is restored");

    // Patch resolve, apply, refuse and restore through the real write path.
    app::Patch patch;
    patch.name = "fixture patch";
    patch.signature = "DE AD BE EF 13 37 C0 DE 42 99 5A A5 7E E7 3C C3";
    patch.original = wraith::parseBytes(patch.signature);
    patch.patched = wraith::parseBytes("90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90");
    check(app::resolvePatch(fake_game.process, image, patch),
        "patch: the signature resolves once in the module image");
    check(patch.rva == fake_game.answers.patchRva,
        "patch: the resolved rva matches the fixture global");
    app::Patch byRva;
    byRva.name = "fixture rva";
    byRva.rva = fake_game.answers.patchRva;
    byRva.original = patch.original;
    byRva.patched = patch.patched;
    check(app::resolvePatch(fake_game.process, image, byRva) && byRva.status == "rva verified",
        "patch: a lone rva verifies the original bytes");
    check(app::applyPatch(fake_game.process, patch, true),
        "patch: apply writes the patched bytes");
    std::vector<uint8_t> after(16);
    check(fake_game.process.read(fake_game.process.base() + patch.rva, after.data(), after.size())
            && after == patch.patched,
        "patch: the patched bytes read back from the fixture");
    check(!app::applyPatch(fake_game.process, patch, true),
        "patch: a second apply is refused after the bytes changed");
    check(app::applyPatch(fake_game.process, patch, false),
        "patch: restore writes the original bytes");
    check(fake_game.process.read(fake_game.process.base() + patch.rva, after.data(), after.size())
            && after == patch.original,
        "patch: the original bytes read back after restore");

    // A failed list read must not leave the previous root count behind.
    uintptr_t listPtr = 0;
    check(fake_game.process.readT<uintptr_t>(
            fake_game.answers.staticBlock + fake_game.offsets.allPlayers, listPtr),
        "readPlayers: the list pointer is readable before the probe");
    check(fake_game.process.writeT<uintptr_t>(
            fake_game.answers.staticBlock + fake_game.offsets.allPlayers, uintptr_t{ 0 }),
        "readPlayers: the list pointer can be cleared for the probe");
    std::vector<wraith::Player> broken;
    check(!game.readPlayers(broken), "readPlayers: a null list is rejected");
    check(game.rootCount() == 0, "readPlayers: a failed list read clears the root count");
    check(fake_game.process.writeT<uintptr_t>(
            fake_game.answers.staticBlock + fake_game.offsets.allPlayers, listPtr),
        "readPlayers: the list pointer is restored");
    check(game.readPlayers(broken) && broken.size() == 3,
        "readPlayers: the list reads again after the restore");

    // Re-attaching to the same pid closes the previous handle instead of
    // leaking it, and drops the writable handle back to read-only.
    DWORD handlesBefore = 0, handlesAfter = 0;
    check(GetProcessHandleCount(GetCurrentProcess(), &handlesBefore) != 0,
        "process: handle count is readable");
    check(fake_game.process.attachPid(fake_game.process.pid()),
        "process: re-attach to the same pid succeeds");
    check(GetProcessHandleCount(GetCurrentProcess(), &handlesAfter) != 0,
        "process: handle count is readable after re-attach");
    check(handlesAfter <= handlesBefore, "process: re-attach closes the previous handle");
    check(!fake_game.process.writable(), "process: re-attach drops the writable handle");

    // Camera fallback: without a matrix or a transform chain the movement
    // angles are used and the source says so.
    wraith::Offsets moveOffsets = fake_game.offsets;
    moveOffsets.mobView = 0;
    moveOffsets.headHitbox = 0x100;
    moveOffsets.cameraObject = 0;
    moveOffsets.positionField = 0x110;
    wraith::Game moveGame(fake_game.process, moveOffsets);
    check(moveGame.bootstrap({}), "camera movement: bootstraps without the matrix");
    const wraith::Camera moveCam = moveGame.camera(players);
    check(moveCam.valid, "camera movement: the fallback camera is valid");
    check(moveCam.source == 3, "camera movement: the source names the movement angles");
    check(approx(moveCam.yaw, 90.f, 0.01f), "camera movement: yaw comes from the head quaternion");
    check(approx(moveCam.pitch, 11.459f, 0.01f),
        "camera movement: pitch comes from the movement field");
    check(approx(moveCam.origin.x, 10.f, 0.01f) && approx(moveCam.origin.y, 3.3f, 0.01f)
            && approx(moveCam.origin.z, 10.f, 0.01f),
        "camera movement: origin comes from the position field plus eye height");

    fixture::stop(fake_game);
    check(!fake_game.process.alive(), "fixture: teardown closes the child and the handle");

    fixture::FixtureProcess distant;
    if (!fixture::start(distant, "distant", true)) {
        check(false, "fixture(distant): child process started");
        return;
    }
    wraith::Game farGame(distant.process, distant.offsets);
    check(farGame.bootstrap({}), "fixture(distant): bootstraps against the same layout");
    std::vector<wraith::Player> farPlayers;
    check(farGame.readPlayers(farPlayers) && farPlayers.size() == 3, "fixture(distant): players read");
    const wraith::Calibration farCal = farGame.calibrate(farPlayers);
    check(!farCal.camera, "findCamera: rejects an origin 1.3 km from the local player");
    fixture::stop(distant);
}

void testEmbeddedOffsets()
{
    wraith::Offsets embedded;
    std::string error;
    check(embedded.loadFromString(wraith::kEmbeddedOffsetsJson, error),
        "embedded offsets: the built-in JSON parses");
    check(!embedded.hasWriteChains(),
        "embedded offsets: no write chains shipped until calibrated");
    nlohmann::json doc;
    try {
        doc = nlohmann::json::parse(wraith::kEmbeddedOffsetsJson);
    } catch (const std::exception&) {
        doc = nlohmann::json::object();
    }
    check(!app::loadPatches(doc), "embedded offsets: no unresolved patch entries shipped");
    check(app::gPatches.empty(), "embedded offsets: the shipped patch table is empty");
}

void testClosestTarget()
{
    std::vector<wraith::Player> players(4);
    players[0].root = 1;
    players[0].distance = 2.f;
    players[0].team = 1;
    players[1].root = 2;
    players[1].distance = 150.f;
    players[1].health = 80.f;
    players[1].team = 2;
    players[2].root = 3;
    players[2].distance = 42.f;
    players[2].health = 55.f;
    players[2].team = 2;
    players[3].root = 4;
    players[3].distance = 10.f;
    players[3].health = 100.f;
    players[3].team = 1;

    const wraith::ClosestTarget enemy = wraith::closestTarget(players, 1, true, 1, 400.f);
    check(enemy.found && enemy.root == 3 && approx(enemy.distance, 42.f)
            && approx(enemy.health, 55.f),
        "closest target: skips self and a teammate, picks the nearest enemy");
    check(wraith::closestTargetText(enemy) == "closest 42 m  hp 55%",
        "closest target: text shows distance and health");

    const wraith::ClosestTarget everyone = wraith::closestTarget(players, 1, false, 1, 400.f);
    check(everyone.found && everyone.root == 4,
        "closest target: team check off includes the teammate");

    const wraith::ClosestTarget shortRange = wraith::closestTarget(players, 1, true, 1, 30.f);
    check(!shortRange.found && wraith::closestTargetText(shortRange) == "closest none",
        "closest target: a short range filter leaves the HUD empty");

    players[2].health = -1.f;
    const wraith::ClosestTarget unknown = wraith::closestTarget(players, 1, true, 1, 400.f);
    check(wraith::closestTargetText(unknown) == "closest 42 m  hp ?",
        "closest target: unknown health keeps a clear placeholder");

    // A corrupt read can leave an infinite distance. It used to win the
    // comparison and the HUD printed "closest inf m".
    players[2].distance = std::numeric_limits<float>::infinity();
    const wraith::ClosestTarget corrupt = wraith::closestTarget(players, 1, true, 1, 0.f);
    check(corrupt.found && corrupt.root == 2,
        "closest target: an infinite distance is skipped");
    const wraith::ClosestTarget badText{ true, 2,
        std::numeric_limits<float>::infinity(), 50.f, 1 };
    check(wraith::closestTargetText(badText) == "closest none",
        "closest target: an infinite distance has no text");
}

void testHudText()
{
    check(app::patchProgressText(2, 4) == "patches 2/4",
        "hud: a four-patch table reads 2/4");
    check(app::patchProgressText(3, 3) == "patches 3/3",
        "hud: a custom table names its own total");
    check(app::patchProgressText(0, 0) == "patches 0/0",
        "hud: an empty table does not invent a denominator");
}

void testPresetNames()
{
    check(std::string(app::presetName(0)) == "legit", "preset: 0 is legit");
    check(std::string(app::presetName(1)) == "semi-rage", "preset: 1 is semi-rage");
    check(std::string(app::presetName(2)) == "rage", "preset: 2 is rage");
    check(std::string(app::presetName(-1)) == "custom", "preset: an unmatched file is custom");
}

void testPresetDetection()
{
    // The scan used to ignore the radar, its cone and the aim method, so these
    // sliders matched "legit" even with the radar switched off.
    app::gSet.esp = true; app::gSet.box = true; app::gSet.aimbot = true;
    app::gSet.triggerbot = false; app::gSet.aimFov = 90.f; app::gSet.aimSmooth = 14.f;
    app::gSet.aimSmoothY = 14.f;
    app::gSet.triggerDelay = 200; app::gSet.triggerRadius = 2.5f;
    app::gSet.healthBar = false; app::gSet.snaplines = false; app::gSet.distance = true;
    app::gSet.maxDistance = 250.f; app::gSet.radarRange = 60.f; app::gSet.teamCheck = true;
    app::gSet.fovCircle = false; app::gSet.radar = true; app::gSet.radarCone = true;
    app::gSet.aimMethod = 0;
    check(app::detectPreset() == 0, "preset: the legit sliders match");
    check(app::presetCustomReason().empty(), "preset: a match has no reason");
    app::gSet.radar = false;
    check(app::detectPreset() == -1, "preset: radar off is not legit");
    check(app::presetCustomReason() == "the radar is off",
        "preset: the reason names the radar");
    app::gSet.radar = true; app::gSet.radarCone = false;
    check(app::detectPreset() == -1, "preset: cone off is not legit");
    check(app::presetCustomReason() == "the radar cone is off",
        "preset: the reason names the cone");
    app::gSet.radarCone = true; app::gSet.aimMethod = 1;
    check(app::detectPreset() == -1, "preset: another aim method is not legit");

    // Back to the defaults the other checks expect.
    app::gSet.esp = true; app::gSet.box = true; app::gSet.aimbot = false;
    app::gSet.aimFov = 140.f; app::gSet.aimSmooth = 8.f; app::gSet.aimSmoothY = 8.f;
    app::gSet.triggerDelay = 120;
    app::gSet.triggerRadius = 3.f; app::gSet.healthBar = true; app::gSet.snaplines = false;
    app::gSet.distance = true; app::gSet.maxDistance = 400.f; app::gSet.radarRange = 120.f;
    app::gSet.teamCheck = true; app::gSet.fovCircle = true; app::gSet.radar = true;
    app::gSet.radarCone = true; app::gSet.aimMethod = 0;
}

void testKeyConflicts()
{
    check(app::gSet.overlayKey.load() == app::key::f8,
        "keys: the overlay toggle defaults to F8");
    check(app::gSet.panicKey.load() == app::key::end,
        "keys: the panic key defaults to END");
    check(app::keyConflictReport(app::key::insert, app::key::mouseRight,
            app::key::mouse5, app::key::f8, app::key::end).empty(),
        "keys: the defaults do not share a key");
    const std::string panicMenu = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::f8, app::key::insert);
    check(panicMenu.find("menu_key and panic_key share 0x2D") != std::string::npos,
        "keys: the panic key names a shared menu key");
    const std::string panicOverlay = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::f8, app::key::f8);
    check(panicOverlay.find("overlay_key and panic_key share 0x77") != std::string::npos,
        "keys: the panic key names a shared overlay key");
    check(app::keyConflictReport(app::key::insert, app::key::mouseRight,
            app::key::mouse5, app::key::f8, 0).empty(),
        "keys: an unset panic key is not a conflict");
    const std::string overlayMenu = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::insert);
    check(overlayMenu.find("menu_key and overlay_key share 0x2D") != std::string::npos,
        "keys: the overlay toggle names a shared menu key");
    const std::string overlayTrigger = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::mouse5);
    check(overlayTrigger.find("trigger_key and overlay_key share 0x06") != std::string::npos,
        "keys: the overlay toggle names a shared trigger key");
    const std::string overlayAim = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::mouseRight);
    check(overlayAim.find("aim_key and overlay_key share 0x02") != std::string::npos,
        "keys: the overlay toggle names a shared aim key");
    check(app::keyConflictReport(app::key::insert, app::key::mouseRight,
            app::key::mouse5, 0).empty(),
        "keys: an unset overlay toggle is not a conflict");
    const std::string aimMenu = app::keyConflictReport(
        app::key::mouseRight, app::key::mouseRight, app::key::mouse5);
    check(aimMenu.find("menu_key and aim_key share 0x02") != std::string::npos,
        "keys: a shared key is named with its code");
    const std::string allThree = app::keyConflictReport(
        app::key::mouseLeft, app::key::mouseLeft, app::key::mouseLeft);
    check(allThree.find("aim_key and trigger_key share 0x01") != std::string::npos,
        "keys: every pair is reported");
    check(app::keyConflictReport(0, 0, app::key::mouse5).empty(),
        "keys: an unset key is not a conflict");
    check(app::keyConflictReport(app::key::insert, app::key::mouseRight,
            app::key::mouse5, app::key::f8, app::key::end, 0).empty(),
        "keys: an unset block key is not a conflict");
    const std::string blockMenu = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::f8, app::key::end,
        app::key::insert);
    check(blockMenu.find("menu_key and block_key share 0x2D") != std::string::npos,
        "keys: the block key names a shared menu key");
    // 1.50.0: the five feature keys join the same conflict check.
    check(app::keyConflictReport(app::key::insert, app::key::mouseRight,
            app::key::mouse5, app::key::f8, app::key::end, 0, 0, 0, 0, 0, 0).empty(),
        "keys: unset feature keys are not a conflict");
    const std::string espMenu = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::f8, app::key::end,
        0, app::key::insert);
    check(espMenu.find("menu_key and esp_key share 0x2D") != std::string::npos,
        "keys: the esp key names a shared menu key");
    const std::string radarAim = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::f8, app::key::end,
        0, 0, 0, 0, app::key::mouseRight);
    check(radarAim.find("aim_key and radar_key share 0x02") != std::string::npos,
        "keys: the radar key names a shared aim key");
    const std::string featurePair = app::keyConflictReport(
        app::key::insert, app::key::mouseRight, app::key::mouse5, app::key::f8, app::key::end,
        0, 0, 0x78, 0x78);
    check(featurePair.find("aimbot_key and triggerbot_key share 0x78") != std::string::npos,
        "keys: two feature keys on one key are reported");
}

void testJsonFields()
{
    const nlohmann::json j = {
        { "key", 65 }, { "big", 1e300 }, { "half", 1.5 }, { "text", "x" },
        { "flag", true }, { "value", 12.5f }, { "huge", 1e300 },
        { "whole", 120.0 }, { "past", 3e9 },
    };

    check(app::jsonInt(j, "key", 7) == 65, "json: an integer key is read");
    check(app::jsonInt(j, "big", 7) == 7, "json: an out-of-range number falls back");
    check(app::jsonInt(j, "half", 7) == 7, "json: a float is not a key code");
    check(app::jsonInt(j, "whole", 7) == 120, "json: a whole float is an integer");
    check(app::jsonInt(j, "past", 7) == 7, "json: a whole float past int falls back");
    check(app::jsonInt(j, "text", 7) == 7, "json: a string is not a key code");
    check(app::jsonFloat(j, "value", 1.f) == 12.5f, "json: a float setting is read");
    check(app::jsonFloat(j, "huge", 1.f) == 1.f, "json: a float past the range falls back");
    check(app::jsonFloat(j, "text", 1.f) == 1.f, "json: a string is not a float");
    check(app::jsonBool(j, "flag", false), "json: a boolean setting is read");
    check(!app::jsonBool(j, "key", false), "json: a number is not a boolean");
}

void testAtomicWrite()
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "combat-wraith-atomic-test";
    {
        std::error_code cleanup;
        fs::remove_all(dir, cleanup);
    }
    fs::create_directories(dir);
    const fs::path file = dir / "settings.json";

    check(app::writeFileAtomic(file.string(), "{\"a\":1}"), "atomic: writes a new file");
    check(app::writeFileAtomic(file.string(), "{\"a\":2}"), "atomic: replaces an existing file");
    std::string text;
    {
        std::ifstream in(file);
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    check(text == "{\"a\":2}", "atomic: the replacement has the new bytes");
    check(!fs::exists(file.string() + ".tmp"), "atomic: no temporary is left behind");

    const fs::path blocked = dir / "blocked";
    fs::create_directories(blocked);
    check(!app::writeFileAtomic(blocked.string(), "x"), "atomic: a directory target fails");
    check(!fs::exists(blocked.string() + ".tmp"), "atomic: a failed write leaves no temporary");
    std::error_code cleanup;
    fs::remove_all(dir, cleanup);
}

void testMatchVisible()
{
    check(app::matchVisible(1, 0), "match: a resolved player counts");
    check(app::matchVisible(0, 2), "match: two raw roots count before calibration");
    check(!app::matchVisible(0, 1), "match: one raw root is not a match");
    check(!app::matchVisible(0, 0), "match: an empty list is not a match");
}

void testCalibrationWrite()
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "combat-wraith-calibration-test";
    {
        std::error_code cleanup;
        fs::remove_all(dir, cleanup);
    }
    fs::create_directories(dir);
    const fs::path file = dir / "offsets.json";
    {
        std::ofstream out(file);
        out << "{\"meta\":{\"module\":\"GameAssembly.dll\"},\"extra\":7,"
               "\"transform\":{\"local_rotation\":1},\"player\":\"old\",\"camera\":{}}";
    }

    wraith::Calibration cal;
    cal.transform = true;
    cal.layout.rotation = 0x40;
    cal.layout.position = 0x50;
    cal.layout.scale = 0x5C;
    cal.layout.father = 0x70;
    cal.health = true;
    cal.healthField = 0xB8;
    cal.healthValueOffset = 0x10;
    cal.team = true;
    cal.teamOffset = 0xE0;
    cal.camera = true;
    cal.cameraControllerField = 0x48;
    cal.cameraObjectField = 0x18;
    cal.cameraMatrix = 0x180;

    check(app::writeCalibration(file.string(), cal), "calibration: a valid file is updated");
    nlohmann::json saved;
    {
        std::ifstream in(file);
        in >> saved;
    }
    check(saved["extra"] == 7, "calibration: an unknown top-level key survives");
    check(saved["meta"]["module"] == "GameAssembly.dll", "calibration: the meta block survives");
    check(saved["transform"]["local_rotation"] == 0x40 && saved["transform"]["father"] == 0x70,
        "calibration: the transform block is written");
    check(saved["player"].is_object() && saved["player"]["player_health"] == 0xB8
            && saved["player"]["health_value"] == 0x10 && saved["player"]["team_id"] == 0xE0,
        "calibration: a non-object player block is replaced with the solved values");
    check(saved["camera"]["controller_field"] == 0x48 && saved["camera"]["view_matrix"] == 0x180,
        "calibration: the camera block is written");
    check(!fs::exists(file.string() + ".tmp"), "calibration: no temporary is left behind");

    {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out << "[1,2,3]";
    }
    check(!app::writeCalibration(file.string(), cal), "calibration: a non-object file is refused");
    std::string text;
    {
        std::ifstream in(file);
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    check(text == "[1,2,3]", "calibration: a refused write leaves the file alone");
    check(!app::writeCalibration((dir / "missing.json").string(), cal),
        "calibration: a missing file is refused");
    std::error_code cleanup;
    fs::remove_all(dir, cleanup);
}

void testSettingsRepair()
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "combat-wraith-settings-test";
    {
        std::error_code cleanup;
        fs::remove_all(dir, cleanup);
    }
    fs::create_directories(dir);
    const fs::path file = dir / "settings.json";
    {
        std::ofstream out(file);
        out << "{ this is not json";
    }

    check(app::saveSettings(file.string()),
        "settings: a broken file does not block the next save");
    check(fs::exists(file.string() + ".invalid"), "settings: the broken bytes are kept");
    check(!fs::exists(file.string() + ".tmp"), "settings: a save leaves no temporary");
    nlohmann::json saved;
    {
        std::ifstream in(file);
        in >> saved;
    }
    check(saved.contains("settings") && saved["settings"].is_object(),
        "settings: a fresh document replaces the broken one");
    check(saved["settings"].contains("menu_key"), "settings: the saved document has the keys");

    {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out << "{\"extra\":7,\"settings\":{}}";
    }
    check(app::saveSettings(file.string()), "settings: a valid file is saved again");
    nlohmann::json again;
    {
        std::ifstream in(file);
        in >> again;
    }
    check(again["extra"] == 7, "settings: an unknown top-level key survives the save");
    std::error_code cleanup;
    fs::remove_all(dir, cleanup);
}

void testSettingsClamp()
{
    const nlohmann::json j = { { "settings", {
        { "menu_key", 999 },
        { "aim_fov", 9000.0 },
        { "aim_smooth", 0.2 },
        { "max_distance", 5000.0 },
        { "trigger_radius", 4.0 },
        { "radar_size", -100.0 },
        { "radar_range", 10.0 },
        { "trigger_delay_ms", -50 },
        { "trigger_jitter_ms", 500 },
        { "aimbot_method", 7 },
        { "overlay_key", 0 },
    } } };
    std::string report;
    app::loadSettings(j, &report);

    check(app::gSet.menuKey.load() == 255, "settings: a key above 255 is clamped");
    check(app::gSet.aimFov.load() == 600.f, "settings: a huge fov is clamped");
    check(app::gSet.aimSmooth.load() == 1.f, "settings: a smooth value below 1 is clamped");
    check(app::gSet.maxDistance.load() == 1000.f, "settings: a long max distance is clamped");
    check(app::gSet.radarSize.load() == 80.f, "settings: a negative radar size is clamped");
    check(app::gSet.radarRange.load() == 20.f, "settings: a short radar range is clamped");
    check(app::gSet.triggerDelay.load() == 0, "settings: a negative delay is clamped");
    check(app::gSet.triggerJitterMs.load() == 200, "settings: a big trigger jitter is clamped");
    check(app::gSet.aimMethod.load() == 1, "settings: an unknown aim method is clamped");
    check(app::gSet.overlayKey.load() == 1, "settings: an overlay key below 1 is clamped");
    check(report.find("overlay_key: 0 -> 1") != std::string::npos,
        "settings: the report names the clamped overlay key");
    check(app::gSet.triggerRadius.load() == 4.f, "settings: an in-range value is kept");
    check(report.find("radar_size: -100 -> 80") != std::string::npos,
        "settings: the report names the clamped field");
    check(report.find("trigger_radius") == std::string::npos,
        "settings: an in-range value is not reported");

    // Leave the shared globals in their defaults for the tests that follow.
    app::gSet.menuKey = app::key::insert;
    app::gSet.aimFov = 140.f;
    app::gSet.aimSmooth = 8.f;
    app::gSet.maxDistance = 400.f;
    app::gSet.triggerRadius = 3.f;
    app::gSet.radarSize = 160.f;
    app::gSet.radarRange = 120.f;
    app::gSet.triggerDelay = 120;
    app::gSet.triggerJitterMs = 0;
    app::gSet.aimMethod = 0;
    app::gSet.overlayKey = app::key::f8;
}

void testSettingsTypes()
{
    // A key with the wrong type is not clamped: the loader keeps the current
    // value. The check used to call the file clean, which hid the typo.
    const nlohmann::json j = { { "settings", {
        { "radar_size", "big" },
        { "esp_enabled", "yes" },
        { "menu_key", nullptr },
        { "aim_fov", 200.0 },
        { "trigger_delay_ms", 120 },
        { "aimbot_method", 1.0 },
    } } };
    std::string report;
    std::string ignored;
    app::loadSettings(j, &report, &ignored);

    check(ignored.find("radar_size: ignored (string)") != std::string::npos,
        "settings: a text size is named, not called clean");
    check(ignored.find("esp_enabled: ignored (string)") != std::string::npos,
        "settings: a text switch is named");
    check(ignored.find("menu_key: ignored (null)") != std::string::npos,
        "settings: a null key is named");
    check(ignored.find("aim_fov") == std::string::npos,
        "settings: a numeric value is not ignored");
    check(ignored.find("trigger_delay_ms") == std::string::npos,
        "settings: an integer in range is not ignored");
    check(ignored.find("aimbot_method") == std::string::npos,
        "settings: a whole float written as 1.0 is not ignored as a number");
    check(app::gSet.aimMethod.load() == 1,
        "settings: a whole float applies instead of keeping the default");
    check(app::gSet.radarSize.load() == 160.f, "settings: a text size keeps the default");
    check(app::gSet.menuKey.load() == app::key::insert, "settings: a null key keeps the default");
    check(app::gSet.aimFov.load() == 200.f, "settings: a numeric fov is applied");

    // Leave the shared globals in their defaults for the tests that follow.
    app::gSet.radarSize = 160.f;
    app::gSet.menuKey = app::key::insert;
    app::gSet.aimFov = 140.f;
    app::gSet.aimMethod = 0;
}

void testSettingsBlock()
{
    // A settings block with the wrong shape leaves every value at its default.
    // The check used to print "every value is inside the range" for it.
    std::string ignored;
    app::loadSettings(nlohmann::json::array({ 1, 2 }), nullptr, &ignored);
    check(ignored.find("settings: ignored (array)") != std::string::npos,
        "settings: a file that is not an object is named");
    ignored.clear();
    app::loadSettings(nlohmann::json{ { "settings", "oops" } }, nullptr, &ignored);
    check(ignored.find("settings: ignored (string)") != std::string::npos,
        "settings: a text settings block is named");

    const nlohmann::json j = { { "settings", {
        { "radar_sise", 160 },
        { "menu_key", 45 },
    } } };
    const std::string unknown = app::unknownSettingKeys(j);
    check(unknown.find("radar_sise: unknown key") != std::string::npos,
        "settings: a misspelled key is named");
    check(unknown.find("menu_key") == std::string::npos,
        "settings: a known key is not called unknown");
    check(app::unknownSettingKeys(nlohmann::json::object()).empty(),
        "settings: a missing block has no unknown keys");
}

void testAimToggle()
{
    check(!app::gSet.aimToggle.load(), "aim toggle: off by default");
    const nlohmann::json j = { { "settings", { { "aim_toggle", true } } } };
    std::string report;
    app::loadSettings(j, &report);
    check(app::gSet.aimToggle.load(), "aim toggle: a saved switch loads");
    check(app::unknownSettingKeys(j).empty(), "aim toggle: aim_toggle is a known key");
    std::string ignored;
    app::loadSettings(nlohmann::json{ { "settings", { { "aim_toggle", 1 } } } }, nullptr, &ignored);
    check(ignored.find("aim_toggle: ignored (number)") != std::string::npos,
        "aim toggle: a number is not a switch");
    check(app::gSet.aimToggle.load(), "aim toggle: a wrong type keeps the current value");
    app::gSet.aimToggle = false;
}

void testUiMode()
{
    check(app::gSet.uiMode.load() == 0, "ui mode: simple is the default");
    const nlohmann::json j = { { "settings", { { "ui_mode", 1 } } } };
    std::string report;
    app::loadSettings(j, &report);
    check(app::gSet.uiMode.load() == 1, "ui mode: advanced loads from ui_mode");
    check(app::unknownSettingKeys(j).empty(), "ui mode: ui_mode is a known key");
    app::loadSettings(nlohmann::json{ { "settings", { { "ui_mode", 9 } } } }, &report);
    check(app::gSet.uiMode.load() == 1, "ui mode: a value above 1 clamps to advanced");
    check(report.find("ui_mode") != std::string::npos, "ui mode: the clamp report names ui_mode");
    app::loadSettings(nlohmann::json{ { "settings", { { "ui_mode", -3 } } } }, &report);
    check(app::gSet.uiMode.load() == 0, "ui mode: a negative value clamps to simple");
    std::string ignored;
    app::loadSettings(nlohmann::json{ { "settings", { { "ui_mode", "advanced" } } } }, nullptr, &ignored);
    check(ignored.find("ui_mode: ignored (string)") != std::string::npos,
        "ui mode: text is not a mode");
    app::gSet.uiMode = 0;
}

void testAccentAndBox()
{
    const accent::Set carbon = accent::palette(accent::carbon, true, 0.f);
    check(carbon.accent.r == 203 && carbon.accent.g == 213 && carbon.accent.b == 225,
        "accent: carbon is the flat slate default, not violet");
    const accent::Set amber = accent::palette(accent::amber, true, 0.f);
    check(amber.accent.r == 245 && amber.accent.g == 185 && amber.accent.b == 66,
        "accent: amber palette is distinct");
    const accent::Set rgb0 = accent::palette(accent::rgb, true, 0.f);
    const accent::Set rgbLater = accent::palette(accent::rgb, true, 2.f);
    check(rgb0.accent.r != rgbLater.accent.r || rgb0.accent.g != rgbLater.accent.g,
        "accent: rgb hue moves with the clock");
    const accent::Set rgbFrozen = accent::palette(accent::rgb, true, 0.f);
    check(rgbFrozen.accent.r == rgb0.accent.r && rgbFrozen.accent.b == rgb0.accent.b,
        "accent: rgb holds still on the base hue at time zero");
    check(accent::palette(99, true, 0.f).accent.r == carbon.accent.r,
        "accent: an unknown mode falls back to carbon");
    check(std::string(accent::name(accent::rgb)) == "rgb", "accent: rgb has a lowercase name");

    const esp::BoxLines full = esp::boxLines(0, 10.f, 20.f, 40.f, 80.f);
    check(full.count == 4, "esp box: full style draws four sides");
    check(full.segs[0].y1 == 20.f && full.segs[0].x2 == 50.f, "esp box: top side spans the width");
    check(full.segs[1].y2 == 100.f && full.segs[1].x1 == 50.f, "esp box: right side spans the height");
    const esp::BoxLines corners = esp::boxLines(1, 10.f, 20.f, 40.f, 80.f);
    check(corners.count == 8, "esp box: corner style draws eight bracket segments");
    check(corners.segs[0].x1 == 10.f && corners.segs[0].x2 > 10.f && corners.segs[0].y1 == 20.f,
        "esp box: first bracket starts at the top left");
    check(corners.segs[7].x1 == 50.f && corners.segs[7].y2 == 100.f,
        "esp box: last bracket ends at the bottom right");
    const esp::BoxLines fallback = esp::boxLines(7, 0.f, 0.f, 10.f, 10.f);
    check(fallback.count == 4, "esp box: an unknown style falls back to the full box");
}

void testNewSettingsAndConfigIO()
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "combat-wraith-config-io";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);

    app::gSet.aimSmooth = 8.f; app::gSet.aimSmoothY = 8.f;
    app::gSet.boxStyle = 0; app::gSet.boxFilled = false; app::gSet.accent = 0;
    const nlohmann::json j = { { "settings", {
        { "aim_smooth", 8.0 }, { "aim_smooth_y", 999.0 },
        { "box_style", 9 }, { "box_filled", true }, { "accent", -4 },
    } } };
    std::string report;
    app::loadSettings(j, &report);
    check(app::gSet.aimSmoothY.load() == 30.f, "settings: vertical smooth is clamped to 30");
    check(app::gSet.boxStyle.load() == 1, "settings: box style above 1 is clamped");
    check(app::gSet.boxFilled.load(), "settings: box fill loads");
    check(app::gSet.accent.load() == 0, "settings: a negative accent clamps to carbon");
    check(report.find("aim_smooth_y") != std::string::npos, "settings: clamp report names vertical smooth");
    check(app::unknownSettingKeys(j).empty(), "settings: the new keys are known");

    app::gSet.aimSmoothY = 13.f; app::gSet.boxStyle = 1; app::gSet.boxFilled = true; app::gSet.accent = 3;
    app::gSet.aimToggle = true;
    const std::string exportPath = (dir / "settings.export.json").string();
    std::string status;
    check(app::exportSettingsToFile(exportPath, status), "export: writes the export file");
    check(status == "exported config", "export: status line names the export");
    check(fs::exists(dir / "settings.export.json"), "export: file exists on disk");

    app::gSet.aimSmoothY = 8.f; app::gSet.boxStyle = 0; app::gSet.boxFilled = false; app::gSet.accent = 0;
    app::gSet.aimToggle = false;
    check(app::importSettingsFromFile(exportPath, status), "import: reads the exported file");
    check(app::gSet.aimSmoothY.load() == 13.f && app::gSet.boxStyle.load() == 1
        && app::gSet.boxFilled.load() && app::gSet.accent.load() == 3 && app::gSet.aimToggle.load(),
        "import: values come back from the export");
    check(status.find("imported") == 0, "import: status starts with imported");

    std::string bad;
    check(!app::importSettingsFromFile((dir / "missing.json").string(), bad),
        "import: a missing file is refused");
    check(bad.find("no settings file") != std::string::npos, "import: missing file reason");
    { std::ofstream out(dir / "broken.json"); out << "{not json"; }
    check(!app::importSettingsFromFile((dir / "broken.json").string(), bad),
        "import: corrupt JSON is refused");
    check(bad.find("not valid JSON") != std::string::npos, "import: corrupt JSON reason");
    { std::ofstream out(dir / "noblock.json"); out << "{\"app\":\"x\"}"; }
    check(!app::importSettingsFromFile((dir / "noblock.json").string(), bad),
        "import: a file without settings is refused");
    check(bad.find("no settings block") != std::string::npos, "import: missing block reason");
    { std::ofstream out(dir / "clamped.json"); out << "{\"settings\":{\"accent\":99,\"aim_smooth_y\":0}}"; }
    check(app::importSettingsFromFile((dir / "clamped.json").string(), bad),
        "import: out-of-range values are accepted and clamped");
    check(bad.find("clamped") != std::string::npos, "import: status reports clamped values");
    check(app::gSet.accent.load() == 5 && app::gSet.aimSmoothY.load() == 1.f,
        "import: clamped values land in range");

    // Leave globals at defaults.
    app::gSet.aimSmooth = 8.f; app::gSet.aimSmoothY = 8.f;
    app::gSet.boxStyle = 0; app::gSet.boxFilled = false; app::gSet.accent = 0;
    app::gSet.aimToggle = false;
    fs::remove_all(dir, ec);
}

void testCrosshair()
{
    const xhair::Shape cross = xhair::shape(xhair::cross, 8.f, 4.f, 2.f, true);
    check(cross.count == 4, "crosshair: cross draws four arms");
    check(cross.seg[0].x1 == 4.f && cross.seg[0].x2 == 12.f && cross.seg[0].y1 == 0.f,
        "crosshair: the right arm starts at the gap and ends at gap + length");
    check(cross.seg[1].x1 == -4.f && cross.seg[1].x2 == -12.f,
        "crosshair: the left arm mirrors the right");
    check(cross.seg[2].y1 == 4.f && cross.seg[2].y2 == 12.f, "crosshair: the bottom arm runs down");
    check(cross.seg[3].y1 == -4.f && cross.seg[3].y2 == -12.f, "crosshair: the top arm runs up");
    check(cross.dot && approx(cross.dotRadius, 1.5f), "crosshair: the centre dot follows the thickness");

    const xhair::Shape tee = xhair::shape(xhair::tee, 8.f, 4.f, 2.f, false);
    check(tee.count == 3 && !tee.dot, "crosshair: T draws three arms and no dot when the dot is off");
    check(tee.seg[2].y2 == -12.f && tee.seg[2].x1 == 0.f, "crosshair: T keeps the top arm only");

    const xhair::Shape dot = xhair::shape(xhair::dot, 10.f, 4.f, 2.f, false);
    check(dot.count == 0 && dot.dot && approx(dot.dotRadius, 5.f),
        "crosshair: dot uses half the length as its radius");

    const xhair::Shape ring = xhair::shape(xhair::circle, 8.f, 4.f, 2.f, true);
    check(ring.ring && approx(ring.ringRadius, 12.f) && ring.count == 0,
        "crosshair: circle radius is gap + length and draws only a ring");
    check(ring.dot && approx(ring.dotRadius, 1.5f), "crosshair: circle keeps the centre dot when it is on");

    const xhair::Shape empty = xhair::shape(99, -5.f, -3.f, 0.f, true);
    check(empty.count == 4 && empty.seg[0].x1 == 0.f && empty.seg[0].x2 == 0.f,
        "crosshair: a negative length clamps to an empty cross");
    check(xhair::outlineWidth(2.f) == 4.f, "crosshair: outline is two pixels wider than the arm");
    // 1.24.0: the outline edge follows the slider, 1..6 px, and junk clamps.
    check(xhair::outlineWidth(2.f, 1) == 3.f, "crosshair: a 1 px edge is the arm plus one");
    check(xhair::outlineWidth(2.f, 6) == 8.f, "crosshair: a 6 px edge is the arm plus six");
    check(xhair::outlineWidth(0.f, 4) == 5.f, "crosshair: a zero arm still gets a one pixel core");
    check(xhair::clampEdge(0) == xhair::edgeMin && xhair::clampEdge(99) == xhair::edgeMax,
        "crosshair: an edge outside 1..6 clamps");
    check(xhair::edgeDefault == 2, "crosshair: the default outline edge is two pixels");
    // 1.25.0: the soft drop shadow sits 1.5 px down-right and two pixels wider per side.
    check(approx(xhair::shadowShift, 1.5f) && approx(xhair::shadowSpread, 2.f),
        "crosshair: the shadow shifts 1.5 px and spreads two pixels per side");
    check(xhair::shadowAlpha == 110 && xhair::shadowAlpha > 0 && xhair::shadowAlpha < 190,
        "crosshair: the shadow is soft, lighter than the outline");
    check(xhair::shadowWidth(2.f, 2) == 8.f, "crosshair: a 2 px arm shadow is the outline plus four");
    check(xhair::shadowWidth(2.f, 1) == 7.f && xhair::shadowWidth(2.f, 6) == 12.f,
        "crosshair: the shadow follows the outline edge");
    check(xhair::shadowWidth(0.f, 9) == 1.f + 6.f + 4.f,
        "crosshair: a junk edge and zero arm still give a bounded shadow");
    check(std::string(xhair::styleName(xhair::tee)) == "T" && std::string(xhair::colorName(5)) == "yellow",
        "crosshair: style and colour names are short and lowercase");
    // 1.22.0: the seventh colour ("rgb") cycles the hue wheel.
    check(xhair::colorCount == 7 && std::string(xhair::colorName(6)) == "rgb",
        "crosshair: the rgb colour is named and counted");
    {
        const xhair::Rgb r0 = xhair::colorAt(6, 0.f);
        const xhair::Rgb r1 = xhair::colorAt(6, 1.f);
        const xhair::Rgb r3 = xhair::colorAt(6, 3.f);
        const xhair::Rgb r5 = xhair::colorAt(6, 5.f);
        check(r0.r == 255 && r0.g == 0 && r0.b == 0, "crosshair: rgb starts on red at t=0");
        check(r1.r == 255 && r1.g == 255 && r1.b == 0, "crosshair: rgb reaches yellow at t=1s");
        check(r3.g == 255 && r3.b == 255 && r3.r == 0, "crosshair: rgb reaches cyan at t=3s");
        check(r5.r == 255 && r5.b == 255 && r5.g == 0, "crosshair: rgb reaches magenta at t=5s");
        check(r1.g == 255 && r0.g == 0 && r3.b == 255, "crosshair: the hue wheel actually moves");
        check(xhair::colorAt(6, 6.f).r == 255 && xhair::colorAt(6, 6.f).g == 0 && xhair::colorAt(6, 6.f).b == 0,
            "crosshair: the rgb wheel wraps every 6 seconds");
        const xhair::Rgb fixed = xhair::colorAt(3, 1.7f);
        check(fixed.r == 255 && fixed.g == 80 && fixed.b == 80, "crosshair: fixed colours ignore the clock");
        check(xhair::color(2).b == 255, "crosshair: color() stays the static palette");
        check(xhair::preset(xhair::presetCount - 1).color < 6, "crosshair: presets use fixed colours");
    }
    // 1.26.0: RGB cycle speed, normal 6 s -> fast 3 s -> slow 12 s -> normal.
    check(xhair::huePeriod(0) == 6.f && xhair::huePeriod(1) == 3.f && xhair::huePeriod(2) == 12.f,
        "crosshair: rgb speeds turn the hue every 6, 3 and 12 seconds");
    check(xhair::huePeriod(-5) == 6.f && xhair::huePeriod(99) == 12.f && xhair::huePeriod(42) == 12.f,
        "crosshair: a junk rgb speed clamps to normal or slow");
    check(xhair::rgbSpeedNext(0) == 1 && xhair::rgbSpeedNext(1) == 2 && xhair::rgbSpeedNext(2) == 0,
        "crosshair: the rgb speed cycles normal, fast, slow and back");
    check(xhair::rgbSpeedNext(-3) == 1 && xhair::rgbSpeedNext(50) == 0,
        "crosshair: the cycle clamps before it advances");
    check(std::string(xhair::rgbSpeedName(0)) == "normal" && std::string(xhair::rgbSpeedName(1)) == "fast"
            && std::string(xhair::rgbSpeedName(2)) == "slow" && std::string(xhair::rgbSpeedName(9)) == "slow",
        "crosshair: rgb speed names are normal, fast and slow");
    {
        const xhair::Rgb fast = xhair::colorAt(6, 1.5f, xhair::huePeriod(1));
        const xhair::Rgb slow = xhair::colorAt(6, 2.f, xhair::huePeriod(2));
        const xhair::Rgb normal = xhair::colorAt(6, 1.f, xhair::huePeriod(0));
        check(fast.r == 0 && fast.g == 255 && fast.b == 255,
            "crosshair: fast reaches cyan after 1.5 seconds (half of 3 s)");
        check(slow.r == 255 && slow.g == 255 && slow.b == 0,
            "crosshair: slow reaches yellow after 2 seconds (a sixth of 12 s)");
        check(normal.r == 255 && normal.g == 255 && normal.b == 0,
            "crosshair: normal keeps the 6 second wheel");
        const xhair::Rgb zero = xhair::colorAt(6, 3.f, 0.f);
        const xhair::Rgb negative = xhair::colorAt(6, 0.5f, -2.f);
        check(zero.g == 255 && zero.b == 255 && zero.r == 0,
            "crosshair: a zero period falls back to 6 seconds");
        check(negative.r == 255 && negative.g >= 120 && negative.g <= 136 && negative.b == 0,
            "crosshair: a negative period falls back to 6 seconds");
        check(xhair::colorAt(3, 1.7f, 3.f).r == 255 && xhair::colorAt(3, 1.7f, 3.f).g == 80,
            "crosshair: fixed colours ignore the rgb period too");
    }
    check(std::string(xhair::styleName(99)) == "cross" && std::string(xhair::colorName(-1)) == "white",
        "crosshair: unknown style and colour names fall back to the defaults");
    const xhair::Rgb green = xhair::color(1);
    check(green.g == 255 && green.r == 120, "crosshair: colour index picks the palette entry");
    const xhair::Rgb fallback = xhair::color(42);
    check(fallback.r == 245 && fallback.g == 245 && fallback.b == 245,
        "crosshair: an unknown colour falls back to white");
    // 1.21.0: built-in preset looks, one click sets everything.
    check(xhair::presetCount == 4, "crosshair: four preset looks");
    const xhair::Preset classic = xhair::preset(0);
    check(classic.style == xhair::cross && classic.length == 8.f && classic.gap == 4.f &&
        classic.dot && classic.outline && classic.color == 0,
        "crosshair: classic preset is the default cross");
    const xhair::Preset ringLook = xhair::preset(2);
    check(ringLook.style == xhair::circle && ringLook.color == 2 && ringLook.length == 6.f &&
        ringLook.gap == 6.f, "crosshair: ring preset is a cyan circle");
    const xhair::Preset speed = xhair::preset(3);
    check(speed.style == xhair::cross && !speed.dot && speed.color == 3, "crosshair: speed preset is a red cross without a dot");
    check(std::string(xhair::presetName(1)) == "precision" &&
        std::string(xhair::presetName(99)) == "classic",
        "crosshair: preset names and unknown index fallback");
    const xhair::Preset p1 = xhair::preset(1);
    check(p1.style == xhair::dot && p1.gap == 0.f && p1.thickness == 2.f,
        "crosshair: precision preset is a centre dot with no gap");
    // 1.23.0: breathe makes the arms breathe between breatheMin and full length.
    check(xhair::breatheMin == 0.86f && xhair::breathePeriod == 1.6f,
        "crosshair: breathe runs from 0.86 to 1.0 every 1.6 s");
    check(approx(xhair::breatheScale(0.f), 1.f) && approx(xhair::breatheScale(-2.f), 1.f),
        "crosshair: breathe starts at full length and ignores a negative clock");
    check(approx(xhair::breatheScale(0.8f), xhair::breatheMin), "crosshair: breathe reaches its shortest arm at half a period");
    check(approx(xhair::breatheScale(1.6f), 1.f), "crosshair: breathe repeats every 1.6 s");
    {
        bool inRange = true;
        float low = 1.f, high = 0.f;
        for (int i = 0; i <= 320; ++i) {
            const float v = xhair::breatheScale(static_cast<float>(i) * 0.01f);
            if (v < xhair::breatheMin - 0.0001f || v > 1.f + 0.0001f) inRange = false;
            if (v < low) low = v;
            if (v > high) high = v;
        }
        check(inRange, "crosshair: breathe never leaves 0.86..1.0");
        check(approx(low, xhair::breatheMin) && approx(high, 1.f), "crosshair: breathe sweeps the whole range");
    }
    {
        const xhair::Shape full = xhair::breathed(xhair::cross, 10.f, 4.f, 2.f, true, 0.f);
        const xhair::Shape shortArm = xhair::breathed(xhair::cross, 10.f, 4.f, 2.f, true, 0.8f);
        check(full.seg[0].x2 == 14.f, "crosshair: breathed at t=0 matches the plain cross");
        check(approx(shortArm.seg[0].x1, 4.f) && approx(shortArm.seg[0].x2, 12.6f),
            "crosshair: breathed shortens the arm from the end and keeps the gap");
        check(approx(shortArm.dotRadius, full.dotRadius), "crosshair: breathed keeps the centre dot size");
        const xhair::Shape ringShort = xhair::breathed(xhair::circle, 6.f, 6.f, 2.f, true, 0.8f);
        check(approx(ringShort.ringRadius, 6.f + 6.f * xhair::breatheMin),
            "crosshair: breathed shrinks the ring radius by the same scale");
        const xhair::Shape clamped = xhair::breathed(xhair::cross, 10.f, 4.f, 2.f, false, 0.8f);
        check(clamped.seg[0].x2 < full.seg[0].x2, "crosshair: breathed moves the arm end inward");
    }
    // 1.28.0: opacity scales the fill, outline and shadow alpha; 20..100 clamps.
    check(xhair::opacityMin == 20 && xhair::opacityMax == 100 && xhair::opacityDefault == 100,
        "crosshair: opacity runs from 20 to 100 percent with a full default");
    check(xhair::clampOpacity(5) == 20 && xhair::clampOpacity(150) == 100 && xhair::clampOpacity(55) == 55,
        "crosshair: opacity clamps to 20..100");
    check(xhair::opacityAlpha(255, 100) == 255 && xhair::opacityAlpha(255, 50) == 128 &&
        xhair::opacityAlpha(190, 50) == 95 && xhair::opacityAlpha(110, 50) == 55,
        "crosshair: opacity scales the fill, outline and shadow alpha");
    check(xhair::opacityAlpha(255, 20) == 51 && xhair::opacityAlpha(255, 500) == 255,
        "crosshair: the lowest opacity keeps 20 percent and junk clamps");
    // 1.30.0: preview fit keeps 1:1 while the sight fits and scales down after.
    check(approx(xhair::previewScale(8.f, 4.f, 2.f, 2, 50.f), 1.f),
        "crosshair: the default sight fits the preview at 1:1");
    check(approx(xhair::previewScale(30.f, 20.f, 6.f, 6, 24.f), 24.f / 56.f),
        "crosshair: a large sight scales down to the preview height");
    check(approx(xhair::previewScale(8.f, 4.f, 2.f, 2, 14.f), 1.f),
        "crosshair: a sight that exactly fills the preview keeps 1:1");
    check(approx(xhair::previewScale(-5.f, -2.f, 0.f, 2, 20.f), 1.f),
        "crosshair: junk sizes keep the preview at 1:1");
    check(approx(xhair::previewScale(8.f, 4.f, 2.f, 2, 0.f), 1.f),
        "crosshair: a zero preview height keeps 1:1");
}

void testOffscreen()
{
    const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);

    // On screen: the ESP box already shows the enemy, so no edge arrow.
    check(!wraith::edgeMarker(cam, { 0.f, 0.f, 10.f }).visible,
        "offscreen: a point on screen draws no arrow");
    check(!wraith::edgeMarker(cam, { 0.f, 4.f, 10.f }).visible,
        "offscreen: a point near the top that is still inside stays on screen");

    // Enemy straight to the right: right edge, half way down.
    const wraith::EdgeMarker right = wraith::edgeMarker(cam, { 50.f, 0.f, 0.f });
    check(right.visible, "offscreen: a point to the right draws an arrow");
    check(approx(right.x, 1920.f - 28.f, 0.5f) && approx(right.y, 540.f, 0.5f),
        "offscreen: the right arrow sits on the right edge");
    check(approx(right.dirX, 1.f, 0.001f) && approx(right.dirY, 0.f, 0.001f),
        "offscreen: the right arrow points right");

    // Enemy behind: bottom edge, pointing down.
    const wraith::EdgeMarker behind = wraith::edgeMarker(cam, { 0.f, 0.f, -50.f });
    check(behind.visible && approx(behind.x, 960.f, 0.5f) && approx(behind.y, 1080.f - 28.f, 0.5f),
        "offscreen: an enemy behind sits on the bottom edge");
    check(approx(behind.dirX, 0.f, 0.001f) && approx(behind.dirY, 1.f, 0.001f),
        "offscreen: an enemy behind points down");

    // Enemy behind and to the right: bottom right corner.
    const wraith::EdgeMarker backRight = wraith::edgeMarker(cam, { 50.f, 0.f, -50.f });
    check(backRight.visible && backRight.dirX > 0.6f && backRight.dirY > 0.6f,
        "offscreen: an enemy behind right points to the bottom right");
    check(approx(backRight.x, 960.f + 512.f, 0.5f) && approx(backRight.y, 1080.f - 28.f, 0.5f),
        "offscreen: the bottom right arrow lands on the inset edge");

    // Enemy far above: top edge, pointing up.
    const wraith::EdgeMarker above = wraith::edgeMarker(cam, { 0.f, 50.f, 10.f });
    check(above.visible && approx(above.x, 960.f, 0.5f) && approx(above.y, 28.f, 0.5f),
        "offscreen: an enemy above sits on the top edge");
    check(approx(above.dirX, 0.f, 0.001f) && approx(above.dirY, -1.f, 0.001f),
        "offscreen: an enemy above points up");

    // An enemy just outside the horizontal field of view maps to the right edge.
    const wraith::EdgeMarker off = wraith::edgeMarker(cam, { 20.f, 0.f, 10.f });
    check(off.visible && approx(off.x, 1920.f - 28.f, 0.5f) && approx(off.dirY, 0.f, 0.001f),
        "offscreen: an enemy outside the field of view maps to the side edge");

    // Bad input draws nothing.
    wraith::Camera bad = cam;
    bad.valid = false;
    check(!wraith::edgeMarker(bad, { 50.f, 0.f, 0.f }).visible,
        "offscreen: an invalid camera draws nothing");
    check(!wraith::edgeMarker(cam, { 0.f, 0.f, 0.f }).visible,
        "offscreen: a point at the camera draws nothing");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(!wraith::edgeMarker(cam, { nan, 0.f, 0.f }).visible,
        "offscreen: a NaN point draws nothing");

    // A tiny screen keeps the margin inside the panel.
    const wraith::Camera small = makeCamera(0.f, 0.f, 40, 30);
    const wraith::EdgeMarker tiny = wraith::edgeMarker(small, { 50.f, 0.f, 0.f }, 28.f);
    check(tiny.visible && tiny.x >= 0.f && tiny.x <= 40.f && tiny.y >= 0.f && tiny.y <= 30.f,
        "offscreen: a small screen keeps the arrow inside");

    // Arrow triangle: the tip is one size along the direction, the base behind.
    const wraith::ArrowShape arrow = wraith::arrowShape(100.f, 200.f, 1.f, 0.f, 10.f);
    check(approx(arrow.x[0], 110.f, 0.01f) && approx(arrow.y[0], 200.f, 0.01f),
        "offscreen: the arrow tip points along the direction");
    check(arrow.x[1] < 100.f && arrow.x[2] < 100.f && arrow.y[1] != arrow.y[2],
        "offscreen: the arrow base sits behind the tip");
    const wraith::ArrowShape flat = wraith::arrowShape(0.f, 0.f, 0.f, 0.f, 1.f);
    check(flat.y[0] < 0.f, "offscreen: a zero direction still draws a valid arrow");
}

wraith::Player makePlayer(uintptr_t root, int team, float health, float distance,
    wraith::Vec3 point, bool head = true)
{
    wraith::Player p{};
    p.root = root;
    p.team = team;
    p.health = health;
    p.distance = distance;
    if (head) {
        p.head = point;
        p.hasHead = true;
        p.body = { point.x, point.y - 1.f, point.z };
        p.hasBody = true;
    } else {
        p.body = point;
        p.hasBody = true;
    }
    return p;
}

void testAimPick()
{
    const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
    // Team 1 is mine. Player 2 sits closest to the crosshair, player 3 is
    // nearest and has the lowest health, player 4 is a mate and 5 is downed.
    const std::vector<wraith::Player> players = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(2, 2, 80.f, 30.f, { 2.f, 0.f, 10.f }),
        makePlayer(3, 2, 20.f, 10.f, { 6.f, 0.f, 10.f }),
        makePlayer(4, 1, 100.f, 5.f, { 0.f, 0.f, 8.f }),
        makePlayer(5, 2, 0.f, 3.f, { 0.f, 0.f, 9.f }),
    };
    const int myTeam = 1;

    const wraith::AimPick cross = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, myTeam,
        wraith::aimCrosshair);
    check(cross.found && cross.root == 2, "aim pick: crosshair rule picks the player nearest the centre");
    check(approx(cross.point.x, 2.f) && approx(cross.point.z, 10.f),
        "aim pick: the pick carries the head point");

    const wraith::AimPick pickNear = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, myTeam,
        wraith::aimNearest);
    check(pickNear.found && pickNear.root == 3,
        "aim pick: nearest rule picks the closest enemy in the world");

    const wraith::AimPick pickWeak = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, myTeam,
        wraith::aimLowestHealth);
    check(pickWeak.found && pickWeak.root == 3, "aim pick: lowest health rule picks the weakest enemy");

    // Downed enemies are skipped when health is readable (the list holds a
    // player above zero) and the mate is skipped when a team is passed in.
    bool skippedDead = true;
    for (const wraith::AimPick& pick : { cross, pickNear, pickWeak }) {
        if (!pick.found || pick.root == 5 || pick.root == 4) skippedDead = false;
    }
    check(skippedDead, "aim pick: a downed enemy and a mate are skipped");

    // With no team filter the mate counts; nearest picks it at 5 m.
    const wraith::AimPick pickAnyTeam = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 0,
        wraith::aimNearest);
    check(pickAnyTeam.found && pickAnyTeam.root == 4,
        "aim pick: no team filter lets the mate count");

    // Max distance cuts the far player.
    const wraith::AimPick pickLimit = wraith::pickAimTarget(players, cam, 1, 600.f, 20.f, myTeam,
        wraith::aimNearest);
    check(pickLimit.found && pickLimit.root == 3, "aim pick: max distance drops the far player");

    // Screen radius cuts the player far from the centre.
    const wraith::AimPick pickNarrow = wraith::pickAimTarget(players, cam, 1, 300.f, 0.f, myTeam,
        wraith::aimCrosshair);
    check(pickNarrow.found && pickNarrow.root == 2,
        "aim pick: the screen radius keeps only the near centre");

    // A player with no head point aims at the body point.
    const std::vector<wraith::Player> bodyOnly = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(7, 2, 100.f, 12.f, { 0.f, -1.f, 10.f }, false),
    };
    const wraith::AimPick body = wraith::pickAimTarget(bodyOnly, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair);
    check(body.found && body.root == 7 && approx(body.point.y, -1.f),
        "aim pick: a player with no head aims at the body point");

    // When health reads zero for everyone the health offset is unknown, so
    // the downed player is not dropped and ties break on the crosshair.
    const std::vector<wraith::Player> noHealth = {
        makePlayer(1, 1, 0.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(8, 2, 0.f, 20.f, { 2.f, 0.f, 10.f }),
        makePlayer(9, 2, 0.f, 10.f, { 6.f, 0.f, 10.f }),
    };
    const wraith::AimPick unknown = wraith::pickAimTarget(noHealth, cam, 1, 600.f, 0.f, 1,
        wraith::aimLowestHealth);
    check(unknown.found && unknown.root == 8,
        "aim pick: zero health everywhere keeps the player and ties break on the crosshair");

    // Nothing in range returns no target.
    const wraith::AimPick none = wraith::pickAimTarget(players, cam, 1, 2.f, 0.f, myTeam,
        wraith::aimCrosshair);
    check(!none.found, "aim pick: an empty radius returns no target");

    check(std::string(wraith::aimPriorityName(0)) == "crosshair"
            && std::string(wraith::aimPriorityName(1)) == "nearest"
            && std::string(wraith::aimPriorityName(2)) == "health"
            && std::string(wraith::aimPriorityName(3)) == "combined"
            && std::string(wraith::aimPriorityName(99)) == "combined"
            && wraith::clampAimPriority(-3) == 0,
        "aim pick: priority names and clamps");
}

void testNewFeatureSettings()
{
    namespace fs = std::filesystem;
    app::gSet.aimPriority = 0;
    app::gSet.offscreen = false;
    app::gSet.panicKey = app::key::end;
    app::gSet.aimMaxStep = 0.f;
    app::gSet.aimDeadzone = 0.f;
    const nlohmann::json j = { { "settings", { { "aim_priority", 9 }, { "offscreen", true } } } };
    std::string report;
    app::loadSettings(j, &report);
    check(app::gSet.aimPriority.load() == 3, "aim priority: a value above 3 clamps to combined");
    check(report.find("aim_priority") != std::string::npos,
        "aim priority: the clamp report names aim_priority");
    check(app::gSet.offscreen.load(), "offscreen: the arrows switch loads");
    check(app::unknownSettingKeys(j).empty(), "feature settings: both new keys are known");
    app::loadSettings(nlohmann::json{ { "settings", { { "aim_priority", -3 } } } }, &report);
    check(app::gSet.aimPriority.load() == 0, "aim priority: a negative value clamps to crosshair");

    // 1.32.0: panic key and the two aim limits clamp to their ranges.
    const nlohmann::json limits = { { "settings", {
        { "panic_key", 0 }, { "aim_max_step", 999.0 }, { "aim_deadzone", -5.0 } } } };
    report.clear();
    app::loadSettings(limits, &report);
    check(app::gSet.panicKey.load() == 1, "panic key: a key below 1 clamps to 1");
    check(app::gSet.aimMaxStep.load() == 200.f, "aim max step: a huge value clamps to 200 px");
    check(app::gSet.aimDeadzone.load() == 0.f, "aim deadzone: a negative value clamps to 0 px");
    check(report.find("panic_key") != std::string::npos
            && report.find("aim_max_step") != std::string::npos
            && report.find("aim_deadzone") != std::string::npos,
        "feature settings: the clamp report names the three new keys");
    check(app::unknownSettingKeys(limits).empty(), "feature settings: the three new keys are known");
    app::loadSettings(nlohmann::json{ { "settings", { { "panic_key", 300 } } } }, &report);
    check(app::gSet.panicKey.load() == 255, "panic key: a key above 255 clamps to 255");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-feature-settings";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    app::gSet.aimPriority = 1;
    app::gSet.offscreen = true;
    app::gSet.panicKey = 0x24;
    app::gSet.aimMaxStep = 45.f;
    app::gSet.aimDeadzone = 6.f;
    const std::string file = (dir / "settings.json").string();
    check(app::saveSettings(file), "feature settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("aim_priority") && block["aim_priority"] == 1,
        "feature settings: the saved file carries aim_priority");
    check(block.is_object() && block.contains("offscreen") && block["offscreen"] == true,
        "feature settings: the saved file carries offscreen");
    check(block.is_object() && block.contains("panic_key") && block["panic_key"] == 0x24,
        "feature settings: the saved file carries panic_key");
    check(block.is_object() && block.contains("aim_max_step") && block["aim_max_step"] == 45.f,
        "feature settings: the saved file carries aim_max_step");
    check(block.is_object() && block.contains("aim_deadzone") && block["aim_deadzone"] == 6.f,
        "feature settings: the saved file carries aim_deadzone");
    check(app::unknownSettingKeys(saved).empty(), "feature settings: a fresh save has no unknown key");
    app::gSet.aimPriority = 0;
    app::gSet.offscreen = false;
    app::gSet.panicKey = app::key::end;
    app::gSet.aimMaxStep = 0.f;
    app::gSet.aimDeadzone = 0.f;
    app::loadSettings(saved);
    check(app::gSet.aimPriority.load() == 1 && app::gSet.offscreen.load(),
        "feature settings: both keys load back");
    check(app::gSet.panicKey.load() == 0x24 && app::gSet.aimMaxStep.load() == 45.f
            && app::gSet.aimDeadzone.load() == 6.f,
        "feature settings: panic key and the aim limits load back");
    app::gSet.aimPriority = 0;
    app::gSet.offscreen = false;
    app::gSet.panicKey = app::key::end;
    app::gSet.aimMaxStep = 0.f;
    app::gSet.aimDeadzone = 0.f;
    fs::remove_all(dir, ec);
}

void testAimCurve()
{
    // No limits: each axis moves error / smooth, the rule before 1.32.0.
    const wraith::AimStep plain = wraith::aimStepPixels(80.f, -40.f, 8.f, 4.f, 0.f, 0.f);
    check(approx(plain.dx, 10.f) && approx(plain.dy, -10.f),
        "aim curve: each axis divides the error by its smoothing");
    const wraith::AimStep snap = wraith::aimStepPixels(12.f, 6.f, 1.f, 1.f, 0.f, 0.f);
    check(approx(snap.dx, 12.f) && approx(snap.dy, 6.f),
        "aim curve: smoothing 1 moves the whole error");
    const wraith::AimStep low = wraith::aimStepPixels(12.f, 6.f, 0.2f, -3.f, 0.f, 0.f);
    check(approx(low.dx, 12.f) && approx(low.dy, 6.f),
        "aim curve: a smoothing value below 1 counts as 1");

    // Max step caps the length of the whole step, not each axis.
    const wraith::AimStep capped = wraith::aimStepPixels(300.f, 400.f, 1.f, 1.f, 50.f, 0.f);
    const float length = std::sqrt(capped.dx * capped.dx + capped.dy * capped.dy);
    check(approx(length, 50.f, 0.01f), "aim curve: max step caps the step length");
    check(approx(capped.dx, 30.f, 0.01f) && approx(capped.dy, 40.f, 0.01f),
        "aim curve: the capped step keeps its direction");
    const wraith::AimStep under = wraith::aimStepPixels(30.f, 40.f, 1.f, 1.f, 50.f, 0.f);
    check(approx(under.dx, 30.f) && approx(under.dy, 40.f),
        "aim curve: a step under the cap is not changed");
    const wraith::AimStep cappedSmooth = wraith::aimStepPixels(400.f, 0.f, 8.f, 8.f, 10.f, 0.f);
    check(approx(cappedSmooth.dx, 10.f) && approx(cappedSmooth.dy, 0.f),
        "aim curve: max step applies after smoothing");

    // Deadzone holds still inside the radius and moves at or past it.
    const wraith::AimStep inside = wraith::aimStepPixels(3.f, 4.f, 1.f, 1.f, 0.f, 6.f);
    check(inside.dx == 0.f && inside.dy == 0.f,
        "aim curve: a target inside the deadzone does not move the aim");
    const wraith::AimStep edge = wraith::aimStepPixels(6.f, 0.f, 1.f, 1.f, 0.f, 6.f);
    check(approx(edge.dx, 6.f), "aim curve: a target on the deadzone edge still moves");
    const wraith::AimStep outside = wraith::aimStepPixels(0.f, -10.f, 2.f, 2.f, 0.f, 6.f);
    check(approx(outside.dx, 0.f) && approx(outside.dy, -5.f),
        "aim curve: a target outside the deadzone moves as before");

    // Junk input never produces a move.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const wraith::AimStep bad = wraith::aimStepPixels(nan, 10.f, 1.f, 1.f, 0.f, 0.f);
    check(bad.dx == 0.f && bad.dy == 0.f, "aim curve: a NaN error does not move the aim");
    const wraith::AimStep badSmooth = wraith::aimStepPixels(10.f, 10.f, nan, 1.f, 0.f, 0.f);
    check(badSmooth.dx == 0.f && badSmooth.dy == 0.f,
        "aim curve: a NaN smoothing value does not move the aim");
    const wraith::AimStep badLimits = wraith::aimStepPixels(10.f, 0.f, 1.f, 1.f, nan, nan);
    check(approx(badLimits.dx, 10.f), "aim curve: NaN limits count as off");
}

void testPanic()
{
    wraith::panic::State state;
    check(!state.active && !wraith::panic::hidesDraw(state, false)
            && !wraith::panic::blocksInput(state),
        "panic: starts off and draws normally");

    // First press: on, remembers that the overlay draw was hidden.
    check(wraith::panic::press(state, true), "panic: the first press turns panic on");
    check(state.active && state.overlayHiddenBefore,
        "panic: it remembers the overlay draw was hidden");
    check(wraith::panic::hidesDraw(state, false) && wraith::panic::blocksInput(state),
        "panic: it hides the draw and blocks aim and trigger");

    // Second press: off, the overlay draw stays hidden the way it was.
    check(!wraith::panic::press(state, false), "panic: the second press turns panic off");
    check(!state.active && state.overlayHiddenBefore,
        "panic: turning off keeps the remembered overlay state");
    check(wraith::panic::hidesDraw(state, state.overlayHiddenBefore),
        "panic: the overlay stays hidden when it was hidden before");
    check(!wraith::panic::blocksInput(state), "panic: aim and trigger work again");

    // A press while the overlay was visible restores it visible.
    check(wraith::panic::press(state, false), "panic: a press with the overlay visible turns it on");
    check(!state.overlayHiddenBefore, "panic: it remembers the overlay draw was visible");
    check(!wraith::panic::press(state, false), "panic: the next press turns it off again");
    check(!wraith::panic::hidesDraw(state, state.overlayHiddenBefore),
        "panic: the overlay comes back visible");
}

void testCrosshairSettings()
{
    namespace fs = std::filesystem;
    app::gSet.crosshair = true; app::gSet.crosshairStyle = 0; app::gSet.crosshairLength = 8.f;
    app::gSet.crosshairGap = 4.f; app::gSet.crosshairThickness = 2.f; app::gSet.crosshairDot = true;
    app::gSet.crosshairOutline = true; app::gSet.crosshairBreathe = false; app::gSet.crosshairShadow = false; app::gSet.crosshairOpacity = 100.f; app::gSet.crosshairRgbSpeed = 0; app::gSet.crosshairColor = 0;
    const nlohmann::json j = { { "settings", {
        { "crosshair", false }, { "crosshair_style", 9 }, { "crosshair_length", 500.0 },
        { "crosshair_gap", -4.0 }, { "crosshair_thickness", 0.0 }, { "crosshair_dot", false },
        { "crosshair_outline", false }, { "crosshair_breathe", true }, { "crosshair_edge", 12 },
        { "crosshair_shadow", true }, { "crosshair_opacity", 5.0 },
        { "crosshair_rgb_speed", 2 }, { "crosshair_color", 12 },
    } } };
    std::string report;
    app::loadSettings(j, &report);
    check(!app::gSet.crosshair.load(), "crosshair: the master switch loads");
    check(app::gSet.crosshairStyle.load() == 3, "crosshair: a style past T clamps to T");
    check(app::gSet.crosshairLength.load() == 30.f, "crosshair: a long arm clamps to 30");
    check(app::gSet.crosshairGap.load() == 0.f, "crosshair: a negative gap clamps to 0");
    check(app::gSet.crosshairThickness.load() == 1.f, "crosshair: zero thickness clamps to 1");
    check(!app::gSet.crosshairDot.load() && !app::gSet.crosshairOutline.load(),
        "crosshair: dot and outline load");
    check(app::gSet.crosshairBreathe.load(), "crosshair: the breathe flag loads");
    check(app::gSet.crosshairEdge.load() == 6, "crosshair: an edge past 6 clamps to 6");
    check(report.find("crosshair_edge") != std::string::npos, "crosshair: the clamp report names the edge");
    check(app::gSet.crosshairShadow.load(), "crosshair: the shadow flag loads");
    check(app::gSet.crosshairOpacity.load() == 20.f, "crosshair: an opacity below 20 clamps to 20");
    check(report.find("crosshair_opacity") != std::string::npos,
        "crosshair: the clamp report names the opacity");
    check(app::gSet.crosshairRgbSpeed.load() == 2, "crosshair: the rgb speed loads");
    check(app::gSet.crosshairColor.load() == 6, "crosshair: a colour past rgb clamps to rgb");
    check(report.find("crosshair_style") != std::string::npos, "crosshair: the clamp report names the style");
    check(report.find("crosshair_color") != std::string::npos, "crosshair: the clamp report names the colour");
    check(app::unknownSettingKeys(j).empty(), "crosshair: every crosshair key is known");

    // Round trip through saveSettings: the saved document carries all ten
    // keys and a second load reads the same values back.
    const fs::path dir = fs::temp_directory_path() / "combat-wraith-crosshair-test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    check(app::saveSettings(file), "crosshair: the settings file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    bool allKeys = block.is_object();
    for (const char* key : { "crosshair", "crosshair_style", "crosshair_length", "crosshair_gap",
             "crosshair_thickness", "crosshair_dot", "crosshair_outline", "crosshair_breathe",
             "crosshair_edge", "crosshair_shadow", "crosshair_opacity", "crosshair_rgb_speed",
             "crosshair_color" })
        allKeys = allKeys && block.contains(key);
    check(allKeys, "crosshair: the saved file carries all thirteen keys");
    app::gSet.crosshair = true; app::gSet.crosshairStyle = 0; app::gSet.crosshairLength = 8.f;
    app::gSet.crosshairGap = 4.f; app::gSet.crosshairThickness = 2.f; app::gSet.crosshairDot = true;
    app::gSet.crosshairOutline = true; app::gSet.crosshairBreathe = false; app::gSet.crosshairShadow = false; app::gSet.crosshairOpacity = 100.f; app::gSet.crosshairRgbSpeed = 0; app::gSet.crosshairColor = 0;
    app::loadSettings(saved);
    check(!app::gSet.crosshair.load() && app::gSet.crosshairStyle.load() == 3
            && app::gSet.crosshairLength.load() == 30.f && app::gSet.crosshairColor.load() == 6,
        "crosshair: a saved file loads the same values back");
    check(app::gSet.crosshairBreathe.load(), "crosshair: the breathe flag round-trips through the file");
    check(app::gSet.crosshairEdge.load() == 6, "crosshair: the outline edge round-trips through the file");
    check(app::gSet.crosshairShadow.load(), "crosshair: the shadow flag round-trips through the file");
    check(app::gSet.crosshairOpacity.load() == 20.f, "crosshair: the opacity round-trips through the file");
    check(app::gSet.crosshairRgbSpeed.load() == 2, "crosshair: the rgb speed round-trips through the file");
    check(app::unknownSettingKeys(saved).empty(), "crosshair: a fresh save has no unknown key");

    // Presets only touch the aim, trigger and ESP sliders: the crosshair stays.
    app::gSet.crosshairStyle = 2; app::gSet.crosshairColor = 4;
    app::applyPreset(0);
    check(app::gSet.crosshairStyle.load() == 2 && app::gSet.crosshairColor.load() == 4,
        "crosshair: applying a preset leaves the crosshair alone");

    // Leave globals at defaults.
    app::gSet.crosshair = true; app::gSet.crosshairStyle = 0; app::gSet.crosshairLength = 8.f;
    app::gSet.crosshairGap = 4.f; app::gSet.crosshairThickness = 2.f; app::gSet.crosshairDot = true;
    app::gSet.crosshairOutline = true; app::gSet.crosshairBreathe = false; app::gSet.crosshairShadow = false;
    app::gSet.crosshairEdge = 2; app::gSet.crosshairOpacity = 100.f; app::gSet.crosshairRgbSpeed = 0; app::gSet.crosshairColor = 0;
    app::gSet.aimSmooth = 8.f; app::gSet.aimSmoothY = 8.f;
    app::gSet.boxStyle = 0; app::gSet.boxFilled = false; app::gSet.accent = 0;
    app::gSet.aimToggle = false; app::gSet.aimFov = 140.f; app::gSet.aimSmooth = 8.f;
    fs::remove_all(dir, ec);
}

void testTuning()
{
    namespace fs = std::filesystem;
    const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
    const std::vector<wraith::Player> players = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(2, 2, 80.f, 30.f, { 2.f, 0.f, 10.f }),
        makePlayer(3, 2, 20.f, 10.f, { 6.f, 0.f, 10.f }),
    };

    // 1.35.0: aim point. Head is the default; body aims at the body point.
    const wraith::AimPick head = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead);
    check(head.found && head.root == 2 && approx(head.point.y, 0.f),
        "aim point: head is the default and uses the head point");
    const wraith::AimPick body = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimBody);
    check(body.found && body.root == 2 && approx(body.point.y, -1.f),
        "aim point: body uses the body point");
    const std::vector<wraith::Player> bodyOnly = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(7, 2, 100.f, 12.f, { 0.f, -1.f, 10.f }, false),
    };
    const wraith::AimPick fallback = wraith::pickAimTarget(bodyOnly, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead);
    check(fallback.found && fallback.root == 7 && approx(fallback.point.y, -1.f),
        "aim point: head falls back to the body point when no head is known");
    check(std::string(wraith::aimPointName(0)) == "head"
            && std::string(wraith::aimPointName(1)) == "chest"
            && std::string(wraith::aimPointName(2)) == "neck"
            && std::string(wraith::aimPointName(3)) == "waist"
            && std::string(wraith::aimPointName(4)) == "legs"
            && std::string(wraith::aimPointName(9)) == "head" && wraith::clampAimPoint(-2) == 0
            && wraith::clampAimPoint(4) == 4,
        "aim point: names and clamps");

    // 1.35.0: sticky target. The old target holds inside the delay, then the
    // better one takes over; a dead or out-of-range target drops at once.
    wraith::StickyTarget sticky{};
    const wraith::AimPick first = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky, 1000.0, 300);
    check(first.found && first.root == 2 && sticky.root == 2,
        "sticky: the first pick locks and starts the hold");
    std::vector<wraith::Player> moved = players;
    moved[2].head = { 0.f, 0.f, 10.f };
    moved[2].body = { 0.f, -1.f, 10.f };
    const wraith::AimPick held = wraith::pickAimTargetSticky(moved, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky, 1100.0, 300);
    check(held.found && held.root == 2, "sticky: the old target holds inside the delay");
    const wraith::AimPick switched = wraith::pickAimTargetSticky(moved, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky, 1400.0, 300);
    check(switched.found && switched.root == 3 && sticky.root == 3,
        "sticky: the better target takes over after the delay");
    wraith::StickyTarget sticky2{};
    wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1, wraith::aimCrosshair,
        wraith::aimHead, sticky2, 1000.0, 300);
    std::vector<wraith::Player> dead = players;
    dead[1].health = 0.f;
    const wraith::AimPick dropped = wraith::pickAimTargetSticky(dead, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky2, 1050.0, 300);
    check(dropped.found && dropped.root == 3 && sticky2.root == 3,
        "sticky: a dead target drops at once");
    wraith::StickyTarget sticky3{};
    wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1, wraith::aimCrosshair,
        wraith::aimHead, sticky3, 1000.0, 0);
    const wraith::AimPick instant = wraith::pickAimTargetSticky(moved, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky3, 1010.0, 0);
    check(instant.found && instant.root == 3, "sticky: delay 0 switches at once");
    const wraith::AimPick none = wraith::pickAimTargetSticky(players, cam, 1, 2.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky3, 1020.0, 300);
    check(!none.found && sticky3.root == 0, "sticky: no target clears the hold");

    // 1.35.0: start delay.
    check(wraith::aimDelayReady(0.0, 0), "start delay: 0 moves at once");
    check(!wraith::aimDelayReady(120.0, 200), "start delay: waits inside the delay");
    check(wraith::aimDelayReady(200.0, 200), "start delay: moves when the delay is met");
    check(!wraith::aimDelayReady(-5.0, 0), "start delay: a bad elapsed time never moves");

    // 1.37.0: trigger wait with jitter.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(wraith::triggerWaitMs(120, 0, 0.5f) == 120, "trigger wait: 0 jitter keeps the delay");
    check(wraith::triggerWaitMs(120, 100, 0.f) == 120, "trigger wait: roll 0 adds nothing");
    check(wraith::triggerWaitMs(120, 100, 1.f) == 220, "trigger wait: roll 1 adds the full jitter");
    check(wraith::triggerWaitMs(120, 100, 0.5f) == 170, "trigger wait: roll 0.5 adds half");
    check(wraith::triggerWaitMs(-5, 100, 0.f) == 0, "trigger wait: a negative delay clamps to 0");
    check(wraith::triggerWaitMs(120, 500, 1.f) == 320, "trigger wait: the jitter clamps to 200");
    check(wraith::triggerWaitMs(120, 100, nan) == 120, "trigger wait: a bad roll keeps the delay");
    check(wraith::triggerWaitMs(120, 100, 2.f) == 220, "trigger wait: a roll above 1 clamps to 1");

    // 1.38.0: box line width.
    check(approx(esp::boxLineWidth(2, false), 1.6f), "box width: 2 keeps the old normal line");
    check(approx(esp::boxLineWidth(2, true), 2.4f), "box width: 2 keeps the old locked line");
    check(approx(esp::boxLineWidth(4, false), 3.2f), "box width: 4 draws a thicker line");
    check(approx(esp::boxLineWidth(0, false), 0.8f), "box width: a low value clamps to 1");
    check(approx(esp::boxLineWidth(9, true), 4.8f), "box width: a high value clamps to 4");

    // 1.37.0: radar dots stay inside the round radar.
    check(wraith::radarInRange(0.f, 0.f, 100.f), "radar range: the centre is inside");
    check(wraith::radarInRange(100.f, 0.f, 100.f), "radar range: the edge is inside");
    check(!wraith::radarInRange(80.f, 80.f, 100.f), "radar range: a corner dot is outside the circle");
    check(!wraith::radarInRange(0.f, 0.f, 0.f), "radar range: a zero range holds nothing");
    check(!wraith::radarInRange(nan, 0.f, 100.f), "radar range: a bad value is outside");

    // 1.39.0: aim prediction helpers.
    const wraith::LeadVec still = wraith::aimVelocity({ 1.f, 0.f, 2.f }, { 1.f, 0.f, 2.f }, 8.0);
    check(still.x == 0.f && still.y == 0.f && still.z == 0.f,
        "aim lead: a still target has no speed");
    const wraith::LeadVec moving = wraith::aimVelocity({ 0.f, 0.f, 0.f }, { 0.08f, 0.f, 0.f }, 8.0);
    check(approx(moving.x, 10.f) && approx(moving.y, 0.f) && approx(moving.z, 0.f),
        "aim lead: 0.08 m in 8 ms is 10 m/s");
    const wraith::LeadVec fast = wraith::aimVelocity({ 0.f, 0.f, 0.f }, { 10.f, 0.f, 0.f }, 8.0);
    check(fast.x == 0.f && fast.y == 0.f && fast.z == 0.f,
        "aim lead: a speed above the cap gives no lead");
    const wraith::LeadVec gap = wraith::aimVelocity({ 0.f, 0.f, 0.f }, { 0.08f, 0.f, 0.f }, 400.0);
    check(gap.x == 0.f, "aim lead: a long gap gives no lead");
    const wraith::LeadVec badTime = wraith::aimVelocity({ 0.f, 0.f, 0.f }, { 0.08f, 0.f, 0.f }, 0.0);
    check(badTime.x == 0.f, "aim lead: a zero gap gives no lead");
    const wraith::LeadVec lead = wraith::aimLeadPoint({ 1.f, 2.f, 10.f }, { 10.f, 0.f, 0.f }, 100);
    check(approx(lead.x, 2.f) && approx(lead.y, 2.f) && approx(lead.z, 10.f),
        "aim lead: 100 ms at 10 m/s adds 1 m");
    const wraith::LeadVec noLead = wraith::aimLeadPoint({ 1.f, 2.f, 10.f }, { 10.f, 0.f, 0.f }, 0);
    check(approx(noLead.x, 1.f) && approx(noLead.y, 2.f) && approx(noLead.z, 10.f),
        "aim lead: 0 ms keeps the point");
    const wraith::LeadVec cappedLead = wraith::aimLeadPoint({ 0.f, 0.f, 0.f }, { 10.f, 0.f, 0.f }, 999);
    check(approx(cappedLead.x, 2.f), "aim lead: the lead time clamps to 200 ms");

    // 1.39.0: health bar side.
    check(approx(esp::healthBarX(100.f, 40.f, 0), 92.f), "health side: left is the old rule");
    check(approx(esp::healthBarX(100.f, 40.f, 1), 145.f), "health side: right sits past the box");
    check(approx(esp::healthBarX(100.f, 40.f, 9), 92.f), "health side: a bad side falls back to left");

    // 1.39.0: health bar width and head dot size.
    check(approx(esp::healthBarWidth(3), 3.f), "health width: 3 keeps the old bar");
    check(approx(esp::healthBarWidth(0), 1.f), "health width: a low value clamps to 1");
    check(approx(esp::healthBarWidth(9), 5.f), "health width: a high value clamps to 5");
    check(approx(esp::headDotRadius(4), 2.8f), "head size: 4 keeps the old dot");
    check(approx(esp::headDotRadius(2), 1.4f), "head size: 2 draws a small dot");
    check(approx(esp::headDotRadius(9), 5.6f), "head size: a high value clamps to 8");

    // 1.39.0: radar dot size.
    check(approx(wraith::radarDotRadius(3, false), 3.2f), "radar dot: 3 keeps the old normal dot");
    check(approx(wraith::radarDotRadius(3, true), 4.5f), "radar dot: 3 keeps the old locked dot");
    check(approx(wraith::radarDotOuter(3, false), 5.f), "radar dot: 3 keeps the old normal edge");
    check(approx(wraith::radarDotOuter(3, true), 6.5f), "radar dot: 3 keeps the old locked edge");
    check(approx(wraith::radarDotRadius(0, false), 2.2f), "radar dot: a low value clamps to 2");
    check(approx(wraith::radarDotRadius(9, true), 9.5f), "radar dot: a high value clamps to 8");

    // 1.39.0: square radar range.
    check(wraith::radarInRangeShape(80.f, 80.f, 100.f, true),
        "radar shape: a corner dot is inside the square");
    check(!wraith::radarInRangeShape(80.f, 80.f, 100.f, false),
        "radar shape: a corner dot is outside the circle");
    check(!wraith::radarInRangeShape(101.f, 0.f, 100.f, true),
        "radar shape: a dot past the square edge is outside");
    check(!wraith::radarInRangeShape(0.f, 0.f, 0.f, true),
        "radar shape: a zero range holds nothing");
    check(!wraith::radarInRangeShape(nan, 0.f, 100.f, true),
        "radar shape: a bad value is outside");

    // 1.40.0: box corner size. 28 keeps the old 28% width and 18% height arms.
    const esp::BoxLines oldCorners = esp::boxLines(1, 10.f, 20.f, 100.f, 200.f);
    check(oldCorners.count == 8 && approx(oldCorners.segs[0].x2, 38.f)
            && approx(oldCorners.segs[1].y2, 55.84f),
        "corner size: the default keeps the old corner arms");
    const esp::BoxLines bigCorners = esp::boxLines(1, 0.f, 0.f, 100.f, 200.f, 60);
    check(approx(bigCorners.segs[0].x2, 60.f) && approx(bigCorners.segs[1].y2, 76.8f),
        "corner size: 60 draws long corner arms");
    const esp::BoxLines smallCorners = esp::boxLines(1, 0.f, 0.f, 100.f, 200.f, 2);
    check(approx(smallCorners.segs[0].x2, 10.f) && approx(smallCorners.segs[1].y2, 12.8f),
        "corner size: a low value clamps to 10");
    const esp::BoxLines hugeCorners = esp::boxLines(1, 0.f, 0.f, 100.f, 200.f, 99);
    check(approx(hugeCorners.segs[0].x2, 60.f), "corner size: a high value clamps to 60");

    // 1.40.0: box fill strength. 11 keeps the old 28/255 fill.
    check(esp::boxFillAlpha(11) == 28, "fill strength: 11 keeps the old fill");
    check(esp::boxFillAlpha(5) == 13, "fill strength: 5 gives a light fill");
    check(esp::boxFillAlpha(60) == 153, "fill strength: 60 gives a strong fill");
    check(esp::boxFillAlpha(0) == 13, "fill strength: a low value clamps to 5");
    check(esp::boxFillAlpha(99) == 153, "fill strength: a high value clamps to 60");

    // 1.40.0: health bar on all four sides.
    const esp::Rect barLeft = esp::healthBarRect(100.f, 50.f, 40.f, 80.f, 0, 3);
    check(approx(barLeft.x, 92.f) && approx(barLeft.y, 50.f) && approx(barLeft.w, 3.f)
            && approx(barLeft.h, 80.f),
        "health rect: left keeps the old bar");
    const esp::Rect barRight = esp::healthBarRect(100.f, 50.f, 40.f, 80.f, 1, 3);
    check(approx(barRight.x, 145.f) && approx(barRight.y, 50.f) && approx(barRight.w, 3.f)
            && approx(barRight.h, 80.f),
        "health rect: right sits past the box");
    const esp::Rect barTop = esp::healthBarRect(100.f, 50.f, 40.f, 80.f, 2, 3);
    check(approx(barTop.x, 100.f) && approx(barTop.y, 42.f) && approx(barTop.w, 40.f)
            && approx(barTop.h, 3.f),
        "health rect: top sits above the box");
    const esp::Rect barBottom = esp::healthBarRect(100.f, 50.f, 40.f, 80.f, 3, 3);
    check(approx(barBottom.x, 100.f) && approx(barBottom.y, 135.f) && approx(barBottom.w, 40.f)
            && approx(barBottom.h, 3.f),
        "health rect: bottom sits below the box");
    const esp::Rect barBad = esp::healthBarRect(100.f, 50.f, 40.f, 80.f, 9, 3);
    check(approx(barBad.x, 92.f), "health rect: a bad side falls back to left");

    // 1.40.0: max targets and hide dead.
    check(esp::maxTargetsCount(0, 10) == 10, "max targets: 0 draws every player");
    check(esp::maxTargetsCount(-3, 10) == 10, "max targets: a negative value draws every player");
    check(esp::maxTargetsCount(5, 10) == 5, "max targets: 5 of 10 draws five");
    check(esp::maxTargetsCount(20, 10) == 10, "max targets: a cap above the list draws all");
    check(esp::maxTargetsCount(99, 50) == 32, "max targets: the cap clamps to 32");
    check(esp::maxTargetsCount(5, -1) == 0, "max targets: a bad list size gives zero");
    check(esp::hideDeadPlayer(0.f, true), "hide dead: zero health hides the player");
    check(!esp::hideDeadPlayer(0.f, false), "hide dead: the switch off keeps the player");
    check(!esp::hideDeadPlayer(50.f, true), "hide dead: a live player stays");
    check(!esp::hideDeadPlayer(-1.f, true), "hide dead: an unreadable health stays");

    // 1.40.0: fade with distance.
    check(approx(esp::fadeAlpha(0.f, 400.f), 1.f), "fade: a player at the camera is solid");
    check(approx(esp::fadeAlpha(200.f, 400.f), 0.675f), "fade: half distance is half faded");
    check(approx(esp::fadeAlpha(400.f, 400.f), 0.35f), "fade: max distance is the faintest");
    check(approx(esp::fadeAlpha(900.f, 400.f), 0.35f), "fade: past max distance stays faint");
    check(approx(esp::fadeAlpha(200.f, 0.f), 1.f), "fade: max distance 0 keeps full alpha");
    check(approx(esp::fadeAlpha(nan, 400.f), 1.f), "fade: a bad distance keeps full alpha");

    // 1.40.0: distance unit.
    check(approx(esp::distanceValue(10.f, 0), 10.f), "distance unit: 0 keeps meters");
    check(approx(esp::distanceValue(10.f, 1), 32.8084f), "distance unit: 1 shows feet");
    check(std::isnan(esp::distanceValue(nan, 1)), "distance unit: a bad value stays bad");
    check(std::string(esp::distanceUnitName(0)) == "m", "distance unit: 0 is m");
    check(std::string(esp::distanceUnitName(1)) == "ft", "distance unit: 1 is ft");
    check(std::string(esp::distanceUnitName(7)) == "m", "distance unit: a bad value is m");

    // 1.40.0: snapline width.
    check(approx(esp::snaplineWidth(1), 1.2f), "snapline width: 1 keeps the old line");
    check(approx(esp::snaplineWidth(4), 4.8f), "snapline width: 4 draws a thick line");
    check(approx(esp::snaplineWidth(0), 1.2f), "snapline width: a low value clamps to 1");
    check(approx(esp::snaplineWidth(9), 4.8f), "snapline width: a high value clamps to 4");

    // 1.40.0: radar corner.
    const wraith::RadarCenter c0 = wraith::radarCenter(0, 1920.f, 1080.f, 160.f);
    check(approx(c0.x, 104.f) && approx(c0.y, 976.f), "radar corner: 0 is bottom left");
    const wraith::RadarCenter c1 = wraith::radarCenter(1, 1920.f, 1080.f, 160.f);
    check(approx(c1.x, 104.f) && approx(c1.y, 104.f), "radar corner: 1 is top left");
    const wraith::RadarCenter c2 = wraith::radarCenter(2, 1920.f, 1080.f, 160.f);
    check(approx(c2.x, 1816.f) && approx(c2.y, 104.f), "radar corner: 2 is top right");
    const wraith::RadarCenter c3 = wraith::radarCenter(3, 1920.f, 1080.f, 160.f);
    check(approx(c3.x, 1816.f) && approx(c3.y, 976.f), "radar corner: 3 is bottom right");
    const wraith::RadarCenter cBad = wraith::radarCenter(9, 1920.f, 1080.f, 160.f);
    check(approx(cBad.x, 104.f) && approx(cBad.y, 976.f),
        "radar corner: a bad value falls back to bottom left");

    // 1.41.0: aim curve. 0 keeps the straight step; a higher value bends the
    // step while the error is large and keeps its length.
    const wraith::AimVec straight = wraith::aimCurveStep(100.f, 0.f, 0);
    check(approx(straight.dx, 100.f) && approx(straight.dy, 0.f),
        "aim curve: 0 keeps the straight step");
    const wraith::AimVec bent = wraith::aimCurveStep(200.f, 0.f, 100);
    check(approx(bent.dx, 200.f * std::cos(0.45f)) && approx(bent.dy, 200.f * std::sin(0.45f)),
        "aim curve: 100 bends a 200 px step by 0.45 rad");
    check(approx(std::sqrt(bent.dx * bent.dx + bent.dy * bent.dy), 200.f),
        "aim curve: the step length stays the same");
    const wraith::AimVec nearBent = wraith::aimCurveStep(100.f, 0.f, 100);
    check(approx(nearBent.dy, 100.f * std::sin(0.225f)),
        "aim curve: a small error bends less");
    const wraith::AimVec tiny = wraith::aimCurveStep(0.5f, 0.f, 100);
    check(tiny.dy > 0.f && tiny.dy < 0.01f, "aim curve: a tiny error barely bends");
    const wraith::AimVec zero = wraith::aimCurveStep(0.f, 0.f, 100);
    check(zero.dx == 0.f && zero.dy == 0.f, "aim curve: a zero step stays zero");
    const wraith::AimVec badCurve = wraith::aimCurveStep(200.f, 0.f, 999);
    check(approx(badCurve.dx, bent.dx) && approx(badCurve.dy, bent.dy),
        "aim curve: a high value clamps to 100");
    const wraith::AimVec badStep = wraith::aimCurveStep(nan, 0.f, 50);
    check(std::isnan(badStep.dx), "aim curve: a bad step stays bad");

    // 1.41.0: aim activation. 0 uses the aim key (hold or toggle), 1 either
    // key, 2 always on.
    bool latch = false;
    check(!wraith::aimActive(0, false, false, false, latch, false),
        "aim mode: hold waits for the aim key");
    check(wraith::aimActive(0, false, true, false, latch, false),
        "aim mode: hold aims while the aim key is down");
    check(!wraith::aimActive(0, true, false, false, latch, false),
        "aim mode: toggle starts off");
    check(wraith::aimActive(0, true, true, false, latch, false) && latch,
        "aim mode: a toggle press turns the aim on");
    check(wraith::aimActive(0, true, false, false, latch, false),
        "aim mode: toggle stays on after the key goes up");
    check(!wraith::aimActive(0, true, true, false, latch, false) && !latch,
        "aim mode: a second press turns the aim off");
    latch = false;
    check(wraith::aimActive(1, false, false, true, latch, false),
        "aim mode: either uses the trigger key");
    check(wraith::aimActive(1, false, true, false, latch, false),
        "aim mode: either uses the aim key");
    check(!wraith::aimActive(1, false, false, false, latch, false),
        "aim mode: either waits for a key");
    check(wraith::aimActive(2, false, false, false, latch, false),
        "aim mode: always aims without a key");

    // 1.41.0: aim range. 0 uses the ESP max distance.
    check(approx(wraith::aimRange(0.f, 400.f), 400.f), "aim range: 0 uses max distance");
    check(approx(wraith::aimRange(120.f, 400.f), 120.f), "aim range: a value sets its own cap");
    check(approx(wraith::aimRange(-5.f, 400.f), 400.f), "aim range: a bad value uses max distance");

    // 1.41.0: enemy colour. 0 keeps the team rule, 5 cycles the hue.
    const esp::Rgb teamRed = esp::enemyColor(0, 1);
    check(teamRed.r == 255 && teamRed.g == 90 && teamRed.b == 90,
        "enemy color: team 1 is red");
    const esp::Rgb teamBlue = esp::enemyColor(0, 2);
    check(teamBlue.r == 90 && teamBlue.g == 170 && teamBlue.b == 255,
        "enemy color: team 2 is blue");
    const esp::Rgb teamOther = esp::enemyColor(0, 0);
    check(teamOther.r == 235 && teamOther.g == 235 && teamOther.b == 235,
        "enemy color: no team is white");
    const esp::Rgb green = esp::enemyColor(2, 1);
    check(green.r == 90 && green.g == 235 && green.b == 130,
        "enemy color: 2 is green for every team");
    const esp::Rgb white = esp::enemyColor(4, 2);
    check(white.r == 235 && white.g == 235 && white.b == 235,
        "enemy color: 4 is white for every team");
    const esp::Rgb rgbStart = esp::enemyColor(5, 1, 0.f);
    check(rgbStart.r == 255 && rgbStart.g == 0 && rgbStart.b == 0,
        "enemy color: rgb starts at red");
    const esp::Rgb rgbHalf = esp::enemyColor(5, 1, 3.f);
    check(rgbHalf.r == 0 && rgbHalf.g == 255 && rgbHalf.b == 255,
        "enemy color: rgb turns to cyan at 3 s");
    check(std::string(esp::enemyColorName(0)) == "team"
            && std::string(esp::enemyColorName(5)) == "rgb",
        "enemy color: the names match the cells");

    // 1.41.0: health colour shared by the overlay and the preview.
    const esp::Rgb full = esp::healthColor(100.f);
    check(full.r == 0 && full.g == 200 && full.b == 45, "health color: full health is green");
    const esp::Rgb zeroHp = esp::healthColor(0.f);
    check(zeroHp.r == 235 && zeroHp.g == 0 && zeroHp.b == 45, "health color: zero health is red");
    const esp::Rgb half = esp::healthColor(50.f);
    check(half.r == 117 && half.g == 100 && half.b == 45, "health color: half health is amber");

    // 1.41.0: distance text and health text move away from a bar on their side.
    check(approx(esp::distanceTextOffset(0, 3, true), 3.f),
        "distance offset: a left bar keeps the old text spot");
    check(approx(esp::distanceTextOffset(3, 3, true), 11.f),
        "distance offset: a bottom bar pushes the text down");
    check(approx(esp::distanceTextOffset(3, 3, false), 3.f),
        "distance offset: no bar keeps the old text spot");
    check(approx(esp::healthTextOffset(0, 3, true), -14.f),
        "health text offset: a left bar keeps the old number spot");
    check(approx(esp::healthTextOffset(2, 3, true), -22.f),
        "health text offset: a top bar pushes the number up");
    check(approx(esp::healthTextOffset(2, 3, false), -14.f),
        "health text offset: no bar keeps the old number spot");

    // 1.42.0: box size and offset. 100 keeps the old box; the box never gets
    // smaller than 12 px high or 6 px wide.
    check(approx(esp::boxHeight(100.f, 100), 100.f), "box height: 100 keeps the box");
    check(approx(esp::boxHeight(100.f, 150), 150.f), "box height: 150 grows the box");
    check(approx(esp::boxHeight(100.f, 50), 50.f), "box height: 50 shrinks the box");
    check(approx(esp::boxHeight(100.f, 999), 150.f), "box height: a high value clamps to 150");
    check(approx(esp::boxHeight(10.f, 50), 12.f), "box height: the box never drops under 12 px");
    check(approx(esp::boxWidth(100.f, 100), 100.f), "box width: 100 keeps the box");
    check(approx(esp::boxWidth(100.f, 150), 150.f), "box width: 150 grows the box");
    check(approx(esp::boxWidth(100.f, 1), 50.f), "box width: a low value clamps to 50");
    check(approx(esp::boxWidth(8.f, 50), 6.f), "box width: the box never drops under 6 px");
    check(approx(esp::boxTop(200.f, 0), 200.f), "box offset: 0 keeps the box");
    check(approx(esp::boxTop(200.f, 20), 220.f), "box offset: positive moves the box down");
    check(approx(esp::boxTop(200.f, -20), 180.f), "box offset: negative moves the box up");
    check(approx(esp::boxTop(200.f, 99), 240.f), "box offset: a high value clamps to 40");
    check(approx(esp::boxTop(200.f, -99), 160.f), "box offset: a low value clamps to -40");

    // 1.42.0: text size. 17 keeps the old text; a top bar and a bigger text
    // push the health number up.
    check(approx(esp::textSize(17), 17.f), "text size: 17 keeps the old text");
    check(approx(esp::textSize(1), 10.f), "text size: a low value clamps to 10");
    check(approx(esp::textSize(99), 24.f), "text size: a high value clamps to 24");
    check(approx(esp::healthTextOffset(0, 3, true, 17), -14.f),
        "health text offset: text size 17 keeps the old spot");
    check(approx(esp::healthTextOffset(0, 3, true, 24), -21.f),
        "health text offset: a bigger text moves the number up");
    check(approx(esp::healthTextOffset(2, 3, true, 24), -29.f),
        "health text offset: a top bar and a bigger text stack");

    // 1.42.0: FOV ring width and fill.
    check(approx(esp::fovLineWidth(1), 1.6f), "fov width: 1 keeps the old ring");
    check(approx(esp::fovLineWidth(4), 6.4f), "fov width: 4 draws a thick ring");
    check(approx(esp::fovLineWidth(0), 1.6f), "fov width: a low value clamps to 1");
    check(approx(esp::fovLineWidth(9), 6.4f), "fov width: a high value clamps to 4");
    check(esp::fovFillAlpha(false) == 0, "fov fill: off draws no fill");
    check(esp::fovFillAlpha(true) == 18, "fov fill: on draws a faint fill");

    // 1.42.0: target marker ring and ticks.
    check(approx(esp::markerRadius(), 12.f), "marker: the ring radius is 12 px");
    const esp::BoxLines ticks = esp::markerTicks(100.f, 200.f, 12.f);
    check(ticks.count == 4, "marker: four ticks sit around the ring");
    check(approx(ticks.segs[0].x1, 100.f) && approx(ticks.segs[0].y1, 186.f)
            && approx(ticks.segs[0].y2, 182.f),
        "marker: the top tick starts just above the ring");
    check(approx(ticks.segs[1].y1, 214.f) && approx(ticks.segs[1].y2, 218.f),
        "marker: the bottom tick sits below the ring");
    check(approx(ticks.segs[2].x1, 86.f) && approx(ticks.segs[2].x2, 82.f),
        "marker: the left tick sits left of the ring");
    check(approx(ticks.segs[3].x1, 114.f) && approx(ticks.segs[3].x2, 118.f),
        "marker: the right tick sits right of the ring");

    // 1.42.0: smoothing curve. 0 linear keeps the old rule; the other curves
    // move a different share of the error.
    check(approx(wraith::smoothFactor(0, 8.f), 0.125f), "smooth mode: linear is 1 / smooth");
    check(approx(wraith::smoothFactor(1, 8.f), 1.f - std::exp(-0.125f)),
        "smooth mode: exp moves 1 - exp(-1 / smooth)");
    check(approx(wraith::smoothFactor(2, 8.f), 0.04296875f),
        "smooth mode: smoothstep uses t * t * (3 - 2t)");
    check(approx(wraith::smoothFactor(3, 8.f), 0.234375f),
        "smooth mode: ease out moves 1 - (1 - t)^2");
    check(approx(wraith::smoothFactor(1, 1.f), 1.f - std::exp(-1.f)),
        "smooth mode: smooth 1 snaps with exp");
    check(approx(wraith::smoothFactor(2, 0.f), 1.f), "smooth mode: a low smooth counts as 1");
    check(approx(wraith::smoothFactor(3, nan), 1.f), "smooth mode: a bad smooth counts as 1");
    const wraith::AimStep expStep = wraith::aimStepPixels(80.f, -40.f, 8.f, 8.f, 0.f, 0.f, 1);
    check(approx(expStep.dx, 80.f * (1.f - std::exp(-0.125f)))
            && approx(expStep.dy, -40.f * (1.f - std::exp(-0.125f))),
        "smooth mode: aimStepPixels uses the exp curve");
    const wraith::AimStep linearStep = wraith::aimStepPixels(80.f, -40.f, 8.f, 8.f, 0.f, 0.f, 0);
    check(approx(linearStep.dx, 10.f) && approx(linearStep.dy, -5.f),
        "smooth mode: mode 0 keeps the old linear step");

    // 1.42.0: trigger activation. 0 hold (or toggle per triggerToggle),
    // 1 toggle, 2 always on.
    bool tLatch = false;
    check(!wraith::triggerActive(0, false, false, tLatch, false),
        "trigger mode: hold waits for the trigger key");
    check(wraith::triggerActive(0, false, true, tLatch, false),
        "trigger mode: hold fires while the trigger key is down");
    check(wraith::triggerActive(0, true, true, tLatch, false) && tLatch,
        "trigger mode: an old toggle file still toggles");
    check(wraith::triggerActive(0, true, false, tLatch, true),
        "trigger mode: the old toggle latch stays on");
    tLatch = false;
    check(wraith::triggerActive(1, false, true, tLatch, false) && tLatch,
        "trigger mode: toggle turns on with a press");
    check(wraith::triggerActive(1, false, false, tLatch, true),
        "trigger mode: toggle stays on after the key goes up");
    check(!wraith::triggerActive(1, false, true, tLatch, false) && !tLatch,
        "trigger mode: a second press turns toggle off");
    check(wraith::triggerActive(2, false, false, tLatch, false),
        "trigger mode: always fires without a key");

    // 1.42.0: trigger on box entry.
    check(wraith::triggerEntry(true, false, false), "trigger entry: off fires while inside");
    check(wraith::triggerEntry(false, true, false) == false, "trigger entry: off never fires outside");
    check(wraith::triggerEntry(true, false, true), "trigger entry: on fires on the entry tick");
    check(!wraith::triggerEntry(true, true, true), "trigger entry: on stays quiet while inside");
    check(!wraith::triggerEntry(false, false, true), "trigger entry: on stays quiet outside");

    // 1.36.0: aim offset and smooth variation.
    check(approx(wraith::aimOffsetError(10.f, 0), 10.f), "aim offset: 0 keeps the error");
    check(approx(wraith::aimOffsetError(10.f, 20), 30.f), "aim offset: positive aims lower");
    check(approx(wraith::aimOffsetError(10.f, -15), -5.f), "aim offset: negative aims higher");
    check(std::isnan(wraith::aimOffsetError(nan, 20)), "aim offset: a bad error stays bad");
    check(approx(wraith::aimSmoothWithVariation(8.f, 0, 0.5f), 8.f),
        "smooth variation: 0 keeps the base value");
    check(approx(wraith::aimSmoothWithVariation(8.f, 50, 1.f), 12.f),
        "smooth variation: a full roll up adds half");
    check(approx(wraith::aimSmoothWithVariation(8.f, 50, -1.f), 4.f),
        "smooth variation: a full roll down takes half");
    check(approx(wraith::aimSmoothWithVariation(1.f, 50, -1.f), 1.f),
        "smooth variation: the value never drops below 1");
    check(approx(wraith::aimSmoothWithVariation(8.f, 50, nan), 8.f),
        "smooth variation: a bad roll keeps the base value");
    check(approx(wraith::aimSmoothWithVariation(8.f, 99, 1.f), 12.f),
        "smooth variation: the percent clamps to 50");
    check(approx(wraith::aimSmoothWithVariation(0.2f, 0, 0.f), 1.f),
        "smooth variation: a low smooth value clamps to 1");

    // 1.35.0: snapline origin.
    const esp::Point bottom = esp::snaplineStart(0, 960.f, 540.f, 1080.f);
    const esp::Point center = esp::snaplineStart(1, 960.f, 540.f, 1080.f);
    const esp::Point top = esp::snaplineStart(2, 960.f, 540.f, 1080.f);
    check(approx(bottom.x, 960.f) && approx(bottom.y, 1080.f), "snapline: bottom is the old rule");
    check(approx(center.x, 960.f) && approx(center.y, 540.f),
        "snapline: center starts at the crosshair");
    check(approx(top.x, 960.f) && approx(top.y, 0.f), "snapline: top starts at the top edge");

    // 1.35.0: radar axes and facing.
    const wraith::RadarAxes rot = wraith::radarAxes(false, 90.f);
    check(approx(rot.forward.x, 1.f) && approx(rot.forward.z, 0.f)
            && approx(rot.right.x, 0.f) && approx(rot.right.z, -1.f),
        "radar: rotate mode turns with the yaw");
    const wraith::RadarAxes north = wraith::radarAxes(true, 90.f);
    check(approx(north.forward.x, 0.f) && approx(north.forward.z, 1.f)
            && approx(north.right.x, 1.f) && approx(north.right.z, 0.f),
        "radar: north up keeps the world axes fixed");
    float fx = 0.f, fy = 0.f;
    wraith::radarFacing(false, 90.f, fx, fy);
    check(approx(fx, 0.f) && approx(fy, -1.f), "radar: rotate mode faces up");
    wraith::radarFacing(true, 90.f, fx, fy);
    check(approx(fx, 1.f) && approx(fy, 0.f),
        "radar: north up turns the facing marker with the yaw");

    // 1.38.0: the fourteen tuning settings clamp, save and load.
    const nlohmann::json limits = { { "settings", {
        { "aim_point", 9 }, { "aim_sticky_ms", 5000 }, { "aim_delay_ms", -10 },
        { "snapline_origin", 7 }, { "health_text", true }, { "fov_only_aim", true },
        { "radar_north", true }, { "aim_offset_y", 99 }, { "aim_smooth_var", -5 },
        { "head_dot", true }, { "trigger_toggle", true }, { "trigger_jitter_ms", 900 },
        { "box_thickness", 9 }, { "radar_mates", true } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.aimPoint.load() == 4, "tuning settings: aim_point clamps to legs");
    check(app::gSet.aimStickyMs.load() == 1000, "tuning settings: aim_sticky_ms clamps to 1000");
    check(app::gSet.aimDelayMs.load() == 0, "tuning settings: aim_delay_ms clamps to 0");
    check(app::gSet.snaplineOrigin.load() == 2, "tuning settings: snapline_origin clamps to top");
    check(app::gSet.healthText.load() && app::gSet.fovOnlyAim.load() && app::gSet.radarNorth.load(),
        "tuning settings: the three switches load");
    check(app::gSet.aimOffsetY.load() == 40, "tuning settings: aim_offset_y clamps to 40");
    check(app::gSet.aimSmoothVar.load() == 0, "tuning settings: aim_smooth_var clamps to 0");
    check(app::gSet.headDot.load(), "tuning settings: head_dot loads");
    check(app::gSet.triggerToggle.load(), "tuning settings: trigger_toggle loads");
    check(app::gSet.triggerJitterMs.load() == 200, "tuning settings: trigger_jitter_ms clamps to 200");
    check(app::gSet.boxThickness.load() == 4, "tuning settings: box_thickness clamps to 4");
    check(app::gSet.radarMates.load(), "tuning settings: radar_mates loads");
    check(app::unknownSettingKeys(limits).empty(), "tuning settings: all fourteen keys are known");
    check(report.find("aim_sticky_ms") != std::string::npos
            && report.find("snapline_origin") != std::string::npos
            && report.find("aim_offset_y") != std::string::npos
            && report.find("aim_smooth_var") != std::string::npos
            && report.find("trigger_jitter_ms") != std::string::npos
            && report.find("box_thickness") != std::string::npos,
        "tuning settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-tuning-settings";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    app::gSet.aimPoint = 1;
    app::gSet.aimStickyMs = 250;
    app::gSet.aimDelayMs = 120;
    app::gSet.snaplineOrigin = 1;
    app::gSet.healthText = true;
    app::gSet.fovOnlyAim = true;
    app::gSet.radarNorth = true;
    app::gSet.aimOffsetY = -12;
    app::gSet.aimSmoothVar = 25;
    app::gSet.headDot = true;
    app::gSet.triggerToggle = true;
    app::gSet.triggerJitterMs = 80;
    app::gSet.boxThickness = 3;
    app::gSet.radarMates = true;
    const std::string file = (dir / "settings.json").string();
    check(app::saveSettings(file), "tuning settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("aim_point") && block["aim_point"] == 1
            && block.contains("aim_sticky_ms") && block["aim_sticky_ms"] == 250
            && block.contains("aim_delay_ms") && block["aim_delay_ms"] == 120
            && block.contains("snapline_origin") && block["snapline_origin"] == 1
            && block.contains("aim_offset_y") && block["aim_offset_y"] == -12
            && block.contains("aim_smooth_var") && block["aim_smooth_var"] == 25
            && block.contains("trigger_jitter_ms") && block["trigger_jitter_ms"] == 80
            && block.contains("box_thickness") && block["box_thickness"] == 3,
        "tuning settings: the saved file carries the eight numbers");
    check(block.is_object() && block.contains("health_text") && block["health_text"] == true
            && block.contains("fov_only_aim") && block["fov_only_aim"] == true
            && block.contains("radar_north") && block["radar_north"] == true
            && block.contains("head_dot") && block["head_dot"] == true
            && block.contains("trigger_toggle") && block["trigger_toggle"] == true
            && block.contains("radar_mates") && block["radar_mates"] == true,
        "tuning settings: the saved file carries the six switches");
    check(app::unknownSettingKeys(saved).empty(), "tuning settings: a fresh save has no unknown key");
    app::gSet.aimPoint = 0;
    app::gSet.aimStickyMs = 0;
    app::gSet.aimDelayMs = 0;
    app::gSet.snaplineOrigin = 0;
    app::gSet.healthText = false;
    app::gSet.fovOnlyAim = false;
    app::gSet.radarNorth = false;
    app::gSet.aimOffsetY = 0;
    app::gSet.aimSmoothVar = 0;
    app::gSet.headDot = false;
    app::gSet.triggerToggle = false;
    app::gSet.triggerJitterMs = 0;
    app::gSet.boxThickness = 2;
    app::gSet.radarMates = false;
    app::loadSettings(saved);
    check(app::gSet.aimPoint.load() == 1 && app::gSet.aimStickyMs.load() == 250
            && app::gSet.aimDelayMs.load() == 120 && app::gSet.snaplineOrigin.load() == 1
            && app::gSet.aimOffsetY.load() == -12 && app::gSet.aimSmoothVar.load() == 25
            && app::gSet.triggerJitterMs.load() == 80 && app::gSet.boxThickness.load() == 3,
        "tuning settings: the eight numbers load back");
    check(app::gSet.healthText.load() && app::gSet.fovOnlyAim.load() && app::gSet.radarNorth.load()
            && app::gSet.headDot.load() && app::gSet.triggerToggle.load()
            && app::gSet.radarMates.load(),
        "tuning settings: the six switches load back");
    app::gSet.aimPoint = 0;
    app::gSet.aimStickyMs = 0;
    app::gSet.aimDelayMs = 0;
    app::gSet.snaplineOrigin = 0;
    app::gSet.healthText = false;
    app::gSet.fovOnlyAim = false;
    app::gSet.radarNorth = false;
    app::gSet.aimOffsetY = 0;
    app::gSet.aimSmoothVar = 0;
    app::gSet.headDot = false;
    app::gSet.triggerToggle = false;
    app::gSet.triggerJitterMs = 0;
    app::gSet.boxThickness = 2;
    app::gSet.radarMates = false;

    // 1.38.0: reset settings restores every default and keeps the view mode.
    app::gSet.uiMode = 1;
    app::gSet.aimbot = true;
    app::gSet.aimFov = 300.f;
    app::gSet.boxThickness = 4;
    app::gSet.radarMates = true;
    app::gSet.triggerToggle = true;
    app::gSet.triggerJitterMs = 150;
    app::gSet.crosshairColor = 5;
    app::gSet.menuKey = 0x41;
    app::gSet.accent = 3;
    app::gSet.dark = false;
    app::resetSettings();
    check(!app::gSet.aimbot.load() && app::gSet.aimFov.load() == 140.f,
        "reset: the aim settings go back to their defaults");
    check(app::gSet.boxThickness.load() == 2 && !app::gSet.radarMates.load(),
        "reset: box thickness and radar mates go back to their defaults");
    check(!app::gSet.triggerToggle.load() && app::gSet.triggerJitterMs.load() == 0,
        "reset: the trigger settings go back to their defaults");
    check(app::gSet.crosshairColor.load() == 0 && app::gSet.menuKey.load() == app::key::insert,
        "reset: the crosshair and key defaults come back");
    check(app::gSet.dark.load() && app::gSet.accent.load() == 0,
        "reset: the theme goes back to dark carbon");
    check(app::gSet.uiMode.load() == 1, "reset: the simple / advanced view mode stays");
    app::gSet.uiMode = 0;

    // 1.39.0: the six new settings clamp, save, load and reset.
    const nlohmann::json newLimits = { { "settings", {
        { "aim_prediction", 999 }, { "health_side", 9 }, { "radar_square", true },
        { "health_thickness", 99 }, { "head_dot_size", -5 }, { "radar_dot_size", 99 } } } };
    std::string newReport;
    app::loadSettings(newLimits, &newReport);
    check(app::gSet.aimPrediction.load() == 200, "prediction settings: aim_prediction clamps to 200");
    check(app::gSet.healthSide.load() == 3, "prediction settings: health_side clamps to 3");
    check(app::gSet.radarSquare.load(), "prediction settings: radar_square loads");
    check(app::gSet.healthThickness.load() == 5, "prediction settings: health_thickness clamps to 5");
    check(app::gSet.headDotSize.load() == 2, "prediction settings: head_dot_size clamps to 2");
    check(app::gSet.radarDotSize.load() == 8, "prediction settings: radar_dot_size clamps to 8");
    check(app::unknownSettingKeys(newLimits).empty(),
        "prediction settings: all six keys are known");
    check(newReport.find("aim_prediction") != std::string::npos
            && newReport.find("health_side") != std::string::npos
            && newReport.find("health_thickness") != std::string::npos
            && newReport.find("head_dot_size") != std::string::npos
            && newReport.find("radar_dot_size") != std::string::npos,
        "prediction settings: the clamp report names the new keys");
    app::gSet.aimPrediction = 120;
    app::gSet.healthSide = 1;
    app::gSet.radarSquare = true;
    app::gSet.healthThickness = 4;
    app::gSet.headDotSize = 6;
    app::gSet.radarDotSize = 5;
    check(app::saveSettings(file), "prediction settings: the file saves");
    nlohmann::json savedNew;
    { std::ifstream in(file); in >> savedNew; }
    const nlohmann::json& newBlock = savedNew["settings"];
    check(newBlock.is_object() && newBlock.contains("aim_prediction") && newBlock["aim_prediction"] == 120
            && newBlock.contains("health_side") && newBlock["health_side"] == 1
            && newBlock.contains("radar_square") && newBlock["radar_square"] == true
            && newBlock.contains("health_thickness") && newBlock["health_thickness"] == 4
            && newBlock.contains("head_dot_size") && newBlock["head_dot_size"] == 6
            && newBlock.contains("radar_dot_size") && newBlock["radar_dot_size"] == 5,
        "prediction settings: the saved file carries the six keys");
    app::gSet.aimPrediction = 0;
    app::gSet.healthSide = 0;
    app::gSet.radarSquare = false;
    app::gSet.healthThickness = 3;
    app::gSet.headDotSize = 4;
    app::gSet.radarDotSize = 3;
    app::loadSettings(savedNew);
    check(app::gSet.aimPrediction.load() == 120 && app::gSet.healthSide.load() == 1
            && app::gSet.radarSquare.load() && app::gSet.healthThickness.load() == 4
            && app::gSet.headDotSize.load() == 6 && app::gSet.radarDotSize.load() == 5,
        "prediction settings: the six keys load back");
    app::gSet.uiMode = 1;
    app::resetSettings();
    check(app::gSet.aimPrediction.load() == 0 && app::gSet.healthSide.load() == 0
            && !app::gSet.radarSquare.load() && app::gSet.healthThickness.load() == 3
            && app::gSet.headDotSize.load() == 4 && app::gSet.radarDotSize.load() == 3,
        "reset: prediction, health side, radar square and the three sizes go back to defaults");
    app::gSet.uiMode = 0;
    fs::remove_all(dir, ec);
}

// 1.40.0: the nine new esp and radar settings clamp, save, load and reset.
void testEspSettings()
{
    namespace fs = std::filesystem;
    const nlohmann::json limits = { { "settings", {
        { "corner_size", 99 }, { "box_fill_alpha", 1 }, { "max_targets", 99 },
        { "hide_dead", true }, { "fade_distance", true }, { "distance_unit", 9 },
        { "snapline_width", 0 }, { "radar_corner", 9 }, { "radar_bg", false } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.cornerSize.load() == 60, "esp settings: corner_size clamps to 60");
    check(app::gSet.boxFillAlpha.load() == 5, "esp settings: box_fill_alpha clamps to 5");
    check(app::gSet.maxTargets.load() == 32, "esp settings: max_targets clamps to 32");
    check(app::gSet.hideDead.load() && app::gSet.fadeDistance.load(),
        "esp settings: hide_dead and fade_distance load");
    check(app::gSet.distanceUnit.load() == 1, "esp settings: distance_unit clamps to 1");
    check(app::gSet.snaplineWidth.load() == 1, "esp settings: snapline_width clamps to 1");
    check(app::gSet.radarCorner.load() == 3, "esp settings: radar_corner clamps to 3");
    check(!app::gSet.radarBg.load(), "esp settings: radar_bg loads");
    check(app::unknownSettingKeys(limits).empty(), "esp settings: all nine keys are known");
    check(report.find("corner_size") != std::string::npos
            && report.find("box_fill_alpha") != std::string::npos
            && report.find("max_targets") != std::string::npos
            && report.find("distance_unit") != std::string::npos
            && report.find("snapline_width") != std::string::npos
            && report.find("radar_corner") != std::string::npos,
        "esp settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-esp-settings";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.cornerSize = 45;
    app::gSet.boxFillAlpha = 30;
    app::gSet.maxTargets = 6;
    app::gSet.hideDead = true;
    app::gSet.fadeDistance = true;
    app::gSet.distanceUnit = 1;
    app::gSet.snaplineWidth = 3;
    app::gSet.radarCorner = 2;
    app::gSet.radarBg = false;
    check(app::saveSettings(file), "esp settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("corner_size") && block["corner_size"] == 45
            && block.contains("box_fill_alpha") && block["box_fill_alpha"] == 30
            && block.contains("max_targets") && block["max_targets"] == 6
            && block.contains("hide_dead") && block["hide_dead"] == true
            && block.contains("fade_distance") && block["fade_distance"] == true
            && block.contains("distance_unit") && block["distance_unit"] == 1
            && block.contains("snapline_width") && block["snapline_width"] == 3
            && block.contains("radar_corner") && block["radar_corner"] == 2
            && block.contains("radar_bg") && block["radar_bg"] == false,
        "esp settings: the saved file carries the nine keys");
    app::resetSettings();
    check(app::gSet.cornerSize.load() == 28 && app::gSet.boxFillAlpha.load() == 11
            && app::gSet.maxTargets.load() == 0 && !app::gSet.hideDead.load()
            && !app::gSet.fadeDistance.load() && app::gSet.distanceUnit.load() == 0
            && app::gSet.snaplineWidth.load() == 1 && app::gSet.radarCorner.load() == 0
            && app::gSet.radarBg.load(),
        "reset: the esp and radar settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.cornerSize.load() == 45 && app::gSet.boxFillAlpha.load() == 30
            && app::gSet.maxTargets.load() == 6 && app::gSet.hideDead.load()
            && app::gSet.fadeDistance.load() && app::gSet.distanceUnit.load() == 1
            && app::gSet.snaplineWidth.load() == 3 && app::gSet.radarCorner.load() == 2
            && !app::gSet.radarBg.load(),
        "esp settings: the nine keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

// 1.41.0: the four new aim and colour settings clamp, save, load and reset.
void testAimSettings()
{
    namespace fs = std::filesystem;
    const nlohmann::json limits = { { "settings", {
        { "aim_mode", 9 }, { "aim_curve", 999 }, { "aim_distance", 5000 },
        { "esp_color", 99 } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.aimMode.load() == 2, "aim settings: aim_mode clamps to 2");
    check(app::gSet.aimCurve.load() == 100, "aim settings: aim_curve clamps to 100");
    check(app::gSet.aimDistance.load() == 1000.f, "aim settings: aim_distance clamps to 1000");
    check(app::gSet.espColor.load() == 5, "aim settings: esp_color clamps to 5");
    check(app::unknownSettingKeys(limits).empty(), "aim settings: all four keys are known");
    check(report.find("aim_mode") != std::string::npos
            && report.find("aim_curve") != std::string::npos
            && report.find("aim_distance") != std::string::npos
            && report.find("esp_color") != std::string::npos,
        "aim settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-aim-settings";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.aimMode = 1;
    app::gSet.aimCurve = 40;
    app::gSet.aimDistance = 250.f;
    app::gSet.espColor = 3;
    check(app::saveSettings(file), "aim settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("aim_mode") && block["aim_mode"] == 1
            && block.contains("aim_curve") && block["aim_curve"] == 40
            && block.contains("aim_distance") && block["aim_distance"] == 250.0
            && block.contains("esp_color") && block["esp_color"] == 3,
        "aim settings: the saved file carries the four keys");
    app::resetSettings();
    check(app::gSet.aimMode.load() == 0 && app::gSet.aimCurve.load() == 0
            && app::gSet.aimDistance.load() == 0.f && app::gSet.espColor.load() == 0,
        "reset: the aim and colour settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimMode.load() == 1 && app::gSet.aimCurve.load() == 40
            && app::gSet.aimDistance.load() == 250.f && app::gSet.espColor.load() == 3,
        "aim settings: the four keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

// 1.42.0: the thirteen extras settings clamp, save, load and reset.
void testExtrasSettings()
{
    namespace fs = std::filesystem;
    const nlohmann::json limits = { { "settings", {
        { "aim_line", true }, { "aim_line_from", 9 }, { "aim_line_width", 99 },
        { "target_marker", true }, { "aim_smooth_mode", 9 }, { "trigger_mode", 9 },
        { "trigger_entry", true }, { "box_height", 999 }, { "box_width", 1 },
        { "box_offset_y", -999 }, { "text_size", 99 }, { "fov_thickness", 99 },
        { "fov_fill", true } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.aimLine.load() && app::gSet.targetMarker.load()
            && app::gSet.triggerEntry.load() && app::gSet.fovFill.load(),
        "extras settings: the four switches load");
    check(app::gSet.aimLineFrom.load() == 2, "extras settings: aim_line_from clamps to 2");
    check(app::gSet.aimLineWidth.load() == 4, "extras settings: aim_line_width clamps to 4");
    check(app::gSet.aimSmoothMode.load() == 3, "extras settings: aim_smooth_mode clamps to 3");
    check(app::gSet.triggerMode.load() == 2, "extras settings: trigger_mode clamps to 2");
    check(app::gSet.boxHeight.load() == 150, "extras settings: box_height clamps to 150");
    check(app::gSet.boxWidth.load() == 50, "extras settings: box_width clamps to 50");
    check(app::gSet.boxOffsetY.load() == -40, "extras settings: box_offset_y clamps to -40");
    check(app::gSet.textSize.load() == 24, "extras settings: text_size clamps to 24");
    check(app::gSet.fovThickness.load() == 4, "extras settings: fov_thickness clamps to 4");
    check(app::unknownSettingKeys(limits).empty(), "extras settings: all keys are known");
    check(report.find("aim_line_from") != std::string::npos
            && report.find("box_height") != std::string::npos
            && report.find("fov_thickness") != std::string::npos,
        "extras settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-extras-settings";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.aimLine = true;
    app::gSet.aimLineFrom = 2;
    app::gSet.aimLineWidth = 3;
    app::gSet.targetMarker = true;
    app::gSet.aimSmoothMode = 2;
    app::gSet.triggerMode = 1;
    app::gSet.triggerEntry = true;
    app::gSet.boxHeight = 120;
    app::gSet.boxWidth = 80;
    app::gSet.boxOffsetY = -12;
    app::gSet.textSize = 20;
    app::gSet.fovThickness = 2;
    app::gSet.fovFill = true;
    check(app::saveSettings(file), "extras settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("aim_line") && block["aim_line"] == true
            && block.contains("aim_line_from") && block["aim_line_from"] == 2
            && block.contains("aim_line_width") && block["aim_line_width"] == 3
            && block.contains("target_marker") && block["target_marker"] == true
            && block.contains("aim_smooth_mode") && block["aim_smooth_mode"] == 2
            && block.contains("trigger_mode") && block["trigger_mode"] == 1
            && block.contains("trigger_entry") && block["trigger_entry"] == true
            && block.contains("box_height") && block["box_height"] == 120
            && block.contains("box_width") && block["box_width"] == 80
            && block.contains("box_offset_y") && block["box_offset_y"] == -12
            && block.contains("text_size") && block["text_size"] == 20
            && block.contains("fov_thickness") && block["fov_thickness"] == 2
            && block.contains("fov_fill") && block["fov_fill"] == true,
        "extras settings: the saved file carries the thirteen keys");
    app::resetSettings();
    check(!app::gSet.aimLine.load() && app::gSet.aimLineFrom.load() == 1
            && app::gSet.aimLineWidth.load() == 1 && !app::gSet.targetMarker.load()
            && app::gSet.aimSmoothMode.load() == 0 && app::gSet.triggerMode.load() == 0
            && !app::gSet.triggerEntry.load() && app::gSet.boxHeight.load() == 100
            && app::gSet.boxWidth.load() == 100 && app::gSet.boxOffsetY.load() == 0
            && app::gSet.textSize.load() == 17 && app::gSet.fovThickness.load() == 1
            && !app::gSet.fovFill.load(),
        "reset: the extras settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimLine.load() && app::gSet.aimLineFrom.load() == 2
            && app::gSet.aimLineWidth.load() == 3 && app::gSet.targetMarker.load()
            && app::gSet.aimSmoothMode.load() == 2 && app::gSet.triggerMode.load() == 1
            && app::gSet.triggerEntry.load() && app::gSet.boxHeight.load() == 120
            && app::gSet.boxWidth.load() == 80 && app::gSet.boxOffsetY.load() == -12
            && app::gSet.textSize.load() == 20 && app::gSet.fovThickness.load() == 2
            && app::gSet.fovFill.load(),
        "extras settings: the thirteen keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

// 1.43.0: trigger react delay, trigger hold time, aim jitter, box rounding,
// text scale and health colour.
void testRound143Settings()
{
    namespace fs = std::filesystem;
    // Pure helpers.
    check(wraith::triggerReactReady(0.0, 0), "react: no delay fires at once");
    check(!wraith::triggerReactReady(99.0, 100),
        "react: a target inside for less than the delay waits");
    check(wraith::triggerReactReady(100.0, 100), "react: a target inside for the delay fires");
    check(!wraith::triggerReactReady(-1.0, 0), "react: a bad elapsed time never fires");
    check(wraith::triggerReactReady(1000.0, 9999), "react: the delay clamps to 500 ms");
    check(!wraith::triggerReactReady(400.0, 9999), "react: a delay above 500 waits 500 ms");
    check(wraith::triggerHoldMs(-5) == 0 && wraith::triggerHoldMs(0) == 0
            && wraith::triggerHoldMs(120) == 120 && wraith::triggerHoldMs(999) == 200,
        "hold: the hold time clamps to 0..200 ms");
    check(wraith::triggerReleaseDue(100.0, 100.0) && !wraith::triggerReleaseDue(99.9, 100.0),
        "hold: the button goes up when the hold time is over");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(!wraith::triggerReleaseDue(nan, 100.0), "hold: a NaN clock never releases");
    check(wraith::aimJitterPx(0, 0.5f) == 0.f && wraith::aimJitterPx(5, 1.f) == 5.f
            && wraith::aimJitterPx(5, -1.f) == -5.f && wraith::aimJitterPx(5, 2.f) == 5.f
            && wraith::aimJitterPx(99, 1.f) == 10.f && wraith::aimJitterPx(5, nan) == 0.f,
        "jitter: the offset clamps to 0..10 px and the roll to -1..1");
    check(esp::boxRadius(100.f, 40.f, 0) == 0.f && esp::boxRadius(100.f, 40.f, 6) == 6.f
            && esp::boxRadius(100.f, 40.f, 99) == 12.f && esp::boxRadius(10.f, 6.f, 12) == 3.f
            && esp::boxRadius(0.f, 40.f, 6) == 0.f,
        "rounding: the radius clamps to 0..12 px and half the shorter side");
    const esp::BoxLines square = esp::boxLines(0, 10.f, 20.f, 100.f, 40.f, 28, 0);
    check(square.count == 4, "rounding: a square box keeps four lines");
    const esp::BoxLines round = esp::boxLines(0, 10.f, 20.f, 100.f, 40.f, 28, 8);
    check(round.count == 16, "rounding: a rounded box draws four edges and four arcs");
    check(approx(round.segs[0].x1, 18.f) && approx(round.segs[0].y1, 20.f)
            && approx(round.segs[0].x2, 102.f) && approx(round.segs[0].y2, 20.f),
        "rounding: the top edge stops at the corner radius");
    check(approx(round.segs[15].x2, 18.f) && approx(round.segs[15].y2, 20.f),
        "rounding: the last arc closes the top left corner");
    bool inside = true;
    for (int i = 0; i < round.count; ++i) {
        const esp::Seg& s = round.segs[i];
        if (s.x1 < 9.9f || s.x1 > 110.1f || s.y1 < 19.9f || s.y1 > 60.1f
            || s.x2 < 9.9f || s.x2 > 110.1f || s.y2 < 19.9f || s.y2 > 60.1f)
            inside = false;
    }
    check(inside, "rounding: every rounded segment stays inside the box");
    const esp::BoxLines brackets = esp::boxLines(1, 10.f, 20.f, 100.f, 40.f, 28, 8);
    check(brackets.count == 8, "rounding: the corner brackets ignore the rounding");
    check(approx(esp::scaledTextSize(17.f, 100.f, 200.f, false), 17.f)
            && approx(esp::scaledTextSize(17.f, 100.f, 200.f, true), 13.6f)
            && approx(esp::scaledTextSize(17.f, 200.f, 200.f, true), 10.2f)
            && approx(esp::scaledTextSize(17.f, 300.f, 200.f, true), 10.2f)
            && approx(esp::scaledTextSize(17.f, 100.f, 0.f, true), 17.f)
            && approx(esp::scaledTextSize(17.f, nan, 200.f, true), 17.f),
        "text scale: the text shrinks to 60% at max distance");
    const esp::Rgb autoColor = esp::healthColor(50.f);
    const esp::Rgb sameAuto = esp::healthColor(50.f, 0);
    check(autoColor.r == sameAuto.r && autoColor.g == sameAuto.g && autoColor.b == sameAuto.b,
        "health colour: mode 0 keeps the auto rule");
    const esp::Rgb green = esp::healthColor(50.f, 1);
    const esp::Rgb red = esp::healthColor(50.f, 2);
    const esp::Rgb white = esp::healthColor(50.f, 3);
    check(green.r == 90 && green.g == 235 && green.b == 130 && red.r == 255 && red.g == 90
            && red.b == 90 && white.r == 235 && white.g == 235 && white.b == 235,
        "health colour: green, red and white are fixed");
    check(std::strcmp(esp::healthColorName(0), "auto") == 0
            && std::strcmp(esp::healthColorName(1), "green") == 0
            && std::strcmp(esp::healthColorName(2), "red") == 0
            && std::strcmp(esp::healthColorName(3), "white") == 0,
        "health colour: the names match the modes");

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", {
        { "trigger_react_ms", 9999 }, { "trigger_hold_ms", 9999 }, { "aim_jitter", 99 },
        { "box_rounding", 99 }, { "text_scale", true }, { "health_color", 99 } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.triggerReactMs.load() == 500,
        "round 1.43 settings: trigger_react_ms clamps to 500");
    check(app::gSet.triggerHoldMs.load() == 200,
        "round 1.43 settings: trigger_hold_ms clamps to 200");
    check(app::gSet.aimJitter.load() == 10, "round 1.43 settings: aim_jitter clamps to 10");
    check(app::gSet.boxRounding.load() == 12, "round 1.43 settings: box_rounding clamps to 12");
    check(app::gSet.textScale.load(), "round 1.43 settings: text_scale loads");
    check(app::gSet.healthColor.load() == 3, "round 1.43 settings: health_color clamps to 3");
    check(app::unknownSettingKeys(limits).empty(), "round 1.43 settings: all keys are known");
    check(report.find("trigger_react_ms") != std::string::npos
            && report.find("trigger_hold_ms") != std::string::npos
            && report.find("aim_jitter") != std::string::npos
            && report.find("box_rounding") != std::string::npos
            && report.find("health_color") != std::string::npos,
        "round 1.43 settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-143";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.triggerReactMs = 180;
    app::gSet.triggerHoldMs = 90;
    app::gSet.aimJitter = 4;
    app::gSet.boxRounding = 7;
    app::gSet.textScale = true;
    app::gSet.healthColor = 2;
    check(app::saveSettings(file), "round 1.43 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("trigger_react_ms") && block["trigger_react_ms"] == 180
            && block.contains("trigger_hold_ms") && block["trigger_hold_ms"] == 90
            && block.contains("aim_jitter") && block["aim_jitter"] == 4
            && block.contains("box_rounding") && block["box_rounding"] == 7
            && block.contains("text_scale") && block["text_scale"] == true
            && block.contains("health_color") && block["health_color"] == 2,
        "round 1.43 settings: the saved file carries the six keys");
    app::resetSettings();
    check(app::gSet.triggerReactMs.load() == 0 && app::gSet.triggerHoldMs.load() == 0
            && app::gSet.aimJitter.load() == 0 && app::gSet.boxRounding.load() == 0
            && !app::gSet.textScale.load() && app::gSet.healthColor.load() == 0,
        "reset: the round 1.43 settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.triggerReactMs.load() == 180 && app::gSet.triggerHoldMs.load() == 90
            && app::gSet.aimJitter.load() == 4 && app::gSet.boxRounding.load() == 7
            && app::gSet.textScale.load() && app::gSet.healthColor.load() == 2,
        "round 1.43 settings: the six keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

// 1.44.0: trigger shot cooldown and hit chance, aim overshoot and stickiness,
// box outline and text outline.
void testRound144Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Pure helpers.
    check(wraith::triggerCooldownReady(1000.0, 1000.0, 0),
        "cooldown: no cooldown fires at once");
    check(!wraith::triggerCooldownReady(1000.0, 1000.0, 250),
        "cooldown: a shot right after the last one waits");
    check(!wraith::triggerCooldownReady(1249.9, 1000.0, 250),
        "cooldown: a shot before the cooldown waits");
    check(wraith::triggerCooldownReady(1250.0, 1000.0, 250),
        "cooldown: a shot after the cooldown fires");
    check(wraith::triggerCooldownReady(5000.0, 1000.0, 9999),
        "cooldown: the cooldown clamps to 1000 ms");
    check(!wraith::triggerCooldownReady(1500.0, 1000.0, 9999),
        "cooldown: a cooldown above 1000 waits 1000 ms");
    check(!wraith::triggerCooldownReady(std::numeric_limits<double>::quiet_NaN(), 1000.0, 250),
        "cooldown: a NaN clock never fires");
    check(wraith::triggerChanceRoll(100, 0.99f) && wraith::triggerChanceRoll(100, 1.f),
        "chance: 100 always fires");
    check(!wraith::triggerChanceRoll(0, 0.f) && !wraith::triggerChanceRoll(0, 0.99f),
        "chance: 0 never fires");
    check(wraith::triggerChanceRoll(50, 0.49f) && !wraith::triggerChanceRoll(50, 0.5f)
            && !wraith::triggerChanceRoll(50, 0.51f),
        "chance: 50 fires below half and skips at or above half");
    check(wraith::triggerChanceRoll(50, nan) && wraith::triggerChanceRoll(50, -1.f)
            && !wraith::triggerChanceRoll(50, 2.f),
        "chance: a bad roll fires and the roll clamps to 0..1");
    check(wraith::aimOvershootFactor(0, 300.f, 0.05f) == 1.f,
        "overshoot: 0 keeps the step");
    check(approx(wraith::aimOvershootFactor(20, 300.f, 0.05f), 1.2f),
        "overshoot: a big snap can pass the target by the share");
    check(wraith::aimOvershootFactor(20, 300.f, 0.2f) == 1.f,
        "overshoot: a roll above the chance keeps the step");
    check(wraith::aimOvershootFactor(20, 100.f, 0.05f) == 1.f,
        "overshoot: a small error never overshoots");
    check(approx(wraith::aimOvershootFactor(20, 120.f, 0.05f), 1.2f),
        "overshoot: a 120 px error counts as a big snap");
    check(approx(wraith::aimOvershootFactor(99, 300.f, 0.05f), 1.3f),
        "overshoot: the share clamps to 30 %");
    check(wraith::aimOvershootFactor(20, 300.f, nan) == 1.f
            && wraith::aimOvershootFactor(20, 300.f, -0.1f) == 1.f
            && wraith::aimOvershootFactor(20, 300.f, 0.15f) == 1.f,
        "overshoot: a bad roll or the edge roll keeps the step");
    check(wraith::stickyFov(100.f, 100) == 100.f && wraith::stickyFov(100.f, 150) == 150.f
            && wraith::stickyFov(100.f, 0) == 0.f && wraith::stickyFov(100.f, 999) == 300.f
            && wraith::stickyFov(100.f, -5) == 0.f && wraith::stickyFov(0.f, 200) == 0.f
            && std::isnan(wraith::stickyFov(nan, 150)),
        "sticky fov: the share clamps to 0..300 % and 100 keeps the fov");
    const esp::TextOutline outline = esp::textOutlineDirs();
    check(outline.dx[0] == 0.f && outline.dy[0] == -1.f
            && outline.dx[1] == 0.f && outline.dy[1] == 1.f
            && outline.dx[2] == -1.f && outline.dy[2] == 0.f
            && outline.dx[3] == 1.f && outline.dy[3] == 0.f,
        "text outline: four dark copies sit up, down, left and right");

    // Sticky FOV: the locked target stays past the FOV edge when stick is on.
    {
        const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
        const std::vector<wraith::Player> players = {
            makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
            makePlayer(2, 2, 100.f, 10.f, { 12.f, 0.f, 10.f }),
            makePlayer(3, 2, 100.f, 10.f, { 6.f, 0.f, 10.f }),
        };
        wraith::StickyTarget sticky{};
        sticky.root = 2;
        sticky.sinceMs = 0.0;
        const wraith::AimPick held = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, sticky, 100.0, 500, 200);
        check(held.found && held.root == 2,
            "sticky fov: 200 % keeps the locked target past the fov edge");
        wraith::StickyTarget plain{};
        plain.root = 2;
        plain.sinceMs = 0.0;
        const wraith::AimPick dropped = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, plain, 100.0, 500, 100);
        check(dropped.found && dropped.root == 3,
            "sticky fov: 100 % drops the target at the fov edge");
        const std::vector<wraith::Player> farPlayers = {
            makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
            makePlayer(2, 2, 100.f, 10.f, { 12.f, 0.f, 10.f }),
            makePlayer(3, 2, 10.f, 10.f, { 20.f, 0.f, 10.f }),
        };
        wraith::StickyTarget keep{};
        keep.root = 2;
        keep.sinceMs = 0.0;
        const wraith::AimPick stayed = wraith::pickAimTargetSticky(farPlayers, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, keep, 100.0, 500, 200);
        check(stayed.found && stayed.root == 2,
            "sticky fov: the held target stays when no fresh target is inside the fov");
        wraith::StickyTarget gone{};
        gone.root = 2;
        gone.sinceMs = 0.0;
        const wraith::AimPick lost = wraith::pickAimTargetSticky(farPlayers, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, gone, 100.0, 500, 100);
        check(!lost.found && gone.root == 0,
            "sticky fov: 100 % clears the held target when it leaves the fov");
    }

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", {
        { "trigger_cooldown_ms", 9999 }, { "trigger_chance", 999 }, { "aim_overshoot", 99 },
        { "aim_stick_pct", 999 }, { "box_outline", false }, { "text_outline", true } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.triggerCooldownMs.load() == 1000,
        "round 1.44 settings: trigger_cooldown_ms clamps to 1000");
    check(app::gSet.triggerChance.load() == 100,
        "round 1.44 settings: trigger_chance clamps to 100");
    check(app::gSet.aimOvershoot.load() == 30,
        "round 1.44 settings: aim_overshoot clamps to 30");
    check(app::gSet.aimStickPct.load() == 300,
        "round 1.44 settings: aim_stick_pct clamps to 300");
    check(!app::gSet.boxOutline.load(), "round 1.44 settings: box_outline loads");
    check(app::gSet.textOutline.load(), "round 1.44 settings: text_outline loads");
    check(app::unknownSettingKeys(limits).empty(), "round 1.44 settings: all keys are known");
    check(report.find("trigger_cooldown_ms") != std::string::npos
            && report.find("trigger_chance") != std::string::npos
            && report.find("aim_overshoot") != std::string::npos
            && report.find("aim_stick_pct") != std::string::npos,
        "round 1.44 settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-144";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.triggerCooldownMs = 250;
    app::gSet.triggerChance = 60;
    app::gSet.aimOvershoot = 12;
    app::gSet.aimStickPct = 180;
    app::gSet.boxOutline = false;
    app::gSet.textOutline = true;
    check(app::saveSettings(file), "round 1.44 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("trigger_cooldown_ms")
            && block["trigger_cooldown_ms"] == 250
            && block.contains("trigger_chance") && block["trigger_chance"] == 60
            && block.contains("aim_overshoot") && block["aim_overshoot"] == 12
            && block.contains("aim_stick_pct") && block["aim_stick_pct"] == 180
            && block.contains("box_outline") && block["box_outline"] == false
            && block.contains("text_outline") && block["text_outline"] == true,
        "round 1.44 settings: the saved file carries the six keys");
    app::resetSettings();
    check(app::gSet.triggerCooldownMs.load() == 0 && app::gSet.triggerChance.load() == 100
            && app::gSet.aimOvershoot.load() == 0 && app::gSet.aimStickPct.load() == 100
            && app::gSet.boxOutline.load() && !app::gSet.textOutline.load(),
        "reset: the round 1.44 settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.triggerCooldownMs.load() == 250 && app::gSet.triggerChance.load() == 60
            && app::gSet.aimOvershoot.load() == 12 && app::gSet.aimStickPct.load() == 180
            && !app::gSet.boxOutline.load() && app::gSet.textOutline.load(),
        "round 1.44 settings: the six keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

// 1.45.0: aim axis, aim flick, trigger still, fov color, radar opacity and
// pinned rows on the search page.
void testRound145Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Pure helpers.
    const wraith::AimStep both = wraith::aimAxisStep(12.f, -8.f, 0);
    check(both.dx == 12.f && both.dy == -8.f, "aim axis: 0 moves both axes");
    const wraith::AimStep horizontal = wraith::aimAxisStep(12.f, -8.f, 1);
    check(horizontal.dx == 12.f && horizontal.dy == 0.f,
        "aim axis: horizontal drops the vertical move");
    const wraith::AimStep vertical = wraith::aimAxisStep(12.f, -8.f, 2);
    check(vertical.dx == 0.f && vertical.dy == -8.f,
        "aim axis: vertical drops the horizontal move");
    const wraith::AimStep other = wraith::aimAxisStep(12.f, -8.f, 9);
    check(other.dx == 12.f && other.dy == -8.f, "aim axis: an unknown value moves both axes");

    check(!wraith::aimFlickRoll(0, 0.f) && !wraith::aimFlickRoll(0, 0.5f),
        "flick: 0 never flicks");
    check(wraith::aimFlickRoll(100, 0.99f) && wraith::aimFlickRoll(100, 1.f),
        "flick: 100 always flicks");
    check(wraith::aimFlickRoll(50, 0.49f) && !wraith::aimFlickRoll(50, 0.5f)
            && !wraith::aimFlickRoll(50, 0.51f),
        "flick: 50 flicks below half and glides at or above half");
    check(!wraith::aimFlickRoll(50, nan) && wraith::aimFlickRoll(50, -1.f)
            && !wraith::aimFlickRoll(50, 2.f),
        "flick: a bad roll glides and the roll clamps to 0..1");

    const wraith::LeadVec stillPoint{ 1.f, 2.f, 3.f };
    check(wraith::localStill(stillPoint, stillPoint, 8.0),
        "still: the same point counts as still");
    check(wraith::localStill({ 0.f, 0.f, 0.f }, { 0.004f, 0.f, 0.f }, 8.0),
        "still: a slow walk under 0.8 m/s counts as still");
    check(!wraith::localStill({ 0.f, 0.f, 0.f }, { 0.02f, 0.f, 0.f }, 8.0),
        "still: a 2.5 m/s run counts as moving");
    check(wraith::localStill({ 0.f, 0.f, 0.f }, { 0.02f, 0.f, 0.f }, 0.0)
            && wraith::localStill({ 0.f, 0.f, 0.f }, { 0.02f, 0.f, 0.f }, 500.0)
            && wraith::localStill({ 0.f, 0.f, 0.f }, { 0.02f, 0.f, 0.f }, nan),
        "still: a bad time counts as still");
    check(wraith::localStill({ 0.f, 0.f, 0.f }, { 100.f, 0.f, 0.f }, 8.0),
        "still: a teleport counts as still");
    check(wraith::localStill({ 0.f, 0.f, 0.f }, { 0.02f, 0.f, 0.f }, 8.0, 0.f)
            == false,
        "still: a bad max speed falls back to 0.8 m/s");

    const esp::Rgb enemy{ 255, 90, 90 };
    const esp::Rgb gold = esp::fovColor(0, enemy);
    check(gold.r == 245 && gold.g == 185 && gold.b == 66, "fov color: 0 keeps gold");
    const esp::Rgb ringEnemy = esp::fovColor(1, enemy);
    check(ringEnemy.r == 255 && ringEnemy.g == 90 && ringEnemy.b == 90,
        "fov color: 1 takes the enemy colour");
    const esp::Rgb white = esp::fovColor(2, enemy);
    check(white.r == 235 && white.g == 235 && white.b == 235, "fov color: 2 is white");
    const esp::Rgb cyan = esp::fovColor(3, enemy);
    check(cyan.r == 90 && cyan.g == 215 && cyan.b == 235, "fov color: 3 is cyan");
    check(std::string(esp::fovColorName(0)) == "gold"
            && std::string(esp::fovColorName(1)) == "enemy"
            && std::string(esp::fovColorName(2)) == "white"
            && std::string(esp::fovColorName(3)) == "cyan",
        "fov color: every mode has a name");
    check(esp::radarBgAlpha(100) == 190 && esp::radarBgAlpha(20) == 38
            && esp::radarBgAlpha(5) == 38 && esp::radarBgAlpha(999) == 190
            && esp::radarBgAlpha(50) == 95,
        "radar opacity: 20..100 % scales the old 190 alpha and clamps");

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", {
        { "aim_axis", 99 }, { "aim_flick", 999 }, { "trigger_still", true },
        { "fov_color", 99 }, { "radar_opacity", 5 } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.aimAxis.load() == 2, "round 1.45 settings: aim_axis clamps to 2");
    check(app::gSet.aimFlick.load() == 100, "round 1.45 settings: aim_flick clamps to 100");
    check(app::gSet.triggerStill.load(), "round 1.45 settings: trigger_still loads");
    check(app::gSet.fovColor.load() == 3, "round 1.45 settings: fov_color clamps to 3");
    check(app::gSet.radarOpacity.load() == 20,
        "round 1.45 settings: radar_opacity clamps to 20");
    check(app::unknownSettingKeys(limits).empty(), "round 1.45 settings: all keys are known");
    check(report.find("aim_axis") != std::string::npos
            && report.find("aim_flick") != std::string::npos
            && report.find("fov_color") != std::string::npos
            && report.find("radar_opacity") != std::string::npos,
        "round 1.45 settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-145";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.aimAxis = 1;
    app::gSet.aimFlick = 35;
    app::gSet.triggerStill = true;
    app::gSet.fovColor = 2;
    app::gSet.radarOpacity = 60;
    check(app::saveSettings(file), "round 1.45 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("aim_axis") && block["aim_axis"] == 1
            && block.contains("aim_flick") && block["aim_flick"] == 35
            && block.contains("trigger_still") && block["trigger_still"] == true
            && block.contains("fov_color") && block["fov_color"] == 2
            && block.contains("radar_opacity") && block["radar_opacity"] == 60,
        "round 1.45 settings: the saved file carries the five keys");
    app::resetSettings();
    check(app::gSet.aimAxis.load() == 0 && app::gSet.aimFlick.load() == 0
            && !app::gSet.triggerStill.load() && app::gSet.fovColor.load() == 0
            && app::gSet.radarOpacity.load() == 100,
        "reset: the round 1.45 settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimAxis.load() == 1 && app::gSet.aimFlick.load() == 35
            && app::gSet.triggerStill.load() && app::gSet.fovColor.load() == 2
            && app::gSet.radarOpacity.load() == 60,
        "round 1.45 settings: the five keys load back");

    // Pinned rows: stored in settings.json under "favorites" and kept when
    // the settings save again.
    check(app::favoriteNames(file).empty(), "favorites: a fresh file has no pins");
    check(app::toggleFavorite(file, "aim jitter") == 1, "favorites: a row pins");
    check(app::favoriteNames(file).size() == 1 && app::favoriteNames(file)[0] == "aim jitter",
        "favorites: the pinned row is listed");
    check(app::toggleFavorite(file, "  Box Outline  ") == 1,
        "favorites: a second row pins and the name is cleaned");
    check(app::favoriteNames(file).size() == 2 && app::favoriteNames(file)[1] == "box outline",
        "favorites: the pins keep their order");
    check(app::toggleFavorite(file, "aim jitter") == 0, "favorites: a row unpins");
    check(app::favoriteNames(file).size() == 1 && app::favoriteNames(file)[0] == "box outline",
        "favorites: the unpinned row is gone");
    check(app::toggleFavorite(file, "   ") == -1, "favorites: an empty name fails");
    check(app::saveSettings(file), "favorites: the settings save again");
    check(app::favoriteNames(file).size() == 1 && app::favoriteNames(file)[0] == "box outline",
        "favorites: saving the settings keeps the pins");
    for (int i = 0; i < 23; ++i)
        app::toggleFavorite(file, "row " + std::to_string(i));
    check(app::favoriteNames(file).size() == 24, "favorites: the list stops at 24 rows");
    check(app::toggleFavorite(file, "one more row") == -1,
        "favorites: a full list refuses a new pin");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

// 1.46.0: aim bones, target switch pause, trigger grounded and fov opacity.
void testRound146Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Aim bones: the extra points follow the head-to-body line.
    const wraith::Vec3 head{ 0.f, 2.f, 0.f };
    const wraith::Vec3 body{ 0.f, 1.f, 0.f };
    check(approx(wraith::aimBonePoint(head, body, wraith::aimHead).y, 2.f),
        "aim bone: head keeps the head point");
    check(approx(wraith::aimBonePoint(head, body, wraith::aimBody).y, 1.f),
        "aim bone: chest keeps the old body point");
    check(approx(wraith::aimBonePoint(head, body, wraith::aimNeck).y, 1.65f),
        "aim bone: neck sits 35% from the head to the body");
    check(approx(wraith::aimBonePoint(head, body, wraith::aimWaist).y, 0.45f),
        "aim bone: waist sits 55% past the body");
    check(approx(wraith::aimBonePoint(head, body, wraith::aimLegs).y, -0.1f),
        "aim bone: legs sit 110% past the body");
    check(approx(wraith::aimBonePoint(head, body, 99).y, 2.f),
        "aim bone: an unknown point falls back to the head");

    // pickAimTarget uses the bone point.
    {
        const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
        const std::vector<wraith::Player> players = {
            makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
            makePlayer(2, 2, 100.f, 10.f, { 0.f, 0.f, 10.f }),
        };
        const wraith::AimPick neck = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimNeck);
        check(neck.found && neck.root == 2 && approx(neck.point.y, -0.35f),
            "aim bone: the pick uses the neck point");
        const wraith::AimPick waist = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimWaist);
        check(waist.found && approx(waist.point.y, -1.55f),
            "aim bone: the pick uses the waist point");
        const wraith::AimPick legs = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimLegs);
        check(legs.found && approx(legs.point.y, -2.1f),
            "aim bone: the pick uses the legs point");
        const wraith::AimPick chest = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimBody);
        check(chest.found && approx(chest.point.y, -1.f),
            "aim bone: the chest pick keeps the old body point");
    }

    // Target switch pause.
    check(wraith::aimSwitchReady(0.0, 0) && wraith::aimSwitchReady(0.0, -5),
        "switch pause: 0 moves at once");
    check(!wraith::aimSwitchReady(0.0, 200) && !wraith::aimSwitchReady(199.9, 200),
        "switch pause: the aim waits before the pause ends");
    check(wraith::aimSwitchReady(200.0, 200), "switch pause: the aim moves when the pause ends");
    check(wraith::aimSwitchReady(5000.0, 999) && !wraith::aimSwitchReady(299.0, 999),
        "switch pause: the pause clamps to 300 ms");
    check(!wraith::aimSwitchReady(std::numeric_limits<double>::quiet_NaN(), 200),
        "switch pause: a NaN clock never moves");

    // Trigger grounded.
    const wraith::LeadVec ground{ 0.f, 1.f, 0.f };
    check(wraith::localGrounded(ground, ground, 8.0),
        "grounded: the same point counts as grounded");
    check(wraith::localGrounded({ 0.f, 1.f, 0.f }, { 0.02f, 1.f, 0.f }, 8.0),
        "grounded: a flat run counts as grounded");
    check(!wraith::localGrounded({ 0.f, 1.f, 0.f }, { 0.f, 1.02f, 0.f }, 8.0),
        "grounded: a 2.5 m/s jump counts as in the air");
    check(wraith::localGrounded({ 0.f, 1.f, 0.f }, { 0.f, 1.01f, 0.f }, 8.0),
        "grounded: a 1.25 m/s step counts as grounded");
    check(wraith::localGrounded({ 0.f, 1.f, 0.f }, { 0.f, 1.02f, 0.f }, 0.0)
            && wraith::localGrounded({ 0.f, 1.f, 0.f }, { 0.f, 1.02f, 0.f }, 500.0)
            && wraith::localGrounded({ 0.f, 1.f, 0.f }, { 0.f, 1.02f, 0.f }, nan),
        "grounded: a bad time counts as grounded");
    check(wraith::localGrounded({ 0.f, 1.f, 0.f }, { 0.f, 100.f, 0.f }, 8.0),
        "grounded: a teleport counts as grounded");
    check(!wraith::localGrounded({ 0.f, 1.f, 0.f }, { 0.f, 1.02f, 0.f }, 8.0, 0.f),
        "grounded: a bad max speed falls back to 2 m/s");

    // FOV opacity.
    check(esp::fovAlpha(120, 100) == 120 && esp::fovAlpha(120, 50) == 60
            && esp::fovAlpha(190, 20) == 38 && esp::fovAlpha(120, 5) == 24
            && esp::fovAlpha(120, 999) == 120 && esp::fovAlpha(300, 100) == 255
            && esp::fovAlpha(-5, 100) == 0,
        "fov opacity: 20..100 % scales one alpha and clamps");

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", {
        { "aim_switch_ms", 9999 }, { "trigger_ground", true }, { "fov_opacity", 5 },
        { "aim_point", 3 } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.aimSwitchMs.load() == 300, "round 1.46 settings: aim_switch_ms clamps to 300");
    check(app::gSet.triggerGround.load(), "round 1.46 settings: trigger_ground loads");
    check(app::gSet.fovOpacity.load() == 20, "round 1.46 settings: fov_opacity clamps to 20");
    check(app::gSet.aimPoint.load() == 3, "round 1.46 settings: aim_point loads waist");
    check(app::unknownSettingKeys(limits).empty(), "round 1.46 settings: all keys are known");
    check(report.find("aim_switch_ms") != std::string::npos
            && report.find("fov_opacity") != std::string::npos,
        "round 1.46 settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-146";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.aimPoint = 2;
    app::gSet.aimSwitchMs = 150;
    app::gSet.triggerGround = true;
    app::gSet.fovOpacity = 60;
    check(app::saveSettings(file), "round 1.46 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("aim_point") && block["aim_point"] == 2
            && block.contains("aim_switch_ms") && block["aim_switch_ms"] == 150
            && block.contains("trigger_ground") && block["trigger_ground"] == true
            && block.contains("fov_opacity") && block["fov_opacity"] == 60,
        "round 1.46 settings: the saved file carries the four keys");
    app::resetSettings();
    check(app::gSet.aimPoint.load() == 0 && app::gSet.aimSwitchMs.load() == 0
            && !app::gSet.triggerGround.load() && app::gSet.fovOpacity.load() == 100,
        "reset: the round 1.46 settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimPoint.load() == 2 && app::gSet.aimSwitchMs.load() == 150
            && app::gSet.triggerGround.load() && app::gSet.fovOpacity.load() == 60,
        "round 1.46 settings: the four keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

// 1.39.0: named profiles stored in settings.json under "profiles".
void testProfiles()
{
    namespace fs = std::filesystem;
    check(app::cleanProfileName("  Main  ") == "Main",
        "profile name: spaces at the ends are trimmed");
    check(app::cleanProfileName("a b-c_1") == "a b-c_1",
        "profile name: letters, digits, space, dash and underscore stay");
    check(app::cleanProfileName("bad!@#name") == "badname",
        "profile name: other characters are dropped");
    check(app::cleanProfileName("12345678901234567890") == "1234567890123456",
        "profile name: the name stops at 16 characters");
    check(app::cleanProfileName("   ").empty(), "profile name: spaces alone give no name");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-profiles";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.aimFov = 222.f;
    app::gSet.boxThickness = 4;
    check(app::saveProfile(file, "Main"), "profiles: a profile saves");
    check(app::profileNames(file).size() == 1 && app::profileNames(file)[0] == "Main",
        "profiles: the saved name is listed");
    app::gSet.aimFov = 140.f;
    app::gSet.boxThickness = 2;
    check(app::loadProfile(file, "Main"), "profiles: a profile loads");
    check(app::gSet.aimFov.load() == 222.f && app::gSet.boxThickness.load() == 4,
        "profiles: the loaded profile restores the saved values");
    check(app::saveProfile(file, "second"), "profiles: a second profile saves");
    check(app::profileNames(file).size() == 2 && app::profileNames(file)[0] == "Main"
            && app::profileNames(file)[1] == "second",
        "profiles: the names are sorted");
    check(!app::loadProfile(file, "missing"), "profiles: a missing name does not load");
    check(!app::saveProfile(file, "  "), "profiles: an empty name does not save");
    check(app::deleteProfile(file, "second"), "profiles: a profile deletes");
    check(app::profileNames(file).size() == 1, "profiles: the deleted name is gone");
    check(!app::deleteProfile(file, "second"), "profiles: deleting a missing name fails");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound147Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Aim tremor: a slow hand wobble on both axes.
    check(wraith::aimTremorPx(0, 1000.0, 0.f) == 0.f, "tremor: 0 keeps the error");
    check(wraith::aimTremorPx(-3, 1000.0, 0.f) == 0.f, "tremor: a negative value gives no wobble");
    check(approx(wraith::aimTremorPx(3, 0.0, 0.f), 0.f), "tremor: the wobble starts at zero");
    check(approx(wraith::aimTremorPx(3, 261.799, 0.f), 3.f, 0.01f),
        "tremor: the wobble reaches the full size");
    check(approx(wraith::aimTremorPx(3, 0.0, 1.5707963f), 3.f, 0.01f),
        "tremor: the y phase starts at the full size");
    check(approx(wraith::aimTremorPx(99, 261.799, 0.f), 5.f, 0.01f),
        "tremor: the value clamps to 5 px");
    check(wraith::aimTremorPx(3, std::numeric_limits<double>::quiet_NaN(), 0.f) == 0.f,
        "tremor: a NaN clock gives no wobble");

    // Recoil pull: the mouse moves down while the left button is held.
    check(wraith::recoilStep(0, 0.5f, 8.f) == 0.f, "recoil: 0 keeps the mouse still");
    check(approx(wraith::recoilStep(100, 0.5f, 8.f), 2.f), "recoil: 100 % pulls 2 px per tick");
    check(approx(wraith::recoilStep(50, 0.5f, 8.f), 1.f), "recoil: 50 % pulls 1 px per tick");
    check(approx(wraith::recoilStep(100, 0.f, 8.f), 1.6f), "recoil: a low roll pulls 80 %");
    check(approx(wraith::recoilStep(100, 1.f, 8.f), 2.4f), "recoil: a high roll pulls 120 %");
    check(approx(wraith::recoilStep(100, 0.5f, 16.f), 4.f), "recoil: a longer tick pulls more");
    check(approx(wraith::recoilStep(100, 0.5f, 100.f), 10.f), "recoil: the tick clamps to 40 ms");
    check(approx(wraith::recoilStep(100, 0.5f, 0.f), 2.f), "recoil: a bad tick falls back to 8 ms");
    check(approx(wraith::recoilStep(999, 0.5f, 8.f), 2.f), "recoil: the pull clamps to 100 %");
    check(approx(wraith::recoilStep(50, nan, 8.f), 1.f), "recoil: a bad roll keeps the base step");

    // Lock strictness: another target must be closer by this share.
    check(wraith::clampLockPct(50) == 100 && wraith::clampLockPct(999) == 350
            && wraith::clampLockPct(200) == 200,
        "lock strictness: the value clamps to 100..350");
    wraith::AimPick held{};
    held.found = true;
    held.root = 2;
    held.screenDistance = 100.f;
    held.distance = 30.f;
    held.health = 80.f;
    wraith::AimPick fresh{};
    fresh.found = true;
    fresh.root = 3;
    fresh.screenDistance = 80.f;
    fresh.distance = 20.f;
    fresh.health = 40.f;
    check(!wraith::lockKeepsHeld(wraith::aimCrosshair, held, fresh, 100),
        "lock strictness: 100 keeps the old switch rule");
    check(wraith::lockKeepsHeld(wraith::aimCrosshair, held, fresh, 200),
        "lock strictness: 200 keeps the held target when the new one is not twice as close");
    wraith::AimPick close = fresh;
    close.screenDistance = 40.f;
    check(!wraith::lockKeepsHeld(wraith::aimCrosshair, held, close, 200),
        "lock strictness: a target twice as close takes the lock");
    check(wraith::lockKeepsHeld(wraith::aimNearest, held, fresh, 200),
        "lock strictness: nearest uses the world distance");
    wraith::AimPick nearFresh = fresh;
    nearFresh.distance = 10.f;
    check(!wraith::lockKeepsHeld(wraith::aimNearest, held, nearFresh, 200),
        "lock strictness: a much nearer target takes the lock");
    check(wraith::lockKeepsHeld(wraith::aimLowestHealth, held, fresh, 200),
        "lock strictness: health uses the health value");
    wraith::AimPick lowFresh = fresh;
    lowFresh.health = 30.f;
    check(!wraith::lockKeepsHeld(wraith::aimLowestHealth, held, lowFresh, 200),
        "lock strictness: a much lower health takes the lock");
    check(wraith::lockKeepsHeld(wraith::aimCrosshair, held, held, 200),
        "lock strictness: the same target keeps the lock");
    check(!wraith::lockKeepsHeld(wraith::aimCrosshair, held, fresh, 50),
        "lock strictness: a low value falls back to the old rule");

    // Closest bone: the pick uses the bone point nearest the crosshair.
    {
        const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
        const std::vector<wraith::Player> players = {
            makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
            makePlayer(2, 2, 100.f, 10.f, { 0.f, 2.f, 10.f }),
        };
        const wraith::AimPick head = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, 0, false);
        check(head.found && approx(head.point.y, 2.f), "closest bone: off keeps the aim point");
        const wraith::AimPick closest = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, 0, true);
        check(closest.found && approx(closest.point.y, -0.1f),
            "closest bone: on picks the legs when they are nearest the crosshair");
        check(closest.screenDistance < head.screenDistance,
            "closest bone: the pick is nearer the crosshair than the head");
    }

    // Sticky pick with lock strictness.
    {
        const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
        const std::vector<wraith::Player> players = {
            makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
            makePlayer(2, 2, 100.f, 30.f, { 0.5f, 0.f, 10.f }),
            makePlayer(3, 2, 100.f, 20.f, { 0.3f, 0.f, 10.f }),
        };
        wraith::StickyTarget sticky{};
        sticky.root = 2;
        sticky.sinceMs = 1000.0;
        const wraith::AimPick loose = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, sticky, 1000.0, 0, 100, 100);
        check(loose.found && loose.root == 3, "lock strictness: 100 switches to the closer target");
        sticky.root = 2;
        sticky.sinceMs = 1000.0;
        const wraith::AimPick strict = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, sticky, 1000.0, 0, 100, 200);
        check(strict.found && strict.root == 2, "lock strictness: 200 keeps the held target");
        sticky.root = 2;
        sticky.sinceMs = 1000.0;
        const wraith::AimPick mid = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
            wraith::aimCrosshair, wraith::aimHead, sticky, 1000.0, 0, 100, 150);
        check(mid.found && mid.root == 3, "lock strictness: 150 switches when the new one is much closer");
    }

    // Radar trail: dots fade out over the trail life.
    check(wraith::radarTrailLifeMs == 1200.0 && wraith::radarTrailStepMs == 90.0,
        "radar trail: the life and step stay fixed");
    check(wraith::radarTrailAlpha(0.0) == 160, "radar trail: a fresh dot is at full alpha");
    check(wraith::radarTrailAlpha(600.0) == 80, "radar trail: half the life is half the alpha");
    check(wraith::radarTrailAlpha(1200.0) == 0 && wraith::radarTrailAlpha(1500.0) == 0,
        "radar trail: a dot past the life is gone");
    check(wraith::radarTrailAlpha(-1.0) == 0
            && wraith::radarTrailAlpha(std::numeric_limits<double>::quiet_NaN()) == 0
            && wraith::radarTrailAlpha(300.0, 0.0) == 0,
        "radar trail: a bad age or life gives no dot");
    check(wraith::radarTrailAlpha(300.0, 600.0) == 80, "radar trail: a custom life scales the fade");

    // Low hp mark: the health bar turns red and blinks.
    check(!esp::lowHpActive(20.f, 0), "low hp: 0 turns the mark off");
    check(esp::lowHpActive(20.f, 25) && esp::lowHpActive(25.f, 25),
        "low hp: health at or below the mark is active");
    check(!esp::lowHpActive(26.f, 25), "low hp: health above the mark is normal");
    check(!esp::lowHpActive(-1.f, 25), "low hp: an unreadable health never marks");
    check(esp::lowHpActive(20.f, 200), "low hp: the mark clamps to 100 %");
    check(esp::lowHpAlpha(255, 20.f, 25, 0.f) == 198,
        "low hp: the blink starts at 78 % of the base alpha");
    check(esp::lowHpAlpha(255, 20.f, 25, 0.125f) == 255,
        "low hp: the blink reaches the base alpha");
    check(esp::lowHpAlpha(255, 80.f, 25, 0.125f) == 255,
        "low hp: a normal target keeps the base alpha");
    check(esp::lowHpAlpha(255, 20.f, 25, nan) == 255,
        "low hp: a bad clock keeps the base alpha");
    check(esp::lowHpAlpha(300, 20.f, 25, 0.125f) == 255,
        "low hp: the base alpha clamps to 255");

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", {
        { "aim_lock_pct", 9999 }, { "aim_tremor", 99 }, { "aim_closest", true },
        { "recoil_pull", 999 }, { "radar_trail", true }, { "low_hp", 999 } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.aimLockPct.load() == 350, "round 1.47 settings: aim_lock_pct clamps to 350");
    check(app::gSet.aimTremor.load() == 5, "round 1.47 settings: aim_tremor clamps to 5");
    check(app::gSet.aimClosest.load(), "round 1.47 settings: aim_closest loads");
    check(app::gSet.recoilPull.load() == 100, "round 1.47 settings: recoil_pull clamps to 100");
    check(app::gSet.radarTrail.load(), "round 1.47 settings: radar_trail loads");
    check(app::gSet.lowHp.load() == 100, "round 1.47 settings: low_hp clamps to 100");
    check(app::unknownSettingKeys(limits).empty(), "round 1.47 settings: all keys are known");
    check(report.find("aim_lock_pct") != std::string::npos
            && report.find("recoil_pull") != std::string::npos
            && report.find("low_hp") != std::string::npos,
        "round 1.47 settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-147";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.aimLockPct = 200;
    app::gSet.aimTremor = 3;
    app::gSet.aimClosest = true;
    app::gSet.recoilPull = 60;
    app::gSet.radarTrail = true;
    app::gSet.lowHp = 30;
    check(app::saveSettings(file), "round 1.47 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("aim_lock_pct") && block["aim_lock_pct"] == 200
            && block.contains("aim_tremor") && block["aim_tremor"] == 3
            && block.contains("aim_closest") && block["aim_closest"] == true
            && block.contains("recoil_pull") && block["recoil_pull"] == 60
            && block.contains("radar_trail") && block["radar_trail"] == true
            && block.contains("low_hp") && block["low_hp"] == 30,
        "round 1.47 settings: the saved file carries the six keys");
    app::resetSettings();
    check(app::gSet.aimLockPct.load() == 100 && app::gSet.aimTremor.load() == 0
            && !app::gSet.aimClosest.load() && app::gSet.recoilPull.load() == 0
            && !app::gSet.radarTrail.load() && app::gSet.lowHp.load() == 0,
        "reset: the round 1.47 settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimLockPct.load() == 200 && app::gSet.aimTremor.load() == 3
            && app::gSet.aimClosest.load() && app::gSet.recoilPull.load() == 60
            && app::gSet.radarTrail.load() && app::gSet.lowHp.load() == 30,
        "round 1.47 settings: the six keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound148Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Aim start delay variance: the base delay plus a random share.
    check(wraith::aimDelayWaitMs(0, 0, 0.5f) == 0, "delay var: 0 keeps the base delay");
    check(wraith::aimDelayWaitMs(100, 0, 0.5f) == 100, "delay var: 0 variance keeps the base delay");
    check(wraith::aimDelayWaitMs(100, 100, 0.f) == 100, "delay var: a low roll adds nothing");
    check(wraith::aimDelayWaitMs(100, 100, 1.f) == 200, "delay var: a high roll adds the full variance");
    check(wraith::aimDelayWaitMs(100, 100, 0.5f) == 150, "delay var: half the roll adds half the variance");
    check(wraith::aimDelayWaitMs(100, 100, nan) == 100, "delay var: a bad roll keeps the base delay");
    check(wraith::aimDelayWaitMs(-5, 50, 1.f) == 50, "delay var: a negative delay counts as 0");
    check(wraith::aimDelayWaitMs(900, 500, 1.f) == 700, "delay var: the delay and variance clamp");

    // Aim hold: the aim keeps moving for a moment after the key goes up.
    check(wraith::clampAimHold(-5) == 0 && wraith::clampAimHold(999) == 300
            && wraith::clampAimHold(120) == 120,
        "aim hold: the value clamps to 0..300");
    check(wraith::aimHoldReady(1000.0, 1100.0), "aim hold: the window is open before the release time");
    check(!wraith::aimHoldReady(1100.0, 1100.0), "aim hold: the window closes at the release time");
    check(!wraith::aimHoldReady(1200.0, 1100.0), "aim hold: the window stays closed after it");
    check(!wraith::aimHoldReady(std::numeric_limits<double>::quiet_NaN(), 1100.0)
            && !wraith::aimHoldReady(1000.0, std::numeric_limits<double>::quiet_NaN()),
        "aim hold: a bad clock stops at once");

    // Trigger hold variance: the base hold plus a random share.
    check(wraith::triggerHoldWithVar(0, 0, 0.5f) == 0, "hold var: 0 keeps the quick tap");
    check(wraith::triggerHoldWithVar(100, 0, 0.5f) == 100, "hold var: 0 variance keeps the base hold");
    check(wraith::triggerHoldWithVar(100, 50, 1.f) == 150, "hold var: a high roll adds the full variance");
    check(wraith::triggerHoldWithVar(100, 50, 0.5f) == 125, "hold var: half the roll adds half the variance");
    check(wraith::triggerHoldWithVar(100, 50, nan) == 100, "hold var: a bad roll keeps the base hold");
    check(wraith::triggerHoldWithVar(900, 500, 1.f) == 300, "hold var: the hold and variance clamp");

    // HUD helpers: scale, corner, near alert, speed and text lines.
    check(approx(wraith::hudScaleFactor(100), 1.f), "hud scale: 100 keeps the old size");
    check(approx(wraith::hudScaleFactor(50), 0.8f), "hud scale: the value clamps to 80 %");
    check(approx(wraith::hudScaleFactor(999), 1.4f), "hud scale: the value clamps to 140 %");
    {
        const wraith::HudPoint tl = wraith::hudOrigin(0, 1920.f, 1080.f, 300.f, 50.f);
        check(approx(tl.x, 20.f) && approx(tl.y, 16.f), "hud corner: 0 keeps the old top left spot");
        const wraith::HudPoint tr = wraith::hudOrigin(1, 1920.f, 1080.f, 300.f, 50.f);
        check(approx(tr.x, 1600.f) && approx(tr.y, 16.f), "hud corner: 1 sits at the top right");
        const wraith::HudPoint bl = wraith::hudOrigin(2, 1920.f, 1080.f, 300.f, 50.f);
        check(approx(bl.x, 20.f) && approx(bl.y, 1010.f), "hud corner: 2 sits at the bottom left");
        const wraith::HudPoint br = wraith::hudOrigin(3, 1920.f, 1080.f, 300.f, 50.f);
        check(approx(br.x, 1600.f) && approx(br.y, 1010.f), "hud corner: 3 sits at the bottom right");
        const wraith::HudPoint bad = wraith::hudOrigin(1, 0.f, 0.f, 300.f, 50.f);
        check(approx(bad.x, 20.f) && approx(bad.y, 16.f), "hud corner: a bad screen keeps the old spot");
        const wraith::HudPoint tiny = wraith::hudOrigin(3, 100.f, 40.f, 300.f, 50.f);
        check(tiny.x == 0.f && tiny.y == 0.f, "hud corner: a tiny screen never goes negative");
    }
    check(!wraith::nearAlertActive(false, 5.f, 20), "near alert: a missing target never fires");
    check(!wraith::nearAlertActive(true, 5.f, 0), "near alert: 0 turns the alert off");
    check(wraith::nearAlertActive(true, 20.f, 20), "near alert: a target at the range fires");
    check(!wraith::nearAlertActive(true, 21.f, 20), "near alert: a target past the range stays quiet");
    check(wraith::nearAlertActive(true, 50.f, 500), "near alert: the range clamps to 100 m");
    check(!wraith::nearAlertActive(true, -1.f, 20), "near alert: a bad distance never fires");
    check(approx(wraith::localSpeedMps(0.f, 0.f, 0.f, 0.4f, 0.f, 0.f, 100.0), 4.f),
        "hud speed: 0.4 m in 100 ms is 4 m/s");
    check(approx(wraith::localSpeedMps(0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 16.0), 0.f),
        "hud speed: a still player reads 0");
    check(approx(wraith::localSpeedMps(0.f, 0.f, 0.f, 100.f, 0.f, 0.f, 16.0), 0.f),
        "hud speed: a teleport gives no speed");
    check(approx(wraith::localSpeedMps(0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.0), 0.f),
        "hud speed: a bad time gives no speed");
    check(wraith::hudSpeedText(4.2f, true) == "speed 4.2 m/s", "hud speed: the line names the speed");
    check(wraith::hudSpeedText(0.f, false) == "speed ?", "hud speed: a missing body shows a question mark");
    check(wraith::hudNearText(6.4f) == "near 6 m", "hud near: the line names the distance");
    check(wraith::hudNearText(-1.f) == "near ?", "hud near: a bad distance shows a question mark");
    check(wraith::hudKeysText("MOUSE2", "MOUSE5") == "aim MOUSE2  trigger MOUSE5",
        "hud keys: the line names the aim and trigger keys");

    // Head ring: the ring sits outside the head dot and follows the size.
    check(approx(esp::headRingRadius(4), esp::headDotRadius(4) + 4.f),
        "head ring: the ring sits outside the head dot");
    check(esp::headRingRadius(8) > esp::headRingRadius(2), "head ring: a bigger head size grows the ring");

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", {
        { "aim_delay_var", 9999 }, { "aim_hold_ms", 9999 }, { "trigger_hold_var", 9999 },
        { "hud_corner", 99 }, { "hud_target", false }, { "hud_speed", true },
        { "hud_keys", true }, { "near_alert", 9999 }, { "hud_scale", 9999 },
        { "head_ring", true } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.aimDelayVar.load() == 200, "round 1.48 settings: aim_delay_var clamps to 200");
    check(app::gSet.aimHoldMs.load() == 300, "round 1.48 settings: aim_hold_ms clamps to 300");
    check(app::gSet.triggerHoldVar.load() == 100, "round 1.48 settings: trigger_hold_var clamps to 100");
    check(app::gSet.hudCorner.load() == 3, "round 1.48 settings: hud_corner clamps to 3");
    check(!app::gSet.hudTarget.load(), "round 1.48 settings: hud_target loads");
    check(app::gSet.hudSpeed.load(), "round 1.48 settings: hud_speed loads");
    check(app::gSet.hudKeys.load(), "round 1.48 settings: hud_keys loads");
    check(app::gSet.nearAlert.load() == 100, "round 1.48 settings: near_alert clamps to 100");
    check(app::gSet.hudScale.load() == 140, "round 1.48 settings: hud_scale clamps to 140");
    check(app::gSet.headRing.load(), "round 1.48 settings: head_ring loads");
    check(app::unknownSettingKeys(limits).empty(), "round 1.48 settings: all keys are known");
    check(report.find("aim_delay_var") != std::string::npos
            && report.find("hud_scale") != std::string::npos
            && report.find("near_alert") != std::string::npos,
        "round 1.48 settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-148";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.aimDelayVar = 120;
    app::gSet.aimHoldMs = 150;
    app::gSet.triggerHoldVar = 40;
    app::gSet.hudCorner = 2;
    app::gSet.hudTarget = false;
    app::gSet.hudSpeed = true;
    app::gSet.hudKeys = true;
    app::gSet.nearAlert = 30;
    app::gSet.hudScale = 120;
    app::gSet.headRing = true;
    check(app::saveSettings(file), "round 1.48 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("aim_delay_var") && block["aim_delay_var"] == 120
            && block.contains("aim_hold_ms") && block["aim_hold_ms"] == 150
            && block.contains("trigger_hold_var") && block["trigger_hold_var"] == 40
            && block.contains("hud_corner") && block["hud_corner"] == 2
            && block.contains("hud_target") && block["hud_target"] == false
            && block.contains("hud_speed") && block["hud_speed"] == true
            && block.contains("hud_keys") && block["hud_keys"] == true
            && block.contains("near_alert") && block["near_alert"] == 30
            && block.contains("hud_scale") && block["hud_scale"] == 120
            && block.contains("head_ring") && block["head_ring"] == true,
        "round 1.48 settings: the saved file carries the ten keys");
    app::resetSettings();
    check(app::gSet.aimDelayVar.load() == 0 && app::gSet.aimHoldMs.load() == 0
            && app::gSet.triggerHoldVar.load() == 0 && app::gSet.hudCorner.load() == 0
            && app::gSet.hudTarget.load() && !app::gSet.hudSpeed.load()
            && !app::gSet.hudKeys.load() && app::gSet.nearAlert.load() == 0
            && app::gSet.hudScale.load() == 100 && !app::gSet.headRing.load(),
        "reset: the round 1.48 settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimDelayVar.load() == 120 && app::gSet.aimHoldMs.load() == 150
            && app::gSet.triggerHoldVar.load() == 40 && app::gSet.hudCorner.load() == 2
            && !app::gSet.hudTarget.load() && app::gSet.hudSpeed.load()
            && app::gSet.hudKeys.load() && app::gSet.nearAlert.load() == 30
            && app::gSet.hudScale.load() == 120 && app::gSet.headRing.load(),
        "round 1.48 settings: the ten keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound149Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Trigger block key: a held block key holds the trigger fire.
    check(!wraith::triggerBlocked(0, true), "block key: 0 never blocks");
    check(!wraith::triggerBlocked(5, false), "block key: a free key never blocks");
    check(wraith::triggerBlocked(5, true), "block key: a held key blocks the trigger");

    // Trigger burst: 1..5 shots, a pause of 0..1000 ms after a full burst.
    check(wraith::clampBurst(0) == 1 && wraith::clampBurst(9) == 5 && wraith::clampBurst(3) == 3,
        "burst: the count clamps to 1..5");
    check(!wraith::triggerBurstDone(2, 3), "burst: two of three shots is not done");
    check(wraith::triggerBurstDone(3, 3), "burst: three of three shots is done");
    check(wraith::triggerBurstDone(4, 3), "burst: past the count is done");
    check(wraith::clampBurstPause(-5) == 0 && wraith::clampBurstPause(5000) == 1000
            && wraith::clampBurstPause(250) == 250,
        "burst: the pause clamps to 0..1000 ms");
    check(wraith::triggerBurstReady(1000.0, 900.0), "burst: the pause ends at the time");
    check(!wraith::triggerBurstReady(800.0, 900.0), "burst: the pause holds before the time");
    check(wraith::triggerBurstReady(std::numeric_limits<double>::quiet_NaN(), 900.0),
        "burst: a bad clock never blocks the trigger");

    // Trigger magnet: a small pull toward the target, capped at 10 px.
    check(wraith::clampMagnet(-5) == 0 && wraith::clampMagnet(500) == 100
            && wraith::clampMagnet(50) == 50,
        "magnet: the pull clamps to 0..100 %");
    check(wraith::magnetStep(100.f, 0.f, 0).dx == 0.f, "magnet: 0 keeps the mouse still");
    check(approx(wraith::magnetStep(50.f, 0.f, 50).dx, 5.f),
        "magnet: half pull moves a tenth of the error");
    check(approx(wraith::magnetStep(100.f, 0.f, 100).dx, 10.f), "magnet: the step caps at 10 px");
    check(approx(wraith::magnetStep(0.f, 50.f, 50).dy, 5.f), "magnet: the vertical error pulls too");
    check(wraith::magnetStep(nan, 0.f, 50).dx == 0.f, "magnet: a bad error stays still");

    // Random bone: a roll from 0 to 1 picks one of the five aim points.
    check(wraith::randomBone(0.f) == 0, "random bone: a low roll picks the head");
    check(wraith::randomBone(0.5f) == 2, "random bone: the middle roll picks the neck");
    check(wraith::randomBone(0.99f) == 4, "random bone: a high roll picks the legs");
    check(wraith::randomBone(1.f) == 4, "random bone: a full roll stays in range");
    check(wraith::randomBone(-1.f) == 0 && wraith::randomBone(nan) == 0,
        "random bone: a bad roll picks the head");

    // Horizontal aim offset: positive aims right, negative aims left.
    check(approx(wraith::aimOffsetError(10.f, 5), 15.f), "aim offset x: positive aims right");
    check(approx(wraith::aimOffsetError(10.f, -5), 5.f), "aim offset x: negative aims left");

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", {
        { "block_key", 9999 }, { "trigger_burst", 99 }, { "trigger_burst_pause", 9999 },
        { "trigger_magnet", 9999 }, { "trigger_circle", true }, { "aim_offset_x", 9999 },
        { "prediction_dot", true }, { "aim_random_bone", true }, { "team_esp", true } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.blockKey.load() == 255, "round 1.49 settings: block_key clamps to 255");
    check(app::gSet.triggerBurst.load() == 5, "round 1.49 settings: trigger_burst clamps to 5");
    check(app::gSet.triggerBurstPause.load() == 1000,
        "round 1.49 settings: trigger_burst_pause clamps to 1000");
    check(app::gSet.triggerMagnet.load() == 100, "round 1.49 settings: trigger_magnet clamps to 100");
    check(app::gSet.triggerCircle.load(), "round 1.49 settings: trigger_circle loads");
    check(app::gSet.aimOffsetX.load() == 40, "round 1.49 settings: aim_offset_x clamps to 40");
    check(app::gSet.predictionDot.load(), "round 1.49 settings: prediction_dot loads");
    check(app::gSet.aimRandomBone.load(), "round 1.49 settings: aim_random_bone loads");
    check(app::gSet.teamEsp.load(), "round 1.49 settings: team_esp loads");
    check(app::unknownSettingKeys(limits).empty(), "round 1.49 settings: all keys are known");
    check(report.find("block_key") != std::string::npos
            && report.find("trigger_burst") != std::string::npos
            && report.find("aim_offset_x") != std::string::npos,
        "round 1.49 settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-149";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.blockKey = 35;
    app::gSet.triggerBurst = 3;
    app::gSet.triggerBurstPause = 250;
    app::gSet.triggerMagnet = 40;
    app::gSet.triggerCircle = true;
    app::gSet.aimOffsetX = -12;
    app::gSet.predictionDot = true;
    app::gSet.aimRandomBone = true;
    app::gSet.teamEsp = true;
    check(app::saveSettings(file), "round 1.49 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("block_key") && block["block_key"] == 35
            && block.contains("trigger_burst") && block["trigger_burst"] == 3
            && block.contains("trigger_burst_pause") && block["trigger_burst_pause"] == 250
            && block.contains("trigger_magnet") && block["trigger_magnet"] == 40
            && block.contains("trigger_circle") && block["trigger_circle"] == true
            && block.contains("aim_offset_x") && block["aim_offset_x"] == -12
            && block.contains("prediction_dot") && block["prediction_dot"] == true
            && block.contains("aim_random_bone") && block["aim_random_bone"] == true
            && block.contains("team_esp") && block["team_esp"] == true,
        "round 1.49 settings: the saved file carries the nine keys");
    app::resetSettings();
    check(app::gSet.blockKey.load() == 0 && app::gSet.triggerBurst.load() == 1
            && app::gSet.triggerBurstPause.load() == 0 && app::gSet.triggerMagnet.load() == 0
            && !app::gSet.triggerCircle.load() && app::gSet.aimOffsetX.load() == 0
            && !app::gSet.predictionDot.load() && !app::gSet.aimRandomBone.load()
            && !app::gSet.teamEsp.load(),
        "reset: the round 1.49 settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.blockKey.load() == 35 && app::gSet.triggerBurst.load() == 3
            && app::gSet.triggerBurstPause.load() == 250 && app::gSet.triggerMagnet.load() == 40
            && app::gSet.triggerCircle.load() && app::gSet.aimOffsetX.load() == -12
            && app::gSet.predictionDot.load() && app::gSet.aimRandomBone.load()
            && app::gSet.teamEsp.load(),
        "round 1.49 settings: the nine keys load back");

    // Default profile: the star marks one profile and the overlay loads it.
    app::resetSettings();
    app::gSet.aimFov = 321.f;
    check(app::saveProfile(file, "main"), "default profile: the profile saves");
    app::gSet.aimFov = 140.f;
    check(app::defaultProfileName(file).empty(), "default profile: a fresh file has no default");
    check(app::toggleDefaultProfile(file, "main") == 1, "default profile: the star sets the default");
    check(app::defaultProfileName(file) == "main", "default profile: the name is saved");
    app::resetSettings();
    check(app::gSet.aimFov.load() != 321.f, "default profile: reset clears the sliders");
    check(app::applyDefaultProfile(file), "default profile: the default loads at start");
    check(approx(app::gSet.aimFov.load(), 321.f),
        "default profile: the default restores the saved values");
    check(app::toggleDefaultProfile(file, "main") == 0,
        "default profile: a second star clears the default");
    check(app::defaultProfileName(file).empty(), "default profile: the cleared default is gone");
    check(app::toggleDefaultProfile(file, "main") == 1, "default profile: the star sets it again");
    check(app::deleteProfile(file, "main"), "default profile: the profile deletes");
    check(app::defaultProfileName(file).empty(),
        "default profile: deleting the profile clears the default");
    check(!app::applyDefaultProfile(file), "default profile: no default loads nothing");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound150Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Aim 360: a huge screen radius when on, the FOV radius when off.
    check(approx(wraith::aimFovFor(false, 120.f), 120.f), "aim 360: off keeps the fov radius");
    check(wraith::aimFovFor(true, 120.f) >= 1e5f, "aim 360: on opens the screen radius");
    check(wraith::aimFovFor(false, -5.f) == 0.f && wraith::aimFovFor(false, nan) == 0.f,
        "aim 360: a bad fov gives zero");
    const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
    const std::vector<wraith::Player> side = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(20, 2, 100.f, 12.f, { 30.f, 0.f, 10.f }),
    };
    const wraith::AimPick narrow = wraith::pickAimTarget(side, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair);
    check(!narrow.found, "aim 360: a target off the fov circle is skipped");
    const wraith::AimPick wide = wraith::pickAimTarget(side, cam, 1,
        wraith::aimFovFor(true, 600.f), 0.f, 1, wraith::aimCrosshair);
    check(wide.found && wide.root == 20, "aim 360: the wide radius picks the side target");

    // Feature key edge: only the tick the key goes down flips a switch.
    check(wraith::togglePressed(false, true), "feature key: a press is an edge");
    check(!wraith::togglePressed(true, true), "feature key: a held key is not an edge");
    check(!wraith::togglePressed(false, false), "feature key: a free key is not an edge");
    check(!wraith::togglePressed(true, false), "feature key: a release is not an edge");

    // Team colour: blue, green, cyan, yellow; a bad value keeps blue.
    const esp::Rgb blue = esp::teamColor(0);
    const esp::Rgb green = esp::teamColor(1);
    const esp::Rgb cyan = esp::teamColor(2);
    const esp::Rgb yellow = esp::teamColor(3);
    check(blue.r == 120 && blue.g == 170 && blue.b == 255, "team color: 0 is the old blue");
    check(green.g > green.r && green.g > green.b, "team color: 1 is green");
    check(cyan.b > cyan.r && cyan.g > cyan.r, "team color: 2 is cyan");
    check(yellow.r > yellow.b && yellow.g > yellow.b, "team color: 3 is yellow");
    check(esp::teamColor(99).b == 255 && esp::teamColor(-1).b == 255,
        "team color: a bad value keeps blue");
    check(std::string(esp::teamColorName(0)) == "blue"
            && std::string(esp::teamColorName(1)) == "green"
            && std::string(esp::teamColorName(2)) == "cyan"
            && std::string(esp::teamColorName(3)) == "yellow"
            && std::string(esp::teamColorName(9)) == "blue",
        "team color: the names match the cells");

    // HUD enemies line.
    check(wraith::hudEnemiesText(4) == "enemies 4", "hud enemies: the line names the count");
    check(wraith::hudEnemiesText(0) == "enemies 0", "hud enemies: zero is a valid count");
    check(wraith::hudEnemiesText(-3) == "enemies 0", "hud enemies: a bad count shows zero");

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", {
        { "esp_key", 9999 }, { "aimbot_key", -5 }, { "triggerbot_key", 45 },
        { "radar_key", 119 }, { "crosshair_key", 35 }, { "aim_360", true },
        { "team_color", 99 }, { "hud_enemies", true } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.espKey.load() == 255, "round 1.50 settings: esp_key clamps to 255");
    check(app::gSet.aimbotKey.load() == 0, "round 1.50 settings: aimbot_key clamps to 0");
    check(app::gSet.triggerbotKey.load() == 45, "round 1.50 settings: triggerbot_key loads");
    check(app::gSet.radarKey.load() == 119, "round 1.50 settings: radar_key loads");
    check(app::gSet.crosshairKey.load() == 35, "round 1.50 settings: crosshair_key loads");
    check(app::gSet.aim360.load(), "round 1.50 settings: aim_360 loads");
    check(app::gSet.teamColor.load() == 3, "round 1.50 settings: team_color clamps to 3");
    check(app::gSet.hudEnemies.load(), "round 1.50 settings: hud_enemies loads");
    check(app::unknownSettingKeys(limits).empty(), "round 1.50 settings: all keys are known");
    check(report.find("esp_key") != std::string::npos
            && report.find("team_color") != std::string::npos,
        "round 1.50 settings: the clamp report names the new keys");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-150";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.espKey = 36;
    app::gSet.aimbotKey = 37;
    app::gSet.triggerbotKey = 38;
    app::gSet.radarKey = 39;
    app::gSet.crosshairKey = 40;
    app::gSet.aim360 = true;
    app::gSet.teamColor = 2;
    app::gSet.hudEnemies = true;
    check(app::saveSettings(file), "round 1.50 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("esp_key") && block["esp_key"] == 36
            && block.contains("aimbot_key") && block["aimbot_key"] == 37
            && block.contains("triggerbot_key") && block["triggerbot_key"] == 38
            && block.contains("radar_key") && block["radar_key"] == 39
            && block.contains("crosshair_key") && block["crosshair_key"] == 40
            && block.contains("aim_360") && block["aim_360"] == true
            && block.contains("team_color") && block["team_color"] == 2
            && block.contains("hud_enemies") && block["hud_enemies"] == true,
        "round 1.50 settings: the saved file carries the eight keys");
    app::resetSettings();
    check(app::gSet.espKey.load() == 0 && app::gSet.aimbotKey.load() == 0
            && app::gSet.triggerbotKey.load() == 0 && app::gSet.radarKey.load() == 0
            && app::gSet.crosshairKey.load() == 0 && !app::gSet.aim360.load()
            && app::gSet.teamColor.load() == 0 && !app::gSet.hudEnemies.load(),
        "reset: the round 1.50 settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.espKey.load() == 36 && app::gSet.aimbotKey.load() == 37
            && app::gSet.triggerbotKey.load() == 38 && app::gSet.radarKey.load() == 39
            && app::gSet.crosshairKey.load() == 40 && app::gSet.aim360.load()
            && app::gSet.teamColor.load() == 2 && app::gSet.hudEnemies.load(),
        "round 1.50 settings: the eight keys load back");
    fs::remove_all(dir, ec);
}

void testRound151Settings()
{
    namespace fs = std::filesystem;
    // Feature key mode: toggle flips on the press edge, hold follows the key.
    check(wraith::featureKeyNext(false, true, false, false),
        "feature key mode: toggle flips on a press");
    check(wraith::featureKeyNext(false, true, true, true),
        "feature key mode: toggle keeps the switch while held");
    check(wraith::featureKeyNext(false, false, true, true),
        "feature key mode: toggle keeps the switch on release");
    check(!wraith::featureKeyNext(false, true, false, true),
        "feature key mode: toggle flips back off");
    check(wraith::featureKeyNext(true, true, false, false),
        "feature key mode: hold turns on while down");
    check(wraith::featureKeyNext(true, true, true, true),
        "feature key mode: hold stays on while held");
    check(!wraith::featureKeyNext(true, false, true, true),
        "feature key mode: hold turns off on release");
    check(!wraith::featureKeyNext(true, false, false, false),
        "feature key mode: hold stays off while up");

    // Clipboard text export and import.
    app::resetSettings();
    app::gSet.aimFov = 222.f;
    app::gSet.teamColor = 2;
    app::gSet.featureKeysHold = true;
    std::string text;
    std::string status;
    check(app::exportSettingsText(text, status) && status == "copied config",
        "config text: export names the copy status");
    check(text.find("\"app\": \"combat-wraith\"") != std::string::npos
            && text.find("\"aim_fov\": 222") != std::string::npos
            && text.find("\"feature_keys_hold\": true") != std::string::npos,
        "config text: the text carries the app name and the settings");
    app::resetSettings();
    check(app::gSet.aimFov.load() == 140.f && !app::gSet.featureKeysHold.load(),
        "config text: reset clears the values before the paste");
    check(app::importSettingsText(text, status) && status == "pasted config",
        "config text: a pasted config loads");
    check(app::gSet.aimFov.load() == 222.f && app::gSet.teamColor.load() == 2
            && app::gSet.featureKeysHold.load(),
        "config text: the pasted config restores the values");
    check(!app::importSettingsText("", status) && status == "paste failed: clipboard is empty",
        "config text: an empty clipboard is named");
    check(!app::importSettingsText("not json", status) && status == "paste failed: not valid JSON",
        "config text: bad JSON is named");
    check(!app::importSettingsText("{}", status) && status == "paste failed: no settings block",
        "config text: a missing settings block is named");
    check(app::importSettingsText("{\"settings\":{\"aim_fov\":9999,\"bogus_key\":1}}", status)
            && status.find("pasted config") == 0 && status.find("1 clamped") != std::string::npos
            && status.find("1 skipped") != std::string::npos,
        "config text: a pasted config reports clamps and skips");
    check(app::gSet.aimFov.load() == 600.f, "config text: the pasted fov clamps to 600");

    // Settings: clamp, save, reset and load back.
    const nlohmann::json limits = { { "settings", { { "feature_keys_hold", true } } } };
    std::string report;
    app::loadSettings(limits, &report);
    check(app::gSet.featureKeysHold.load(), "round 1.51 settings: feature_keys_hold loads");
    check(app::unknownSettingKeys(limits).empty(), "round 1.51 settings: the key is known");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-151";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.featureKeysHold = true;
    check(app::saveSettings(file), "round 1.51 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.is_object() && block.contains("feature_keys_hold")
            && block["feature_keys_hold"] == true,
        "round 1.51 settings: the saved file carries feature_keys_hold");
    app::resetSettings();
    check(!app::gSet.featureKeysHold.load(), "reset: feature_keys_hold goes back to off");
    app::loadSettings(saved);
    check(app::gSet.featureKeysHold.load(), "round 1.51 settings: feature_keys_hold loads back");

    // Quick save: saving the same profile again overwrites it.
    app::resetSettings();
    app::gSet.aimFov = 111.f;
    check(app::saveProfile(file, "main"), "quick save: the default profile saves");
    app::gSet.aimFov = 333.f;
    check(app::saveProfile(file, "main"), "quick save: the default profile saves again");
    app::gSet.aimFov = 140.f;
    check(app::loadProfile(file, "main") && app::gSet.aimFov.load() == 333.f,
        "quick save: the second save overwrites the profile");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound152Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Watermark line: brand and version always, fps and time optional.
    check(wraith::watermarkText("1.52.0", true, 60.f, true, 14, 5)
            == "combat-wraith 1.52.0  60 fps  14:05",
        "watermark: the line carries the name, version, fps and time");
    check(wraith::watermarkText("1.52.0", false, 60.f, false, 14, 5)
            == "combat-wraith 1.52.0",
        "watermark: fps and time hide with their switches");
    check(wraith::watermarkText("1.52.0", true, 59.6f, false, 0, 0)
            == "combat-wraith 1.52.0  60 fps",
        "watermark: fps rounds to a whole number");
    check(wraith::watermarkText("1.52.0", false, 60.f, true, 9, 7)
            == "combat-wraith 1.52.0  09:07",
        "watermark: the time pads the hour and minute");
    check(wraith::watermarkText("1.52.0", true, -5.f, false, 0, 0)
            == "combat-wraith 1.52.0",
        "watermark: a bad fps value is skipped");
    check(wraith::watermarkText("1.52.0", true, nan, false, 0, 0)
            == "combat-wraith 1.52.0",
        "watermark: a NaN fps value is skipped");
    check(wraith::watermarkText(nullptr, false, 0.f, true, 99, 99)
            == "combat-wraith ?  23:59",
        "watermark: a missing version and bad time are clamped");
    {
        const wraith::HudPoint top = wraith::watermarkOrigin(0, 1920.f, 1080.f, 300.f, 26.f);
        check(approx(top.x, 810.f) && approx(top.y, 10.f),
            "watermark: the top spot centres the pill near the top");
        const wraith::HudPoint bottom = wraith::watermarkOrigin(1, 1920.f, 1080.f, 300.f, 26.f);
        check(approx(bottom.x, 810.f) && approx(bottom.y, 1044.f),
            "watermark: the bottom spot centres the pill near the bottom");
        const wraith::HudPoint bad = wraith::watermarkOrigin(1, 0.f, 0.f, 300.f, 26.f);
        check(approx(bad.x, 10.f) && approx(bad.y, 10.f),
            "watermark: a bad screen keeps the margin");
        const wraith::HudPoint tiny = wraith::watermarkOrigin(1, 100.f, 20.f, 300.f, 26.f);
        check(approx(tiny.x, 0.f) && approx(tiny.y, 0.f),
            "watermark: a screen smaller than the pill stays on screen");
    }
    // Overlay frame limit.
    check(wraith::overlayFrameMs(30) == 33, "overlay fps: 30 sleeps 33 ms");
    check(wraith::overlayFrameMs(60) == 16, "overlay fps: 60 sleeps 16 ms");
    check(wraith::overlayFrameMs(44) == 33, "overlay fps: a value under 45 picks the 30 fps pace");
    check(wraith::overlayFrameMs(45) == 16, "overlay fps: 45 and up pick the 60 fps pace");
    check(wraith::overlayFrameMs(999) == 16, "overlay fps: a huge value stays at the 60 fps pace");

    // Radar offset: the centre moves from its corner and stops at the edge.
    {
        const wraith::RadarCenter moved = wraith::radarCenter(0, 1920.f, 1080.f, 160.f,
            24.f, 100.f, -100.f);
        check(approx(moved.x, 204.f) && approx(moved.y, 876.f),
            "radar offset: the centre shifts from the corner");
        const wraith::RadarCenter same = wraith::radarCenter(1, 1920.f, 1080.f, 160.f,
            24.f, 0.f, 0.f);
        check(approx(same.x, 104.f) && approx(same.y, 104.f),
            "radar offset: 0 keeps the corner spot");
        const wraith::RadarCenter clampLeft = wraith::radarCenter(0, 1920.f, 1080.f, 160.f,
            24.f, -1000.f, 0.f);
        check(approx(clampLeft.x, 80.f) && approx(clampLeft.y, 976.f),
            "radar offset: x stops at the left edge");
        const wraith::RadarCenter clampTop = wraith::radarCenter(1, 1920.f, 1080.f, 160.f,
            24.f, 0.f, -1000.f);
        check(approx(clampTop.x, 104.f) && approx(clampTop.y, 80.f),
            "radar offset: y stops at the top edge");
        const wraith::RadarCenter clampFar = wraith::radarCenter(3, 1920.f, 1080.f, 160.f,
            24.f, 5000.f, 5000.f);
        check(approx(clampFar.x, 1840.f) && approx(clampFar.y, 1000.f),
            "radar offset: the radar stops at the far edge");
        const wraith::RadarCenter badOffset = wraith::radarCenter(0, 1920.f, 1080.f, 160.f,
            24.f, nan, nan);
        check(approx(badOffset.x, 104.f) && approx(badOffset.y, 976.f),
            "radar offset: a NaN offset keeps the corner spot");
    }

    // Arrow radius: the marker sits on a ring around the screen centre.
    {
        const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
        const wraith::EdgeMarker ring = wraith::edgeMarker(cam, { 50.f, 0.f, 0.f }, 28.f, 200.f);
        check(ring.visible && approx(ring.x, 1160.f, 0.5f) && approx(ring.y, 540.f, 0.5f),
            "arrow radius: the marker sits on the ring around the centre");
        check(approx(ring.dirX, 1.f, 0.001f) && approx(ring.dirY, 0.f, 0.001f),
            "arrow radius: the ring marker keeps its direction");
        const wraith::EdgeMarker ringBehind = wraith::edgeMarker(cam, { 0.f, 0.f, -50.f },
            28.f, 200.f);
        check(ringBehind.visible && approx(ringBehind.x, 960.f, 0.5f)
                && approx(ringBehind.y, 740.f, 0.5f),
            "arrow radius: an enemy behind sits below the centre on the ring");
        const wraith::EdgeMarker ringClamp = wraith::edgeMarker(cam, { 50.f, 0.f, 0.f },
            28.f, 5000.f);
        check(ringClamp.visible && approx(ringClamp.x, 1920.f - 28.f, 0.5f)
                && approx(ringClamp.y, 540.f, 0.5f),
            "arrow radius: a huge ring stops at the inset edge");
        const wraith::EdgeMarker ringZero = wraith::edgeMarker(cam, { 50.f, 0.f, 0.f },
            28.f, 0.f);
        check(ringZero.visible && approx(ringZero.x, 1920.f - 28.f, 0.5f),
            "arrow radius: 0 keeps the screen edge");
        check(!wraith::edgeMarker(cam, { 0.f, 0.f, 10.f }, 28.f, 200.f).visible,
            "arrow radius: a point on screen still draws no arrow");
    }

    // Settings: clamp, save, load and reset for the ten new keys.
    const nlohmann::json low = { { "settings", {
        { "watermark", true }, { "watermark_fps", false }, { "watermark_clock", false },
        { "watermark_spot", 9 }, { "radar_offset_x", -9999 }, { "radar_offset_y", 9999 },
        { "radar_cross", true }, { "arrow_radius", 9999 }, { "menu_scale", 5 },
        { "overlay_fps", 999 } } } };
    std::string report;
    app::loadSettings(low, &report);
    check(app::gSet.watermark.load() && !app::gSet.watermarkFps.load()
            && !app::gSet.watermarkClock.load(),
        "round 1.52 settings: the watermark switches load");
    check(app::gSet.watermarkSpot.load() == 1, "round 1.52 settings: watermark_spot clamps to 1");
    check(app::gSet.radarOffsetX.load() == -400 && app::gSet.radarOffsetY.load() == 300,
        "round 1.52 settings: the radar offsets clamp to their range");
    check(app::gSet.radarCross.load(), "round 1.52 settings: radar_cross loads");
    check(app::gSet.arrowRadius.load() == 600, "round 1.52 settings: arrow_radius clamps to 600");
    check(app::gSet.menuScale.load() == 80, "round 1.52 settings: menu_scale clamps to 80");
    check(app::gSet.overlayFps.load() == 60, "round 1.52 settings: overlay_fps clamps to 60");
    check(app::unknownSettingKeys(low).empty(), "round 1.52 settings: the keys are known");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-152";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.watermark = true;
    app::gSet.watermarkFps = false;
    app::gSet.watermarkSpot = 1;
    app::gSet.radarOffsetX = 120;
    app::gSet.radarOffsetY = -80;
    app::gSet.radarCross = true;
    app::gSet.arrowRadius = 240;
    app::gSet.menuScale = 120;
    app::gSet.overlayFps = 30;
    check(app::saveSettings(file), "round 1.52 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("watermark") && block["watermark"] == true
            && block.contains("watermark_fps") && block["watermark_fps"] == false
            && block.contains("watermark_clock") && block["watermark_clock"] == true
            && block.contains("watermark_spot") && block["watermark_spot"] == 1
            && block.contains("radar_offset_x") && block["radar_offset_x"] == 120
            && block.contains("radar_offset_y") && block["radar_offset_y"] == -80
            && block.contains("radar_cross") && block["radar_cross"] == true
            && block.contains("arrow_radius") && block["arrow_radius"] == 240
            && block.contains("menu_scale") && block["menu_scale"] == 120
            && block.contains("overlay_fps") && block["overlay_fps"] == 30,
        "round 1.52 settings: the saved file carries the ten keys");
    app::resetSettings();
    check(!app::gSet.watermark.load() && app::gSet.watermarkFps.load()
            && app::gSet.watermarkClock.load() && app::gSet.watermarkSpot.load() == 0
            && app::gSet.radarOffsetX.load() == 0 && app::gSet.radarOffsetY.load() == 0
            && !app::gSet.radarCross.load() && app::gSet.arrowRadius.load() == 0
            && app::gSet.menuScale.load() == 100 && app::gSet.overlayFps.load() == 60,
        "reset: the layout settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.watermark.load() && app::gSet.radarOffsetX.load() == 120
            && app::gSet.menuScale.load() == 120 && app::gSet.overlayFps.load() == 30,
        "round 1.52 settings: the keys load back");

    // Reload reads settings.json again while the app runs.
    app::resetSettings();
    app::gSet.watermark = true;
    app::gSet.overlayFps = 30;
    check(app::saveSettings(file), "reload: the file saves the first state");
    app::gSet.watermark = false;
    app::gSet.overlayFps = 60;
    std::string status;
    check(app::reloadSettingsFromFile(file, status) && status == "config reloaded",
        "reload: the saved file loads back");
    check(app::gSet.watermark.load() && app::gSet.overlayFps.load() == 30,
        "reload: the values come back from the file");
    check(!app::reloadSettingsFromFile((dir / "missing.json").string(), status)
            && status == "reload failed: no settings file",
        "reload: a missing file is named");
    {
        std::ofstream out(dir / "bad.json");
        out << "not json";
    }
    check(!app::reloadSettingsFromFile((dir / "bad.json").string(), status)
            && status == "reload failed: not valid JSON",
        "reload: bad JSON is named");
    {
        nlohmann::json doc = saved;
        doc["settings"]["menu_scale"] = 5;
        std::ofstream out(dir / "clamp.json");
        out << doc.dump(2);
    }
    check(app::reloadSettingsFromFile((dir / "clamp.json").string(), status)
            && status.find("config reloaded") == 0
            && status.find("1 clamped") != std::string::npos,
        "reload: a clamped value is reported");
    check(app::gSet.menuScale.load() == 80, "reload: the clamped value lands at the low bound");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound153Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Health label styles: number, percent and both.
    check(esp::healthLabel(84.f, 0) == "84", "health label: style 0 keeps the number");
    check(esp::healthLabel(84.f, 1) == "84%", "health label: style 1 shows the percent");
    check(esp::healthLabel(84.f, 2) == "84 (84%)", "health label: style 2 shows both");
    check(esp::healthLabel(150.f, 1) == "100%", "health label: health above 100 clamps");
    check(esp::healthLabel(-5.f, 0) == "0", "health label: negative health clamps to 0");
    check(esp::healthLabel(nan, 2) == "0 (0%)", "health label: a NaN health reads 0");
    check(esp::healthLabel(84.f, 9) == "84", "health label: an unknown style keeps the number");

    // Distance text side: below the box (old), above the box, and stacked
    // above the health number when both share the top spot.
    check(approx(esp::distanceTextY(100.f, 200.f, 0, 0, 3, true, 17, true), 203.f),
        "distance y: bottom with a left bar keeps the old spot");
    check(approx(esp::distanceTextY(100.f, 200.f, 0, 3, 3, true, 17, false), 211.f),
        "distance y: bottom with a bottom bar moves below it");
    check(approx(esp::distanceTextY(100.f, 200.f, 1, 0, 3, true, 17, false), 86.f),
        "distance y: top with a left bar sits above the box");
    check(approx(esp::distanceTextY(100.f, 200.f, 1, 0, 3, true, 17, true), 67.f),
        "distance y: top with health text on stacks one line higher");
    check(approx(esp::distanceTextY(100.f, 200.f, 1, 2, 3, true, 17, false), 78.f),
        "distance y: top with a top bar moves above the bar");

    // Radar heading: the move delta maps to a unit arrow on the radar.
    {
        const wraith::Vec3 northRight{ 1.f, 0.f, 0.f };
        const wraith::Vec3 northFwd{ 0.f, 0.f, 1.f };
        const wraith::RadarArrow right = wraith::radarHeading(1.f, 0.f, 0.f, northRight, northFwd);
        check(right.ok && approx(right.x, 1.f) && approx(right.y, 0.f),
            "radar heading: a move right points right");
        const wraith::RadarArrow up = wraith::radarHeading(0.f, 0.f, 1.f, northRight, northFwd);
        check(up.ok && approx(up.x, 0.f) && approx(up.y, -1.f),
            "radar heading: a move forward points up");
        const wraith::RadarArrow diag = wraith::radarHeading(1.f, 0.f, -1.f, northRight, northFwd);
        check(diag.ok && approx(diag.x, 0.7071f, 0.001f) && approx(diag.y, 0.7071f, 0.001f),
            "radar heading: a diagonal move is a unit arrow");
        check(!wraith::radarHeading(0.01f, 0.f, 0.f, northRight, northFwd).ok,
            "radar heading: a tiny move keeps the last arrow");
        check(!wraith::radarHeading(0.f, 1.f, 0.f, northRight, northFwd).ok,
            "radar heading: a vertical move alone gives no arrow");
        check(!wraith::radarHeading(nan, 0.f, 0.f, northRight, northFwd).ok,
            "radar heading: a NaN delta gives no arrow");
        const wraith::RadarAxes rotated = wraith::radarAxes(false, 90.f);
        const wraith::RadarArrow fwd = wraith::radarHeading(1.f, 0.f, 0.f, rotated.right,
            rotated.forward);
        check(fwd.ok && approx(fwd.x, 0.f) && approx(fwd.y, -1.f),
            "radar heading: in rotate mode a forward move points up");
    }

    // Key list lines: bound keys only, in table order.
    {
        const keys::KeyEntry entries[] = {
            { "menu", 0x2D }, { "aim", 0x02 }, { "unused", 0 }, { "profile", 0x77 },
        };
        const std::vector<std::string> lines = keys::listLines(entries, 4);
        check(lines.size() == 3, "key list: unbound keys are skipped");
        check(lines.size() == 3 && lines[0] == "menu  INSERT" && lines[1] == "aim  MOUSE2"
                && lines[2] == "profile  F8",
            "key list: each line names the action and its key");
        check(keys::listLines(entries, 0).empty(), "key list: count 0 gives no lines");
        check(keys::listLines(nullptr, 4).empty(), "key list: a null table gives no lines");
    }

    // Profile key: next profile in the sorted list, wrapping at the end.
    {
        const std::vector<std::string> names = { "legit", "main", "rage" };
        check(app::nextProfileName(names, "legit") == "main", "profiles: next after legit is main");
        check(app::nextProfileName(names, "main") == "rage", "profiles: next after main is rage");
        check(app::nextProfileName(names, "rage") == "legit", "profiles: next after the last wraps");
        check(app::nextProfileName(names, "custom") == "legit",
            "profiles: an unknown name starts at first");
        check(app::nextProfileName(names, "") == "legit", "profiles: an empty name starts at first");
        check(app::nextProfileName({}, "legit").empty(), "profiles: an empty list has no next");
    }

    // Settings: clamp, save, load and reset for the five new keys.
    const nlohmann::json low = { { "settings", {
        { "health_style", 9 }, { "distance_side", 9 }, { "radar_heading", true },
        { "key_list", true }, { "profile_key", 999 } } } };
    std::string report;
    app::loadSettings(low, &report);
    check(app::gSet.healthStyle.load() == 2, "round 1.53 settings: health_style clamps to 2");
    check(app::gSet.distanceSide.load() == 1, "round 1.53 settings: distance_side clamps to 1");
    check(app::gSet.radarHeading.load(), "round 1.53 settings: radar_heading loads");
    check(app::gSet.keyList.load(), "round 1.53 settings: key_list loads");
    check(app::gSet.profileKey.load() == 255, "round 1.53 settings: profile_key clamps to 255");
    check(app::unknownSettingKeys(low).empty(), "round 1.53 settings: the keys are known");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-153";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    app::gSet.healthStyle = 1;
    app::gSet.distanceSide = 1;
    app::gSet.radarHeading = true;
    app::gSet.keyList = true;
    app::gSet.profileKey = 0x78;
    check(app::saveSettings(file), "round 1.53 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("health_style") && block["health_style"] == 1
            && block.contains("distance_side") && block["distance_side"] == 1
            && block.contains("radar_heading") && block["radar_heading"] == true
            && block.contains("key_list") && block["key_list"] == true
            && block.contains("profile_key") && block["profile_key"] == 0x78,
        "round 1.53 settings: the saved file carries the five keys");
    app::resetSettings();
    check(app::gSet.healthStyle.load() == 0 && app::gSet.distanceSide.load() == 0
            && !app::gSet.radarHeading.load() && !app::gSet.keyList.load()
            && app::gSet.profileKey.load() == 0,
        "reset: the new look, key list and profile keys go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.healthStyle.load() == 1 && app::gSet.distanceSide.load() == 1
            && app::gSet.radarHeading.load() && app::gSet.keyList.load()
            && app::gSet.profileKey.load() == 0x78,
        "round 1.53 settings: the keys load back");

    // The profile key joins the shared key report.
    const std::string conflict = app::keyConflictReport(app::key::insert, app::key::mouseRight,
        app::key::mouse5, 0, 0, 0, 0, 0, 0, 0, 0, app::key::insert);
    check(conflict.find("menu_key and profile_key share 0x2D") != std::string::npos,
        "round 1.53: the profile key clash is named like the other keys");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound154Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Stream proof: the window affinity is 0x11 while hidden from capture
    // and none when capture tools may see the overlay again.
    check(wraith::displayAffinityValue(true) == 0x11ul,
        "stream proof: on hides the overlay from capture");
    check(wraith::displayAffinityValue(false) == 0ul,
        "stream proof: off lets capture tools see the overlay");

    // Menu key: toggle flips on a press edge, hold stays open only while the
    // key is down, and a closed menu stays closed while the key is held.
    check(!wraith::menuNext(false, false, false, false), "menu key: toggle stays closed");
    check(wraith::menuNext(false, true, false, false), "menu key: toggle opens on press");
    check(wraith::menuNext(false, true, true, true), "menu key: toggle keeps the menu open");
    check(wraith::menuNext(false, false, true, true), "menu key: toggle waits for the next press");
    check(!wraith::menuNext(false, true, false, true), "menu key: toggle closes on press");
    check(wraith::menuNext(true, true, false, false), "menu key: hold opens on press");
    check(wraith::menuNext(true, true, true, true), "menu key: hold keeps the menu while held");
    check(!wraith::menuNext(true, false, true, true), "menu key: hold closes on release");
    check(!wraith::menuNext(true, true, true, false),
        "menu key: hold stays closed after escape or panic");
    check(wraith::menuNext(true, true, false, false),
        "menu key: hold opens again on the next press");

    // Radar health ring fraction: clamped to 0..1, a bad value reads empty.
    check(approx(wraith::radarHealthFrac(100.f), 1.f), "radar health: full health fills the ring");
    check(approx(wraith::radarHealthFrac(50.f), 0.5f), "radar health: half health is half a ring");
    check(approx(wraith::radarHealthFrac(0.f), 0.f), "radar health: zero health is an empty ring");
    check(approx(wraith::radarHealthFrac(150.f), 1.f), "radar health: health above 100 fills it");
    check(approx(wraith::radarHealthFrac(-20.f), 0.f), "radar health: negative health is empty");
    check(approx(wraith::radarHealthFrac(nan), 0.f), "radar health: a NaN health is empty");

    // Hide crosshair while aiming: only hides when both the switch and the
    // aim key are on.
    check(!xhair::hiddenWhileAiming(false, true), "aim hide: off keeps the crosshair");
    check(!xhair::hiddenWhileAiming(true, false), "aim hide: a free aim key keeps it");
    check(xhair::hiddenWhileAiming(true, true), "aim hide: aiming hides the crosshair");

    // Key list: the active flags skip unbound keys and follow the lines.
    {
        const keys::KeyEntry entries[] = {
            { "esp", 0x70, true }, { "unused", 0, true }, { "radar", 0x71, false },
        };
        std::vector<bool> active;
        const std::vector<std::string> lines = keys::listLines(entries, 3, &active);
        check(lines.size() == 2 && active.size() == 2 && active[0] && !active[1],
            "key list: active rows follow the lines and skip unbound keys");
        const std::vector<std::string> plain = keys::listLines(entries, 3);
        check(plain.size() == 2 && plain[0] == "esp  F1" && plain[1] == "radar  F2",
            "key list: the active flags do not change the line text");
    }

    // Settings: load, save, reset and unknown keys for the four new entries.
    const nlohmann::json doc = { { "settings", {
        { "stream_proof", false }, { "menu_hold", true },
        { "crosshair_aim_hide", true }, { "radar_health", true } } } };
    std::string report;
    app::loadSettings(doc, &report);
    check(!app::gSet.streamProof.load(), "round 1.54 settings: stream_proof loads off");
    check(app::gSet.menuHold.load(), "round 1.54 settings: menu_hold loads");
    check(app::gSet.crosshairAimHide.load(), "round 1.54 settings: crosshair_aim_hide loads");
    check(app::gSet.radarHealth.load(), "round 1.54 settings: radar_health loads");
    check(app::unknownSettingKeys(doc).empty(), "round 1.54 settings: the keys are known");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-154";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(app::gSet.streamProof.load() && !app::gSet.menuHold.load()
            && !app::gSet.crosshairAimHide.load() && !app::gSet.radarHealth.load(),
        "round 1.54 settings: the defaults are stream proof on and the rest off");
    app::gSet.streamProof = false;
    app::gSet.menuHold = true;
    app::gSet.crosshairAimHide = true;
    app::gSet.radarHealth = true;
    check(app::saveSettings(file), "round 1.54 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("stream_proof") && block["stream_proof"] == false
            && block.contains("menu_hold") && block["menu_hold"] == true
            && block.contains("crosshair_aim_hide") && block["crosshair_aim_hide"] == true
            && block.contains("radar_health") && block["radar_health"] == true,
        "round 1.54 settings: the saved file carries the four keys");
    app::resetSettings();
    check(app::gSet.streamProof.load() && !app::gSet.menuHold.load()
            && !app::gSet.crosshairAimHide.load() && !app::gSet.radarHealth.load(),
        "reset: stream proof, menu hold, aim hide and radar health go to defaults");
    app::loadSettings(saved);
    check(!app::gSet.streamProof.load() && app::gSet.menuHold.load()
            && app::gSet.crosshairAimHide.load() && app::gSet.radarHealth.load(),
        "round 1.54 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound155Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    // Compass math: fold, turn, strip position, bearing and cardinals.
    check(approx(wraith::compassNormalize(0.f), 0.f), "compass: zero stays zero");
    check(approx(wraith::compassNormalize(370.f), 10.f), "compass: 370 folds to 10");
    check(approx(wraith::compassNormalize(-10.f), 350.f), "compass: -10 folds to 350");
    check(approx(wraith::compassNormalize(720.f), 0.f), "compass: 720 folds to 0");
    check(approx(wraith::compassNormalize(nan), 0.f), "compass: a NaN degree reads 0");
    check(approx(wraith::compassOffset(350.f, 10.f), -20.f),
        "compass: a mark left of the yaw reads negative");
    check(approx(wraith::compassOffset(10.f, 350.f), 20.f),
        "compass: a mark right of the yaw reads positive");
    check(approx(wraith::compassOffset(90.f, 0.f), 90.f), "compass: east is 90 right of north");
    check(approx(wraith::compassOffset(270.f, 0.f), -90.f), "compass: west is 90 left of north");
    check(approx(wraith::compassX(0.f, 90.f, 360.f), 180.f),
        "compass: the centre mark sits in the middle");
    check(approx(wraith::compassX(-90.f, 90.f, 360.f), 0.f),
        "compass: the left edge mark sits at 0");
    check(approx(wraith::compassX(90.f, 90.f, 360.f), 360.f),
        "compass: the right edge mark sits at the width");
    check(wraith::compassX(91.f, 90.f, 360.f) < 0.f,
        "compass: a mark past the right edge is hidden");
    check(wraith::compassX(-91.f, 90.f, 360.f) < 0.f,
        "compass: a mark past the left edge is hidden");
    check(wraith::compassX(0.f, 0.f, 360.f) < 0.f, "compass: a zero span hides every mark");
    check(wraith::compassX(nan, 90.f, 360.f) < 0.f, "compass: a NaN offset is hidden");
    check(approx(wraith::compassBearing({ 0.f, 0.f, 0.f }, { 0.f, 0.f, 10.f }), 0.f),
        "compass: +z is north");
    check(approx(wraith::compassBearing({ 0.f, 0.f, 0.f }, { 10.f, 0.f, 0.f }), 90.f),
        "compass: +x is east");
    check(approx(wraith::compassBearing({ 0.f, 0.f, 0.f }, { 0.f, 0.f, -10.f }), 180.f),
        "compass: -z is south");
    check(approx(wraith::compassBearing({ 0.f, 0.f, 0.f }, { -10.f, 0.f, 0.f }), 270.f),
        "compass: -x is west");
    check(approx(wraith::compassBearing({ 1.f, 0.f, 1.f }, { 1.f, 0.f, 1.f }), 0.f),
        "compass: the same point reads north");
    check(approx(wraith::compassBearing({ 0.f, 0.f, 0.f }, { nan, 0.f, 1.f }), 0.f),
        "compass: a NaN point reads north");
    check(std::strcmp(wraith::compassCardinal(0.f), "N") == 0, "compass: 0 is N");
    check(std::strcmp(wraith::compassCardinal(45.f), "NE") == 0, "compass: 45 is NE");
    check(std::strcmp(wraith::compassCardinal(90.f), "E") == 0, "compass: 90 is E");
    check(std::strcmp(wraith::compassCardinal(135.f), "SE") == 0, "compass: 135 is SE");
    check(std::strcmp(wraith::compassCardinal(180.f), "S") == 0, "compass: 180 is S");
    check(std::strcmp(wraith::compassCardinal(225.f), "SW") == 0, "compass: 225 is SW");
    check(std::strcmp(wraith::compassCardinal(270.f), "W") == 0, "compass: 270 is W");
    check(std::strcmp(wraith::compassCardinal(315.f), "NW") == 0, "compass: 315 is NW");
    check(std::strcmp(wraith::compassCardinal(350.f), "N") == 0, "compass: 350 wraps to N");

    // Radar icon style: clamp and arrow direction.
    check(wraith::radarIconKind(-1) == 0, "radar icon: a negative style falls back to the dot");
    check(wraith::radarIconKind(0) == 0, "radar icon: 0 is the dot");
    check(wraith::radarIconKind(1) == 1, "radar icon: 1 is the arrow");
    check(wraith::radarIconKind(2) == 2, "radar icon: 2 is the ring");
    check(wraith::radarIconKind(9) == 2, "radar icon: a high style clamps to the ring");
    float dirX = 0.f, dirY = 0.f;
    wraith::radarIconDir(false, 0.f, 0.f, dirX, dirY);
    check(approx(dirX, 0.f) && approx(dirY, -1.f), "radar icon: no heading points up");
    wraith::radarIconDir(true, 0.f, 0.f, dirX, dirY);
    check(approx(dirX, 0.f) && approx(dirY, -1.f), "radar icon: a zero heading points up");
    wraith::radarIconDir(true, 3.f, 4.f, dirX, dirY);
    check(approx(dirX, 0.6f) && approx(dirY, 0.8f), "radar icon: the arrow follows the heading");
    wraith::radarIconDir(true, nan, 1.f, dirX, dirY);
    check(approx(dirX, 0.f) && approx(dirY, -1.f), "radar icon: a NaN heading points up");

    // Settings: clamp, save, load and reset for the two new keys.
    const nlohmann::json doc = { { "settings", {
        { "radar_icon", 9 }, { "compass", true } } } };
    std::string report;
    app::loadSettings(doc, &report);
    check(app::gSet.radarIcon.load() == 2, "round 1.55 settings: radar_icon clamps to 2");
    check(app::gSet.compass.load(), "round 1.55 settings: compass loads");
    check(app::unknownSettingKeys(doc).empty(), "round 1.55 settings: the keys are known");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-155";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(app::gSet.radarIcon.load() == 0 && !app::gSet.compass.load(),
        "round 1.55 settings: the defaults are dot icons and no compass");
    app::gSet.radarIcon = 2;
    app::gSet.compass = true;
    check(app::saveSettings(file), "round 1.55 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("radar_icon") && block["radar_icon"] == 2
            && block.contains("compass") && block["compass"] == true,
        "round 1.55 settings: the saved file carries the two keys");
    app::resetSettings();
    check(app::gSet.radarIcon.load() == 0 && !app::gSet.compass.load(),
        "reset: the radar icon and compass go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.radarIcon.load() == 2 && app::gSet.compass.load(),
        "round 1.55 settings: the keys load back");

    // Profiles: rename and duplicate keep the saved settings and the default.
    app::resetSettings();
    app::gSet.aimFov = 200.f;
    check(app::saveProfile(file, "legit"), "profiles: the first profile saves");
    app::gSet.aimFov = 120.f;
    check(app::saveProfile(file, "rage"), "profiles: the second profile saves");
    check(app::toggleDefaultProfile(file, "legit") == 1, "profiles: legit is the default");
    check(app::renameProfile(file, "legit", "main"), "profiles: rename writes the file");
    const std::vector<std::string> renamed = app::profileNames(file);
    check(renamed.size() == 2 && renamed[0] == "main" && renamed[1] == "rage",
        "profiles: rename moves the key and keeps the other profile");
    check(app::defaultProfileName(file) == "main",
        "profiles: the default profile follows the new name");
    check(!app::renameProfile(file, "missing", "x"), "profiles: rename needs the old name");
    check(!app::renameProfile(file, "main", "rage"), "profiles: rename needs a free new name");
    check(!app::renameProfile(file, "main", "main"), "profiles: rename needs a new name");
    check(!app::renameProfile(file, "main", "  "), "profiles: rename needs a real new name");
    check(app::duplicateProfile(file, "main", "copy"), "profiles: duplicate writes the file");
    const std::vector<std::string> copied = app::profileNames(file);
    check(copied.size() == 3 && copied[0] == "copy" && copied[1] == "main" && copied[2] == "rage",
        "profiles: duplicate adds the copy and keeps the source");
    check(app::defaultProfileName(file) == "main",
        "profiles: duplicate keeps the default profile");
    check(!app::duplicateProfile(file, "main", "copy"), "profiles: duplicate needs a free new name");
    check(!app::duplicateProfile(file, "missing", "x"), "profiles: duplicate needs the old name");
    check(!app::duplicateProfile(file, "main", "main"), "profiles: duplicate needs a new name");
    app::gSet.aimFov = 120.f;
    check(app::loadProfile(file, "copy"), "profiles: the copy loads");
    check(approx(app::gSet.aimFov.load(), 200.f), "profiles: the copy holds the source settings");
    check(app::renameProfile(file, "main", "  new name! "), "profiles: rename cleans the new name");
    const std::vector<std::string> cleaned = app::profileNames(file);
    check(cleaned.size() == 3 && cleaned[0] == "copy" && cleaned[1] == "new name"
            && cleaned[2] == "rage",
        "profiles: the cleaned name is saved");
    check(app::defaultProfileName(file) == "new name",
        "profiles: the default follows the cleaned name");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound156Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    // Radar distance rings: two rings at one third and two thirds of range.
    check(approx(wraith::radarRingDistance(120.f, 1), 40.f), "radar rings: ring 1 is one third");
    check(approx(wraith::radarRingDistance(120.f, 2), 80.f), "radar rings: ring 2 is two thirds");
    check(approx(wraith::radarRingDistance(120.f, 0), 0.f), "radar rings: ring 0 is hidden");
    check(approx(wraith::radarRingDistance(120.f, 3), 0.f), "radar rings: ring 3 is hidden");
    check(approx(wraith::radarRingDistance(0.f, 1), 0.f), "radar rings: a zero range has no rings");
    check(approx(wraith::radarRingDistance(-50.f, 1), 0.f), "radar rings: a negative range has no rings");
    check(approx(wraith::radarRingDistance(nan, 1), 0.f), "radar rings: a NaN range has no rings");
    check(wraith::radarRingLabel(120.f, 1) == "40 m", "radar rings: the first label reads 40 m");
    check(wraith::radarRingLabel(120.f, 2) == "80 m", "radar rings: the second label reads 80 m");
    check(wraith::radarRingLabel(100.f, 2) == "67 m", "radar rings: the label rounds to meters");
    check(wraith::radarRingLabel(120.f, 0).empty(), "radar rings: a bad ring has no label");
    check(wraith::radarRingLabel(0.f, 1).empty(), "radar rings: a zero range has no label");

    // Radar sweep: one turn every 4 seconds, bad input holds still.
    check(approx(wraith::radarSweepAngle(0.0), 0.f), "radar sweep: zero starts at angle 0");
    check(approx(wraith::radarSweepAngle(1.0), 1.5707963f), "radar sweep: one second is a quarter turn");
    check(approx(wraith::radarSweepAngle(2.0), 3.1415926f), "radar sweep: two seconds is half a turn");
    check(approx(wraith::radarSweepAngle(4.0), 0.f), "radar sweep: four seconds wraps to 0");
    check(approx(wraith::radarSweepAngle(5.0), 1.5707963f), "radar sweep: five seconds is a quarter turn");
    check(approx(wraith::radarSweepAngle(-1.0), 4.712389f), "radar sweep: a negative clock wraps");
    check(approx(wraith::radarSweepAngle(1.0, 0.0), 0.f), "radar sweep: a zero period holds still");
    check(approx(wraith::radarSweepAngle(std::numeric_limits<double>::quiet_NaN()), 0.f),
        "radar sweep: a NaN clock holds still");

    // Target HUD: empty without a target, else distance and health.
    wraith::ClosestTarget none{};
    check(wraith::targetHudText(none).empty(), "target hud: no target gives no line");
    wraith::ClosestTarget target{};
    target.found = true;
    target.distance = 12.f;
    target.health = 87.f;
    check(wraith::targetHudText(target) == "target 12 m  hp 87%",
        "target hud: the line names distance and health");
    target.health = 150.f;
    check(wraith::targetHudText(target) == "target 12 m  hp 100%",
        "target hud: health above 100 reads 100");
    target.health = -1.f;
    check(wraith::targetHudText(target) == "target 12 m  hp ?",
        "target hud: unknown health reads a question mark");
    target.health = 50.f;
    target.distance = nan;
    check(wraith::targetHudText(target).empty(), "target hud: a NaN distance gives no line");
    target.distance = -5.f;
    check(wraith::targetHudText(target).empty(), "target hud: a negative distance gives no line");

    // Settings: load, save, reset and unknown keys for the three new entries.
    const nlohmann::json doc = { { "settings", {
        { "radar_rings", true }, { "radar_sweep", true }, { "target_hud", true } } } };
    std::string report;
    app::loadSettings(doc, &report);
    check(app::gSet.radarRings.load(), "round 1.56 settings: radar_rings loads");
    check(app::gSet.radarSweep.load(), "round 1.56 settings: radar_sweep loads");
    check(app::gSet.targetHud.load(), "round 1.56 settings: target_hud loads");
    check(app::unknownSettingKeys(doc).empty(), "round 1.56 settings: the keys are known");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-156";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(!app::gSet.radarRings.load() && !app::gSet.radarSweep.load()
            && !app::gSet.targetHud.load(),
        "round 1.56 settings: the defaults are rings, sweep and target hud off");
    app::gSet.radarRings = true;
    app::gSet.radarSweep = true;
    app::gSet.targetHud = true;
    check(app::saveSettings(file), "round 1.56 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("radar_rings") && block["radar_rings"] == true
            && block.contains("radar_sweep") && block["radar_sweep"] == true
            && block.contains("target_hud") && block["target_hud"] == true,
        "round 1.56 settings: the saved file carries the three keys");
    app::resetSettings();
    check(!app::gSet.radarRings.load() && !app::gSet.radarSweep.load()
            && !app::gSet.targetHud.load(),
        "reset: radar rings, radar sweep and target hud go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.radarRings.load() && app::gSet.radarSweep.load()
            && app::gSet.targetHud.load(),
        "round 1.56 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound157Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    // Radar auto range: 10% margin, rounded up to 10 m, clamped to the slider.
    check(approx(wraith::radarAutoRange(0.f), 20.f), "radar auto: no enemy keeps the smallest range");
    check(approx(wraith::radarAutoRange(5.f), 20.f), "radar auto: a close enemy keeps the smallest range");
    check(approx(wraith::radarAutoRange(18.f), 20.f), "radar auto: 18 m fits in 20 m");
    check(approx(wraith::radarAutoRange(37.f), 50.f), "radar auto: 37 m rounds up to 50 m");
    check(approx(wraith::radarAutoRange(100.f), 110.f), "radar auto: 100 m adds the 10% margin");
    check(approx(wraith::radarAutoRange(380.f), 400.f), "radar auto: a far enemy clamps to 400 m");
    check(approx(wraith::radarAutoRange(1000.f), 400.f), "radar auto: a huge distance clamps to 400 m");
    check(approx(wraith::radarAutoRange(nan), 20.f), "radar auto: a NaN distance keeps the smallest range");
    check(approx(wraith::radarAutoRange(-5.f), 20.f), "radar auto: a negative distance keeps the smallest range");
    check(approx(wraith::radarAutoRange(37.f, 30.f, 60.f), 50.f), "radar auto: a custom range holds 50 m");
    check(approx(wraith::radarAutoRange(100.f, 30.f, 60.f), 60.f), "radar auto: a custom range clamps to 60 m");
    check(approx(wraith::radarAutoRange(37.f, 0.f, 0.f), 20.f), "radar auto: a bad range falls back to 20 m");

    // Radar range label.
    check(wraith::radarRangeLabel(120.f) == "120 m", "radar range label: 120 m reads 120 m");
    check(wraith::radarRangeLabel(20.f) == "20 m", "radar range label: 20 m reads 20 m");
    check(wraith::radarRangeLabel(0.f).empty(), "radar range label: a zero range has no label");
    check(wraith::radarRangeLabel(-5.f).empty(), "radar range label: a negative range has no label");
    check(wraith::radarRangeLabel(nan).empty(), "radar range label: a NaN range has no label");

    // Radar north mark: north up keeps north at the top, rotate turns it.
    float nx = 0.f, ny = 0.f;
    wraith::radarNorthDir(true, 0.f, nx, ny);
    check(approx(nx, 0.f) && approx(ny, -1.f), "radar north: north up keeps north at the top");
    wraith::radarNorthDir(false, 0.f, nx, ny);
    check(approx(nx, 0.f) && approx(ny, -1.f), "radar north: yaw 0 puts north at the top");
    wraith::radarNorthDir(false, 90.f, nx, ny);
    check(approx(nx, -1.f) && approx(ny, 0.f), "radar north: yaw 90 puts north on the left");
    wraith::radarNorthDir(false, 180.f, nx, ny);
    check(approx(nx, 0.f) && approx(ny, 1.f), "radar north: yaw 180 puts north at the bottom");

    // Radar dot scale: full size near, 55% at the edge.
    check(approx(wraith::radarDotScale(0.f, 120.f), 1.f), "radar dot scale: a zero distance keeps full size");
    check(approx(wraith::radarDotScale(60.f, 120.f), 0.775f), "radar dot scale: half range is 77.5%");
    check(approx(wraith::radarDotScale(120.f, 120.f), 0.55f), "radar dot scale: the edge is 55%");
    check(approx(wraith::radarDotScale(200.f, 120.f), 0.55f), "radar dot scale: past the edge stays 55%");
    check(approx(wraith::radarDotScale(nan, 120.f), 1.f), "radar dot scale: a NaN distance keeps full size");
    check(approx(wraith::radarDotScale(60.f, 0.f), 1.f), "radar dot scale: a zero range keeps full size");
    check(approx(wraith::radarDotScale(-5.f, 120.f), 1.f), "radar dot scale: a negative distance keeps full size");

    // Target color: gold is the old rule, then white, red and cyan.
    const esp::Rgb gold = esp::targetColor(0);
    check(gold.r == 255 && gold.g == 205 && gold.b == 70, "target color: 0 is gold");
    const esp::Rgb white = esp::targetColor(1);
    check(white.r == 240 && white.g == 242 && white.b == 247, "target color: 1 is white");
    const esp::Rgb red = esp::targetColor(2);
    check(red.r == 255 && red.g == 90 && red.b == 90, "target color: 2 is red");
    const esp::Rgb cyan = esp::targetColor(3);
    check(cyan.r == 90 && cyan.g == 215 && cyan.b == 235, "target color: 3 is cyan");
    const esp::Rgb fallback = esp::targetColor(9);
    check(fallback.r == 255 && fallback.g == 205 && fallback.b == 70, "target color: a bad value is gold");
    check(std::string(esp::targetColorName(0)) == "gold"
            && std::string(esp::targetColorName(1)) == "white"
            && std::string(esp::targetColorName(2)) == "red"
            && std::string(esp::targetColorName(3)) == "cyan",
        "target color: the names match the four cells");

    // Target HUD health bar fraction.
    check(approx(wraith::targetHudHealthFrac(0.f), 0.f), "target hud bar: zero health is empty");
    check(approx(wraith::targetHudHealthFrac(50.f), 0.5f), "target hud bar: half health is half");
    check(approx(wraith::targetHudHealthFrac(100.f), 1.f), "target hud bar: full health is full");
    check(approx(wraith::targetHudHealthFrac(150.f), 1.f), "target hud bar: health above 100 is full");
    check(approx(wraith::targetHudHealthFrac(-1.f), 0.f), "target hud bar: unknown health is empty");
    check(approx(wraith::targetHudHealthFrac(nan), 0.f), "target hud bar: a NaN health is empty");

    // Event log fade: solid until the last second, then fades out.
    check(wraith::eventLogAlpha(0.0, 6.0) == 255, "event log: a fresh line is solid");
    check(wraith::eventLogAlpha(4.9, 6.0) == 255, "event log: a line stays solid until the last second");
    check(wraith::eventLogAlpha(5.5, 6.0) == 128, "event log: the last second fades to half");
    check(wraith::eventLogAlpha(6.0, 6.0) == 0, "event log: a line ends at its life");
    check(wraith::eventLogAlpha(7.0, 6.0) == 0, "event log: an old line is gone");
    check(wraith::eventLogAlpha(-1.0, 6.0) == 255, "event log: a negative age reads solid");
    check(wraith::eventLogAlpha(0.0, 0.0) == 0, "event log: a zero life reads gone");
    check(wraith::eventLogAlpha(std::numeric_limits<double>::quiet_NaN(), 6.0) == 0,
        "event log: a NaN age reads gone");
    check(wraith::eventLogAlpha(0.25, 0.5) == 128, "event log: a short life fades over its whole length");

    // Event log corner origin.
    const wraith::LogPoint tl = wraith::eventLogOrigin(0, 1920.f, 1080.f, 200.f, 100.f);
    check(approx(tl.x, 16.f) && approx(tl.y, 16.f), "event log: corner 0 is top left");
    const wraith::LogPoint tr = wraith::eventLogOrigin(1, 1920.f, 1080.f, 200.f, 100.f);
    check(approx(tr.x, 1704.f) && approx(tr.y, 16.f), "event log: corner 1 is top right");
    const wraith::LogPoint bl = wraith::eventLogOrigin(2, 1920.f, 1080.f, 200.f, 100.f);
    check(approx(bl.x, 16.f) && approx(bl.y, 964.f), "event log: corner 2 is bottom left");
    const wraith::LogPoint br = wraith::eventLogOrigin(3, 1920.f, 1080.f, 200.f, 100.f);
    check(approx(br.x, 1704.f) && approx(br.y, 964.f), "event log: corner 3 is bottom right");
    const wraith::LogPoint bad = wraith::eventLogOrigin(0, nan, nan, 200.f, 100.f);
    check(approx(bad.x, 16.f) && approx(bad.y, 16.f), "event log: a NaN display keeps the margin");
    const wraith::LogPoint small = wraith::eventLogOrigin(3, 100.f, 100.f, 200.f, 100.f);
    check(approx(small.x, 0.f) && approx(small.y, 0.f), "event log: a small display clamps to zero");

    // Event log line text.
    check(wraith::eventLogToggle("esp", true) == "esp on", "event log: a switch on reads on");
    check(wraith::eventLogToggle("radar", false) == "radar off", "event log: a switch off reads off");
    check(wraith::eventLogToggle(nullptr, true).empty(), "event log: a null name gives no line");
    check(wraith::eventLogToggle("", true).empty(), "event log: an empty name gives no line");
    check(wraith::eventLogAimLock(12.4f) == "aim lock 12 m", "event log: an aim lock names the distance");
    check(wraith::eventLogAimLock(0.f) == "aim lock 0 m", "event log: a zero distance still reads");
    check(wraith::eventLogAimLock(-1.f).empty(), "event log: a negative distance gives no line");
    check(wraith::eventLogAimLock(nan).empty(), "event log: a NaN distance gives no line");

    // Settings: load, save, reset, clamp and unknown keys for the new entries.
    const nlohmann::json doc = { { "settings", {
        { "radar_auto", true }, { "radar_range_label", true }, { "radar_north_mark", true },
        { "radar_dot_scale", true }, { "target_color", 2 }, { "target_hud_bar", true },
        { "target_hud_locked", true }, { "event_log", true }, { "event_log_corner", 3 },
        { "event_log_seconds", 12 }, { "event_log_opacity", 80 } } } };
    std::string report;
    app::loadSettings(doc, &report);
    check(app::gSet.radarAuto.load(), "round 1.57 settings: radar_auto loads");
    check(app::gSet.radarRangeLabel.load(), "round 1.57 settings: radar_range_label loads");
    check(app::gSet.radarNorthMark.load(), "round 1.57 settings: radar_north_mark loads");
    check(app::gSet.radarDotScale.load(), "round 1.57 settings: radar_dot_scale loads");
    check(app::gSet.targetColor.load() == 2, "round 1.57 settings: target_color loads");
    check(app::gSet.targetHudBar.load(), "round 1.57 settings: target_hud_bar loads");
    check(app::gSet.targetHudLocked.load(), "round 1.57 settings: target_hud_locked loads");
    check(app::gSet.eventLog.load(), "round 1.57 settings: event_log loads");
    check(app::gSet.eventLogCorner.load() == 3, "round 1.57 settings: event_log_corner loads");
    check(app::gSet.eventLogSeconds.load() == 12, "round 1.57 settings: event_log_seconds loads");
    check(app::gSet.eventLogOpacity.load() == 80, "round 1.57 settings: event_log_opacity loads");
    check(app::unknownSettingKeys(doc).empty(), "round 1.57 settings: the keys are known");

    const nlohmann::json clamped = { { "settings", {
        { "target_color", 9 }, { "event_log_corner", 9 }, { "event_log_seconds", 1 },
        { "event_log_opacity", 5 } } } };
    app::loadSettings(clamped, &report);
    check(app::gSet.targetColor.load() == 3, "round 1.57 settings: target_color clamps to 3");
    check(app::gSet.eventLogCorner.load() == 3, "round 1.57 settings: event_log_corner clamps to 3");
    check(app::gSet.eventLogSeconds.load() == 2, "round 1.57 settings: event_log_seconds clamps to 2");
    check(app::gSet.eventLogOpacity.load() == 10, "round 1.57 settings: event_log_opacity clamps to 10");
    const nlohmann::json high = { { "settings", {
        { "event_log_seconds", 99 }, { "event_log_opacity", 200 } } } };
    app::loadSettings(high, &report);
    check(app::gSet.eventLogSeconds.load() == 30, "round 1.57 settings: event_log_seconds clamps to 30");
    check(app::gSet.eventLogOpacity.load() == 100, "round 1.57 settings: event_log_opacity clamps to 100");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-157";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(!app::gSet.radarAuto.load() && !app::gSet.radarRangeLabel.load()
            && !app::gSet.radarNorthMark.load() && !app::gSet.radarDotScale.load()
            && app::gSet.targetColor.load() == 0 && !app::gSet.targetHudBar.load()
            && !app::gSet.targetHudLocked.load() && !app::gSet.eventLog.load()
            && app::gSet.eventLogCorner.load() == 0 && app::gSet.eventLogSeconds.load() == 6
            && app::gSet.eventLogOpacity.load() == 100,
        "round 1.57 settings: the defaults are off, gold, top left, 6 s and 100%");
    app::gSet.radarAuto = true;
    app::gSet.radarRangeLabel = true;
    app::gSet.radarNorthMark = true;
    app::gSet.radarDotScale = true;
    app::gSet.targetColor = 3;
    app::gSet.targetHudBar = true;
    app::gSet.targetHudLocked = true;
    app::gSet.eventLog = true;
    app::gSet.eventLogCorner = 2;
    app::gSet.eventLogSeconds = 20;
    app::gSet.eventLogOpacity = 60;
    check(app::saveSettings(file), "round 1.57 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("radar_auto") && block["radar_auto"] == true
            && block.contains("radar_range_label") && block["radar_range_label"] == true
            && block.contains("radar_north_mark") && block["radar_north_mark"] == true
            && block.contains("radar_dot_scale") && block["radar_dot_scale"] == true
            && block.contains("target_color") && block["target_color"] == 3
            && block.contains("target_hud_bar") && block["target_hud_bar"] == true
            && block.contains("target_hud_locked") && block["target_hud_locked"] == true
            && block.contains("event_log") && block["event_log"] == true
            && block.contains("event_log_corner") && block["event_log_corner"] == 2
            && block.contains("event_log_seconds") && block["event_log_seconds"] == 20
            && block.contains("event_log_opacity") && block["event_log_opacity"] == 60,
        "round 1.57 settings: the saved file carries the eleven keys");
    app::resetSettings();
    check(!app::gSet.radarAuto.load() && app::gSet.targetColor.load() == 0
            && !app::gSet.eventLog.load() && app::gSet.eventLogSeconds.load() == 6,
        "reset: radar look, target look and event log go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.radarAuto.load() && app::gSet.radarRangeLabel.load()
            && app::gSet.radarNorthMark.load() && app::gSet.radarDotScale.load()
            && app::gSet.targetColor.load() == 3 && app::gSet.targetHudBar.load()
            && app::gSet.targetHudLocked.load() && app::gSet.eventLog.load()
            && app::gSet.eventLogCorner.load() == 2 && app::gSet.eventLogSeconds.load() == 20
            && app::gSet.eventLogOpacity.load() == 60,
        "round 1.57 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound158Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    // Tracking marks: mark time clamps to 1..10 s and the fade runs from the
    // peak alpha down to zero at the life end.
    check(wraith::clampMarkSeconds(-1) == 1, "mark time: a negative value clamps to 1 s");
    check(wraith::clampMarkSeconds(0) == 1, "mark time: zero clamps to 1 s");
    check(wraith::clampMarkSeconds(4) == 4, "mark time: 4 s stays 4 s");
    check(wraith::clampMarkSeconds(10) == 10, "mark time: 10 s stays 10 s");
    check(wraith::clampMarkSeconds(99) == 10, "mark time: a huge value clamps to 10 s");
    check(wraith::markLifeMs(4) == 4000.0, "mark time: 4 s is 4000 ms");
    check(wraith::markLifeMs(0) == 1000.0, "mark time: a bad value uses 1 s");
    check(wraith::markLifeMs(99) == 10000.0, "mark time: a huge value uses 10 s");
    check(wraith::markFadeAlpha(0.0, 4000.0, 200) == 200, "mark fade: a fresh mark is at peak");
    check(wraith::markFadeAlpha(2000.0, 4000.0, 200) == 100, "mark fade: half life is half alpha");
    check(wraith::markFadeAlpha(4000.0, 4000.0, 200) == 0, "mark fade: the life end is gone");
    check(wraith::markFadeAlpha(5000.0, 4000.0, 200) == 0, "mark fade: an old mark is gone");
    check(wraith::markFadeAlpha(-1.0, 4000.0, 200) == 0, "mark fade: a negative age reads gone");
    check(wraith::markFadeAlpha(std::numeric_limits<double>::quiet_NaN(), 4000.0, 200) == 0,
        "mark fade: a NaN age reads gone");
    check(wraith::markFadeAlpha(0.0, 0.0, 200) == 0, "mark fade: a zero life reads gone");
    check(wraith::markFadeAlpha(0.0, 4000.0, 999) == 255, "mark fade: the peak clamps to 255");
    check(wraith::markFadeAlpha(0.0, 4000.0, -5) == 0, "mark fade: a negative peak reads zero");
    check(wraith::radarLastSeenAlpha(0.0, 4000.0) == 190, "radar last seen: a fresh ring is at 190");
    check(wraith::radarLastSeenAlpha(2000.0, 4000.0) == 95, "radar last seen: half life is half alpha");
    check(wraith::radarLastSeenAlpha(4000.0, 4000.0) == 0, "radar last seen: the life end is gone");
    check(wraith::deathMarkAlpha(0.0, 4000.0) == 230, "death mark: a fresh mark is at 230");
    check(wraith::deathMarkAlpha(2000.0, 4000.0) == 115, "death mark: half life is half alpha");
    check(wraith::deathMarkAlpha(4000.0, 4000.0) == 0, "death mark: the life end is gone");

    // Target speed line: the target pill keeps its text and adds the speed.
    wraith::ClosestTarget target{};
    target.found = true;
    target.distance = 12.f;
    target.health = 87.f;
    check(wraith::targetHudSpeedText(target, 4.2f, true)
            == "target 12 m  hp 87%  spd 4.2",
        "target speed: a known speed joins the target line");
    check(wraith::targetHudSpeedText(target, 0.f, true)
            == "target 12 m  hp 87%  spd 0.0",
        "target speed: a still target reads 0.0");
    check(wraith::targetHudSpeedText(target, 4.2f, false)
            == "target 12 m  hp 87%  spd ?",
        "target speed: an unknown speed shows a question mark");
    check(wraith::targetHudSpeedText(target, -1.f, true)
            == "target 12 m  hp 87%  spd ?",
        "target speed: a negative speed shows a question mark");
    check(wraith::targetHudSpeedText(target, nan, true)
            == "target 12 m  hp 87%  spd ?",
        "target speed: a NaN speed shows a question mark");
    target.health = -1.f;
    check(wraith::targetHudSpeedText(target, 4.2f, true)
            == "target 12 m  hp ?  spd 4.2",
        "target speed: unknown health keeps the question mark");
    const wraith::ClosestTarget none{};
    check(wraith::targetHudSpeedText(none, 4.2f, true).empty(),
        "target speed: no target gives no line");

    // HUD fov line.
    check(wraith::hudFovText(60.f) == "fov 60", "hud fov: 60 reads fov 60");
    check(wraith::hudFovText(59.6f) == "fov 60", "hud fov: the value rounds to a whole number");
    check(wraith::hudFovText(90.f) == "fov 90", "hud fov: 90 reads fov 90");
    check(wraith::hudFovText(0.f) == "fov ?", "hud fov: a zero fov shows a question mark");
    check(wraith::hudFovText(1.f) == "fov ?", "hud fov: a tiny fov shows a question mark");
    check(wraith::hudFovText(179.f) == "fov ?", "hud fov: a huge fov shows a question mark");
    check(wraith::hudFovText(200.f) == "fov ?", "hud fov: a fov past 179 shows a question mark");
    check(wraith::hudFovText(nan) == "fov ?", "hud fov: a NaN fov shows a question mark");

    // Watermark scale.
    check(approx(wraith::watermarkScaleFactor(100), 1.f), "watermark scale: 100 keeps the old size");
    check(approx(wraith::watermarkScaleFactor(80), 0.8f), "watermark scale: 80 is 80 %");
    check(approx(wraith::watermarkScaleFactor(140), 1.4f), "watermark scale: 140 is 140 %");
    check(approx(wraith::watermarkScaleFactor(50), 0.8f), "watermark scale: a low value clamps to 80 %");
    check(approx(wraith::watermarkScaleFactor(200), 1.4f), "watermark scale: a high value clamps to 140 %");

    // HUD offset: the pill moves from its corner and stops at the screen edge.
    {
        const wraith::HudPoint moved = wraith::hudOrigin(0, 1920.f, 1080.f, 300.f, 50.f, 20.f, 50.f, -30.f);
        check(approx(moved.x, 70.f) && approx(moved.y, 0.f),
            "hud offset: the pill moves right and stops at the top edge");
        const wraith::HudPoint right = wraith::hudOrigin(1, 1920.f, 1080.f, 300.f, 50.f, 20.f, -100.f, 40.f);
        check(approx(right.x, 1500.f) && approx(right.y, 56.f),
            "hud offset: the pill moves left and down from the top right");
        const wraith::HudPoint edge = wraith::hudOrigin(3, 1920.f, 1080.f, 300.f, 50.f, 20.f, 5000.f, 5000.f);
        check(approx(edge.x, 1620.f) && approx(edge.y, 1030.f),
            "hud offset: a huge offset stops at the bottom right edge");
        const wraith::HudPoint zero = wraith::hudOrigin(2, 1920.f, 1080.f, 300.f, 50.f, 20.f, -5000.f, -5000.f);
        check(approx(zero.x, 0.f) && approx(zero.y, 0.f),
            "hud offset: a huge negative offset stops at the top left edge");
        const wraith::HudPoint bad = wraith::hudOrigin(0, 0.f, 0.f, 300.f, 50.f, 20.f, 50.f, -30.f);
        check(approx(bad.x, 70.f) && approx(bad.y, 0.f),
            "hud offset: a bad screen keeps the offset and never goes negative");
        const wraith::HudPoint clean = wraith::hudOrigin(0, 1920.f, 1080.f, 300.f, 50.f, 20.f, nan, nan);
        check(approx(clean.x, 20.f) && approx(clean.y, 16.f),
            "hud offset: a NaN offset keeps the corner spot");
    }

    // Aim fov scale: the pixel fov follows the camera fov so the angle stays.
    check(approx(wraith::scaledAimFov(140.f, 60.f), 140.f),
        "aim fov scale: a 60 degree camera keeps the plain fov");
    check(approx(wraith::scaledAimFov(140.f, 30.f), 64.974f, 0.01f),
        "aim fov scale: a 30 degree camera shrinks the fov to 46 %");
    check(approx(wraith::scaledAimFov(140.f, 90.f), 242.487f, 0.01f),
        "aim fov scale: a 90 degree camera grows the fov to 173 %");
    check(approx(wraith::scaledAimFov(600.f, 120.f), 1200.f),
        "aim fov scale: a huge scaled fov clamps to 1200 px");
    check(approx(wraith::scaledAimFov(10.f, 20.f), 4.f),
        "aim fov scale: a tiny scaled fov clamps to 4 px");
    check(approx(wraith::scaledAimFov(140.f, 0.f), 140.f),
        "aim fov scale: a zero camera fov keeps the plain fov");
    check(approx(wraith::scaledAimFov(140.f, nan), 140.f),
        "aim fov scale: a NaN camera fov keeps the plain fov");
    check(approx(wraith::scaledAimFov(140.f, 60.f, 0.f), 140.f),
        "aim fov scale: a bad base fov keeps the plain fov");
    check(approx(wraith::scaledAimFov(0.f, 30.f), 0.f),
        "aim fov scale: a zero fov stays zero");

    // Trigger distance: 0 keeps the aim range, a positive value caps it.
    check(approx(wraith::triggerRange(0.f, 400.f), 400.f),
        "trigger distance: 0 keeps the aim range");
    check(approx(wraith::triggerRange(20.f, 400.f), 20.f),
        "trigger distance: a smaller cap wins");
    check(approx(wraith::triggerRange(500.f, 400.f), 400.f),
        "trigger distance: a bigger cap keeps the aim range");
    check(approx(wraith::triggerRange(20.f, 0.f), 20.f),
        "trigger distance: a cap with no aim range still caps");
    check(approx(wraith::triggerRange(0.f, 0.f), 0.f),
        "trigger distance: 0 with no aim range stays 0");
    check(approx(wraith::triggerRange(nan, 400.f), 400.f),
        "trigger distance: a NaN cap keeps the aim range");
    check(approx(wraith::triggerRange(20.f, nan), 20.f),
        "trigger distance: a NaN aim range keeps the cap");

    // Settings: load, save, reset, clamp and unknown keys for the new entries.
    const nlohmann::json doc = { { "settings", {
        { "radar_last_seen", true }, { "death_mark", true }, { "mark_seconds", 7 },
        { "target_hud_speed", true }, { "hud_fov", true }, { "hud_offset_x", 120 },
        { "hud_offset_y", -80 }, { "watermark_scale", 120 }, { "menu_dim", true },
        { "aim_fov_scale", true }, { "trigger_distance", 45 } } } };
    std::string report;
    app::loadSettings(doc, &report);
    check(app::gSet.radarLastSeen.load(), "round 1.58 settings: radar_last_seen loads");
    check(app::gSet.deathMark.load(), "round 1.58 settings: death_mark loads");
    check(app::gSet.markSeconds.load() == 7, "round 1.58 settings: mark_seconds loads");
    check(app::gSet.targetHudSpeed.load(), "round 1.58 settings: target_hud_speed loads");
    check(app::gSet.hudFov.load(), "round 1.58 settings: hud_fov loads");
    check(app::gSet.hudOffsetX.load() == 120, "round 1.58 settings: hud_offset_x loads");
    check(app::gSet.hudOffsetY.load() == -80, "round 1.58 settings: hud_offset_y loads");
    check(app::gSet.watermarkScale.load() == 120, "round 1.58 settings: watermark_scale loads");
    check(app::gSet.menuDim.load(), "round 1.58 settings: menu_dim loads");
    check(app::gSet.aimFovScale.load(), "round 1.58 settings: aim_fov_scale loads");
    check(app::gSet.triggerDistance.load() == 45, "round 1.58 settings: trigger_distance loads");
    check(app::unknownSettingKeys(doc).empty(), "round 1.58 settings: the keys are known");

    const nlohmann::json clamped = { { "settings", {
        { "mark_seconds", 0 }, { "hud_offset_x", -999 }, { "hud_offset_y", -999 },
        { "watermark_scale", 50 }, { "trigger_distance", -5 } } } };
    app::loadSettings(clamped, &report);
    check(app::gSet.markSeconds.load() == 1, "round 1.58 settings: mark_seconds clamps to 1");
    check(app::gSet.hudOffsetX.load() == -400, "round 1.58 settings: hud_offset_x clamps to -400");
    check(app::gSet.hudOffsetY.load() == -300, "round 1.58 settings: hud_offset_y clamps to -300");
    check(app::gSet.watermarkScale.load() == 80, "round 1.58 settings: watermark_scale clamps to 80");
    check(app::gSet.triggerDistance.load() == 0, "round 1.58 settings: trigger_distance clamps to 0");
    const nlohmann::json high = { { "settings", {
        { "mark_seconds", 99 }, { "hud_offset_x", 999 }, { "hud_offset_y", 999 },
        { "watermark_scale", 200 }, { "trigger_distance", 999 } } } };
    app::loadSettings(high, &report);
    check(app::gSet.markSeconds.load() == 10, "round 1.58 settings: mark_seconds clamps to 10");
    check(app::gSet.hudOffsetX.load() == 400, "round 1.58 settings: hud_offset_x clamps to 400");
    check(app::gSet.hudOffsetY.load() == 300, "round 1.58 settings: hud_offset_y clamps to 300");
    check(app::gSet.watermarkScale.load() == 140, "round 1.58 settings: watermark_scale clamps to 140");
    check(app::gSet.triggerDistance.load() == 200, "round 1.58 settings: trigger_distance clamps to 200");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-158";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(!app::gSet.radarLastSeen.load() && !app::gSet.deathMark.load()
            && app::gSet.markSeconds.load() == 4 && !app::gSet.targetHudSpeed.load()
            && !app::gSet.hudFov.load() && app::gSet.hudOffsetX.load() == 0
            && app::gSet.hudOffsetY.load() == 0 && app::gSet.watermarkScale.load() == 100
            && !app::gSet.menuDim.load() && !app::gSet.aimFovScale.load()
            && app::gSet.triggerDistance.load() == 0,
        "round 1.58 settings: the defaults are off, 4 s, 0 px, 100 % and 0 m");
    app::gSet.radarLastSeen = true;
    app::gSet.deathMark = true;
    app::gSet.markSeconds = 8;
    app::gSet.targetHudSpeed = true;
    app::gSet.hudFov = true;
    app::gSet.hudOffsetX = 60;
    app::gSet.hudOffsetY = -40;
    app::gSet.watermarkScale = 130;
    app::gSet.menuDim = true;
    app::gSet.aimFovScale = true;
    app::gSet.triggerDistance = 30;
    check(app::saveSettings(file), "round 1.58 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("radar_last_seen") && block["radar_last_seen"] == true
            && block.contains("death_mark") && block["death_mark"] == true
            && block.contains("mark_seconds") && block["mark_seconds"] == 8
            && block.contains("target_hud_speed") && block["target_hud_speed"] == true
            && block.contains("hud_fov") && block["hud_fov"] == true
            && block.contains("hud_offset_x") && block["hud_offset_x"] == 60
            && block.contains("hud_offset_y") && block["hud_offset_y"] == -40
            && block.contains("watermark_scale") && block["watermark_scale"] == 130
            && block.contains("menu_dim") && block["menu_dim"] == true
            && block.contains("aim_fov_scale") && block["aim_fov_scale"] == true
            && block.contains("trigger_distance") && block["trigger_distance"] == 30,
        "round 1.58 settings: the saved file carries the eleven keys");
    app::resetSettings();
    check(!app::gSet.radarLastSeen.load() && app::gSet.markSeconds.load() == 4
            && app::gSet.watermarkScale.load() == 100 && app::gSet.triggerDistance.load() == 0,
        "reset: tracking marks, readouts and extras go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.radarLastSeen.load() && app::gSet.deathMark.load()
            && app::gSet.markSeconds.load() == 8 && app::gSet.targetHudSpeed.load()
            && app::gSet.hudFov.load() && app::gSet.hudOffsetX.load() == 60
            && app::gSet.hudOffsetY.load() == -40 && app::gSet.watermarkScale.load() == 130
            && app::gSet.menuDim.load() && app::gSet.aimFovScale.load()
            && app::gSet.triggerDistance.load() == 30,
        "round 1.58 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound159Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    // Fov shape helpers: the height percent and the ellipse distance.
    check(wraith::clampFovHeight(10) == 50, "fov height: a small value clamps to 50 %");
    check(wraith::clampFovHeight(100) == 100, "fov height: 100 % stays 100 %");
    check(wraith::clampFovHeight(200) == 150, "fov height: a big value clamps to 150 %");
    check(approx(wraith::fovRadiusY(200.f, 100), 200.f), "fov height: 100 % keeps a round ring");
    check(approx(wraith::fovRadiusY(200.f, 50), 100.f), "fov height: 50 % halves the height");
    check(approx(wraith::fovRadiusY(200.f, 150), 300.f), "fov height: 150 % grows the height");
    check(wraith::fovRadiusY(0.f, 100) == 0.f, "fov height: a zero fov gives a zero radius");
    check(wraith::fovRadiusY(nan, 100) == 0.f, "fov height: a NaN fov gives a zero radius");
    check(approx(wraith::fovNormDistance(100.f, 0.f, 100.f, 100.f), 1.f),
        "fov norm: the ring edge is 1");
    check(approx(wraith::fovNormDistance(0.f, 50.f, 100.f, 50.f), 1.f),
        "fov norm: an ellipse edge is 1 too");
    check(approx(wraith::fovNormDistance(0.f, 0.f, 100.f, 50.f), 0.f),
        "fov norm: the centre is 0");
    check(wraith::fovNormDistance(nan, 0.f, 100.f, 100.f) > 1.f,
        "fov norm: a NaN point is far away");
    check(wraith::fovNormDistance(0.f, 0.f, 0.f, 100.f) > 1.f,
        "fov norm: a zero radius is far away");
    check(wraith::aimEdgeFactor(0.f, 0) == 1.f, "aim edge: the centre keeps full strength");
    check(wraith::aimEdgeFactor(1.f, 100) == 1.f,
        "aim edge: 100 % keeps full strength at the ring");
    check(approx(wraith::aimEdgeFactor(1.f, 50), 0.5f),
        "aim edge: 50 % halves the step at the ring");
    check(approx(wraith::aimEdgeFactor(1.f, 0), 0.f), "aim edge: 0 % stops the step at the ring");
    check(approx(wraith::aimEdgeFactor(0.5f, 0), 0.75f),
        "aim edge: the fade grows with the distance");
    check(wraith::aimEdgeFactor(2.f, 50) == wraith::aimEdgeFactor(1.f, 50),
        "aim edge: past the ring clamps");
    check(wraith::aimEdgeFactor(nan, 50) == 1.f, "aim edge: a NaN distance keeps full strength");
    check(wraith::aimEdgeFactor(1.f, -5) == 0.f, "aim edge: a negative value clamps to 0 %");
    check(wraith::aimEdgeFactor(1.f, 200) == 1.f, "aim edge: a big value clamps to 100 %");

    // Aim line colour.
    const esp::Rgb targetRgb{ 250, 210, 90 };
    const esp::Rgb enemyRgb{ 240, 80, 80 };
    check(esp::aimLineColor(0, targetRgb, enemyRgb).r == 250,
        "aim line color: 0 keeps the target colour");
    check(esp::aimLineColor(1, targetRgb, enemyRgb).r == 240,
        "aim line color: 1 uses the enemy colour");
    check(esp::aimLineColor(2, targetRgb, enemyRgb).r == 235, "aim line color: 2 is white");
    check(esp::aimLineColor(3, targetRgb, enemyRgb).b == 235, "aim line color: 3 is cyan");
    check(esp::aimLineColor(9, targetRgb, enemyRgb).r == 250,
        "aim line color: a bad value keeps the target colour");
    check(std::strcmp(esp::aimLineColorName(0), "target") == 0,
        "aim line color: name 0 is target");
    check(std::strcmp(esp::aimLineColorName(1), "enemy") == 0,
        "aim line color: name 1 is enemy");
    check(std::strcmp(esp::aimLineColorName(2), "white") == 0,
        "aim line color: name 2 is white");
    check(std::strcmp(esp::aimLineColorName(3), "cyan") == 0,
        "aim line color: name 3 is cyan");
    check(std::strcmp(esp::aimLineColorName(7), "target") == 0,
        "aim line color: a bad value names target");

    // Marker size, thickness and arrow scale.
    check(esp::markerRadius() == 12.f, "marker size: the default stays 12 px");
    check(esp::markerRadius(6) == 6.f, "marker size: 6 px is the small ring");
    check(esp::markerRadius(20) == 20.f, "marker size: 20 px is the big ring");
    check(esp::markerRadius(1) == 6.f, "marker size: a small value clamps to 6 px");
    check(esp::markerRadius(99) == 20.f, "marker size: a big value clamps to 20 px");
    check(esp::markerLineWidth() == 2.f, "marker thickness: the default stays 2 px");
    check(esp::markerLineWidth(1) == 1.f, "marker thickness: 1 px is the thin ring");
    check(esp::markerLineWidth(4) == 4.f, "marker thickness: 4 px is the thick ring");
    check(esp::markerLineWidth(0) == 1.f, "marker thickness: zero clamps to 1 px");
    check(esp::markerLineWidth(9) == 4.f, "marker thickness: a big value clamps to 4 px");
    check(wraith::arrowScaleFactor(100) == 1.f, "arrow scale: 100 % keeps the old size");
    check(approx(wraith::arrowScaleFactor(50), 0.5f), "arrow scale: 50 % halves the arrow");
    check(approx(wraith::arrowScaleFactor(150), 1.5f), "arrow scale: 150 % grows the arrow");
    check(approx(wraith::arrowScaleFactor(10), 0.5f),
        "arrow scale: a small value clamps to 50 %");
    check(approx(wraith::arrowScaleFactor(300), 1.5f),
        "arrow scale: a big value clamps to 150 %");

    // Aim pick with a moved fov centre and an ellipse ring.
    const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
    const std::vector<wraith::Player> players = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(2, 2, 80.f, 12.f, { 2.f, 0.f, 10.f }),
    };
    float sx = 0.f, sy = 0.f;
    check(wraith::worldToScreen(cam, { 2.f, 0.f, 10.f }, sx, sy),
        "fov pick: the test target projects");
    const float offX = sx - 960.f;
    const wraith::AimPick centred = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair);
    check(centred.found && centred.root == 2, "fov pick: the target is inside the centred ring");
    const wraith::AimPick moved = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, 0, false, offX, 0.f, 100);
    check(moved.found && moved.root == 2, "fov pick: the moved centre keeps the target inside");
    const wraith::AimPick away = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, 0, false, offX + 700.f, 0.f, 100);
    check(!away.found, "fov pick: a moved centre drops a target outside the ring");
    const wraith::AimPick nanOffset = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, 0, false, nan, nan, 100);
    check(nanOffset.found && nanOffset.root == 2,
        "fov pick: a NaN offset keeps the centred ring");

    const std::vector<wraith::Player> low = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(3, 2, 80.f, 12.f, { 0.f, -5.f, 10.f }),
    };
    float lx = 0.f, ly = 0.f;
    check(wraith::worldToScreen(cam, { 0.f, -5.f, 10.f }, lx, ly),
        "fov pick: the low target projects");
    const wraith::AimPick round = wraith::pickAimTarget(low, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, 0, false, 0.f, 0.f, 100);
    check(round.found && round.root == 3, "fov pick: a round ring keeps the low target");
    const wraith::AimPick flat = wraith::pickAimTarget(low, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, 0, false, 0.f, 0.f, 50);
    check(!flat.found, "fov pick: a flat ring drops the low target");
    const wraith::AimPick tall = wraith::pickAimTarget(low, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, 0, false, 0.f, 0.f, 150);
    check(tall.found && tall.root == 3, "fov pick: a tall ring keeps the low target");

    // Sticky pick passes the fov shape to its inner picks.
    wraith::StickyTarget sticky{};
    const wraith::AimPick stickyAway = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky, 1000.0, 0, 100, 100, false,
        offX + 700.f, 0.f, 100);
    check(!stickyAway.found, "fov pick: the sticky pick uses the moved centre");
    wraith::StickyTarget sticky2{};
    const wraith::AimPick stickyMoved = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky2, 1000.0, 0, 100, 100, false,
        offX, 0.f, 100);
    check(stickyMoved.found && stickyMoved.root == 2,
        "fov pick: the sticky pick keeps a target in the moved ring");

    // Config clamps, save, load and reset for the thirteen new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "fov_offset_x", -999 }, { "fov_offset_y", -999 }, { "fov_height", 10 },
        { "aim_edge", -5 }, { "aim_line_color", -1 }, { "aim_line_opacity", 5 },
        { "marker_size", 1 }, { "marker_thickness", 0 }, { "arrow_scale", 10 },
        { "menu_opacity", 10 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.fovOffsetX.load() == -400, "round 1.59 settings: fov_offset_x clamps to -400");
    check(app::gSet.fovOffsetY.load() == -300, "round 1.59 settings: fov_offset_y clamps to -300");
    check(app::gSet.fovHeight.load() == 50, "round 1.59 settings: fov_height clamps to 50");
    check(app::gSet.aimEdge.load() == 0, "round 1.59 settings: aim_edge clamps to 0");
    check(app::gSet.aimLineColor.load() == 0, "round 1.59 settings: aim_line_color clamps to 0");
    check(app::gSet.aimLineOpacity.load() == 20,
        "round 1.59 settings: aim_line_opacity clamps to 20");
    check(app::gSet.markerSize.load() == 6, "round 1.59 settings: marker_size clamps to 6");
    check(app::gSet.markerThickness.load() == 1,
        "round 1.59 settings: marker_thickness clamps to 1");
    check(app::gSet.arrowScale.load() == 50, "round 1.59 settings: arrow_scale clamps to 50");
    check(app::gSet.menuOpacity.load() == 60, "round 1.59 settings: menu_opacity clamps to 60");
    const nlohmann::json highDoc = { { "settings", {
        { "fov_offset_x", 999 }, { "fov_offset_y", 999 }, { "fov_height", 200 },
        { "aim_edge", 200 }, { "aim_line_color", 9 }, { "aim_line_opacity", 200 },
        { "marker_size", 99 }, { "marker_thickness", 9 }, { "arrow_scale", 300 },
        { "menu_opacity", 200 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.fovOffsetX.load() == 400, "round 1.59 settings: fov_offset_x clamps to 400");
    check(app::gSet.fovOffsetY.load() == 300, "round 1.59 settings: fov_offset_y clamps to 300");
    check(app::gSet.fovHeight.load() == 150, "round 1.59 settings: fov_height clamps to 150");
    check(app::gSet.aimEdge.load() == 100, "round 1.59 settings: aim_edge clamps to 100");
    check(app::gSet.aimLineColor.load() == 3, "round 1.59 settings: aim_line_color clamps to 3");
    check(app::gSet.aimLineOpacity.load() == 100,
        "round 1.59 settings: aim_line_opacity clamps to 100");
    check(app::gSet.markerSize.load() == 20, "round 1.59 settings: marker_size clamps to 20");
    check(app::gSet.markerThickness.load() == 4,
        "round 1.59 settings: marker_thickness clamps to 4");
    check(app::gSet.arrowScale.load() == 150, "round 1.59 settings: arrow_scale clamps to 150");
    check(app::gSet.menuOpacity.load() == 100, "round 1.59 settings: menu_opacity clamps to 100");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-159";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(app::gSet.fovOffsetX.load() == 0 && app::gSet.fovOffsetY.load() == 0
            && app::gSet.fovHeight.load() == 100 && app::gSet.aimEdge.load() == 100
            && app::gSet.aimLineColor.load() == 0 && app::gSet.aimLineOpacity.load() == 100
            && !app::gSet.aimLineDot.load() && app::gSet.markerSize.load() == 12
            && app::gSet.markerThickness.load() == 2 && app::gSet.arrowScale.load() == 100
            && app::gSet.arrowFilled.load() && app::gSet.radarSelf.load()
            && app::gSet.menuOpacity.load() == 100,
        "round 1.59 settings: the defaults are 0, 100 %, 12 px, 2 px and on");
    app::gSet.fovOffsetX = 80;
    app::gSet.fovOffsetY = -60;
    app::gSet.fovHeight = 130;
    app::gSet.aimEdge = 40;
    app::gSet.aimLineColor = 2;
    app::gSet.aimLineOpacity = 70;
    app::gSet.aimLineDot = true;
    app::gSet.markerSize = 16;
    app::gSet.markerThickness = 3;
    app::gSet.arrowScale = 120;
    app::gSet.arrowFilled = false;
    app::gSet.radarSelf = false;
    app::gSet.menuOpacity = 85;
    check(app::saveSettings(file), "round 1.59 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("fov_offset_x") && block["fov_offset_x"] == 80
            && block.contains("fov_offset_y") && block["fov_offset_y"] == -60
            && block.contains("fov_height") && block["fov_height"] == 130
            && block.contains("aim_edge") && block["aim_edge"] == 40
            && block.contains("aim_line_color") && block["aim_line_color"] == 2
            && block.contains("aim_line_opacity") && block["aim_line_opacity"] == 70
            && block.contains("aim_line_dot") && block["aim_line_dot"] == true
            && block.contains("marker_size") && block["marker_size"] == 16
            && block.contains("marker_thickness") && block["marker_thickness"] == 3
            && block.contains("arrow_scale") && block["arrow_scale"] == 120
            && block.contains("arrow_filled") && block["arrow_filled"] == false
            && block.contains("radar_self") && block["radar_self"] == false
            && block.contains("menu_opacity") && block["menu_opacity"] == 85,
        "round 1.59 settings: the saved file carries the thirteen keys");
    app::resetSettings();
    check(app::gSet.fovOffsetX.load() == 0 && app::gSet.fovHeight.load() == 100
            && app::gSet.aimEdge.load() == 100 && app::gSet.markerSize.load() == 12
            && app::gSet.arrowFilled.load() && app::gSet.radarSelf.load()
            && app::gSet.menuOpacity.load() == 100,
        "reset: the fov page and look extras go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.fovOffsetX.load() == 80 && app::gSet.fovOffsetY.load() == -60
            && app::gSet.fovHeight.load() == 130 && app::gSet.aimEdge.load() == 40
            && app::gSet.aimLineColor.load() == 2 && app::gSet.aimLineOpacity.load() == 70
            && app::gSet.aimLineDot.load() && app::gSet.markerSize.load() == 16
            && app::gSet.markerThickness.load() == 3 && app::gSet.arrowScale.load() == 120
            && !app::gSet.arrowFilled.load() && !app::gSet.radarSelf.load()
            && app::gSet.menuOpacity.load() == 85,
        "round 1.59 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound160Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    // Esp trail helpers.
    check(wraith::clampTrailDots(1) == 3, "trail dots: a small value clamps to 3");
    check(wraith::clampTrailDots(6) == 6, "trail dots: 6 stays 6");
    check(wraith::clampTrailDots(12) == 12, "trail dots: 12 stays 12");
    check(wraith::clampTrailDots(99) == 12, "trail dots: a big value clamps to 12");
    check(wraith::clampTrailTime(0.1f) == 0.5f, "trail time: a small value clamps to 0.5 s");
    check(wraith::clampTrailTime(1.5f) == 1.5f, "trail time: 1.5 s stays 1.5 s");
    check(wraith::clampTrailTime(9.f) == 4.f, "trail time: a big value clamps to 4 s");
    check(wraith::clampTrailTime(nan) == 1.5f, "trail time: a NaN value uses 1.5 s");
    check(wraith::trailLifeMs(1.5f) == 1500.0, "trail time: 1.5 s is 1500 ms");
    check(wraith::trailLifeMs(0.1f) == 500.0, "trail time: a bad value uses 0.5 s");
    check(wraith::clampTrailWidth(0) == 1, "trail width: zero clamps to 1 px");
    check(wraith::clampTrailWidth(2) == 2, "trail width: 2 px stays 2 px");
    check(wraith::clampTrailWidth(9) == 4, "trail width: a big value clamps to 4 px");
    check(wraith::trailAlpha(0, 6) == 30, "trail alpha: the oldest dot is dim");
    check(wraith::trailAlpha(5, 6) == 220, "trail alpha: the newest dot is bright");
    check(wraith::trailAlpha(2, 6) == 106, "trail alpha: the middle dot is half way");
    check(wraith::trailAlpha(0, 1) == 220, "trail alpha: a single dot is bright");
    check(wraith::trailAlpha(-3, 6) == 30, "trail alpha: a bad index clamps to the oldest");
    check(wraith::trailAlpha(99, 6) == 220, "trail alpha: a big index clamps to the newest");
    check(wraith::trailSampleDue(0.0, 100.0, 60.0), "trail sample: a first sample is due");
    check(!wraith::trailSampleDue(1000.0, 1030.0, 60.0), "trail sample: 30 ms is too soon");
    check(wraith::trailSampleDue(1000.0, 1060.0, 60.0), "trail sample: 60 ms is due");
    check(wraith::trailSampleDue(1000.0, 900.0, 60.0), "trail sample: a clock jump is due");
    check(wraith::trailSampleDue(std::numeric_limits<double>::quiet_NaN(), 100.0, 60.0),
        "trail sample: a NaN clock is due");

    // Move arrow helpers.
    check(wraith::clampMoveArrowLen(1) == 6, "move arrow: a small length clamps to 6 px");
    check(wraith::clampMoveArrowLen(10) == 10, "move arrow: 10 px stays 10 px");
    check(wraith::clampMoveArrowLen(99) == 20, "move arrow: a big length clamps to 20 px");
    float dx = 0.f, dy = 0.f;
    check(wraith::moveArrowDir(100.f, 100.f, 130.f, 100.f, dx, dy) && approx(dx, 1.f)
            && approx(dy, 0.f),
        "move arrow: a right move points right");
    check(wraith::moveArrowDir(100.f, 100.f, 100.f, 60.f, dx, dy) && approx(dx, 0.f)
            && approx(dy, -1.f),
        "move arrow: an up move points up");
    check(!wraith::moveArrowDir(100.f, 100.f, 100.2f, 100.f, dx, dy),
        "move arrow: a tiny move draws no arrow");
    check(!wraith::moveArrowDir(nan, 100.f, 130.f, 100.f, dx, dy),
        "move arrow: a NaN point draws no arrow");
    const esp::Rgb base{ 255, 90, 90 };
    check(wraith::moveArrowColor(0, base).r == 255, "move arrow color: 0 keeps the enemy colour");
    check(wraith::moveArrowColor(1, base).r == 235, "move arrow color: 1 is white");
    check(wraith::moveArrowColor(2, base).b == 235, "move arrow color: 2 is cyan");
    check(wraith::moveArrowColor(3, base).g == 185, "move arrow color: 3 is gold");
    check(wraith::moveArrowColor(9, base).r == 255, "move arrow color: a bad value keeps the enemy colour");
    check(std::strcmp(wraith::moveArrowColorName(0), "enemy") == 0, "move arrow color: name 0 is enemy");
    check(std::strcmp(wraith::moveArrowColorName(1), "white") == 0, "move arrow color: name 1 is white");
    check(std::strcmp(wraith::moveArrowColorName(2), "cyan") == 0, "move arrow color: name 2 is cyan");
    check(std::strcmp(wraith::moveArrowColorName(3), "gold") == 0, "move arrow color: name 3 is gold");
    check(std::strcmp(wraith::moveArrowColorName(7), "enemy") == 0, "move arrow color: a bad value names enemy");

    // Radar colour.
    check(esp::radarColor(0).r == 148 && esp::radarColor(0).g == 163 && esp::radarColor(0).b == 184,
        "radar color: 0 keeps the slate frame");
    check(esp::radarColor(1).r == 94 && esp::radarColor(1).g == 214, "radar color: 1 is teal");
    check(esp::radarColor(2).r == 245 && esp::radarColor(2).g == 185, "radar color: 2 is gold");
    check(esp::radarColor(3).r == 235 && esp::radarColor(3).g == 235, "radar color: 3 is white");
    check(esp::radarColor(4).r == 255 && esp::radarColor(4).g == 90, "radar color: 4 is red");
    check(esp::radarColor(5).r == 90 && esp::radarColor(5).g == 235, "radar color: 5 is green");
    check(esp::radarColor(9).r == 148, "radar color: a bad value keeps the slate frame");
    check(std::strcmp(esp::radarColorName(0), "slate") == 0, "radar color: name 0 is slate");
    check(std::strcmp(esp::radarColorName(1), "teal") == 0, "radar color: name 1 is teal");
    check(std::strcmp(esp::radarColorName(2), "gold") == 0, "radar color: name 2 is gold");
    check(std::strcmp(esp::radarColorName(3), "white") == 0, "radar color: name 3 is white");
    check(std::strcmp(esp::radarColorName(4), "red") == 0, "radar color: name 4 is red");
    check(std::strcmp(esp::radarColorName(5), "green") == 0, "radar color: name 5 is green");
    check(std::strcmp(esp::radarColorName(9), "slate") == 0, "radar color: a bad value names slate");

    // Config clamps, save, load and reset for the ten new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "trail_dots", 1 }, { "trail_time", 0.1 }, { "trail_width", 0 },
        { "move_arrow_len", 1 }, { "move_arrow_color", -1 }, { "radar_color", -1 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.trailDots.load() == 3, "round 1.60 settings: trail_dots clamps to 3");
    check(app::gSet.trailTime.load() == 0.5f, "round 1.60 settings: trail_time clamps to 0.5");
    check(app::gSet.trailWidth.load() == 1, "round 1.60 settings: trail_width clamps to 1");
    check(app::gSet.moveArrowLen.load() == 6, "round 1.60 settings: move_arrow_len clamps to 6");
    check(app::gSet.moveArrowColor.load() == 0, "round 1.60 settings: move_arrow_color clamps to 0");
    check(app::gSet.radarColor.load() == 0, "round 1.60 settings: radar_color clamps to 0");
    const nlohmann::json highDoc = { { "settings", {
        { "trail_dots", 99 }, { "trail_time", 9.0 }, { "trail_width", 9 },
        { "move_arrow_len", 99 }, { "move_arrow_color", 9 }, { "radar_color", 9 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.trailDots.load() == 12, "round 1.60 settings: trail_dots clamps to 12");
    check(app::gSet.trailTime.load() == 4.0f, "round 1.60 settings: trail_time clamps to 4.0");
    check(app::gSet.trailWidth.load() == 4, "round 1.60 settings: trail_width clamps to 4");
    check(app::gSet.moveArrowLen.load() == 20, "round 1.60 settings: move_arrow_len clamps to 20");
    check(app::gSet.moveArrowColor.load() == 3, "round 1.60 settings: move_arrow_color clamps to 3");
    check(app::gSet.radarColor.load() == 5, "round 1.60 settings: radar_color clamps to 5");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-160";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(!app::gSet.espTrail.load() && app::gSet.trailDots.load() == 6
            && app::gSet.trailTime.load() == 1.5f && app::gSet.trailWidth.load() == 2
            && !app::gSet.moveArrow.load() && app::gSet.moveArrowLen.load() == 10
            && app::gSet.moveArrowColor.load() == 0 && app::gSet.moveArrowMove.load()
            && app::gSet.radarColor.load() == 0 && app::gSet.radarFrame.load(),
        "round 1.60 settings: the defaults are off, 6 dots, 1.5 s, 2 px, 10 px and on");
    app::gSet.espTrail = true;
    app::gSet.trailDots = 9;
    app::gSet.trailTime = 2.5f;
    app::gSet.trailWidth = 3;
    app::gSet.moveArrow = true;
    app::gSet.moveArrowLen = 14;
    app::gSet.moveArrowColor = 2;
    app::gSet.moveArrowMove = false;
    app::gSet.radarColor = 4;
    app::gSet.radarFrame = false;
    check(app::saveSettings(file), "round 1.60 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("esp_trail") && block["esp_trail"] == true
            && block.contains("trail_dots") && block["trail_dots"] == 9
            && block.contains("trail_time") && block["trail_time"] == 2.5
            && block.contains("trail_width") && block["trail_width"] == 3
            && block.contains("move_arrow") && block["move_arrow"] == true
            && block.contains("move_arrow_len") && block["move_arrow_len"] == 14
            && block.contains("move_arrow_color") && block["move_arrow_color"] == 2
            && block.contains("move_arrow_move") && block["move_arrow_move"] == false
            && block.contains("radar_color") && block["radar_color"] == 4
            && block.contains("radar_frame") && block["radar_frame"] == false,
        "round 1.60 settings: the saved file carries the ten keys");
    app::resetSettings();
    check(!app::gSet.espTrail.load() && app::gSet.trailDots.load() == 6
            && app::gSet.trailTime.load() == 1.5f && !app::gSet.moveArrow.load()
            && app::gSet.moveArrowMove.load() && app::gSet.radarColor.load() == 0
            && app::gSet.radarFrame.load(),
        "reset: the trail page goes back to defaults");
    app::loadSettings(saved);
    check(app::gSet.espTrail.load() && app::gSet.trailDots.load() == 9
            && app::gSet.trailTime.load() == 2.5f && app::gSet.trailWidth.load() == 3
            && app::gSet.moveArrow.load() && app::gSet.moveArrowLen.load() == 14
            && app::gSet.moveArrowColor.load() == 2 && !app::gSet.moveArrowMove.load()
            && app::gSet.radarColor.load() == 4 && !app::gSet.radarFrame.load(),
        "round 1.60 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound161Settings()
{
    namespace fs = std::filesystem;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    // Aim pull helpers.
    check(approx(wraith::aimStrengthFactor(100), 1.f), "aim strength: 100 % keeps the full step");
    check(approx(wraith::aimStrengthFactor(50), 0.5f), "aim strength: 50 % halves the step");
    check(approx(wraith::aimStrengthFactor(1), 0.1f), "aim strength: a small value clamps to 10 %");
    check(approx(wraith::aimStrengthFactor(500), 1.f), "aim strength: a big value clamps to 100 %");
    check(approx(wraith::aimVerticalFactor(100), 1.f), "vertical scale: 100 % keeps the full step");
    check(approx(wraith::aimVerticalFactor(0), 0.f), "vertical scale: 0 % drops the vertical step");
    check(approx(wraith::aimVerticalFactor(200), 2.f), "vertical scale: 200 % doubles the vertical step");
    check(approx(wraith::aimVerticalFactor(-5), 0.f), "vertical scale: a small value clamps to 0 %");
    check(approx(wraith::aimVerticalFactor(900), 2.f), "vertical scale: a big value clamps to 200 %");

    // Edge curve shapes the aim edge fade.
    check(approx(wraith::aimEdgeFactor(0.5f, 0), 0.75f), "edge curve: the default stays soft");
    check(approx(wraith::aimEdgeFactor(0.5f, 0, 0), 0.75f), "edge curve: soft is the old t^2 fade");
    check(approx(wraith::aimEdgeFactor(0.5f, 0, 1), 0.5f), "edge curve: linear is an even ramp");
    check(approx(wraith::aimEdgeFactor(0.5f, 0, 2), 0.9375f), "edge curve: sharp fades late");
    check(approx(wraith::aimEdgeFactor(1.f, 50, 1), 0.5f), "edge curve: linear reaches the edge share");
    check(approx(wraith::aimEdgeFactor(1.f, 50, 2), 0.5f), "edge curve: sharp reaches the edge share");
    check(wraith::aimEdgeFactor(0.5f, 100, 2) == 1.f, "edge curve: 100 % keeps full strength");
    check(wraith::aimEdgeFactor(0.f, 0, 2) == 1.f, "edge curve: the centre keeps full strength");

    // Aim spring clamps and step.
    check(wraith::clampAimSettle(10) == 60, "aim spring: a small settle clamps to 60 ms");
    check(wraith::clampAimSettle(160) == 160, "aim spring: 160 ms stays 160 ms");
    check(wraith::clampAimSettle(900) == 600, "aim spring: a big settle clamps to 600 ms");
    check(wraith::clampAimDamping(10) == 30, "aim spring: a small damping clamps to 30 %");
    check(wraith::clampAimDamping(100) == 100, "aim spring: 100 % stays 100 %");
    check(wraith::clampAimDamping(300) == 150, "aim spring: a big damping clamps to 150 %");
    {
        float vx = 0.f, vy = 0.f;
        const wraith::AimVec bad = wraith::aimSpringStep(nan, 0.f, vx, vy, 8.f, 160, 100);
        check(bad.dx == 0.f && bad.dy == 0.f, "aim spring: a NaN error gives no step");
        const wraith::AimVec zero = wraith::aimSpringStep(100.f, 0.f, vx, vy, 0.f, 160, 100);
        check(zero.dx == 0.f, "aim spring: a zero tick gives no step");
    }
    {
        float vx = 0.f, vy = 0.f;
        const wraith::AimVec first = wraith::aimSpringStep(100.f, 0.f, vx, vy, 8.f, 160, 100);
        check(first.dx > 0.f && first.dx < 100.f, "aim spring: the first step moves toward the target");
        check(vx > 0.f, "aim spring: the speed builds toward the target");
    }
    {
        float vx = 0.f, vy = 0.f;
        float error = 100.f;
        bool overshoot = false;
        for (int i = 0; i < 200; ++i) {
            const wraith::AimVec step = wraith::aimSpringStep(error, 0.f, vx, vy, 8.f, 160, 100);
            error -= step.dx;
            if (error < -0.5f) overshoot = true;
        }
        check(!overshoot && std::fabs(error) < 2.f, "aim spring: damping 100 lands without overshoot");
    }
    {
        float vx = 0.f, vy = 0.f;
        float error = 100.f;
        bool overshoot = false;
        for (int i = 0; i < 200; ++i) {
            const wraith::AimVec step = wraith::aimSpringStep(error, 0.f, vx, vy, 8.f, 160, 30);
            error -= step.dx;
            if (error < -0.5f) overshoot = true;
        }
        check(overshoot, "aim spring: damping 30 overshoots a little");
    }
    {
        float vx = 0.f, vy = 0.f;
        const wraith::AimVec fast = wraith::aimSpringStep(100.f, 0.f, vx, vy, 8.f, 60, 100);
        vx = 0.f;
        vy = 0.f;
        const wraith::AimVec slow = wraith::aimSpringStep(100.f, 0.f, vx, vy, 8.f, 600, 100);
        check(fast.dx > slow.dx, "aim spring: a shorter settle moves faster");
    }
    {
        float vx = 5.f, vy = 5.f;
        const wraith::AimVec dz = wraith::aimSpringStep(3.f, 0.f, vx, vy, 8.f, 160, 100, 0.f, 5.f);
        check(dz.dx == 0.f && dz.dy == 0.f && vx == 0.f && vy == 0.f,
            "aim spring: the deadzone stops the move and clears the speed");
    }
    {
        float vx = 0.f, vy = 0.f;
        const wraith::AimVec capped = wraith::aimSpringStep(1000.f, 0.f, vx, vy, 8.f, 60, 100, 2.f);
        const float len = std::sqrt(capped.dx * capped.dx + capped.dy * capped.dy);
        check(len <= 2.001f, "aim spring: max step caps the step");
    }

    // Trigger react variance.
    check(wraith::triggerReactWaitMs(0, 0, 0.5f) == 0, "react var: zero stays zero");
    check(wraith::triggerReactWaitMs(120, 0, 0.5f) == 120, "react var: no variance keeps the base");
    check(wraith::triggerReactWaitMs(120, 100, 0.5f) == 170, "react var: half a roll adds half the variance");
    check(wraith::triggerReactWaitMs(120, 100, 0.f) == 120, "react var: a zero roll keeps the base");
    check(wraith::triggerReactWaitMs(120, 100, 1.f) == 220, "react var: a full roll adds the whole variance");
    check(wraith::triggerReactWaitMs(120, 100, nan) == 120, "react var: a NaN roll keeps the base");
    check(wraith::triggerReactWaitMs(900, 500, 1.f) == 700, "react var: the base and variance clamp");
    check(wraith::triggerReactWaitMs(-5, -5, 0.5f) == 0, "react var: negative values clamp to zero");

    // Trigger target names and clamps.
    check(wraith::clampTriggerTarget(-1) == 0, "trigger target: a small value clamps to aim");
    check(wraith::clampTriggerTarget(2) == 2, "trigger target: 2 stays chest");
    check(wraith::clampTriggerTarget(9) == 3, "trigger target: a big value clamps to box");
    check(std::strcmp(wraith::triggerTargetName(0), "aim") == 0, "trigger target: name 0 is aim");
    check(std::strcmp(wraith::triggerTargetName(1), "head") == 0, "trigger target: name 1 is head");
    check(std::strcmp(wraith::triggerTargetName(2), "chest") == 0, "trigger target: name 2 is chest");
    check(std::strcmp(wraith::triggerTargetName(3), "box") == 0, "trigger target: name 3 is box");
    check(std::strcmp(wraith::triggerTargetName(9), "box") == 0, "trigger target: a bad value names box");

    // Box rect: the ESP box and the trigger box share one rule.
    {
        const esp::BoxRect box = esp::boxRect(100.f, 100.f, 100.f, 150.f);
        check(approx(box.height, 110.f), "box rect: the height is 2.2 times the head to body gap");
        check(approx(box.width, 46.2f), "box rect: the width is 42 % of the height");
        check(approx(box.left, 76.9f), "box rect: the box is centred on the head");
        check(approx(box.top, 100.f), "box rect: the box starts at the head");
        const esp::BoxRect moved = esp::boxRect(100.f, 100.f, 100.f, 150.f, 100, 100, 20);
        check(approx(moved.top, 120.f), "box rect: the offset moves the box down");
        const esp::BoxRect tall = esp::boxRect(100.f, 100.f, 100.f, 150.f, 150, 100, 0);
        check(approx(tall.height, 165.f), "box rect: the height percent scales the box");
        const esp::BoxRect tiny = esp::boxRect(100.f, 100.f, 100.f, 101.f);
        check(approx(tiny.height, 12.f) && approx(tiny.width, 6.f),
            "box rect: a tiny box keeps the 12 x 6 minimum");
    }

    // Trigger pick: aim, head, chest and box targets.
    {
        const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
        const std::vector<wraith::Player> players = {
            makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
            makePlayer(2, 2, 100.f, 10.f, { 0.f, 0.f, 10.f }),
        };
        const wraith::AimPick aim = wraith::pickTriggerTarget(players, cam, 1, 5.f, 0.f, 1,
            wraith::triggerAim, wraith::aimHead);
        check(aim.found && aim.root == 2, "trigger pick: aim target hits the head at the crosshair");
        const wraith::AimPick chestAim = wraith::pickTriggerTarget(players, cam, 1, 5.f, 0.f, 1,
            wraith::triggerAim, wraith::aimBody);
        check(!chestAim.found, "trigger pick: aim target on the chest misses a 5 px radius");
        const wraith::AimPick chest = wraith::pickTriggerTarget(players, cam, 1, 5.f, 0.f, 1,
            wraith::triggerChest, wraith::aimHead);
        check(!chest.found, "trigger pick: chest target misses a 5 px radius at the head");
        const wraith::AimPick chestWide = wraith::pickTriggerTarget(players, cam, 1, 100.f, 0.f, 1,
            wraith::triggerChest, wraith::aimHead);
        check(chestWide.found && chestWide.root == 2, "trigger pick: chest target hits with a wide radius");
        const wraith::AimPick head = wraith::pickTriggerTarget(players, cam, 1, 5.f, 0.f, 1,
            wraith::triggerHead, wraith::aimBody);
        check(head.found && head.root == 2, "trigger pick: head target hits even when the aim point is chest");
        const wraith::AimPick box = wraith::pickTriggerTarget(players, cam, 1, 0.f, 0.f, 1,
            wraith::triggerBox, wraith::aimHead);
        check(box.found && box.root == 2, "trigger pick: box target hits inside the box");
        const wraith::AimPick mate = wraith::pickTriggerTarget(players, cam, 1, 5.f, 0.f, 2,
            wraith::triggerAim, wraith::aimHead);
        check(!mate.found, "trigger pick: a mate is skipped when a team is passed in");
        const wraith::AimPick tooFar = wraith::pickTriggerTarget(players, cam, 1, 5.f, 5.f, 1,
            wraith::triggerAim, wraith::aimHead);
        check(!tooFar.found, "trigger pick: max distance drops the far player");
        const std::vector<wraith::Player> downed = {
            makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
            makePlayer(2, 2, 100.f, 10.f, { 0.f, 0.f, 10.f }),
            makePlayer(3, 2, 0.f, 8.f, { 0.f, 0.f, 8.f }),
        };
        const wraith::AimPick dead = wraith::pickTriggerTarget(downed, cam, 1, 5.f, 0.f, 1,
            wraith::triggerAim, wraith::aimHead);
        check(dead.found && dead.root == 2, "trigger pick: a downed player is skipped when health reads");
    }
    {
        const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
        const std::vector<wraith::Player> players = {
            makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
            makePlayer(2, 2, 100.f, 10.f, { 0.6f, 0.f, 10.f }),
        };
        const wraith::AimPick tight = wraith::pickTriggerTarget(players, cam, 1, 0.f, 0.f, 1,
            wraith::triggerBox, wraith::aimHead, 0);
        check(!tight.found, "trigger pick: box target misses when the crosshair is outside the box");
        const wraith::AimPick slack = wraith::pickTriggerTarget(players, cam, 1, 0.f, 0.f, 1,
            wraith::triggerBox, wraith::aimHead, 20);
        check(slack.found && slack.root == 2, "trigger pick: box slack catches a near miss");
    }

    // Config clamps, save, load and reset for the nine new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "aim_strength", 1 }, { "aim_vertical", -5 }, { "aim_edge_curve", -1 },
        { "aim_settle", 10 }, { "aim_damping", 10 }, { "trigger_target", -1 },
        { "trigger_slack", -1 }, { "trigger_react_var", -1 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.aimStrength.load() == 10, "round 1.61 settings: aim_strength clamps to 10");
    check(app::gSet.aimVertical.load() == 0, "round 1.61 settings: aim_vertical clamps to 0");
    check(app::gSet.aimEdgeCurve.load() == 0, "round 1.61 settings: aim_edge_curve clamps to 0");
    check(app::gSet.aimSettle.load() == 60, "round 1.61 settings: aim_settle clamps to 60");
    check(app::gSet.aimDamping.load() == 30, "round 1.61 settings: aim_damping clamps to 30");
    check(app::gSet.triggerTarget.load() == 0, "round 1.61 settings: trigger_target clamps to 0");
    check(app::gSet.triggerSlack.load() == 0, "round 1.61 settings: trigger_slack clamps to 0");
    check(app::gSet.triggerReactVar.load() == 0, "round 1.61 settings: trigger_react_var clamps to 0");
    const nlohmann::json highDoc = { { "settings", {
        { "aim_strength", 999 }, { "aim_vertical", 999 }, { "aim_edge_curve", 9 },
        { "aim_settle", 9999 }, { "aim_damping", 999 }, { "trigger_target", 9 },
        { "trigger_slack", 999 }, { "trigger_react_var", 999 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.aimStrength.load() == 100, "round 1.61 settings: aim_strength clamps to 100");
    check(app::gSet.aimVertical.load() == 200, "round 1.61 settings: aim_vertical clamps to 200");
    check(app::gSet.aimEdgeCurve.load() == 2, "round 1.61 settings: aim_edge_curve clamps to 2");
    check(app::gSet.aimSettle.load() == 600, "round 1.61 settings: aim_settle clamps to 600");
    check(app::gSet.aimDamping.load() == 150, "round 1.61 settings: aim_damping clamps to 150");
    check(app::gSet.triggerTarget.load() == 3, "round 1.61 settings: trigger_target clamps to 3");
    check(app::gSet.triggerSlack.load() == 20, "round 1.61 settings: trigger_slack clamps to 20");
    check(app::gSet.triggerReactVar.load() == 200, "round 1.61 settings: trigger_react_var clamps to 200");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-161";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(app::gSet.aimStrength.load() == 100 && app::gSet.aimVertical.load() == 100
            && app::gSet.aimEdgeCurve.load() == 0 && !app::gSet.aimSpring.load()
            && app::gSet.aimSettle.load() == 160 && app::gSet.aimDamping.load() == 100
            && app::gSet.triggerTarget.load() == 0 && app::gSet.triggerSlack.load() == 0
            && app::gSet.triggerReactVar.load() == 0,
        "round 1.61 settings: the defaults are 100, 100, soft, off, 160 ms, 100, aim, 0 and 0");
    app::gSet.aimStrength = 60;
    app::gSet.aimVertical = 140;
    app::gSet.aimEdgeCurve = 2;
    app::gSet.aimSpring = true;
    app::gSet.aimSettle = 240;
    app::gSet.aimDamping = 70;
    app::gSet.triggerTarget = 3;
    app::gSet.triggerSlack = 8;
    app::gSet.triggerReactVar = 90;
    check(app::saveSettings(file), "round 1.61 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("aim_strength") && block["aim_strength"] == 60
            && block.contains("aim_vertical") && block["aim_vertical"] == 140
            && block.contains("aim_edge_curve") && block["aim_edge_curve"] == 2
            && block.contains("aim_spring") && block["aim_spring"] == true
            && block.contains("aim_settle") && block["aim_settle"] == 240
            && block.contains("aim_damping") && block["aim_damping"] == 70
            && block.contains("trigger_target") && block["trigger_target"] == 3
            && block.contains("trigger_slack") && block["trigger_slack"] == 8
            && block.contains("trigger_react_var") && block["trigger_react_var"] == 90,
        "round 1.61 settings: the saved file carries the nine keys");
    app::resetSettings();
    check(app::gSet.aimStrength.load() == 100 && app::gSet.aimVertical.load() == 100
            && app::gSet.aimEdgeCurve.load() == 0 && !app::gSet.aimSpring.load()
            && app::gSet.aimSettle.load() == 160 && app::gSet.aimDamping.load() == 100
            && app::gSet.triggerTarget.load() == 0 && app::gSet.triggerSlack.load() == 0
            && app::gSet.triggerReactVar.load() == 0,
        "reset: the feel page goes back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimStrength.load() == 60 && app::gSet.aimVertical.load() == 140
            && app::gSet.aimEdgeCurve.load() == 2 && app::gSet.aimSpring.load()
            && app::gSet.aimSettle.load() == 240 && app::gSet.aimDamping.load() == 70
            && app::gSet.triggerTarget.load() == 3 && app::gSet.triggerSlack.load() == 8
            && app::gSet.triggerReactVar.load() == 90,
        "round 1.61 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound162Settings()
{
    namespace fs = std::filesystem;

    // Per-element colour: 0 keeps the enemy colour, 1..4 pick a fixed tint.
    const esp::Rgb base{ 255, 90, 90 };
    check(esp::clampElementColor(-1) == 0, "element color: a small value clamps to enemy");
    check(esp::clampElementColor(2) == 2, "element color: 2 stays cyan");
    check(esp::clampElementColor(9) == 4, "element color: a big value clamps to pink");
    const esp::Rgb enemy = esp::elementColor(0, base);
    check(enemy.r == 255 && enemy.g == 90 && enemy.b == 90,
        "element color: 0 keeps the enemy colour");
    const esp::Rgb white = esp::elementColor(1, base);
    check(white.r == 235 && white.g == 235 && white.b == 235, "element color: 1 is white");
    const esp::Rgb cyan = esp::elementColor(2, base);
    check(cyan.r == 90 && cyan.g == 215 && cyan.b == 235, "element color: 2 is cyan");
    const esp::Rgb gold = esp::elementColor(3, base);
    check(gold.r == 245 && gold.g == 185 && gold.b == 66, "element color: 3 is gold");
    const esp::Rgb pink = esp::elementColor(4, base);
    check(pink.r == 255 && pink.g == 120 && pink.b == 190, "element color: 4 is pink");
    check(std::strcmp(esp::elementColorName(0), "enemy") == 0, "element color: name 0 is enemy");
    check(std::strcmp(esp::elementColorName(1), "white") == 0, "element color: name 1 is white");
    check(std::strcmp(esp::elementColorName(2), "cyan") == 0, "element color: name 2 is cyan");
    check(std::strcmp(esp::elementColorName(3), "gold") == 0, "element color: name 3 is gold");
    check(std::strcmp(esp::elementColorName(4), "pink") == 0, "element color: name 4 is pink");
    check(std::strcmp(esp::elementColorName(9), "pink") == 0,
        "element color: a bad value names pink");

    // Rgb speed scales the rainbow turn of the enemy colour.
    check(esp::clampRgbSpeed(1) == 10, "rgb speed: a small value clamps to 10 %");
    check(esp::clampRgbSpeed(100) == 100, "rgb speed: 100 % stays 100 %");
    check(esp::clampRgbSpeed(999) == 400, "rgb speed: a big value clamps to 400 %");
    check(approx(esp::rgbSpeedFactor(100), 1.f), "rgb speed: 100 % keeps the old turn");
    check(approx(esp::rgbSpeedFactor(200), 2.f), "rgb speed: 200 % turns twice as fast");
    check(approx(esp::rgbSpeedFactor(50), 0.5f), "rgb speed: 50 % turns half as fast");
    {
        const esp::Rgb slow = esp::enemyColor(5, 1, 1.f, 100);
        const esp::Rgb fast = esp::enemyColor(5, 1, 1.f, 200);
        const esp::Rgb same = esp::enemyColor(5, 1, 1.f, 100);
        check(slow.r == same.r && slow.g == same.g && slow.b == same.b,
            "rgb speed: the same speed gives the same colour");
        check(fast.r != slow.r || fast.g != slow.g || fast.b != slow.b,
            "rgb speed: a faster speed turns the colour sooner");
        const esp::Rgb fixed = esp::enemyColor(1, 1, 1.f, 400);
        check(fixed.r == 255 && fixed.g == 90 && fixed.b == 90,
            "rgb speed: a fixed colour ignores the speed");
    }

    // Aim spring with a scaled error: strength 50 pulls softer and still lands
    // without overshoot, so the spring speed matches the real mouse step.
    {
        float vx = 0.f, vy = 0.f;
        float error = 100.f;
        bool overshoot = false;
        for (int i = 0; i < 400; ++i) {
            const wraith::AimVec step = wraith::aimSpringStep(error * 0.5f, 0.f, vx, vy,
                8.f, 160, 100);
            error -= step.dx;
            if (error < -0.5f) overshoot = true;
        }
        check(!overshoot && std::fabs(error) < 2.f,
            "aim spring: strength 50 lands clean without overshoot");
    }
    {
        float vx = 0.f, vy = 0.f;
        const wraith::AimVec full = wraith::aimSpringStep(100.f, 0.f, vx, vy, 8.f, 160, 100);
        vx = 0.f;
        vy = 0.f;
        const wraith::AimVec half = wraith::aimSpringStep(100.f * 0.5f, 0.f, vx, vy,
            8.f, 160, 100);
        check(half.dx < full.dx && half.dx > 0.f,
            "aim spring: strength 50 takes a smaller first step");
    }
    {
        float vx = 0.f, vy = 0.f;
        const wraith::AimVec flat = wraith::aimSpringStep(100.f, 100.f * 0.f, vx, vy,
            8.f, 160, 100);
        check(flat.dy == 0.f && flat.dx > 0.f,
            "aim spring: vertical scale 0 drops the vertical step");
    }

    // Config clamps, save, load and reset for the ten new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "box_color", -1 }, { "snapline_color", -1 }, { "text_color", -1 },
        { "head_color", -1 }, { "radar_dot_color", -1 }, { "offscreen_color", -1 },
        { "trail_color", -1 }, { "compass_color", -1 }, { "rgb_speed", 1 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.boxColor.load() == 0, "round 1.62 settings: box_color clamps to 0");
    check(app::gSet.snaplineColor.load() == 0, "round 1.62 settings: snapline_color clamps to 0");
    check(app::gSet.textColor.load() == 0, "round 1.62 settings: text_color clamps to 0");
    check(app::gSet.headColor.load() == 0, "round 1.62 settings: head_color clamps to 0");
    check(app::gSet.radarDotColor.load() == 0, "round 1.62 settings: radar_dot_color clamps to 0");
    check(app::gSet.offscreenColor.load() == 0, "round 1.62 settings: offscreen_color clamps to 0");
    check(app::gSet.trailColor.load() == 0, "round 1.62 settings: trail_color clamps to 0");
    check(app::gSet.compassColor.load() == 0, "round 1.62 settings: compass_color clamps to 0");
    check(app::gSet.rgbSpeed.load() == 10, "round 1.62 settings: rgb_speed clamps to 10");
    const nlohmann::json highDoc = { { "settings", {
        { "box_color", 9 }, { "snapline_color", 9 }, { "text_color", 9 },
        { "head_color", 9 }, { "radar_dot_color", 9 }, { "offscreen_color", 9 },
        { "trail_color", 9 }, { "compass_color", 9 }, { "rgb_speed", 9999 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.boxColor.load() == 4, "round 1.62 settings: box_color clamps to 4");
    check(app::gSet.snaplineColor.load() == 4, "round 1.62 settings: snapline_color clamps to 4");
    check(app::gSet.textColor.load() == 4, "round 1.62 settings: text_color clamps to 4");
    check(app::gSet.headColor.load() == 4, "round 1.62 settings: head_color clamps to 4");
    check(app::gSet.radarDotColor.load() == 4, "round 1.62 settings: radar_dot_color clamps to 4");
    check(app::gSet.offscreenColor.load() == 4, "round 1.62 settings: offscreen_color clamps to 4");
    check(app::gSet.trailColor.load() == 4, "round 1.62 settings: trail_color clamps to 4");
    check(app::gSet.compassColor.load() == 4, "round 1.62 settings: compass_color clamps to 4");
    check(app::gSet.rgbSpeed.load() == 400, "round 1.62 settings: rgb_speed clamps to 400");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-162";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(app::gSet.boxColor.load() == 0 && app::gSet.snaplineColor.load() == 0
            && app::gSet.textColor.load() == 0 && app::gSet.headColor.load() == 0
            && app::gSet.radarDotColor.load() == 0 && app::gSet.offscreenColor.load() == 0
            && app::gSet.trailColor.load() == 0 && app::gSet.compassColor.load() == 0
            && app::gSet.rgbSpeed.load() == 100 && !app::gSet.triggerMark.load(),
        "round 1.62 settings: the defaults are enemy, enemy, enemy, enemy, enemy, enemy, enemy, enemy, 100 and off");
    app::gSet.boxColor = 2;
    app::gSet.snaplineColor = 3;
    app::gSet.textColor = 4;
    app::gSet.headColor = 1;
    app::gSet.radarDotColor = 2;
    app::gSet.offscreenColor = 3;
    app::gSet.trailColor = 4;
    app::gSet.compassColor = 1;
    app::gSet.rgbSpeed = 250;
    app::gSet.triggerMark = true;
    check(app::saveSettings(file), "round 1.62 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("box_color") && block["box_color"] == 2
            && block.contains("snapline_color") && block["snapline_color"] == 3
            && block.contains("text_color") && block["text_color"] == 4
            && block.contains("head_color") && block["head_color"] == 1
            && block.contains("radar_dot_color") && block["radar_dot_color"] == 2
            && block.contains("offscreen_color") && block["offscreen_color"] == 3
            && block.contains("trail_color") && block["trail_color"] == 4
            && block.contains("compass_color") && block["compass_color"] == 1
            && block.contains("rgb_speed") && block["rgb_speed"] == 250
            && block.contains("trigger_mark") && block["trigger_mark"] == true,
        "round 1.62 settings: the saved file carries the ten keys");
    app::resetSettings();
    check(app::gSet.boxColor.load() == 0 && app::gSet.snaplineColor.load() == 0
            && app::gSet.textColor.load() == 0 && app::gSet.headColor.load() == 0
            && app::gSet.radarDotColor.load() == 0 && app::gSet.offscreenColor.load() == 0
            && app::gSet.trailColor.load() == 0 && app::gSet.compassColor.load() == 0
            && app::gSet.rgbSpeed.load() == 100 && !app::gSet.triggerMark.load(),
        "reset: the colors page goes back to defaults");
    app::loadSettings(saved);
    check(app::gSet.boxColor.load() == 2 && app::gSet.snaplineColor.load() == 3
            && app::gSet.textColor.load() == 4 && app::gSet.headColor.load() == 1
            && app::gSet.radarDotColor.load() == 2 && app::gSet.offscreenColor.load() == 3
            && app::gSet.trailColor.load() == 4 && app::gSet.compassColor.load() == 1
            && app::gSet.rgbSpeed.load() == 250 && app::gSet.triggerMark.load(),
        "round 1.62 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound163Settings()
{
    namespace fs = std::filesystem;

    // Target filter helpers: clamps, names and the pass rule.
    check(wraith::clampHealthFilter(-1) == 0, "health filter: a small value clamps to off");
    check(wraith::clampHealthFilter(1) == 1, "health filter: 1 stays low");
    check(wraith::clampHealthFilter(9) == 2, "health filter: a big value clamps to high");
    check(wraith::clampFilterHealth(0) == 1, "filter health: 0 clamps to 1 %");
    check(wraith::clampFilterHealth(50) == 50, "filter health: 50 stays 50 %");
    check(wraith::clampFilterHealth(999) == 100, "filter health: 999 clamps to 100 %");
    check(std::strcmp(wraith::healthFilterName(0), "off") == 0, "health filter: name 0 is off");
    check(std::strcmp(wraith::healthFilterName(1), "low") == 0, "health filter: name 1 is low");
    check(std::strcmp(wraith::healthFilterName(2), "high") == 0, "health filter: name 2 is high");
    check(std::strcmp(wraith::healthFilterName(9), "high") == 0,
        "health filter: a bad value names high");

    const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
    const std::vector<wraith::Player> players = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(2, 2, 80.f, 30.f, { 2.f, 0.f, 10.f }),
        makePlayer(3, 2, 20.f, 10.f, { 6.f, 0.f, 10.f }),
        makePlayer(4, 1, 100.f, 5.f, { 0.f, 0.f, 8.f }),
        makePlayer(5, 2, 0.f, 3.f, { 0.f, 0.f, 9.f }),
    };
    const int myTeam = 1;

    // Pass rule: downed, min distance and health band.
    wraith::TargetFilter filter{};
    check(wraith::targetPassesFilter(players[1], true, filter),
        "target filter: an enemy passes the default filter");
    check(!wraith::targetPassesFilter(players[4], true, filter),
        "target filter: a downed enemy is skipped by default");
    filter.focusDowned = true;
    check(wraith::targetPassesFilter(players[4], true, filter),
        "target filter: focus downed lets a downed enemy pass");
    filter = wraith::TargetFilter{};
    filter.minDistance = 15.f;
    check(!wraith::targetPassesFilter(players[2], true, filter),
        "target filter: min distance drops a close enemy");
    check(wraith::targetPassesFilter(players[1], true, filter),
        "target filter: min distance keeps a far enemy");
    filter = wraith::TargetFilter{};
    filter.healthFilter = 1;
    filter.filterHealth = 50;
    check(wraith::targetPassesFilter(players[2], true, filter),
        "target filter: low health keeps a weak enemy");
    check(!wraith::targetPassesFilter(players[1], true, filter),
        "target filter: low health drops a healthy enemy");
    filter.healthFilter = 2;
    check(wraith::targetPassesFilter(players[1], true, filter),
        "target filter: high health keeps a healthy enemy");
    check(!wraith::targetPassesFilter(players[2], true, filter),
        "target filter: high health drops a weak enemy");
    filter = wraith::TargetFilter{};
    filter.healthFilter = 1;
    filter.filterHealth = 50;
    check(wraith::targetPassesFilter(players[4], false, filter),
        "target filter: unknown health passes the health filter");

    // Aim pick with filters.
    const wraith::AimPick plain = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, myTeam,
        wraith::aimCrosshair);
    check(plain.found && plain.root == 2, "aim pick filter: the default filter keeps the old pick");
    wraith::TargetFilter farFilter{};
    farFilter.minDistance = 15.f;
    const wraith::AimPick farPick = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, myTeam,
        wraith::aimCrosshair, wraith::aimHead, 0, false, 0.f, 0.f, 100, farFilter);
    check(farPick.found && farPick.root == 2, "aim pick filter: min distance skips the close enemy");
    wraith::TargetFilter weakFilter{};
    weakFilter.healthFilter = 1;
    weakFilter.filterHealth = 50;
    const wraith::AimPick weakPick = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, myTeam,
        wraith::aimCrosshair, wraith::aimHead, 0, false, 0.f, 0.f, 100, weakFilter);
    check(weakPick.found && weakPick.root == 3, "aim pick filter: low health picks the weak enemy");
    wraith::TargetFilter strongFilter{};
    strongFilter.healthFilter = 2;
    strongFilter.filterHealth = 70;
    const wraith::AimPick strongPick = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, myTeam,
        wraith::aimCrosshair, wraith::aimHead, 0, false, 0.f, 0.f, 100, strongFilter);
    check(strongPick.found && strongPick.root == 2,
        "aim pick filter: high health picks the healthy enemy");
    wraith::TargetFilter downedFilter{};
    downedFilter.focusDowned = true;
    const wraith::AimPick downedPick = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, myTeam,
        wraith::aimNearest, wraith::aimHead, 0, false, 0.f, 0.f, 100, downedFilter);
    check(downedPick.found && downedPick.root == 5,
        "aim pick filter: focus downed picks the downed enemy");

    // Trigger pick with filters.
    const wraith::AimPick trigPlain = wraith::pickTriggerTarget(players, cam, 1, 600.f, 0.f,
        myTeam, wraith::triggerAim, wraith::aimHead, 0, 100, 100, 0);
    check(trigPlain.found && trigPlain.root == 2,
        "trigger filter: the default filter keeps the old pick");
    const wraith::AimPick trigFar = wraith::pickTriggerTarget(players, cam, 1, 600.f, 0.f,
        myTeam, wraith::triggerAim, wraith::aimHead, 0, 100, 100, 0, farFilter);
    check(trigFar.found && trigFar.root == 2,
        "trigger filter: min distance skips the close enemy");
    const wraith::AimPick trigDowned = wraith::pickTriggerTarget(players, cam, 1, 600.f, 0.f,
        myTeam, wraith::triggerAim, wraith::aimHead, 0, 100, 100, 0, downedFilter);
    check(trigDowned.found && trigDowned.root == 5,
        "trigger filter: focus downed lets the trigger see the downed enemy");

    // Nearest enemy distance for the dynamic fov.
    check(approx(wraith::nearestEnemyDistance(players, 1, myTeam, false), 10.f),
        "nearest enemy: skips the mate and the downed enemy");
    check(approx(wraith::nearestEnemyDistance(players, 1, myTeam, true), 3.f),
        "nearest enemy: focus downed counts the downed enemy");
    check(approx(wraith::nearestEnemyDistance(players, 1, 0, false), 5.f),
        "nearest enemy: no team filter counts the mate");
    check(wraith::nearestEnemyDistance({}, 1, myTeam, false) == 0.f,
        "nearest enemy: an empty list gives zero");

    // Dynamic fov.
    check(wraith::clampDynamicRange(5) == 10, "dynamic fov: range clamps to 10 m");
    check(wraith::clampDynamicRange(40) == 40, "dynamic fov: range 40 stays 40 m");
    check(wraith::clampDynamicRange(999) == 200, "dynamic fov: range clamps to 200 m");
    check(wraith::clampDynamicMax(50) == 100, "dynamic fov: max clamps to 100 %");
    check(wraith::clampDynamicMax(150) == 150, "dynamic fov: max 150 stays 150 %");
    check(wraith::clampDynamicMax(999) == 300, "dynamic fov: max clamps to 300 %");
    check(approx(wraith::dynamicAimFov(10.f, false, 5.f, 40, 200), 10.f),
        "dynamic fov: off keeps the base fov");
    check(approx(wraith::dynamicAimFov(10.f, true, 0.f, 40, 200), 10.f),
        "dynamic fov: no enemy keeps the base fov");
    check(approx(wraith::dynamicAimFov(10.f, true, 40.f, 40, 200), 10.f),
        "dynamic fov: an enemy at the range keeps the base fov");
    check(approx(wraith::dynamicAimFov(10.f, true, 20.f, 40, 200), 15.f),
        "dynamic fov: half range gives half the growth");
    check(approx(wraith::dynamicAimFov(10.f, true, 5.f, 40, 200), 18.75f),
        "dynamic fov: a close enemy grows the fov");
    check(approx(wraith::dynamicAimFov(10.f, true, 5.f, 40, 100), 10.f),
        "dynamic fov: max 100 % keeps the base fov");

    // Bone cycle.
    check(wraith::boneCycleIndex(2, 0, 5000.0) == 2, "bone cycle: 0 ms keeps the picked bone");
    check(wraith::boneCycleIndex(0, 400, 0.0) == 0, "bone cycle: step 0 is head");
    check(wraith::boneCycleIndex(0, 400, 400.0) == 1, "bone cycle: step 1 is neck");
    check(wraith::boneCycleIndex(0, 400, 800.0) == 2, "bone cycle: step 2 is chest");
    check(wraith::boneCycleIndex(0, 400, 1200.0) == 0, "bone cycle: step 3 wraps to head");
    check(wraith::boneCycleIndex(2, 400, 400.0) == 0, "bone cycle: the base bone shifts the cycle");
    check(wraith::boneCycleIndex(9, 0, 100.0) == 4, "bone cycle: a bad base bone clamps to legs");

    // Config clamps, save, load and reset for the nine new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "focus_downed", false }, { "min_distance", -5 }, { "health_filter", -1 },
        { "filter_health", 0 }, { "dynamic_fov", false }, { "dynamic_range", 1 },
        { "dynamic_max", 10 }, { "deadzone_ring", false }, { "bone_cycle", -10 } } } };
    app::loadSettings(lowDoc, &report);
    check(!app::gSet.focusDowned.load(), "round 1.63 settings: focus_downed stays off");
    check(app::gSet.minDistance.load() == 0, "round 1.63 settings: min_distance clamps to 0");
    check(app::gSet.healthFilter.load() == 0, "round 1.63 settings: health_filter clamps to 0");
    check(app::gSet.filterHealth.load() == 1, "round 1.63 settings: filter_health clamps to 1");
    check(!app::gSet.dynamicFov.load(), "round 1.63 settings: dynamic_fov stays off");
    check(app::gSet.dynamicRange.load() == 10, "round 1.63 settings: dynamic_range clamps to 10");
    check(app::gSet.dynamicMax.load() == 100, "round 1.63 settings: dynamic_max clamps to 100");
    check(!app::gSet.deadzoneRing.load(), "round 1.63 settings: deadzone_ring stays off");
    check(app::gSet.boneCycle.load() == 0, "round 1.63 settings: bone_cycle clamps to 0");
    const nlohmann::json highDoc = { { "settings", {
        { "focus_downed", true }, { "min_distance", 999 }, { "health_filter", 9 },
        { "filter_health", 999 }, { "dynamic_fov", true }, { "dynamic_range", 999 },
        { "dynamic_max", 999 }, { "deadzone_ring", true }, { "bone_cycle", 99999 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.focusDowned.load(), "round 1.63 settings: focus_downed loads on");
    check(app::gSet.minDistance.load() == 200, "round 1.63 settings: min_distance clamps to 200");
    check(app::gSet.healthFilter.load() == 2, "round 1.63 settings: health_filter clamps to 2");
    check(app::gSet.filterHealth.load() == 100, "round 1.63 settings: filter_health clamps to 100");
    check(app::gSet.dynamicFov.load(), "round 1.63 settings: dynamic_fov loads on");
    check(app::gSet.dynamicRange.load() == 200, "round 1.63 settings: dynamic_range clamps to 200");
    check(app::gSet.dynamicMax.load() == 300, "round 1.63 settings: dynamic_max clamps to 300");
    check(app::gSet.deadzoneRing.load(), "round 1.63 settings: deadzone_ring loads on");
    check(app::gSet.boneCycle.load() == 2000, "round 1.63 settings: bone_cycle clamps to 2000");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-163";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(!app::gSet.focusDowned.load() && app::gSet.minDistance.load() == 0
            && app::gSet.healthFilter.load() == 0 && app::gSet.filterHealth.load() == 50
            && !app::gSet.dynamicFov.load() && app::gSet.dynamicRange.load() == 40
            && app::gSet.dynamicMax.load() == 150 && !app::gSet.deadzoneRing.load()
            && app::gSet.boneCycle.load() == 0,
        "round 1.63 settings: the defaults are off, 0, off, 50, off, 40, 150, off and 0");
    app::gSet.focusDowned = true;
    app::gSet.minDistance = 15;
    app::gSet.healthFilter = 1;
    app::gSet.filterHealth = 60;
    app::gSet.dynamicFov = true;
    app::gSet.dynamicRange = 60;
    app::gSet.dynamicMax = 200;
    app::gSet.deadzoneRing = true;
    app::gSet.boneCycle = 400;
    check(app::saveSettings(file), "round 1.63 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("focus_downed") && block["focus_downed"] == true
            && block.contains("min_distance") && block["min_distance"] == 15
            && block.contains("health_filter") && block["health_filter"] == 1
            && block.contains("filter_health") && block["filter_health"] == 60
            && block.contains("dynamic_fov") && block["dynamic_fov"] == true
            && block.contains("dynamic_range") && block["dynamic_range"] == 60
            && block.contains("dynamic_max") && block["dynamic_max"] == 200
            && block.contains("deadzone_ring") && block["deadzone_ring"] == true
            && block.contains("bone_cycle") && block["bone_cycle"] == 400,
        "round 1.63 settings: the saved file carries the nine keys");
    app::resetSettings();
    check(!app::gSet.focusDowned.load() && app::gSet.minDistance.load() == 0
            && app::gSet.healthFilter.load() == 0 && app::gSet.filterHealth.load() == 50
            && !app::gSet.dynamicFov.load() && app::gSet.dynamicRange.load() == 40
            && app::gSet.dynamicMax.load() == 150 && !app::gSet.deadzoneRing.load()
            && app::gSet.boneCycle.load() == 0,
        "reset: the filters page goes back to defaults");
    app::loadSettings(saved);
    check(app::gSet.focusDowned.load() && app::gSet.minDistance.load() == 15
            && app::gSet.healthFilter.load() == 1 && app::gSet.filterHealth.load() == 60
            && app::gSet.dynamicFov.load() && app::gSet.dynamicRange.load() == 60
            && app::gSet.dynamicMax.load() == 200 && app::gSet.deadzoneRing.load()
            && app::gSet.boneCycle.load() == 400,
        "round 1.63 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound164Settings()
{
    namespace fs = std::filesystem;

    // Ease curve: off, in, out and in-out reshape the step share.
    check(approx(wraith::easeFactor(0, 0.5f), 0.5f), "ease curve: off keeps the share");
    check(approx(wraith::easeFactor(1, 0.5f), 0.25f), "ease curve: in is slow at the start");
    check(approx(wraith::easeFactor(2, 0.5f), 0.75f), "ease curve: out is fast at the start");
    check(approx(wraith::easeFactor(3, 0.25f), 0.125f), "ease curve: in-out is slow at the start");
    check(approx(wraith::easeFactor(3, 0.75f), 0.875f), "ease curve: in-out is slow at the end");
    check(approx(wraith::easeFactor(9, 0.5f), 0.5f), "ease curve: a bad value keeps the share");
    check(approx(wraith::easeFactor(1, -1.f), 0.f), "ease curve: a small share clamps to 0");
    check(approx(wraith::easeFactor(1, 2.f), 1.f), "ease curve: a big share clamps to 1");
    check(approx(wraith::easeFactor(0, 1.f), 1.f), "ease curve: a full share stays 1");

    // The smooth step uses the ease curve and still clamps to max step.
    check(approx(wraith::aimStepPixels(100.f, 0.f, 2.f, 2.f, 0.f, 0.f, 0, 0).dx, 50.f),
        "aim step ease: off keeps the linear step");
    check(approx(wraith::aimStepPixels(100.f, 0.f, 2.f, 2.f, 0.f, 0.f, 0, 1).dx, 25.f),
        "aim step ease: in takes a smaller first step");
    check(approx(wraith::aimStepPixels(100.f, 0.f, 2.f, 2.f, 0.f, 0.f, 0, 2).dx, 75.f),
        "aim step ease: out takes a bigger first step");
    check(approx(wraith::aimStepPixels(100.f, 0.f, 2.f, 2.f, 0.f, 0.f, 0, 3).dx, 50.f),
        "aim step ease: in-out keeps the middle share");
    check(approx(wraith::aimStepPixels(100.f, 0.f, 1.f, 1.f, 10.f, 0.f, 0, 1).dx, 10.f),
        "aim step ease: max step still clamps the step");

    // Precision fov: the key shrinks the fov and never grows it.
    check(wraith::clampPrecisionFov(5) == 10, "precision fov: a small value clamps to 10 px");
    check(wraith::clampPrecisionFov(120) == 120, "precision fov: 120 stays 120 px");
    check(wraith::clampPrecisionFov(999) == 600, "precision fov: a big value clamps to 600 px");
    check(approx(wraith::precisionAimFov(120.f, false, 80), 120.f),
        "precision fov: the key up keeps the fov");
    check(approx(wraith::precisionAimFov(120.f, true, 80), 80.f),
        "precision fov: the key down shrinks the fov");
    check(approx(wraith::precisionAimFov(60.f, true, 80), 60.f),
        "precision fov: the key never grows the fov");
    check(approx(wraith::precisionAimFov(120.f, true, 5), 10.f),
        "precision fov: a bad precision value clamps to 10 px");

    // Effective fov: scale, dynamic growth and precision shrink in one place.
    check(approx(wraith::effectiveAimFov(120.f, 60.f, false, false, 0.f, 40, 150, false, 80), 120.f),
        "effective fov: plain keeps the base fov");
    check(approx(wraith::effectiveAimFov(120.f, 60.f, false, true, 20.f, 40, 200, false, 80), 180.f),
        "effective fov: dynamic growth at half range");
    check(approx(wraith::effectiveAimFov(120.f, 60.f, false, true, 20.f, 40, 200, true, 80), 80.f),
        "effective fov: the precision key wins over the growth");
    const float scaled = 120.f * std::tan(45.f * 3.14159265f / 180.f)
        / std::tan(30.f * 3.14159265f / 180.f);
    check(approx(wraith::effectiveAimFov(120.f, 90.f, true, false, 0.f, 40, 150, false, 80), scaled),
        "effective fov: the camera scale follows the camera fov");

    // Bone blend: 0 jumps at once, a time blends from 0 to 1.
    check(approx(wraith::boneBlendT(0.0, 0), 1.f), "bone blend: 0 ms jumps at once");
    check(approx(wraith::boneBlendT(0.0, 200), 0.f), "bone blend: a change starts at 0");
    check(approx(wraith::boneBlendT(100.0, 200), 0.5f), "bone blend: half the time is half way");
    check(approx(wraith::boneBlendT(300.0, 200), 1.f), "bone blend: past the time is done");
    check(approx(wraith::boneBlendT(-50.0, 200), 0.f), "bone blend: a bad time clamps to 0");
    check(approx(wraith::boneBlendT(std::nan(""), 200), 1.f), "bone blend: a NaN time counts as done");

    // Close lock: an enemy inside the distance is picked outside the fov.
    const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
    const std::vector<wraith::Player> players = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(2, 2, 100.f, 30.f, { 2.f, 0.f, 10.f }),
        makePlayer(3, 2, 100.f, 10.f, { 60.f, 0.f, 10.f }),
    };
    const wraith::AimPick plain = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimNearest);
    check(plain.found && plain.root == 2, "close lock: off keeps the fov rule");
    const wraith::AimPick locked = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimNearest, wraith::aimHead, 0, false, 0.f, 0.f, 100,
        wraith::TargetFilter{}, 15.f);
    check(locked.found && locked.root == 3, "close lock: a close enemy outside the fov is picked");
    const wraith::AimPick farLock = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimNearest, wraith::aimHead, 0, false, 0.f, 0.f, 100,
        wraith::TargetFilter{}, 5.f);
    check(farLock.found && farLock.root == 2, "close lock: a short distance keeps the fov rule");
    wraith::StickyTarget sticky{};
    const wraith::AimPick stickyLock = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f,
        1, wraith::aimNearest, wraith::aimHead, sticky, 1000.0, 300, 100, 100, false,
        0.f, 0.f, 100, wraith::TargetFilter{}, 15.f);
    check(stickyLock.found && stickyLock.root == 3, "close lock: the sticky pick uses the close lock");

    // Config clamps, save, load and reset for the six new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "aim_ease", -1 }, { "bone_blend", -5 }, { "precision_key", -1 },
        { "precision_fov", 1 }, { "close_lock", -1 }, { "aim_key2", -1 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.aimEase.load() == 0, "round 1.64 settings: aim_ease clamps to 0");
    check(app::gSet.boneBlend.load() == 0, "round 1.64 settings: bone_blend clamps to 0");
    check(app::gSet.precisionKey.load() == 0, "round 1.64 settings: precision_key clamps to 0");
    check(app::gSet.precisionFov.load() == 10, "round 1.64 settings: precision_fov clamps to 10");
    check(app::gSet.closeLock.load() == 0, "round 1.64 settings: close_lock clamps to 0");
    check(app::gSet.aimKey2.load() == 0, "round 1.64 settings: aim_key2 clamps to 0");
    const nlohmann::json highDoc = { { "settings", {
        { "aim_ease", 9 }, { "bone_blend", 999 }, { "precision_key", 999 },
        { "precision_fov", 999 }, { "close_lock", 999 }, { "aim_key2", 999 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.aimEase.load() == 3, "round 1.64 settings: aim_ease clamps to 3");
    check(app::gSet.boneBlend.load() == 300, "round 1.64 settings: bone_blend clamps to 300");
    check(app::gSet.precisionKey.load() == 255, "round 1.64 settings: precision_key clamps to 255");
    check(app::gSet.precisionFov.load() == 600, "round 1.64 settings: precision_fov clamps to 600");
    check(app::gSet.closeLock.load() == 50, "round 1.64 settings: close_lock clamps to 50");
    check(app::gSet.aimKey2.load() == 255, "round 1.64 settings: aim_key2 clamps to 255");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-164";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(app::gSet.aimEase.load() == 0 && app::gSet.boneBlend.load() == 0
            && app::gSet.precisionKey.load() == 0 && app::gSet.precisionFov.load() == 120
            && app::gSet.closeLock.load() == 0 && app::gSet.aimKey2.load() == 0,
        "round 1.64 settings: the defaults are 0, 0, 0, 120, 0 and 0");
    app::gSet.aimEase = 2;
    app::gSet.boneBlend = 150;
    app::gSet.precisionKey = 5;
    app::gSet.precisionFov = 80;
    app::gSet.closeLock = 12;
    app::gSet.aimKey2 = 160;
    check(app::saveSettings(file), "round 1.64 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("aim_ease") && block["aim_ease"] == 2
            && block.contains("bone_blend") && block["bone_blend"] == 150
            && block.contains("precision_key") && block["precision_key"] == 5
            && block.contains("precision_fov") && block["precision_fov"] == 80
            && block.contains("close_lock") && block["close_lock"] == 12
            && block.contains("aim_key2") && block["aim_key2"] == 160,
        "round 1.64 settings: the saved file carries the six keys");
    app::resetSettings();
    check(app::gSet.aimEase.load() == 0 && app::gSet.boneBlend.load() == 0
            && app::gSet.precisionKey.load() == 0 && app::gSet.precisionFov.load() == 120
            && app::gSet.closeLock.load() == 0 && app::gSet.aimKey2.load() == 0,
        "reset: the human page goes back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimEase.load() == 2 && app::gSet.boneBlend.load() == 150
            && app::gSet.precisionKey.load() == 5 && app::gSet.precisionFov.load() == 80
            && app::gSet.closeLock.load() == 12 && app::gSet.aimKey2.load() == 160,
        "round 1.64 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);

    // Key report: the second aim key and the precision key join the check.
    const std::string aim2 = app::keyConflictReport(app::key::insert, app::key::mouseRight,
        app::key::mouse5, 0, 0, 0, 0, 0, 0, 0, 0, 0, app::key::mouseRight, 0);
    check(aim2.find("aim_key and aim_key2") != std::string::npos,
        "key report: aim key 2 on the aim key is named");
    const std::string prec = app::keyConflictReport(app::key::insert, app::key::mouseRight,
        app::key::mouse5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, app::key::mouseRight);
    check(prec.find("aim_key and precision_key") != std::string::npos,
        "key report: the precision key on the aim key is named");
    const std::string clean = app::keyConflictReport(app::key::insert, app::key::mouseRight,
        app::key::mouse5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    check(clean.empty(), "key report: different keys report no pair");
}

void testRound165Settings()
{
    namespace fs = std::filesystem;

    // Aim once: the aim stops after it reaches the target.
    check(!wraith::aimOnceReached(10.f, 0.f), "aim once: a far target is not reached");
    check(wraith::aimOnceReached(1.5f, 0.f), "aim once: 1.5 px counts as reached");
    check(wraith::aimOnceReached(4.f, 6.f), "aim once: the deadzone sets the reach");
    check(!wraith::aimOnceReached(7.f, 6.f), "aim once: past the deadzone is not reached");
    check(!wraith::aimOnceReached(std::nanf(""), 6.f), "aim once: a NaN error is not reached");
    check(!wraith::aimOnceBlocks(false, true), "aim once: off never blocks");
    check(!wraith::aimOnceBlocks(true, false), "aim once: a fresh press does not block");
    check(wraith::aimOnceBlocks(true, true), "aim once: a done pull blocks");

    // Loss grace: the lock survives a short drop.
    check(wraith::clampLossGrace(-5) == 0, "loss grace: a negative value clamps to 0");
    check(wraith::clampLossGrace(5000) == 1000, "loss grace: a big value clamps to 1000");
    check(!wraith::lossGraceActive(0, 1000.0, 900.0), "loss grace: 0 turns the grace off");
    check(wraith::lossGraceActive(300, 1000.0, 900.0), "loss grace: inside the grace is active");
    check(!wraith::lossGraceActive(300, 1300.0, 900.0), "loss grace: past the grace is off");
    check(!wraith::lossGraceActive(300, 1000.0, 0.0), "loss grace: no lost time is off");
    check(!wraith::lossGraceActive(300, 800.0, 900.0),
        "loss grace: a clock before the loss is off");

    // Max speed: the step is capped in pixels per second.
    check(wraith::clampAimSpeed(-1) == 0, "max speed: a negative value clamps to 0");
    check(wraith::clampAimSpeed(5000) == 2000, "max speed: a big value clamps to 2000");
    check(approx(wraith::aimSpeedCap(100.f, 0.f, 0, 10.0).dx, 100.f),
        "max speed: 0 keeps the step");
    check(approx(wraith::aimSpeedCap(100.f, 0.f, 500, 10.0).dx, 5.f),
        "max speed: 500 px/s over 10 ms caps to 5 px");
    check(approx(wraith::aimSpeedCap(30.f, 40.f, 1000, 10.0).dx, 6.f)
            && approx(wraith::aimSpeedCap(30.f, 40.f, 1000, 10.0).dy, 8.f),
        "max speed: the cap keeps the step direction");
    check(approx(wraith::aimSpeedCap(2.f, 0.f, 1000, 10.0).dx, 2.f),
        "max speed: a small step stays under the cap");
    check(approx(wraith::aimSpeedCap(100.f, 0.f, 500, 0.0).dx, 100.f),
        "max speed: a zero tick keeps the step");

    // Aim time: the aim corrects for a while after the key goes down.
    check(wraith::clampAimTime(-1) == 0, "aim time: a negative value clamps to 0");
    check(wraith::clampAimTime(9000) == 2000, "aim time: a big value clamps to 2000");
    check(wraith::aimTimeReady(5000.0, 0), "aim time: 0 keeps the whole press");
    check(wraith::aimTimeReady(400.0, 500), "aim time: inside the limit is ready");
    check(!wraith::aimTimeReady(600.0, 500), "aim time: past the limit stops");

    // Mouse blend: the aim only corrects while the hand moves the mouse.
    check(wraith::mouseBlendReady(false, 1000.0, 0.0), "mouse blend: off is always ready");
    check(!wraith::mouseBlendReady(true, 1000.0, 0.0), "mouse blend: no move is not ready");
    check(wraith::mouseBlendReady(true, 1000.0, 950.0), "mouse blend: a recent move is ready");
    check(!wraith::mouseBlendReady(true, 1000.0, 700.0), "mouse blend: an old move is not ready");
    check(!wraith::mouseBlendReady(true, 900.0, 950.0),
        "mouse blend: a clock before the move is not ready");

    // Active corner: 0..3.
    check(wraith::clampActiveCorner(-2) == 0, "active corner: a negative value clamps to 0");
    check(wraith::clampActiveCorner(9) == 3, "active corner: a big value clamps to 3");

    // Combined priority: screen distance times world distance.
    check(approx(wraith::aimCombinedScore(100.f, 10.f), 1000.f),
        "combined score: screen times distance");
    check(approx(wraith::aimCombinedScore(100.f, 0.f), 100.f),
        "combined score: a missing distance keeps the screen distance");
    const wraith::Camera cam = makeCamera(0.f, 0.f, 1920, 1080);
    const std::vector<wraith::Player> players = {
        makePlayer(1, 1, 100.f, 0.f, { 0.f, 0.f, 0.f }),
        makePlayer(2, 2, 100.f, 30.f, { 2.f, 0.f, 10.f }),
        makePlayer(3, 2, 100.f, 5.f, { 4.f, 0.f, 10.f }),
    };
    const wraith::AimPick cross = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair);
    check(cross.found && cross.root == 2,
        "combined: crosshair picks the closest to the crosshair");
    const wraith::AimPick comb = wraith::pickAimTarget(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCombined);
    check(comb.found && comb.root == 3, "combined: the close enemy off the crosshair wins");
    wraith::AimPick held{};
    held.found = true;
    held.root = 2;
    held.screenDistance = 100.f;
    held.distance = 10.f;
    wraith::AimPick fresh{};
    fresh.found = true;
    fresh.root = 3;
    fresh.screenDistance = 300.f;
    fresh.distance = 5.f;
    check(!wraith::lockKeepsHeld(wraith::aimCombined, held, fresh, 100),
        "combined lock: 100% lets the fresh target take the lock");
    check(wraith::lockKeepsHeld(wraith::aimCombined, held, fresh, 200),
        "combined lock: 200% keeps the held target");

    // onlyRoot: the sticky pick stays on one player.
    wraith::StickyTarget sticky{};
    const wraith::AimPick only = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky, 1000.0, 0, 100, 100, false,
        0.f, 0.f, 100, wraith::TargetFilter{}, 0.f, 3);
    check(only.found && only.root == 3, "only root: the sticky pick stays on the chosen player");
    const wraith::AimPick none = wraith::pickAimTargetSticky(players, cam, 1, 600.f, 0.f, 1,
        wraith::aimCrosshair, wraith::aimHead, sticky, 1000.0, 0, 100, 100, false,
        0.f, 0.f, 100, wraith::TargetFilter{}, 0.f, 99);
    check(!none.found, "only root: a missing player returns no target");

    // Active list: enabled names, capped with a more line.
    const wraith::ActiveItem items[] = {
        { "aimbot", true }, { "radar", false }, { "esp", true }, { "hud", true },
    };
    const std::vector<std::string> lines = wraith::activeListLines(items, 4);
    check(lines.size() == 3 && lines[0] == "aimbot" && lines[1] == "esp" && lines[2] == "hud",
        "active list: only the enabled names show");
    const std::vector<std::string> capped = wraith::activeListLines(items, 4, 2);
    check(capped.size() == 3 && capped[2] == "+1 more",
        "active list: a long list ends with a more line");
    const wraith::ActiveItem off[] = { { "aimbot", false }, { "esp", false } };
    check(wraith::activeListLines(off, 2).empty(), "active list: nothing on gives no lines");

    // Config clamps, save, load and reset for the nine new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "loss_grace", -5 }, { "aim_speed", -5 }, { "aim_time", -5 },
        { "active_corner", -1 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.lossGrace.load() == 0, "round 1.65 settings: loss_grace clamps to 0");
    check(app::gSet.aimSpeed.load() == 0, "round 1.65 settings: aim_speed clamps to 0");
    check(app::gSet.aimTime.load() == 0, "round 1.65 settings: aim_time clamps to 0");
    check(app::gSet.activeCorner.load() == 0, "round 1.65 settings: active_corner clamps to 0");
    const nlohmann::json highDoc = { { "settings", {
        { "loss_grace", 9999 }, { "aim_speed", 9999 }, { "aim_time", 9999 },
        { "active_corner", 9 }, { "aim_priority", 9 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.lossGrace.load() == 1000, "round 1.65 settings: loss_grace clamps to 1000");
    check(app::gSet.aimSpeed.load() == 2000, "round 1.65 settings: aim_speed clamps to 2000");
    check(app::gSet.aimTime.load() == 2000, "round 1.65 settings: aim_time clamps to 2000");
    check(app::gSet.activeCorner.load() == 3, "round 1.65 settings: active_corner clamps to 3");
    check(app::gSet.aimPriority.load() == 3, "round 1.65 settings: aim_priority clamps to 3");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-165";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(!app::gSet.aimOnce.load() && !app::gSet.lockOne.load() && !app::gSet.mouseBlend.load()
            && app::gSet.lossGrace.load() == 0 && app::gSet.aimSpeed.load() == 0
            && app::gSet.aimTime.load() == 0 && !app::gSet.hideUnfocused.load()
            && !app::gSet.activeList.load() && app::gSet.activeCorner.load() == 0,
        "round 1.65 settings: the defaults are off, 0, 0, 0, off, off and 0");
    app::gSet.aimOnce = true;
    app::gSet.lockOne = true;
    app::gSet.mouseBlend = true;
    app::gSet.lossGrace = 250;
    app::gSet.aimSpeed = 600;
    app::gSet.aimTime = 800;
    app::gSet.hideUnfocused = true;
    app::gSet.activeList = true;
    app::gSet.activeCorner = 2;
    check(app::saveSettings(file), "round 1.65 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("aim_once") && block["aim_once"] == true
            && block.contains("lock_one") && block["lock_one"] == true
            && block.contains("mouse_blend") && block["mouse_blend"] == true
            && block.contains("loss_grace") && block["loss_grace"] == 250
            && block.contains("aim_speed") && block["aim_speed"] == 600
            && block.contains("aim_time") && block["aim_time"] == 800
            && block.contains("hide_unfocused") && block["hide_unfocused"] == true
            && block.contains("active_list") && block["active_list"] == true
            && block.contains("active_corner") && block["active_corner"] == 2,
        "round 1.65 settings: the saved file carries the nine keys");
    app::resetSettings();
    check(!app::gSet.aimOnce.load() && !app::gSet.lockOne.load() && !app::gSet.mouseBlend.load()
            && app::gSet.lossGrace.load() == 0 && app::gSet.aimSpeed.load() == 0
            && app::gSet.aimTime.load() == 0 && !app::gSet.hideUnfocused.load()
            && !app::gSet.activeList.load() && app::gSet.activeCorner.load() == 0,
        "reset: the lock page goes back to defaults");
    app::loadSettings(saved);
    check(app::gSet.aimOnce.load() && app::gSet.lockOne.load() && app::gSet.mouseBlend.load()
            && app::gSet.lossGrace.load() == 250 && app::gSet.aimSpeed.load() == 600
            && app::gSet.aimTime.load() == 800 && app::gSet.hideUnfocused.load()
            && app::gSet.activeList.load() && app::gSet.activeCorner.load() == 2,
        "round 1.65 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);
}

void testRound166Settings()
{
    namespace fs = std::filesystem;

    // Recoil return: after the button goes up the mouse moves back up by the
    // pulled amount, fast at first and slow at the end.
    check(wraith::recoilReturnStep(0.f, 100, 8.f) == 0.f, "recoil return: no pull gives no step");
    check(wraith::recoilReturnStep(20.f, 0, 8.f) == 0.f, "recoil return: 0 percent gives no step");
    check(wraith::recoilReturnStep(-5.f, 100, 8.f) == 0.f,
        "recoil return: a negative pull gives no step");
    check(wraith::recoilReturnStep(std::nanf(""), 100, 8.f) == 0.f,
        "recoil return: a NaN pull gives no step");
    const float back = wraith::recoilReturnStep(20.f, 100, 8.f);
    check(back < 0.f && back > -20.f, "recoil return: the step goes up and stays under the pull");
    const float half = wraith::recoilReturnStep(20.f, 50, 8.f);
    check(half < 0.f && half > back, "recoil return: half percent returns slower");
    const float full = wraith::recoilReturnStep(20.f, 999, 8.f);
    check(std::fabs(full - back) < 0.0001f, "recoil return: percent clamps to 100");
    const float slowDt = wraith::recoilReturnStep(20.f, 100, 0.f);
    check(std::fabs(slowDt - back) < 0.0001f, "recoil return: a bad tick time uses 8 ms");
    const float longDt = wraith::recoilReturnStep(20.f, 100, 999.f);
    check(longDt < back && longDt >= -20.f, "recoil return: a long tick time caps at 40 ms");
    float pulled = 20.f;
    for (int i = 0; i < 31; ++i) pulled += wraith::recoilReturnStep(pulled, 100, 8.f);
    check(pulled >= 0.f && pulled <= 2.f, "recoil return: most of the pull is back in 250 ms");
    for (int i = 0; i < 40; ++i) pulled += wraith::recoilReturnStep(pulled, 100, 8.f);
    check(pulled >= 0.f && pulled <= 0.5f, "recoil return: the pull is back after 600 ms");

    // Aim path preview: the path starts at the error and ends at the target.
    const std::vector<wraith::AimPathPoint> straight = wraith::aimPathPreview(140.f, -60.f,
        8.f, 8.f, 0, 0, 0, 100, 100, 0.f, false, 160, 100, 0);
    check(straight.size() > 2, "aim path: the preview draws several points");
    check(straight.front().x == 140.f && straight.front().y == -60.f,
        "aim path: the first point is the start error");
    const float endLen = std::sqrt(straight.back().x * straight.back().x
        + straight.back().y * straight.back().y);
    check(endLen < 1.f, "aim path: the last point is on the target");
    const float cross = straight[3].x * -60.f - straight[3].y * 140.f;
    check(std::fabs(cross) < 0.5f, "aim path: curve 0 keeps a straight line");
    const std::vector<wraith::AimPathPoint> bent = wraith::aimPathPreview(140.f, -60.f,
        8.f, 8.f, 0, 0, 80, 100, 100, 0.f, false, 160, 100, 0);
    float bend = 0.f;
    for (size_t i = 1; i < bent.size(); ++i) {
        const float c = bent[i].x * -60.f - bent[i].y * 140.f;
        if (std::fabs(c) > bend) bend = std::fabs(c);
    }
    check(bend > 1.f, "aim path: curve bends the path away from the straight line");
    const std::vector<wraith::AimPathPoint> capped = wraith::aimPathPreview(140.f, -60.f,
        8.f, 8.f, 0, 0, 0, 100, 100, 5.f, false, 160, 100, 0);
    const float firstLen = std::sqrt((capped[1].x - capped[0].x) * (capped[1].x - capped[0].x)
        + (capped[1].y - capped[0].y) * (capped[1].y - capped[0].y));
    check(firstLen <= 5.01f && firstLen > 4.9f, "aim path: max step caps the first step");
    const std::vector<wraith::AimPathPoint> slow = wraith::aimPathPreview(140.f, -60.f,
        8.f, 8.f, 0, 0, 0, 100, 100, 0.f, false, 160, 100, 200);
    const float slowLen = std::sqrt((slow[1].x - slow[0].x) * (slow[1].x - slow[0].x)
        + (slow[1].y - slow[0].y) * (slow[1].y - slow[0].y));
    check(slowLen <= 1.61f && slowLen > 1.5f, "aim path: max speed caps the first step");
    const std::vector<wraith::AimPathPoint> soft = wraith::aimPathPreview(140.f, -60.f,
        8.f, 8.f, 0, 0, 0, 50, 100, 0.f, false, 160, 100, 0);
    check(soft[0].x - soft[1].x > 8.f && soft[0].x - soft[1].x < 9.5f,
        "aim path: strength 50 halves the first step");
    const std::vector<wraith::AimPathPoint> flat = wraith::aimPathPreview(140.f, -60.f,
        8.f, 8.f, 0, 0, 0, 100, 0, 0.f, false, 160, 100, 0);
    check(flat.back().x < 1.f && std::fabs(flat.back().y + 60.f) < 0.01f,
        "aim path: vertical 0 leaves the vertical error alone");
    const std::vector<wraith::AimPathPoint> spring = wraith::aimPathPreview(140.f, -60.f,
        8.f, 8.f, 0, 0, 0, 100, 100, 0.f, true, 160, 70, 0);
    float minX = 0.f;
    for (const wraith::AimPathPoint& pt : spring)
        if (pt.x < minX) minX = pt.x;
    check(spring.size() > 2 && minX < -1.f, "aim path: the spring overshoots with damping 70");
    const float springEnd = std::sqrt(spring.back().x * spring.back().x
        + spring.back().y * spring.back().y);
    check(springEnd < 2.f, "aim path: the spring settles on the target");
    check(wraith::aimPathPreview(std::nanf(""), 0.f, 8.f, 8.f, 0, 0, 0, 100, 100, 0.f,
        false, 160, 100, 0).empty(), "aim path: a NaN error gives no path");
    check(wraith::aimPathPreview(140.f, -60.f, 8.f, 8.f, 0, 0, 0, 100, 100, 0.f,
        false, 160, 100, 0, 1).size() == 2, "aim path: one step gives two points");

    // Active list corner: the list moves away from the event log in the same
    // corner and stays put in another corner.
    const wraith::LogPoint plain = wraith::eventLogOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f);
    const wraith::LogPoint off = wraith::activeListOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        false, 0, 100.f);
    check(off.x == plain.x && off.y == plain.y, "active list: no event log keeps the corner");
    const wraith::LogPoint top = wraith::activeListOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        true, 0, 100.f);
    check(top.x == plain.x && top.y == plain.y + 108.f,
        "active list: a top corner log pushes the list down");
    const wraith::LogPoint bottom = wraith::activeListOrigin(3, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        true, 3, 100.f);
    check(bottom.y == 1080.f - 16.f - 60.f - 108.f,
        "active list: a bottom corner log pushes the list up");
    const wraith::LogPoint other = wraith::activeListOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        true, 3, 100.f);
    check(other.y == plain.y, "active list: a log in another corner leaves the list alone");

    // Config clamps, save, load and reset for the two new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "trigger_key2", -1 }, { "recoil_return", -5 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.triggerKey2.load() == 0, "round 1.66 settings: trigger_key2 clamps to 0");
    check(app::gSet.recoilReturn.load() == 0, "round 1.66 settings: recoil_return clamps to 0");
    const nlohmann::json highDoc = { { "settings", {
        { "trigger_key2", 999 }, { "recoil_return", 999 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.triggerKey2.load() == 255, "round 1.66 settings: trigger_key2 clamps to 255");
    check(app::gSet.recoilReturn.load() == 100, "round 1.66 settings: recoil_return clamps to 100");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-166";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(app::gSet.triggerKey2.load() == 0 && app::gSet.recoilReturn.load() == 0,
        "round 1.66 settings: the defaults are 0 and 0");
    app::gSet.triggerKey2 = 161;
    app::gSet.recoilReturn = 80;
    check(app::saveSettings(file), "round 1.66 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("trigger_key2") && block["trigger_key2"] == 161
            && block.contains("recoil_return") && block["recoil_return"] == 80,
        "round 1.66 settings: the saved file carries the two keys");
    app::resetSettings();
    check(app::gSet.triggerKey2.load() == 0 && app::gSet.recoilReturn.load() == 0,
        "reset: trigger key 2 and recoil return go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.triggerKey2.load() == 161 && app::gSet.recoilReturn.load() == 80,
        "round 1.66 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);

    // Key report: trigger key 2 joins the check.
    const std::string trig2 = app::keyConflictReport(app::key::insert, app::key::mouseRight,
        app::key::mouse5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, app::key::mouse5);
    check(trig2.find("trigger_key and trigger_key2") != std::string::npos,
        "key report: trigger key 2 on the trigger key is named");
    const std::string clean = app::keyConflictReport(app::key::insert, app::key::mouseRight,
        app::key::mouse5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    check(clean.empty(), "key report: different keys report no pair");
}

void testRound167Settings()
{
    namespace fs = std::filesystem;

    // Health drop: a drop is positive, a heal or a bad read gives 0.
    check(wraith::healthDrop(100.f, 76.f) == 24.f, "health drop: 100 to 76 is 24");
    check(wraith::healthDrop(50.f, 50.f) == 0.f, "health drop: no change gives 0");
    check(wraith::healthDrop(50.f, 70.f) == 0.f, "health drop: a heal gives 0");
    check(wraith::healthDrop(0.f, 0.f) == 0.f, "health drop: a dead player gives 0");
    check(wraith::healthDrop(-1.f, 0.f) == 0.f, "health drop: a bad before read gives 0");
    check(wraith::healthDrop(100.f, -1.f) == 0.f, "health drop: a bad after read gives 0");
    check(wraith::healthDrop(std::nanf(""), 50.f) == 0.f, "health drop: a NaN read gives 0");
    check(wraith::healthDrop(200.f, 0.f) == 100.f, "health drop: the drop caps at 100");

    // Hit marker and damage number timing.
    check(wraith::hitMarkerAlpha(0.0, 220) == 255, "hit marker: the mark starts solid");
    check(wraith::hitMarkerAlpha(110.0, 220) == 255, "hit marker: the first half stays solid");
    check(wraith::hitMarkerAlpha(165.0, 220) == 128, "hit marker: the last half fades");
    check(wraith::hitMarkerAlpha(220.0, 220) == 0, "hit marker: the mark ends at its life");
    check(wraith::hitMarkerAlpha(300.0, 220) == 0, "hit marker: an old mark is gone");
    check(wraith::hitMarkerAlpha(-5.0, 220) == 255, "hit marker: a negative age reads solid");
    check(wraith::hitMarkerAlpha(10.0, 0) == 0, "hit marker: a bad life gives 0");
    check(wraith::hitMarkerAlpha(std::nan(""), 220) == 0, "hit marker: a NaN age gives 0");
    check(wraith::damageNumberAlpha(0.0, 700) == 255, "damage number: the text starts solid");
    check(wraith::damageNumberAlpha(525.0, 700) == 128, "damage number: the last half fades");
    check(wraith::damageNumberAlpha(700.0, 700) == 0, "damage number: the text ends at its life");

    // Damage number rise: starts at 0, ends at the rise, fast at first.
    check(wraith::damageNumberRise(0.0, 700) == 0.f, "damage number: the rise starts at 0");
    check(wraith::damageNumberRise(700.0, 700) == 18.f, "damage number: the rise ends at 18 px");
    check(approx(wraith::damageNumberRise(350.0, 700), 13.5f),
        "damage number: the rise is fast at first");
    check(wraith::damageNumberRise(-5.0, 700) == 0.f, "damage number: a negative age gives 0");
    check(wraith::damageNumberRise(100.0, 0) == 0.f, "damage number: a bad life gives 0");
    check(wraith::damageNumberRise(100.0, 700, -1.f) == 0.f,
        "damage number: a negative rise gives 0");
    check(wraith::damageNumberRise(std::nan(""), 700) == 0.f,
        "damage number: a NaN age gives 0");

    // Damage number text and down alert line.
    check(wraith::damageNumberText(24.f) == "24", "damage number: 24 reads 24");
    check(wraith::damageNumberText(24.6f) == "25", "damage number: 24.6 rounds to 25");
    check(wraith::damageNumberText(0.f).empty(), "damage number: 0 gives no text");
    check(wraith::damageNumberText(-3.f).empty(), "damage number: a negative drop gives no text");
    check(wraith::damageNumberText(std::nanf("")).empty(), "damage number: NaN gives no text");
    check(wraith::downAlertText(12.f) == "enemy down 12 m", "down alert: 12 m reads right");
    check(wraith::downAlertText(0.f) == "enemy down 0 m", "down alert: 0 m reads right");
    check(wraith::downAlertText(-1.f).empty(), "down alert: a negative distance gives no line");
    check(wraith::downAlertText(std::nanf("")).empty(), "down alert: NaN gives no line");

    // Damage colours and hit marker styles.
    const wraith::FeedbackColor white = wraith::damageColor(0);
    const wraith::FeedbackColor red = wraith::damageColor(1);
    const wraith::FeedbackColor green = wraith::damageColor(2);
    const wraith::FeedbackColor cyan = wraith::damageColor(3);
    const wraith::FeedbackColor gold = wraith::damageColor(4);
    check(white.r == 255 && white.g == 255 && white.b == 255, "damage color: 0 is white");
    check(red.r == 248 && red.g == 113 && red.b == 113, "damage color: 1 is red");
    check(green.r == 74 && green.g == 222 && green.b == 128, "damage color: 2 is green");
    check(cyan.r == 94 && cyan.g == 214 && cyan.b == 234, "damage color: 3 is cyan");
    check(gold.r == 245 && gold.g == 185 && gold.b == 66, "damage color: 4 is gold");
    const wraith::FeedbackColor lowColor = wraith::damageColor(-5);
    const wraith::FeedbackColor highColor = wraith::damageColor(99);
    check(lowColor.r == 255 && lowColor.g == 255 && lowColor.b == 255,
        "damage color: a low value clamps to white");
    check(highColor.r == 245 && highColor.g == 185 && highColor.b == 66,
        "damage color: a high value clamps to gold");
    check(std::string(wraith::damageColorName(0)) == "white", "damage color name: 0 is white");
    check(std::string(wraith::damageColorName(1)) == "red", "damage color name: 1 is red");
    check(std::string(wraith::damageColorName(2)) == "green", "damage color name: 2 is green");
    check(std::string(wraith::damageColorName(3)) == "cyan", "damage color name: 3 is cyan");
    check(std::string(wraith::damageColorName(4)) == "gold", "damage color name: 4 is gold");
    check(std::string(wraith::damageColorName(99)) == "gold",
        "damage color name: a high value clamps to gold");
    check(wraith::clampHitMarkerStyle(-1) == 0, "hit style: a low value clamps to x");
    check(wraith::clampHitMarkerStyle(0) == 0, "hit style: 0 is x");
    check(wraith::clampHitMarkerStyle(1) == 1, "hit style: 1 is cross");
    check(wraith::clampHitMarkerStyle(2) == 2, "hit style: 2 is ring");
    check(wraith::clampHitMarkerStyle(99) == 2, "hit style: a high value clamps to ring");
    check(std::string(wraith::hitMarkerStyleName(0)) == "x", "hit style name: 0 is x");
    check(std::string(wraith::hitMarkerStyleName(1)) == "cross", "hit style name: 1 is cross");
    check(std::string(wraith::hitMarkerStyleName(2)) == "ring", "hit style name: 2 is ring");

    // Hit marker lines: x has two diagonals, cross has a plus, ring has four
    // ticks.
    wraith::HitLine lines[4]{};
    int count = wraith::hitMarkerLines(0, 100.f, 100.f, 20.f, lines, 4);
    check(count == 2, "hit marker lines: x draws two lines");
    check(lines[0].x1 < 100.f && lines[0].y1 < 100.f && lines[0].x2 > 100.f
            && lines[0].y2 > 100.f,
        "hit marker lines: the first x line is a diagonal");
    check(lines[1].x1 < 100.f && lines[1].y1 > 100.f && lines[1].x2 > 100.f
            && lines[1].y2 < 100.f,
        "hit marker lines: the second x line is a diagonal");
    count = wraith::hitMarkerLines(1, 100.f, 100.f, 20.f, lines, 4);
    check(count == 2, "hit marker lines: cross draws two lines");
    check(lines[0].y1 == 100.f && lines[0].y2 == 100.f && lines[0].x1 == 90.f
            && lines[0].x2 == 110.f,
        "hit marker lines: the cross line is horizontal");
    check(lines[1].x1 == 100.f && lines[1].x2 == 100.f && lines[1].y1 == 90.f
            && lines[1].y2 == 110.f,
        "hit marker lines: the cross line is vertical");
    count = wraith::hitMarkerLines(2, 100.f, 100.f, 20.f, lines, 4);
    check(count == 4, "hit marker lines: ring draws four ticks");
    check(lines[0].x1 == 100.f && lines[0].x2 == 100.f && lines[0].y1 == 90.f
            && lines[0].y2 < 100.f,
        "hit marker lines: the ring tick sits at the top");
    check(wraith::hitMarkerLines(0, 100.f, 100.f, 20.f, lines, 1) == 1,
        "hit marker lines: max lines caps the count");
    check(wraith::hitMarkerLines(0, 100.f, 100.f, 0.f, lines, 4) == 0,
        "hit marker lines: a zero size draws nothing");
    check(wraith::hitMarkerLines(0, 100.f, 100.f, std::nanf(""), lines, 4) == 0,
        "hit marker lines: a NaN size draws nothing");
    check(wraith::hitMarkerLines(0, 100.f, 100.f, 20.f, nullptr, 4) == 0,
        "hit marker lines: a null buffer draws nothing");

    // Clamps for the new sliders and segments.
    check(wraith::clampHitMarkerSize(1) == 6, "hit size: a low value clamps to 6");
    check(wraith::clampHitMarkerSize(10) == 10, "hit size: 10 stays 10");
    check(wraith::clampHitMarkerSize(99) == 24, "hit size: a high value clamps to 24");
    check(wraith::clampHitMarkerTime(1) == 100, "hit time: a low value clamps to 100");
    check(wraith::clampHitMarkerTime(220) == 220, "hit time: 220 stays 220");
    check(wraith::clampHitMarkerTime(9999) == 1000, "hit time: a high value clamps to 1000");
    check(wraith::clampDamageSize(1) == 10, "damage size: a low value clamps to 10");
    check(wraith::clampDamageSize(14) == 14, "damage size: 14 stays 14");
    check(wraith::clampDamageSize(99) == 24, "damage size: a high value clamps to 24");
    check(wraith::clampDamageTime(1) == 200, "damage time: a low value clamps to 200");
    check(wraith::clampDamageTime(700) == 700, "damage time: 700 stays 700");
    check(wraith::clampDamageTime(9999) == 2000, "damage time: a high value clamps to 2000");
    check(wraith::clampSessionCorner(-1) == 0, "session corner: a low value clamps to 0");
    check(wraith::clampSessionCorner(3) == 3, "session corner: 3 stays 3");
    check(wraith::clampSessionCorner(9) == 3, "session corner: a high value clamps to 3");

    // Session panel origin: it moves away from the event log and the active
    // list in the same corner and stays put in another corner.
    const wraith::LogPoint plain = wraith::eventLogOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f);
    const wraith::LogPoint off = wraith::sessionOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        false, 0, 100.f, false, 0, 80.f);
    check(off.x == plain.x && off.y == plain.y, "session origin: no panels keeps the corner");
    const wraith::LogPoint withLog = wraith::sessionOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        true, 0, 100.f, false, 0, 80.f);
    check(withLog.x == plain.x && withLog.y == plain.y + 108.f,
        "session origin: a top corner log pushes the panel down");
    const wraith::LogPoint withList = wraith::sessionOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        false, 0, 100.f, true, 0, 80.f);
    check(withList.x == plain.x && withList.y == plain.y + 88.f,
        "session origin: a top corner list pushes the panel down");
    const wraith::LogPoint withBoth = wraith::sessionOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        true, 0, 100.f, true, 0, 80.f);
    check(withBoth.x == plain.x && withBoth.y == plain.y + 108.f + 88.f,
        "session origin: the log and the list both push the panel down");
    const wraith::LogPoint bottom = wraith::sessionOrigin(3, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        true, 3, 100.f, true, 3, 80.f);
    check(bottom.y == 1080.f - 16.f - 60.f - 108.f - 88.f,
        "session origin: a bottom corner log and list push the panel up");
    const wraith::LogPoint other = wraith::sessionOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        true, 3, 100.f, true, 3, 80.f);
    check(other.y == plain.y, "session origin: panels in another corner leave the panel alone");
    const wraith::LogPoint badHeight = wraith::sessionOrigin(0, 1920.f, 1080.f, 120.f, 60.f, 16.f,
        true, 0, -5.f, false, 0, 0.f);
    check(badHeight.y == plain.y + 8.f, "session origin: a bad height still leaves the gap");

    // Session lines.
    check(wraith::sessionDamageLine(3, 75) == "hits 3  dmg 75",
        "session line: hits and damage read right");
    check(wraith::sessionDamageLine(-1, -5) == "hits 0  dmg 0",
        "session line: negative hits and damage read 0");
    check(wraith::sessionCountLine(1, 4, 9) == "downs 1  locks 4  shots 9",
        "session line: downs, locks and shots read right");
    check(wraith::sessionCountLine(-1, -2, -3) == "downs 0  locks 0  shots 0",
        "session line: negative counts read 0");
    check(wraith::sessionClockLine(0.0) == "session 00:00", "session clock: 0 reads 00:00");
    check(wraith::sessionClockLine(83.5) == "session 01:23", "session clock: 83.5 s reads 01:23");
    check(wraith::sessionClockLine(3661.0) == "session 1:01:01",
        "session clock: an hour reads 1:01:01");
    check(wraith::sessionClockLine(-5.0) == "session 00:00",
        "session clock: a negative time reads 00:00");
    check(wraith::sessionClockLine(std::nan("")) == "session 00:00",
        "session clock: NaN reads 00:00");

    // Config clamps, save, load and reset for the eleven new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "hit_marker_style", -1 }, { "hit_marker_size", 1 }, { "hit_marker_time", 1 },
        { "damage_size", 1 }, { "damage_time", 1 }, { "damage_color", -1 },
        { "session_corner", -1 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.hitMarkerStyle.load() == 0, "round 1.67 settings: hit_marker_style clamps to 0");
    check(app::gSet.hitMarkerSize.load() == 6, "round 1.67 settings: hit_marker_size clamps to 6");
    check(app::gSet.hitMarkerTime.load() == 100,
        "round 1.67 settings: hit_marker_time clamps to 100");
    check(app::gSet.damageSize.load() == 10, "round 1.67 settings: damage_size clamps to 10");
    check(app::gSet.damageTime.load() == 200, "round 1.67 settings: damage_time clamps to 200");
    check(app::gSet.damageColor.load() == 0, "round 1.67 settings: damage_color clamps to 0");
    check(app::gSet.sessionCorner.load() == 0, "round 1.67 settings: session_corner clamps to 0");
    const nlohmann::json highDoc = { { "settings", {
        { "hit_marker_style", 9 }, { "hit_marker_size", 999 }, { "hit_marker_time", 9999 },
        { "damage_size", 999 }, { "damage_time", 9999 }, { "damage_color", 9 },
        { "session_corner", 9 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.hitMarkerStyle.load() == 2, "round 1.67 settings: hit_marker_style clamps to 2");
    check(app::gSet.hitMarkerSize.load() == 24, "round 1.67 settings: hit_marker_size clamps to 24");
    check(app::gSet.hitMarkerTime.load() == 1000,
        "round 1.67 settings: hit_marker_time clamps to 1000");
    check(app::gSet.damageSize.load() == 24, "round 1.67 settings: damage_size clamps to 24");
    check(app::gSet.damageTime.load() == 2000, "round 1.67 settings: damage_time clamps to 2000");
    check(app::gSet.damageColor.load() == 4, "round 1.67 settings: damage_color clamps to 4");
    check(app::gSet.sessionCorner.load() == 3, "round 1.67 settings: session_corner clamps to 3");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-167";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(!app::gSet.hitMarker.load() && app::gSet.hitMarkerStyle.load() == 0
            && app::gSet.hitMarkerSize.load() == 10 && app::gSet.hitMarkerTime.load() == 220
            && !app::gSet.damageNumbers.load() && app::gSet.damageSize.load() == 14
            && app::gSet.damageTime.load() == 700 && app::gSet.damageColor.load() == 0
            && !app::gSet.sessionStats.load() && app::gSet.sessionCorner.load() == 0
            && !app::gSet.downAlert.load(),
        "round 1.67 settings: the defaults are right");
    app::gSet.hitMarker = true;
    app::gSet.hitMarkerStyle = 2;
    app::gSet.hitMarkerSize = 18;
    app::gSet.hitMarkerTime = 400;
    app::gSet.damageNumbers = true;
    app::gSet.damageSize = 20;
    app::gSet.damageTime = 1200;
    app::gSet.damageColor = 3;
    app::gSet.sessionStats = true;
    app::gSet.sessionCorner = 2;
    app::gSet.downAlert = true;
    check(app::saveSettings(file), "round 1.67 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("hit_marker") && block["hit_marker"] == true
            && block.contains("hit_marker_style") && block["hit_marker_style"] == 2
            && block.contains("hit_marker_size") && block["hit_marker_size"] == 18
            && block.contains("hit_marker_time") && block["hit_marker_time"] == 400
            && block.contains("damage_numbers") && block["damage_numbers"] == true
            && block.contains("damage_size") && block["damage_size"] == 20
            && block.contains("damage_time") && block["damage_time"] == 1200
            && block.contains("damage_color") && block["damage_color"] == 3
            && block.contains("session_stats") && block["session_stats"] == true
            && block.contains("session_corner") && block["session_corner"] == 2
            && block.contains("down_alert") && block["down_alert"] == true,
        "round 1.67 settings: the saved file carries the eleven keys");
    app::resetSettings();
    check(!app::gSet.hitMarker.load() && app::gSet.hitMarkerStyle.load() == 0
            && app::gSet.hitMarkerSize.load() == 10 && app::gSet.hitMarkerTime.load() == 220
            && !app::gSet.damageNumbers.load() && app::gSet.damageSize.load() == 14
            && app::gSet.damageTime.load() == 700 && app::gSet.damageColor.load() == 0
            && !app::gSet.sessionStats.load() && app::gSet.sessionCorner.load() == 0
            && !app::gSet.downAlert.load(),
        "reset: the feedback settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.hitMarker.load() && app::gSet.hitMarkerStyle.load() == 2
            && app::gSet.hitMarkerSize.load() == 18 && app::gSet.hitMarkerTime.load() == 400
            && app::gSet.damageNumbers.load() && app::gSet.damageSize.load() == 20
            && app::gSet.damageTime.load() == 1200 && app::gSet.damageColor.load() == 3
            && app::gSet.sessionStats.load() && app::gSet.sessionCorner.load() == 2
            && app::gSet.downAlert.load(),
        "round 1.67 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);

    // The new keys are known, so a typo is still named.
    const nlohmann::json knownDoc = { { "settings", {
        { "hit_marker", false }, { "hit_marker_style", 0 }, { "hit_marker_size", 10 },
        { "hit_marker_time", 220 }, { "damage_numbers", false }, { "damage_size", 14 },
        { "damage_time", 700 }, { "damage_color", 0 }, { "session_stats", false },
        { "session_corner", 0 }, { "down_alert", false } } } };
    check(app::unknownSettingKeys(knownDoc).empty(),
        "round 1.67 settings: the eleven keys are known");
    const nlohmann::json typoDoc = { { "settings", { { "hit_markr", true } } } };
    check(app::unknownSettingKeys(typoDoc).find("hit_markr") != std::string::npos,
        "round 1.67 settings: a typo is still named");

    // Session reset clears every counter and the clock.
    app::gSessionHits = 3;
    app::gSessionDamage = 75;
    app::gSessionDowns = 1;
    app::gSessionLocks = 4;
    app::gSessionShots = 9;
    app::gSessionStart = 12.5;
    app::resetSessionStats();
    check(app::gSessionHits.load() == 0 && app::gSessionDamage.load() == 0
            && app::gSessionDowns.load() == 0 && app::gSessionLocks.load() == 0
            && app::gSessionShots.load() == 0 && app::gSessionStart.load() == 0.0,
        "session reset: every counter and the clock go back to 0");
}

void testRound168Settings()
{
    namespace fs = std::filesystem;

    // Shared feedback fade: solid for the first share of the life, then fade.
    check(wraith::feedbackAlpha(0.0, 220) == 255, "fade: the mark starts solid");
    check(wraith::feedbackAlpha(110.0, 220) == 255, "fade: half of the life stays solid");
    check(wraith::feedbackAlpha(165.0, 220) == 128, "fade: the last half fades");
    check(wraith::feedbackAlpha(220.0, 220) == 0, "fade: the mark ends at its life");
    check(wraith::feedbackAlpha(300.0, 220) == 0, "fade: an old mark is gone");
    check(wraith::feedbackAlpha(-5.0, 220) == 255, "fade: a negative age reads solid");
    check(wraith::feedbackAlpha(10.0, 0) == 0, "fade: a bad life gives 0");
    check(wraith::feedbackAlpha(std::nan(""), 220) == 0, "fade: a NaN age gives 0");
    check(wraith::feedbackAlpha(219.0, 220, 100) == 255, "fade: 100 stays solid to the end");
    check(wraith::feedbackAlpha(220.0, 220, 100) == 0, "fade: 100 still ends at the life");
    check(wraith::feedbackAlpha(0.0, 220, 0) == 255, "fade: 0 starts solid");
    check(wraith::feedbackAlpha(110.0, 220, 0) == 128, "fade: 0 fades from the start");
    check(wraith::feedbackAlpha(55.0, 220, 25) == 255, "fade: 25 holds a quarter solid");
    check(wraith::feedbackAlpha(110.0, 220, 25) == 170, "fade: 25 fades after a quarter");
    check(wraith::feedbackAlpha(165.0, 220, 25) == 85, "fade: 25 is halfway down later");
    check(wraith::feedbackAlpha(165.0, 220, -10) == 64, "fade: a low share clamps to 0");
    check(wraith::feedbackAlpha(219.0, 220, 200) == 255, "fade: a high share clamps to 100");
    check(wraith::hitMarkerAlpha(165.0, 220) == 128, "fade: hit marker keeps the half rule");
    check(wraith::damageNumberAlpha(525.0, 700) == 128,
        "fade: damage number keeps the half rule");

    // Slider clamps for the alerts page.
    check(wraith::clampFeedbackFade(-1) == 0, "fade start: a low value clamps to 0");
    check(wraith::clampFeedbackFade(0) == 0, "fade start: 0 stays 0");
    check(wraith::clampFeedbackFade(50) == 50, "fade start: 50 stays 50");
    check(wraith::clampFeedbackFade(100) == 100, "fade start: 100 stays 100");
    check(wraith::clampFeedbackFade(101) == 100, "fade start: a high value clamps to 100");
    check(wraith::clampDamageRise(-1) == 0, "damage rise: a low value clamps to 0");
    check(wraith::clampDamageRise(18) == 18, "damage rise: 18 stays 18");
    check(wraith::clampDamageRise(40) == 40, "damage rise: 40 stays 40");
    check(wraith::clampDamageRise(41) == 40, "damage rise: a high value clamps to 40");
    check(wraith::clampSelfHpAlert(-1) == 0, "self hp alert: a low value clamps to 0");
    check(wraith::clampSelfHpAlert(0) == 0, "self hp alert: 0 stays off");
    check(wraith::clampSelfHpAlert(35) == 35, "self hp alert: 35 stays 35");
    check(wraith::clampSelfHpAlert(100) == 100, "self hp alert: 100 stays 100");
    check(wraith::clampSelfHpAlert(101) == 100, "self hp alert: a high value clamps to 100");

    // Hit marker colour shares the damage palette.
    const wraith::FeedbackColor hitWhite = wraith::hitColor(0);
    const wraith::FeedbackColor hitRed = wraith::hitColor(1);
    const wraith::FeedbackColor hitGreen = wraith::hitColor(2);
    const wraith::FeedbackColor hitCyan = wraith::hitColor(3);
    const wraith::FeedbackColor hitGold = wraith::hitColor(4);
    check(hitWhite.r == 255 && hitWhite.g == 255 && hitWhite.b == 255,
        "hit color: 0 is white");
    check(hitRed.r == 248 && hitRed.g == 113 && hitRed.b == 113, "hit color: 1 is red");
    check(hitGreen.r == 74 && hitGreen.g == 222 && hitGreen.b == 128, "hit color: 2 is green");
    check(hitCyan.r == 94 && hitCyan.g == 214 && hitCyan.b == 234, "hit color: 3 is cyan");
    check(hitGold.r == 245 && hitGold.g == 185 && hitGold.b == 66, "hit color: 4 is gold");
    check(wraith::clampHitColor(-1) == 0, "hit color: a low value clamps to 0");
    check(wraith::clampHitColor(2) == 2, "hit color: 2 stays 2");
    check(wraith::clampHitColor(99) == 4, "hit color: a high value clamps to 4");
    check(std::string(wraith::hitColorName(0)) == "white", "hit color name: 0 is white");
    check(std::string(wraith::hitColorName(1)) == "red", "hit color name: 1 is red");
    check(std::string(wraith::hitColorName(2)) == "green", "hit color name: 2 is green");
    check(std::string(wraith::hitColorName(3)) == "cyan", "hit color name: 3 is cyan");
    check(std::string(wraith::hitColorName(4)) == "gold", "hit color name: 4 is gold");
    check(std::string(wraith::hitColorName(99)) == "gold",
        "hit color name: a high value clamps to gold");

    // Low hp alert colours and the threshold check.
    const wraith::FeedbackColor alertRed = wraith::alertColor(0);
    const wraith::FeedbackColor alertAmber = wraith::alertColor(1);
    const wraith::FeedbackColor alertWhite = wraith::alertColor(2);
    const wraith::FeedbackColor alertCyan = wraith::alertColor(3);
    check(alertRed.r == 248 && alertRed.g == 113 && alertRed.b == 113,
        "alert color: 0 is red");
    check(alertAmber.r == 245 && alertAmber.g == 185 && alertAmber.b == 66,
        "alert color: 1 is amber");
    check(alertWhite.r == 240 && alertWhite.g == 242 && alertWhite.b == 247,
        "alert color: 2 is white");
    check(alertCyan.r == 94 && alertCyan.g == 214 && alertCyan.b == 234,
        "alert color: 3 is cyan");
    check(wraith::clampAlertColor(-1) == 0, "alert color: a low value clamps to 0");
    check(wraith::clampAlertColor(1) == 1, "alert color: 1 stays 1");
    check(wraith::clampAlertColor(99) == 3, "alert color: a high value clamps to 3");
    check(std::string(wraith::alertColorName(0)) == "red", "alert color name: 0 is red");
    check(std::string(wraith::alertColorName(1)) == "amber", "alert color name: 1 is amber");
    check(std::string(wraith::alertColorName(2)) == "white", "alert color name: 2 is white");
    check(std::string(wraith::alertColorName(3)) == "cyan", "alert color name: 3 is cyan");
    check(std::string(wraith::alertColorName(99)) == "cyan",
        "alert color name: a high value clamps to cyan");
    check(wraith::selfHpAlertActive(23.f, 30, true), "low hp alert: 23 is under 30");
    check(wraith::selfHpAlertActive(30.f, 30, true), "low hp alert: 30 matches 30");
    check(!wraith::selfHpAlertActive(31.f, 30, true), "low hp alert: 31 is above 30");
    check(!wraith::selfHpAlertActive(20.f, 0, true), "low hp alert: 0 turns it off");
    check(!wraith::selfHpAlertActive(20.f, 30, false), "low hp alert: an unknown read is quiet");
    check(!wraith::selfHpAlertActive(0.f, 30, true), "low hp alert: zero health is quiet");
    check(!wraith::selfHpAlertActive(-5.f, 30, true), "low hp alert: a bad read is quiet");
    check(!wraith::selfHpAlertActive(std::nanf(""), 30, true),
        "low hp alert: NaN is quiet");
    check(wraith::selfHpAlertActive(20.f, 150, true),
        "low hp alert: a high threshold clamps to 100");
    check(!wraith::selfHpAlertActive(101.f, 100, true),
        "low hp alert: 101 is above a full threshold");
    check(wraith::lowHpAlertText(23.4f) == "low hp 23%", "low hp text: 23.4 reads 23%");
    check(wraith::lowHpAlertText(0.f) == "low hp 0%", "low hp text: 0 reads 0%");
    check(wraith::lowHpAlertText(100.f) == "low hp 100%", "low hp text: 100 reads 100%");
    check(wraith::lowHpAlertText(150.f) == "low hp 100%", "low hp text: a high value clamps");
    check(wraith::lowHpAlertText(-1.f).empty(), "low hp text: a negative value gives no line");
    check(wraith::lowHpAlertText(std::nanf("")).empty(),
        "low hp text: NaN gives no line");

    // Session panel opacity, scale and height.
    check(wraith::clampSessionOpacity(0) == 20, "session opacity: a low value clamps to 20");
    check(wraith::clampSessionOpacity(20) == 20, "session opacity: 20 stays 20");
    check(wraith::clampSessionOpacity(55) == 55, "session opacity: 55 stays 55");
    check(wraith::clampSessionOpacity(100) == 100, "session opacity: 100 stays 100");
    check(wraith::clampSessionOpacity(150) == 100, "session opacity: a high value clamps to 100");
    check(wraith::clampSessionScale(0) == 80, "session scale: a low value clamps to 80");
    check(wraith::clampSessionScale(80) == 80, "session scale: 80 stays 80");
    check(wraith::clampSessionScale(100) == 100, "session scale: 100 stays 100");
    check(wraith::clampSessionScale(140) == 140, "session scale: 140 stays 140");
    check(wraith::clampSessionScale(150) == 140, "session scale: a high value clamps to 140");
    check(approx(wraith::sessionScaleFactor(100), 1.f), "session scale factor: 100 is 1");
    check(approx(wraith::sessionScaleFactor(120), 1.2f), "session scale factor: 120 is 1.2");
    check(approx(wraith::sessionScaleFactor(0), 0.8f),
        "session scale factor: a low value clamps to 0.8");
    check(wraith::sessionLineCount(true) == 3, "session lines: clock on is three lines");
    check(wraith::sessionLineCount(false) == 2, "session lines: clock off is two lines");
    check(approx(wraith::sessionPanelHeight(true, 100), 62.f),
        "session height: three lines at 100 is 62");
    check(approx(wraith::sessionPanelHeight(false, 100), 46.f),
        "session height: two lines at 100 is 46");
    check(approx(wraith::sessionPanelHeight(true, 120), 74.4f),
        "session height: three lines at 120 is 74.4");
    check(approx(wraith::sessionPanelHeight(false, 0), 36.8f),
        "session height: two lines at a low scale clamps to 80 percent");

    // Reset key edge.
    check(!wraith::resetKeyPressed(0, true, false), "reset key: 0 means no key");
    check(!wraith::resetKeyPressed(65, false, false), "reset key: a release does nothing");
    check(!wraith::resetKeyPressed(65, false, true), "reset key: a held release does nothing");
    check(!wraith::resetKeyPressed(65, true, true), "reset key: a held key does not fire twice");
    check(wraith::resetKeyPressed(65, true, false), "reset key: a fresh press fires once");
    check(!wraith::resetKeyPressed(-1, true, false), "reset key: a bad key does nothing");

    // Key conflicts include the reset key.
    check(app::keyConflictReport(app::key::insert, app::key::mouseRight,
            app::key::mouse5, app::key::f8, app::key::end, app::key::mouse4,
            0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
            app::key::mouseMiddle).empty(),
        "reset key conflict: all keys different is clean");
    const std::string resetMenu = app::keyConflictReport(app::key::insert, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, app::key::insert);
    check(resetMenu.find("menu_key and reset_key") != std::string::npos,
        "reset key conflict: reset_key and menu_key share a key");
    const std::string resetAim2 = app::keyConflictReport(0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, app::key::mouseRight, 0, 0, app::key::mouseRight);
    check(resetAim2.find("aim_key2 and reset_key") != std::string::npos,
        "reset key conflict: reset_key and aim_key2 share a key");

    // Config clamps, save, load and reset for the twelve new keys.
    std::string report;
    const nlohmann::json lowDoc = { { "settings", {
        { "self_hp_alert", -1 }, { "alert_color", -1 }, { "hit_color", -1 },
        { "feedback_fade", -1 }, { "damage_rise", -1 }, { "reset_key", -1 },
        { "session_opacity", 0 }, { "session_scale", 0 } } } };
    app::loadSettings(lowDoc, &report);
    check(app::gSet.selfHpAlert.load() == 0, "round 1.68 settings: self_hp_alert clamps to 0");
    check(app::gSet.alertColor.load() == 0, "round 1.68 settings: alert_color clamps to 0");
    check(app::gSet.hitColor.load() == 0, "round 1.68 settings: hit_color clamps to 0");
    check(app::gSet.feedbackFade.load() == 0, "round 1.68 settings: feedback_fade clamps to 0");
    check(app::gSet.damageRise.load() == 0, "round 1.68 settings: damage_rise clamps to 0");
    check(app::gSet.resetKey.load() == 0, "round 1.68 settings: reset_key clamps to 0");
    check(app::gSet.sessionOpacity.load() == 20,
        "round 1.68 settings: session_opacity clamps to 20");
    check(app::gSet.sessionScale.load() == 80,
        "round 1.68 settings: session_scale clamps to 80");
    const nlohmann::json highDoc = { { "settings", {
        { "self_hp_alert", 999 }, { "alert_color", 9 }, { "hit_color", 9 },
        { "feedback_fade", 500 }, { "damage_rise", 99 }, { "reset_key", 999 },
        { "session_opacity", 999 }, { "session_scale", 999 } } } };
    app::loadSettings(highDoc, &report);
    check(app::gSet.selfHpAlert.load() == 100,
        "round 1.68 settings: self_hp_alert clamps to 100");
    check(app::gSet.alertColor.load() == 3, "round 1.68 settings: alert_color clamps to 3");
    check(app::gSet.hitColor.load() == 4, "round 1.68 settings: hit_color clamps to 4");
    check(app::gSet.feedbackFade.load() == 100,
        "round 1.68 settings: feedback_fade clamps to 100");
    check(app::gSet.damageRise.load() == 40, "round 1.68 settings: damage_rise clamps to 40");
    check(app::gSet.resetKey.load() == 255, "round 1.68 settings: reset_key clamps to 255");
    check(app::gSet.sessionOpacity.load() == 100,
        "round 1.68 settings: session_opacity clamps to 100");
    check(app::gSet.sessionScale.load() == 140,
        "round 1.68 settings: session_scale clamps to 140");

    const fs::path dir = fs::temp_directory_path() / "combat-wraith-round-168";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string file = (dir / "settings.json").string();
    app::resetSettings();
    check(app::gSet.selfHpAlert.load() == 0 && app::gSet.alertFrame.load()
            && app::gSet.alertPill.load() && app::gSet.alertColor.load() == 0
            && app::gSet.hitColor.load() == 0 && app::gSet.feedbackFade.load() == 50
            && app::gSet.damageRise.load() == 18 && app::gSet.feedbackOutline.load()
            && app::gSet.resetKey.load() == 0 && app::gSet.sessionClock.load()
            && app::gSet.sessionOpacity.load() == 100 && app::gSet.sessionScale.load() == 100,
        "round 1.68 settings: the defaults are right");
    app::gSet.selfHpAlert = 30;
    app::gSet.alertFrame = false;
    app::gSet.alertPill = false;
    app::gSet.alertColor = 2;
    app::gSet.hitColor = 4;
    app::gSet.feedbackFade = 70;
    app::gSet.damageRise = 26;
    app::gSet.feedbackOutline = false;
    app::gSet.resetKey = 0x4B;
    app::gSet.sessionClock = false;
    app::gSet.sessionOpacity = 65;
    app::gSet.sessionScale = 125;
    check(app::saveSettings(file), "round 1.68 settings: the file saves");
    nlohmann::json saved;
    { std::ifstream in(file); in >> saved; }
    const nlohmann::json& block = saved["settings"];
    check(block.contains("self_hp_alert") && block["self_hp_alert"] == 30
            && block.contains("alert_frame") && block["alert_frame"] == false
            && block.contains("alert_pill") && block["alert_pill"] == false
            && block.contains("alert_color") && block["alert_color"] == 2
            && block.contains("hit_color") && block["hit_color"] == 4
            && block.contains("feedback_fade") && block["feedback_fade"] == 70
            && block.contains("damage_rise") && block["damage_rise"] == 26
            && block.contains("feedback_outline") && block["feedback_outline"] == false
            && block.contains("reset_key") && block["reset_key"] == 0x4B
            && block.contains("session_clock") && block["session_clock"] == false
            && block.contains("session_opacity") && block["session_opacity"] == 65
            && block.contains("session_scale") && block["session_scale"] == 125,
        "round 1.68 settings: the saved file carries the twelve keys");
    app::resetSettings();
    check(app::gSet.selfHpAlert.load() == 0 && app::gSet.alertFrame.load()
            && app::gSet.alertPill.load() && app::gSet.alertColor.load() == 0
            && app::gSet.hitColor.load() == 0 && app::gSet.feedbackFade.load() == 50
            && app::gSet.damageRise.load() == 18 && app::gSet.feedbackOutline.load()
            && app::gSet.resetKey.load() == 0 && app::gSet.sessionClock.load()
            && app::gSet.sessionOpacity.load() == 100 && app::gSet.sessionScale.load() == 100,
        "reset: the alert settings go back to defaults");
    app::loadSettings(saved);
    check(app::gSet.selfHpAlert.load() == 30 && !app::gSet.alertFrame.load()
            && !app::gSet.alertPill.load() && app::gSet.alertColor.load() == 2
            && app::gSet.hitColor.load() == 4 && app::gSet.feedbackFade.load() == 70
            && app::gSet.damageRise.load() == 26 && !app::gSet.feedbackOutline.load()
            && app::gSet.resetKey.load() == 0x4B && !app::gSet.sessionClock.load()
            && app::gSet.sessionOpacity.load() == 65 && app::gSet.sessionScale.load() == 125,
        "round 1.68 settings: the keys load back");
    app::resetSettings();
    fs::remove_all(dir, ec);

    // The new keys are known, so a typo is still named.
    const nlohmann::json knownDoc = { { "settings", {
        { "self_hp_alert", 0 }, { "alert_frame", true }, { "alert_pill", true },
        { "alert_color", 0 }, { "hit_color", 0 }, { "feedback_fade", 50 },
        { "damage_rise", 18 }, { "feedback_outline", true }, { "reset_key", 0 },
        { "session_clock", true }, { "session_opacity", 100 }, { "session_scale", 100 } } } };
    check(app::unknownSettingKeys(knownDoc).empty(),
        "round 1.68 settings: the twelve keys are known");
    const nlohmann::json typoDoc = { { "settings", { { "self_hp_alret", 30 } } } };
    check(app::unknownSettingKeys(typoDoc).find("self_hp_alret") != std::string::npos,
        "round 1.68 settings: a typo is still named");
}

int main(int argc, char** argv)
{
    if (argc >= 3 && std::strcmp(argv[1], "--fixture") == 0) {
        const bool farCamera = argc >= 4 && std::strcmp(argv[3], "far") == 0;
        return fixture::serve(argv[2], farCamera);
    }

    std::printf("combat-wraith tests\n");

    std::printf("[geometry]\n");
    testGeometry();
    std::printf("[camera origin]\n");
    testCameraOrigin();
    std::printf("[predicates]\n");
    testPredicates();
    std::printf("[parsing]\n");
    testParsing();
    std::printf("[offsets]\n");
    testOffsetsLoading();
    std::printf("[pattern scan]\n");
    testFindPattern();
    std::printf("[closest target]\n");
    testClosestTarget();
    std::printf("[hud text]\n");
    testHudText();
    std::printf("[preset names]\n");
    testPresetNames();
    std::printf("[preset detection]\n");
    testPresetDetection();
    std::printf("[key conflicts]\n");
    testKeyConflicts();
    std::printf("[embedded offsets]\n");
    testEmbeddedOffsets();
    std::printf("[fixture integration]\n");
    testFixtureIntegration();
    std::printf("[json fields]\n");
    testJsonFields();
    std::printf("[atomic write]\n");
    testAtomicWrite();
    std::printf("[match visible]\n");
    testMatchVisible();
    std::printf("[calibration write]\n");
    testCalibrationWrite();
    std::printf("[settings clamp]\n");
    testSettingsClamp();
    std::printf("[settings types]\n");
    testSettingsTypes();
    std::printf("[settings block]\n");
    testSettingsBlock();
    std::printf("[aim toggle]\n");
    testAimToggle();
    std::printf("[ui mode]\n");
    testUiMode();
    std::printf("[accent and box]\n");
    testAccentAndBox();
    std::printf("[settings and config io]\n");
    testNewSettingsAndConfigIO();
    std::printf("[settings repair]\n");
    testSettingsRepair();
    std::printf("[crosshair]\n");
    testCrosshair();
    std::printf("[crosshair settings]\n");
    testCrosshairSettings();
    std::printf("[offscreen arrows]\n");
    testOffscreen();
    std::printf("[aim pick]\n");
    testAimPick();
    std::printf("[feature settings]\n");
    testNewFeatureSettings();
    std::printf("[aim curve]\n");
    testAimCurve();
    std::printf("[panic hide]\n");
    testPanic();
    std::printf("[tuning]\n");
    testTuning();
    std::printf("[profiles]\n");
    testProfiles();
    std::printf("[esp settings]\n");
    testEspSettings();
    std::printf("[aim settings]\n");
    testAimSettings();
    std::printf("[extras settings]\n");
    testExtrasSettings();
    std::printf("[round 1.43 settings]\n");
    testRound143Settings();
    std::printf("[round 1.44 settings]\n");
    testRound144Settings();
    std::printf("[round 1.45 settings]\n");
    testRound145Settings();
    std::printf("[round 1.46 settings]\n");
    testRound146Settings();
    std::printf("[round 1.47 settings]\n");
    testRound147Settings();
    std::printf("[round 1.48 settings]\n");
    testRound148Settings();
    std::printf("[round 1.49 settings]\n");
    testRound149Settings();
    std::printf("[round 1.50 settings]\n");
    testRound150Settings();
    std::printf("[round 1.51 settings]\n");
    testRound151Settings();
    std::printf("[round 1.52 settings]\n");
    testRound152Settings();
    std::printf("[round 1.53 settings]\n");
    testRound153Settings();
    std::printf("[round 1.54 settings]\n");
    testRound154Settings();
    std::printf("[round 1.55 settings]\n");
    testRound155Settings();
    std::printf("[round 1.56 settings]\n");
    testRound156Settings();
    std::printf("[round 1.57 settings]\n");
    testRound157Settings();
    std::printf("[round 1.58 settings]\n");
    testRound158Settings();
    std::printf("[round 1.59 settings]\n");
    testRound159Settings();
    std::printf("[round 1.60 settings]\n");
    testRound160Settings();
    std::printf("[round 1.61 settings]\n");
    testRound161Settings();
    std::printf("[round 1.62 settings]\n");
    testRound162Settings();
    std::printf("[round 1.63 settings]\n");
    testRound163Settings();
    std::printf("[round 1.64 settings]\n");
    testRound164Settings();
    std::printf("[round 1.65 settings]\n");
    testRound165Settings();
    std::printf("[round 1.66 settings]\n");
    testRound166Settings();
    std::printf("[round 1.67 settings]\n");
    testRound167Settings();
    std::printf("[round 1.68 settings]\n");
    testRound168Settings();

    if (gFailures == 0) {
        std::printf("\nall checks passed\n");
        return 0;
    }
    std::printf("\n%d check(s) failed\n", gFailures);
    return 1;
}
