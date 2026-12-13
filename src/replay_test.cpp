#include "replay.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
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
    check(html.find("data-events=\"0\"") != std::string::npos, "a trace without changes has no event marks");
    check(html.find("id=\"dps\"") != std::string::npos, "the damage strip is present");
    check(html.find("data-peak=\"0\"") != std::string::npos, "a trace without damage has a zero peak");
    check(html.find("id=\"damage-share\"") != std::string::npos, "the damage share is present");
    check(html.find("id=\"first-down\"") != std::string::npos, "the first down row is present");
    check(html.find("id=\"first-hit\"") != std::string::npos, "the first hit row is present");
    check(html.find("No shared frames in this trace.") != std::string::npos,
          "a trace without two teams has no man-advantage samples");
    check(html.find("data-blue=\"-1\"") != std::string::npos, "a trace without downs has no blue time");
    check(html.find("data-total=\"0\"") != std::string::npos, "a trace without damage has a zero total");
    check(html.find("No damage in this trace.") != std::string::npos, "a trace without damage has an empty state");

    nlohmann::json eventsTrace = {
        { "captured", "2026-12-12T06:30:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 8.0, 2.0, 3.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 95.0 } },
                nlohmann::json{ { "head", { 4.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 95.0 } },
                nlohmann::json{ { "head", { 8.0, 2.0, 3.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 90.0 } },
                nlohmann::json{ { "head", { 4.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 90.0 } },
                nlohmann::json{ { "head", { 8.0, 2.0, 3.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 90.0 } },
                nlohmann::json{ { "head", { 4.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 0.0 } },
                nlohmann::json{ { "head", { 8.0, 2.0, 3.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } }
        }) }
    };
    const std::string withEvents = app::replayHtml(eventsTrace);
    if (argc == 3) {
        const std::string mode = argv[1];
        if (mode == "--write-html" || mode == "--write-events-html") {
            std::ofstream out(argv[2], std::ios::binary);
            out << (mode == "--write-events-html" ? withEvents : html);
            return out ? 0 : 1;
        }
    }
    check(withEvents.find("data-events=\"2\"") != std::string::npos, "health drop and player down become two events");
    check(withEvents.find("\"type\":\"hit\"") != std::string::npos, "a health drop is a hit event");
    check(withEvents.find("\"type\":\"down\"") != std::string::npos, "a lost player is a down event");
    check(withEvents.find("\"text\":\"blue hit\"") != std::string::npos, "the event names the side");
    check(withEvents.find("id=\"timeline\"") != std::string::npos, "the event timeline is present");
    check(withEvents.find("dataset.event=e.type") != std::string::npos, "the mark keeps its event type");
    check(withEvents.find("timeline.appendChild(b)") != std::string::npos, "the event marks enter the timeline");
    check(withEvents.find("data-peak=\"90\"") != std::string::npos, "the peak damage per second is computed");
    check(withEvents.find("data-buckets=\"4\"") != std::string::npos, "one damage bucket per second");
    check(withEvents.find("id=\"team-health\"") != std::string::npos, "the team health chart is present");
    check(withEvents.find("id=\"first-down\" data-blue=\"3\" data-red=\"-1\"") != std::string::npos,
          "the first down row records the real time");
    check(withEvents.find("blue 3 s &middot; red none") != std::string::npos,
          "the first down row names both sides");
    check(withEvents.find("id=\"down-count\" data-blue=\"1\" data-red=\"0\"") != std::string::npos,
          "the down count adds every down for each team");
    check(withEvents.find("id=\"team-low\" data-blue=\"45\" data-red=\"100\"") != std::string::npos,
          "the lowest health row records each team's closest call");
    check(withEvents.find("blue 45% at 3 s &middot; red 100% at 0 s") != std::string::npos,
          "the lowest health row names both sides and their times");
    check(withEvents.find("downs</span><b>blue 1 &middot; red 0") != std::string::npos,
          "the down count shows both sides");
    check(withEvents.find("id=\"first-hit\" data-blue=\"1\" data-red=\"-1\"") != std::string::npos,
          "the first hit row records the first damage second");
    check(withEvents.find("first hit</span><b>blue 1 s &middot; red none") != std::string::npos,
          "the first hit row names both sides");
    check(withEvents.find("id=\"man-advantage\" data-blue=\"3\" data-red=\"0\" data-samples=\"3\"") != std::string::npos,
          "the man-advantage time counts every shared second");
    check(withEvents.find("blue 3 s") != std::string::npos
              && withEvents.find("red 0 s") != std::string::npos,
          "the man-advantage row shows both sides in seconds");
    check(withEvents.find("data-points=\"4\"") != std::string::npos, "the health chart keeps every sampled frame");
    check(withEvents.find("data-blue-final=\"45\"") != std::string::npos,
          "blue ends at 45 percent of its opening health");
    check(withEvents.find("data-red-final=\"100\"") != std::string::npos,
          "red keeps its opening health");
    check(withEvents.find("class=\"blue\" points=\"") != std::string::npos,
          "blue has a line");
    check(withEvents.find("class=\"red\" points=\"") != std::string::npos,
          "red has a line");
    check(withEvents.find("team health</span><b>blue 45% · red 100%</b>") != std::string::npos,
          "the chart names the final health of both teams");
    check(withEvents.find("peak 90 hp/s") != std::string::npos, "the peak is written in the page");
    check(withEvents.find("90 hp/s at 3 s") != std::string::npos, "the down second carries its damage");
    check(withEvents.find("data-total=\"110\"") != std::string::npos, "the damage share total adds both teams");
    check(withEvents.find(">red</span><div class=\"share-track\"><i style=\"width:100%\"></i></div><b>110 hp &middot; 100%</b>") != std::string::npos,
          "red carries the whole damage share");
    check(withEvents.find(">blue</span><div class=\"share-track\"><i style=\"width:0%\"></i></div><b>0 hp &middot; 0%</b>") != std::string::npos,
          "blue carries no damage share");
    check(withEvents.find("id=\"damage-trade\"") != std::string::npos,
          "the dealt and taken comparison is present");
    check(withEvents.find("data-blue-dealt=\"0\" data-blue-taken=\"110\"") != std::string::npos,
          "blue dealt zero and took the full damage");
    check(withEvents.find("data-red-dealt=\"110\" data-red-taken=\"0\"") != std::string::npos,
          "red dealt the full damage and took zero");
    check(withEvents.find("<b>dealt 0 &middot; taken 110</b>") != std::string::npos,
          "the comparison names blue values");
    check(withEvents.find("<b>dealt 110 &middot; taken 0</b>") != std::string::npos,
          "the comparison names red values");
    check(withEvents.find("id=\"doctor-open\"") != std::string::npos,
          "the setup check button is present");
    check(withEvents.find("id=\"doctor-version\"") != std::string::npos,
          "the setup check shows the installed version");
    check(withEvents.find("id=\"team-spread\"") != std::string::npos,
          "the team-spread block is present");

    nlohmann::json spreadTrace = {
        { "captured", "2026-12-13T08:00:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 2.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 2.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } }
        }) }
    };
    const std::string spreadHtml = app::replayHtml(spreadTrace);
    check(spreadHtml.find("id=\"team-spread\" data-blue=\"4\" data-red=\"2\" data-points=\"2\"") != std::string::npos,
          "team spread measures each team from its living positions");
    check(spreadHtml.find("blue 4 · red 2 units") != std::string::npos,
          "team spread names both numbers");
    check(spreadHtml.find("class=\"blue\" points=\"0,0 100,0 ") != std::string::npos,
          "team spread draws one line per team");
    check(spreadHtml.find("data-peak=\"4\" data-peak-team=\"blue\" data-peak-t=\"0\"") != std::string::npos,
          "the spread card names the widest split and its time");
    check(spreadHtml.find("Widest split: blue 4 units at 0 s.") != std::string::npos,
          "the spread note writes the widest split");

    // A trace that ends mid-second has no damage in the second after its last
    // frame. The bucket list used to add that empty second anyway.
    nlohmann::json shortTrace = {
        { "captured", "2026-12-13T09:00:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 95.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 2.5 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 90.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } }
        }) }
    };
    const std::string shortHtml = app::replayHtml(shortTrace);
    check(shortHtml.find("data-buckets=\"3\"") != std::string::npos,
          "a trace that ends mid-second has no empty trailing bucket");
    check(shortHtml.find("hp/s at 2 s") != std::string::npos,
          "the last damage lands in the last real second");
    check(shortHtml.find("hp/s at 3 s") == std::string::npos,
          "no bucket exists after the last second");

    // A hand-edited timestamp used to decide how many one-second bars the
    // strip had: `t: 100000` meant 100k bars, and a larger number would not
    // finish. The time is clamped and the strip has a hard ceiling.
    nlohmann::json longTrace = {
        { "captured", "2026-12-13T10:00:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 100000.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 90.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } }
        }) }
    };
    const std::string longHtml = app::replayHtml(longTrace);
    check(longHtml.find("data-buckets=\"7200\"") != std::string::npos,
          "a huge timestamp cannot create an unbounded strip");
    check(app::replaySummary(longTrace).find("21600.0 s") != std::string::npos,
          "a huge timestamp is clamped to six hours");

    check(html.find("if(i>=frames.length-1){playing=false;play.textContent='Play';}") != std::string::npos,
          "playback stops on the last frame");
    check(html.find("i=(i+1)%frames.length") == std::string::npos,
          "playback does not jump back to the first frame");
    check(html.find("if(!playing&&frames.length&&i>=frames.length-1)i=0;") != std::string::npos,
          "play from the last frame starts over");

    const nlohmann::json emptyTrace = { { "captured", "2026-12-12T07:00:00" }, { "frames", nlohmann::json::array() } };
    const std::string emptyHtml = app::replayHtml(emptyTrace);
    check(emptyHtml.find("No health samples in this trace.") != std::string::npos,
          "an empty trace has a health empty state");
    check(emptyHtml.find("data-points=\"0\"") != std::string::npos,
          "an empty trace samples no health points");
    check(emptyHtml.find("missing: this trace has no frames") != std::string::npos,
          "the setup check names the missing trace data");
    check(emptyHtml.find("Open a saved trace with at least one frame.") != std::string::npos,
          "the setup check names the cause of missing data");
    check(emptyHtml.find("id=\"team-low\" data-blue=\"-1\" data-red=\"-1\"") != std::string::npos,
          "an empty trace has no lowest-health sample");

    nlohmann::json hostile = trace;
    hostile["captured"] = "</p><script>alert(1)</script> \"quoted\" & <b>";
    const std::string escaped = app::replayHtml(hostile);
    check(escaped.find("</p><script>alert(1)</script>") == std::string::npos,
          "capture text cannot close the paragraph or open a script");
    check(escaped.find("&lt;/p&gt;&lt;script&gt;alert(1)&lt;/script&gt; &quot;quoted&quot; &amp; &lt;b&gt;") != std::string::npos,
          "capture text is escaped");

    // A hand-edited or older trace can carry a string where a number belongs.
    // `json::value` throws on a type mismatch and only falls back when the key
    // is missing, so the builder used to terminate the tool on this input.
    nlohmann::json malformed = {
        { "captured", 42 },
        { "error", nullptr },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", "fast" }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, "x" } }, { "team", "blue" }, { "health", "full" } },
                nlohmann::json{ { "body", { "1", 2.0, 3.0 } }, { "team", 1 }, { "health", 50.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 90.0 } }
            }) } }
        }) }
    };
    bool threw = false;
    std::string malformedHtml;
    try {
        malformedHtml = app::replayHtml(malformed);
    } catch (const std::exception&) {
        threw = true;
    }
    check(!threw, "a malformed trace does not throw");
    check(malformedHtml.find("data-replay=\"2\"") != std::string::npos,
          "a malformed trace keeps its frames");
    check(malformedHtml.find("captured unknown") != std::string::npos,
          "a non-string capture time falls back to unknown");

    const std::string summary = app::replaySummary(eventsTrace);
    check(summary.find("2026-12-12T06:30:00: 4 frames, 3.0 s, 3 players max, "
                       "4 frames with two teams") != std::string::npos,
          "the summary names the length, the players and the shared frames");
    check(summary.find("largest gap 1.0 s") != std::string::npos,
          "the summary names the largest gap between frames");
    check(summary.find("before ") != std::string::npos,
          "the summary says where the largest gap ends");

    // A hand-edited trace can list frames out of order. The real stall is
    // between 4 s and 10 s, not the 10 s jump the file order shows first.
    const nlohmann::json unordered = {
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 } },
            nlohmann::json{ { "t", 10.0 } },
            nlohmann::json{ { "t", 2.0 } },
            nlohmann::json{ { "t", 4.0 } },
        }) }
    };
    const std::string unorderedSummary = app::replaySummary(unordered);
    check(unorderedSummary.find("largest gap 6.0 s before 10.0 s") != std::string::npos,
          "the largest gap follows time order, not file order");

    // A trace that starts late is 3 s long, not 13: the summary used to print
    // the last timestamp as the length. Frames without players are named too.
    const nlohmann::json lateStart = {
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 10.0 } },
            nlohmann::json{ { "t", 12.0 } },
            nlohmann::json{ { "t", 13.0 } },
        }) }
    };
    const std::string lateSummary = app::replaySummary(lateStart);
    check(lateSummary.find("3 frames, 3.0 s") != std::string::npos,
          "the summary measures the span, not the last timestamp");
    check(lateSummary.find("3 frames with no players") != std::string::npos,
          "the summary counts frames without players");

    // A page that is already there must survive a replay that cannot be read.
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "combat-wraith-replay-write";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path page = dir / "replay.html";
    {
        std::ofstream out(page, std::ios::binary);
        out << "previous page";
    }
    const fs::path brokenTrace = dir / "broken.json";
    {
        std::ofstream out(brokenTrace, std::ios::binary);
        out << "{ broken";
    }
    check(!app::writeReplay(brokenTrace.string(), page.string()),
          "an invalid trace is refused");
    std::string keptText;
    {
        std::ifstream kept(page, std::ios::binary);
        keptText.assign(std::istreambuf_iterator<char>(kept), std::istreambuf_iterator<char>());
    }
    check(keptText == "previous page", "a refused replay leaves the previous page");

    const fs::path goodTrace = dir / "trace.json";
    {
        std::ofstream out(goodTrace, std::ios::binary);
        out << eventsTrace.dump();
    }
    check(app::writeReplay(goodTrace.string(), page.string()), "a valid trace writes the page");
    check(!fs::exists(page.string() + ".tmp"), "the replay write leaves no temporary");

    // The page is renamed over its target. Pointed at its own trace, that write
    // destroyed the source and still printed success.
    check(!app::writeReplay(goodTrace.string(), goodTrace.string()),
          "a replay cannot replace the trace it reads");
    std::string traceAfter;
    {
        std::ifstream kept(goodTrace, std::ios::binary);
        traceAfter.assign(std::istreambuf_iterator<char>(kept), std::istreambuf_iterator<char>());
    }
    check(traceAfter == eventsTrace.dump(), "a refused replay leaves the trace intact");

    nlohmann::json failedTrace = eventsTrace;
    failedTrace["error"] = "overlay lost";
    check(app::replaySummary(failedTrace).find(", error: overlay lost") != std::string::npos,
          "the summary names a recorded trace error");
    fs::remove_all(dir);

    std::printf("[replay-test] all checks passed\n");
    return 0;
}
