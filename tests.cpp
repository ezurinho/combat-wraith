// No framework: a handful of asserts over the pure helpers, runnable without
// the game or the overlay. Exit code 0 means everything passed.

#include "memory.hpp"
#include "sdk.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int gFailures = 0;

void check(bool condition, const char* name)
{
    if (condition) {
        std::printf("  ok   %s\n", name);
        return;
    }
    ++gFailures;
    std::printf("  FAIL %s\n", name);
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

int main()
{
    std::printf("combat-wraith tests\n");

    std::printf("[geometry]\n");
    testGeometry();
    std::printf("[camera origin]\n");
    testCameraOrigin();
    std::printf("[predicates]\n");
    testPredicates();
    std::printf("[parsing]\n");
    testParsing();
    std::printf("[pattern scan]\n");
    testFindPattern();

    if (gFailures == 0) {
        std::printf("\nall checks passed\n");
        return 0;
    }
    std::printf("\n%d check(s) failed\n", gFailures);
    return 1;
}
