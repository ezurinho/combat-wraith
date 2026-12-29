#include "usage.hpp"

#include <cstdio>

namespace app {

void printUsage()
{
    std::printf("combat-wraith [mode] [options]\n");
    std::printf("  --help, -h      print this usage and exit\n");
    std::printf("  --version       print the packaged version and exit\n");
    std::printf("  --check-updates ask GitHub for the latest release and exit (0 current, 1 newer, 2 unknown)\n");
    std::printf("  --selftest      check the install (offsets, settings, write access) and exit\n");
    std::printf("  --verify        check every chain and exit\n");
    std::printf("  --dump          print the player list once\n");
    std::printf("  --dump-classes  walk reachable IL2CPP objects and report real offsets\n");
    std::printf("  --prepare       wait for a match, dump classes, calibrate and write offsets.json\n");
    std::printf("  --calibrate     solve transform / health / team / camera offsets live\n");
    std::printf("  --scan-patches  resolve the patch table and widen ambiguous signatures\n");
    std::printf("  --trace <secs>  record players, camera and transform per frame to --out\n");
    std::printf("  --replay <path> turn a real --trace JSON into a flat HTML fight replay\n");
    std::printf("  --replay-summary <path> print the frame count, length and team presence of a trace\n");
    std::printf("  --settings-check print the saved settings and any value clamped to the menu range\n");
    std::printf("  --settings-file <path> with --settings-check: read another file\n");
    std::printf("  --agent-run     run one repo agent cycle and print the report line\n");
    std::printf("  --agent-status  print the repo agent memory summary\n");
    std::printf("  --agent-json    with --agent-run or --agent-status: print JSON\n");
    std::printf("  --agent-dry-run with --agent-run: observe, decide and report only\n");
    std::printf("  --agent-reset-memory archive agent-memory.json and start fresh\n");
    std::printf("  --out <path>    with --trace or --replay: destination file\n");
    std::printf("  --wait          wait for a match: with --trace, --verify, --dump or --calibrate\n");
    std::printf("  --write         with --calibrate: persist the result into offsets.json\n");
    std::printf("  --menu          open the overlay with the menu visible\n"
        "  --preview       open the menu in a plain window, with no game\n"
        "  --test-overlay  draw the overlay over a plain full-screen test window\n");
    std::printf("  --capturable    let a screen recorder capture the overlay\n");
    std::printf("  --solid         draw an opaque overlay background\n");
    std::printf("  --shot <path>   render the menu offscreen to a PNG, no game needed\n");
    std::printf("  --page <0-31>   with --shot: which menu page to render\n");
    std::printf("  --query <text>  with --shot: text typed into the search page\n");
    std::printf("  --shot-size <WxH> with --shot: render at that size (default 720x680)\n");
    std::printf("  (no mode)       overlay + menu\n");
    std::printf("  made by ezur\n");
}

} // namespace app
