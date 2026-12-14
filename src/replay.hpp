#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace app {

struct MapPoint {
    double x = 0.0;
    double z = 0.0;
};

struct MapControl {
    int blueCells = 0;
    int redCells = 0;
    int cells = 0;
    double blueShare = 0.0;
};

// Divide the recorded play area into a square grid. A cell goes to the team
// with the nearest living player. Ties stay uncounted, so a shared point does
// not invent an owner. This is a position proxy, not an objective claim.
MapControl mapControl(const std::vector<MapPoint>& blue,
                      const std::vector<MapPoint>& red,
                      double minX, double maxX, double minZ, double maxZ,
                      int grid = 16);

// Build a self-contained, flat HTML replay from a trace JSON object.
std::string replayHtml(const nlohmann::json& trace);

// Read a trace and write the replay page. Returns false with a clear message.
bool writeReplay(const std::string& tracePath, const std::string& outPath);

// One plain line about a trace, for a quick check without writing the page.
std::string replaySummary(const nlohmann::json& trace);

} // namespace app
