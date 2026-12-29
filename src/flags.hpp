#pragma once

#include <string>
#include <vector>

namespace wraith::cli {

struct Flags {
    bool version = false;
    bool help = false;
    bool verify = false;
    bool dump = false;
    bool classes = false;
    bool calibrate = false;
    bool scanPatches = false;
    bool trace = false;
    bool replay = false;
    bool replaySummary = false;
    bool settingsCheck = false;
    bool wait = false;
    bool openMenu = false;
    bool prepare = false;
    bool capturable = false;
    bool solid = false;
    bool write = false;
    bool shot = false;
    bool preview = false;
    bool testOverlay = false;
    bool checkUpdates = false;
    bool selftest = false;
    // 1.69.0: repo agent flags. --agent-run runs one cycle, --agent-status
    // reads the memory, --agent-json prints JSON and --agent-dry-run only
    // reports; --agent-reset-memory archives the memory and starts fresh.
    bool agentRun = false;
    bool agentStatus = false;
    bool agentJson = false;
    bool agentDryRun = false;
    bool agentResetMemory = false;
    bool pageSet = false;
    int page = 0;
    // --shot-size WxH, 0 keeps the 720x680 default.
    int shotWidth = 0;
    int shotHeight = 0;
    double traceSeconds = 0.0;
    std::string replayPath;
    std::string replaySummaryPath;
    std::string outPath;
    std::string shotPath;
    // 1.43.0: --query text typed into the search page for a shot.
    std::string query;
    std::string settingsFile;
};

bool parseFlags(int argc, char** argv, Flags& flags);

// 1.69.0: every long flag parseFlags accepts, in help order. The repo agent
// compares the README flags and the usage text with this one list.
const std::vector<std::string>& flagNames();

} // namespace wraith::cli
