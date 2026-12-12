#include "replay.hpp"

#include <cstdio>
#include <fstream>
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

int main(int argc, char** argv)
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
    if (argc == 3 && std::string(argv[1]) == "--write-html") {
        std::ofstream out(argv[2], std::ios::binary);
        out << html;
        return out ? 0 : 1;
    }
    check(html.find("data-replay=\"2\"") != std::string::npos, "frame count is in the page");
    check(html.find("const frames=") != std::string::npos, "frames are embedded");
    check(html.find("made by ezur") != std::string::npos, "signature is present");
    check(html.find("gradient") == std::string::npos, "page has no gradient");
    check(html.find("box-shadow") == std::string::npos, "page has no shadow");
    check(html.find("2026-12-11T20:00:00") != std::string::npos, "capture time is shown");
    check(html.find("id=\"prev\"") != std::string::npos, "previous frame button is present");
    check(html.find("id=\"next\"") != std::string::npos, "next frame button is present");
    check(html.find("Frame 0 / 2") != std::string::npos, "frame counter starts at the first frame");
    check(html.find("id=\"marks\"") != std::string::npos, "time marks are present");
    check(html.find("m.dataset.frame=n") != std::string::npos, "a mark jumps to its frame");
    check(html.find("prev.onclick=()=>stopAt(i-1)") != std::string::npos, "previous button steps one frame back");
    check(html.find("next.onclick=()=>stopAt(i+1)") != std::string::npos, "next button steps one frame forward");

    nlohmann::json hostile = trace;
    hostile["captured"] = "</p><script>alert(1)</script> \"quoted\" & <b>";
    const std::string escaped = app::replayHtml(hostile);
    check(escaped.find("</p><script>alert(1)</script>") == std::string::npos,
          "capture text cannot close the paragraph or open a script");
    check(escaped.find("&lt;/p&gt;&lt;script&gt;alert(1)&lt;/script&gt; &quot;quoted&quot; &amp; &lt;b&gt;") != std::string::npos,
          "capture text is escaped");
    std::printf("[replay-test] all checks passed\n");
    return 0;
}
