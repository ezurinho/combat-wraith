#include "flags.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wraith::cli {

bool parseFlags(int argc, char** argv, Flags& flags)
{
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0) flags.version = true;
        else if (std::strcmp(argv[i], "--check-updates") == 0) flags.checkUpdates = true;
        else if (std::strcmp(argv[i], "--selftest") == 0) flags.selftest = true;
        else if (std::strcmp(argv[i], "--agent-run") == 0) flags.agentRun = true;
        else if (std::strcmp(argv[i], "--agent-status") == 0) flags.agentStatus = true;
        else if (std::strcmp(argv[i], "--agent-json") == 0) flags.agentJson = true;
        else if (std::strcmp(argv[i], "--agent-dry-run") == 0) flags.agentDryRun = true;
        else if (std::strcmp(argv[i], "--agent-reset-memory") == 0) flags.agentResetMemory = true;
        else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) flags.help = true;
        else if (std::strcmp(argv[i], "--verify") == 0) flags.verify = true;
        else if (std::strcmp(argv[i], "--dump") == 0) flags.dump = true;
        else if (std::strcmp(argv[i], "--dump-classes") == 0) flags.classes = true;
        else if (std::strcmp(argv[i], "--calibrate") == 0) flags.calibrate = true;
        else if (std::strcmp(argv[i], "--scan-patches") == 0) flags.scanPatches = true;
        else if (std::strcmp(argv[i], "--write") == 0) flags.write = true;
        else if (std::strcmp(argv[i], "--wait") == 0) flags.wait = true;
        else if (std::strcmp(argv[i], "--menu") == 0) flags.openMenu = true;
        else if (std::strcmp(argv[i], "--preview") == 0) flags.preview = true;
        else if (std::strcmp(argv[i], "--test-overlay") == 0) flags.testOverlay = true;
        else if (std::strcmp(argv[i], "--prepare") == 0) { flags.prepare = true; flags.wait = true; }
        else if (std::strcmp(argv[i], "--capturable") == 0) flags.capturable = true;
        else if (std::strcmp(argv[i], "--solid") == 0) flags.solid = true;
        else if (std::strcmp(argv[i], "--shot") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --shot needs a path\n");
                return false;
            }
            flags.shot = true;
            flags.shotPath = argv[++i];
        } else if (std::strcmp(argv[i], "--page") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --page needs a number\n");
                return false;
            }
            const char* text = argv[++i];
            char* end = nullptr;
            const long value = std::strtol(text, &end, 10);
            if (end == text || (end && *end != '\0') || value < 0 || value > 31) {
                std::printf("[flags] --page wants 0..31, got %s\n", text);
                return false;
            }
            flags.pageSet = true;
            flags.page = static_cast<int>(value);
        } else if (std::strcmp(argv[i], "--query") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --query needs a text\n");
                return false;
            }
            flags.query = argv[++i];
        } else if (std::strcmp(argv[i], "--shot-size") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --shot-size needs a width x height pair\n");
                return false;
            }
            const char* text = argv[++i];
            char* end = nullptr;
            const long width = std::strtol(text, &end, 10);
            if (end == text || (*end != 'x' && *end != 'X')) {
                std::printf("[flags] --shot-size wants WxH, got %s\n", text);
                return false;
            }
            const char* second = end + 1;
            const long height = std::strtol(second, &end, 10);
            if (end == second || *end != '\0' || width < 320 || width > 4096
                || height < 240 || height > 4096) {
                std::printf("[flags] --shot-size wants width 320..4096 and height 240..4096, got %s\n",
                    text);
                return false;
            }
            flags.shotWidth = static_cast<int>(width);
            flags.shotHeight = static_cast<int>(height);
        } else if (std::strcmp(argv[i], "--trace") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --trace needs a duration in seconds\n");
                return false;
            }
            ++i;
            char* end = nullptr;
            const double value = std::strtod(argv[i], &end);
            if (end == argv[i] || (end && *end != '\0')) {
                std::printf("[flags] --trace value is not a number: %s\n", argv[i]);
                return false;
            }
            if (!(value >= 1.0 && value <= 3600.0)) {
                std::printf("[flags] --trace must be between 1 and 3600 seconds\n");
                return false;
            }
            flags.trace = true;
            flags.traceSeconds = value;
        } else if (std::strcmp(argv[i], "--replay") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --replay needs a trace JSON path\n");
                return false;
            }
            flags.replay = true;
            flags.replayPath = argv[++i];
        }         else if (std::strcmp(argv[i], "--settings-check") == 0) flags.settingsCheck = true;
        else if (std::strcmp(argv[i], "--settings-file") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --settings-file needs a path\n");
                return false;
            }
            flags.settingsFile = argv[++i];
        }
        else if (std::strcmp(argv[i], "--replay-summary") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --replay-summary needs a trace JSON path\n");
                return false;
            }
            flags.replaySummary = true;
            flags.replaySummaryPath = argv[++i];
        } else if (std::strcmp(argv[i], "--out") == 0) {
            if (i + 1 >= argc) {
                std::printf("[flags] --out needs a path\n");
                return false;
            }
            flags.outPath = argv[++i];
        } else {
            std::printf("[flags] unknown argument: %s\n", argv[i]);
            return false;
        }
    }

    if (!flags.outPath.empty() && !flags.trace && !flags.replay) {
        std::printf("[flags] --out is only used by --trace or --replay\n");
        return false;
    }
    if (flags.replaySummary && (flags.replay || flags.trace || flags.shot || flags.preview
        || flags.testOverlay || flags.openMenu)) {
        std::printf("[flags] --replay-summary cannot be combined with another display mode\n");
        return false;
    }
    if (flags.replay && (flags.trace || flags.shot || flags.preview || flags.testOverlay || flags.openMenu)) {
        std::printf("[flags] --replay cannot be combined with another display mode\n");
        return false;
    }
    if (flags.write && !flags.calibrate) {
        std::printf("[flags] --write is only used with --calibrate\n");
        return false;
    }
    if (flags.pageSet && !flags.shot) {
        std::printf("[flags] --page is only used with --shot\n");
        return false;
    }
    if (!flags.query.empty() && !flags.shot) {
        std::printf("[flags] --query is only used with --shot\n");
        return false;
    }
    if ((flags.shotWidth > 0 || flags.shotHeight > 0) && !flags.shot) {
        std::printf("[flags] --shot-size is only used with --shot\n");
        return false;
    }
    if (!flags.settingsFile.empty() && !flags.settingsCheck) {
        std::printf("[flags] --settings-file is only used with --settings-check\n");
        return false;
    }
    if (flags.shot && (flags.trace || flags.preview || flags.testOverlay || flags.openMenu)) {
        std::printf("[flags] --shot cannot be combined with another display mode\n");
        return false;
    }
    const bool agentMode = flags.agentRun || flags.agentStatus || flags.agentResetMemory;
    if (flags.agentJson && !flags.agentRun && !flags.agentStatus) {
        std::printf("[flags] --agent-json is only used with --agent-run or --agent-status\n");
        return false;
    }
    if (flags.agentDryRun && !flags.agentRun) {
        std::printf("[flags] --agent-dry-run is only used with --agent-run\n");
        return false;
    }
    if (flags.agentRun && flags.agentStatus) {
        std::printf("[flags] --agent-run and --agent-status cannot run together\n");
        return false;
    }
    if (flags.agentResetMemory && (flags.agentRun || flags.agentStatus)) {
        std::printf("[flags] --agent-reset-memory cannot be combined with another agent mode\n");
        return false;
    }
    if (agentMode && (flags.replay || flags.replaySummary || flags.trace || flags.shot
        || flags.preview || flags.testOverlay || flags.openMenu || flags.verify || flags.dump
        || flags.classes || flags.calibrate || flags.scanPatches || flags.prepare
        || flags.settingsCheck || flags.checkUpdates || flags.selftest)) {
        std::printf("[flags] --agent flags cannot be combined with another mode\n");
        return false;
    }
    return true;
}

const std::vector<std::string>& flagNames()
{
    static const std::vector<std::string> names = {
        "--help", "--version", "--check-updates", "--selftest", "--verify", "--dump",
        "--dump-classes", "--prepare", "--calibrate", "--scan-patches", "--trace",
        "--replay", "--replay-summary", "--settings-check", "--settings-file", "--out",
        "--wait", "--write", "--menu", "--preview", "--test-overlay", "--capturable",
        "--solid", "--shot", "--page", "--query", "--shot-size", "--agent-run",
        "--agent-status", "--agent-json", "--agent-dry-run", "--agent-reset-memory"
    };
    return names;
}

} // namespace wraith::cli
