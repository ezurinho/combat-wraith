#include "replay.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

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
    // Map control is pure math, so these tests drive the real grid with known
    // points. A string match cannot prove that a cell goes to the right team.
    {
        const std::vector<app::MapPoint> blue = { { 0.0, 0.0 } };
        const std::vector<app::MapPoint> red = { { 100.0, 0.0 } };
        const app::MapControl control = app::mapControl(blue, red, 0.0, 100.0, 0.0, 100.0, 16);
        check(control.cells == 256, "map grid decides all 256 cells");
        check(control.blueCells == 128 && control.redCells == 128,
              "map grid splits a midline into equal halves");
        check(std::abs(control.blueShare - 50.0) < 0.001, "map share is 50 percent on a midline");
    }
    {
        const std::vector<app::MapPoint> blue = { { 0.0, 0.0 } };
        const app::MapControl control = app::mapControl(blue, {}, 0.0, 100.0, 0.0, 100.0, 16);
        check(control.cells == 0, "map control needs both teams");
    }
    {
        const std::vector<app::MapPoint> blue = { { 0.0, 0.0 } };
        const std::vector<app::MapPoint> red = { { 100.0, 0.0 } };
        const app::MapControl one = app::mapControl(blue, red, 0.0, 200.0, 0.0, 200.0, 1);
        check(one.cells == 1, "a one-cell grid decides one cell");
        check(one.redCells == 1, "a one-cell grid picks the closer team");
    }
    {
        const std::vector<app::MapPoint> blue = { { 5.0, 5.0 }, { 5.0, 5.0 } };
        const std::vector<app::MapPoint> red = { { 5.0, 5.0 } };
        const app::MapControl control = app::mapControl(blue, red, 0.0, 10.0, 0.0, 10.0, 16);
        check(control.cells == 0, "equal points leave every cell tied and uncounted");
    }
    {
        const std::vector<app::MapPoint> blue = { { 0.0, 0.0 } };
        const std::vector<app::MapPoint> red = { { 1.0, 0.0 } };
        const app::MapControl control = app::mapControl(blue, red, 0.0, 0.0, 0.0, 0.0, 16);
        check(control.cells == 256, "a zero-size map still decides every cell");
        check(control.blueCells == 256, "the closer team owns a zero-size map");
    }
    {
        const std::vector<app::MapPoint> blue = { { -50.0, 0.0 } };
        const std::vector<app::MapPoint> red = { { 150.0, 0.0 } };
        const app::MapControl control = app::mapControl(blue, red, 0.0, 100.0, 0.0, 100.0, 16);
        check(control.blueCells == 128 && control.redCells == 128,
              "points outside the bounds still map by distance");
    }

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
    check(html.find("id=\"damage-lead\" data-final=\"0\" data-peak=\"0\" data-points=\"0\"") != std::string::npos,
          "a trace without damage has an empty damage lead");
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
    check(withEvents.find("id=\"alive-count\" data-blue-start=\"2\" data-red-start=\"1\" data-blue-end=\"1\" data-red-end=\"1\" data-points=\"2\" data-changes=\"2\"") != std::string::npos,
          "the alive chart records the first and last count");
    check(withEvents.find("alive players</span><b>blue 2 &rarr; 1 &middot; red 1</b>") != std::string::npos,
          "the alive chart names both teams");
    check(withEvents.find("<polyline class=\"blue\" points=\"0,5 0,5 100,5 100,50\"") != std::string::npos,
          "the alive chart draws a step for a down");
    check(withEvents.find("<line class=\"down\" x1=\"100\" y1=\"0\" x2=\"100\" y2=\"100\">") != std::string::npos,
          "a down gets a dashed mark on the chart");
    check(withEvents.find("<td>3 s</td><td>1</td><td>1</td>") != std::string::npos,
          "the alive table keeps the down sample");
    check(withEvents.find("id=\"doctor-alive\">ready: 2 changes<") != std::string::npos,
          "the setup check reads the alive chart");
    check(withEvents.find("id=\"health-control\" data-blue=\"0\" data-red=\"3\" data-even=\"1\" data-seconds=\"4\"") != std::string::npos,
          "health control counts one segment per recorded second");
    check(withEvents.find("health control</span><b>blue 0 s &middot; red 3 s &middot; even 1 s</b>") != std::string::npos,
          "health control names both teams and the even second");
    check(withEvents.find("title=\"3 s: blue 45%, red 100%\"") != std::string::npos,
          "the last control segment carries its health shares");
    check(withEvents.find("<td>3 s</td><td>45%</td><td>100%</td><td>red</td>") != std::string::npos,
          "the control table keeps every second and its winner");
    check(withEvents.find("<caption>Health control seconds</caption>") != std::string::npos,
          "the control table has a caption");
    check(withEvents.find("id=\"doctor-control\">ready: 4 seconds<") != std::string::npos,
          "the setup check reads the health control strip");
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
    check(spreadHtml.find("data-peak=\"4\" data-peak-team=\"blue\" data-peak-t=\"0\"") != std::string::npos,
          "the spread card names the widest split and its time");
    check(spreadHtml.find("Widest split: blue 4 units at 0 s.") != std::string::npos,
          "the spread note writes the widest split");
    check(spreadHtml.find("class=\"blue\" points=\"0,3 100,3 ") != std::string::npos,
          "team spread draws one line per team");
    check(html.find("id=\"team-pressure\"") != std::string::npos,
          "the team pressure chart is present");
    check(html.find("id=\"health-control\" data-blue=\"0\" data-red=\"0\" data-even=\"0\" data-seconds=\"0\"") != std::string::npos,
          "a one-sided trace has no health control seconds");
    check(html.find("id=\"doctor-control\">missing: both teams need one shared frame<") != std::string::npos,
          "the setup check names a missing health control strip");
    check(html.find("Both teams need one living player in one frame.") != std::string::npos,
          "a one-sided trace has a pressure empty state");
    check(html.find("id=\"alive-count\" data-blue-start=\"0\" data-red-start=\"0\" data-blue-end=\"0\" data-red-end=\"0\" data-points=\"0\" data-changes=\"0\"") != std::string::npos,
          "a one-sided trace has no alive samples");
    check(withEvents.find("id=\"team-pressure\" data-blue=\"7\" data-red=\"7\" data-points=\"4\"") != std::string::npos,
          "team pressure measures each living player to the nearest enemy");
    check(withEvents.find("id=\"damage-lead\" data-final=\"-110\" data-peak=\"-110\" data-points=\"4\"") != std::string::npos,
          "damage lead records the final red lead and its peak");
    check(withEvents.find("damage lead</span><b>red +110 hp &middot; peak red +110 hp</b>") != std::string::npos,
          "damage lead names the side and the peak");
    check(withEvents.find("<polyline class=\"lead\" points=\"") != std::string::npos,
          "damage lead draws one flat line");
    check(withEvents.find("<line class=\"zero\" x1=\"0\" y1=\"50\"") != std::string::npos,
          "damage lead draws the even line");
    check(withEvents.find("blue 7 · red 7 units") != std::string::npos,
          "team pressure names both numbers");
    check(withEvents.find("id=\"map-control\" data-blue=\"50\" data-red=\"50\" data-points=\"4\"") != std::string::npos,
          "map control records the final share and every sample");
    check(withEvents.find("<table><caption>Map control samples</caption>") != std::string::npos,
          "map control has an accessible data table");
    check(withEvents.find("id=\"cells\"") != std::string::npos,
          "the map cell toggle is present");
    check(withEvents.find("id=\"cells-count\"") != std::string::npos,
          "the live map cell count is present");
    check(withEvents.find("map cells off") != std::string::npos,
          "map cells start off");
    check(withEvents.find("showCells") != std::string::npos,
          "the toggle drives the map cell overlay");
    check(withEvents.find("rgba(121,167,255") != std::string::npos,
          "blue map cells use the blue ink");
    check(withEvents.find("id=\"swing\" data-hp=\"110\" data-side=\"red\" data-start=\"0\" data-end=\"3\" data-start-frame=\"0\" data-end-frame=\"3\"") != std::string::npos,
          "the largest swing names its side, values and frames");
    check(withEvents.find("id=\"swing-jump\" type=\"button\" data-frame=\"3\"") != std::string::npos,
          "the swing has a button that jumps to its end frame");
    check(withEvents.find("id=\"doctor-swing\">ready: red +110 hp from 0 s to 3 s<") != std::string::npos,
          "the setup check reads the largest swing");
    check(html.find("id=\"swing\" data-hp=\"0\" data-side=\"none\"") != std::string::npos,
          "a trace without damage has no swing");
    check(html.find("id=\"doctor-swing\">missing: no damage<") != std::string::npos,
          "the setup check names the missing swing data");
    check(withEvents.find("id=\"lead-time\" data-blue=\"") != std::string::npos,
          "time in lead names the blue share");
    check(withEvents.find("class=\"leadtime-bar\"") != std::string::npos,
          "time in lead draws a share bar");
    check(withEvents.find("id=\"doctor-lead-time\">ready: blue ") != std::string::npos,
          "the setup check reads the time in lead");
    check(html.find("id=\"lead-time\" data-blue=\"0\" data-red=\"0\" data-even=\"0\"") != std::string::npos,
          "a trace without damage has no time in lead");
    check(html.find("id=\"doctor-lead-time\">missing: no damage<") != std::string::npos,
          "the setup check names the missing time in lead");

    nlohmann::json halfTrace = {
        { "captured", "2026-12-14T09:00:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 2.0, 3.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 2.0, 3.0 } }, { "team", 1 }, { "health", 60.0 } }
            }) } },
            nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 1.0, 2.0, 3.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 2.0, 3.0 } }, { "team", 1 }, { "health", 40.0 } }
            }) } }
        }) }
    };
    const std::string halfHtml = app::replayHtml(halfTrace);
    check(halfHtml.find("id=\"halfhp\" data-side=\"red\" data-at=\"2\"") != std::string::npos,
          "half health names the first red second at half health");
    check(halfHtml.find("half health</span><b>red 2 s</b>") != std::string::npos,
          "half health shows one large number");
    check(halfHtml.find("id=\"doctor-half\">ready: red at 2 s<") != std::string::npos,
          "the setup check reads half health");
    check(html.find("id=\"halfhp\" data-side=\"none\"") != std::string::npos,
          "a trace without damage has no half health");
    check(html.find("id=\"doctor-half\">missing: no team at half health<") != std::string::npos,
          "the setup check names missing half health");
    check(halfHtml.find("id=\"longest-lead\" data-side=\"blue\" data-seconds=\"1\"") != std::string::npos,
          "the longest lead names the blue stretch");
    check(halfHtml.find("longest lead</span><b>blue 1 s</b>") != std::string::npos,
          "the longest lead shows one large number");
    check(halfHtml.find("id=\"doctor-longest\">ready: blue 1 s<") != std::string::npos,
          "the setup check reads the longest lead");
    check(html.find("id=\"longest-lead\" data-side=\"none\"") != std::string::npos,
          "a trace without damage has no longest lead");
    check(html.find("id=\"doctor-longest\">missing: no damage<") != std::string::npos,
          "the setup check names the missing longest lead");
    check(html.find("id=\"comebacks\" data-blue=\"0\" data-red=\"0\" data-total=\"0\" data-first=\"-1\"") != std::string::npos,
          "a trace without damage has no comebacks");
    check(html.find("comebacks</span><b>none</b>") != std::string::npos,
          "a trace without damage says no comeback");
    check(html.find("id=\"doctor-comebacks\">missing: no damage<") != std::string::npos,
          "the setup check names the missing comeback data");
    check(withEvents.find("id=\"comebacks\" data-blue=\"0\" data-red=\"0\" data-total=\"0\" data-first=\"-1\"") != std::string::npos,
          "a lead that never changes is not a comeback");
    check(withEvents.find("comebacks</span><b>no lead change</b>") != std::string::npos,
          "a one-sided fight says the lead never changed");
    check(withEvents.find("One side held the damage lead for the whole trace.") != std::string::npos,
          "a one-sided fight explains the empty comeback card");
    check(withEvents.find("id=\"doctor-comebacks\">ready: no lead change<") != std::string::npos,
          "the setup check reports a lead with no comeback");
    check(withEvents.find("Showing ") == std::string::npos,
          "a short trace shows every health control second");

    // Two lead swaps, then one back: blue takes the lead back twice, red once.
    const nlohmann::json comebackTrace = {
        { "captured", "2026-12-14T10:00:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 80.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 80.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 40.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 20.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 40.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 4.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 20.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 0.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 40.0 } }
            }) } }
        }) }
    };
    const std::string comebackHtml = app::replayHtml(comebackTrace);
    check(comebackHtml.find("id=\"comebacks\" data-blue=\"2\" data-red=\"1\" data-total=\"3\" data-first=\"2\"") != std::string::npos,
          "comebacks count each side and keep the first time");
    check(comebackHtml.find("comebacks</span><b>blue 2 &middot; red 1</b>") != std::string::npos,
          "the comeback card names both counts");
    check(comebackHtml.find("Blue came back at 2 s and 4 s. Red came back at 3 s.") != std::string::npos,
          "the comeback card names every time");
    check(comebackHtml.find("id=\"doctor-comebacks\">ready: blue 2 &middot; red 1<") != std::string::npos,
          "the setup check reads the comeback count");
    check(comebackHtml.find("aria-label=\"Comebacks: blue 2, red 1\"") != std::string::npos,
          "the comeback card has a text label");

    // One swap each way: the count is level, so the card says tied.
    const nlohmann::json tieTrace = {
        { "captured", "2026-12-14T10:05:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 80.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 80.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 40.0 } }
            }) } },
            nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 20.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 40.0 } }
            }) } }
        }) }
    };
    const std::string tieHtml = app::replayHtml(tieTrace);
    check(tieHtml.find("id=\"comebacks\" data-blue=\"1\" data-red=\"1\" data-total=\"2\" data-first=\"2\"") != std::string::npos,
          "one comeback each is a tied count");
    check(tieHtml.find("comebacks</span><b>tied 1 each</b>") != std::string::npos,
          "a level comeback count says tied");
    check(tieHtml.find("Blue came back at 2 s. Red came back at 3 s.") != std::string::npos,
          "a tied count still names both times");
    check(tieHtml.find("id=\"doctor-comebacks\">ready: tied 1 each<") != std::string::npos,
          "the setup check reports the tie");

    // Both sides lose the same health on every sample. Nobody leads, so the
    // card must not say that one side held the lead.
    const nlohmann::json evenTrace = {
        { "captured", "2026-12-14T10:07:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 90.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 90.0 } }
            }) } },
            nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 80.0 } },
                nlohmann::json{ { "head", { 0.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 80.0 } }
            }) } }
        }) }
    };
    const std::string evenHtml = app::replayHtml(evenTrace);
    check(evenHtml.find("id=\"comebacks\" data-blue=\"0\" data-red=\"0\" data-total=\"0\" data-first=\"-1\"") != std::string::npos,
          "equal damage on both sides has no comeback");
    check(evenHtml.find("comebacks</span><b>even</b>") != std::string::npos,
          "equal damage says the lead stayed even");
    check(evenHtml.find("The damage lead stayed even in this trace.") != std::string::npos,
          "equal damage explains the even card");
    check(evenHtml.find("id=\"doctor-comebacks\">ready: damage stayed even<") != std::string::npos,
          "the setup check reports an even damage lead");

    // A fight longer than the 120-second strip keeps the cap and says so.
    nlohmann::json longTrace = {
        { "captured", "2026-12-14T10:10:00" },
        { "frames", nlohmann::json::array() }
    };
    for (int k = 0; k < 200; ++k) {
        longTrace["frames"].push_back({ { "t", static_cast<double>(k) }, { "players",
            nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 },
                    { "health", 100.0 - static_cast<double>(k) * 0.1 } }
            }) } });
    }
    const std::string longHtml = app::replayHtml(longTrace);
    check(longHtml.find("id=\"health-control\" data-blue=\"") != std::string::npos
              && longHtml.find("data-seconds=\"120\"") != std::string::npos,
          "a long trace caps the health control strip at 120 seconds");
    check(longHtml.find("Showing 120 of 200 recorded seconds.") != std::string::npos,
          "the control note names the seconds it left out");

    check(withEvents.find("<td>0 s</td><td>68.8%</td><td>31.2%</td>") != std::string::npos,
          "map control table keeps the real first sample");
    check(withEvents.find("id=\"shortcuts\"") != std::string::npos,
          "the page names the keyboard shortcuts");
    check(withEvents.find("aria-label=\"Replay frame\"") != std::string::npos,
          "the scrubber has a real label");
    check(spreadHtml.find("id=\"alive-count\" data-blue-start=\"2\" data-red-start=\"2\" data-blue-end=\"2\" data-red-end=\"2\" data-points=\"1\" data-changes=\"1\"") != std::string::npos,
          "the alive chart stays flat when every player lives");
    check(spreadHtml.find("alive players</span><b>blue 2 &middot; red 2</b>") != std::string::npos,
          "a flat alive chart names both counts");
    check(spreadHtml.find("id=\"team-pressure\" data-blue=\"2.4\" data-red=\"2.4\" data-points=\"2\"") != std::string::npos,
          "team pressure works with two players on each side");
    check(spreadHtml.find("id=\"health-control\" data-blue=\"0\" data-red=\"0\" data-even=\"2\" data-seconds=\"2\"") != std::string::npos,
          "a full-health trace keeps every second even");
    check(spreadHtml.find("id=\"doctor-control\">ready: 2 seconds<") != std::string::npos,
          "the setup check reads a two-second health control strip");
    check(spreadHtml.find("id=\"team-pressure\"") != std::string::npos
              && spreadHtml.find("Average distance to the nearest enemy") != std::string::npos,
          "team pressure draws a labelled line chart");
    if (argc == 3 && std::string(argv[1]) == "--write-spread-html") {
        std::ofstream out(argv[2], std::ios::binary);
        out << spreadHtml;
        return out ? 0 : 1;
    }

    if (argc == 3 && std::string(argv[1]) == "--write-comeback-html") {
        std::ofstream out(argv[2], std::ios::binary);
        out << comebackHtml;
        return out ? 0 : 1;
    }

    const nlohmann::json emptyTrace = { { "captured", "2026-12-12T07:00:00" }, { "frames", nlohmann::json::array() } };
    const std::string emptyHtml = app::replayHtml(emptyTrace);
    check(emptyHtml.find("No health samples in this trace.") != std::string::npos,
          "an empty trace has a health empty state");
    check(emptyHtml.find("data-points=\"0\"") != std::string::npos,
          "an empty trace samples no health points");
    check(emptyHtml.find("missing: this trace has no frames") != std::string::npos,
          "the setup check names the missing trace data");
    check(emptyHtml.find("id=\"alive-count\" data-blue-start=\"0\" data-red-start=\"0\" data-blue-end=\"0\" data-red-end=\"0\" data-points=\"0\" data-changes=\"0\"") != std::string::npos,
          "an empty trace has no alive samples");
    check(emptyHtml.find("No frames in this trace.") != std::string::npos,
          "the alive chart names the empty trace");
    check(emptyHtml.find("id=\"doctor-alive\">missing: no frames<") != std::string::npos,
          "the setup check names a missing alive chart");
    check(emptyHtml.find("id=\"health-control\" data-blue=\"0\" data-red=\"0\" data-even=\"0\" data-seconds=\"0\"") != std::string::npos,
          "an empty trace has no health control seconds");
    check(emptyHtml.find("id=\"doctor-control\">missing: both teams need one shared frame<") != std::string::npos,
          "the setup check names the missing health control data");
    check(emptyHtml.find("id=\"swing\" data-hp=\"0\" data-side=\"none\"") != std::string::npos,
          "an empty trace has no swing");
    check(emptyHtml.find("id=\"doctor-swing\">missing: no damage<") != std::string::npos,
          "the setup check names the missing swing in an empty trace");
    check(emptyHtml.find("Open a saved trace with at least one frame.") != std::string::npos,
          "the setup check names the cause of missing data");
    check(emptyHtml.find("id=\"map-control\" data-blue=\"\" data-red=\"\" data-points=\"0\"") != std::string::npos,
          "map control has an empty state");
    check(emptyHtml.find("Both teams need one living player in one frame.") != std::string::npos,
          "map control names the missing teams");

    // A trace that ends mid-second has no damage in the second after its last
    // frame. The bucket list used to add that empty second anyway.
    nlohmann::json shortTrace = {
        { "captured", "2026-12-14T09:00:00" },
        { "frames", nlohmann::json::array({
            { { "t", 0.0 }, { "players", nlohmann::json::array({
                { { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                { { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } } }) } },
            { { "t", 1.0 }, { "players", nlohmann::json::array({
                { { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 95.0 } },
                { { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } } }) } },
            { { "t", 2.5 }, { "players", nlohmann::json::array({
                { { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 90.0 } },
                { { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } } }) } }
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
    // finish. The strip has a hard ceiling.
    nlohmann::json hugeTrace = {
        { "captured", "2026-12-14T10:00:00" },
        { "frames", nlohmann::json::array({
            { { "t", 0.0 }, { "players", nlohmann::json::array({
                { { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                { { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } } }) } },
            { { "t", 100000.0 }, { "players", nlohmann::json::array({
                { { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 90.0 } },
                { { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } } }) } }
        }) }
    };
    check(app::replayHtml(hugeTrace).find("data-buckets=\"7200\"") != std::string::npos,
          "a huge timestamp cannot create an unbounded strip");

    // Lowest health: the closest each team came to a wipe, as a share of its
    // own opening health.
    nlohmann::json lowTrace = {
        { "captured", "2026-12-14T11:00:00" },
        { "frames", nlohmann::json::array({
            { { "t", 0.0 }, { "players", nlohmann::json::array({
                { { "team", 0 }, { "health", 100.0 } },
                { { "team", 1 }, { "health", 100.0 } } }) } },
            { { "t", 1.0 }, { "players", nlohmann::json::array({
                { { "team", 0 }, { "health", 40.0 } },
                { { "team", 1 }, { "health", 90.0 } } }) } },
            { { "t", 2.0 }, { "players", nlohmann::json::array({
                { { "team", 0 }, { "health", 50.0 } },
                { { "team", 1 }, { "health", 90.0 } } }) } }
        }) }
    };
    const std::string lowHtml = app::replayHtml(lowTrace);
    check(lowHtml.find("id=\"team-spread\"") != std::string::npos, "the low trace still builds the space section");
    check(lowHtml.find("id=\"team-low\" data-blue=\"40\" data-red=\"90\" data-blue-t=\"1\" data-red-t=\"1\"") != std::string::npos,
          "the lowest-health row keeps each team's minimum and its time");
    check(lowHtml.find("lowest health</span><b>blue 40% at 1 s &middot; red 90% at 1 s") != std::string::npos,
          "the lowest-health row names both sides");
    const std::string noneHtml = app::replayHtml(trace);
    check(noneHtml.find("id=\"team-low\" data-blue=\"-1\" data-red=\"-1\"") != std::string::npos,
          "a one-sided trace has no lowest-health sample");

    check(html.find("id=\"prev-event\"") != std::string::npos, "the previous event button is present");
    check(html.find("id=\"next-event\"") != std::string::npos, "the next event button is present");
    check(html.find("function eventFrame(dir)") != std::string::npos, "event jumps find the next event frame");
    check(html.find("function stepEvent(dir)") != std::string::npos, "the event stepper stops on an event frame");
    check(html.find("paintEventButtons();paintDownButtons();paintBookmarkButton();paintEventList();}") != std::string::npos, "the event, down and bookmark buttons follow the frame");
    check(html.find("id=\"speed\"") != std::string::npos, "the playback speed select is present");
    check(html.find("<option value=\"0.5\">") != std::string::npos && html.find("<option value=\"4\">") != std::string::npos, "the speed select offers half and four times");
    check(html.find("window.__replaySpeedMs=()=>80/speed;") != std::string::npos, "the frame interval reads the speed");
    check(html.find("if(now-last>80/speed)") != std::string::npos, "playback advances faster at a higher speed");
    check(html.find("if(speedSel)speedSel.onchange=()=>{speed=Number(speedSel.value)||1;") != std::string::npos, "the speed select changes the speed");
    check(html.find("data-rgb=\"1\"") != std::string::npos, "the page opens with the RGB accent on");
    check(html.find("@property --cw-hue") != std::string::npos, "the RGB accent animates one hue property");
    check(html.find("@keyframes cw-hue{to{--cw-hue:570deg}}") != std::string::npos, "the hue keyframes are present");
    check(html.find("html[data-rgb=\"1\"]{animation:cw-hue 10s linear infinite}") != std::string::npos, "the hue animation runs while RGB is on");
    check(html.find("id=\"rgb\"") != std::string::npos && html.find("aria-pressed=\"true\" title=\"Animate the accent hue (C)\">RGB") != std::string::npos, "the RGB toggle starts pressed");
    check(html.find("if(event.key==='c'||event.key==='C')") != std::string::npos, "C toggles RGB");
    check(html.find("else if(event.key===']'){event.preventDefault();stepEvent(1);}") != std::string::npos, "the right bracket jumps to the next event");
    check(html.find("transition:background-color .16s ease,color .16s ease,transform .14s ease,opacity .14s ease") != std::string::npos, "hover motion uses short transform and opacity transitions");
    check(html.find("@media(prefers-reduced-motion:reduce){*,*::before,*::after{transition:none!important;animation:none!important}html[data-rgb=\"1\"]{animation:none!important}") != std::string::npos, "reduce-motion stops the RGB hue and the transitions");
    check(html.find("button,select{min-height:40px}button.mark{min-height:32px}") != std::string::npos,
          "primary replay controls keep a 40 px touch target");
    check(html.find(".facts span,.kicker,.byline,.leadtime-head,footer,#export-status,#snapshot-status{font-size:12px}") != std::string::npos,
          "small labels stay at 12 px or more");
    check(html.find("::selection{background:var(--blue);color:#0d1115}") != std::string::npos,
          "text selection uses the blue ink");
    check(html.find("gradient") == std::string::npos, "the new controls add no gradient");
    check(html.find("if(i>=frames.length-1){if(loop){i=0;last=now;}else{setPlaying(false);}}") != std::string::npos,
          "playback stops on the last frame unless loop is on");
    check(html.find("i=(i+1)%frames.length") == std::string::npos,
          "playback does not jump back to the first frame");
    check(html.find("if(!playing&&frames.length&&i>=frames.length-1)i=0;") != std::string::npos,
          "play from the last frame starts over");

    check(html.find("id=\"bookmark\" type=\"button\" aria-pressed=\"false\" title=\"Save this frame as a bookmark (B)\">bookmark</button>") != std::string::npos,
          "the bookmark button is present with a lowercase label");
    check(html.find("id=\"keys-open\"") != std::string::npos && html.find(">keys</button>") != std::string::npos,
          "the keys button is present with a lowercase label");
    check(html.find("id=\"bookmarks\" data-count=\"0\"") != std::string::npos,
          "the bookmark row starts empty and counts its entries");
    check(html.find("id=\"keys-help\" hidden role=\"dialog\"") != std::string::npos,
          "the keyboard key list starts hidden");
    check(html.find("<dt>[ / ]</dt><dd>previous or next event</dd>") != std::string::npos,
          "the key list names the event keys");
    check(html.find("id=\"doctor-bookmarks\"") != std::string::npos,
          "the setup check carries the bookmark count");
    check(html.find("function toggleBookmark()") != std::string::npos && html.find("function paintBookmarks()") != std::string::npos,
          "bookmarks are saved, painted and toggled in the page");
    check(html.find("localStorage.getItem(bookmarkKey)") != std::string::npos && html.find("localStorage.setItem(bookmarkKey") != std::string::npos,
          "bookmarks survive a reload through localStorage");
    check(html.find("bookmarkBtn.setAttribute('aria-pressed',String(on))") != std::string::npos,
          "the bookmark button shows whether this frame is saved");
    check(html.find("paintShare(f);paintEventButtons();paintDownButtons();paintBookmarkButton();paintEventList();}") != std::string::npos,
          "the bookmark button follows the drawn frame");
    check(html.find("function openKeys()") != std::string::npos && html.find("function closeKeys()") != std::string::npos,
          "the key list opens and closes in the page");
    check(html.find("if(event.key==='Escape'){if(keysHelp&&!keysHelp.hidden){event.preventDefault();closeKeys();return;}if(themesHelp&&!themesHelp.hidden){event.preventDefault();closeThemes();}return;}") != std::string::npos,
          "escape closes the key list or the themes panel before the button guard");
    check(html.find("if(event.key==='?'){event.preventDefault();toggleKeys();}") != std::string::npos,
          "the question mark opens and closes the key list");
    check(html.find("else if((event.key==='b'||event.key==='B')&&(!keysHelp||keysHelp.hidden))") != std::string::npos,
          "B toggles a bookmark while the key list is closed");
    check(html.find("html[data-rgb=\"1\"] #bookmark[aria-pressed=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%)") != std::string::npos,
          "an active bookmark takes the RGB accent hue");
    check(html.find(">bookmark</button>") != std::string::npos && html.find(">close</button>") != std::string::npos && html.find("Bookmark</button>") == std::string::npos,
          "the new control labels stay lowercase");
    check(html.find(".keys-help[hidden]{display:none}") != std::string::npos,
          "the key list is hidden by the hidden attribute");
    check(html.find("box-shadow") == std::string::npos && html.find("radial-gradient") == std::string::npos,
          "the bookmark row and key list add no shadow or gradient");

    check(html.find("id=\"roster\" data-rows=\"0\" data-blue=\"0\" data-red=\"0\"") != std::string::npos,
          "the roster card starts empty and counts each side");
    check(html.find("id=\"roster-rows\"") != std::string::npos && html.find("id=\"roster-count\"") != std::string::npos,
          "the roster table and its count are present");
    check(html.find("<th scope=\"col\">player</th><th scope=\"col\">health</th><th scope=\"col\">nearest enemy</th>") != std::string::npos,
          "the roster names its columns in lowercase");
    check(html.find("function paintRoster(f)") != std::string::npos && html.find("function rosterNearest(") != std::string::npos,
          "the roster is painted from the current frame");
    check(html.find("paintRoster(f);paintShare(f);paintEventButtons();paintDownButtons();paintBookmarkButton();paintEventList();}") != std::string::npos,
          "the roster follows the drawn frame");
    check(html.find("id=\"doctor-roster\"") != std::string::npos,
          "the setup check carries the roster row");
    check(html.find("no players in this frame") != std::string::npos,
          "an empty frame gets an empty roster row");
    check(html.find("The trace has no player ids, so rows are numbered per side in recorded order") != std::string::npos,
          "the roster states the trace limit");
    check(html.find("tr.dataset.nearest=enemy<0?'-1':enemy.toFixed(1)") != std::string::npos,
          "each roster row exposes the nearest enemy distance");
    check(html.find("box-shadow") == std::string::npos && html.find("gradient") == std::string::npos,
          "the roster adds no shadow or gradient");

    check(withEvents.find("id=\"closest\" data-distance=\"4\" data-time=\"0\" data-frame=\"0\" data-blue-slot=\"2\" data-red-slot=\"1\"") != std::string::npos,
          "the closest fight names the smallest recorded distance and its pair");
    check(withEvents.find("id=\"closest-jump\" type=\"button\" data-frame=\"0\"") != std::string::npos,
          "the closest fight has a button that jumps to its frame");
    check(withEvents.find("id=\"doctor-closest\">ready: 4 units at 0 s<") != std::string::npos,
          "the setup check reads the closest fight");
    check(html.find("id=\"closest\" data-distance=\"-1\" data-time=\"-1\" data-frame=\"-1\" data-blue-slot=\"-1\" data-red-slot=\"-1\"") != std::string::npos,
          "a trace without two sides has no closest fight");
    check(html.find("id=\"doctor-closest\">missing: no opposing living pair<") != std::string::npos,
          "the setup check names the missing closest fight data");
    check(emptyHtml.find("No opposing living pair in this trace.") != std::string::npos,
          "an empty trace has a closest fight empty state");
    check(html.find("const closestJump=document.getElementById('closest-jump');if(closestJump)closestJump.onclick=()=>stopAt(Number(closestJump.dataset.frame));") != std::string::npos,
          "the closest fight jump button follows its recorded frame");
    check(html.find(".closest-note{margin:7px 0 0;color:var(--muted);font-size:13px}") != std::string::npos,
          "the closest fight uses the flat card style");

    // Movement and top zone: a fixture where blue walks 5 units along x and
    // red steps 2 units along z, then both hold still. The grid bounds are
    // x 0..10 and z 0..2, so blue holds cell I1 (x 5) and red holds P16 (z 2).
    const nlohmann::json moveTrace = {
        { "captured", "2026-12-13T09:00:00" },
        { "frames", nlohmann::json::array({
            nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 10.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 0.5 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 10.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 10.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } },
            nlohmann::json{ { "t", 1.5 }, { "players", nlohmann::json::array({
                nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                nlohmann::json{ { "head", { 10.0, 0.0, 2.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } }
        }) }
    };
    const std::string moveHtml = app::replayHtml(moveTrace);
    if (argc == 3 && std::string(argv[1]) == "--write-move-html") {
        std::ofstream out(argv[2], std::ios::binary);
        out << moveHtml;
        return out ? 0 : 1;
    }
    check(moveHtml.find("id=\"movement\" data-blue=\"5\" data-red=\"2\" data-blue-speed=\"3.3\" data-red-speed=\"1.3\" data-distance=\"5\" data-side=\"blue\" data-slot=\"1\" data-time=\"0.5\" data-frame=\"1\"") != std::string::npos,
          "movement sums the recorded path per side and names the fastest step");
    check(moveHtml.find("<span>movement</span><b>blue 5 · red 2 units</b>") != std::string::npos,
          "the movement card names both distances");
    check(moveHtml.find("Fastest step: blue 1 moved 5 units in 0.5 s (10 units/s) at 0.5 s.") != std::string::npos,
          "the movement note writes the fastest step and its speed");
    check(moveHtml.find("id=\"move-jump\" type=\"button\" data-frame=\"1\">Jump to 0.5 s<") != std::string::npos,
          "the movement card has a button that jumps to the fastest step");
    check(moveHtml.find("const moveJump=document.getElementById('move-jump');if(moveJump)moveJump.onclick=()=>stopAt(Number(moveJump.dataset.frame));") != std::string::npos,
          "the movement jump button follows its recorded frame");
    check(moveHtml.find("id=\"doctor-move\">ready: blue 5 units · red 2 units<") != std::string::npos,
          "the setup check reads the movement totals");
    check(moveHtml.find("id=\"hot-zone\" data-blue-zone=\"I1\" data-blue-seconds=\"1\" data-red-zone=\"P16\" data-red-seconds=\"1\" data-grid=\"16\"") != std::string::npos,
          "the top zone names one grid cell per side and its seconds");
    check(moveHtml.find("<span>top zone</span><b>blue I1 1 s · red P16 1 s</b>") != std::string::npos,
          "the top zone card reads the cell names and seconds");
    check(moveHtml.find("id=\"doctor-zone\">ready: blue I1 1 s · red P16 1 s<") != std::string::npos,
          "the setup check reads the top zone");
    check(moveHtml.find("box-shadow") == std::string::npos && moveHtml.find("gradient") == std::string::npos,
          "the movement and zone cards add no shadow or gradient");
    check(html.find("No side kept the same living players across two frames.") != std::string::npos,
          "a trace with one side per frame explains the missing movement");
    check(html.find("id=\"doctor-move\">missing: no movement between frames<") != std::string::npos,
          "the setup check names the missing movement data");
    check(withEvents.find("<span>movement</span><b>no movement</b>") != std::string::npos
              && withEvents.find("No player moved between recorded frames.") != std::string::npos,
          "a static trace says no player moved");
    check(withEvents.find("id=\"doctor-move\">missing: no movement between frames<") != std::string::npos,
          "a static trace has no movement in the setup check");
    check(emptyHtml.find("id=\"hot-zone\" data-blue-zone=\"none\" data-blue-seconds=\"0\" data-red-zone=\"none\" data-red-seconds=\"0\" data-grid=\"16\"") != std::string::npos
              && emptyHtml.find("<span>top zone</span><b>no zones</b>") != std::string::npos,
          "an empty trace has a zone empty state");
    check(emptyHtml.find("id=\"doctor-zone\">missing: no zones<") != std::string::npos,
          "the setup check names the missing zones");
    check(emptyHtml.find("id=\"movement\" data-blue=\"0\" data-red=\"0\"") != std::string::npos
              && emptyHtml.find("Fewer than two frames in this trace.") != std::string::npos,
          "an empty trace has a movement empty state");

    // Drill plan: four recorded mistakes become four drills, each pointing
    // back to the frame that produced it. The profile inputs persist under
    // cw-aim-profile and the copy action reports its result.
    check(withEvents.find("id=\"drill-plan\" data-drills=\"4\" data-sens=\"30\" data-fov=\"90\"") != std::string::npos,
          "the drill plan counts the four compiled drills and carries the default profile");
    check(withEvents.find("<span>drill plan</span><b id=\"drill-head\">4 drills · sens 30 · fov 90</b>") != std::string::npos,
          "the drill plan head names the count and the default profile");
    check(withEvents.find("<li class=\"drill-item\" data-drill=\"0\" data-frame=\"3\"><div class=\"drill-top\"><b>pre-aim first contact</b><span>4 min</span>") != std::string::npos,
          "the biggest drop compiles into the pre-aim drill at its frame");
    check(withEvents.find("biggest drop: blue 2 lost 90 hp at 3 s.") != std::string::npos
              && withEvents.find("id=\"drill-jump-0\" type=\"button\" data-frame=\"3\">Jump to 3 s<") != std::string::npos,
          "the first drill keeps its reason and jump button");
    check(withEvents.find("<b>close tracking</b><span>3 min</span>") != std::string::npos
              && withEvents.find("id=\"drill-jump-1\" type=\"button\" data-frame=\"0\">Jump to 0 s<") != std::string::npos,
          "the closest fight compiles into close tracking at its frame");
    check(withEvents.find("<b>reset after a down</b><span>2 min</span>") != std::string::npos
              && withEvents.find("id=\"drill-jump-2\" type=\"button\" data-frame=\"3\">Jump to 3 s<") != std::string::npos,
          "the worst streak compiles into reset after a down");
    check(withEvents.find("<b>entry timing</b><span>3 min</span>") != std::string::npos
              && withEvents.find("id=\"drill-jump-3\" type=\"button\" data-frame=\"0\">Jump to 0 s<") != std::string::npos,
          "the quiet gap compiles into entry timing at the gap start");
    check(withEvents.find("id=\"doctor-drill\">ready: 4 drills<") != std::string::npos,
          "the setup check reads the compiled drill count");
    check(withEvents.find("id=\"drill-copy\" type=\"button\"") != std::string::npos
              && withEvents.find("localStorage.getItem('cw-aim-profile')") != std::string::npos
              && withEvents.find("localStorage.setItem('cw-aim-profile'") != std::string::npos,
          "the drill plan has a copy button and persists the aim profile locally");
    check(withEvents.find("function copyDrillPlan()") != std::string::npos
              && withEvents.find("'plan copied · '+count+' '") != std::string::npos
              && withEvents.find("document.querySelectorAll('.drill-jump')") != std::string::npos,
          "the drill plan wires copy status and jump buttons");
    check(withEvents.find("box-shadow") == std::string::npos && withEvents.find("gradient") == std::string::npos,
          "the drill plan adds no shadow or gradient");
    check(emptyHtml.find("id=\"drill-plan\" data-drills=\"0\" data-sens=\"30\" data-fov=\"90\"") != std::string::npos
              && emptyHtml.find("No drill plan yet: this trace needs a closest fight, a health drop, a down or a timed gap.") != std::string::npos,
          "an empty trace has a drill plan empty state");
    check(emptyHtml.find("id=\"doctor-drill\">missing: no drills<") != std::string::npos,
          "the setup check names the missing drill plan");

    check(withEvents.find("id=\"biggest-drop\" data-hp=\"90\" data-side=\"blue\" data-slot=\"2\" data-time=\"3\" data-frame=\"3\"") != std::string::npos,
          "the biggest drop names the largest single-player health loss");
    check(withEvents.find("id=\"drop-jump\" type=\"button\" data-frame=\"3\"") != std::string::npos,
          "the biggest drop has a button that jumps to its frame");
    check(withEvents.find("id=\"doctor-drop\">ready: blue 2 -90 hp at 3 s<") != std::string::npos,
          "the setup check reads the biggest drop");
    check(withEvents.find("id=\"worst-streak\" data-count=\"1\" data-side=\"blue\" data-start=\"3\" data-end=\"3\" data-start-frame=\"3\" data-end-frame=\"3\"") != std::string::npos,
          "the worst streak names one blue down at the recorded frame");
    check(withEvents.find("id=\"streak-jump\" type=\"button\" data-frame=\"3\"") != std::string::npos,
          "the worst streak has a jump button to its first frame");
    check(withEvents.find("id=\"doctor-streak\">ready: blue 1 down from 3 s<") != std::string::npos,
          "the setup check reads the worst streak");
    check(html.find("id=\"worst-streak\" data-count=\"0\" data-side=\"none\" data-start=\"-1\" data-end=\"-1\" data-start-frame=\"-1\" data-end-frame=\"-1\"") != std::string::npos,
          "a trace without downs has no worst streak");
    check(html.find("No downs in this trace.") != std::string::npos && html.find("id=\"doctor-streak\">missing: no downs<") != std::string::npos,
          "a trace without downs explains the empty worst streak");
    {
        const nlohmann::json streakTrace = {
            { "captured", "2026-12-16T12:10:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 0.0 } }
                }) } }
            }) }
        };
        const std::string streakHtml = app::replayHtml(streakTrace);
        check(streakHtml.find("id=\"worst-streak\" data-count=\"2\" data-side=\"blue\" data-start=\"1\" data-end=\"2\" data-start-frame=\"1\" data-end-frame=\"2\"") != std::string::npos,
              "two blue downs in a row make the worst streak");
        check(streakHtml.find("worst streak</span><b>blue 2 downs in a row</b>") != std::string::npos,
              "the worst streak names the side and count");
        check(streakHtml.find("Blue went down 2 times in a row between 1 s and 2 s without a down by the other side in between.") != std::string::npos,
              "the worst streak note names its window and the other side");
        check(streakHtml.find("id=\"doctor-streak\">ready: blue 2 downs from 1 s<") != std::string::npos,
              "the setup check reads a multi-down worst streak");
    }
    check(withEvents.find("id=\"quiet-gap\" data-seconds=\"2\" data-start=\"0\" data-end=\"2\" data-start-frame=\"0\" data-end-frame=\"2\"") != std::string::npos,
          "the quiet gap names the longest span without a recorded event");
    check(withEvents.find("longest quiet gap</span><b>2 s quiet</b>") != std::string::npos,
          "the quiet gap head reads the quiet time");
    check(withEvents.find("No recorded hits or downs between 0 s and 2 s.") != std::string::npos,
          "the quiet gap note names its window");
    check(withEvents.find("id=\"doctor-gap\">ready: 2 s from 0 s to 2 s<") != std::string::npos,
          "the setup check reads the quiet gap");
    check(withEvents.find("id=\"gap-jump\" type=\"button\" data-frame=\"0\">Jump to 0 s<") != std::string::npos,
          "the quiet gap has a jump button to its start frame");
    check(html.find("const gapJump=document.getElementById('gap-jump');if(gapJump)gapJump.onclick=()=>stopAt(Number(gapJump.dataset.frame));") != std::string::npos,
          "the quiet gap jump button follows its recorded frame");
    check(html.find("id=\"quiet-gap\" data-seconds=\"0.5\" data-start=\"0\" data-end=\"0.5\" data-start-frame=\"0\" data-end-frame=\"1\"") != std::string::npos,
          "a trace without events is quiet from its first to its last frame");
    check(html.find("No recorded hits or downs in this trace; the whole trace from 0 s to 0.5 s is quiet.") != std::string::npos,
          "a trace without events explains the whole-trace quiet gap");
    check(html.find("id=\"doctor-gap\">ready: 0.5 s from 0 s to 0.5 s<") != std::string::npos,
          "the setup check reads a whole-trace quiet gap");
    check(emptyHtml.find("id=\"quiet-gap\" data-seconds=\"0\" data-start=\"-1\" data-end=\"-1\" data-start-frame=\"-1\" data-end-frame=\"-1\"") != std::string::npos,
          "an empty trace has no quiet gap");
    check(emptyHtml.find("Fewer than two frames in this trace.") != std::string::npos
              && emptyHtml.find("id=\"doctor-gap\">missing: no gap<") != std::string::npos,
          "an empty trace explains the missing quiet gap");
    // Hit rhythm: consecutive recorded hits per side. Blue hits at 2 s and
    // 3.5 s (1.5 s apart), red at 1 s and 3 s (2 s apart).
    {
        const nlohmann::json rhythmTrace = {
            { "captured", "2026-12-16T13:00:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 70.0 } }
                }) } },
                nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 70.0 } },
                    nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 70.0 } }
                }) } },
                nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 70.0 } },
                    nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 40.0 } }
                }) } },
                nlohmann::json{ { "t", 3.5 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 40.0 } },
                    nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 40.0 } }
                }) } },
                nlohmann::json{ { "t", 5.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 40.0 } },
                    nlohmann::json{ { "head", { 5.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 40.0 } }
                }) } }
            }) }
        };
        const std::string rhythmHtml = app::replayHtml(rhythmTrace);
        check(rhythmHtml.find("id=\"hit-rhythm\" data-blue-avg=\"1.5\" data-red-avg=\"2\" data-blue-hits=\"2\" data-red-hits=\"2\" data-fast=\"1.5\" data-fast-team=\"blue\" data-frame=\"4\" data-time=\"2\"") != std::string::npos,
              "the hit rhythm names the average gap per side and the closest pair");
        check(rhythmHtml.find("<span>hit rhythm</span><b>blue 1.5 s avg · red 2 s avg</b>") != std::string::npos,
              "the hit rhythm card reads both average gaps");
        check(rhythmHtml.find("Fastest pair: blue hits 1.5 s apart at 2 s.") != std::string::npos,
              "the hit rhythm note writes the fastest pair");
        check(rhythmHtml.find("id=\"rhythm-jump\" type=\"button\" data-frame=\"4\">Jump to 2 s<") != std::string::npos,
              "the hit rhythm has a button that jumps to the fastest pair");
        check(rhythmHtml.find("id=\"doctor-rhythm\">ready: blue 1.5 s avg · red 2 s avg<") != std::string::npos,
              "the setup check reads the hit rhythm averages");
        check(rhythmHtml.find("box-shadow") == std::string::npos && rhythmHtml.find("gradient") == std::string::npos,
              "the hit rhythm card adds no shadow or gradient");
        // Hit burst: all four hits fall inside one 5 s window from 1 s.
        check(rhythmHtml.find("id=\"hit-burst\" data-count=\"4\" data-blue=\"2\" data-red=\"2\" data-start=\"1\" data-frame=\"1\"") != std::string::npos,
              "the hit burst counts the most hits in a 5 s window");
        check(rhythmHtml.find("<span>hit burst</span><b>4 hits in 5 s</b>") != std::string::npos,
              "the hit burst card reads the count and the window");
        check(rhythmHtml.find("Most hits in any 5 s window: 4 hits from 1 s (blue 2, red 2).") != std::string::npos,
              "the hit burst note names the window start and the side split");
        check(rhythmHtml.find("id=\"burst-jump\" type=\"button\" data-frame=\"1\">Jump to 1 s<") != std::string::npos,
              "the hit burst has a button that jumps to the first hit");
        check(rhythmHtml.find("id=\"doctor-burst\">ready: 4 hits in 5 s<") != std::string::npos,
              "the setup check reads the hit burst");
        // Time to first hit: the first hit is the red one at 1 s, and blue
        // answers 1 s later with its own first hit at 2 s.
        check(rhythmHtml.find("id=\"time-to-first-hit\" data-first=\"1\" data-team=\"red\" data-frame=\"1\" data-time=\"1\" data-answer=\"1\"") != std::string::npos,
              "the time to first hit card names the first hit, its side and the answer gap");
        check(rhythmHtml.find("<span>time to first hit</span><b>1 s</b>") != std::string::npos,
              "the time to first hit card reads the delay from the trace start");
        check(rhythmHtml.find("First hit lands 1 s into the trace (red); blue answers 1 s later.") != std::string::npos,
              "the time to first hit note names the side and the answer delay");
        check(rhythmHtml.find("id=\"first-jump\" type=\"button\" data-frame=\"1\">Jump to 1 s<") != std::string::npos,
              "the time to first hit card has a jump button to the first hit");
        check(rhythmHtml.find("id=\"doctor-first\">ready: red at 1 s<") != std::string::npos,
              "the setup check reads the time to first hit");
    }
    check(withEvents.find("id=\"hit-rhythm\" data-blue-avg=\"0\" data-red-avg=\"0\" data-blue-hits=\"1\" data-red-hits=\"0\" data-fast=\"-1\" data-fast-team=\"none\" data-frame=\"-1\" data-time=\"-1\"") != std::string::npos,
          "one recorded hit per side has no pair yet");
    check(withEvents.find("<span>hit rhythm</span><b>no pair yet</b>") != std::string::npos
              && withEvents.find("Hits are recorded, but no side has two yet.") != std::string::npos,
          "the hit rhythm explains a side with a single hit");
    check(withEvents.find("id=\"doctor-rhythm\">missing: no hit pairs<") != std::string::npos,
          "the setup check names the missing hit pairs");
    check(emptyHtml.find("id=\"hit-rhythm\" data-blue-avg=\"0\" data-red-avg=\"0\" data-blue-hits=\"0\" data-red-hits=\"0\" data-fast=\"-1\" data-fast-team=\"none\" data-frame=\"-1\" data-time=\"-1\"") != std::string::npos
              && emptyHtml.find("<span>hit rhythm</span><b>no hits</b>") != std::string::npos
              && emptyHtml.find("No recorded hits in this trace.") != std::string::npos,
          "an empty trace has a hit rhythm empty state");
    check(emptyHtml.find("id=\"doctor-rhythm\">missing: no hits<") != std::string::npos,
          "the setup check names the missing hits");
    check(withEvents.find("id=\"hit-burst\" data-count=\"1\" data-blue=\"1\" data-red=\"0\"") != std::string::npos
              && withEvents.find("<span>hit burst</span><b>1 hit in 5 s</b>") != std::string::npos,
          "a single recorded hit is a one-hit burst");
    check(emptyHtml.find("id=\"hit-burst\" data-count=\"0\" data-blue=\"0\" data-red=\"0\" data-start=\"-1\" data-frame=\"-1\"") != std::string::npos
              && emptyHtml.find("<span>hit burst</span><b>no hits</b>") != std::string::npos
              && emptyHtml.find("id=\"doctor-burst\">missing: no hits<") != std::string::npos,
          "an empty trace has a hit burst empty state");
    check(withEvents.find("id=\"doctor-first\">ready: blue at ") != std::string::npos
              && withEvents.find("red has no recorded answer.") != std::string::npos
              && withEvents.find("data-answer=\"-1\"") != std::string::npos,
          "a single-side trace has a time to first hit with no answer");
    check(emptyHtml.find("id=\"time-to-first-hit\" data-first=\"-1\" data-team=\"none\" data-frame=\"-1\" data-time=\"-1\" data-answer=\"-1\"") != std::string::npos
              && emptyHtml.find("<span>time to first hit</span><b>no hits</b>") != std::string::npos
              && emptyHtml.find("id=\"doctor-first\">missing: no hits<") != std::string::npos,
          "an empty trace has a time to first hit empty state");
        // Hit distance: in the events trace the single hit lands with the
        // nearest living pair (blue at x 4, red at x 8) 4 units apart.
        check(withEvents.find("id=\"hit-distance\" data-close=\"1\" data-mid=\"0\" data-far=\"0\" data-count=\"1\" data-avg=\"4\"") != std::string::npos,
              "the hit distance card bins every hit and names the average distance");
        check(withEvents.find("<span>hit distance</span><b>close 1 &middot; mid 0 &middot; far 0</b>") != std::string::npos,
              "the hit distance card reads the three bands");
        check(withEvents.find("Hits by distance between the nearest living players: close 1, mid 0, far 0 (average 4 units).") != std::string::npos,
              "the hit distance note names the bands and the average");
        check(withEvents.find("id=\"doctor-distance\">ready: close 1 · mid 0 · far 0<") != std::string::npos,
              "the setup check reads the hit distance bands");
    check(emptyHtml.find("id=\"hit-distance\" data-close=\"0\" data-mid=\"0\" data-far=\"0\" data-count=\"0\" data-avg=\"-1\"") != std::string::npos
              && emptyHtml.find("<span>hit distance</span><b>no hits</b>") != std::string::npos
              && emptyHtml.find("id=\"doctor-distance\">missing: no hits<") != std::string::npos,
          "an empty trace has a hit distance empty state");
    {
        // One hit per band: red at 1500 (mid), then at 3000 (far), then at
        // 500 (close). The average of 1500, 3000 and 500 is 1666.7 units.
        const nlohmann::json distTrace = {
            { "captured", "2026-12-18T10:00:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 1500.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 1500.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 70.0 } }
                }) } },
                nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 70.0 } },
                    nlohmann::json{ { "head", { 3000.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 70.0 } }
                }) } },
                nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 70.0 } },
                    nlohmann::json{ { "head", { 500.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 40.0 } }
                }) } }
            }) }
        };
        const std::string distHtml = app::replayHtml(distTrace);
        check(distHtml.find("id=\"hit-distance\" data-close=\"1\" data-mid=\"1\" data-far=\"1\" data-count=\"3\" data-avg=\"1666.7\"") != std::string::npos,
              "the hit distance card sorts hits into close, mid and far bands");
        check(distHtml.find("<span>hit distance</span><b>close 1 &middot; mid 1 &middot; far 1</b>") != std::string::npos,
              "one hit per band reads close 1, mid 1, far 1");
        check(distHtml.find("Hits by distance between the nearest living players: close 1, mid 1, far 1 (average 1666.7 units).") != std::string::npos
                  && distHtml.find("id=\"doctor-distance\">ready: close 1 · mid 1 · far 1<") != std::string::npos,
              "the hit distance average and setup check follow the three hits");
    }
    check(withEvents.find("id=\"hit-streak\" data-run=\"1\" data-team=\"blue\" data-gap=\"-1\" data-frame=\"2\" data-time=\"2\"") != std::string::npos
              && withEvents.find("<span>hit streak</span><b>streak 1 &middot; gap &mdash;</b>") != std::string::npos
              && withEvents.find("Longest streak: blue lands 1 hit from 2 s. Only one recorded hit, so there is no gap yet.") != std::string::npos,
          "a single recorded hit is a one-hit streak with no gap yet");
    check(withEvents.find("id=\"hitstreak-jump\" type=\"button\" data-frame=\"2\">Jump to 2 s<") != std::string::npos,
          "the hit streak card has a jump button to the first hit of the streak");
    check(withEvents.find("id=\"doctor-hitstreak\">ready: streak 1 &middot; gap &mdash;<") != std::string::npos,
          "the setup check reads the hit streak");
    check(emptyHtml.find("id=\"hit-streak\" data-run=\"0\" data-team=\"none\" data-gap=\"-1\" data-frame=\"-1\" data-time=\"-1\"") != std::string::npos
              && emptyHtml.find("<span>hit streak</span><b>no hits</b>") != std::string::npos
              && emptyHtml.find("No recorded hits in this trace.") != std::string::npos
              && emptyHtml.find("id=\"doctor-hitstreak\">missing: no hits<") != std::string::npos,
          "an empty trace has a hit streak empty state");
    // Session stats: one card for the whole trace with K/D per side. The
    // events trace has one blue down at 3 s, one hit and four frames, so blue
    // reads 0 and red never went down.
    check(withEvents.find("id=\"session-stats\" data-seconds=\"3\" data-frames=\"4\" data-hits=\"1\" data-downs=\"1\" data-blue-kd=\"0\" data-red-kd=\"-1\"") != std::string::npos,
          "the session stats card counts the trace seconds, frames, hits and downs");
    check(withEvents.find("<span>session stats</span><b>blue 0 &middot; red no deaths</b>") != std::string::npos,
          "the session stats head reads the K/D per side");
    check(withEvents.find("Session: 3 s, 4 frames, 1 hit, 1 down. Blue 0 K/D, red no deaths K/D.") != std::string::npos,
          "the session stats note spells out the session");
    check(withEvents.find("id=\"doctor-session\">ready: blue 0 &middot; red no deaths<") != std::string::npos,
          "the setup check reads the session stats");
    check(withEvents.find("id=\"damage-rhythm\" data-hits=\"1\" data-span=\"0\" data-rate=\"0\" data-busy=\"blue\"") != std::string::npos,
          "a single recorded hit reads the calm damage rhythm state");
    {
        // Two blue hits 2 s apart: 1 hit over 2 s reads 0.5 hits/s, blue busiest.
        const nlohmann::json drTrace = {
            { "captured", "2026-12-18T11:10:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 200.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 200.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 170.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 200.0 } }
                }) } },
                nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 140.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 200.0 } }
                }) } }
            }) }
        };
        const std::string drHtml = app::replayHtml(drTrace);
        check(drHtml.find("id=\"damage-rhythm\" data-hits=\"2\" data-span=\"2\" data-rate=\"0.5\" data-busy=\"blue\"") != std::string::npos,
              "damage rhythm reads the hit rate between first and last hit");
        check(drHtml.find("<b>0.5 hits/s &middot; blue busiest</b>") != std::string::npos,
              "the damage rhythm head reads the rate and busiest side");
        check(drHtml.find("id=\"doctor-damagerhythm\">ready: 0.5 hits/s &middot; blue busiest<") != std::string::npos,
              "the setup check reads the damage rhythm");
    }
    check(withEvents.find("id=\"doctor-damagerhythm\">missing: no hits<") != std::string::npos,
          "the setup check marks a single hit as missing a rate");
    check(emptyHtml.find("id=\"session-stats\" data-seconds=\"0\" data-frames=\"0\" data-hits=\"0\" data-downs=\"0\" data-blue-kd=\"-1\" data-red-kd=\"-1\"") != std::string::npos
              && emptyHtml.find("<span>session stats</span><b>no downs</b>") != std::string::npos
              && emptyHtml.find("No recorded downs in this trace.") != std::string::npos
              && emptyHtml.find("id=\"doctor-session\">missing: no downs<") != std::string::npos,
          "a trace without downs has a session stats empty state");
    {
        // Red goes down at 1 s and 4 s, blue at 3 s: blue K/D 2.00, red 0.50.
        const nlohmann::json kdTrace = {
            { "captured", "2026-12-18T11:00:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 0.0 } }
                }) } },
                nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 4.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 0.0 } }
                }) } }
            }) }
        };
        const std::string kdHtml = app::replayHtml(kdTrace);
        check(kdHtml.find("id=\"session-stats\" data-seconds=\"4\" data-frames=\"5\" data-hits=\"0\" data-downs=\"3\" data-blue-kd=\"2\" data-red-kd=\"0.5\"") != std::string::npos,
              "two red downs and one blue down give blue 2 and red 0.5");
        check(kdHtml.find("<span>session stats</span><b>blue 2 &middot; red 0.5</b>") != std::string::npos,
              "the session stats head reads both ratios");
        check(kdHtml.find("Session: 4 s, 5 frames, 0 hits, 3 downs. Blue 2 K/D, red 0.5 K/D.") != std::string::npos
                  && kdHtml.find("id=\"doctor-session\">ready: blue 2 &middot; red 0.5<") != std::string::npos,
              "the session stats note and setup check follow the three downs");
    }
    {
        // Time alive over the kd trace: an interval counts for the side that
        // is alive at its end frame. Red is down at 1 s, blue at 3 s: blue
        // alive 0-3 s (3 s, 75%), red alive 0-1 s, 2-3 s and 4 s (2 s, 50%).
        const nlohmann::json aliveTrace = {
            { "captured", "2026-12-18T11:00:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 0.0 } }
                }) } },
                nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 4.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 0.0 } }
                }) } }
            }) }
        };
        const std::string aliveHtml = app::replayHtml(aliveTrace);
        check(aliveHtml.find("id=\"time-alive\" data-blue=\"3\" data-red=\"2\" data-total=\"4\" data-blue-pct=\"75\" data-red-pct=\"50\"") != std::string::npos,
              "the time alive card sums seconds each side had a living player");
        check(aliveHtml.find("<span>time alive</span><b>blue 3 s &middot; red 2 s</b>") != std::string::npos,
              "the time alive head shows both sides in seconds");
        check(aliveHtml.find("id=\"doctor-timealive\">ready: blue 3 s &middot; red 2 s<") != std::string::npos,
              "the setup check reads the time alive");
        check(emptyHtml.find("id=\"time-alive\" data-blue=\"0\" data-red=\"0\" data-total=\"0\"") != std::string::npos
                  && emptyHtml.find("No recorded time between frames with a living player.") != std::string::npos
                  && emptyHtml.find("id=\"doctor-timealive\">missing: no time<") != std::string::npos,
              "a trace with no recorded time has a time alive empty state");
        check(emptyHtml.find("id=\"damage-rhythm\" data-hits=\"0\" data-span=\"0\" data-rate=\"0\" data-busy=\"\"") != std::string::npos
                  && emptyHtml.find("No recorded hits in this trace.") != std::string::npos
                  && emptyHtml.find("id=\"doctor-damagerhythm\">missing: no hits<") != std::string::npos,
              "a trace with no hits has a damage rhythm empty state");
    }
    {
        // Red lands three 30-point hits at 1, 3 and 5 s; blue answers with
        // two at 7 and 9 s. Hits are 2 s apart, so the longest run is red
        // with three hits from 1 s and the longest gap between hits is 2 s.
        const nlohmann::json streakTrace = {
            { "captured", "2026-12-18T10:10:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 200.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 200.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 200.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 170.0 } }
                }) } },
                nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 200.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 170.0 } }
                }) } },
                nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 200.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 140.0 } }
                }) } },
                nlohmann::json{ { "t", 4.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 200.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 140.0 } }
                }) } },
                nlohmann::json{ { "t", 5.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 200.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 110.0 } }
                }) } },
                nlohmann::json{ { "t", 6.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 200.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 110.0 } }
                }) } },
                nlohmann::json{ { "t", 7.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 170.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 110.0 } }
                }) } },
                nlohmann::json{ { "t", 8.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 170.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 110.0 } }
                }) } },
                nlohmann::json{ { "t", 9.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 140.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 110.0 } }
                }) } }
            }) }
        };
        const std::string streakHtml = app::replayHtml(streakTrace);
        check(streakHtml.find("id=\"hit-streak\" data-run=\"3\" data-team=\"red\" data-gap=\"2\" data-frame=\"1\" data-time=\"1\"") != std::string::npos,
              "the hit streak card counts the longest run and the longest gap");
        check(streakHtml.find("<span>hit streak</span><b>streak 3 &middot; gap 2 s</b>") != std::string::npos,
              "three hits in a row read streak 3 with a 2 s gap");
        check(streakHtml.find("Longest streak: red lands 3 hits in a row from 1 s. Longest gap between hits: 2 s.") != std::string::npos
                  && streakHtml.find("id=\"doctor-hitstreak\">ready: streak 3 &middot; gap 2 s<") != std::string::npos,
              "the hit streak note and setup check follow the run and gap");
    }
    check(html.find("const firstJump=document.getElementById('first-jump');if(firstJump)firstJump.onclick=()=>stopAt(Number(firstJump.dataset.frame));") != std::string::npos,
          "the time to first hit jump button follows its recorded frame");
    check(html.find("const burstJump=document.getElementById('burst-jump');if(burstJump)burstJump.onclick=()=>stopAt(Number(burstJump.dataset.frame));") != std::string::npos,
          "the hit burst jump button follows its recorded frame");
    check(html.find("const rhythmJump=document.getElementById('rhythm-jump');if(rhythmJump)rhythmJump.onclick=()=>stopAt(Number(rhythmJump.dataset.frame));") != std::string::npos,
          "the hit rhythm jump button follows its recorded frame");
    {
        // One down at 1 s and the last frame at 5 s: the quiet span after the
        // event is longer than the span before it and ends at the trace end.
        const nlohmann::json gapTrace = {
            { "captured", "2026-12-16T12:30:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 5.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } }
            }) }
        };
        const std::string gapHtml = app::replayHtml(gapTrace);
        check(gapHtml.find("id=\"quiet-gap\" data-seconds=\"4\" data-start=\"1\" data-end=\"5\" data-start-frame=\"1\" data-end-frame=\"2\"") != std::string::npos,
              "the quiet gap counts the span after the last event up to the last frame");
        check(gapHtml.find("No recorded hits or downs between 1 s and 5 s.") != std::string::npos,
              "the quiet gap note names the late window");
        check(gapHtml.find("id=\"gap-jump\" type=\"button\" data-frame=\"1\">Jump to 1 s<") != std::string::npos,
              "the quiet gap jump starts at the frame after the last event");
        check(gapHtml.find("id=\"doctor-gap\">ready: 4 s from 1 s to 5 s<") != std::string::npos,
              "the setup check reads the late quiet gap");
    }
    check(html.find("id=\"snapshot\" type=\"button\" title=\"Download a PNG of this frame (P)\">snapshot</button>") != std::string::npos,
          "the snapshot button is present");
    check(html.find("id=\"snapshot-status\"") != std::string::npos,
          "the snapshot status line is present");
    check(html.find("function exportSnapshot()") != std::string::npos,
          "the snapshot export function is present");
    check(html.find("'-frames-frame-'+frameNo+'.png'") != std::string::npos,
          "the snapshot file name names the frame");
    check(html.find("event.key==='p'||event.key==='P'") != std::string::npos,
          "P triggers the snapshot export");
    check(html.find("<dt>p</dt><dd>download a PNG of this frame</dd>") != std::string::npos,
          "the key list names P");
    check(html.find("P downloads this frame as a PNG") != std::string::npos,
          "the shortcuts line names P");
    check(withEvents.find("Blue 2 lost 90 hp between 2 s and 3 s.") != std::string::npos,
          "the biggest drop note names the window");
    check(withEvents.find("const dropJump=document.getElementById('drop-jump');if(dropJump)dropJump.onclick=()=>stopAt(Number(dropJump.dataset.frame));") != std::string::npos,
          "the biggest drop jump button follows its recorded frame");
    check(html.find("id=\"biggest-drop\" data-hp=\"0\" data-side=\"none\" data-slot=\"-1\" data-time=\"-1\" data-frame=\"-1\"") != std::string::npos,
          "a trace without a same-side pair has no biggest drop");
    check(html.find("id=\"doctor-drop\">missing: no health drop<") != std::string::npos,
          "the setup check names the missing biggest drop");
    check(html.find("No health drop in this trace.") != std::string::npos,
          "a trace without a drop has an empty state");
    {
        const nlohmann::json dropTrace = {
            { "captured", "2026-12-16T12:00:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 80.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 60.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 70.0 } }
                }) } }
            }) }
        };
        const std::string dropHtml = app::replayHtml(dropTrace);
        check(dropHtml.find("id=\"biggest-drop\" data-hp=\"40\" data-side=\"red\" data-slot=\"1\" data-time=\"1\" data-frame=\"1\"") != std::string::npos,
              "a non-lethal hit can be the biggest drop");
        check(dropHtml.find("id=\"doctor-drop\">ready: red 1 -40 hp at 1 s<") != std::string::npos,
              "the setup check reads a non-lethal biggest drop");
    }

    check(html.find("id=\"csv\" type=\"button\" title=\"Download the full roster as CSV (V)\">csv</button>") != std::string::npos,
          "the csv export button is present in lowercase");
    check(html.find("id=\"csv-status\" aria-live=\"polite\"") != std::string::npos,
          "the csv status line is announced");
    check(html.find("function csvText(){") != std::string::npos && html.find("function exportCsv(){") != std::string::npos,
          "the csv text and export function exist");
    check(html.find("const lines=['frame,time_s,player,team,slot,x,z,hp'];") != std::string::npos,
          "the csv header names every roster column");
    check(html.find("csvStatus.textContent=ok?'csv saved · '+rows+(rows===1?' row':' rows'):'csv export failed';") != std::string::npos,
          "the csv status names how many rows were saved");
    check(html.find("else if(event.key==='v'||event.key==='V'){event.preventDefault();exportCsv();}") != std::string::npos,
          "V downloads the roster as CSV");
    check(html.find("<dt>v</dt><dd>download the full roster as CSV</dd>") != std::string::npos,
          "the key list names the csv export key");
    check(html.find("· V downloads the roster as CSV · R downloads an HTML report · P downloads this frame as a PNG · / searches the event list · ? shows this key list.</p>") != std::string::npos,
          "the shortcuts line names the csv export");

    check(html.find("id=\"heat\" type=\"button\" aria-pressed=\"false\" title=\"Show where recorded health dropped (H)\">heatmap</button>") != std::string::npos,
          "the heatmap button is present in lowercase");
    check(html.find("id=\"heat-status\" aria-live=\"polite\">heatmap off</span>") != std::string::npos,
          "the heatmap status line is announced");
    check(html.find("heatStatus.textContent=heatMax>0?'heatmap · '+heatHits+' hits on '+heatOccupied+' cells · '+heatDowns+' down'+(heatDowns===1?'':'s'):'heatmap · no damage recorded';") != std::string::npos,
          "the heatmap status names hits, cells and downs");
    check(html.find("if(heatBtn)heatBtn.onclick=()=>{showHeat=!showHeat;heatBtn.setAttribute('aria-pressed',String(showHeat));draw();};") != std::string::npos,
          "the heatmap button toggles the overlay");
    check(html.find("else if(event.key==='h'||event.key==='H'){event.preventDefault();if(heatBtn)heatBtn.click();}") != std::string::npos,
          "H toggles the damage heatmap");
    check(html.find("<dt>h</dt><dd>show the damage heatmap</dd>") != std::string::npos,
          "the key list names the heatmap key");
    check(html.find("· H shows the damage heatmap · C toggles RGB ·") != std::string::npos,
          "the shortcuts line names the heatmap");
    check(html.find("html[data-rgb=\"1\"] #heat[aria-pressed=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%)") != std::string::npos,
          "an active heatmap button takes the RGB accent hue");
    check(html.find("g.fillStyle=cell.red>cell.blue?'rgba(224,108,117,'+alpha+')':'rgba(121,167,255,'+alpha+')';") != std::string::npos,
          "heatmap cells use flat team-coloured fills");
    check(html.find("box-shadow") == std::string::npos && html.find("gradient") == std::string::npos,
          "the heatmap adds no shadow or gradient");

    check(withEvents.find("<section class=\"recap\" id=\"death-recap\" data-downs=\"1\" data-shown=\"1\"") != std::string::npos,
          "the death recap counts the recorded downs");
    check(withEvents.find("death recap</span><b>1 down</b>") != std::string::npos,
          "the death recap names how many downs it lists");
    check(withEvents.find("<caption>Health each side lost in the 5 s before each down</caption>") != std::string::npos,
          "the death recap explains its five second window");
    check(withEvents.find("<th scope=\"col\">time</th><th scope=\"col\">down</th><th scope=\"col\">blue lost</th><th scope=\"col\">red lost</th><th scope=\"col\">frame</th>") != std::string::npos,
          "the death recap names its columns in lowercase");
    check(withEvents.find("<tr class=\"blue\" data-team=\"0\" data-frame=\"3\" data-time=\"3\" data-blue-lost=\"110\" data-red-lost=\"0\">") != std::string::npos,
          "a down row carries the side, the frame and the health both sides lost");
    check(withEvents.find("<th scope=\"row\">blue down</th><td>110 hp</td><td>0 hp</td>") != std::string::npos,
          "the recap row shows the real health loss per side");
    check(withEvents.find("class=\"recap-jump\" data-frame=\"3\" aria-label=\"Jump to the blue down at 3 seconds\">jump</button>") != std::string::npos,
          "each recap row has a jump button for its frame");
    check(withEvents.find("document.querySelectorAll('.recap-jump').forEach((b)=>{b.onclick=()=>stopAt(Number(b.dataset.frame));});") != std::string::npos,
          "the recap jump buttons follow their recorded frame");
    check(withEvents.find("The trace has no attacker id, so the card names sides only.") != std::string::npos,
          "the death recap states the trace limit");
    check(withEvents.find("id=\"doctor-recap\">ready: 1 down &middot; last window blue 110 hp &middot; red 0 hp<") != std::string::npos,
          "the setup check reports the recap window");
    check(html.find("<section class=\"recap\" id=\"death-recap\" data-downs=\"0\" data-shown=\"0\"") != std::string::npos,
          "a trace without downs has an empty recap");
    check(html.find("No downs in this trace.") != std::string::npos,
          "the empty recap says there are no downs");
    check(html.find("id=\"doctor-recap\">missing: no downs in this trace<") != std::string::npos,
          "the setup check names the missing downs");
    check(html.find(".recap{margin-top:10px;border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:8px 10px}") != std::string::npos,
          "the death recap uses the flat panel style");
    nlohmann::json manyDowns = { { "captured", "2026-12-16T10:00:00" }, { "frames", nlohmann::json::array() } };
    for (int k = 0; k < 140; ++k) {
        manyDowns["frames"].push_back({ { "t", static_cast<double>(k) }, { "players",
            nlohmann::json::array({
                nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 },
                    { "health", k % 2 == 0 ? 100.0 : 0.0 } },
                nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
            }) } });
    }
    const std::string manyDownsHtml = app::replayHtml(manyDowns);
    check(manyDownsHtml.find("id=\"death-recap\" data-downs=\"70\" data-shown=\"64\"") != std::string::npos,
          "the death recap caps its rows at 64");
    check(manyDownsHtml.find("Showing 64 of 70 downs.") != std::string::npos,
          "the recap note says how many downs it left out");
    check(html.find("box-shadow") == std::string::npos && html.find("gradient") == std::string::npos,
          "the death recap adds no shadow or gradient");

    check(html.find("<html lang=\"en\" data-rgb=\"1\" data-accent=\"rgb\" data-speed=\"1\" data-mode=\"simple\">") != std::string::npos,
          "the page opens on the rgb accent");
    check(html.find("id=\"themes-open\" type=\"button\" aria-expanded=\"false\" aria-controls=\"themes-help\" title=\"Pick an accent theme\">themes</button>") != std::string::npos,
          "the themes button is present in lowercase");
    check(html.find("id=\"themes-help\" hidden role=\"dialog\" aria-modal=\"true\" aria-labelledby=\"themes-title\"") != std::string::npos
              && html.find("<h2 id=\"themes-title\">themes</h2>") != std::string::npos,
          "the themes panel opens as a dialog");
    for (const char* accent : { "carbon", "amber", "lime", "sky", "rose", "rgb" }) {
        const std::string button = std::string("id=\"accent-") + accent + "\" type=\"button\" class=\"accent-option\" data-accent=\"" + accent + "\"";
        check(html.find(button) != std::string::npos,
              (std::string("the themes panel offers ") + accent).c_str());
    }
    check(html.find("id=\"accent-rgb\" type=\"button\" class=\"accent-option\" data-accent=\"rgb\" aria-pressed=\"true\">rgb</button>") != std::string::npos,
          "the rgb theme starts pressed");
    check(html.find("html[data-accent=\"lime\"]{--cw-edge:#a3e635;--cw-ink:#bef264}") != std::string::npos,
          "each theme sets its own edge and ink colours");
    check(html.find("html[data-accent] .kicker,html[data-accent] .section-title span{color:var(--cw-ink)}") != std::string::npos,
          "the picked accent applies to the kicker and the section numbers");
    check(html.find("html[data-accent] #themes-open[aria-expanded=\"true\"],html[data-accent] .accent-option[aria-pressed=\"true\"]{border-color:var(--cw-edge);color:var(--cw-ink)}") != std::string::npos,
          "the active theme option takes the accent");
    check(html.find("function paintAccent(){const root=document.documentElement;root.dataset.accent=accent;if(accent==='rgb')root.dataset.rgb='1';else delete root.dataset.rgb;") != std::string::npos,
          "the accent switch keeps rgb as the animated option");
    check(html.find("function setAccent(name){if(!accentNames.includes(name))return;accent=name;paintAccent();}") != std::string::npos,
          "setAccent only accepts a named theme");
    check(html.find("if(rgbBtn)rgbBtn.onclick=()=>setAccent(accent==='rgb'?'amber':'rgb');") != std::string::npos,
          "the rgb toggle returns to amber when switched off");
    check(html.find("const accentKey='cw-accent',accentNames=['carbon','amber','lime','sky','rose','rgb'];let accent='rgb';") != std::string::npos
              && html.find("localStorage.setItem(accentKey,accent);") != std::string::npos,
          "the chosen theme survives a reload through localStorage");
    check(html.find("if(themesHelp&&!themesHelp.hidden){event.preventDefault();closeThemes();}") != std::string::npos,
          "escape closes the themes panel");
    check(html.find("Pick an accent for the replay. RGB cycles the hue; reduce-motion holds it still.") != std::string::npos,
          "the themes panel states the reduce-motion rule");
    check(html.find("box-shadow") == std::string::npos && html.find("gradient") == std::string::npos,
          "the themes panel adds no shadow or gradient");

    check(html.find("id=\"loop\" type=\"button\" aria-pressed=\"false\" title=\"Loop playback (L)\">loop</button>") != std::string::npos,
          "the loop button is present with a lowercase label");
    check(html.find("id=\"event-list\" data-count=\"0\" data-shown=\"0\" data-filter=\"all\"") != std::string::npos,
          "the event list starts empty and counts its entries");
    check(html.find("id=\"ev-filter-all\" type=\"button\" aria-pressed=\"true\">all <span class=\"ev-count\" id=\"ev-count-all\">0</span></button>") != std::string::npos
              && html.find("id=\"ev-filter-hits\" type=\"button\" aria-pressed=\"false\">hits <span class=\"ev-count\" id=\"ev-count-hits\">0</span></button>") != std::string::npos
              && html.find("id=\"ev-filter-downs\" type=\"button\" aria-pressed=\"false\">downs <span class=\"ev-count\" id=\"ev-count-downs\">0</span></button>") != std::string::npos
              && html.find("id=\"ev-filter-bookmarks\" type=\"button\" aria-pressed=\"false\">bookmarks <span class=\"ev-count\" id=\"ev-count-bookmarks\">0</span></button>") != std::string::npos
              && html.find("id=\"ev-filter-other\" type=\"button\" aria-pressed=\"false\">other <span class=\"ev-count\" id=\"ev-count-other\">0</span></button>") != std::string::npos,
          "the five event filter buttons show counts in lowercase");
    check(html.find("const eventFilterKey='cw-event-filter',filterOrder=['all','hits','downs','bookmarks','other'];let eventFilter='all';") != std::string::npos
              && html.find("bookmarks:(e)=>e.type==='bookmark'") != std::string::npos
              && html.find("other:(e)=>!['hit','down','wipe','bookmark'].includes(e.type)") != std::string::npos,
          "the event filter groups cover bookmarks and other events");
    check(html.find("for(const n of bookmarks){const f=frames[n]||{t:0};const lbl=bookmarkLabel(n);addRow(n,'bookmark',lbl?'bookmark · '+lbl:'bookmark',f.t,-1);}") != std::string::npos,
          "saved bookmarks join the event list as bookmark rows");
    check(html.find("eventFilter==='bookmarks'?'no bookmarks yet · press B to save this frame':(eventFilter==='other'?'no other events in this trace':'no matching events')") != std::string::npos,
          "the event list explains an empty filter result");
    check(html.find("id=\"doctor-events\"") != std::string::npos, "the setup check carries the event list count");
    check(html.find("id=\"event-search\" class=\"ev-search\" type=\"search\"") != std::string::npos
              && html.find("id=\"event-search-clear\" type=\"button\"") != std::string::npos
              && html.find("id=\"events-copy\" type=\"button\"") != std::string::npos
              && html.find("id=\"events-copy-status\"") != std::string::npos,
          "the event search, clear and copy shown controls are present");
    check(html.find("data-filter=\"all\" data-query=\"\"") != std::string::npos,
          "the event list starts with an empty search query");
    check(html.find("function eventMatchesQuery(row,query)") != std::string::npos
              && html.find("async function copyShownEvents()") != std::string::npos
              && html.find("eventsCopy.disabled=shown===0") != std::string::npos,
          "the event search matches row text and copy shown follows the visible rows");
    check(html.find("<dt>/</dt><dd>search the event list</dd>") != std::string::npos
              && html.find("/ searches the event list") != std::string::npos
              && html.find("else if(event.key==='/')") != std::string::npos,
          "the slash key focuses the event search and is documented");
    check(html.find("id=\"events-csv\" type=\"button\"") != std::string::npos
              && html.find("id=\"events-csv-status\"") != std::string::npos
              && html.find(">download shown</button>") != std::string::npos,
          "the event list carries a download shown csv button next to copy shown");
    check(html.find("function eventsCsvText()") != std::string::npos
              && html.find("function downloadShownEvents()") != std::string::npos
              && html.find("if(eventsCsv)eventsCsv.onclick=downloadShownEvents;") != std::string::npos
              && html.find("if(eventsCsv)eventsCsv.disabled=shown===0;") != std::string::npos,
          "download shown exports only the visible events and follows the filter");
    check(html.find("const lines=['time_s,type,label,frame,team'];") != std::string::npos
              && html.find("events csv saved · ") != std::string::npos
              && html.find("frames-events.csv") != std::string::npos,
          "the shown-event csv has a header row and reports the saved count");
    check(html.find("id=\"events-summary\"") != std::string::npos
              && html.find("aria-label=\"Shown event summary\"") != std::string::npos,
          "the event list carries a shown event summary strip");
    check(html.find("function paintEventsSummary(rows)") != std::string::npos
              && html.find("paintEventsSummary(rows);}") != std::string::npos
              && html.find("chip('span',first.toFixed(1)+'–'+last.toFixed(1)+' s')") != std::string::npos,
          "the summary counts the shown events only and names their time span");
    check(html.find("events-summary li{animation:cw-sum-in 180ms ease both}") != std::string::npos
              && html.find("@keyframes cw-sum-in{from{opacity:0;transform:translateY(4px)}to{opacity:1;transform:none}}") != std::string::npos,
          "the summary chips rise in 180 ms on opacity and transform");
    check(html.find("events copied · '") != std::string::npos
              && html.find("eventsCopy.dataset.copied=String(ok)") != std::string::npos,
          "copy shown reports the copied event count");
    check(html.find("function paintEventList()") != std::string::npos && html.find("function buildEventList()") != std::string::npos,
          "the event list is built and painted in the page");
    check(html.find("if(loop){i=0;last=now;}else{setPlaying(false);}") != std::string::npos,
          "loop playback wraps to the first frame instead of stopping");
    check(html.find("localStorage.getItem(loopKey)") != std::string::npos && html.find("localStorage.setItem(loopKey") != std::string::npos,
          "the loop switch survives a reload through localStorage");
    check(html.find("localStorage.setItem(speedKey,String(speed))") != std::string::npos && html.find("localStorage.getItem(speedKey)") != std::string::npos,
          "the playback speed survives a reload through localStorage");
    check(html.find("localStorage.setItem(eventFilterKey,eventFilter)") != std::string::npos,
          "the event filter survives a reload through localStorage");
    check(html.find("else if((event.key==='l'||event.key==='L')&&(!keysHelp||keysHelp.hidden))") != std::string::npos,
          "L toggles loop playback");
    check(html.find("else if(event.key==='e'||event.key==='E')") != std::string::npos,
          "E cycles the event filter");
    check(html.find("<dt>l</dt><dd>loop playback on or off</dd><dt>e</dt><dd>cycle the event filter: all, hits, downs, bookmarks, other</dd>") != std::string::npos,
          "the key list names the loop and event filter keys");
    check(html.find("html[data-rgb=\"1\"] #loop[aria-pressed=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%)") != std::string::npos,
          "an active loop button takes the RGB accent hue");
    check(html.find(">loop</button>") != std::string::npos && html.find(">all <span class=\"ev-count\"") != std::string::npos
              && html.find("Loop</button>") == std::string::npos && html.find(">All <span") == std::string::npos,
          "the loop and filter labels stay lowercase");
    check(withEvents.find("id=\"ev-count-all\">2</span>") != std::string::npos
              && withEvents.find("id=\"ev-count-hits\">1</span>") != std::string::npos
              && withEvents.find("id=\"ev-count-downs\">1</span>") != std::string::npos
              && withEvents.find("id=\"ev-count-other\">0</span>") != std::string::npos,
          "the event filter counts match the recorded events");
    check(withEvents.find("id=\"event-list\" data-count=\"2\" data-shown=\"2\" data-filter=\"all\"") != std::string::npos,
          "the event list counts the recorded events");
    check(withEvents.find("id=\"events-count\">2 of 2</b>") != std::string::npos,
          "the event list shows shown of total");
    check(html.find("id=\"trails\" type=\"button\" aria-pressed=\"false\" title=\"Show movement trails (T)\">trails</button>") != std::string::npos,
          "the trails button is present in lowercase and off by default");
    check(html.find("id=\"export\" type=\"button\" title=\"Download a JSON manifest of this replay (X)\">export</button>") != std::string::npos,
          "the export manifest button is present in lowercase");
    check(html.find("id=\"export-status\" aria-live=\"polite\"") != std::string::npos,
          "the export status line is announced");
    check(html.find("showCells=false,showHeat=false,showTrails=false") != std::string::npos,
          "trails start off");
    check(html.find("if(showTrails){let pts=0;for(let team=0;team<2;team++)") != std::string::npos,
          "trails draw one path per side");
    check(html.find("c.dataset.trails=String(pts);}else{c.dataset.trails='0';}") != std::string::npos,
          "the stage reports how many trail points it drew");
    check(html.find("if(trailsBtn)trailsBtn.onclick=()=>{showTrails=!showTrails;trailsBtn.setAttribute('aria-pressed',String(showTrails));draw();};") != std::string::npos,
          "the trails button toggles and redraws");
    check(html.find("html[data-rgb=\"1\"] #trails[aria-pressed=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%)") != std::string::npos,
          "an active trails button takes the RGB accent hue");
    check(html.find("function manifestText(){") != std::string::npos && html.find("function exportManifest(){") != std::string::npos,
          "the manifest text and export function exist");
    check(html.find("app:'combat-wraith',version:buildVersion,frames:frames.length,duration_s:") != std::string::npos,
          "the manifest names the app, version, frame count and duration");
    check(html.find("bookmarks:bookmarks.map((n)=>({frame:n+1,t:Number(((frames[n]&&frames[n].t)||0).toFixed(2)),label:bookmarkLabel(n)}))") != std::string::npos
              && html.find("events:events.map((e)=>({t:") != std::string::npos,
          "the manifest carries bookmarks and events");
    check(html.find("a.download=name;a.style.display='none';document.body.appendChild(a);a.click();a.remove();") != std::string::npos,
          "export downloads a named file through a temporary link");
    check(html.find("exportStatus.textContent=ok?'manifest saved · '+(bookmarks.length===1?'1 bookmark':bookmarks.length+' bookmarks'):text;") != std::string::npos,
          "the export status names what was saved");
    check(html.find("else if(event.key==='t'||event.key==='T'){event.preventDefault();if(trailsBtn)trailsBtn.click();}") != std::string::npos,
          "T toggles movement trails");
    check(html.find("else if(event.key==='x'||event.key==='X'){event.preventDefault();exportManifest();}") != std::string::npos,
          "X downloads the manifest");
    check(html.find("<dt>t</dt><dd>show movement trails</dd><dt>x</dt><dd>download a replay manifest</dd>") != std::string::npos,
          "the key list names the trails and export keys");
    check(html.find("· T shows movement trails · X downloads a replay manifest · V downloads the roster as CSV · R downloads an HTML report · P downloads this frame as a PNG · / searches the event list · ? shows this key list.</p>") != std::string::npos,
          "the shortcuts line names trails and export");
    check(html.find(">trails</button>") != std::string::npos && html.find(">export</button>") != std::string::npos
              && html.find(">Trails</button>") == std::string::npos && html.find(">Export</button>") == std::string::npos,
          "the trails and export labels stay lowercase");
    check(html.find("id=\"report\" type=\"button\" title=\"Download a readable HTML report (R)\">report</button>") != std::string::npos,
          "the report button is present in lowercase");
    check(html.find("id=\"report-status\" aria-live=\"polite\"") != std::string::npos,
          "the report status line is announced");
    check(html.find("function reportText(){") != std::string::npos && html.find("function exportReport(){") != std::string::npos
              && html.find("function reportSummary(){") != std::string::npos,
          "the report summary, text and export functions exist");
    check(html.find("'blue health lost'") != std::string::npos && html.find("'red downs'") != std::string::npos
              && html.find("Health lost is the sum of drops between recorded frames") != std::string::npos,
          "the report explains the health and down limits");
    check(html.find("<!doctype html><html lang=en>") != std::string::npos && html.find("<title>combat-wraith replay report</title>") != std::string::npos
              && html.find("type:'text/html'") != std::string::npos,
          "the report is a standalone readable HTML file");
    check(html.find("else if(event.key==='r'||event.key==='R'){event.preventDefault();exportReport();}") != std::string::npos,
          "R downloads the HTML report");
    check(html.find("<dt>r</dt><dd>download a readable HTML report</dd>") != std::string::npos,
          "the key list names the report key");
    check(html.find("· R downloads an HTML report · P downloads this frame as a PNG · / searches the event list · ? shows this key list.</p>") != std::string::npos,
          "the shortcuts line names the report export");
    check(html.find(">report</button>") != std::string::npos && html.find(">Report</button>") == std::string::npos,
          "the report label stays lowercase");
    check(html.find("box-shadow") == std::string::npos && html.find("gradient") == std::string::npos,
          "trails and export add no shadow or gradient");
    check(withEvents.find("id=\"scoreboard\"") != std::string::npos,
          "the side scoreboard is present");
    check(withEvents.find("<caption>side scoreboard</caption>") != std::string::npos,
          "the scoreboard is titled in lowercase");
    check(withEvents.find("<th scope=\"col\">hits taken</th><th scope=\"col\">damage dealt</th><th scope=\"col\">downs</th><th scope=\"col\">k/d</th>") != std::string::npos,
          "the scoreboard names its columns");
    check(withEvents.find("the trace has no player ids, so this table is by side") != std::string::npos,
          "the scoreboard states the trace limit");
    check(withEvents.find("data-blue-hits=\"1\" data-red-hits=\"0\"") != std::string::npos,
          "the scoreboard counts hits taken per side");
    check(withEvents.find("data-blue-downs=\"1\" data-red-downs=\"0\"") != std::string::npos,
          "the scoreboard counts downs per side");
    check(withEvents.find("data-blue-kd=\"0\" data-red-kd=\"-1\"") != std::string::npos,
          "the scoreboard k/d is derived from enemy downs over own downs");
    check(withEvents.find("data-blue-damage=\"0\" data-red-damage=\"110\"") != std::string::npos,
          "a side that dealt no damage shows zero and the other shows the real damage");
    check(withEvents.find("<tr class=\"blue\" data-side=\"blue\">") != std::string::npos
              && withEvents.find("<tr class=\"red\" data-side=\"red\">") != std::string::npos,
          "the scoreboard has one row per side");
    check(html.find("section.scoreboard{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}") != std::string::npos,
          "the scoreboard uses the flat panel style");
    check(html.find("box-shadow") == std::string::npos && html.find("linear-gradient") == std::string::npos,
          "the scoreboard adds no shadow or gradient");
    check(html.find("id=\"prev-down\" type=\"button\"") != std::string::npos
              && html.find("id=\"next-down\" type=\"button\"") != std::string::npos,
          "the replay has previous and next down buttons");
    check(html.find("const downFrames=[...new Set(events.filter((e)=>e.type==='down'||e.type==='wipe')") != std::string::npos,
          "down navigation only uses recorded down and wipe frames");
    check(html.find("function stepDown(dir){const at=downFrame(dir);if(at>=0)stopAt(at);}") != std::string::npos
              && html.find("if(prevDown)prevDown.onclick=()=>stepDown(-1);if(nextDown)nextDown.onclick=()=>stepDown(1);") != std::string::npos,
          "down buttons jump to the nearest recorded down");
    check(html.find("stepDown(-1);}else if(event.key==='.'){event.preventDefault();stepDown(1);}") != std::string::npos,
          "comma and period jump between recorded downs");
    check(html.find("<dt>, / .</dt><dd>previous or next recorded down</dd>") != std::string::npos,
          "the key list names the down keys");
    check(html.find("const labelKey='cw-bookmark-labels';let bookmarkLabels={};") != std::string::npos
              && html.find("function bookmarkLabel(n){return bookmarkLabels[n]||'';}") != std::string::npos,
          "bookmark labels are stored apart from the frame list");
    check(html.find("function editBookmarkLabel(n){") != std::string::npos
              && html.find("input.maxLength=40") != std::string::npos,
          "a bookmark label editor caps text at 40 characters");
    check(html.find("label:bookmarkLabel(n)") != std::string::npos,
          "the manifest carries each bookmark label");
    check(html.find("<th>frame</th><th>time</th><th>label</th>") != std::string::npos,
          "the HTML report adds a bookmark label column");
    nlohmann::json hostile = trace;
    hostile["captured"] = "</p><script>alert(1)</script> \"quoted\" & <b>";
    const std::string escaped = app::replayHtml(hostile);
    check(escaped.find("</p><script>alert(1)</script>") == std::string::npos,
          "capture text cannot close the paragraph or open a script");
    check(escaped.find("&lt;/p&gt;&lt;script&gt;alert(1)&lt;/script&gt; &quot;quoted&quot; &amp; &lt;b&gt;") != std::string::npos,
          "capture text is escaped");

    check(withEvents.find("id=\"down-pace\" data-downs=\"1\" data-pairs=\"0\" data-avg=\"0\" data-fast=\"-1\" data-fast-team=\"none\"") != std::string::npos,
          "a trace with one down has no down pace yet");
    check(withEvents.find("id=\"doctor-downpace\">missing: no down pairs<") != std::string::npos,
          "the doctor row marks a single down as no pair");
    {
        // Blue loses one player at 2 s, red is wiped at 3 s and blue is wiped
        // at 6 s: gaps of 1 s and 3 s, average 2 s, fastest pair ends red at 3 s.
        const nlohmann::json paceTrace = {
            { "captured", "2026-12-19T10:00:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 95.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 95.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 2.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 95.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } }
                }) } },
                nlohmann::json{ { "t", 3.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 95.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 0.0 } }
                }) } },
                nlohmann::json{ { "t", 6.0 }, { "players", nlohmann::json::array({
                    nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 1.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } },
                    nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 0.0 } }
                }) } }
            }) }
        };
        const std::string paceHtml = app::replayHtml(paceTrace);
        check(paceHtml.find("id=\"down-pace\" data-downs=\"3\" data-pairs=\"2\" data-avg=\"2\" data-fast=\"1\" data-fast-team=\"red\" data-frame=\"2\" data-time=\"2\"") != std::string::npos,
              "down pace counts down and wipe events and names the fastest pair");
        check(paceHtml.find("id=\"doctor-downpace\">ready: 2 s avg &middot; fastest 1 s<") != std::string::npos,
              "the doctor row reports the down pace");
        check(paceHtml.find("Down pace: 3 downs, 2 s apart on average. Fastest pair: 1 s, the later down at 3 s (red).") != std::string::npos,
              "the down pace note spells the later down time");
    }
    {
        const std::string emptyPace = app::replayHtml(nlohmann::json::object());
        check(emptyPace.find("id=\"down-pace\" data-downs=\"0\" data-pairs=\"0\" data-avg=\"0\" data-fast=\"-1\" data-fast-team=\"none\"") != std::string::npos,
              "an empty trace has no down pace");
        check(emptyPace.find("id=\"doctor-downpace\">missing: no downs<") != std::string::npos,
              "the doctor row says when a trace has no downs");
        check(emptyPace.find("id=\"first-blood\" data-team=\"none\" data-at=\"-1\" data-frame=\"-1\"") != std::string::npos,
              "an empty trace has no first blood");
    }
    {
        // Two downs: blue at 1 s, red at 4 s. First blood is blue at 1 s (frame 1).
        const nlohmann::json fbTrace = {
            { "captured", "2026-12-19T10:00:00" },
            { "frames", nlohmann::json::array({
                nlohmann::json{ { "t", 0.0 }, { "players", nlohmann::json::array({ nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 100.0 } }, nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } } }) } },
                nlohmann::json{ { "t", 1.0 }, { "players", nlohmann::json::array({ nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } }, nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 100.0 } } }) } },
                nlohmann::json{ { "t", 4.0 }, { "players", nlohmann::json::array({ nlohmann::json{ { "head", { 0.0, 0.0, 0.0 } }, { "team", 0 }, { "health", 0.0 } }, nlohmann::json{ { "head", { 4.0, 0.0, 0.0 } }, { "team", 1 }, { "health", 0.0 } } }) } }
            }) }
        };
        const std::string fbHtml = app::replayHtml(fbTrace);
        check(fbHtml.find("id=\"first-blood\" data-team=\"blue\" data-at=\"1\" data-frame=\"1\"") != std::string::npos,
              "first blood names the earliest recorded down side, time and frame");
        check(fbHtml.find("First blood: blue went down at 1 s (frame 1).") != std::string::npos,
              "the first blood note spells the time and frame");
        check(fbHtml.find("id=\"doctor-firstblood\">ready: blue at 1 s<") != std::string::npos,
              "the doctor row reports first blood");
    }

    if (argc == 2 && std::string(argv[1]) == "--bench") {
        nlohmann::json big;
        big["captured"] = "2026-12-14T12:00:00";
        big["frames"] = nlohmann::json::array();
        for (int k = 0; k < 20000; ++k) {
            nlohmann::json players = nlohmann::json::array();
            for (int p = 0; p < 8; ++p) {
                players.push_back({ { "head", { static_cast<double>(p), 0.0, static_cast<double>(k % 100) } },
                    { "team", p % 2 }, { "health", 100.0 - (k % 40) } });
            }
            big["frames"].push_back({ { "t", k * 0.1 }, { "players", players } });
        }
        const auto started = std::chrono::steady_clock::now();
        const std::string page = app::replayHtml(big);
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        std::printf("[replay-test] bench 20000 frames: %lld ms, %zu bytes\n",
            static_cast<long long>(ms), page.size());
        check(ms < 2000, "a 20000-frame replay builds under 2000 ms");
        check(page.find("id=\"health-control\"") != std::string::npos,
              "the benchmark page carries the health control strip");
        check(page.find("id=\"swing\"") != std::string::npos,
              "the benchmark page carries the largest swing");
        return 0;
    }
    // One line about the trace, for a quick check without writing the page.
    {
        nlohmann::json summaryTrace = {
            { "frames", nlohmann::json::array({
                { { "t", 0.0 }, { "players", nlohmann::json::array({
                    { { "team", 0 } }, { { "team", 1 } } }) } },
                { { "t", 2.5 }, { "players", nlohmann::json::array({
                    { { "team", 0 } }, { { "team", 1 } } }) } }
            }) }
        };
        check(app::replaySummary(summaryTrace) == "2 frames, 2.5 s, 2 players, 2 teams",
              "the summary names frames, seconds, players and teams");
        const std::string emptySummary = app::replaySummary(nlohmann::json::object());
        if (emptySummary != "0 frames, 0.0 s, 0 players, 0 teams")
            std::printf("[replay-test] empty summary: '%s'\n", emptySummary.c_str());
        check(emptySummary == "0 frames, 0.0 s, 0 players, 0 teams",
              "an empty trace summarises as zero instead of crashing");
    }

    // UI refresh: skip link, section nav, grouped controls, sticky transport,
    // ink palette, sentence-case section titles and the player dot ring.
    {
        check(html.find("<meta name=\"theme-color\" content=\"#0a0d12\">") != std::string::npos,
              "ui: the page names the theme colour");
        check(html.find("<a class=\"skip\" href=\"#stage\">Skip to replay</a>") != std::string::npos,
              "ui: a skip link jumps to the stage");
        check(html.find("<nav class=\"toc\" aria-label=\"Sections\">") != std::string::npos,
              "ui: the page has a section nav");
        for (const char* target : { "#stage", "#dps", "#team-health", "#damage-lead",
                 "#event-list", "#roster", "#drill-plan", "#doctor-open" }) {
            const std::string link = std::string("href=\"") + target + "\"";
            check(html.find(link) != std::string::npos, "ui: the section nav target exists");
        }
        check(html.find("class=\"bar-group\" role=\"group\" aria-label=\"Playback\"") != std::string::npos
                  && html.find("class=\"bar-group\" role=\"group\" aria-label=\"Jump\"") != std::string::npos
                  && html.find("class=\"bar-group\" role=\"group\" aria-label=\"View\"") != std::string::npos
                  && html.find("class=\"bar-group\" role=\"group\" aria-label=\"Export\"") != std::string::npos
                  && html.find("class=\"bar-group\" role=\"group\" aria-label=\"Help\"") != std::string::npos,
              "ui: the button bar is split into five named groups");
        check(html.find("<div class=\"transport\" role=\"group\" aria-label=\"Timeline\"><input id=\"scrub\"") != std::string::npos,
              "ui: the scrubber sits in the sticky transport bar");
        check(html.find(".transport{position:sticky;top:0;z-index:7;") != std::string::npos,
              "ui: the transport bar sticks to the top of the viewport");
        check(html.find("html{scroll-padding-top:88px}") != std::string::npos,
              "ui: anchor jumps keep clear of the sticky bar");
        check(html.find(":root{--bg:#0a0d12;--panel:#11161f;--panel2:#161d29;--line:#1e2735;") != std::string::npos,
              "ui: the ink palette is in the stylesheet");
        check(html.find(".section-title{display:flex;align-items:center;gap:10px;margin:44px 0 14px;font-size:22px;line-height:1.15;letter-spacing:-.02em;text-transform:none;color:var(--text);font-weight:700}") != std::string::npos,
              "ui: section titles use the 22 px sentence-case style");
        check(html.find("<a class=\"to-top\" href=\"#stage\">back to top</a></footer>") != std::string::npos,
              "ui: the footer links back to the stage");
        check(html.find("g.arc(x,z,8.5,0,Math.PI*2)") != std::string::npos,
              "ui: player dots draw a dark ring on the stage");
        check(html.find("gradient") == std::string::npos && html.find("box-shadow") == std::string::npos,
              "ui: the refresh adds no gradient or shadow");
    }

    // 1.34.0: simple / advanced view mode in the header, saved in localStorage.
    {
        check(html.find("data-mode=\"simple\"") != std::string::npos,
              "mode: the page opens in simple mode");
        check(html.find("<div class=\"mode-switch\" role=\"group\" aria-label=\"View mode\">") != std::string::npos,
              "mode: the header has a simple / advanced switch");
        check(html.find("<button id=\"mode-simple\" type=\"button\" aria-pressed=\"true\">simple</button>") != std::string::npos
                  && html.find("<button id=\"mode-advanced\" type=\"button\" aria-pressed=\"false\">advanced</button>") != std::string::npos,
              "mode: the switch names both modes");
        check(html.find("html[data-mode=\"simple\"] .adv-only{display:none}") != std::string::npos,
              "mode: simple mode hides the advanced blocks");
        check(html.find("const modeKey='cw-mode'") != std::string::npos
                  && html.find("localStorage.setItem(modeKey") != std::string::npos,
              "mode: the choice is saved in localStorage");
        check(html.find("<div class=\"adv-only\"><div class=\"doctor-bar\">") != std::string::npos,
              "mode: the setup check is advanced only");
        check(html.find("<div class=\"adv-only\"><div class=\"swing\" id=\"swing\"") != std::string::npos
                  && html.find("<div class=\"adv-only\"><div class=\"closest\" id=\"movement\"") != std::string::npos
                  && html.find("<div class=\"adv-only\"><section class=\"closest drill-plan\" id=\"drill-plan\"") != std::string::npos,
              "mode: the deep cards and the drill plan are advanced only");
        check(html.find("<div class=\"dps\" id=\"dps\"") != std::string::npos
                  && html.find("<div class=\"share\" id=\"damage-share\"") != std::string::npos
                  && html.find("<section class=\"scoreboard\" id=\"scoreboard\"") != std::string::npos,
              "mode: the basic cards stay in the page");
        check(html.find("<a class=\"adv-only\" href=\"#drill-plan\">drills</a>") != std::string::npos,
              "mode: the nav hides the advanced links in simple mode");
    }

    std::printf("[replay-test] all checks passed\n");
    return 0;
}
