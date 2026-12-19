// The CLI parser must reject a bad duration before the app attaches to a game.
#include "flags.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* name)
{
    if (!ok) {
        std::printf("FAIL %s\n", name);
        ++failures;
    }
}

bool parse(std::vector<std::string> args)
{
    std::vector<char*> argv;
    argv.reserve(args.size());
    for (std::string& arg : args) argv.push_back(arg.data());
    wraith::cli::Flags flags;
    return wraith::cli::parseFlags(static_cast<int>(argv.size()), argv.data(), flags);
}

} // namespace

int main()
{
    check(parse({ "combat-wraith", "--trace", "1" }), "a normal trace duration is accepted");
    check(!parse({ "combat-wraith", "--trace", "0" }),
        "a zero trace duration is rejected before attach");
    check(!parse({ "combat-wraith", "--trace", "0.4" }),
        "a trace shorter than half a second is rejected");
    check(!parse({ "combat-wraith", "--trace", "3601" }),
        "a trace longer than one hour is rejected");
    check(!parse({ "combat-wraith", "--trace", "nan" }),
        "a non-finite trace duration is rejected");
    check(!parse({ "combat-wraith", "--out", "trace.json" }),
        "--out without --trace or --replay is rejected");
    check(parse({ "combat-wraith", "--replay", "trace.json", "--out", "replay.html" }),
        "a replay with an output path is accepted");
    check(!parse({ "combat-wraith", "--replay" }),
        "--replay without a trace path is rejected");
    check(parse({ "combat-wraith", "--replay-summary", "trace.json" }),
        "a replay summary with a trace path is accepted");
    check(!parse({ "combat-wraith", "--replay-summary" }),
        "--replay-summary without a trace path is rejected");
    check(!parse({ "combat-wraith", "--replay-summary", "trace.json", "--replay", "trace.json" }),
        "--replay-summary and --replay cannot run together");
    check(!parse({ "combat-wraith", "--replay", "trace.json", "--trace", "1" }),
        "--replay and --trace cannot run together");
    check(!parse({ "combat-wraith", "--page", "2" }),
        "--page without --shot is rejected");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "6" }),
        "the release page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "7" }),
        "the binds page is a valid shot page");
    check(!parse({ "combat-wraith", "--shot", "menu.png", "--page", "8" }),
        "a page past binds is rejected");
    check(!parse({ "combat-wraith", "--shot", "menu.png", "--trace", "1" }),
        "--shot and --trace cannot run together");
    check(!parse({ "combat-wraith", "--shot", "menu.png", "--preview" }),
        "--shot and --preview cannot run together");
    check(parse({ "combat-wraith", "--settings-check", "--settings-file", "backup.json" }),
        "the settings check can read another file");
    check(!parse({ "combat-wraith", "--settings-file", "backup.json" }),
        "--settings-file without --settings-check is rejected");
    check(!parse({ "combat-wraith", "--settings-check", "--settings-file" }),
        "--settings-file without a path is rejected");

    if (failures) {
        std::printf("%d flag test(s) failed\n", failures);
        return 1;
    }
    std::printf("flag tests: trace limits and flag conflicts pass\n");
    return 0;
}
