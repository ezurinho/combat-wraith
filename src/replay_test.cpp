#include "replay.hpp"

#include <cstdio>
#include <string>

namespace {

void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("[replay-test] FAIL %s\n", what);
        std::exit(1);
    }
    std::printf("[replay-test] ok   %s\n", what);
}

} // namespace

int main()
{
    nlohmann::json trace = {
        { "captured", "2026-12-11T20:00:00" },
        { "frames", nlohmann::json::array({
            { { "t", 0.0 }, { "players", nlohmann::json::array({
                { { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 0.8 } } }) } },
            { { "t", 0.5 }, { "players", nlohmann::json::array({
                { { "body", { 4.0, 5.0, 6.0 } }, { "team", 1 }, { "health", 0.3 } } }) } }
        }) }
    };
    const std::string html = app::replayHtml(trace);
    check(html.find("data-replay=\"2\"") != std::string::npos, "frame count is in the page");
    check(html.find("const frames=") != std::string::npos, "frames are embedded");
    check(html.find("made by ezur") != std::string::npos, "signature is present");
    check(html.find("gradient") == std::string::npos, "page has no gradient");
    check(html.find("box-shadow") == std::string::npos, "page has no shadow");
    check(html.find("2026-12-11T20:00:00") != std::string::npos, "capture time is shown");
    std::printf("[replay-test] all checks passed\n");
    return 0;
}
