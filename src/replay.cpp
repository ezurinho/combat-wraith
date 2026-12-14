#include "replay.hpp"
#include "replay_css.hpp"
#include "replay_script.hpp"

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <utility>
#include <vector>

namespace app {


MapControl mapControl(const std::vector<MapPoint>& blue,
                      const std::vector<MapPoint>& red,
                      double minX, double maxX, double minZ, double maxZ,
                      int grid)
{
    MapControl out;
    if (grid < 1) grid = 1;
    if (blue.empty() || red.empty()) return out;
    const double width = std::max(0.001, maxX - minX);
    const double depth = std::max(0.001, maxZ - minZ);
    for (int row = 0; row < grid; ++row) {
        for (int col = 0; col < grid; ++col) {
            const double x = minX + (col + 0.5) * width / grid;
            const double z = minZ + (row + 0.5) * depth / grid;
            auto nearest = [&](const std::vector<MapPoint>& team) {
                double best = 1e300;
                for (const auto& point : team) {
                    const double dx = point.x - x;
                    const double dz = point.z - z;
                    best = std::min(best, dx * dx + dz * dz);
                }
                return best;
            };
            const double nearestBlue = nearest(blue);
            const double nearestRed = nearest(red);
            if (nearestBlue < nearestRed) ++out.blueCells;
            else if (nearestRed < nearestBlue) ++out.redCells;
        }
    }
    out.cells = out.blueCells + out.redCells;
    out.blueShare = out.cells > 0
        ? (static_cast<double>(out.blueCells) / out.cells) * 100.0 : 0.0;
    return out;
}

std::string replaySummary(const nlohmann::json& trace)
{
    size_t frames = 0;
    size_t players = 0;
    double seconds = 0.0;
    bool teams[2] = { false, false };
    if (trace.contains("frames") && trace["frames"].is_array()) {
        frames = trace["frames"].size();
        for (const auto& frame : trace["frames"]) {
            if (!frame.is_object()) continue;
            if (frame.contains("t") && frame["t"].is_number())
                seconds = std::max(seconds, frame["t"].get<double>());
            if (!frame.contains("players") || !frame["players"].is_array()) continue;
            players = std::max(players, frame["players"].size());
            for (const auto& player : frame["players"]) {
                if (!player.is_object() || !player.contains("team")) continue;
                if (!player["team"].is_number_integer()) continue;
                const int team = player["team"].get<int>();
                if (team == 0 || team == 1) teams[team] = true;
            }
        }
    }
    char line[160]{};
    const size_t teamCount = (teams[0] ? size_t{ 1 } : size_t{ 0 })
        + (teams[1] ? size_t{ 1 } : size_t{ 0 });
    std::snprintf(line, sizeof(line), "%zu frames, %.1f s, %zu players, %zu teams",
        frames, seconds, players, teamCount);
    return line;
}

bool writeReplay(const std::string& tracePath, const std::string& outPath)
{
    std::ifstream in(tracePath);
    if (!in) {
        std::printf("[replay] cannot read %s\n", tracePath.c_str());
        return false;
    }
    nlohmann::json trace;
    try {
        in >> trace;
    } catch (const std::exception& exc) {
        std::printf("[replay] %s is not valid JSON: %s\n", tracePath.c_str(), exc.what());
        return false;
    }
    const std::string html = replayHtml(trace);
    std::ofstream out(outPath, std::ios::binary);
    if (!out) {
        std::printf("[replay] cannot write %s\n", outPath.c_str());
        return false;
    }
    out << html;
    if (!out.good()) {
        std::printf("[replay] write failed: %s\n", outPath.c_str());
        return false;
    }
    std::printf("[replay] wrote %s\n", outPath.c_str());
    return true;
}

} // namespace app
