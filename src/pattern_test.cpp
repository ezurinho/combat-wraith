// Byte-pattern tests. No framework, no Windows, no game: the parser and the
// scanner are pure helpers. Exit code 0 means every check passed.

#include "pattern.hpp"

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

void testParseBytes()
{
    const auto bytes = wraith::parseBytes("90 90 C3");
    check(bytes.size() == 3, "parseBytes: three bytes decoded");
    check(bytes[0] == 0x90 && bytes[1] == 0x90 && bytes[2] == 0xC3,
        "parseBytes: values decoded");

    check(wraith::parseBytes("90 zz").empty(),
        "parseBytes: a bad token rejects the whole patch");
    check(wraith::parseBytes("90 4").empty(),
        "parseBytes: an odd token rejects the whole patch");
    check(wraith::parseBytes("90 90 zz").empty(),
        "parseBytes: a bad tail does not keep the prefix");
}

void testFindPattern()
{
    const std::vector<uint8_t> image{
        0x48, 0x8B, 0x05, 0x10, 0x20, 0x00, 0x00,
        0x42, 0x89, 0x7C, 0xC2, 0x20
    };

    check(wraith::findPattern(image, "42 89 7C C2 20").size() == 1,
        "findPattern: exact signature found");
    check(wraith::findPattern(image, "42 89 ?? C2 20").size() == 1,
        "findPattern: wildcard still matches");
    check(wraith::findPattern(image, "42 89 ZZ C2 20").empty(),
        "findPattern: a bad token rejects the whole pattern");
    check(wraith::findPattern(image, "42 89 ? C2 20").size() == 1,
        "findPattern: a single ? wildcard still matches");
    check(wraith::findPattern(image, "42 89 7C C2 20 ZZ Didn't").empty(),
        "findPattern: a bad tail does not keep the prefix");
}

} // namespace

int main()
{
    std::printf("combat-wraith pattern tests\n");
    testParseBytes();
    testFindPattern();
    if (gFailures == 0) {
        std::printf("\nall checks passed\n");
        return 0;
    }
    std::printf("\n%d check(s) failed\n", gFailures);
    return 1;
}
