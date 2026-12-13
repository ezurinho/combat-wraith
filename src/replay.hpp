#pragma once

#include <nlohmann/json.hpp>

#include <string>

namespace app {

// Build a self-contained, flat HTML replay from a trace JSON object.
std::string replayHtml(const nlohmann::json& trace);

// Read a trace and write the replay page. Returns false with a clear message.
bool writeReplay(const std::string& tracePath, const std::string& outPath);

// One plain line about a trace, for a quick check without writing the page.
std::string replaySummary(const nlohmann::json& trace);

} // namespace app
