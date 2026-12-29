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
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "8" }),
        "the crosshair page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "9" }),
        "the tuning page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "10" }),
        "the profiles page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "11" }),
        "the esp page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "12" }),
        "the extras page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "13" }),
        "the overlay page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "14" }),
        "the more page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "15" }),
        "the hud page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "16" }),
        "the misc page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "17" }),
        "the hotkeys page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "18" }),
        "the layout page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "19" }),
        "the screen page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "20" }),
        "the look page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "21" }),
        "the view page is a valid shot page");
    // 1.59.0: the fov page sits before search, so search is page 23.
    // 1.60.0: the trail page sits before search, so search is page 24.
    // 1.61.0: the feel page sits before search, so search is page 25.
    // 1.62.0: the colors page sits before search, so search is page 26.
    // 1.63.0: the filters page sits before search, so search is page 27.
    // 1.64.0: the human page sits before search, so search is page 28.
    // 1.65.0: the lock page sits before search, so search is page 29.
    // 1.67.0: the feedback page sits before search, so search is page 30.
    // 1.68.0: the alerts page sits before search, so search is page 31.
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "22" }),
        "the fov page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "23" }),
        "the trail page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "24" }),
        "the feel page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "25" }),
        "the colors page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "26" }),
        "the filters page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "27" }),
        "the human page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "28" }),
        "the lock page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "29" }),
        "the feedback page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "30" }),
        "the alerts page is a valid shot page");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "31" }),
        "the search page is a valid shot page");
    check(!parse({ "combat-wraith", "--shot", "menu.png", "--page", "32" }),
        "a page past the search page is rejected");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--page", "31", "--query", "fov" }),
        "--query with --shot is accepted");
    check(!parse({ "combat-wraith", "--query", "fov" }),
        "--query without --shot is rejected");
    check(!parse({ "combat-wraith", "--shot", "menu.png", "--query" }),
        "--query without a text is rejected");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--shot-size", "1920x1080" }),
        "--shot-size accepts a width x height pair");
    check(parse({ "combat-wraith", "--shot", "menu.png", "--shot-size", "390X844" }),
        "--shot-size accepts an upper-case X");
    check(!parse({ "combat-wraith", "--shot", "menu.png", "--shot-size", "1920" }),
        "--shot-size without the x is rejected");
    check(!parse({ "combat-wraith", "--shot", "menu.png", "--shot-size", "100x100" }),
        "--shot-size below 320x240 is rejected");
    check(!parse({ "combat-wraith", "--shot", "menu.png", "--shot-size", "1920x" }),
        "--shot-size without a height is rejected");
    check(!parse({ "combat-wraith", "--shot-size", "1920x1080" }),
        "--shot-size without --shot is rejected");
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
    // 1.69.0: the repo agent flags.
    check(parse({ "combat-wraith", "--agent-run" }), "--agent-run is accepted");
    check(parse({ "combat-wraith", "--agent-run", "--agent-dry-run" }),
        "--agent-dry-run with --agent-run is accepted");
    check(parse({ "combat-wraith", "--agent-run", "--agent-json" }),
        "--agent-json with --agent-run is accepted");
    check(parse({ "combat-wraith", "--agent-status" }), "--agent-status is accepted");
    check(parse({ "combat-wraith", "--agent-status", "--agent-json" }),
        "--agent-json with --agent-status is accepted");
    check(parse({ "combat-wraith", "--agent-reset-memory" }), "--agent-reset-memory is accepted");
    check(!parse({ "combat-wraith", "--agent-dry-run" }),
        "--agent-dry-run without --agent-run is rejected");
    check(!parse({ "combat-wraith", "--agent-json" }),
        "--agent-json without an agent mode is rejected");
    check(!parse({ "combat-wraith", "--agent-run", "--agent-status" }),
        "--agent-run and --agent-status cannot run together");
    check(!parse({ "combat-wraith", "--agent-reset-memory", "--agent-run" }),
        "--agent-reset-memory cannot be combined with --agent-run");
    check(!parse({ "combat-wraith", "--agent-run", "--shot", "menu.png" }),
        "--agent-run and --shot cannot run together");
    check(!parse({ "combat-wraith", "--agent-status", "--replay", "trace.json" }),
        "--agent-status and --replay cannot run together");

    if (failures) {
        std::printf("%d flag test(s) failed\n", failures);
        return 1;
    }
    std::printf("flag tests: trace limits and flag conflicts pass\n");
    return 0;
}
