#pragma once

#include <string>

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

} // namespace wraith::cli
