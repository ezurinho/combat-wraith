#include "flags.hpp"
#include "replay.hpp"

#include <cstdio>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

namespace {

void printUsage()
{
    std::printf("combat-wraith-cli [mode] [options]\n");
    std::printf("  --help, -h              print this usage and exit\n");
    std::printf("  --version               print the packaged version and exit\n");
    std::printf("  --replay <path>         turn a saved --trace JSON into a flat HTML fight replay\n");
    std::printf("  --replay-summary <path> print the frame count, length and team presence of a trace\n");
    std::printf("  --out <path>            with --replay: destination file (default replay.html)\n");
    std::printf("  portable build: no process memory, overlay or game is read\n");
    std::printf("  made by ezur\n");
}

} // namespace

int main(int argc, char** argv)
{
    wraith::cli::Flags flags;
    if (!wraith::cli::parseFlags(argc, argv, flags)) {
        printUsage();
        return 2;
    }
    if (flags.help) {
        printUsage();
        return 0;
    }
    if (flags.version) {
        std::printf("combat-wraith %s\n", WRAITH_VERSION);
        return 0;
    }
    if (flags.replaySummary) {
        std::ifstream in(flags.replaySummaryPath);
        if (!in) {
            std::printf("[replay] cannot read %s\n", flags.replaySummaryPath.c_str());
            return 5;
        }
        nlohmann::json trace;
        try {
            in >> trace;
        } catch (const std::exception& exc) {
            std::printf("[replay] %s is not valid JSON: %s\n",
                flags.replaySummaryPath.c_str(), exc.what());
            return 5;
        }
        std::printf("%s\n", app::replaySummary(trace).c_str());
        return 0;
    }
    if (flags.replay) {
        const std::string path = flags.outPath.empty() ? std::string("replay.html") : flags.outPath;
        return app::writeReplay(flags.replayPath, path) ? 0 : 5;
    }
    printUsage();
    return 2;
}
