#include "replay.hpp"
#include "replay_css.hpp"
#include "replay_script.hpp"
#include "replay_util.hpp"

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>
#include <vector>

namespace app {

std::string replayHtml(const nlohmann::json& trace)
{
    nlohmann::json frames = nlohmann::json::array();
    if (trace.contains("frames") && trace["frames"].is_array()) {
        for (const auto& f : trace["frames"]) {
            if (!f.is_object()) continue;
            nlohmann::json row;
            row["t"] = f.value("t", 0.0);
            row["players"] = nlohmann::json::array();
            if (f.contains("players") && f["players"].is_array()) {
                for (const auto& p : f["players"]) {
                    if (!p.is_object()) continue;
                    const nlohmann::json* pos = nullptr;
                    if (p.contains("head") && p["head"].is_array() && p["head"].size() == 3) pos = &p["head"];
                    else if (p.contains("body") && p["body"].is_array() && p["body"].size() == 3) pos = &p["body"];
                    if (!pos) continue;
                    row["players"].push_back({
                        { "x", (*pos)[0] }, { "z", (*pos)[2] },
                        { "team", p.value("team", 0) },
                        { "hp", p.value("health", -1.0) }
                    });
                }
            }
            frames.push_back(std::move(row));
        }
    }

    // Events come from the recorded health only. A team is marked when its
    // total health falls, and when one of its players stops being alive. No
    // player id is needed, so a trace with missing ids still works.
    nlohmann::json events = nlohmann::json::array();
    double lastHit[2] = { -100.0, -100.0 };
    struct TeamStats { double total = 0.0; int alive = 0; int present = 0; };
    auto teamStats = [](const nlohmann::json& frame, int team) {
        TeamStats out;
        for (const auto& p : frame["players"]) {
            if (p.value("team", 0) != team) continue;
            const double hp = p.value("hp", -1.0);
            if (hp < 0.0) continue;
            out.present += 1;
            out.total += hp;
            if (hp > 0.01) out.alive += 1;
        }
        return out;
    };
    // Read every frame once. Events, health, damage and the alive chart all
    // use these totals, so a long trace is not scanned again per chart.
    struct FrameStats { TeamStats teams[2]; };
    std::vector<FrameStats> stats(frames.size());
    for (size_t k = 0; k < frames.size(); ++k) {
        stats[k].teams[0] = teamStats(frames[k], 0);
        stats[k].teams[1] = teamStats(frames[k], 1);
    }
    TeamStats first[2];
    double hitBase[2] = { 0.0, 0.0 };
    if (!frames.empty()) {
        first[0] = stats[0].teams[0];
        first[1] = stats[0].teams[1];
        hitBase[0] = first[0].total;
        hitBase[1] = first[1].total;
    }
    for (size_t k = 1; k < frames.size(); ++k) {
        const double at = frames[k].value("t", 0.0);
        for (int team = 0; team < 2; ++team) {
            const TeamStats now = stats[k].teams[team];
            const TeamStats prev = stats[k - 1].teams[team];
            if (now.present == 0 || prev.present == 0) continue;
            const std::string side = team == 0 ? "blue" : "red";
            // A slow hit may take several samples to reach 20 points. Keep the
            // last high-water total so small drops add up instead of vanishing.
            if (now.total > hitBase[team]) hitBase[team] = now.total;
            if (now.alive < prev.alive) {
                const char* type = now.alive == 0 ? "wipe" : "down";
                events.push_back({
                    { "t", at }, { "frame", k }, { "team", team },
                    { "type", type }, { "text", side + " " + type }
                });
                hitBase[team] = now.total;
            } else if (hitBase[team] - now.total >= 20.0 && at - lastHit[team] >= 1.5) {
                lastHit[team] = at;
                hitBase[team] = now.total;
                events.push_back({
                    { "t", at }, { "frame", k }, { "team", team },
                    { "type", "hit" }, { "text", side + " hit" }
                });
            }
        }
    }

    // First down per team: the first recorded down or wipe event. A team with
    // no down keeps -1, so the page can say "none" without inventing a time.
    double firstDown[2] = { -1.0, -1.0 };
    double firstHit[2] = { -1.0, -1.0 };
    int downCount[2] = { 0, 0 };
    for (const auto& event : events) {
        const int team = event.value("team", -1);
        if (team < 0 || team > 1) continue;
        const std::string type = event.value("type", "");
        if (type == "down" || type == "wipe") {
            downCount[team] += 1;
            if (firstDown[team] < 0.0) firstDown[team] = event.value("t", 0.0);
        }
    }
    const auto downText = [](double at) {
        return at < 0.0 ? std::string("none") : hpText(at) + " s";
    };
    const auto downData = [](double at) {
        return at < 0.0 ? std::string("-1") : std::to_string(static_cast<int>(std::round(at)));
    };
    const std::string downCountBlock = "<div class=\"first-down\" id=\"down-count\" data-blue=\""
        + std::to_string(downCount[0]) + "\" data-red=\"" + std::to_string(downCount[1])
        + "\"><span>downs</span><b>blue " + std::to_string(downCount[0])
        + " &middot; red " + std::to_string(downCount[1]) + "</b></div>";

    // Event counts per filter group and the longest run of downs for one side
    // without a down by the other side in between. Only recorded events count:
    // a trace without downs has no streak and says so.
    int eventHits = 0;
    int eventDowns = 0;
    int eventOther = 0;
    for (const auto& event : events) {
        const std::string type = event.value("type", "");
        if (type == "hit") eventHits += 1;
        else if (type == "down" || type == "wipe") eventDowns += 1;
        else eventOther += 1;
    }
    struct DownStreak {
        int team = -1;
        int count = 0;
        double start = 0.0;
        double end = 0.0;
        size_t startFrame = 0;
        size_t endFrame = 0;
    };
    DownStreak streak;
    DownStreak current;
    for (const auto& event : events) {
        const std::string type = event.value("type", "");
        if (type != "down" && type != "wipe") continue;
        const int team = event.value("team", -1);
        if (team < 0 || team > 1) continue;
        const double at = event.value("t", 0.0);
        const size_t frame = event.value("frame", 0);
        if (current.team == team) {
            current.count += 1;
            current.end = at;
            current.endFrame = frame;
        } else {
            current = { team, 1, at, at, frame, frame };
        }
        if (current.count > streak.count) streak = current;
    }
    // Time with a man advantage: while both teams are present, count the
    // seconds where one side has more players alive. The trace has no kills or
    // economy, so this is the honest space-control signal it can support.
    double advantage[2] = { 0.0, 0.0 };
    int advantageSamples = 0;
    for (size_t k = 1; k < frames.size(); ++k) {
        const TeamStats before[2] = { stats[k - 1].teams[0], stats[k - 1].teams[1] };
        const TeamStats after[2] = { stats[k].teams[0], stats[k].teams[1] };
        if (before[0].present == 0 || before[1].present == 0
            || after[0].present == 0 || after[1].present == 0) continue;
        const double previous = frames[k - 1].value("t", 0.0);
        const double now = frames[k].value("t", 0.0);
        const double span = now - previous;
        if (span <= 0.0) continue;
        advantageSamples += 1;
        if (before[0].alive > before[1].alive) advantage[0] += span;
        else if (before[1].alive > before[0].alive) advantage[1] += span;
    }
    const double advantageTotal = advantage[0] + advantage[1];
    const int advantagePct[2] = {
        advantageTotal > 0.0 ? static_cast<int>(std::round((advantage[0] / advantageTotal) * 100.0)) : 0,
        advantageTotal > 0.0 ? static_cast<int>(std::round((advantage[1] / advantageTotal) * 100.0)) : 0
    };
    std::string advantageRows;
    for (int team = 0; team < 2; ++team) {
        const std::string side = team == 0 ? "blue" : "red";
        advantageRows += "<div class=\"share-row " + side + "\"><span>" + side + "</span>"
            + "<div class=\"share-track\"><i style=\"width:" + std::to_string(advantagePct[team])
            + "%\"></i></div><b>" + hpText(advantage[team]) + " s" + "</b></div>";
    }
    const std::string advantageBlock = advantageSamples > 0
        ? "<div class=\"share\" id=\"man-advantage\" data-blue=\"" + hpText(advantage[0])
            + "\" data-red=\"" + hpText(advantage[1]) + "\" data-samples=\""
            + std::to_string(advantageSamples) + "\" aria-label=\"Time with a man advantage: blue "
            + hpText(advantage[0]) + " seconds, red " + hpText(advantage[1]) + " seconds\">"
            + "<div class=\"share-head\"><span>time with a man advantage</span><b>"
            + hpText(advantageTotal) + " s</b></div>" + advantageRows + "</div>"
        : "<p class=\"share-empty\">No shared frames in this trace.</p>";
    // Lowest health: the closest each team came to a wipe, as a share of its
    // own opening health. A frame with one team missing is skipped, so the row
    // never compares a real total with a missing one.
    int lowPct[2] = { -1, -1 };
    double lowAt[2] = { -1.0, -1.0 };
    // Health comes from the raw frame, not from a position sample: a trace
    // with health but no head still names how close each team came to a wipe.
    double opening[2] = { 0.0, 0.0 };
    bool openingSet = false;
    if (trace.contains("frames") && trace["frames"].is_array()) {
        for (const auto& frame : trace["frames"]) {
            if (!frame.is_object() || !frame.contains("players") || !frame["players"].is_array())
                continue;
            double sum[2] = { 0.0, 0.0 };
            bool seen[2] = { false, false };
            for (const auto& player : frame["players"]) {
                if (!player.is_object() || !player.contains("team") || !player.contains("health"))
                    continue;
                if (!player["team"].is_number_integer() || !player["health"].is_number()) continue;
                const int team = player["team"].get<int>();
                const double health = player["health"].get<double>();
                if ((team != 0 && team != 1) || health < 0.0) continue;
                sum[team] += health;
                seen[team] = true;
            }
            if (!seen[0] || !seen[1]) continue;
            if (!openingSet) {
                opening[0] = sum[0];
                opening[1] = sum[1];
                openingSet = opening[0] > 0.0 && opening[1] > 0.0;
                if (!openingSet) break;
            }
            const double at = frame.value("t", 0.0);
            for (int team = 0; team < 2; ++team) {
                const int pct = static_cast<int>(std::round(std::max(0.0, std::min(100.0,
                    (sum[team] / opening[team]) * 100.0))));
                if (lowPct[team] < 0 || pct < lowPct[team]) {
                    lowPct[team] = pct;
                    lowAt[team] = at;
                }
            }
        }
    }
    const auto lowText = [](int pct, double at) {
        return pct < 0 ? std::string("none")
                       : std::to_string(pct) + "% at " + hpText(at) + " s";
    };
    const auto lowData = [](int pct) {
        return pct < 0 ? std::string("-1") : std::to_string(pct);
    };
    const auto lowTime = [](int pct, double at) {
        return pct < 0 ? std::string("-1") : hpText(at);
    };
    const std::string lowBlock = "<div class=\"first-down\" id=\"team-low\" data-blue=\""
        + lowData(lowPct[0]) + "\" data-red=\"" + lowData(lowPct[1])
        + "\" data-blue-t=\"" + lowTime(lowPct[0], lowAt[0])
        + "\" data-red-t=\"" + lowTime(lowPct[1], lowAt[1])
        + "\" aria-label=\"Lowest health: blue " + lowText(lowPct[0], lowAt[0])
        + ", red " + lowText(lowPct[1], lowAt[1]) + "\"><span>lowest health</span><b>blue "
        + lowText(lowPct[0], lowAt[0]) + " &middot; red " + lowText(lowPct[1], lowAt[1])
        + "</b></div>";
    const std::string firstDownBlock = "<div class=\"first-down\" id=\"first-down\" data-blue=\""
        + downData(firstDown[0]) + "\" data-red=\"" + downData(firstDown[1])
        + "\" aria-label=\"First down: blue " + downText(firstDown[0]) + ", red "
        + downText(firstDown[1]) + "\"><span>first down</span><b>blue " + downText(firstDown[0])
        + " &middot; red " + downText(firstDown[1]) + "</b></div>";
    // Death recap: each recorded down with the health both sides lost in the
    // five seconds before it. The trace carries no attacker id, so a row names
    // the side that went down and the two health losses only, never a killer.
    struct RecapRow { double t; size_t frame; std::string side; std::string type; double lost[2]; };
    std::vector<RecapRow> recaps;
    constexpr size_t recapLimit = 64;
    constexpr double recapWindow = 5.0;
    for (const auto& event : events) {
        const std::string type = event.value("type", "");
        if (type != "down" && type != "wipe") continue;
        const int atFrame = event.value("frame", 0);
        if (atFrame < 0 || static_cast<size_t>(atFrame) >= frames.size()) continue;
        const size_t frame = static_cast<size_t>(atFrame);
        const double at = frames[frame].value("t", 0.0);
        const double from = at - recapWindow;
        double lost[2] = { 0.0, 0.0 };
        for (size_t k = frame; k > 0; --k) {
            if (frames[k].value("t", 0.0) < from) break;
            for (int team = 0; team < 2; ++team) {
                const TeamStats now = stats[k].teams[team];
                const TeamStats prev = stats[k - 1].teams[team];
                if (now.present == 0 || prev.present == 0) continue;
                if (prev.total > now.total) lost[team] += prev.total - now.total;
            }
        }
        RecapRow row;
        row.t = at;
        row.frame = frame;
        row.type = type;
        row.side = event.value("team", 0) == 1 ? "red" : "blue";
        row.lost[0] = lost[0];
        row.lost[1] = lost[1];
        recaps.push_back(std::move(row));
    }
    const size_t recapShown = std::min(recaps.size(), recapLimit);
    std::string recapRows;
    for (size_t n = 0; n < recapShown; ++n) {
        const RecapRow& row = recaps[n];
        const std::string side = row.side;
        recapRows += "<tr class=\"" + side + "\" data-team=\"" + (side == "red" ? "1" : "0")
            + "\" data-frame=\"" + std::to_string(row.frame) + "\" data-time=\"" + hpText(row.t)
            + "\" data-blue-lost=\"" + hpText(row.lost[0]) + "\" data-red-lost=\"" + hpText(row.lost[1])
            + "\"><td>" + hpText(row.t) + " s</td><th scope=\"row\">" + side + " " + row.type
            + "</th><td>" + hpText(row.lost[0]) + " hp</td><td>" + hpText(row.lost[1])
            + " hp</td><td><button type=\"button\" class=\"recap-jump\" data-frame=\""
            + std::to_string(row.frame) + "\" aria-label=\"Jump to the " + side + " " + row.type
            + " at " + hpText(row.t) + " seconds\">jump</button></td></tr>";
    }
    const std::string recapNote = std::string("Health each side lost in the five seconds before the down. The trace has no attacker id, so the card names sides only.")
        + (recapShown < recaps.size()
            ? " Showing " + std::to_string(recapShown) + " of " + std::to_string(recaps.size()) + " downs."
            : std::string(""));
    const std::string recapHead = recaps.empty()
        ? std::string("no downs")
        : (recaps.size() == 1 ? std::string("1 down") : std::to_string(recaps.size()) + " downs");
    const std::string recapBlock = recaps.empty()
        ? "<section class=\"recap\" id=\"death-recap\" data-downs=\"0\" data-shown=\"0\" aria-label=\"Death recap\"><div class=\"recap-head\"><span>death recap</span><b>no downs</b></div><p class=\"recap-empty\">No downs in this trace.</p></section>"
        : "<section class=\"recap\" id=\"death-recap\" data-downs=\"" + std::to_string(recaps.size())
            + "\" data-shown=\"" + std::to_string(recapShown) + "\" aria-label=\"Death recap\">"
            + "<div class=\"recap-head\"><span>death recap</span><b>" + recapHead + "</b></div>"
            + "<table><caption>Health each side lost in the 5 s before each down</caption>"
            + "<thead><tr><th scope=\"col\">time</th><th scope=\"col\">down</th><th scope=\"col\">blue lost</th><th scope=\"col\">red lost</th><th scope=\"col\">frame</th></tr></thead>"
            + "<tbody>" + recapRows + "</tbody></table><p class=\"recap-note\">" + recapNote + "</p></section>";
    const std::string doctorRecap = recaps.empty()
        ? std::string("missing: no downs in this trace")
        : "ready: " + std::to_string(recaps.size()) + (recaps.size() == 1 ? " down" : " downs")
            + " &middot; last window blue " + hpText(recaps.back().lost[0]) + " hp &middot; red "
            + hpText(recaps.back().lost[1]) + " hp";
    // Damage per second: each pair of frames adds the health both teams lost
    // in that second. The strip is a plain histogram, not a moving average.
    std::vector<double> dpsBins;
    std::vector<std::pair<double, double>> leadSamples;
    std::vector<size_t> leadFrames;
    double taken[2] = { 0.0, 0.0 };
    if (!frames.empty()) {
        leadSamples.emplace_back(frames[0].value("t", 0.0), 0.0);
        leadFrames.push_back(0);
        const double lastAt = frames.back().value("t", 0.0);
        // The last second of a trace is the second the last frame belongs to,
        // not the next one: `ceil` always added an empty bar at the right edge
        // of a trace that ended mid-second. Six hours is the hard ceiling.
        constexpr size_t kMaxDpsBins = 7200;
        const size_t bins = std::min(kMaxDpsBins,
            static_cast<size_t>(std::max(0.0, std::floor(lastAt))) + 1);
        dpsBins.assign(std::max<size_t>(1, bins), 0.0);
        for (size_t k = 1; k < frames.size(); ++k) {
            const double at = frames[k].value("t", 0.0);
            const size_t bin = std::min(dpsBins.size() - 1,
                static_cast<size_t>(std::max(0.0, std::floor(at))));
            double damage = 0.0;
            for (int team = 0; team < 2; ++team) {
                const TeamStats now = stats[k].teams[team];
                const TeamStats prev = stats[k - 1].teams[team];
                if (now.present == 0 || prev.present == 0) continue;
                if (prev.total > now.total) {
                    const double lost = prev.total - now.total;
                    damage += lost;
                    taken[team] += lost;
                    if (firstHit[team] < 0.0) firstHit[team] = at;
                }
            }
            dpsBins[bin] += damage;
            leadSamples.emplace_back(at, taken[1] - taken[0]);
            leadFrames.push_back(k);
        }
    }
    const double dpsPeak = dpsBins.empty()
        ? 0.0 : *std::max_element(dpsBins.begin(), dpsBins.end());
    std::string dpsBars;
    for (size_t k = 0; k < dpsBins.size(); ++k) {
        const double share = dpsPeak > 0.0 ? (dpsBins[k] / dpsPeak) * 100.0 : 0.0;
        dpsBars += "<i style=\"height:" + hpText(share)
            + "%\" title=\"" + hpText(dpsBins[k]) + " hp/s at "
            + std::to_string(k) + " s\"></i>";
    }
    const std::string firstHitBlock = "<div class=\"first-down\" id=\"first-hit\" data-blue=\""
        + downData(firstHit[0]) + "\" data-red=\"" + downData(firstHit[1])
        + "\" aria-label=\"First hit: blue " + downText(firstHit[0]) + ", red "
        + downText(firstHit[1]) + "\"><span>first hit</span><b>blue " + downText(firstHit[0])
        + " &middot; red " + downText(firstHit[1]) + "</b></div>";

    // Damage dealt by a team is the health the other team lost. The two bars
    // always add to the same total, so the share is easy to check.
    // Team health over time: a flat two-line chart. Each team is a share of
    // its own opening health, so unequal team sizes still compare without a
    // hidden scale. The page samples at most 64 points and always keeps the
    // last frame, which bounds the HTML on a 20k-frame trace.
    std::string healthBlock;
    if (frames.empty()) {
        healthBlock = "<div class=\"health\" id=\"team-health\" data-points=\"0\" "
            "data-blue-final=\"0\" data-red-final=\"0\" aria-label=\"Team health over time: no samples\">"
            "<div class=\"health-head\"><span>team health</span><b>no samples</b></div>"
            "<p class=\"health-empty\">No health samples in this trace.</p></div>";
    } else {
        const TeamStats open[2] = { stats[0].teams[0], stats[0].teams[1] };
        const TeamStats close = stats.back().teams[0];
        const TeamStats closeRed = stats.back().teams[1];
        const double base[2] = { open[0].total, open[1].total };
        const double span = std::max(0.001, frames.back().value("t", 0.0));
        const size_t step = std::max<size_t>(1, frames.size() / 64);
        std::string bluePoints;
        std::string redPoints;
        size_t samples = 0;
        auto addPoint = [&](size_t index) {
            if (index >= frames.size()) return;
            const TeamStats now[2] = { stats[index].teams[0], stats[index].teams[1] };
            if (now[0].present == 0 || now[1].present == 0) return;
            if (base[0] <= 0.0 || base[1] <= 0.0) return;
            const double at = frames[index].value("t", 0.0);
            const double x = std::max(0.0, std::min(100.0, (at / span) * 100.0));
            const double blue = std::max(0.0, std::min(100.0, (now[0].total / base[0]) * 100.0));
            const double red = std::max(0.0, std::min(100.0, (now[1].total / base[1]) * 100.0));
            auto point = [&](double value) {
                std::ostringstream text;
                text << std::fixed << std::setprecision(2) << x << ","
                     << (40.0 - value * 0.4);
                return text.str();
            };
            if (!bluePoints.empty()) bluePoints += " ";
            if (!redPoints.empty()) redPoints += " ";
            bluePoints += point(blue);
            redPoints += point(red);
            ++samples;
        };
        for (size_t k = 0; k < frames.size(); k += step) addPoint(k);
        if ((frames.size() - 1) % step != 0) addPoint(frames.size() - 1);
        const double blueFinal = base[0] > 0.0
            ? std::max(0.0, std::min(100.0, (close.total / base[0]) * 100.0)) : 0.0;
        const double redFinal = base[1] > 0.0
            ? std::max(0.0, std::min(100.0, (closeRed.total / base[1]) * 100.0)) : 0.0;
        if (samples == 0) {
            healthBlock = "<p class=\"health-empty\">No health samples in this trace.</p>";
        } else {
            healthBlock = "<svg viewBox=\"0 0 100 40\" preserveAspectRatio=\"none\" role=\"img\" aria-label=\"Team health over time: blue "
                + hpText(blueFinal) + "%, red " + hpText(redFinal) + "%\">"
                + "<line x1=\"0\" y1=\"20\" x2=\"100\" y2=\"20\" class=\"grid\"/>"
                + "<polyline class=\"blue\" points=\"" + bluePoints + "\"/>"
                + "<polyline class=\"red\" points=\"" + redPoints + "\"/>"
                + "</svg>";
        }
        const std::string finalText = samples == 0
            ? "no samples" : "blue " + hpText(blueFinal) + "% · red " + hpText(redFinal) + "%";
        healthBlock = "<div class=\"health-head\"><span>team health</span><b>" + finalText + "</b></div>"
            + healthBlock;
        healthBlock = "<div class=\"health\" id=\"team-health\" data-points=\""
            + std::to_string(samples) + "\" data-blue-final=\"" + hpText(blueFinal)
            + "\" data-red-final=\"" + hpText(redFinal) + "\" aria-label=\"Team health over time: blue "
            + hpText(blueFinal) + "%, red " + hpText(redFinal) + "%\">" + healthBlock + "</div>";
    }

    // Alive count: the number of living players on each team in every shared
    // frame. A count change adds one step and a dashed line marks a down. The
    // trace has no respawn events, so the page reports recorded frames only.
    struct AliveSample { double t; int blue; int red; };
    std::vector<AliveSample> aliveSamples;
    bool aliveHasShared = false;
    if (!frames.empty()) {
        int lastBlue = -1;
        int lastRed = -1;
        for (size_t k = 0; k < frames.size(); ++k) {
            const TeamStats& blue = stats[k].teams[0];
            const TeamStats& red = stats[k].teams[1];
            if (blue.present == 0 || red.present == 0) continue;
            aliveHasShared = true;
            if (lastBlue < 0 || blue.alive != lastBlue || red.alive != lastRed) {
                aliveSamples.push_back({ frames[k].value("t", 0.0), blue.alive, red.alive });
                lastBlue = blue.alive;
                lastRed = red.alive;
            }
        }
    }
    // A long trace can hold many downs. Keep the first and the last change and
    // bound the page at 64 samples; the note says when the view is sampled.
    std::vector<AliveSample> aliveShown = aliveSamples;
    constexpr size_t aliveLimit = 64;
    if (aliveShown.size() > aliveLimit) {
        aliveShown.clear();
        const double aliveStep = static_cast<double>(aliveSamples.size() - 1)
            / static_cast<double>(aliveLimit - 1);
        for (size_t n = 0; n < aliveLimit; ++n) {
            aliveShown.push_back(aliveSamples[static_cast<size_t>(std::llround(n * aliveStep))]);
        }
    }
    int aliveMax = 1;
    for (const auto& sample : aliveSamples) {
        aliveMax = std::max(aliveMax, std::max(sample.blue, sample.red));
    }
    const double aliveSpan = std::max(0.001, frames.empty() ? 0.0 : frames.back().value("t", 0.0));
    auto aliveY = [&](int count) {
        return 95.0 - (static_cast<double>(count) / static_cast<double>(aliveMax)) * 90.0;
    };
    std::string aliveBluePoints;
    std::string aliveRedPoints;
    std::string aliveDownLines;
    if (!aliveShown.empty()) {
        double prevX = 0.0;
        double prevBlueY = 0.0;
        double prevRedY = 0.0;
        int prevBlue = aliveShown[0].blue;
        int prevRed = aliveShown[0].red;
        for (size_t n = 0; n < aliveShown.size(); ++n) {
            const AliveSample& sample = aliveShown[n];
            const double x = std::max(0.0, std::min(100.0, (sample.t / aliveSpan) * 100.0));
            const double blueY = aliveY(sample.blue);
            const double redY = aliveY(sample.red);
            if (n == 0) {
                aliveBluePoints = hpText(x) + "," + hpText(blueY);
                aliveRedPoints = hpText(x) + "," + hpText(redY);
            } else {
                aliveBluePoints += " " + hpText(prevX) + "," + hpText(prevBlueY)
                    + " " + hpText(x) + "," + hpText(prevBlueY)
                    + " " + hpText(x) + "," + hpText(blueY);
                aliveRedPoints += " " + hpText(prevX) + "," + hpText(prevRedY)
                    + " " + hpText(x) + "," + hpText(prevRedY)
                    + " " + hpText(x) + "," + hpText(redY);
                if (sample.blue < prevBlue || sample.red < prevRed) {
                    aliveDownLines += "<line class=\"down\" x1=\"" + hpText(x)
                        + "\" y1=\"0\" x2=\"" + hpText(x) + "\" y2=\"100\"></line>";
                }
            }
            prevX = x;
            prevBlueY = blueY;
            prevRedY = redY;
            prevBlue = sample.blue;
            prevRed = sample.red;
        }
        // A step line must reach the right edge, even when the last down came
        // early in the trace.
        if (prevX < 100.0) {
            aliveBluePoints += " 100," + hpText(prevBlueY);
            aliveRedPoints += " 100," + hpText(prevRedY);
        }
    }
    auto aliveSide = [](const char* side, int start, int end) {
        std::string out = std::string(side) + " " + std::to_string(start);
        if (start != end) out += " &rarr; " + std::to_string(end);
        return out;
    };
    const std::string aliveText = aliveSamples.empty()
        ? std::string("no shared frames")
        : aliveSide("blue", aliveSamples.front().blue, aliveSamples.back().blue)
            + " &middot; " + aliveSide("red", aliveSamples.front().red, aliveSamples.back().red);
    const std::string aliveAria = aliveSamples.empty()
        ? std::string("Alive players over time: no shared frames")
        : "Alive players over time: blue " + std::to_string(aliveSamples.front().blue)
            + (aliveSamples.front().blue == aliveSamples.back().blue ? std::string("")
                : " to " + std::to_string(aliveSamples.back().blue))
            + ", red " + std::to_string(aliveSamples.front().red)
            + (aliveSamples.front().red == aliveSamples.back().red ? std::string("")
                : " to " + std::to_string(aliveSamples.back().red));
    std::string aliveRows;
    for (const auto& sample : aliveShown) {
        aliveRows += "<tr><td>" + hpText(sample.t) + " s</td><td>"
            + std::to_string(sample.blue) + "</td><td>" + std::to_string(sample.red)
            + "</td></tr>";
    }
    std::string aliveNote = "Living players in each recorded frame. A dashed line marks a down.";
    if (aliveShown.size() < aliveSamples.size()) {
        aliveNote += " Showing " + std::to_string(aliveShown.size()) + " of "
            + std::to_string(aliveSamples.size()) + " changes.";
    }
    const std::string aliveBlock = aliveShown.empty()
        ? "<div class=\"health\" id=\"alive-count\" data-blue-start=\"0\" data-red-start=\"0\" data-blue-end=\"0\" data-red-end=\"0\" data-points=\"0\" data-changes=\"0\" aria-label=\"Alive players over time: no shared frames\">"
            "<div class=\"health-head\"><span>alive players</span><b>no shared frames</b></div>"
            "<p class=\"health-empty\">"
            + std::string(frames.empty() ? "No frames in this trace."
                : "Both teams need one living player in one frame.") + "</p></div>"
        : "<div class=\"health\" id=\"alive-count\" data-blue-start=\""
            + std::to_string(aliveSamples.front().blue) + "\" data-red-start=\""
            + std::to_string(aliveSamples.front().red) + "\" data-blue-end=\""
            + std::to_string(aliveSamples.back().blue) + "\" data-red-end=\""
            + std::to_string(aliveSamples.back().red) + "\" data-points=\""
            + std::to_string(aliveShown.size()) + "\" data-changes=\""
            + std::to_string(aliveSamples.size()) + "\" aria-label=\"" + aliveAria + "\">"
            + "<div class=\"health-head\"><span>alive players</span><b>" + aliveText
            + "</b></div><svg viewBox=\"0 0 100 100\" preserveAspectRatio=\"none\" role=\"img\" aria-label=\"Living players per team over time\">"
            + "<polyline class=\"blue\" points=\"" + aliveBluePoints + "\"></polyline>"
            + "<polyline class=\"red\" points=\"" + aliveRedPoints + "\"></polyline>"
            + aliveDownLines + "</svg><p class=\"alive-note\">" + aliveNote + "</p>"
            + "<details class=\"data-table\"><summary>Alive count data</summary><table><caption>Alive count changes</caption><thead><tr><th>time</th><th>blue alive</th><th>red alive</th></tr></thead><tbody>"
            + aliveRows + "</tbody></table></details></div>";

    const double dealt[2] = { taken[1], taken[0] };
    const double dealtTotal = dealt[0] + dealt[1];
    // A flat two-team comparison: what each side dealt, and what it took.
    // Both values come from the same recorded health deltas as the share.
    const double compareMax = std::max({
        dealt[0], dealt[1], taken[0], taken[1], 0.0
    });
    std::string tradeRows;
    for (int team = 0; team < 2; ++team) {
        const double dealtShare = compareMax > 0.0 ? (dealt[team] / compareMax) * 100.0 : 0.0;
        const double takenShare = compareMax > 0.0 ? (taken[team] / compareMax) * 100.0 : 0.0;
        const std::string side = team == 0 ? "blue" : "red";
        tradeRows += "<div class=\"trade-row " + side + "\"><span>" + side + "</span>"
            + "<div class=\"trade-meters\"><div class=\"trade-track\"><i class=\"dealt\" style=\"width:"
            + hpText(dealtShare) + "%\"></i></div><div class=\"trade-track\"><i class=\"taken\" style=\"width:"
            + hpText(takenShare) + "%\"></i></div></div>"
            + "<b>dealt " + hpText(dealt[team]) + " &middot; taken " + hpText(taken[team]) + "</b></div>";
    }
    std::string tradeBlock;
    if (dealtTotal > 0.0 || taken[0] > 0.0 || taken[1] > 0.0) {
        tradeBlock = "<div class=\"trade\" id=\"damage-trade\" data-blue-dealt=\"" + hpText(dealt[0])
            + "\" data-blue-taken=\"" + hpText(taken[0]) + "\" data-red-dealt=\"" + hpText(dealt[1])
            + "\" data-red-taken=\"" + hpText(taken[1]) + "\" role=\"img\" aria-label=\"Damage dealt and taken: blue dealt "
            + hpText(dealt[0]) + " and took " + hpText(taken[0]) + "; red dealt " + hpText(dealt[1])
            + " and took " + hpText(taken[1]) + " hp\">"
            + "<div class=\"trade-head\"><span>damage dealt vs taken</span><b><span class=\"dealt-key\">dealt &#9632;</span> &middot; <span class=\"taken-key\">taken &#9632;</span></b></div>"
            + tradeRows + "</div>";
    } else {
        tradeBlock = "<p class=\"trade-empty\">No damage in this trace.</p>";
    }
    const int sharePct[2] = {
        dealtTotal > 0.0 ? static_cast<int>(std::round((dealt[0] / dealtTotal) * 100.0)) : 0,
        dealtTotal > 0.0 ? static_cast<int>(std::round((dealt[1] / dealtTotal) * 100.0)) : 0
    };
    // Side scoreboard. The trace records health, teams and positions, not
    // player ids or attacker ids, so each row names a side instead of a player
    // and the numbers are counted from the recorded frames only.
    int hitTaken[2] = { 0, 0 };
    for (const auto& event : events) {
        const int team = event.value("team", -1);
        if (team < 0 || team > 1) continue;
        if (event.value("type", "") == "hit") hitTaken[team] += 1;
    }
    const auto kdText = [](int kills, int deaths) {
        if (deaths == 0) return kills > 0 ? std::string("no downs") : std::string("none");
        return hpText(static_cast<double>(kills) / static_cast<double>(deaths));
    };
    const auto kdData = [](int kills, int deaths) {
        if (deaths == 0) return std::string("-1");
        return hpText(static_cast<double>(kills) / static_cast<double>(deaths));
    };
    std::string scoreRows;
    for (int team = 0; team < 2; ++team) {
        const std::string side = team == 0 ? "blue" : "red";
        const int kills = downCount[1 - team];
        const int deaths = downCount[team];
        scoreRows += "<tr class=\"" + side + "\" data-side=\"" + side + "\">"
            + "<th scope=\"row\">" + side + "</th>"
            + "<td>" + std::to_string(hitTaken[team]) + "</td>"
            + "<td>" + hpText(dealt[team]) + " hp</td>"
            + "<td>" + std::to_string(deaths) + "</td>"
            + "<td>" + kdText(kills, deaths) + "</td></tr>";
    }
    const std::string scoreBlock = "<section class=\"scoreboard\" id=\"scoreboard\" data-blue-hits=\""
        + std::to_string(hitTaken[0]) + "\" data-red-hits=\"" + std::to_string(hitTaken[1])
        + "\" data-blue-damage=\"" + hpText(dealt[0]) + "\" data-red-damage=\"" + hpText(dealt[1])
        + "\" data-blue-downs=\"" + std::to_string(downCount[0]) + "\" data-red-downs=\""
        + std::to_string(downCount[1]) + "\" data-blue-kd=\"" + kdData(downCount[1], downCount[0])
        + "\" data-red-kd=\"" + kdData(downCount[0], downCount[1])
        + "\" aria-label=\"Side scoreboard\">"
        + "<table><caption>side scoreboard</caption><thead><tr><th scope=\"col\">side</th><th scope=\"col\">hits taken</th>"
        + "<th scope=\"col\">damage dealt</th><th scope=\"col\">downs</th><th scope=\"col\">k/d</th></tr></thead><tbody>"
        + scoreRows + "</tbody></table>"
        + "<p class=\"score-note\">the trace has no player ids, so this table is by side</p></section>";
    std::string shareRows;
    if (dealtTotal > 0.0) {
        for (int team = 0; team < 2; ++team) {
            shareRows += "<div class=\"share-row " + std::string(team == 0 ? "blue\"" : "red\"")
                + "><span>" + std::string(team == 0 ? "blue" : "red") + "</span>"
                + "<div class=\"share-track\"><i style=\"width:" + hpText(sharePct[team])
                + "%\"></i></div><b>" + hpText(dealt[team]) + " hp &middot; "
                + std::to_string(sharePct[team]) + "%</b></div>";
        }
    } else {
        shareRows = "<p class=\"share-empty\">No damage in this trace.</p>";
    }

    // Team spread: the average distance between living teammates. A team
    // that holds together keeps the line low; a split shows a jump. Both
    // teams must have two living players in the same frame, so the chart
    // never compares a real spread with a missing one.
    auto teamSpread = [](const nlohmann::json& frame, int team) {
        std::vector<std::pair<double, double>> points;
        for (const auto& player : frame["players"]) {
            if (player.value("team", -1) != team) continue;
            if (player.value("hp", -1.0) <= 0.01) continue;
            points.emplace_back(player.value("x", 0.0), player.value("z", 0.0));
        }
        if (points.size() < 2) return -1.0;
        double total = 0.0;
        int pairs = 0;
        for (size_t a = 0; a < points.size(); ++a) {
            for (size_t b = a + 1; b < points.size(); ++b) {
                const double dx = points[a].first - points[b].first;
                const double dz = points[a].second - points[b].second;
                total += std::sqrt(dx * dx + dz * dz);
                pairs += 1;
            }
        }
        return pairs > 0 ? total / pairs : -1.0;
    };
    struct SpreadSample { double t; double blue; double red; };
    std::vector<SpreadSample> spreadSamples;
    if (!frames.empty()) {
        const size_t step = std::max<size_t>(1, frames.size() / 64);
        for (size_t k = 0; k < frames.size(); k += step) {
            const double blue = teamSpread(frames[k], 0);
            const double red = teamSpread(frames[k], 1);
            if (blue < 0.0 || red < 0.0) continue;
            spreadSamples.push_back({ frames[k].value("t", 0.0), blue, red });
        }
        if (!frames.empty() && (spreadSamples.empty()
                || spreadSamples.back().t < frames.back().value("t", 0.0))) {
            const double blue = teamSpread(frames.back(), 0);
            const double red = teamSpread(frames.back(), 1);
            if (blue >= 0.0 && red >= 0.0) {
                spreadSamples.push_back({ frames.back().value("t", 0.0), blue, red });
            }
        }
    }
    double spreadMax = 0.0;
    double spreadPeak = 0.0;
    double spreadPeakAt = 0.0;
    int spreadPeakTeam = 0;
    for (const auto& sample : spreadSamples) {
        spreadMax = std::max(spreadMax, std::max(sample.blue, sample.red));
        for (int team = 0; team < 2; ++team) {
            const double value = team == 0 ? sample.blue : sample.red;
            if (value > spreadPeak) {
                spreadPeak = value;
                spreadPeakAt = sample.t;
                spreadPeakTeam = team;
            }
        }
    }
    std::string spreadBlue;
    std::string spreadRed;
    const double spreadSpan = std::max(0.001, frames.empty() ? 0.0 : frames.back().value("t", 0.0));
    for (const auto& sample : spreadSamples) {
        const double x = std::max(0.0, std::min(100.0, (sample.t / spreadSpan) * 100.0));
        // Keep the top and the bottom of the line inside the box. A flat run
        // at the maximum sat on the border and read as an empty chart.
        const double by = 97.0 - (spreadMax > 0.0 ? (sample.blue / spreadMax) * 94.0 : 0.0);
        const double ry = 97.0 - (spreadMax > 0.0 ? (sample.red / spreadMax) * 94.0 : 0.0);
        spreadBlue += hpText(x) + "," + hpText(by) + " ";
        spreadRed += hpText(x) + "," + hpText(ry) + " ";
    }
    const std::string spreadText = spreadSamples.empty()
        ? std::string("no shared pairs")
        : "blue " + hpText(spreadSamples.back().blue) + " · red "
            + hpText(spreadSamples.back().red) + " units";
    const std::string spreadPeakNote = spreadSamples.empty()
        ? std::string()
        : " Widest split: " + (spreadPeakTeam == 0 ? std::string("blue") : std::string("red"))
            + " " + hpText(spreadPeak) + " units at " + hpText(spreadPeakAt) + " s.";
    const std::string spreadBlock = "<div class=\"spread\" id=\"team-spread\" data-blue=\""
        + (spreadSamples.empty() ? std::string("") : hpText(spreadSamples.back().blue))
        + "\" data-red=\"" + (spreadSamples.empty() ? std::string("") : hpText(spreadSamples.back().red))
        + "\" data-points=\"" + std::to_string(spreadSamples.size())
        + "\" data-peak=\"" + (spreadSamples.empty() ? std::string("") : hpText(spreadPeak))
        + "\" data-peak-team=\"" + (spreadSamples.empty() ? std::string("")
            : (spreadPeakTeam == 0 ? std::string("blue") : std::string("red")))
        + "\" data-peak-t=\"" + (spreadSamples.empty() ? std::string("") : hpText(spreadPeakAt))
        + "\" aria-label=\"Team spread: " + spreadText + "\">"
        + "<div class=\"spread-head\"><span>team spread</span><b>" + spreadText + "</b></div>"
        + (spreadSamples.empty()
            ? std::string("<p class=\"spread-empty\">Both teams need two living players in one frame.</p>")
            : "<svg viewBox=\"0 0 100 100\" preserveAspectRatio=\"none\" role=\"img\" aria-label=\"Average distance between living teammates over time\"><polyline class=\"blue\" points=\""
                + spreadBlue + "\"></polyline><polyline class=\"red\" points=\"" + spreadRed
                + "\"></polyline></svg>")
        + "<p class=\"spread-note\">Average distance between living teammates. Lower means they hold together."
        + spreadPeakNote + "</p></div>";

    // Team pressure: for each living player, the distance to the nearest living
    // enemy, averaged per team. Unlike team spread, this works with one player
    // on a side. A lower line means the team is closing space and applying
    // pressure; a high line means it is playing apart.
    auto teamPressure = [](const nlohmann::json& frame, int team) {
        std::vector<std::pair<double, double>> allies;
        std::vector<std::pair<double, double>> enemies;
        for (const auto& player : frame["players"]) {
            if (player.value("hp", -1.0) <= 0.01) continue;
            const std::pair<double, double> point(
                player.value("x", 0.0), player.value("z", 0.0));
            if (player.value("team", -1) == team) allies.push_back(point);
            else if (player.value("team", -1) == (team == 0 ? 1 : 0)) enemies.push_back(point);
        }
        if (allies.empty() || enemies.empty()) return -1.0;
        double total = 0.0;
        for (const auto& ally : allies) {
            double nearest = 1e100;
            for (const auto& enemy : enemies) {
                const double dx = ally.first - enemy.first;
                const double dz = ally.second - enemy.second;
                nearest = std::min(nearest, std::sqrt(dx * dx + dz * dz));
            }
            total += nearest;
        }
        return total / static_cast<double>(allies.size());
    };
    struct PressureSample { double t; double blue; double red; };
    std::vector<PressureSample> pressureSamples;
    if (!frames.empty()) {
        const size_t step = std::max<size_t>(1, frames.size() / 64);
        for (size_t k = 0; k < frames.size(); k += step) {
            const double blue = teamPressure(frames[k], 0);
            const double red = teamPressure(frames[k], 1);
            if (blue < 0.0 || red < 0.0) continue;
            pressureSamples.push_back({ frames[k].value("t", 0.0), blue, red });
        }
        if (!frames.empty() && (pressureSamples.empty()
                || pressureSamples.back().t < frames.back().value("t", 0.0))) {
            const double blue = teamPressure(frames.back(), 0);
            const double red = teamPressure(frames.back(), 1);
            if (blue >= 0.0 && red >= 0.0) {
                pressureSamples.push_back({ frames.back().value("t", 0.0), blue, red });
            }
        }
    }
    double pressureMax = 0.0;
    for (const auto& sample : pressureSamples) {
        pressureMax = std::max(pressureMax, std::max(sample.blue, sample.red));
    }
    std::string pressureBlue;
    std::string pressureRed;
    const double pressureSpan = std::max(0.001, frames.empty() ? 0.0 : frames.back().value("t", 0.0));
    for (const auto& sample : pressureSamples) {
        const double x = std::max(0.0, std::min(100.0, (sample.t / pressureSpan) * 100.0));
        const double by = 97.0 - (pressureMax > 0.0 ? (sample.blue / pressureMax) * 94.0 : 0.0);
        const double ry = 97.0 - (pressureMax > 0.0 ? (sample.red / pressureMax) * 94.0 : 0.0);
        pressureBlue += hpText(x) + "," + hpText(by) + " ";
        pressureRed += hpText(x) + "," + hpText(ry) + " ";
    }
    const std::string pressureText = pressureSamples.empty()
        ? std::string("no shared samples")
        : "blue " + hpText(pressureSamples.back().blue) + " · red "
            + hpText(pressureSamples.back().red) + " units";
    const std::string pressureBlock = "<div class=\"spread\" id=\"team-pressure\" data-blue=\""
        + (pressureSamples.empty() ? std::string("") : hpText(pressureSamples.back().blue))
        + "\" data-red=\"" + (pressureSamples.empty() ? std::string("") : hpText(pressureSamples.back().red))
        + "\" data-points=\"" + std::to_string(pressureSamples.size())
        + "\" aria-label=\"Team pressure: " + pressureText + "\">"
        + "<div class=\"spread-head\"><span>team pressure</span><b>" + pressureText + "</b></div>"
        + (pressureSamples.empty()
            ? std::string("<p class=\"spread-empty\">Both teams need one living player in one frame.</p>")
            : "<svg viewBox=\"0 0 100 100\" preserveAspectRatio=\"none\" role=\"img\" aria-label=\"Average distance to the nearest enemy over time\"><polyline class=\"blue\" points=\""
                + pressureBlue + "\"></polyline><polyline class=\"red\" points=\"" + pressureRed
                + "\"></polyline></svg>")
        + "<p class=\"spread-note\">Average distance from each living player to the nearest enemy. Lower means pressure.</p></div>";

    // Map control: each sample divides the recorded play area into a 16 by 16
    // grid. A cell goes to the team with the nearest living player. It is a
    // position proxy, not an objective claim, and the page says so. The work
    // is capped at 64 samples so a long trace cannot grow the page without a
    // bound.
    struct MapSample { double t; double blue; double red; };
    std::vector<MapSample> mapSamples;
    double mapMinX = 0.0, mapMaxX = 0.0, mapMinZ = 0.0, mapMaxZ = 0.0;
    bool mapHasPoint = false;
    for (const auto& frame : frames) {
        for (const auto& player : frame["players"]) {
            const double x = player.value("x", 0.0);
            const double z = player.value("z", 0.0);
            if (!mapHasPoint) {
                mapMinX = mapMaxX = x;
                mapMinZ = mapMaxZ = z;
                mapHasPoint = true;
            } else {
                mapMinX = std::min(mapMinX, x);
                mapMaxX = std::max(mapMaxX, x);
                mapMinZ = std::min(mapMinZ, z);
                mapMaxZ = std::max(mapMaxZ, z);
            }
        }
    }
    if (mapHasPoint) {
        constexpr int grid = 16;
        auto addMapSample = [&](size_t index) {
            if (index >= frames.size()) return;
            std::vector<MapPoint> blue;
            std::vector<MapPoint> red;
            for (const auto& player : frames[index]["players"]) {
                const double hp = player.value("hp", -1.0);
                if (hp >= 0.0 && hp <= 0.01) continue;
                const int team = player.value("team", -1);
                if (team != 0 && team != 1) continue;
                (team == 0 ? blue : red).push_back({
                    player.value("x", 0.0), player.value("z", 0.0) });
            }
            if (blue.empty() || red.empty()) return;
            const MapControl control = mapControl(blue, red, mapMinX, mapMaxX,
                mapMinZ, mapMaxZ, grid);
            if (control.cells <= 0) return;
            mapSamples.push_back({ frames[index].value("t", 0.0),
                control.blueShare, 100.0 - control.blueShare });
        };
        const size_t step = std::max<size_t>(1, frames.size() / 64);
        for (size_t k = 0; k < frames.size(); k += step) addMapSample(k);
        if ((frames.size() - 1) % step != 0) addMapSample(frames.size() - 1);
    }
    std::string mapBlue;
    std::string mapRed;
    const double mapSpan = std::max(0.001, frames.empty() ? 0.0 : frames.back().value("t", 0.0));
    for (const auto& sample : mapSamples) {
        const double x = std::max(0.0, std::min(100.0, (sample.t / mapSpan) * 100.0));
        mapBlue += hpText(x) + "," + hpText(100.0 - sample.blue) + " ";
        mapRed += hpText(x) + "," + hpText(100.0 - sample.red) + " ";
    }
    const std::string mapText = mapSamples.empty()
        ? std::string("no samples")
        : "blue " + hpText(mapSamples.back().blue) + "% · red "
            + hpText(mapSamples.back().red) + "%";
    std::string mapRows;
    for (const auto& sample : mapSamples) {
        mapRows += "<tr><td>" + hpText(sample.t) + " s</td><td>"
            + hpText(sample.blue) + "%</td><td>" + hpText(sample.red) + "%</td></tr>";
    }
    const std::string mapBlock = "<div class=\"spread map-control\" id=\"map-control\" data-blue=\""
        + (mapSamples.empty() ? std::string("") : hpText(mapSamples.back().blue))
        + "\" data-red=\"" + (mapSamples.empty() ? std::string("") : hpText(mapSamples.back().red))
        + "\" data-points=\"" + std::to_string(mapSamples.size())
        + "\" aria-label=\"Map control: " + mapText + "\">"
        + "<div class=\"spread-head\"><span>map control</span><b>" + mapText + "</b></div>"
        + (mapSamples.empty()
            ? std::string("<p class=\"spread-empty\">Both teams need one living player in one frame.</p>")
            : "<svg viewBox=\"0 0 100 100\" preserveAspectRatio=\"none\" role=\"img\" aria-label=\"Share of recorded map cells closest to each team over time\"><polyline class=\"blue\" points=\""
                + mapBlue + "\"></polyline><polyline class=\"red\" points=\"" + mapRed
                + "\"></polyline></svg>")
        + "<p class=\"spread-note\">Each point is the share of recorded map cells closest to each team. It is a position proxy, not an objective claim.</p>"
        + (mapSamples.empty() ? std::string("")
            : "<details class=\"data-table\"><summary>Map control data</summary><table><caption>Map control samples</caption><thead><tr><th>time</th><th>blue</th><th>red</th></tr></thead><tbody>"
                + mapRows + "</tbody></table></details>")
        + "</div>";

    double leadFinal = 0.0;
    double leadPeak = 0.0;
    for (const auto& sample : leadSamples) {
        leadFinal = sample.second;
        if (std::abs(sample.second) > std::abs(leadPeak)) leadPeak = sample.second;
    }
    std::string leadPoints;
    const double leadSpan = std::max(0.001, frames.empty() ? 0.0 : frames.back().value("t", 0.0));
    const double leadMax = std::max(std::abs(leadPeak), 1.0);
    for (const auto& sample : leadSamples) {
        const double x = std::max(0.0, std::min(100.0, (sample.first / leadSpan) * 100.0));
        const double y = 50.0 - (sample.second / leadMax) * 40.0;
        leadPoints += hpText(x) + "," + hpText(y) + " ";
    }
    const std::string leadText = std::abs(leadFinal) < 0.05
        ? std::string("even")
        : (leadFinal > 0.0 ? "blue +" : "red +") + hpText(std::abs(leadFinal)) + " hp";
    const std::string leadPeakText = std::abs(leadPeak) < 0.05
        ? std::string("peak even")
        : "peak " + std::string(leadPeak > 0.0 ? "blue +" : "red +") + hpText(std::abs(leadPeak)) + " hp";
    const std::string leadBlock = dealtTotal <= 0.0
        ? "<div class=\"spread\" id=\"damage-lead\" data-final=\"0\" data-peak=\"0\" data-points=\"0\" aria-label=\"Damage lead: no damage\"><div class=\"spread-head\"><span>damage lead</span><b>no damage</b></div><p class=\"spread-empty\">No damage in this trace.</p></div>"
        : "<div class=\"spread\" id=\"damage-lead\" data-final=\"" + signedHp(leadFinal)
            + "\" data-peak=\"" + signedHp(leadPeak) + "\" data-points=\""
            + std::to_string(leadSamples.size()) + "\" aria-label=\"Damage lead: "
            + leadText + ", " + leadPeakText + "\">"
            + "<div class=\"spread-head\"><span>damage lead</span><b>" + leadText
            + " &middot; " + leadPeakText + "</b></div>"
            + "<svg viewBox=\"0 0 100 100\" preserveAspectRatio=\"none\" role=\"img\" aria-label=\"Cumulative damage lead: blue minus red\"><line class=\"zero\" x1=\"0\" y1=\"50\" x2=\"100\" y2=\"50\"></line><polyline class=\"lead\" points=\""
            + leadPoints + "\"></polyline></svg>"
            + "<p class=\"spread-note\">Blue above the zero line means blue leads. Red below means red leads.</p></div>";

    // Largest 5 s swing: the biggest change in the cumulative damage lead
    // over a rolling five-second window. A trace shorter than five seconds
    // uses the whole trace and says so. This is a damage signal, not an
    // objective claim.
    struct Swing {
        double hp = 0.0;
        int side = 0;
        double start = 0.0;
        double end = 0.0;
        size_t startFrame = 0;
        size_t endFrame = 0;
        bool shortTrace = false;
    };
    Swing swing;
    if (dealtTotal > 0.0 && leadSamples.size() > 1) {
        const double duration = frames.empty() ? 0.0 : frames.back().value("t", 0.0);
        auto consider = [&](size_t from, size_t to) {
            if (from >= to || to >= leadSamples.size()) return;
            const double delta = leadSamples[to].second - leadSamples[from].second;
            if (std::abs(delta) <= swing.hp + 1e-9) return;
            swing.hp = std::abs(delta);
            swing.side = delta > 0.0 ? 0 : 1;
            swing.start = leadSamples[from].first;
            swing.end = leadSamples[to].first;
            swing.startFrame = leadFrames[from];
            swing.endFrame = leadFrames[to];
            swing.shortTrace = duration < 5.0 - 1e-9;
        };
        if (duration <= 5.0 + 1e-9) {
            consider(0, leadSamples.size() - 1);
        } else {
            size_t from = 0;
            for (size_t to = 1; to < leadSamples.size(); ++to) {
                while (from + 1 < to
                    && leadSamples[from + 1].first <= leadSamples[to].first - 5.0 + 1e-9) {
                    ++from;
                }
                if (leadSamples[from].first <= leadSamples[to].first - 5.0 + 1e-9) {
                    consider(from, to);
                }
            }
        }
    }
    const bool swingReady = swing.hp > 0.0;
    const std::string swingSide = swing.side == 0 ? "blue" : "red";
    const std::string swingSideCap = swing.side == 0 ? "Blue" : "Red";
    const std::string swingHead = swingReady
        ? swingSide + " +" + hpText(swing.hp) + " hp"
        : (dealtTotal <= 0.0 ? std::string("no damage") : std::string("no window"));
    const std::string swingNote = swingReady
        ? std::string(swingSideCap) + " won " + hpText(swing.hp)
            + " hp of damage lead between " + hpText(swing.start) + " s and "
            + hpText(swing.end) + " s."
            + (swing.shortTrace ? " The trace is shorter than 5 s; this is the whole trace." : "")
        : (dealtTotal <= 0.0
            ? std::string("No damage in this trace.")
            : std::string("This trace has no five-second window."));
    const std::string swingBlock = "<div class=\"swing\" id=\"swing\" data-hp=\""
        + hpText(swingReady ? swing.hp : 0.0) + "\" data-side=\""
        + (swingReady ? swingSide : "none") + "\" data-start=\""
        + (swingReady ? hpText(swing.start) : "-1") + "\" data-end=\""
        + (swingReady ? hpText(swing.end) : "-1") + "\" data-start-frame=\""
        + (swingReady ? std::to_string(swing.startFrame) : "-1") + "\" data-end-frame=\""
        + (swingReady ? std::to_string(swing.endFrame) : "-1")
        + "\" aria-label=\"Largest 5 s damage swing: " + swingHead + "\">"
        + "<div class=\"swing-head\"><span>largest 5 s swing</span><b>" + swingHead
        + "</b></div><p class=\"swing-note\">" + swingNote + "</p>"
        + (swingReady
            ? "<button id=\"swing-jump\" type=\"button\" data-frame=\""
                + std::to_string(swing.endFrame) + "\">Jump to " + hpText(swing.end) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorSwing = swingReady
        ? "ready: " + swingSide + " +" + hpText(swing.hp) + " hp from "
            + hpText(swing.start) + " s to " + hpText(swing.end) + " s"
        : (dealtTotal <= 0.0 ? std::string("missing: no damage")
            : std::string("missing: no five-second window"));

    // Closest approach: the smallest recorded distance between a living blue
    // player and a living red player. The trace carries no player ids, so the
    // pair is named by side and recorded order in that frame. Both loops are
    // bounded by the frame player cap, so a corrupted trace cannot stall.
    struct ClosestFight {
        double distance = -1.0;
        double t = 0.0;
        size_t frame = 0;
        int blueSlot = 0;
        int redSlot = 0;
    };
    ClosestFight closest;
    constexpr size_t closestPlayerCap = 64;
    struct ClosestPoint { double x = 0.0, z = 0.0; int team = 0, slot = 0; };
    for (size_t k = 0; k < frames.size(); ++k) {
        const auto& players = frames[k]["players"];
        const size_t limit = std::min(players.size(), closestPlayerCap);
        int slotCount[2] = { 0, 0 };
        std::vector<ClosestPoint> live;
        live.reserve(limit);
        for (size_t q = 0; q < limit; ++q) {
            const auto& p = players[q];
            const int team = p.value("team", -1);
            if (team != 0 && team != 1) continue;
            slotCount[team] += 1;
            const double hp = p.value("hp", -1.0);
            // Same living rule as the roster: unknown health stays live.
            if (!(hp < 0.0 || hp > 0.01)) continue;
            live.push_back({ p.value("x", 0.0), p.value("z", 0.0), team, slotCount[team] });
        }
        for (const auto& b : live) {
            if (b.team != 0) continue;
            for (const auto& r : live) {
                if (r.team != 1) continue;
                const double dx = b.x - r.x;
                const double dz = b.z - r.z;
                const double d = std::sqrt(dx * dx + dz * dz);
                if (closest.distance >= 0.0 && !(d < closest.distance - 1e-9)) continue;
                closest = { d, frames[k].value("t", 0.0), k, b.slot, r.slot };
            }
        }
    }
    const bool closestReady = closest.distance >= 0.0;
    const std::string closestDistance = hpText(closest.distance);
    const std::string closestBlue = "blue " + std::to_string(closest.blueSlot);
    const std::string closestRed = "red " + std::to_string(closest.redSlot);
    const std::string closestHead = closestReady
        ? closestDistance + " units &middot; " + hpText(closest.t) + " s"
        : std::string("no shared fight");
    const std::string closestNote = closestReady
        ? closestBlue + " and " + closestRed + " came within " + closestDistance
            + " units at " + hpText(closest.t) + " s."
        : std::string("No opposing living pair in this trace.");
    const std::string closestBlock = "<div class=\"closest\" id=\"closest\" data-distance=\""
        + (closestReady ? closestDistance : std::string("-1"))
        + "\" data-time=\"" + (closestReady ? hpText(closest.t) : std::string("-1"))
        + "\" data-frame=\"" + (closestReady ? std::to_string(closest.frame) : std::string("-1"))
        + "\" data-blue-slot=\"" + (closestReady ? std::to_string(closest.blueSlot) : std::string("-1"))
        + "\" data-red-slot=\"" + (closestReady ? std::to_string(closest.redSlot) : std::string("-1"))
        + "\" aria-label=\"Closest fight: " + (closestReady ? closestHead : closestNote)
        + "\"><div class=\"closest-head\"><span>closest fight</span><b>" + closestHead
        + "</b></div><p class=\"closest-note\">" + closestNote + "</p>"
        + (closestReady
            ? "<button id=\"closest-jump\" type=\"button\" data-frame=\""
                + std::to_string(closest.frame) + "\">Jump to " + hpText(closest.t) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorClosest = closestReady
        ? "ready: " + closestDistance + " units at " + hpText(closest.t) + " s"
        : std::string("missing: no opposing living pair");

    // Biggest drop: the largest health loss of one recorded player between
    // two consecutive frames. Players are matched per side by recorded order,
    // the same rule the roster and the heatmap use; the trace has no ids.
    struct BiggestDrop {
        double hp = 0.0;
        double from = 0.0;
        double to = 0.0;
        size_t frame = 0;
        int side = 0;
        int slot = 0;
    };
    BiggestDrop drop;
    constexpr size_t dropPlayerCap = 64;
    for (size_t k = 1; k < frames.size(); ++k) {
        const auto& before = frames[k - 1]["players"];
        const size_t beforeLimit = std::min(before.size(), dropPlayerCap);
        std::vector<double> prevHp[2];
        for (size_t q = 0; q < beforeLimit; ++q) {
            const int team = before[q].value("team", -1);
            if (team != 0 && team != 1) continue;
            prevHp[team].push_back(before[q].value("hp", -1.0));
        }
        const auto& cur = frames[k]["players"];
        const size_t curLimit = std::min(cur.size(), dropPlayerCap);
        int seen[2] = { 0, 0 };
        for (size_t q = 0; q < curLimit; ++q) {
            const int team = cur[q].value("team", -1);
            if (team != 0 && team != 1) continue;
            const int slot = ++seen[team];
            if (static_cast<size_t>(slot) > prevHp[team].size()) continue;
            const double beforeHp = prevHp[team][slot - 1];
            const double afterHp = cur[q].value("hp", -1.0);
            if (beforeHp <= 0.0 || afterHp < 0.0) continue;
            const double lost = beforeHp - afterHp;
            if (lost <= drop.hp + 1e-9) continue;
            drop = { lost, frames[k - 1].value("t", 0.0), frames[k].value("t", 0.0),
                k, team, slot };
        }
    }
    const bool dropReady = drop.hp > 0.0;
    const std::string dropSide = drop.side == 0 ? "blue" : "red";
    const std::string dropSideCap = drop.side == 0 ? "Blue" : "Red";
    const std::string dropPlayer = dropSide + " " + std::to_string(drop.slot);
    const std::string dropHead = dropReady
        ? dropPlayer + " -" + hpText(drop.hp) + " hp"
        : std::string("no drop");
    const std::string dropNote = dropReady
        ? dropSideCap + " " + std::to_string(drop.slot) + " lost " + hpText(drop.hp)
            + " hp between " + hpText(drop.from) + " s and " + hpText(drop.to) + " s."
        : std::string("No health drop in this trace.");
    const std::string dropBlock = "<div class=\"closest\" id=\"biggest-drop\" data-hp=\""
        + (dropReady ? hpText(drop.hp) : std::string("0"))
        + "\" data-side=\"" + (dropReady ? dropSide : std::string("none"))
        + "\" data-slot=\"" + (dropReady ? std::to_string(drop.slot) : std::string("-1"))
        + "\" data-time=\"" + (dropReady ? hpText(drop.to) : std::string("-1"))
        + "\" data-frame=\"" + (dropReady ? std::to_string(drop.frame) : std::string("-1"))
        + "\" aria-label=\"Biggest single drop: " + dropHead
        + "\"><div class=\"closest-head\"><span>biggest drop</span><b>" + dropHead
        + "</b></div><p class=\"closest-note\">" + dropNote + "</p>"
        + (dropReady
            ? "<button id=\"drop-jump\" type=\"button\" data-frame=\""
                + std::to_string(drop.frame) + "\">Jump to " + hpText(drop.to) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorDrop = dropReady
        ? "ready: " + dropPlayer + " -" + hpText(drop.hp) + " hp at " + hpText(drop.to) + " s"
        : std::string("missing: no health drop");

    const bool streakReady = streak.count > 0;
    const std::string streakSide = streak.team == 0 ? "blue" : "red";
    const std::string streakSideCap = streak.team == 0 ? "Blue" : "Red";
    const std::string streakHead = streakReady
        ? streakSide + " " + std::to_string(streak.count) + (streak.count == 1 ? " down" : " downs")
            + (streak.count > 1 ? " in a row" : "")
        : std::string("no downs");
    const std::string streakNote = streakReady
        ? (streak.count == 1
            ? streakSideCap + " went down at " + hpText(streak.start) + " s."
            : streakSideCap + " went down " + std::to_string(streak.count)
                + " times in a row between " + hpText(streak.start) + " s and "
                + hpText(streak.end) + " s without a down by the other side in between.")
        : std::string("No downs in this trace.");
    const std::string streakBlock = "<div class=\"closest\" id=\"worst-streak\" data-count=\""
        + std::to_string(streakReady ? streak.count : 0)
        + "\" data-side=\"" + (streakReady ? streakSide : std::string("none"))
        + "\" data-start=\"" + (streakReady ? hpText(streak.start) : std::string("-1"))
        + "\" data-end=\"" + (streakReady ? hpText(streak.end) : std::string("-1"))
        + "\" data-start-frame=\"" + (streakReady ? std::to_string(streak.startFrame) : std::string("-1"))
        + "\" data-end-frame=\"" + (streakReady ? std::to_string(streak.endFrame) : std::string("-1"))
        + "\" aria-label=\"Worst streak: " + streakHead + "\">"
        + "<div class=\"closest-head\"><span>worst streak</span><b>" + streakHead
        + "</b></div><p class=\"closest-note\">" + streakNote + "</p>"
        + (streakReady
            ? "<button id=\"streak-jump\" type=\"button\" data-frame=\""
                + std::to_string(streak.startFrame) + "\">Jump to " + hpText(streak.start) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorStreak = streakReady
        ? "ready: " + streakSide + " " + std::to_string(streak.count)
            + (streak.count == 1 ? " down" : " downs") + " from " + hpText(streak.start) + " s"
        : std::string("missing: no downs");

    // Longest quiet gap: the longest span between the trace's first frame, the
    // recorded events and its last frame that holds no hit or down. The trace
    // has no wall clock beyond the recorded times, so those marks are the
    // whole boundary set and a corrupted time cannot stall the scan.
    struct QuietGap {
        double seconds = 0.0;
        double start = 0.0;
        double end = 0.0;
        size_t startFrame = 0;
        size_t endFrame = 0;
    };
    QuietGap gap;
    bool gapReady = false;
    if (frames.size() >= 2) {
        std::vector<std::pair<double, size_t>> marks;
        marks.reserve(events.size() + 2);
        marks.push_back({ frames.front().value("t", 0.0), 0 });
        marks.push_back({ frames.back().value("t", 0.0), frames.size() - 1 });
        for (const auto& event : events) {
            const size_t raw = static_cast<size_t>(std::max(0, event.value("frame", 0)));
            const size_t at = std::min(raw, frames.size() - 1);
            marks.push_back({ event.value("t", frames[at].value("t", 0.0)), at });
        }
        std::stable_sort(marks.begin(), marks.end(), [](const auto& a, const auto& b) {
            if (a.second != b.second) return a.second < b.second;
            return a.first < b.first;
        });
        for (size_t k = 1; k < marks.size(); ++k) {
            const double span = marks[k].first - marks[k - 1].first;
            if (span > gap.seconds + 1e-9) {
                gap = { span, marks[k - 1].first, marks[k].first,
                    marks[k - 1].second, marks[k].second };
                gapReady = true;
            }
        }
        // Multiple frames at the same recorded time have no positive gap.
        if (gapReady && gap.seconds <= 0.0) gapReady = false;
    }
    const std::string gapHead = gapReady
        ? hpText(gap.seconds) + " s quiet"
        : std::string("no gap");
    const std::string gapNote = gapReady
        ? (events.empty()
            ? std::string("No recorded hits or downs in this trace; the whole trace from ")
                + hpText(gap.start) + " s to " + hpText(gap.end) + " s is quiet."
            : std::string("No recorded hits or downs between ") + hpText(gap.start)
                + " s and " + hpText(gap.end) + " s.")
        : (frames.size() < 2
            ? std::string("Fewer than two frames in this trace.")
            : std::string("The trace has no time between its frames."));
    const std::string gapBlock = "<div class=\"closest\" id=\"quiet-gap\" data-seconds=\""
        + (gapReady ? hpText(gap.seconds) : std::string("0"))
        + "\" data-start=\"" + (gapReady ? hpText(gap.start) : std::string("-1"))
        + "\" data-end=\"" + (gapReady ? hpText(gap.end) : std::string("-1"))
        + "\" data-start-frame=\"" + (gapReady ? std::to_string(gap.startFrame) : std::string("-1"))
        + "\" data-end-frame=\"" + (gapReady ? std::to_string(gap.endFrame) : std::string("-1"))
        + "\" aria-label=\"Longest quiet gap: " + (gapReady ? gapHead : gapNote)
        + "\"><div class=\"closest-head\"><span>longest quiet gap</span><b>" + gapHead
        + "</b></div><p class=\"closest-note\">" + gapNote + "</p>"
        + (gapReady
            ? "<button id=\"gap-jump\" type=\"button\" data-frame=\""
                + std::to_string(gap.startFrame) + "\">Jump to " + hpText(gap.start) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorGap = gapReady
        ? "ready: " + hpText(gap.seconds) + " s from " + hpText(gap.start)
            + " s to " + hpText(gap.end) + " s"
        : std::string("missing: no gap");

    // Hit rhythm: the average time between consecutive recorded hits per
    // side and the closest pair of hits on one side. Only hit events count;
    // downs, wipes and bookmarks already have their own cards.
    struct HitSide { int hits = 0; int gaps = 0; double sum = 0.0; double prev = 0.0; bool has = false; };
    struct HitPair { double gap = 0.0; double from = 0.0; size_t frame = 0; int team = 0; };
    HitSide hitSide[2];
    HitPair fastHit;
    bool fastHitReady = false;
    for (const auto& event : events) {
        if (event.value("type", "") != "hit") continue;
        const int team = event.value("team", -1);
        if (team < 0 || team > 1) continue;
        const double at = event.value("t", 0.0);
        HitSide& sideStats = hitSide[team];
        sideStats.hits += 1;
        if (sideStats.has) {
            const double span = at - sideStats.prev;
            if (span > 1e-9) {
                sideStats.sum += span;
                sideStats.gaps += 1;
                if (!fastHitReady || span < fastHit.gap - 1e-9) {
                    fastHit = { span, sideStats.prev,
                        static_cast<size_t>(std::max(0, event.value("frame", 0))), team };
                    fastHitReady = true;
                }
            }
        }
        sideStats.prev = at;
        sideStats.has = true;
    }
    const double hitAvg[2] = {
        hitSide[0].gaps > 0 ? hitSide[0].sum / hitSide[0].gaps : 0.0,
        hitSide[1].gaps > 0 ? hitSide[1].sum / hitSide[1].gaps : 0.0 };
    const int hitTotal = hitSide[0].hits + hitSide[1].hits;
    std::string rhythmHead;
    for (int team = 0; team < 2; ++team) {
        const std::string sideName = team == 0 ? "blue" : "red";
        std::string part;
        if (hitSide[team].gaps > 0) {
            part = sideName + " " + hpText(hitAvg[team]) + " s avg";
        } else if (hitSide[team].hits > 0) {
            part = sideName + " " + std::to_string(hitSide[team].hits)
                + (hitSide[team].hits == 1 ? " hit" : " hits");
        }
        if (part.empty()) continue;
        if (!rhythmHead.empty()) rhythmHead += " · ";
        rhythmHead += part;
    }
    const bool rhythmReady = fastHitReady;
    if (!rhythmReady) rhythmHead = hitTotal > 0 ? "no pair yet" : "no hits";
    const std::string fastSide = fastHit.team == 0 ? "blue" : "red";
    const std::string rhythmNote = rhythmReady
        ? std::string("Fastest pair: ") + fastSide + " hits " + hpText(fastHit.gap)
            + " s apart at " + hpText(fastHit.from) + " s."
        : (hitTotal > 0
            ? std::string("Hits are recorded, but no side has two yet.")
            : std::string("No recorded hits in this trace."));
    const std::string rhythmBlock = "<div class=\"closest\" id=\"hit-rhythm\" data-blue-avg=\""
        + hpText(hitAvg[0]) + "\" data-red-avg=\"" + hpText(hitAvg[1])
        + "\" data-blue-hits=\"" + std::to_string(hitSide[0].hits)
        + "\" data-red-hits=\"" + std::to_string(hitSide[1].hits)
        + "\" data-fast=\"" + (rhythmReady ? hpText(fastHit.gap) : std::string("-1"))
        + "\" data-fast-team=\"" + (rhythmReady ? fastSide : std::string("none"))
        + "\" data-frame=\"" + (rhythmReady ? std::to_string(fastHit.frame) : std::string("-1"))
        + "\" data-time=\"" + (rhythmReady ? hpText(fastHit.from) : std::string("-1"))
        + "\" aria-label=\"Hit rhythm: " + escapeHtml(rhythmNote)
        + "\"><div class=\"closest-head\"><span>hit rhythm</span><b>" + rhythmHead
        + "</b></div><p class=\"closest-note\">" + rhythmNote + "</p>"
        + (rhythmReady
            ? "<button id=\"rhythm-jump\" type=\"button\" data-frame=\""
                + std::to_string(fastHit.frame) + "\">Jump to " + hpText(fastHit.from) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorRhythm = rhythmReady
        ? "ready: " + rhythmHead
        : std::string("missing: ") + (hitTotal > 0 ? "no hit pairs" : "no hits");

    // Hit burst: the most recorded hits inside any 5 s window, with the side
    // split and a jump to the first hit of that window. Ties keep the earliest
    // window, so the same trace always names the same burst.
    struct HitMark { double t = 0.0; size_t frame = 0; int team = 0; };
    std::vector<HitMark> hitMarks;
    for (const auto& event : events) {
        if (event.value("type", "") != "hit") continue;
        const int team = event.value("team", -1);
        if (team < 0 || team > 1) continue;
        hitMarks.push_back({ event.value("t", 0.0),
            static_cast<size_t>(std::max(0, event.value("frame", 0))), team });
    }
    std::stable_sort(hitMarks.begin(), hitMarks.end(), [](const HitMark& a, const HitMark& b) {
        return a.t < b.t;
    });
    constexpr double burstWindow = 5.0;
    int burstCount = 0, burstBlue = 0, burstRed = 0;
    double burstStart = 0.0;
    size_t burstFrame = 0;
    for (size_t a = 0; a < hitMarks.size(); ++a) {
        size_t b = a;
        int blue = 0, red = 0;
        while (b < hitMarks.size() && hitMarks[b].t - hitMarks[a].t <= burstWindow + 1e-9) {
            if (hitMarks[b].team == 0) ++blue;
            else ++red;
            ++b;
        }
        const int count = static_cast<int>(b - a);
        if (count > burstCount) {
            burstCount = count;
            burstBlue = blue;
            burstRed = red;
            burstStart = hitMarks[a].t;
            burstFrame = hitMarks[a].frame;
        }
    }
    const bool burstReady = burstCount > 0;
    const std::string burstHead = burstReady
        ? std::to_string(burstCount) + (burstCount == 1 ? " hit" : " hits") + " in 5 s"
        : std::string("no hits");
    const std::string burstNote = burstReady
        ? std::string("Most hits in any 5 s window: ") + std::to_string(burstCount)
            + (burstCount == 1 ? " hit" : " hits") + " from " + hpText(burstStart)
            + " s (blue " + std::to_string(burstBlue) + ", red " + std::to_string(burstRed) + ")."
        : std::string("No recorded hits in this trace.");
    const std::string burstBlock = "<div class=\"closest\" id=\"hit-burst\" data-count=\""
        + std::to_string(burstCount) + "\" data-blue=\"" + std::to_string(burstBlue)
        + "\" data-red=\"" + std::to_string(burstRed)
        + "\" data-start=\"" + (burstReady ? hpText(burstStart) : std::string("-1"))
        + "\" data-frame=\"" + (burstReady ? std::to_string(burstFrame) : std::string("-1"))
        + "\" aria-label=\"Hit burst: " + escapeHtml(burstNote)
        + "\"><div class=\"closest-head\"><span>hit burst</span><b>" + burstHead
        + "</b></div><p class=\"closest-note\">" + burstNote + "</p>"
        + (burstReady
            ? "<button id=\"burst-jump\" type=\"button\" data-frame=\""
                + std::to_string(burstFrame) + "\">Jump to " + hpText(burstStart) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorBurst = burstReady
        ? "ready: " + burstHead
        : std::string("missing: no hits");

    // Time to first hit: how far the first recorded hit lands from the first
    // recorded frame (the trace start), which side landed it, and how long
    // the other side takes to answer. The start is the first frame time, not
    // zero, so a trace that begins at 2 s still reads the real delay.
    const double traceT0 = frames.empty() ? 0.0 : frames.front().value("t", 0.0);
    const bool firstReady = !hitMarks.empty();
    const HitMark firstMark = firstReady ? hitMarks.front() : HitMark{};
    const double firstDelay = firstReady ? std::max(0.0, firstMark.t - traceT0) : 0.0;
    const std::string firstSide = firstMark.team == 0 ? "blue" : "red";
    const std::string otherSide = firstMark.team == 0 ? "red" : "blue";
    double answerGap = -1.0;
    for (const auto& mark : hitMarks) {
        if (mark.team != firstMark.team) {
            answerGap = std::max(0.0, mark.t - firstMark.t);
            break;
        }
    }
    const std::string firstHead = firstReady
        ? hpText(firstDelay) + " s"
        : std::string("no hits");
    const std::string firstNote = firstReady
        ? (std::string("First hit lands ") + hpText(firstDelay) + " s into the trace ("
            + firstSide + "); "
            + (answerGap >= 0.0
                ? otherSide + " answers " + hpText(answerGap) + " s later."
                : otherSide + " has no recorded answer."))
        : std::string("No recorded hits in this trace.");
    const std::string firstBlock = "<div class=\"closest\" id=\"time-to-first-hit\" data-first=\""
        + (firstReady ? hpText(firstDelay) : std::string("-1"))
        + "\" data-team=\"" + (firstReady ? firstSide : std::string("none"))
        + "\" data-frame=\"" + (firstReady ? std::to_string(firstMark.frame) : std::string("-1"))
        + "\" data-time=\"" + (firstReady ? hpText(firstMark.t) : std::string("-1"))
        + "\" data-answer=\"" + (answerGap >= 0.0 ? hpText(answerGap) : std::string("-1"))
        + "\" aria-label=\"Time to first hit: " + escapeHtml(firstNote)
        + "\"><div class=\"closest-head\"><span>time to first hit</span><b>" + firstHead
        + "</b></div><p class=\"closest-note\">" + firstNote + "</p>"
        + (firstReady
            ? "<button id=\"first-jump\" type=\"button\" data-frame=\""
                + std::to_string(firstMark.frame) + "\">Jump to " + hpText(firstMark.t) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorFirst = firstReady
        ? "ready: " + firstSide + " at " + hpText(firstDelay) + " s"
        : std::string("missing: no hits");

    // Hit distance: how far apart the two sides are when a hit lands. For
    // each recorded hit the frame's nearest living blue-red pair gives the
    // engagement distance, binned as close (under 1000 units), mid (under
    // 2500) and far. The trace has no attacker id, so the nearest pair is the
    // honest stand-in. Frames with no living pair are skipped.
    constexpr double bandMid = 1000.0;
    constexpr double bandFar = 2500.0;
    std::vector<double> nearestPair(frames.size(), -1.0);
    {
        constexpr size_t pairCap = 64;
        for (size_t k = 0; k < frames.size(); ++k) {
            const auto& players = frames[k]["players"];
            const size_t limit = std::min(players.size(), pairCap);
            double best = -1.0;
            for (size_t a = 0; a < limit; ++a) {
                const auto& pa = players[a];
                const int ta = pa.value("team", -1);
                if (ta != 0 && ta != 1) continue;
                const double hpa = pa.value("hp", -1.0);
                if (!(hpa < 0.0 || hpa > 0.01)) continue;
                for (size_t b = 0; b < limit; ++b) {
                    const auto& pb = players[b];
                    const int tb = pb.value("team", -1);
                    if (tb != 0 && tb != 1 || tb == ta) continue;
                    const double hpb = pb.value("hp", -1.0);
                    if (!(hpb < 0.0 || hpb > 0.01)) continue;
                    const double dx = pa.value("x", 0.0) - pb.value("x", 0.0);
                    const double dz = pa.value("z", 0.0) - pb.value("z", 0.0);
                    const double d = std::sqrt(dx * dx + dz * dz);
                    if (best < 0.0 || d < best - 1e-9) best = d;
                }
            }
            nearestPair[k] = best;
        }
    }
    int bandClose = 0, bandMidCount = 0, bandFarCount = 0, bandMeasured = 0;
    double bandSum = 0.0;
    for (const auto& mark : hitMarks) {
        if (mark.frame >= nearestPair.size()) continue;
        const double d = nearestPair[mark.frame];
        if (d < 0.0) continue;
        bandMeasured += 1;
        bandSum += d;
        if (d < bandMid) bandClose += 1;
        else if (d < bandFar) bandMidCount += 1;
        else bandFarCount += 1;
    }
    const bool distanceReady = bandMeasured > 0;
    const std::string bandHead = distanceReady
        ? "close " + std::to_string(bandClose) + " &middot; mid "
            + std::to_string(bandMidCount) + " &middot; far " + std::to_string(bandFarCount)
        : (hitMarks.empty() ? std::string("no hits") : std::string("no shared frame"));
    const std::string bandAvg = distanceReady ? hpText(bandSum / bandMeasured) : std::string("-1");
    const std::string bandNote = distanceReady
        ? std::string("Hits by distance between the nearest living players: close ")
            + std::to_string(bandClose) + ", mid " + std::to_string(bandMidCount)
            + ", far " + std::to_string(bandFarCount) + " (average " + bandAvg + " units)."
        : (hitMarks.empty()
            ? std::string("No recorded hits in this trace.")
            : std::string("No hit frame has both sides alive."));
    const std::string distanceBlock = "<div class=\"closest\" id=\"hit-distance\" data-close=\""
        + std::to_string(bandClose) + "\" data-mid=\"" + std::to_string(bandMidCount)
        + "\" data-far=\"" + std::to_string(bandFarCount)
        + "\" data-count=\"" + std::to_string(bandMeasured)
        + "\" data-avg=\"" + bandAvg
        + "\" aria-label=\"Hit distance: " + escapeHtml(bandNote)
        + "\"><div class=\"closest-head\"><span>hit distance</span><b>" + bandHead
        + "</b></div><p class=\"closest-note\">" + bandNote + "</p></div>";
    const std::string doctorDistance = distanceReady
        ? "ready: close " + std::to_string(bandClose) + " · mid " + std::to_string(bandMidCount)
            + " · far " + std::to_string(bandFarCount)
        : (hitMarks.empty() ? std::string("missing: no hits") : std::string("missing: no shared frame"));

    // Hit streak: the longest run of recorded hits landed by one side with no
    // hit from the other side in between, and the longest quiet gap between
    // two recorded hits. Ties keep the earliest run, so the same trace always
    // names the same streak.
    int hsRun = 0, hsTeam = 0, hsAt = -1;
    double hsGap = -1.0;
    for (size_t a = 0; a < hitMarks.size(); ++a) {
        size_t b = a;
        while (b < hitMarks.size() && hitMarks[b].team == hitMarks[a].team) ++b;
        const int run = static_cast<int>(b - a);
        if (run > hsRun) {
            hsRun = run;
            hsTeam = hitMarks[a].team;
            hsAt = static_cast<int>(a);
        }
        a = b - 1;
    }
    for (size_t a = 1; a < hitMarks.size(); ++a) {
        const double hsStep = std::max(0.0, hitMarks[a].t - hitMarks[a - 1].t);
        if (hsStep > hsGap + 1e-9) hsGap = hsStep;
    }
    const bool hsReady = hsRun > 0;
    const bool hsGapReady = hitMarks.size() >= 2;
    const std::string hsSide = hsTeam == 0 ? "blue" : "red";
    const std::string hsHead = hsReady
        ? "streak " + std::to_string(hsRun) + " &middot; gap "
            + (hsGapReady ? hpText(hsGap) + " s" : std::string("&mdash;"))
        : std::string("no hits");
    const std::string hsNote = hsReady
        ? (std::string("Longest streak: ") + hsSide + " lands "
            + std::to_string(hsRun) + (hsRun == 1 ? " hit" : " hits")
            + (hsRun == 1 ? " " : " in a row ") + "from "
            + hpText(hitMarks[hsAt].t) + " s. "
            + (hsGapReady
                ? "Longest gap between hits: " + hpText(hsGap) + " s."
                : std::string("Only one recorded hit, so there is no gap yet.")))
        : std::string("No recorded hits in this trace.");
    const size_t hsFrame = hsReady ? hitMarks[hsAt].frame : 0;
    const std::string hitStreakBlock = "<div class=\"closest\" id=\"hit-streak\" data-run=\""
        + std::to_string(hsRun) + "\" data-team=\""
        + (hsReady ? hsSide : std::string("none"))
        + "\" data-gap=\"" + (hsGapReady ? hpText(hsGap) : std::string("-1"))
        + "\" data-frame=\"" + (hsReady ? std::to_string(hsFrame) : std::string("-1"))
        + "\" data-time=\"" + (hsReady ? hpText(hitMarks[hsAt].t) : std::string("-1"))
        + "\" aria-label=\"Hit streak: " + escapeHtml(hsNote)
        + "\"><div class=\"closest-head\"><span>hit streak</span><b>" + hsHead
        + "</b></div><p class=\"closest-note\">" + hsNote + "</p>"
        + (hsReady
            ? "<button id=\"hitstreak-jump\" type=\"button\" data-frame=\""
                + std::to_string(hsFrame) + "\">Jump to " + hpText(hitMarks[hsAt].t) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorHitStreak = hsReady
        ? "ready: " + hsHead
        : std::string("missing: no hits");

    // Session stats: one compact card for the whole trace. K/D per side is
    // downs caused divided by downs suffered, the same rule as the side
    // scoreboard; a side that never went down reads "no deaths" instead of
    // an invented ratio. The trace has no player ids, so the card stays by
    // side and counts only the recorded frames and events.
    const double sessionSeconds = frames.empty() ? 0.0 : frames.back().value("t", 0.0);
    const int sessionHits = eventHits;
    const int sessionDowns = downCount[0] + downCount[1];
    const bool sessionReady = sessionDowns > 0;
    const auto kdShort = [](int kills, int deaths) {
        if (deaths == 0) return kills > 0 ? std::string("no deaths") : std::string("none");
        return hpText(static_cast<double>(kills) / static_cast<double>(deaths));
    };
    const std::string sessionBlueKd = kdShort(downCount[1], downCount[0]);
    const std::string sessionRedKd = kdShort(downCount[0], downCount[1]);
    const std::string sessionHead = sessionReady
        ? "blue " + sessionBlueKd + " &middot; red " + sessionRedKd
        : std::string("no downs");
    const std::string sessionNote = sessionReady
        ? "Session: " + hpText(sessionSeconds) + " s, " + std::to_string(frames.size())
            + (frames.size() == 1 ? " frame, " : " frames, ") + std::to_string(sessionHits)
            + (sessionHits == 1 ? " hit, " : " hits, ") + std::to_string(sessionDowns)
            + (sessionDowns == 1 ? " down. " : " downs. ") + "Blue " + sessionBlueKd
            + " K/D, red " + sessionRedKd + " K/D."
        : std::string("No recorded downs in this trace.");
    const std::string sessionBlock = "<div class=\"closest\" id=\"session-stats\" data-seconds=\""
        + hpText(sessionSeconds) + "\" data-frames=\"" + std::to_string(frames.size())
        + "\" data-hits=\"" + std::to_string(sessionHits) + "\" data-downs=\""
        + std::to_string(sessionDowns) + "\" data-blue-kd=\""
        + kdData(downCount[1], downCount[0]) + "\" data-red-kd=\""
        + kdData(downCount[0], downCount[1]) + "\" aria-label=\"Session stats: "
        + escapeHtml(sessionNote) + "\"><div class=\"closest-head\"><span>session stats</span><b>"
        + sessionHead + "</b></div><p class=\"closest-note\">" + sessionNote + "</p></div>";
    const std::string doctorSession = sessionReady
        ? "ready: " + sessionHead
        : std::string("missing: no downs");

    // Alive time: seconds each side had at least one living player across the
    // recorded frames, and the share of recorded time the side was wiped. Only
    // recorded frames count; a trace with no living player on a side is that
    // side's wipe time.
    double taSeconds[2] = { 0.0, 0.0 };
    double taTotal = 0.0;
    for (size_t k = 1; k < frames.size(); ++k) {
        const double from = frames[k - 1].value("t", 0.0);
        const double to = frames[k].value("t", 0.0);
        const double dt = to - from;
        if (dt <= 0.0) continue;
        taTotal += dt;
        for (int team = 0; team < 2; ++team) {
            if (stats[k].teams[team].alive > 0) taSeconds[team] += dt;
        }
    }
    const double taDead[2] = { std::max(0.0, taTotal - taSeconds[0]),
                                    std::max(0.0, taTotal - taSeconds[1]) };
    const auto pctText = [](double part, double whole) {
        if (whole <= 0.0) return std::string("0");
        return hpText(100.0 * part / whole);
    };
    const std::string taBlue = hpText(taSeconds[0]);
    const std::string taRed = hpText(taSeconds[1]);
    const std::string taHead = "blue " + taBlue + " s &middot; red " + taRed + " s";
    const std::string taNote = taTotal > 0.0
        ? "Time alive over " + hpText(taTotal) + " s recorded: blue " + taBlue + " s ("
            + pctText(taSeconds[0], taTotal) + "%), red " + taRed + " s ("
            + pctText(taSeconds[1], taTotal) + "%). Wiped: blue " + hpText(taDead[0])
            + " s, red " + hpText(taDead[1]) + " s."
        : std::string("No recorded time between frames with a living player.");
    const std::string taBlock = "<div class=\"closest\" id=\"time-alive\" data-blue=\""
        + taBlue + "\" data-red=\"" + taRed + "\" data-total=\"" + hpText(taTotal)
        + "\" data-blue-pct=\"" + pctText(taSeconds[0], taTotal) + "\" data-red-pct=\""
        + pctText(taSeconds[1], taTotal) + "\" aria-label=\"Time alive: " + taNote
        + "\"><div class=\"closest-head\"><span>time alive</span><b>" + taHead
        + "</b></div><p class=\"closest-note\">" + taNote + "</p></div>";
    const std::string doctorTimeAlive = taTotal > 0.0
        ? "ready: " + taHead
        : std::string("missing: no time");

    // Down pace: how far apart recorded downs fall across the whole trace.
    // Only recorded down and wipe events count; a trace with one down has no
    // pair, so the card says so instead of inventing a pace.
    struct DownMark { double t = 0.0; size_t frame = 0; int team = 0; };
    std::vector<DownMark> downMarks;
    for (const auto& event : events) {
        const std::string type = event.value("type", "");
        if (type != "down" && type != "wipe") continue;
        const int team = event.value("team", 0);
        downMarks.push_back({ event.value("t", 0.0),
            static_cast<size_t>(std::max(0, event.value("frame", 0))), team });
    }
    std::sort(downMarks.begin(), downMarks.end(),
        [](const DownMark& a, const DownMark& b) { return a.t < b.t - 1e-9; });
    double dpSum = 0.0;
    int dpPairs = 0;
    double dpFast = 0.0;
    double dpFastFrom = 0.0;
    size_t dpFastFrame = 0;
    int dpFastTeam = 0;
    bool dpFastReady = false;
    for (size_t k = 1; k < downMarks.size(); ++k) {
        const double span = downMarks[k].t - downMarks[k - 1].t;
        if (span <= 1e-9) continue;
        dpSum += span;
        dpPairs += 1;
        if (!dpFastReady || span < dpFast - 1e-9) {
            dpFast = span;
            dpFastFrom = downMarks[k - 1].t;
            dpFastFrame = downMarks[k - 1].frame;
            dpFastTeam = downMarks[k].team;
            dpFastReady = true;
        }
    }
    const double dpAvg = dpPairs > 0 ? dpSum / dpPairs : 0.0;
    const int dpTotal = static_cast<int>(downMarks.size());
    const std::string dpFastSide = dpFastTeam == 0 ? "blue" : "red";
    const std::string dpHead = dpTotal == 0
        ? std::string("no downs")
        : (dpFastReady
            ? hpText(dpAvg) + " s avg &middot; fastest " + hpText(dpFast) + " s"
            : std::string(dpTotal == 1 ? "1 down &middot; no pair yet" : "simultaneous downs"));
    const std::string dpNote = dpTotal == 0
        ? std::string("No recorded downs in this trace.")
        : (dpFastReady
            ? "Down pace: " + std::to_string(dpTotal) + (dpTotal == 1 ? " down, " : " downs, ")
                + hpText(dpAvg) + " s apart on average. Fastest pair: "
                + hpText(dpFast) + " s, the later down at "
                + hpText(dpFastFrom + dpFast) + " s (" + dpFastSide + ")."
            : std::string("Downs are recorded, but no two are apart."));
    const std::string dpBlock = "<div class=\"closest\" id=\"down-pace\" data-downs=\""
        + std::to_string(dpTotal) + "\" data-pairs=\"" + std::to_string(dpPairs)
        + "\" data-avg=\"" + hpText(dpAvg) + "\" data-fast=\""
        + (dpFastReady ? hpText(dpFast) : std::string("-1")) + "\" data-fast-team=\""
        + (dpFastReady ? dpFastSide : std::string("none")) + "\" data-frame=\""
        + (dpFastReady ? std::to_string(dpFastFrame) : std::string("-1")) + "\" data-time=\""
        + (dpFastReady ? hpText(dpFastFrom) : std::string("-1"))
        + "\" aria-label=\"Down pace: " + dpNote
        + "\"><div class=\"closest-head\"><span>down pace</span><b>" + dpHead
        + "</b></div><p class=\"closest-note\">" + dpNote + "</p></div>";
    const std::string doctorDownPace = dpFastReady
        ? "ready: " + dpHead
        : std::string("missing: ") + (dpTotal > 0 ? "no down pairs" : "no downs");

    // First blood: the earliest recorded down or wipe in the trace, with its
    // side, time and frame. A trace with no downs says so instead of a 0.
    const bool fbReady = dpTotal > 0;
    const double fbTime = fbReady ? downMarks.front().t : 0.0;
    const size_t fbFrame = fbReady ? downMarks.front().frame : 0;
    const int fbTeam = fbReady ? downMarks.front().team : 0;
    const std::string fbSide = fbTeam == 0 ? "blue" : "red";
    const std::string fbHead = fbReady
        ? fbSide + " &middot; " + hpText(fbTime) + " s"
        : std::string("no downs");
    const std::string fbNote = fbReady
        ? std::string("First blood: ") + fbSide + " went down at " + hpText(fbTime)
            + " s (frame " + std::to_string(fbFrame) + ")."
        : std::string("No recorded downs in this trace.");
    const std::string fbBlock = "<div class=\"closest\" id=\"first-blood\" data-team=\""
        + (fbReady ? fbSide : std::string("none")) + "\" data-at=\""
        + (fbReady ? hpText(fbTime) : std::string("-1")) + "\" data-frame=\""
        + (fbReady ? std::to_string(fbFrame) : std::string("-1"))
        + "\" aria-label=\"First blood: " + fbNote
        + "\"><div class=\"closest-head\"><span>first blood</span><b>" + fbHead
        + "</b></div><p class=\"closest-note\">" + fbNote + "</p></div>";
    const std::string doctorFirstBlood = fbReady
        ? "ready: " + fbSide + " at " + hpText(fbTime) + " s"
        : std::string("missing: no downs");

    // Damage rhythm: the rate of recorded hits over the span between the
    // first and the last hit, the busiest side and the longest same-side gap.
    // Uses the same extracted event list as the hit cards above; a trace with
    // fewer than two hits reads the calm state instead of a made-up 0.
    int hitCountAll = 0;
    double hitFirstT = 0.0;
    double hitLastT = 0.0;
    int hitSideCount[2] = { 0, 0 };
    double hitSideSum[2] = { 0.0, 0.0 };
    double hitSideLast[2] = { -1.0, -1.0 };
    double hitLoudestGap = 0.0;
    for (const auto& event : events) {
        if (event.value("type", "") != "hit") continue;
        const int team = event.value("team", -1);
        if (team < 0 || team > 1) continue;
        const double at = event.value("t", 0.0);
        if (hitCountAll == 0) hitFirstT = at;
        hitLastT = at;
        hitCountAll += 1;
        hitSideCount[team] += 1;
        if (hitSideLast[team] >= 0.0) {
            const double span = at - hitSideLast[team];
            if (span > hitLoudestGap) hitLoudestGap = span;
            hitSideSum[team] += span;
        }
        hitSideLast[team] = at;
    }
    const double hitSpan = hitCountAll >= 2 ? std::max(0.0, hitLastT - hitFirstT) : 0.0;
    const std::string hitRate = hitSpan > 0.0 ? hpText(static_cast<double>(hitCountAll - 1) / hitSpan) : std::string("0");
    const int hitBusy = hitSideCount[0] >= hitSideCount[1] ? 0 : 1;
    const std::string hitBusyName = hitBusy == 0 ? "blue" : "red";
    const double hitAvgBlueVal = hitSideCount[0] >= 2 ? hitSideSum[0] / (hitSideCount[0] - 1) : 0.0;
    const double hitAvgRedVal = hitSideCount[1] >= 2 ? hitSideSum[1] / (hitSideCount[1] - 1) : 0.0;
    const std::string hitRhythmHead = hitCountAll >= 2
        ? hitRate + " hits/s &middot; " + hitBusyName + " busiest"
        : (hitCountAll == 1 ? std::string("1 hit &middot; single") : std::string("no hits"));
    const std::string hitRhythmNote = hitCountAll >= 2
        ? std::string("Damage rhythm: ") + std::to_string(hitCountAll) + " hits over " + hpText(hitSpan)
            + " s (" + hitRate + " hits/s). Blue " + std::to_string(hitSideCount[0]) + " avg "
            + (hitSideCount[0] >= 2 ? hpText(hitAvgBlueVal) + " s" : std::string("&mdash;")) + ", red "
            + std::to_string(hitSideCount[1]) + " avg "
            + (hitSideCount[1] >= 2 ? hpText(hitAvgRedVal) + " s" : std::string("&mdash;"))
            + ". Longest same-side gap " + hpText(hitLoudestGap) + " s."
        : (hitCountAll == 1 ? std::string("One recorded hit; a rate needs at least two.") : std::string("No recorded hits in this trace."));
    const std::string hitRhythmBlock = "<div class=\"closest\" id=\"damage-rhythm\" data-hits=\""
        + std::to_string(hitCountAll) + "\" data-span=\"" + hpText(hitSpan) + "\" data-rate=\"" + hitRate
        + "\" data-busy=\"" + (hitCountAll ? hitBusyName : std::string("")) + "\" data-blue=\""
        + std::to_string(hitSideCount[0]) + "\" data-red=\"" + std::to_string(hitSideCount[1])
        + "\" data-gap=\"" + hpText(hitLoudestGap) + "\" aria-label=\""
        + hitRhythmNote + "\"><div class=\"closest-head\"><span>damage rhythm</span><b>" + hitRhythmHead
        + "</b></div><p class=\"closest-note\">" + hitRhythmNote + "</p></div>";
    const std::string doctorHitRhythmCard = hitCountAll >= 2
        ? "ready: " + hitRhythmHead
        : std::string("missing: no hits");

    // Movement: recorded path length per side and the fastest single step.
    // Players are matched by side and recorded order, the same rule the
    // roster uses. A step counts only when both frames hold the same number
    // of players on that side and the matched slot is alive in both, so a
    // join, a death or a reorder cannot read as a teleport. The trace has no
    // player ids, so the sum is a lower bound on the real path.
    struct MoveSide { double distance = 0.0; double seconds = 0.0; int steps = 0; };
    struct MoveStep {
        double distance = 0.0;
        double speed = 0.0;
        double from = 0.0;
        double to = 0.0;
        size_t frame = 0;
        int team = 0;
        int slot = 0;
    };
    MoveSide moveSide[2];
    MoveStep fastest;
    constexpr size_t movePlayerCap = 64;
    auto moveAlive = [](const nlohmann::json& player) {
        const double hp = player.value("hp", -1.0);
        return hp < 0.0 || hp > 0.01;
    };
    for (size_t k = 1; k < frames.size(); ++k) {
        const double from = frames[k - 1].value("t", 0.0);
        const double to = frames[k].value("t", 0.0);
        const double dt = to - from;
        if (dt <= 0.0) continue;
        for (int team = 0; team < 2; ++team) {
            std::vector<const nlohmann::json*> prev;
            std::vector<const nlohmann::json*> cur;
            for (const auto& player : frames[k - 1]["players"]) {
                if (player.value("team", -1) != team || prev.size() >= movePlayerCap) continue;
                prev.push_back(&player);
            }
            for (const auto& player : frames[k]["players"]) {
                if (player.value("team", -1) != team || cur.size() >= movePlayerCap) continue;
                cur.push_back(&player);
            }
            if (prev.empty() || prev.size() != cur.size()) continue;
            bool counted = false;
            for (size_t slot = 0; slot < prev.size(); ++slot) {
                if (!moveAlive(*prev[slot]) || !moveAlive(*cur[slot])) continue;
                const double dx = cur[slot]->value("x", 0.0) - prev[slot]->value("x", 0.0);
                const double dz = cur[slot]->value("z", 0.0) - prev[slot]->value("z", 0.0);
                const double distance = std::sqrt(dx * dx + dz * dz);
                moveSide[team].distance += distance;
                counted = true;
                const double speed = distance / dt;
                if (distance > 0.0 && speed > fastest.speed + 1e-9) {
                    fastest = { distance, speed, from, to, k, team,
                        static_cast<int>(slot) + 1 };
                }
            }
            if (counted) {
                moveSide[team].seconds += dt;
                moveSide[team].steps += 1;
            }
        }
    }
    const bool moveRecorded = moveSide[0].steps + moveSide[1].steps > 0;
    const bool moveReady = moveRecorded
        && moveSide[0].distance + moveSide[1].distance > 0.0;
    const double moveSpeed[2] = {
        moveSide[0].seconds > 0.0 ? moveSide[0].distance / moveSide[0].seconds : 0.0,
        moveSide[1].seconds > 0.0 ? moveSide[1].distance / moveSide[1].seconds : 0.0 };
    const std::string moveSideName = fastest.team == 0 ? "blue" : "red";
    const std::string moveHead = moveReady
        ? "blue " + hpText(moveSide[0].distance) + " · red "
            + hpText(moveSide[1].distance) + " units"
        : std::string("no movement");
    const std::string moveNote = moveReady
        ? "Fastest step: " + moveSideName + " " + std::to_string(fastest.slot)
            + " moved " + hpText(fastest.distance) + " units in "
            + hpText(fastest.to - fastest.from) + " s (" + hpText(fastest.speed)
            + " units/s) at " + hpText(fastest.to)
            + " s. Average while counted: blue " + hpText(moveSpeed[0]) + ", red "
            + hpText(moveSpeed[1]) + " units/s. Players are matched by side and recorded order."
        : (frames.size() < 2
            ? std::string("Fewer than two frames in this trace.")
            : (moveRecorded
                ? std::string("No player moved between recorded frames.")
                : std::string("No side kept the same living players across two frames.")));
    const std::string moveBlock = "<div class=\"closest\" id=\"movement\" data-blue=\""
        + hpText(moveSide[0].distance) + "\" data-red=\"" + hpText(moveSide[1].distance)
        + "\" data-blue-speed=\"" + hpText(moveSpeed[0]) + "\" data-red-speed=\""
        + hpText(moveSpeed[1])
        + "\" data-distance=\"" + (moveReady ? hpText(fastest.distance) : std::string("0"))
        + "\" data-side=\"" + (moveReady ? moveSideName : std::string("none"))
        + "\" data-slot=\"" + (moveReady ? std::to_string(fastest.slot) : std::string("-1"))
        + "\" data-time=\"" + (moveReady ? hpText(fastest.to) : std::string("-1"))
        + "\" data-frame=\"" + (moveReady ? std::to_string(fastest.frame) : std::string("-1"))
        + "\" aria-label=\"Movement: " + moveHead
        + "\"><div class=\"closest-head\"><span>movement</span><b>" + moveHead
        + "</b></div><p class=\"closest-note\">" + moveNote + "</p>"
        + (moveReady
            ? "<button id=\"move-jump\" type=\"button\" data-frame=\""
                + std::to_string(fastest.frame) + "\">Jump to " + hpText(fastest.to) + " s</button>"
            : std::string(""))
        + "</div>";
    const std::string doctorMove = moveReady
        ? "ready: blue " + hpText(moveSide[0].distance) + " units · red "
            + hpText(moveSide[1].distance) + " units"
        : std::string("missing: no movement between frames");

    // Top zone: the same 16 by 16 grid and bounds the map cells use, weighted
    // by the recorded time each living player spent inside a cell. The cell
    // is named by column letter and row number, so the card can be read out
    // loud. The trace has no player ids and the grid is position data only.
    struct ZonePick { double seconds = 0.0; int row = -1; int col = -1; };
    ZonePick zone[2];
    constexpr int zoneGrid = 16;
    if (mapHasPoint && frames.size() >= 2) {
        const double spanX = mapMaxX - mapMinX;
        const double spanZ = mapMaxZ - mapMinZ;
        std::vector<double> cellSeconds[2];
        cellSeconds[0].assign(static_cast<size_t>(zoneGrid) * zoneGrid, 0.0);
        cellSeconds[1].assign(static_cast<size_t>(zoneGrid) * zoneGrid, 0.0);
        for (size_t k = 0; k + 1 < frames.size(); ++k) {
            const double dt = frames[k + 1].value("t", 0.0) - frames[k].value("t", 0.0);
            if (dt <= 0.0) continue;
            for (const auto& player : frames[k]["players"]) {
                if (!moveAlive(player)) continue;
                const int team = player.value("team", -1);
                if (team != 0 && team != 1) continue;
                const int col = spanX > 0.0 ? std::max(0, std::min(zoneGrid - 1,
                    static_cast<int>(std::floor((player.value("x", 0.0) - mapMinX)
                        / spanX * zoneGrid)))) : 0;
                const int row = spanZ > 0.0 ? std::max(0, std::min(zoneGrid - 1,
                    static_cast<int>(std::floor((player.value("z", 0.0) - mapMinZ)
                        / spanZ * zoneGrid)))) : 0;
                cellSeconds[team][static_cast<size_t>(row) * zoneGrid + col] += dt;
            }
        }
        for (int team = 0; team < 2; ++team) {
            for (int idx = 0; idx < zoneGrid * zoneGrid; ++idx) {
                const double seconds = cellSeconds[team][static_cast<size_t>(idx)];
                if (seconds <= zone[team].seconds + 1e-9) continue;
                zone[team] = { seconds, idx / zoneGrid, idx % zoneGrid };
            }
        }
    }
    auto zoneName = [](const ZonePick& pick) {
        if (pick.seconds <= 0.0) return std::string("none");
        const char letter = static_cast<char>('A' + pick.col);
        return std::string(1, letter) + std::to_string(pick.row + 1);
    };
    const std::string zoneBlueName = zoneName(zone[0]);
    const std::string zoneRedName = zoneName(zone[1]);
    const bool zoneReady = zone[0].seconds > 0.0 || zone[1].seconds > 0.0;
    auto zoneSideText = [&](int team) {
        const std::string side = team == 0 ? "blue" : "red";
        if (zone[team].seconds <= 0.0) return side + " none";
        return side + " " + zoneName(zone[team]) + " " + hpText(zone[team].seconds) + " s";
    };
    const std::string zoneHead = zoneReady
        ? zoneSideText(0) + " · " + zoneSideText(1)
        : std::string("no zones");
    const std::string zoneNote = zoneReady
        ? "The cell each side's living players spent the most recorded time in. The grid is 16 by 16 over the recorded play area, columns A to P and rows 1 to 16."
        : (frames.size() < 2
            ? std::string("Fewer than two frames in this trace.")
            : std::string("No recorded player time in the grid."));
    const std::string zoneBlock = "<div class=\"closest\" id=\"hot-zone\" data-blue-zone=\""
        + zoneBlueName + "\" data-blue-seconds=\"" + hpText(zone[0].seconds)
        + "\" data-red-zone=\"" + zoneRedName + "\" data-red-seconds=\""
        + hpText(zone[1].seconds) + "\" data-grid=\"16\" aria-label=\"Top zone: "
        + zoneHead + "\"><div class=\"closest-head\"><span>top zone</span><b>" + zoneHead
        + "</b></div><p class=\"closest-note\">" + zoneNote + "</p></div>";
    const std::string doctorZone = zoneReady
        ? "ready: " + zoneHead
        : std::string("missing: no zones");

    // Drill plan: compile the recorded mistakes into a short practice list.
    // Every drill points back to a real frame from the trace; nothing is
    // invented when a trace has no metric to support it.
    struct Drill {
        std::string title;
        std::string duration;
        std::string why;
        size_t frame = 0;
        double at = 0.0;
        bool jump = false;
    };
    std::vector<Drill> drills;
    if (dropReady) {
        drills.push_back({ "pre-aim first contact", "4 min",
            "biggest drop: " + dropPlayer + " lost " + hpText(drop.hp)
                + " hp at " + hpText(drop.to) + " s.",
            drop.frame, drop.to, true });
    }
    if (closestReady) {
        drills.push_back({ "close tracking", "3 min",
            "closest fight: " + closestBlue + " and " + closestRed + " at "
                + closestDistance + " units · " + hpText(closest.t) + " s.",
            closest.frame, closest.t, true });
    }
    if (streakReady) {
        drills.push_back({ "reset after a down", "2 min",
            "worst streak: " + streakSide + " " + std::to_string(streak.count)
                + (streak.count == 1 ? " down" : " downs") + " from "
                + hpText(streak.start) + " s.",
            streak.startFrame, streak.start, true });
    }
    if (gapReady) {
        drills.push_back({ "entry timing", "3 min",
            "quiet gap: " + hpText(gap.seconds) + " s from " + hpText(gap.start)
                + " s to " + hpText(gap.end) + " s.",
            gap.startFrame, gap.start, true });
    }
    if (drills.size() > 4) drills.resize(4);
    const size_t drillCount = drills.size();
    const std::string drillWord = drillCount == 1 ? "drill" : "drills";
    std::string drillItems;
    for (size_t n = 0; n < drills.size(); ++n) {
        const Drill& row = drills[n];
        drillItems += "<li class=\"drill-item\" data-drill=\"" + std::to_string(n)
            + "\" data-frame=\"" + std::to_string(row.frame) + "\">"
            + "<div class=\"drill-top\"><b>" + row.title + "</b><span>"
            + row.duration + "</span></div><p class=\"drill-why\">" + row.why + "</p>"
            + (row.jump
                ? "<button class=\"drill-jump\" id=\"drill-jump-" + std::to_string(n)
                    + "\" type=\"button\" data-frame=\"" + std::to_string(row.frame)
                    + "\">Jump to " + hpText(row.at) + " s</button>"
                : std::string(""))
            + "</li>";
    }
    const std::string drillBlock = "<section class=\"closest drill-plan\" id=\"drill-plan\" data-drills=\""
        + std::to_string(drillCount) + "\" data-sens=\"30\" data-fov=\"90\" aria-label=\"Drill plan\">"
        + "<div class=\"closest-head\"><span>drill plan</span><b id=\"drill-head\">"
        + std::to_string(drillCount) + " " + drillWord + " · sens 30 · fov 90</b></div>"
        + "<p class=\"closest-note\">Compiled from the recorded replay metrics. Set your sensitivity and FOV before you run the drills.</p>"
        + "<div class=\"drill-profile\"><label for=\"drill-sens\">sensitivity</label>"
        + "<input id=\"drill-sens\" type=\"number\" min=\"1\" max=\"100\" step=\"1\" value=\"30\" inputmode=\"numeric\">"
        + "<label for=\"drill-fov\">fov</label>"
        + "<input id=\"drill-fov\" type=\"number\" min=\"60\" max=\"120\" step=\"1\" value=\"90\" inputmode=\"numeric\">"
        + "<button id=\"drill-copy\" type=\"button\" title=\"Copy the drill plan and profile\">copy plan</button>"
        + "<span id=\"drill-status\" aria-live=\"polite\"></span></div>"
        + (drillItems.empty()
            ? "<p class=\"drill-empty\" id=\"drill-empty\">No drill plan yet: this trace needs a closest fight, a health drop, a down or a timed gap.</p>"
            : "<ol class=\"drill-list\" id=\"drill-list\">" + drillItems + "</ol>")
        + "</section>";
    const std::string doctorDrill = drillCount == 0
        ? std::string("missing: no drills")
        : "ready: " + std::to_string(drillCount) + " " + drillWord;

    // Time in lead: how long each side held the cumulative damage lead. The
    // clock comes from the recorded sample times, so a pause adds no time to
    // either side. This is a damage signal, not an objective claim.
    struct LeadTime { double blue = 0.0, red = 0.0, even = 0.0, total = 0.0; };
    LeadTime leadTime;
    if (dealtTotal > 0.0 && leadSamples.size() > 1) {
        for (size_t k = 0; k + 1 < leadSamples.size(); ++k) {
            const double span = leadSamples[k + 1].first - leadSamples[k].first;
            if (span <= 0.0) continue;
            leadTime.total += span;
            if (leadSamples[k].second > 0.05) leadTime.blue += span;
            else if (leadSamples[k].second < -0.05) leadTime.red += span;
            else leadTime.even += span;
        }
    }
    const bool leadTimeReady = leadTime.total > 0.0;
    const int leadBluePct = leadTimeReady
        ? static_cast<int>(std::lround(leadTime.blue * 100.0 / leadTime.total)) : 0;
    const int leadRedPct = leadTimeReady
        ? static_cast<int>(std::lround(leadTime.red * 100.0 / leadTime.total)) : 0;
    const int leadEvenPct = leadTimeReady ? std::max(0, 100 - leadBluePct - leadRedPct) : 0;
    const std::string leadTimeHead = leadTimeReady
        ? "blue " + std::to_string(leadBluePct) + "%"
        : std::string("no damage");
    const std::string leadTimeNote = leadTimeReady
        ? "Blue " + std::to_string(leadBluePct) + "% &middot; red "
            + std::to_string(leadRedPct) + "% &middot; even "
            + std::to_string(leadEvenPct) + "% of " + hpText(leadTime.total) + " s."
        : std::string("No damage in this trace.");
    const std::string leadTimeBlock = "<div class=\"leadtime\" id=\"lead-time\" data-blue=\""
        + std::to_string(leadBluePct) + "\" data-red=\"" + std::to_string(leadRedPct)
        + "\" data-even=\"" + std::to_string(leadEvenPct) + "\" data-total=\""
        + hpText(leadTime.total) + "\" aria-label=\"Time in lead: "
        + (leadTimeReady
            ? "blue " + std::to_string(leadBluePct) + " percent, red "
                + std::to_string(leadRedPct) + " percent, even "
                + std::to_string(leadEvenPct) + " percent"
            : std::string("no damage")) + "\">"
        + "<div class=\"leadtime-head\"><span>time in lead</span><b>" + leadTimeHead
        + "</b></div>"
        + (leadTimeReady
            ? "<div class=\"leadtime-bar\" role=\"img\" aria-label=\"Lead time share by team\">"
                "<span class=\"lt-blue\" style=\"width:" + std::to_string(leadBluePct) + "%\"></span>"
                "<span class=\"lt-red\" style=\"width:" + std::to_string(leadRedPct) + "%\"></span>"
                "<span class=\"lt-even\" style=\"width:" + std::to_string(leadEvenPct) + "%\"></span></div>"
            : std::string(""))
        + "<p class=\"leadtime-note\">" + leadTimeNote + "</p></div>";
    const std::string doctorLeadTime = leadTimeReady
        ? "ready: blue " + std::to_string(leadBluePct) + "% &middot; red "
            + std::to_string(leadRedPct) + "% &middot; even "
            + std::to_string(leadEvenPct) + "%"
        : std::string("missing: no damage");

    // Longest lead: the longest continuous stretch where one side stayed
    // ahead in cumulative damage. The clock comes from the recorded samples,
    // so a pause adds no time. This is a damage signal, not an objective.
    double bestRun = 0.0, bestStart = 0.0, bestEnd = 0.0;
    char bestSide = 'n';
    double runStart = 0.0, runLen = 0.0;
    char runSide = 'n';
    for (size_t k = 0; k + 1 < leadSamples.size(); ++k) {
        const double span = leadSamples[k + 1].first - leadSamples[k].first;
        if (span <= 0.0) continue;
        char side = leadSamples[k].second > 0.05 ? 'b'
            : (leadSamples[k].second < -0.05 ? 'r' : 'e');
        if (side == 'e') { runLen = 0.0; runSide = 'n'; continue; }
        if (side != runSide) { runSide = side; runStart = leadSamples[k].first; runLen = 0.0; }
        runLen += span;
        if (runLen > bestRun) {
            bestRun = runLen;
            bestStart = runStart;
            bestEnd = leadSamples[k + 1].first;
            bestSide = side;
        }
    }
    const bool longestReady = bestRun > 0.0;
    const std::string longestSide = longestReady ? (bestSide == 'b' ? "blue" : "red") : "none";
    const int longestShare = longestReady && leadTime.total > 0.0
        ? static_cast<int>(std::lround(bestRun * 100.0 / leadTime.total)) : 0;
    const std::string longestHead = longestReady ? longestSide + " " + hpText(bestRun) + " s" : "none";
    const std::string longestBlock = "<div class=\"leadtime\" id=\"longest-lead\" data-side=\""
        + longestSide + "\" data-seconds=\"" + (longestReady ? hpText(bestRun) : "0")
        + "\" data-share=\"" + std::to_string(longestShare) + "\" aria-label=\"Longest lead: "
        + (longestReady
            ? longestSide + " for " + hpText(bestRun) + " seconds, " + std::to_string(longestShare) + " percent of the trace"
            : std::string("no side held the lead")) + "\">"
        + "<div class=\"leadtime-head\"><span>longest lead</span><b>" + longestHead + "</b></div>"
        + "<p class=\"leadtime-note\">" + (longestReady
            ? (bestSide == 'b' ? "Blue" : "Red") + std::string(" held the damage lead from ")
                + hpText(bestStart) + " s to " + hpText(bestEnd) + " s &middot; "
                + std::to_string(longestShare) + "% of the trace."
            : std::string("No side held the damage lead in this trace.")) + "</p></div>";
    const std::string doctorLongest = longestReady
        ? "ready: " + longestSide + " " + hpText(bestRun) + " s"
        : std::string("missing: no damage");

    // Comebacks: every time a side takes the damage lead back after it lost
    // it. The first side that leads is not a comeback, and a move from even
    // back to the same side is not one either. The times are the recorded
    // samples, so a pause adds no time to either side.
    std::vector<double> comebackTimes[2];
    int comebackOwner = -1;
    // Read every sample, including the last one: a lead can change hands on
    // the final recorded frame.
    for (size_t k = 0; k < leadSamples.size(); ++k) {
        const double value = leadSamples[k].second;
        const int side = value > 0.05 ? 0 : (value < -0.05 ? 1 : -1);
        if (side < 0) continue;
        if (comebackOwner < 0) { comebackOwner = side; continue; }
        if (side != comebackOwner) {
            comebackTimes[side].push_back(leadSamples[k].first);
            comebackOwner = side;
        }
    }
    const int comebackCount[2] = { static_cast<int>(comebackTimes[0].size()),
                                   static_cast<int>(comebackTimes[1].size()) };
    const int comebackTotal = comebackCount[0] + comebackCount[1];
    const bool comebackReady = comebackTotal > 0;
    // Damage can be equal at every sample. Then no side ever leads, and the
    // card must not claim that one side held the lead.
    const bool comebackHadLeader = comebackOwner >= 0;
    const bool comebackTied = comebackCount[0] > 0 && comebackCount[0] == comebackCount[1];
    // Three times per side are enough for the card. A longer list would grow
    // the page and hide the count, so the rest become one short note.
    const auto comebackList = [](const std::vector<double>& times) {
        std::string out;
        if (times.size() <= 3) {
            for (size_t n = 0; n < times.size(); ++n) {
                if (n > 0) out += (n + 1 == times.size()) ? " and " : ", ";
                out += hpText(times[n]) + " s";
            }
        } else {
            for (size_t n = 0; n < 3; ++n) {
                if (n > 0) out += ", ";
                out += hpText(times[n]) + " s";
            }
            out += ", and " + std::to_string(times.size() - 3) + " more";
        }
        return out;
    };
    const std::string comebackHead = comebackTied
        ? "tied " + std::to_string(comebackCount[0]) + " each"
        : (comebackReady
            ? "blue " + std::to_string(comebackCount[0]) + " &middot; red "
                + std::to_string(comebackCount[1])
            : (dealtTotal <= 0.0 ? std::string("none")
                : (comebackHadLeader ? std::string("no lead change") : std::string("even"))));
    std::string comebackNote;
    if (comebackReady) {
        if (!comebackTimes[0].empty()) {
            comebackNote += "Blue came back at " + comebackList(comebackTimes[0]) + ". ";
        }
        if (!comebackTimes[1].empty()) {
            comebackNote += "Red came back at " + comebackList(comebackTimes[1]) + ".";
        }
    } else {
        comebackNote = dealtTotal <= 0.0
            ? "No damage in this trace."
            : (comebackHadLeader
                ? "One side held the damage lead for the whole trace."
                : "The damage lead stayed even in this trace.");
    }
    const std::string comebackAria = comebackTied
        ? "Comebacks: tied " + std::to_string(comebackCount[0]) + " each"
        : (comebackReady
            ? "Comebacks: blue " + std::to_string(comebackCount[0]) + ", red "
                + std::to_string(comebackCount[1])
            : (dealtTotal <= 0.0 ? std::string("Comebacks: no damage")
                : (comebackHadLeader ? std::string("Comebacks: no lead change")
                    : std::string("Comebacks: even damage"))));
    const double comebackFirst = !comebackReady ? -1.0
        : std::min(comebackTimes[0].empty() ? 1e9 : comebackTimes[0].front(),
                   comebackTimes[1].empty() ? 1e9 : comebackTimes[1].front());
    const std::string comebackBlock = "<div class=\"leadtime\" id=\"comebacks\" data-blue=\""
        + std::to_string(comebackCount[0]) + "\" data-red=\"" + std::to_string(comebackCount[1])
        + "\" data-total=\"" + std::to_string(comebackTotal) + "\" data-first=\""
        + (comebackReady ? hpText(comebackFirst) : "-1") + "\" aria-label=\""
        + comebackAria + "\"><div class=\"leadtime-head\"><span>comebacks</span><b>"
        + comebackHead + "</b></div><p class=\"leadtime-note\">" + comebackNote
        + "</p></div>";
    const std::string doctorComeback = comebackTied
        ? "ready: tied " + std::to_string(comebackCount[0]) + " each"
        : (comebackReady
            ? "ready: blue " + std::to_string(comebackCount[0]) + " &middot; red "
                + std::to_string(comebackCount[1])
            : (dealtTotal <= 0.0 ? std::string("missing: no damage")
                : (comebackHadLeader ? std::string("ready: no lead change")
                    : std::string("ready: damage stayed even"))));

    // Half health: the first recorded second each team fell to half of its
    // opening total. The earlier side is named. A trace where no team gets
    // there says so and does not invent a time.
    double halfAt[2] = { -1.0, -1.0 };
    for (size_t k = 0; k < frames.size(); ++k) {
        for (int team = 0; team < 2; ++team) {
            if (halfAt[team] >= 0.0 || first[team].total <= 0.0) continue;
            if (stats[k].teams[team].present == 0) continue;
            if (stats[k].teams[team].total <= first[team].total * 0.5) {
                halfAt[team] = frames[k].value("t", 0.0);
            }
        }
    }
    const bool halfReady = halfAt[0] >= 0.0 || halfAt[1] >= 0.0;
    std::string halfSide = "none";
    if (halfReady) {
        if (halfAt[0] >= 0.0 && (halfAt[1] < 0.0 || halfAt[0] < halfAt[1])) halfSide = "blue";
        else if (halfAt[1] >= 0.0 && (halfAt[0] < 0.0 || halfAt[1] < halfAt[0])) halfSide = "red";
        else halfSide = "both";
    }
    const double halfTime = halfSide == "blue" ? halfAt[0]
        : (halfSide == "red" ? halfAt[1]
        : (halfSide == "both" ? std::min(halfAt[0], halfAt[1]) : 0.0));
    const std::string halfHead = halfReady ? halfSide + " " + hpText(halfTime) + " s" : "none";
    const std::string halfBlock = "<div class=\"leadtime\" id=\"halfhp\" data-side=\"" + halfSide
        + "\" data-at=\"" + (halfReady ? hpText(halfTime) : "0") + "\" aria-label=\"Half health: "
        + (halfReady ? halfSide + " at " + hpText(halfTime) + " seconds" : "no team at half health")
        + "\"><div class=\"leadtime-head\"><span>half health</span><b>" + halfHead + "</b></div>"
        + "<p class=\"leadtime-note\">" + (halfReady
            ? "First recorded second a team fell to half of its opening health."
            : "No team fell to half health in this trace.") + "</p></div>";
    const std::string doctorHalf = halfReady
        ? "ready: " + halfSide + " at " + hpText(halfTime) + " s"
        : "missing: no team at half health";

    // Health control: one segment per recorded second. The team with the
    // larger share of its opening health holds the second. This is a health
    // signal, not an objective or a round win, and the note says so.
    struct ControlSample { double t; char side; double blue; double red; };
    std::vector<ControlSample> controlSamples;
    int controlCount[3] = { 0, 0, 0 }; // blue, red, even
    size_t controlRecorded = 0;
    bool controlSampled = false;
    if (!frames.empty()) {
        const TeamStats open[2] = { stats[0].teams[0], stats[0].teams[1] };
        if (open[0].total > 0.0 && open[1].total > 0.0) {
            const int seconds = std::max(1,
                static_cast<int>(std::ceil(frames.back().value("t", 0.0))) + 1);
            std::vector<double> blueSum(seconds, 0.0);
            std::vector<double> redSum(seconds, 0.0);
            std::vector<int> count(seconds, 0);
            for (size_t k = 0; k < frames.size(); ++k) {
                const TeamStats& blue = stats[k].teams[0];
                const TeamStats& red = stats[k].teams[1];
                if (blue.present == 0 || red.present == 0) continue;
                int sec = static_cast<int>(std::floor(frames[k].value("t", 0.0)));
                if (sec < 0) sec = 0;
                if (sec >= seconds) sec = seconds - 1;
                blueSum[sec] += (blue.total / open[0].total) * 100.0;
                redSum[sec] += (red.total / open[1].total) * 100.0;
                count[sec] += 1;
            }
            std::vector<int> shown;
            for (int sec = 0; sec < seconds; ++sec) {
                if (count[sec] > 0) shown.push_back(sec);
            }
            std::vector<int> pick = shown;
            constexpr size_t limit = 120;
            if (pick.size() > limit) {
                pick.clear();
                const double step = static_cast<double>(shown.size() - 1)
                    / static_cast<double>(limit - 1);
                for (size_t n = 0; n < limit; ++n) {
                    pick.push_back(shown[static_cast<size_t>(std::llround(n * step))]);
                }
            }
            // A long fight has more seconds than the strip can show. Keep the
            // cap, but say how many recorded seconds were left out, so the
            // head counts are not read as the whole match.
            controlRecorded = shown.size();
            controlSampled = pick.size() < shown.size();
            for (const int sec : pick) {
                const double blue = blueSum[sec] / count[sec];
                const double red = redSum[sec] / count[sec];
                const char side = std::abs(blue - red) < 0.5 ? 'e' : (blue > red ? 'b' : 'r');
                if (side == 'b') controlCount[0] += 1;
                else if (side == 'r') controlCount[1] += 1;
                else controlCount[2] += 1;
                controlSamples.push_back({ static_cast<double>(sec), side, blue, red });
            }
        }
    }
    std::string controlSegments;
    std::string controlRows;
    for (const auto& sample : controlSamples) {
        const char* side = sample.side == 'b' ? "blue" : (sample.side == 'r' ? "red" : "even");
        controlSegments += "<i class=\"" + std::string(side) + "\" title=\""
            + hpText(sample.t) + " s: blue " + hpText(sample.blue) + "%, red "
            + hpText(sample.red) + "%\"></i>";
        controlRows += "<tr><td>" + hpText(sample.t) + " s</td><td>"
            + hpText(sample.blue) + "%</td><td>" + hpText(sample.red)
            + "%</td><td>" + side + "</td></tr>";
    }
    const std::string controlText = controlSamples.empty()
        ? std::string("no shared seconds")
        : "blue " + std::to_string(controlCount[0]) + " s &middot; red "
            + std::to_string(controlCount[1]) + " s &middot; even "
            + std::to_string(controlCount[2]) + " s";
    const std::string controlNote = std::string("Each segment is one recorded second. The team with the larger share of its opening health holds it.")
        + (controlSampled
            ? " Showing " + std::to_string(controlSamples.size()) + " of "
                + std::to_string(controlRecorded) + " recorded seconds."
            : std::string(""));
    const std::string controlBlock = controlSamples.empty()
        ? "<div class=\"control\" id=\"health-control\" data-blue=\"0\" data-red=\"0\" data-even=\"0\" data-seconds=\"0\" aria-label=\"Health control: no shared seconds\"><div class=\"control-head\"><span>health control</span><b>no shared seconds</b></div><p class=\"control-note\">Both teams need one shared frame.</p></div>"
        : "<div class=\"control\" id=\"health-control\" data-blue=\"" + std::to_string(controlCount[0])
            + "\" data-red=\"" + std::to_string(controlCount[1]) + "\" data-even=\""
            + std::to_string(controlCount[2]) + "\" data-seconds=\""
            + std::to_string(controlSamples.size()) + "\" aria-label=\"Health control: blue "
            + std::to_string(controlCount[0]) + " seconds, red " + std::to_string(controlCount[1])
            + " seconds, even " + std::to_string(controlCount[2]) + " seconds\">"
            + "<div class=\"control-head\"><span>health control</span><b>" + controlText
            + "</b></div><div class=\"control-strip\" role=\"img\" aria-label=\"" + controlText
            + "\">" + controlSegments + "</div>"
            + "<div class=\"control-legend\"><span><i class=\"blue\"></i>blue</span><span><i class=\"red\"></i>red</span><span><i class=\"even\"></i>even</span></div>"
            + "<p class=\"control-note\">" + controlNote + "</p>"
            + "<details class=\"data-table\"><summary>Health control data</summary><table><caption>Health control seconds</caption><thead><tr><th>time</th><th>blue</th><th>red</th><th>control</th></tr></thead><tbody>"
            + controlRows + "</tbody></table></details></div>";

    const std::string data = escapeScript(frames.dump());
    const std::string eventData = escapeScript(events.dump());
    const size_t count = frames.size();
    const double duration = frames.empty() ? 0.0 : frames.back().value("t", 0.0);
    const std::string durationText = frames.empty() ? "no frames" : hpText(duration) + " s";
    const std::string mapFact = mapSamples.empty() ? std::string("no samples") : mapText;
    const std::string captured = escapeHtml(trace.value("captured", std::string("unknown")));
    const std::string traceError = escapeHtml(trace.value("error", std::string("none")));
    const std::string doctorData = count == 0
        ? std::string("missing: this trace has no frames")
        : std::to_string(count) + " frames from " + captured;
    const std::string doctorAlive = frames.empty()
        ? std::string("missing: no frames")
        : (!aliveHasShared ? std::string("missing: both teams need one living player")
            : "ready: " + std::to_string(aliveSamples.size())
                + (aliveSamples.size() == 1 ? " change" : " changes"));
    const std::string doctorControl = controlSamples.empty()
        ? std::string("missing: both teams need one shared frame")
        : "ready: " + std::to_string(controlSamples.size())
            + (controlSamples.size() == 1 ? " second" : " seconds");
    const std::string doctorCause = count == 0
        ? std::string("Open a saved trace with at least one frame.")
        : std::string("none");
    // 1.34.0: simple mode hides the deep cards, the setup check and the drill
    // plan. Advanced mode shows everything.
    const auto advOnly = [](const std::string& block) {
        return "<div class=\"adv-only\">" + block + "</div>";
    };
    std::ostringstream html;
    html << "<!doctype html>\n<html lang=\"en\" data-rgb=\"1\" data-accent=\"rgb\" data-speed=\"1\" data-mode=\"simple\"><head><meta charset=\"utf-8\">"
         << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
         << "<meta name=\"color-scheme\" content=\"dark\">"
         << "<meta name=\"theme-color\" content=\"#0a0d12\">"
         << "<title>Combat Wraith fight replay</title><style>"
         << "body{margin:0;background:#0d1115;color:#f2f0e9;font:14px/1.45 system-ui,sans-serif}"
         << "main{max-width:980px;margin:0 auto;padding:20px}"
         << "header{display:flex;justify-content:space-between;align-items:flex-start;gap:16px;margin-bottom:14px}"
         << "h1{font-size:24px;line-height:1.15;margin:0 0 5px}p{margin:0 0 14px;color:#a6a39b}"
         << ".byline{color:#f2f0e9;border:1px solid #3a434e;padding:4px 8px;font-size:12px;white-space:nowrap}"
         << ".facts{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:1px;background:#2b323a;border:1px solid #2b323a;margin:0 0 12px}"
         << ".facts div{background:#161b20;padding:8px}.facts span{display:block;color:#a6a39b;font-size:11px;text-transform:uppercase;letter-spacing:.06em}.facts b{display:block;margin-top:3px;font-size:15px;font-weight:600}"
         << "canvas{display:block;width:100%;height:auto;background:#161b20;border:1px solid #2b323a}"
         << "canvas:focus-visible{outline:2px solid #f2f0e9;outline-offset:2px}"
         << "div.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-top:12px}"
         << "button,select{background:#1d232a;color:#f2f0e9;border:1px solid #3a434e;padding:7px 11px;min-height:34px;font:inherit;cursor:pointer}"
         << "button:hover,select:hover{background:#222b35}button:focus-visible,input:focus-visible,select:focus-visible,summary:focus-visible{outline:2px solid #f2f0e9;outline-offset:2px}"
         << "button[aria-pressed=true]{border-color:#79a7ff}"
         << "input[type=range]{flex:1 1 160px;min-width:100px;min-height:34px;accent-color:#79a7ff}"
         << "#frame,#clock,#cells-count{white-space:nowrap;font-variant-numeric:tabular-nums}"
         << "#cells-count{color:#a6a39b;font-size:12px}"
         << ".shortcuts{color:#a6a39b;font-size:12px;margin:4px 0 0}"
         << "div.marks{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}"
         << "button.mark{padding:3px 7px;font-size:12px;color:#a6a39b;min-height:28px}"
         << "div.timeline{position:relative;height:26px;margin-top:10px;border:1px solid #2b323a;background:#161b20}"
         << "div.timeline button{position:absolute;top:2px;width:12px;height:22px;padding:0;border:1px solid #0d1115;transform:translateX(-50%)}"
         << "div.timeline button.hit{background:#d8b25e}"
         << "div.timeline button.down,div.timeline button.wipe{background:#e06c75}"
         << "div.legend{display:flex;gap:14px;align-items:center;margin-top:6px;font-size:12px;color:#a6a39b}"
         << "div.legend i{display:inline-block;width:9px;height:9px;margin-right:4px;vertical-align:-1px}"
         << "div.legend i.hit{background:#d8b25e}div.legend i.down{background:#e06c75}"
         << "div.dps{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}"
         << "div.dps-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}"
         << "div.dps-head b{color:#d8b25e;font-weight:600}"
         << "div.dps-bars{display:flex;align-items:flex-end;gap:1px;height:48px}"
         << "div.dps-bars i{flex:1 1 0;min-width:2px;min-height:1px;background:#d8b25e}"
         << "div.health{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}"
         << "div.health-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}"
         << "div.health-head b{color:#f2f0e9;font-weight:600}"
         << "div.first-down{display:flex;justify-content:space-between;gap:8px;margin-top:8px;border:1px solid #2b323a;background:#161b20;padding:8px;color:#a6a39b;font-size:12px}"
         << "div.first-down b{color:#f2f0e9;font-weight:600}"
         << "div.health svg{display:block;width:100%;height:96px;background:#161b20}"
         << "div.health svg .grid{stroke:#2b323a;stroke-width:1}"
         << "div.health svg polyline{fill:none;stroke-width:2;vector-effect:non-scaling-stroke}"
         << "div.health svg polyline.blue{stroke:#79a7ff}"
         << "div.health svg polyline.red{stroke:#e06c75}"
         << "div.health svg line.down{stroke:#e06c75;stroke-width:1;stroke-dasharray:3 3;opacity:.65}"
         << "p.health-empty{margin:0;color:#a6a39b;font-size:12px}"
         << "p.alive-note{margin:6px 0 0;color:#a6a39b;font-size:12px}"
         << "div.share{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}"
         << "div.share-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}"
         << "div.share-head b{color:#f2f0e9;font-weight:600}"
         << "div.share-row{display:grid;grid-template-columns:46px minmax(80px,1fr) 118px;gap:8px;align-items:center;margin-top:6px;font-size:12px}"
         << "div.share-track{height:10px;background:#1d232a}"
         << "div.share-track i{display:block;height:10px;background:#79a7ff}"
         << "div.share-row.red i{background:#e06c75}"
         << "div.share-row b{text-align:right;font-weight:400;color:#f2f0e9}"
         << "p.share-empty{margin:6px 0 0;color:#a6a39b;font-size:12px}"
         << "div.trade{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}"
         << "div.trade-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}"
         << "div.trade-head b{color:#f2f0e9;font-weight:400}"
         << "div.trade-head .dealt-key{color:#77c7a8}div.trade-head .taken-key{color:#d8b25e}"
         << "div.trade-row{display:grid;grid-template-columns:46px minmax(120px,1fr) 190px;gap:8px;align-items:center;margin-top:6px;font-size:12px}"
         << "div.trade-meters{display:grid;gap:3px}"
         << "div.trade-track{height:7px;background:#1d232a}"
         << "div.trade-track i{display:block;height:7px}"
         << "div.trade-track i.dealt{background:#77c7a8}"
         << "div.trade-track i.taken{background:#d8b25e}"
         << "div.trade-row b{text-align:right;font-weight:400;color:#f2f0e9}"
         << "p.trade-empty{margin:6px 0 0;color:#a6a39b;font-size:12px}"
         << "section.scoreboard{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}"
         << "section.scoreboard table{width:100%;border-collapse:collapse;font-size:12px;font-variant-numeric:tabular-nums}"
         << "section.scoreboard caption{text-align:left;color:#a6a39b;font-size:12px;margin-bottom:5px}"
         << "section.scoreboard th,section.scoreboard td{padding:5px 6px;border-top:1px solid #2b323a;text-align:right;font-weight:400}"
         << "section.scoreboard thead th{color:#a6a39b;border-top:0}"
         << "section.scoreboard tbody th{text-align:left;color:#f2f0e9}"
         << "section.scoreboard tr.blue th{color:#79a7ff}section.scoreboard tr.red th{color:#e06c75}"
         << "p.score-note{margin:6px 0 0;color:#a6a39b;font-size:12px}"
         << "div.spread{margin-top:12px;border:1px solid #2b323a;background:#161b20;padding:8px}"
         << "div.spread-head{display:flex;justify-content:space-between;color:#a6a39b;font-size:12px;margin-bottom:6px}"
         << "div.spread-head b{color:#f2f0e9;font-weight:400}"
         << "div.spread svg{display:block;width:100%;height:86px;background:#161b20}"
         << "div.spread svg polyline{fill:none;stroke-width:2;vector-effect:non-scaling-stroke}"
         << "div.spread svg polyline.blue{stroke:#79a7ff}div.spread svg polyline.red{stroke:#e06c75}"
         << "div.spread svg polyline.lead{stroke:#f2f0e9}div.spread svg line.zero{stroke:#3f4853;stroke-width:1;stroke-dasharray:4 4}"
         << "p.spread-note,p.spread-empty{margin:6px 0 0;color:#a6a39b;font-size:12px}"
         << "div.doctor-bar{margin:8px 0 12px}div.doctor-bar button{border-color:#79a7ff;color:#f2f0e9}"
         << "section.doctor{border:1px solid #3a434e;background:#161b20;padding:10px;margin:0 0 12px}"
         << "section.doctor h2{font-size:15px;margin:0 0 8px}section.doctor[hidden]{display:none}"
         << "div.doctor-row{display:flex;justify-content:space-between;gap:12px;border-top:1px solid #2b323a;padding:5px 0;font-size:12px;color:#a6a39b}"
         << "div.doctor-row b{color:#f2f0e9;font-weight:400;text-align:right}"
         << "p.doctor-cause{margin:8px 0;color:#d8b25e;font-size:12px}"
         << "details.data-table{margin-top:8px;border-top:1px solid #2b323a;padding-top:7px;color:#a6a39b;font-size:12px}"
         << "details.data-table summary{cursor:pointer;color:#f2f0e9;min-height:32px}"
         << "details.data-table table{width:100%;border-collapse:collapse;margin-top:6px;font-variant-numeric:tabular-nums}"
         << "details.data-table caption{text-align:left;color:#a6a39b;padding:4px 0}"
         << "details.data-table th,details.data-table td{text-align:right;border-top:1px solid #2b323a;padding:4px 6px}details.data-table th:first-child,details.data-table td:first-child{text-align:left}"
         << "@media(max-width:520px){header{display:block}.byline{display:inline-block;margin-top:2px}.facts{grid-template-columns:repeat(2,minmax(0,1fr))}div.trade-head{display:block}div.trade-head b{display:block;margin-top:4px}div.trade-row{grid-template-columns:40px minmax(90px,1fr)}div.trade-row b{grid-column:2;text-align:left}div.doctor-row{display:block}div.doctor-row b{display:block;text-align:left;margin-top:2px}}"
         << "footer{margin-top:16px;color:#8b99ae;font-size:12px}"
         << "</style><style>"
         << ":root{--bg:#0d1115;--panel:#161b20;--line:#2b323a;--line2:#3a434e;--text:#f2f0e9;--muted:#a6a39b;--blue:#79a7ff;--red:#e06c75;--amber:#d8b25e;--green:#77c7a8;--radius:6px}"
         << "html[data-accent=\"carbon\"]{--cw-edge:#cbd5e1;--cw-ink:#e2e8f0}"
         << "html[data-accent=\"amber\"]{--cw-edge:#d8b25e;--cw-ink:#d8b25e}"
         << "html[data-accent=\"lime\"]{--cw-edge:#a3e635;--cw-ink:#bef264}"
         << "html[data-accent=\"sky\"]{--cw-edge:#38bdf8;--cw-ink:#7dd3fc}"
         << "html[data-accent=\"rose\"]{--cw-edge:#fb7185;--cw-ink:#fda4af}"
         << "html[data-accent=\"rgb\"]{--cw-edge:#d8b25e;--cw-ink:#d8b25e}"
         << "html[data-accent] body{border-top-color:var(--cw-edge)}"
         << "html[data-accent] .kicker,html[data-accent] .section-title span{color:var(--cw-ink)}"
         << "html[data-accent] #bookmark[aria-pressed=\"true\"],html[data-accent] #loop[aria-pressed=\"true\"],html[data-accent] #trails[aria-pressed=\"true\"],html[data-accent] #heat[aria-pressed=\"true\"]{border-color:var(--cw-edge);color:var(--cw-ink)}"
         << "html[data-accent] .event-row[aria-current=\"true\"]{border-color:var(--cw-edge)}"
         << "html[data-accent] #themes-open[aria-expanded=\"true\"],html[data-accent] .accent-option[aria-pressed=\"true\"]{border-color:var(--cw-edge);color:var(--cw-ink)}"
         << "@property --cw-hue{syntax:'<angle>';inherits:true;initial-value:210deg}"
         << "@keyframes cw-hue{to{--cw-hue:570deg}}"
         << "html[data-rgb=\"1\"]{animation:cw-hue 10s linear infinite}"
         << "html[data-rgb=\"1\"] body{border-top-color:hsl(var(--cw-hue) 85% 66%)}"
         << "html[data-rgb=\"1\"] .kicker,html[data-rgb=\"1\"] .section-title span{color:hsl(var(--cw-hue) 85% 72%)}"
         << "html[data-rgb=\"1\"] #rgb{border-color:hsl(var(--cw-hue) 85% 66%);color:hsl(var(--cw-hue) 85% 72%)}"
         << "html[data-rgb=\"1\"] #bookmark[aria-pressed=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%);color:hsl(var(--cw-hue) 85% 72%)}"
         << "html[data-rgb=\"1\"] #loop[aria-pressed=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%);color:hsl(var(--cw-hue) 85% 72%)}"
         << "html[data-rgb=\"1\"] #trails[aria-pressed=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%);color:hsl(var(--cw-hue) 85% 72%)}"
         << "html[data-rgb=\"1\"] #heat[aria-pressed=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%);color:hsl(var(--cw-hue) 85% 72%)}"
         << "#export-status,#snapshot-status{font-size:11px;color:var(--muted);font-variant-numeric:tabular-nums;letter-spacing:.02em}"
         << "html[data-rgb=\"1\"] .event-row[aria-current=\"true\"]{border-color:hsl(var(--cw-hue) 85% 66%)}"
         << ".event-list{margin-top:10px;border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:8px 10px}"
         << ".events-head{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;color:var(--muted);font-size:12px;margin-bottom:6px}"
         << ".events-head b{color:var(--text);font-weight:600;font-variant-numeric:tabular-nums}"
         << ".events-filters{display:flex;gap:6px;flex-wrap:wrap}"
         << ".ev-count{color:var(--muted);font-variant-numeric:tabular-nums;margin-left:2px}"
         << ".events-filters button{min-height:28px;padding:3px 9px;font-size:12px}"
         << ".events-tools{display:flex;flex-wrap:wrap;align-items:center;gap:6px;color:var(--muted);font-size:12px}"
         << ".events-tools button{min-height:28px;padding:3px 9px;font-size:12px}"
         << ".ev-search{width:150px;min-width:110px;max-width:100%;min-height:28px;padding:3px 8px;font-size:12px;background:#161b20;color:var(--text);border:1px solid var(--line2);border-radius:4px}"
         << ".events-summary{display:flex;flex-wrap:wrap;gap:6px;margin:0 0 8px;padding:0;list-style:none;color:var(--muted);font-size:12px;font-variant-numeric:tabular-nums}"
         << ".events-summary li{border:1px solid var(--line2);border-radius:999px;padding:2px 9px;background:#161b20}"
         << ".events-summary li b{color:var(--text);font-weight:600;margin-left:3px}"
         << ".events-summary li:nth-child(1){border-color:var(--blue)}"
         << "html[data-rgb=\"1\"] .events-summary li:nth-child(1){border-color:hsl(var(--cw-hue) 85% 66%)}"
         << ".events-summary li{animation:cw-sum-in 180ms ease both}"
         << "@keyframes cw-sum-in{from{opacity:0;transform:translateY(4px)}to{opacity:1;transform:none}}"
         << "#events-copy-status{font-size:12px;color:var(--muted)}"
         << ".event-rows{display:flex;flex-direction:column;gap:4px}"
         << ".event-row{display:flex;justify-content:space-between;align-items:center;gap:10px;width:100%;min-height:30px;padding:4px 9px;font-size:12px;text-align:left;font-variant-numeric:tabular-nums}"
         << ".event-row[hidden]{display:none}"
         << ".event-row[aria-current=\"true\"]{border-color:var(--blue);background:#222b35}"
         << ".event-row .ev-type{color:var(--muted)}"
         << ".events-empty{margin:0;color:var(--muted);font-size:12px}"
         << ".loop-note{color:var(--muted);font-size:12px;margin:0}"
         << "#speed{min-height:40px;font-variant-numeric:tabular-nums}"
         << ".bookmarks{display:flex;gap:6px;flex-wrap:wrap;align-items:center;margin-top:10px;border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:8px 10px;min-height:44px}"
         << ".bookmarks-empty{margin:0;color:var(--muted);font-size:12px}"
         << ".bookmark{display:inline-flex;border:1px solid var(--line2);border-radius:4px;overflow:hidden}"
         << ".bookmark button{min-height:30px;padding:4px 9px;font-size:12px;border:0;border-radius:0;font-variant-numeric:tabular-nums}"
         << ".bookmark .bookmark-remove{color:var(--muted);border-left:1px solid var(--line2);padding:4px 7px}"
         << ".bookmark .bookmark-edit{color:var(--muted);border-left:1px solid var(--line2);padding:4px 7px}"
         << ".bookmark-label-input{min-height:30px;width:150px;max-width:100%;padding:4px 8px;font-size:12px;background:#161b20;color:var(--text);border:0;border-radius:0}"
         << ".roster{margin-top:10px;border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:8px 10px}"
         << ".roster-head{display:flex;justify-content:space-between;gap:12px;color:var(--muted);font-size:12px;margin-bottom:6px}"
         << ".roster-head b{color:var(--text);font-weight:600;font-variant-numeric:tabular-nums}"
         << ".roster table{width:100%;border-collapse:collapse;font-size:12px;font-variant-numeric:tabular-nums}"
         << ".roster caption{text-align:left;color:var(--muted);padding:2px 0 6px}"
         << ".roster th,.roster td{text-align:right;border-top:1px solid var(--line);padding:5px 6px}"
         << ".roster th:first-child,.roster td:first-child{text-align:left}"
         << ".roster thead th{color:var(--muted);border-top:0}"
         << ".roster tr[data-team=\"0\"] td:first-child{color:var(--blue)}"
         << ".roster tr[data-team=\"1\"] td:first-child{color:var(--red)}"
         << ".roster td.roster-empty{text-align:left;color:var(--muted)}"
         << ".roster-note{margin:7px 0 0;color:var(--muted);font-size:12px}"
         << ".recap{margin-top:10px;border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:8px 10px}"
         << ".recap-head{display:flex;justify-content:space-between;gap:12px;color:var(--muted);font-size:12px;margin-bottom:6px}"
         << ".recap-head b{color:var(--text);font-weight:600;font-variant-numeric:tabular-nums}"
         << ".recap table{width:100%;border-collapse:collapse;font-size:12px;font-variant-numeric:tabular-nums}"
         << ".recap caption{text-align:left;color:var(--muted);padding:2px 0 6px}"
         << ".recap th,.recap td{text-align:right;border-top:1px solid var(--line);padding:5px 6px;font-weight:400}"
         << ".recap th:first-child,.recap td:first-child{text-align:left}"
         << ".recap thead th{color:var(--muted);border-top:0}"
         << ".recap tbody th{text-align:left;font-weight:400}"
         << ".recap tr[data-team=\"0\"] th{color:var(--blue)}.recap tr[data-team=\"1\"] th{color:var(--red)}"
         << ".recap-jump{min-height:28px;padding:3px 9px;font-size:12px}"
         << ".recap-note,.recap-empty{margin:7px 0 0;color:var(--muted);font-size:12px}"
         << ".themes-help{position:fixed;inset:0;z-index:11;display:grid;place-items:center;background:rgba(13,17,21,.82);padding:16px}"
         << ".themes-help[hidden]{display:none}"
         << ".themes-card{width:min(420px,100%);max-height:calc(100vh - 32px);overflow:auto;border:1px solid var(--line2);background:var(--panel);border-radius:var(--radius);padding:18px 20px}"
         << ".themes-card h2{font-size:18px;margin:0 0 8px}"
         << ".themes-note{margin:0 0 12px;color:var(--muted);font-size:12px}"
         << ".themes-grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px;margin:0 0 14px}"
         << ".accent-option::before{content:\"\";display:inline-block;width:10px;height:10px;margin-right:7px;vertical-align:-1px;background:var(--swatch,#8b99ae)}"
         << "#accent-carbon{--swatch:#cbd5e1}#accent-amber{--swatch:#d8b25e}#accent-lime{--swatch:#a3e635}#accent-sky{--swatch:#38bdf8}#accent-rose{--swatch:#fb7185}#accent-rgb{--swatch:hsl(var(--cw-hue) 85% 66%)}"
         << "@media(max-width:400px){.recap th,.recap td{padding:4px 3px}.recap-jump{padding:3px 6px}}"
         << ".keys-help{position:fixed;inset:0;z-index:10;display:grid;place-items:center;background:rgba(13,17,21,.82);padding:16px}"
         << ".keys-help[hidden]{display:none}"
         << ".keys-card{width:min(460px,100%);max-height:calc(100vh - 32px);overflow:auto;border:1px solid var(--line2);background:var(--panel);border-radius:var(--radius);padding:18px 20px}"
         << ".keys-card h2{font-size:18px;margin:0 0 12px}"
         << ".keys-grid{display:grid;grid-template-columns:auto 1fr;gap:7px 16px;margin:0 0 14px;font-size:13px}"
         << ".keys-grid dt{color:var(--text);font-variant-numeric:tabular-nums}.keys-grid dd{margin:0;color:var(--muted)}"
         << "html{background:var(--bg)}body{font:16px/1.6 ui-sans-serif,system-ui,-apple-system,'Segoe UI',sans-serif;background:var(--bg);color:var(--text);border-top:3px solid var(--amber);-webkit-font-smoothing:antialiased;text-rendering:optimizeLegibility}"
         << "main{max-width:1040px;padding:30px 22px 44px}header{align-items:flex-end;border-bottom:1px solid var(--line);padding-bottom:16px;margin-bottom:18px}h1{font-size:30px;line-height:1.1;letter-spacing:-.03em;margin:0 0 6px;font-weight:700}header p{font-size:14px;margin:0;color:var(--muted)}"
         << ".kicker{display:block;color:var(--amber);font-size:11px;font-weight:600;letter-spacing:.12em;text-transform:uppercase;margin-bottom:7px}.byline{border:1px solid var(--line2);background:transparent;border-radius:999px;padding:5px 10px;font-size:11px;letter-spacing:.04em;text-transform:uppercase}"
         << ".facts{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:0;border:1px solid var(--line);border-radius:var(--radius);overflow:hidden;background:var(--panel)}.facts div{padding:12px 14px;border-left:1px solid var(--line);background:transparent}.facts div:first-child{border-left:0}.facts span{font-size:11px;letter-spacing:.1em;color:var(--muted)}.facts b{font-size:18px;font-weight:650;margin-top:2px;letter-spacing:-.01em;font-variant-numeric:tabular-nums}"
         << ".section-title{display:flex;align-items:center;gap:8px;margin:30px 0 10px;font-size:12px;line-height:1;letter-spacing:.12em;text-transform:uppercase;color:var(--muted);font-weight:600}.section-title span{color:var(--amber);font-variant-numeric:tabular-nums}"
         << ".notice{border:1px solid var(--line);border-left:3px solid var(--amber);background:var(--panel);padding:10px 12px;margin:12px 0;border-radius:0 var(--radius) var(--radius) 0;color:var(--muted);font-size:13px}.notice b{color:var(--text)}"
         << ".control{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}.control-head{display:flex;justify-content:space-between;gap:12px;font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}.control-head b{font-size:12px;letter-spacing:0;text-transform:none;color:var(--text);font-weight:500}.control-strip{display:flex;gap:1px;height:20px;margin-top:8px;padding:2px;background:var(--bg);border:1px solid var(--line)}.control-strip i{display:block;flex:1 1 0;min-width:2px;height:100%}.control-strip i.blue{background:var(--blue)}.control-strip i.red{background:var(--red)}.control-strip i.even{background:#3f4853}.control-legend{display:flex;gap:12px;margin-top:7px;font-size:11px;color:var(--muted)}.control-legend i{display:inline-block;width:8px;height:8px;margin-right:4px}.control-legend i.blue{background:var(--blue)}.control-legend i.red{background:var(--red)}.control-legend i.even{background:#3f4853}.control-note{margin:8px 0 0;color:var(--muted);font-size:12px}"
         << ".dps,.health,.spread,.share,.trade,.first-down{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}"
         << ".swing{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}.swing-head{display:flex;justify-content:space-between;gap:12px;font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}.swing-head b{font-size:19px;letter-spacing:0;text-transform:none;color:var(--text);font-weight:650;font-variant-numeric:tabular-nums}.swing-note{margin:7px 0 0;color:var(--muted);font-size:13px}#swing-jump{margin-top:9px}"
         << ".closest{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}.closest-head{display:flex;justify-content:space-between;gap:12px;font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}.closest-head b{font-size:19px;letter-spacing:0;text-transform:none;color:var(--text);font-weight:650;font-variant-numeric:tabular-nums}.closest-note{margin:7px 0 0;color:var(--muted);font-size:13px}#closest-jump,#drop-jump,#move-jump{margin-top:9px}"
         << ".drill-profile{display:flex;flex-wrap:wrap;align-items:center;gap:8px;margin-top:10px}.drill-profile label{font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}"
         << ".drill-profile input{width:72px;min-height:34px;background:#10151a;color:var(--text);border:1px solid var(--line2);border-radius:4px;padding:5px 8px;font:inherit;font-variant-numeric:tabular-nums}"
         << "#drill-status{font-size:12px;color:var(--muted)}.drill-list{list-style:none;margin:10px 0 0;padding:0;display:grid;gap:8px}"
         << ".drill-item{border-top:1px solid var(--line);padding-top:8px}.drill-top{display:flex;justify-content:space-between;gap:10px;font-size:13px}"
         << ".drill-top b{font-weight:600;color:var(--text)}.drill-top span{color:var(--muted);font-variant-numeric:tabular-nums}"
         << ".drill-why{margin:4px 0 0;color:var(--muted);font-size:12px}.drill-jump{margin-top:7px;min-height:32px;padding:4px 9px;font-size:12px}"
         << ".drill-empty{margin:9px 0 0;color:var(--muted);font-size:13px}"
         << ".dps-head,.health-head,.spread-head,.share-head,.trade-head{font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted);margin-bottom:8px}.dps-head b,.health-head b,.spread-head b,.share-head b,.trade-head b{font-size:12px;letter-spacing:0;text-transform:none;font-weight:500}"
         << "button,select{background:#1d232a;color:var(--text);border:1px solid var(--line2);border-radius:4px;padding:8px 13px;min-height:40px;font:inherit;font-weight:500;cursor:pointer}button:hover,select:hover{background:#222b35}button[aria-pressed=true]{border-color:var(--blue);background:#1c2732}input[type=range]{accent-color:var(--blue)}button:focus-visible,input:focus-visible,select:focus-visible,summary:focus-visible{outline:2px solid var(--text);outline-offset:2px}"
         << "button,summary{transition:background-color .16s ease,color .16s ease,transform .14s ease,opacity .14s ease}button:hover:not(:disabled){transform:translateY(-1px)}button:active:not(:disabled){transform:translateY(1px)}button:disabled{opacity:.45;cursor:default}"
         << "#share-status{font-size:11px;color:var(--muted);font-variant-numeric:tabular-nums;letter-spacing:.02em}#share[data-copied=true]{border-color:var(--blue);background:#1c2732}"
         << "@media(prefers-reduced-motion:reduce){*,*::before,*::after{transition:none!important;animation:none!important}html[data-rgb=\"1\"]{animation:none!important}button:hover:not(:disabled),button:active:not(:disabled){transform:none}}"
         << ".doctor-bar button{border-color:var(--blue)}section.doctor{border:1px solid var(--line2);border-radius:var(--radius);background:var(--panel);padding:12px;margin:0 0 12px}section.doctor[aria-busy=true]{border-color:var(--blue)}section.doctor h2{font-size:15px;margin:0 0 8px}.doctor-actions{display:flex;gap:8px;margin-top:10px}div.doctor-row{font-size:12px;padding:6px 0}div.doctor-row b{font-weight:500}"
         << "details.data-table table{font-size:12px}details.data-table summary{min-height:36px}footer{font-size:11px;letter-spacing:.02em}"
         << "@media(max-width:640px){main{padding:20px 16px 32px}h1{font-size:27px}.facts{grid-template-columns:repeat(2,minmax(0,1fr))}.facts div:nth-child(3){border-left:0;border-top:1px solid var(--line)}.facts div:nth-child(4){border-top:1px solid var(--line)}div.trade-head{display:block}div.trade-head b{display:block;margin-top:4px}div.trade-row{grid-template-columns:40px minmax(90px,1fr)}div.trade-row b{grid-column:2;text-align:left}div.doctor-row{display:block}div.doctor-row b{display:block;text-align:left;margin-top:2px}}"
         << "@media(max-width:400px){main{padding:14px 12px 28px}header{display:block}h1{font-size:24px}.swing-head{display:block}.closest-head{display:block}.leadtime-head{display:block}.swing-head b{display:block;margin-top:4px}.closest-head b{display:block;margin-top:4px}.leadtime-head b{display:block;margin-top:4px}#swing-jump,#closest-jump,#drop-jump,#streak-jump,#gap-jump,#move-jump,.drill-jump{width:100%}.drill-profile input{flex:1 1 70px}.drill-profile button{width:100%}.byline{display:inline-block;margin-top:8px}.facts b{font-size:14px}.section-title{margin:18px 0 6px}.control-head{display:block}.control-head b{display:block;margin-top:3px}.share-row{grid-template-columns:38px minmax(64px,1fr) 92px;gap:6px}.bar{gap:6px}button{padding:7px 10px}.doctor-actions{flex-wrap:wrap}}"
         << ".leadtime{border:1px solid var(--line);background:var(--panel);border-radius:var(--radius);padding:12px 14px;margin-top:10px}.leadtime-head{display:flex;justify-content:space-between;gap:12px;font-size:11px;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}.leadtime-head b{font-size:19px;letter-spacing:0;text-transform:none;color:var(--text);font-weight:650;font-variant-numeric:tabular-nums}.leadtime-bar{display:flex;height:8px;margin-top:9px;background:#1d232a;overflow:hidden}.leadtime-bar span{display:block;height:100%}.leadtime-bar .lt-blue{background:var(--blue)}.leadtime-bar .lt-red{background:var(--red)}.leadtime-bar .lt-even{background:#3f4853}.leadtime-note{margin:7px 0 0;color:var(--muted);font-size:13px}"
         << ".facts span,.kicker,.byline,.leadtime-head,footer,#export-status,#snapshot-status{font-size:12px}#csv-status{font-size:12px}"
         << "button,select{min-height:40px}button.mark{min-height:32px}"
         << "button,select,.event-row,.bookmark button{transition:background-color .16s ease,color .16s ease,border-color .16s ease,transform .14s ease,opacity .14s ease}"
         << "button:focus-visible,select:focus-visible,input:focus-visible,summary:focus-visible{outline:2px solid var(--blue);outline-offset:2px}"
         << "::selection{background:var(--blue);color:#0d1115}"
         << "[hidden]{display:none!important}"
         << ":root{--bg:#0a0d12;--panel:#11161f;--panel2:#161d29;--line:#1e2735;--line2:#2c3a4d;--text:#f2f0e9;--muted:#9aa6b8;--blue:#6ea8ff;--red:#ff6b6b;--amber:#f2b84b;--green:#5fd3a6;--radius:12px}"
         << "html{scroll-padding-top:88px}"
         << "body{border-top-width:4px;font:16px/1.55 ui-sans-serif,system-ui,-apple-system,'Segoe UI',sans-serif;letter-spacing:-.005em}"
         << "main{max-width:1080px;padding:34px 24px 56px}"
         << "header{align-items:flex-end;border-bottom:1px solid var(--line);padding-bottom:20px;margin-bottom:16px}"
         << "h1{font-size:clamp(34px,5vw,48px);line-height:1.02;letter-spacing:-.04em;font-weight:750;margin:0 0 8px;text-wrap:balance}"
         << "header p{font-size:15px;color:var(--muted);margin:0}"
         << ".kicker{display:inline-flex;align-items:center;gap:8px;font-size:13px;font-weight:600;letter-spacing:0;text-transform:none;margin-bottom:10px}"
         << ".kicker::before{content:'';display:inline-block;width:8px;height:8px;border-radius:2px;background:currentColor}"
         << ".byline{border:1px solid var(--line2);background:var(--panel);border-radius:999px;padding:6px 12px;font-size:12px;letter-spacing:.02em;text-transform:none;color:var(--muted)}"
         << ".head-tools{display:flex;align-items:center;gap:10px;flex-wrap:wrap;justify-content:flex-end}"
         << ".mode-switch{display:inline-flex;gap:2px;padding:2px;border:1px solid var(--line2);border-radius:999px;background:var(--panel)}"
         << ".mode-switch button{border:0;background:transparent;border-radius:999px;padding:4px 11px;min-height:28px;font-size:12px;color:var(--muted)}"
         << ".mode-switch button[aria-pressed=\"true\"]{background:var(--panel2);color:var(--text)}"
         << "html[data-mode=\"simple\"] .adv-only{display:none}"
         << ".toc{display:flex;flex-wrap:wrap;gap:6px;margin:14px 0 0}"
         << ".toc a{display:inline-flex;align-items:center;min-height:32px;padding:4px 12px;border:1px solid var(--line);border-radius:999px;background:var(--panel);color:var(--muted);font-size:13px;text-decoration:none;transition:background-color .16s ease,color .16s ease,border-color .16s ease}"
         << ".toc a:hover{color:var(--text);border-color:var(--line2);background:var(--panel2)}"
         << ".toc a:focus-visible{outline:2px solid var(--blue);outline-offset:2px}"
         << ".skip{position:absolute;left:-9999px;top:8px;z-index:20;padding:8px 14px;border-radius:8px;background:var(--text);color:var(--bg);font-weight:600;text-decoration:none}"
         << ".skip:focus{left:12px}"
         << ".facts{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:10px;border:0;background:transparent;margin:0 0 14px;border-radius:0;overflow:visible}"
         << ".facts div{padding:14px 16px;border:1px solid var(--line);border-top-color:var(--line2);border-radius:var(--radius);background:var(--panel)}"
         << ".facts div:first-child{border-left:1px solid var(--line)}"
         << ".facts span{font-size:12px;letter-spacing:0;text-transform:none;color:var(--muted)}"
         << ".facts b{font-size:22px;font-weight:700;margin-top:4px;letter-spacing:-.02em}"
         << ".notice{border:1px solid var(--line);border-left:3px solid var(--amber);background:var(--panel);border-radius:0 var(--radius) var(--radius) 0;padding:12px 14px;font-size:14px}"
         << ".section-title{display:flex;align-items:center;gap:10px;margin:44px 0 14px;font-size:22px;line-height:1.15;letter-spacing:-.02em;text-transform:none;color:var(--text);font-weight:700}"
         << ".section-title span{display:inline-flex;align-items:center;justify-content:center;min-width:32px;height:24px;padding:0 8px;border:1px solid currentColor;border-radius:999px;font-size:12px;font-weight:700;letter-spacing:.04em}"
         << ".section-title::after{content:'';flex:1;height:1px;background:var(--line)}"
         << ".dps,.health,.spread,.share,.trade,.first-down,.control,.swing,.closest,.leadtime,.recap,.scoreboard,.roster,.event-list,.bookmarks,.doctor{border:1px solid var(--line);border-top-color:var(--line2);background:var(--panel);border-radius:var(--radius);padding:14px 16px;margin-top:12px}"
         << ".dps-head,.health-head,.spread-head,.share-head,.trade-head,.control-head,.swing-head,.closest-head,.leadtime-head,.recap-head,.roster-head,.events-head,.drill-profile label{font-size:12px;letter-spacing:.01em;text-transform:none;color:var(--muted);font-weight:600}"
         << ".dps-head b,.health-head b,.spread-head b,.share-head b,.trade-head b,.control-head b,.recap-head b,.roster-head b,.events-head b{font-size:13px;font-weight:600;color:var(--text);letter-spacing:0;text-transform:none}"
         << ".swing-head b,.closest-head b,.leadtime-head b{font-size:22px;font-weight:700;letter-spacing:-.02em;text-transform:none;color:var(--text)}"
         << ".swing-note,.closest-note,.leadtime-note,.control-note,.spread-note,.share-empty,.trade-empty,.recap-note,.recap-empty,.roster-note,.events-empty,.bookmarks-empty,.drill-empty,.drill-why,.alive-note,.score-note,.health-empty,.spread-empty,.loop-note{color:var(--muted);font-size:13px;line-height:1.5}"
         << "button,select{background:var(--panel2);border:1px solid var(--line2);border-radius:8px;padding:8px 13px;font-weight:550;color:var(--text)}"
         << "button:hover,select:hover{background:#1c2534;border-color:#3a4a60}"
         << "button:active{transform:translateY(1px) scale(.985)}"
         << "button[aria-pressed=true]{background:#1b2a3d;border-color:var(--blue)}"
         << "button:disabled{opacity:.45;cursor:not-allowed;transform:none}"
         << "button:focus-visible,input:focus-visible,select:focus-visible,summary:focus-visible{outline:2px solid var(--blue);outline-offset:2px}"
         << "#play{min-height:40px;background:var(--text);border-color:var(--text);color:var(--bg);font-weight:700;min-width:78px}"
         << "#play:hover{background:#ffffff;border-color:#ffffff}"
         << "#play[aria-pressed=true]{background:var(--blue);border-color:var(--blue);color:#081018}"
         << ".bar{display:flex;flex-wrap:wrap;align-items:center;gap:8px;margin-top:12px}"
         << ".bar-group{display:inline-flex;flex-wrap:wrap;align-items:center;gap:6px;padding-right:8px;border-right:1px solid var(--line)}"
         << ".bar-group:last-child{border-right:0;padding-right:0}"
         << ".bar-group button,.bar-group select{min-height:40px;padding:6px 11px;font-size:13px}"
         << ".transport{position:sticky;top:0;z-index:7;display:flex;flex-wrap:wrap;align-items:center;gap:10px;margin-top:12px;padding:10px 14px;border:1px solid var(--line);border-top-color:var(--line2);border-radius:var(--radius);background:rgba(10,13,18,.94);backdrop-filter:blur(8px)}"
         << "#scrub{flex:1 1 220px;min-width:120px;min-height:32px;accent-color:var(--blue)}"
         << "#frame,#clock{white-space:nowrap;font-variant-numeric:tabular-nums;font-size:13px}"
         << "#clock{color:var(--muted)}"
         << "#cells-count,#heat-status,#share-status{font-size:12px;color:var(--muted)}"
         << ".bar-status{display:flex;flex-wrap:wrap;gap:10px;margin-top:8px}"
         << "#export-status,#snapshot-status,#csv-status,#report-status{font-size:12px;color:var(--muted);font-variant-numeric:tabular-nums}"
         << "canvas{display:block;width:100%;height:auto;background:var(--panel);border:1px solid var(--line2);border-radius:var(--radius);margin-top:4px}"
         << "canvas:focus-visible{outline:2px solid var(--blue);outline-offset:3px}"
         << "div.timeline{height:30px;margin-top:12px;border:1px solid var(--line);border-radius:8px;background:var(--panel);overflow:hidden}"
         << "div.timeline button{top:3px;width:10px;height:24px;border-radius:3px;border:1px solid var(--bg)}"
         << "div.marks{display:flex;gap:6px;flex-wrap:wrap;margin-top:10px}"
         << "button.mark{min-height:32px;padding:4px 10px;font-size:12px;border-radius:999px;color:var(--muted)}"
         << "div.legend{margin-top:8px;font-size:12px;color:var(--muted)}"
         << ".shortcuts{color:var(--muted);font-size:12px;line-height:1.75;margin:14px 0 0;padding-top:12px;border-top:1px solid var(--line)}"
         << ".roster table,.recap table,.scoreboard table,.data-table table{font-size:13px}"
         << ".roster th,.roster td,.recap th,.recap td,.scoreboard th,.scoreboard td,.data-table th,.data-table td{padding:7px 8px;border-top:1px solid var(--line)}"
         << ".roster thead th,.recap thead th,.scoreboard thead th,.data-table th{color:var(--muted);font-weight:600;font-size:12px}"
         << ".events-filters button,.events-tools button,.recap-jump,.drill-jump{min-height:32px;padding:4px 10px;font-size:12px;border-radius:7px}"
         << ".ev-search,.bookmark-label-input,.drill-profile input{background:var(--panel2);border:1px solid var(--line2);border-radius:7px;color:var(--text)}"
         << ".event-row{min-height:34px;padding:6px 10px;border-radius:8px;font-size:13px}"
         << ".event-row[aria-current=true]{background:#1b2a3d;border-color:var(--blue)}"
         << ".events-summary li{background:var(--panel2);border-color:var(--line2)}"
         << ".bookmark{border-radius:8px;border-color:var(--line2)}"
         << ".bookmark button{min-height:32px;padding:4px 10px;font-size:12px}"
         << ".drill-profile label{font-size:12px;letter-spacing:0;text-transform:none}"
         << ".drill-item{border-top:1px solid var(--line);padding-top:10px}"
         << ".drill-top{font-size:14px}"
         << ".drill-why{font-size:13px}"
         << ".themes-help,.keys-help{background:rgba(6,8,12,.8);backdrop-filter:blur(6px)}"
         << ".themes-card,.keys-card{border:1px solid var(--line2);border-top-color:#3a4a60;border-radius:14px;background:var(--panel);padding:22px 24px}"
         << ".themes-card h2,.keys-card h2{font-size:20px;letter-spacing:-.02em;margin:0 0 10px}"
         << ".themes-note{font-size:13px}"
         << ".accent-option{justify-content:flex-start;border-radius:8px}"
         << ".accent-option::before{width:12px;height:12px;border-radius:3px}"
         << ".keys-grid{gap:8px 14px;font-size:13px}"
         << ".keys-grid dt{display:inline-block;justify-self:start;padding:2px 8px;border:1px solid var(--line2);border-radius:6px;background:var(--panel2);font-size:12px;color:var(--text)}"
         << ".keys-grid dd{color:var(--muted)}"
         << "footer{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;margin-top:32px;padding-top:16px;border-top:1px solid var(--line);color:var(--muted);font-size:12px;line-height:1.6}"
         << "footer .to-top{color:var(--text);text-decoration:none;border:1px solid var(--line2);border-radius:999px;padding:5px 12px;font-size:12px;white-space:nowrap}"
         << "footer .to-top:hover{background:var(--panel2)}"
         << "@media(max-width:640px){main{padding:22px 16px 36px}.facts{grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}.facts div:nth-child(3),.facts div:nth-child(4){border-left:1px solid var(--line);border-top:1px solid var(--line)}.section-title{margin:32px 0 12px;font-size:20px}.bar-group{border-right:0;padding-right:0}.transport{padding:8px 10px;gap:8px}}"
         << "@media(max-width:400px){main{padding:16px 12px 30px}h1{font-size:30px}.facts b{font-size:18px}.section-title{font-size:18px;margin:26px 0 10px}}"
         << "</style></head><body><main>"
         << "<a class=\"skip\" href=\"#stage\">Skip to replay</a>"
         << "<header><div><span class=\"kicker\">combat wraith / saved fight</span>"
         << "<h1>Fight replay</h1>"
         << "<p data-replay=\"" << count << "\">" << count << " frames from a real trace, captured "
         << captured << ".</p></div><div class=\"head-tools\"><div class=\"mode-switch\" role=\"group\" aria-label=\"View mode\">"
         << "<button id=\"mode-simple\" type=\"button\" aria-pressed=\"true\">simple</button>"
         << "<button id=\"mode-advanced\" type=\"button\" aria-pressed=\"false\">advanced</button></div>"
         << "<span class=\"byline\">made by ezur</span></div></header>"
         << "<nav class=\"toc\" aria-label=\"Sections\"><a href=\"#stage\">replay</a><a href=\"#dps\">damage</a><a href=\"#team-health\">health</a><a class=\"adv-only\" href=\"#damage-lead\">lead</a><a href=\"#event-list\">events</a><a href=\"#roster\">roster</a><a class=\"adv-only\" href=\"#drill-plan\">drills</a><a class=\"adv-only\" href=\"#doctor-open\">setup</a></nav>"
         << (count == 0
                ? std::string("<div class=\"notice\" role=\"alert\"><b>No frames in this trace.</b> Record a new trace with <code>--trace</code> and make the replay again.</div>")
                : std::string(""))
         << "<div class=\"facts\" aria-label=\"Replay summary\">"
         << "<div><span>duration</span><b>" << durationText << "</b></div>"
         << "<div><span>frames</span><b>" << count << "</b></div>"
         << "<div><span>peak damage</span><b>" << hpText(dpsPeak) << " hp/s</b></div>"
         << "<div><span>map control</span><b>" << mapFact << "</b></div></div>"
         << "<div class=\"adv-only\"><div class=\"doctor-bar\"><button id=\"doctor-open\" type=\"button\" aria-expanded=\"false\" aria-controls=\"doctor\">Check my setup</button></div>"
         << "<section class=\"doctor\" id=\"doctor\" hidden role=\"region\" aria-labelledby=\"doctor-title\" aria-busy=\"false\">"
         << "<h2 id=\"doctor-title\">Check my setup</h2>"
         << "<div class=\"doctor-row\"><span>installed version</span><b id=\"doctor-version\">" << WRAITH_VERSION << "</b></div>"
         << "<div class=\"doctor-row\"><span>newer release</span><b id=\"doctor-latest\" aria-live=\"polite\">not checked</b></div>"
         << "<div class=\"doctor-row\"><span>browser</span><b id=\"doctor-browser\">this page is open</b></div>"
         << "<div class=\"doctor-row\"><span>bookmarks</span><b id=\"doctor-bookmarks\">0 saved</b></div>"
         << "<div class=\"doctor-row\"><span>event list</span><b id=\"doctor-events\">0 listed</b></div>"
         << "<div class=\"doctor-row\"><span>roster</span><b id=\"doctor-roster\">0 rows at frame 0</b></div>"
         << "<div class=\"doctor-row\"><span>account or trace</span><b id=\"doctor-account\">"
         << (count == 0 ? "missing trace" : "trace loaded, no account needed") << "</b></div>"
         << "<div class=\"doctor-row\"><span>data</span><b id=\"doctor-data\">" << doctorData << "</b></div>"
         << "<div class=\"doctor-row\"><span>alive chart</span><b id=\"doctor-alive\">" << doctorAlive << "</b></div>"
         << "<div class=\"doctor-row\"><span>health control</span><b id=\"doctor-control\">" << doctorControl << "</b></div>"
         << "<div class=\"doctor-row\"><span>5 s swing</span><b id=\"doctor-swing\">" << doctorSwing << "</b></div>"
         << "<div class=\"doctor-row\"><span>closest fight</span><b id=\"doctor-closest\">" << doctorClosest << "</b></div>"
         << "<div class=\"doctor-row\"><span>movement</span><b id=\"doctor-move\">" << doctorMove << "</b></div>"
         << "<div class=\"doctor-row\"><span>top zone</span><b id=\"doctor-zone\">" << doctorZone << "</b></div>"
         << "<div class=\"doctor-row\"><span>drill plan</span><b id=\"doctor-drill\">" << doctorDrill << "</b></div>"
         << "<div class=\"doctor-row\"><span>time in lead</span><b id=\"doctor-lead-time\">" << doctorLeadTime << "</b></div>"
         << "<div class=\"doctor-row\"><span>longest lead</span><b id=\"doctor-longest\">" << doctorLongest << "</b></div>"
         << "<div class=\"doctor-row\"><span>comebacks</span><b id=\"doctor-comebacks\">" << doctorComeback << "</b></div>"
         << "<div class=\"doctor-row\"><span>half health</span><b id=\"doctor-half\">" << doctorHalf << "</b></div>"
         << "<div class=\"doctor-row\"><span>death recap</span><b id=\"doctor-recap\">" << doctorRecap << "</b></div>"
         << "<div class=\"doctor-row\"><span>biggest drop</span><b id=\"doctor-drop\">" << doctorDrop << "</b></div>"
         << "<div class=\"doctor-row\"><span>worst streak</span><b id=\"doctor-streak\">" << doctorStreak << "</b></div>"
         << "<div class=\"doctor-row\"><span>quiet gap</span><b id=\"doctor-gap\">" << doctorGap << "</b></div>"
         << "<div class=\"doctor-row\"><span>hit rhythm</span><b id=\"doctor-rhythm\">" << doctorRhythm << "</b></div>"
         << "<div class=\"doctor-row\"><span>hit burst</span><b id=\"doctor-burst\">" << doctorBurst << "</b></div>"
         << "<div class=\"doctor-row\"><span>time to first hit</span><b id=\"doctor-first\">" << doctorFirst << "</b></div>"
         << "<div class=\"doctor-row\"><span>hit distance</span><b id=\"doctor-distance\">" << doctorDistance << "</b></div>"
         << "<div class=\"doctor-row\"><span>hit streak</span><b id=\"doctor-hitstreak\">" << doctorHitStreak << "</b></div>"
         << "<div class=\"doctor-row\"><span>session stats</span><b id=\"doctor-session\">" << doctorSession << "</b></div>"
        << "<div class=\"doctor-row\"><span>time alive</span><b id=\"doctor-timealive\">" << doctorTimeAlive << "</b></div>"
         << "<div class=\"doctor-row\"><span>down pace</span><b id=\"doctor-downpace\">" << doctorDownPace << "</b></div>"
         << "<div class=\"doctor-row\"><span>first blood</span><b id=\"doctor-firstblood\">" << doctorFirstBlood << "</b></div>"
         << "<div class=\"doctor-row\"><span>damage rhythm</span><b id=\"doctor-damagerhythm\">" << doctorHitRhythmCard << "</b></div>"
         << "<div class=\"doctor-row\"><span>last error</span><b id=\"doctor-error\">" << traceError << "</b></div>"
         << "<p class=\"doctor-cause\" id=\"doctor-cause\">Cause: " << doctorCause << "</p>"
         << "<div class=\"doctor-actions\"><button id=\"doctor-close\" type=\"button\">Close</button>"
         << "<button id=\"doctor-retry\" type=\"button\" hidden>Retry</button></div></section></div>"
         << "<canvas id=\"stage\" width=\"920\" height=\"560\" tabindex=\"0\" aria-label=\"Top-down replay stage. Use Left and Right to step, Home and End to jump, bracket keys to jump between events, Space to play or pause, M to show map cells, H to toggle the damage heatmap, C to toggle RGB.\" aria-describedby=\"shortcuts\">Replay stage. The charts and data tables below give the same values as text.</canvas>"
         << "<div class=\"bar\">"
         << "<span class=\"bar-group\" role=\"group\" aria-label=\"Playback\"><button id=\"play\" type=\"button\" aria-pressed=\"false\">Play</button>"
         << "<button id=\"prev\" type=\"button\" title=\"Go back one frame\">Prev</button>"
         << "<button id=\"next\" type=\"button\" title=\"Go forward one frame\">Next</button></span>"
         << "<span class=\"bar-group\" role=\"group\" aria-label=\"Jump\">"
         << "<button id=\"prev-event\" type=\"button\" title=\"Jump to the previous event\" disabled>Prev event</button>"
         << "<button id=\"next-event\" type=\"button\" title=\"Jump to the next event\">Next event</button>"
         << "<button id=\"prev-down\" type=\"button\" title=\"Jump to the previous recorded down\">Prev down</button>"
         << "<button id=\"next-down\" type=\"button\" title=\"Jump to the next recorded down\">Next down</button></span>"
         << "<span class=\"bar-group\" role=\"group\" aria-label=\"View\">"
         << "<select id=\"speed\" aria-label=\"Playback speed\" title=\"Playback speed\"><option value=\"0.5\">0.5x</option><option value=\"1\" selected>1x</option><option value=\"2\">2x</option><option value=\"4\">4x</option></select>"
         << "<button id=\"loop\" type=\"button\" aria-pressed=\"false\" title=\"Loop playback (L)\">loop</button>"
         << "<button id=\"rgb\" type=\"button\" aria-pressed=\"true\" title=\"Animate the accent hue (C)\">RGB</button>"
         << "<button id=\"cells\" type=\"button\" aria-pressed=\"false\" title=\"Show the map cells at this frame\">Map cells</button>"
         << "<button id=\"heat\" type=\"button\" aria-pressed=\"false\" title=\"Show where recorded health dropped (H)\">heatmap</button>"
         << "<button id=\"trails\" type=\"button\" aria-pressed=\"false\" title=\"Show movement trails (T)\">trails</button>"
         << "<button id=\"bookmark\" type=\"button\" aria-pressed=\"false\" title=\"Save this frame as a bookmark (B)\">bookmark</button>"
         << "<button id=\"share\" type=\"button\" title=\"Copy a link to this frame\">Share frame</button></span>"
         << "<span class=\"bar-group\" role=\"group\" aria-label=\"Export\">"
         << "<button id=\"csv\" type=\"button\" title=\"Download the full roster as CSV (V)\">csv</button>"
         << "<button id=\"report\" type=\"button\" title=\"Download a readable HTML report (R)\">report</button>"
         << "<button id=\"snapshot\" type=\"button\" title=\"Download a PNG of this frame (P)\">snapshot</button>"
         << "<button id=\"export\" type=\"button\" title=\"Download a JSON manifest of this replay (X)\">export</button></span>"
         << "<span class=\"bar-group\" role=\"group\" aria-label=\"Help\">"
         << "<button id=\"themes-open\" type=\"button\" aria-expanded=\"false\" aria-controls=\"themes-help\" title=\"Pick an accent theme\">themes</button>"
         << "<button id=\"keys-open\" type=\"button\" aria-expanded=\"false\" aria-controls=\"keys-help\" title=\"Show the keyboard keys (?)\">keys</button></span></div>"
         << "<div class=\"transport\" role=\"group\" aria-label=\"Timeline\">"
         << "<input id=\"scrub\" type=\"range\" min=\"0\" max=\"" << (count ? count - 1 : 0) << "\" value=\"0\" aria-label=\"Replay frame\" aria-valuetext=\"Frame 1 of " << count << "\">"
         << "<span id=\"frame\">Frame 0 / " << count << "</span>"
         << "<span id=\"clock\">0.0 s</span>"
         << "<span id=\"cells-count\" aria-live=\"polite\">map cells off</span>"
         << "<span id=\"heat-status\" aria-live=\"polite\">heatmap off</span>"
         << "<span id=\"share-status\" aria-live=\"polite\"></span></div>"
         << "<div class=\"bar-status\">"
         << "<span id=\"export-status\" aria-live=\"polite\"></span>"
         << "<span id=\"csv-status\" aria-live=\"polite\"></span>"
         << "<span id=\"report-status\" aria-live=\"polite\"></span>"
         << "<span id=\"snapshot-status\" aria-live=\"polite\"></span></div>"
         << "<p class=\"shortcuts\" id=\"shortcuts\">Keys: Left and Right step · Home and End jump · [ and ] jump between events · , and . jump between downs · Space plays or pauses · L toggles loop · E cycles the event filter · M shows map cells · H shows the damage heatmap · C toggles RGB · S copies a link to this frame · B saves or removes a bookmark · T shows movement trails · X downloads a replay manifest · V downloads the roster as CSV · R downloads an HTML report · P downloads this frame as a PNG · / searches the event list · ? shows this key list.</p>"
         << "<div class=\"bookmarks\" id=\"bookmarks\" data-count=\"0\" aria-label=\"Bookmarks\"><span class=\"bookmarks-empty\" id=\"bookmarks-empty\">no bookmarks yet · press B to save this frame</span></div>"
         << "<section class=\"roster\" id=\"roster\" data-rows=\"0\" data-blue=\"0\" data-red=\"0\" aria-label=\"Players at this frame\">"
         << "<div class=\"roster-head\"><span>players at this frame</span><b id=\"roster-count\">no players</b></div>"
         << "<table><caption>Recorded players in the current frame, numbered per side in recorded order</caption>"
         << "<thead><tr><th scope=\"col\">player</th><th scope=\"col\">health</th><th scope=\"col\">nearest enemy</th></tr></thead>"
         << "<tbody id=\"roster-rows\"></tbody></table>"
         << "<p class=\"roster-note\">The trace has no player ids, so rows are numbered per side in recorded order and health is the recorded value.</p></section>"
         << "<section class=\"event-list\" id=\"event-list\" data-count=\"" << events.size() << "\" data-shown=\"" << events.size() << "\" data-filter=\"all\" data-query=\"\" aria-label=\"Event list\">"
         << "<div class=\"events-head\"><span>events <b id=\"events-count\">" << events.size() << " of " << events.size() << "</b></span>"
         << "<div class=\"events-filters\" role=\"group\" aria-label=\"Filter events\">"
         << "<button id=\"ev-filter-all\" type=\"button\" aria-pressed=\"true\">all <span class=\"ev-count\" id=\"ev-count-all\">" << events.size() << "</span></button>"
         << "<button id=\"ev-filter-hits\" type=\"button\" aria-pressed=\"false\">hits <span class=\"ev-count\" id=\"ev-count-hits\">" << eventHits << "</span></button>"
         << "<button id=\"ev-filter-downs\" type=\"button\" aria-pressed=\"false\">downs <span class=\"ev-count\" id=\"ev-count-downs\">" << eventDowns << "</span></button>"
         << "<button id=\"ev-filter-bookmarks\" type=\"button\" aria-pressed=\"false\">bookmarks <span class=\"ev-count\" id=\"ev-count-bookmarks\">0</span></button>"
         << "<button id=\"ev-filter-other\" type=\"button\" aria-pressed=\"false\">other <span class=\"ev-count\" id=\"ev-count-other\">" << eventOther << "</span></button>"
         << "</div>"
         << "<ul class=\"events-summary\" id=\"events-summary\" data-shown=\"" << events.size() << "\" data-hits=\"" << eventHits << "\" data-downs=\"" << eventDowns << "\" aria-label=\"Shown event summary\"></ul>"
         << "<div class=\"events-tools\"><label for=\"event-search\">search</label>"
         << "<input id=\"event-search\" class=\"ev-search\" type=\"search\" placeholder=\"search events\" autocomplete=\"off\" aria-label=\"Search events\">"
         << "<button id=\"event-search-clear\" type=\"button\" title=\"Clear the event search\">clear</button>"
         << "<button id=\"events-copy\" type=\"button\" title=\"Copy the shown events to the clipboard\" disabled>copy shown</button>"
         << "<button id=\"events-csv\" type=\"button\" title=\"Download the shown events as CSV\" disabled>download shown</button>"
         << "<span id=\"events-csv-status\" aria-live=\"polite\"></span>"
         << "<span id=\"events-copy-status\" aria-live=\"polite\"></span></div>"
         << "</div><div class=\"event-rows\" id=\"event-rows\"></div></section>"
         << "<div class=\"timeline\" id=\"timeline\" data-events=\"" << events.size() << "\" aria-label=\"Event timeline\"></div>"
         << "<div class=\"legend\"><span><i class=\"hit\"></i>health drop</span><span><i class=\"down\"></i>player down</span><span>click a mark to jump</span></div>"
         << "<h2 class=\"section-title\"><span>01</span> fight flow</h2>"
         << "<div class=\"dps\" id=\"dps\" data-peak=\"" << hpText(dpsPeak)
         << "\" data-buckets=\"" << dpsBins.size()
         << "\" aria-label=\"Damage per second, peak " << hpText(dpsPeak) << " hp per second\">"
         << "<div class=\"dps-head\"><span>damage per second</span><b>peak " << hpText(dpsPeak) << " hp/s</b></div>"
         << "<div class=\"dps-bars\">" << dpsBars << "</div></div>"
         << advOnly(controlBlock)
         << healthBlock
         << advOnly(aliveBlock)
         << "<h2 class=\"section-title\"><span>02</span> space</h2>"
         << advOnly(spreadBlock)
         << advOnly(pressureBlock)
         << mapBlock
         << advOnly(closestBlock)
         << advOnly(moveBlock)
         << advOnly(zoneBlock)
         << advOnly(drillBlock)
         << "<h2 class=\"section-title\"><span>03</span> damage</h2>"
         << advOnly(leadBlock)
         << advOnly(swingBlock)
         << advOnly(leadTimeBlock)
         << advOnly(longestBlock)
         << advOnly(comebackBlock)
         << advOnly(halfBlock)
         << advOnly(firstHitBlock)
         << advOnly(lowBlock)
         << advOnly(firstDownBlock)
         << recapBlock
         << advOnly(dropBlock)
         << advOnly(streakBlock)
         << advOnly(gapBlock)
         << advOnly(rhythmBlock)
         << advOnly(burstBlock)
         << advOnly(firstBlock)
         << advOnly(distanceBlock)
         << advOnly(hitStreakBlock)
         << advOnly(sessionBlock)
         << advOnly(taBlock)
         << advOnly(dpBlock)
         << advOnly(fbBlock)
         << advOnly(hitRhythmBlock)
         << advOnly(downCountBlock)
         << advOnly(advantageBlock)
         << "<div class=\"share\" id=\"damage-share\" data-total=\"" << hpText(dealtTotal)
         << "\" aria-label=\"Damage dealt, total " << hpText(dealtTotal) << " hp: blue "
         << hpText(dealt[0]) << " hp, " << sharePct[0] << "%; red " << hpText(dealt[1])
         << " hp, " << sharePct[1] << "%\">"
         << "<div class=\"share-head\"><span>damage share</span><b>total " << hpText(dealtTotal)
         << " hp</b></div>" << shareRows << "</div>"
         << tradeBlock
         << scoreBlock
         << advOnly("<div class=\"marks\" id=\"marks\" aria-label=\"Time marks\"></div>")
         << "<section class=\"themes-help\" id=\"themes-help\" hidden role=\"dialog\" aria-modal=\"true\" aria-labelledby=\"themes-title\">"
         << "<div class=\"themes-card\"><h2 id=\"themes-title\">themes</h2>"
         << "<p class=\"themes-note\">Pick an accent for the replay. RGB cycles the hue; reduce-motion holds it still.</p>"
         << "<div class=\"themes-grid\" role=\"group\" aria-label=\"Accent themes\">"
         << "<button id=\"accent-carbon\" type=\"button\" class=\"accent-option\" data-accent=\"carbon\" aria-pressed=\"false\">carbon</button>"
         << "<button id=\"accent-amber\" type=\"button\" class=\"accent-option\" data-accent=\"amber\" aria-pressed=\"false\">amber</button>"
         << "<button id=\"accent-lime\" type=\"button\" class=\"accent-option\" data-accent=\"lime\" aria-pressed=\"false\">lime</button>"
         << "<button id=\"accent-sky\" type=\"button\" class=\"accent-option\" data-accent=\"sky\" aria-pressed=\"false\">sky</button>"
         << "<button id=\"accent-rose\" type=\"button\" class=\"accent-option\" data-accent=\"rose\" aria-pressed=\"false\">rose</button>"
         << "<button id=\"accent-rgb\" type=\"button\" class=\"accent-option\" data-accent=\"rgb\" aria-pressed=\"true\">rgb</button>"
         << "</div><button id=\"themes-close\" type=\"button\">close</button></div></section>"
         << "<section class=\"keys-help\" id=\"keys-help\" hidden role=\"dialog\" aria-modal=\"true\" aria-labelledby=\"keys-title\">"
         << "<div class=\"keys-card\"><h2 id=\"keys-title\">keyboard keys</h2><dl class=\"keys-grid\">"
         << "<dt>left / right</dt><dd>step one frame</dd><dt>home / end</dt><dd>first or last frame</dd>"
         << "<dt>[ / ]</dt><dd>previous or next event</dd><dt>space</dt><dd>play or pause</dd><dt>, / .</dt><dd>previous or next recorded down</dd>"
         << "<dt>m</dt><dd>show map cells</dd><dt>h</dt><dd>show the damage heatmap</dd><dt>c</dt><dd>toggle the RGB accent</dd>"
         << "<dt>s</dt><dd>copy a link to this frame</dd><dt>b</dt><dd>save or remove a bookmark on this frame</dd>"
         << "<dt>l</dt><dd>loop playback on or off</dd><dt>e</dt><dd>cycle the event filter: all, hits, downs, bookmarks, other</dd>"
         << "<dt>t</dt><dd>show movement trails</dd><dt>x</dt><dd>download a replay manifest</dd><dt>v</dt><dd>download the full roster as CSV</dd><dt>r</dt><dd>download a readable HTML report</dd><dt>p</dt><dd>download a PNG of this frame</dd>"
         << "<dt>/</dt><dd>search the event list</dd><dt>?</dt><dd>show or hide this key list</dd><dt>esc</dt><dd>close this key list</dd></dl>"
         << "<button id=\"keys-close\" type=\"button\">close</button></div></section>"
         << "<footer><span>Positions are the recorded head or body points. Team 0 is blue, team 1 is red. Health bars show the recorded value. made by ezur</span><a class=\"to-top\" href=\"#stage\">back to top</a></footer>"
         << "<script>const frames=" << data << ";const events=" << eventData << ";"
         << "const c=document.getElementById('stage'),g=c.getContext('2d');"
         << "const play=document.getElementById('play'),prev=document.getElementById('prev'),next=document.getElementById('next'),scrub=document.getElementById('scrub'),clock=document.getElementById('clock'),frame=document.getElementById('frame'),cells=document.getElementById('cells'),cellsCount=document.getElementById('cells-count');"
         << "let i=0,playing=false,last=0,showCells=false,showHeat=false,showTrails=false,speed=1,loop=false;"
         << "const prevEvent=document.getElementById('prev-event'),nextEvent=document.getElementById('next-event'),speedSel=document.getElementById('speed'),rgbBtn=document.getElementById('rgb');"
         << "const prevDown=document.getElementById('prev-down'),nextDown=document.getElementById('next-down');"
         << "const downFrames=[...new Set(events.filter((e)=>e.type==='down'||e.type==='wipe').map((e)=>Number(e.frame)).filter((f)=>Number.isInteger(f)&&f>=0&&f<frames.length))].sort((a,b)=>a-b);"
         << "function eventFrame(dir){let best=-1;for(const e of events){const f=Number(e.frame);if(dir>0&&f>i&&(best<0||f<best))best=f;if(dir<0&&f<i&&f>best)best=f;}return best;}"
         << "function stepEvent(dir){const at=eventFrame(dir);if(at>=0)stopAt(at);}"
         << "function paintEventButtons(){if(prevEvent)prevEvent.disabled=eventFrame(-1)<0;if(nextEvent)nextEvent.disabled=eventFrame(1)<0;}"
         << "function downFrame(dir){let best=-1;for(const f of downFrames){if(dir>0&&f>i&&(best<0||f<best))best=f;if(dir<0&&f<i&&best<f)best=f;}return best;}"
         << "function stepDown(dir){const at=downFrame(dir);if(at>=0)stopAt(at);}"
         << "function paintDownButtons(){if(prevDown)prevDown.disabled=downFrame(-1)<0;if(nextDown)nextDown.disabled=downFrame(1)<0;}"
         << "function setPlaying(next){playing=next;play.textContent=playing?'Pause':'Play';play.setAttribute('aria-pressed',String(playing));}"
         << "function bounds(){let x0=1e9,x1=-1e9,z0=1e9,z1=-1e9;for(const f of frames)for(const p of f.players){x0=Math.min(x0,p.x);x1=Math.max(x1,p.x);z0=Math.min(z0,p.z);z1=Math.max(z1,p.z);}if(x0>x1)return{x0:-10,x1:10,z0:-10,z1:10};const pad=4;return{x0:x0-pad,x1:x1+pad,z0:z0-pad,z1:z1+pad};}"
         << "const B=bounds(),heatBtn=document.getElementById('heat'),heatStatus=document.getElementById('heat-status');"
         << "const heatGrid=[],heatN=16;let heatHits=0,heatDowns=0,heatMax=0,heatOccupied=0;"
         << "for(let k=1;k<frames.length;k++){const prev=frames[k-1].players||[],cur=frames[k].players||[];const prevBy={0:[],1:[]};for(const q of prev){const t=Number(q.team)===1?1:0;prevBy[t].push(q);}const seen={0:0,1:0};for(const p of cur){const t=Number(p.team)===1?1:0,idx=seen[t]++;const q=prevBy[t][idx];if(!q||q.hp<0||p.hp<0)continue;const down=(q.hp>0.01&&p.hp<=0.01);const drop=q.hp-p.hp;if(drop<0.5&&!down)continue;const col=Math.max(0,Math.min(heatN-1,Math.floor((p.x-B.x0)/(B.x1-B.x0)*heatN)));const row=Math.max(0,Math.min(heatN-1,Math.floor((p.z-B.z0)/(B.z1-B.z0)*heatN)));const key=row*heatN+col;if(!heatGrid[key]){heatGrid[key]={w:0,blue:0,red:0,downs:0};heatOccupied++;}const w=Math.max(0,drop)/100+(down?2:0);heatGrid[key].w+=w;if(t===0)heatGrid[key].blue+=w;else heatGrid[key].red+=w;if(down){heatGrid[key].downs++;heatDowns++;}heatHits++;if(heatGrid[key].w>heatMax)heatMax=heatGrid[key].w;}}"
         << "const share=document.getElementById('share'),shareStatus=document.getElementById('share-status');"
         << "function frameUrl(f){const u=new URL(location.href);u.searchParams.set('t',String(Math.round(f.t*10)/10));u.hash='';return u.toString();}"
         << "function paintShare(f){if(!share)return;share.dataset.url=frameUrl(f);share.title='Copy a link to '+f.t.toFixed(1)+' s';if(shareStatus&&shareStatus.dataset.keep!=='1')shareStatus.textContent='';}"
         << "function draw(){g.fillStyle='#11161f';g.fillRect(0,0,c.width,c.height);const f=frames[i]||{t:0,players:[]};g.strokeStyle='#1e2735';g.lineWidth=1;for(let n=1;n<8;n++){const x=n*c.width/8,y=n*c.height/8;g.beginPath();g.moveTo(x,0);g.lineTo(x,c.height);g.moveTo(0,y);g.lineTo(c.width,y);g.stroke();}if(showCells){const alive=f.players.filter(p=>p.hp<0||p.hp>0.01);const hasBlue=alive.some(p=>p.team===0),hasRed=alive.some(p=>p.team===1);if(!hasBlue||!hasRed){cellsCount.textContent='map cells need both teams';}else{let bc=0,rc=0;const gw=16,gh=16;for(let row=0;row<gh;row++){for(let col=0;col<gw;col++){const x=B.x0+(col+.5)*(B.x1-B.x0)/gw,z=B.z0+(row+.5)*(B.z1-B.z0)/gh;let nb=1e9,nr=1e9;for(const p of alive){const dx=p.x-x,dz=p.z-z,d=dx*dx+dz*dz;if(p.team===0)nb=Math.min(nb,d);else if(p.team===1)nr=Math.min(nr,d);}if(nb<nr){bc++;g.fillStyle='rgba(121,167,255,.18)';g.fillRect(col*c.width/gw,row*c.height/gh,c.width/gw+1,c.height/gh+1);}else if(nr<nb){rc++;g.fillStyle='rgba(228,106,106,.18)';g.fillRect(col*c.width/gw,row*c.height/gh,c.width/gw+1,c.height/gh+1);}}}cellsCount.textContent='blue '+bc+' · red '+rc+' cells';}}else{cellsCount.textContent='map cells off';}if(showHeat&&heatMax>0){for(let key=0;key<heatGrid.length;key++){const cell=heatGrid[key];if(!cell)continue;const col=key%heatN,row=Math.floor(key/heatN);const alpha=(0.14+0.5*cell.w/heatMax).toFixed(2);g.fillStyle=cell.red>cell.blue?'rgba(224,108,117,'+alpha+')':'rgba(121,167,255,'+alpha+')';g.fillRect(col*c.width/heatN,row*c.height/heatN,c.width/heatN+1,c.height/heatN+1);}}if(showHeat){c.dataset.heat=String(heatHits);c.dataset.heatCells=String(heatOccupied);c.dataset.heatDowns=String(heatDowns);heatStatus.textContent=heatMax>0?'heatmap · '+heatHits+' hits on '+heatOccupied+' cells · '+heatDowns+' down'+(heatDowns===1?'':'s'):'heatmap · no damage recorded';}else{c.dataset.heat='0';c.dataset.heatCells='0';c.dataset.heatDowns='0';heatStatus.textContent='heatmap off';}const sx=c.width/(B.x1-B.x0),sz=c.height/(B.z1-B.z0);if(showTrails){let pts=0;for(let team=0;team<2;team++){g.strokeStyle=team===1?'rgba(255,107,107,.55)':'rgba(110,168,255,.55)';g.lineWidth=2;for(let slot=0;slot<12;slot++){g.beginPath();let started=false;for(let k=0;k<=i;k++){const row=frames[k]&&frames[k].players||[];const q=row[slot];if(!q||q.team!==team){started=false;continue;}const tx=(q.x-B.x0)*sx,tz=(q.z-B.z0)*sz;if(!started){g.moveTo(tx,tz);started=true;}else g.lineTo(tx,tz);pts++;}if(started)g.stroke();}}c.dataset.trails=String(pts);}else{c.dataset.trails='0';}for(const p of f.players){const x=(p.x-B.x0)*sx,z=(p.z-B.z0)*sz;const col=p.team===1?'#ff6b6b':p.team===0?'#6ea8ff':'#5fd3a6';g.fillStyle='rgba(10,13,18,.85)';g.beginPath();g.arc(x,z,8.5,0,Math.PI*2);g.fill();g.fillStyle=col;g.beginPath();g.arc(x,z,6,0,Math.PI*2);g.fill();if(p.hp>=0){g.fillStyle='rgba(10,13,18,.85)';g.fillRect(x-9,z-16,18,6);g.fillStyle='#f2f0e9';g.fillRect(x-8,z-15,16,4);g.fillStyle=p.hp>0.5?'#5fd3a6':p.hp>0.25?'#f2b84b':'#ff6b6b';g.fillRect(x-8,z-15,16*Math.max(0,Math.min(1,p.hp)),4);}}clock.textContent=f.t.toFixed(1)+' s';frame.textContent='Frame '+(frames.length?i+1:0)+' / '+frames.length;scrub.value=i;scrub.setAttribute('aria-valuetext','Frame '+(frames.length?i+1:0)+' of '+frames.length+', '+f.t.toFixed(1)+' seconds');paintRoster(f);paintShare(f);paintEventButtons();paintDownButtons();paintBookmarkButton();paintEventList();}"
         << "window.__replaySpeedMs=()=>80/speed;"
         << "function tick(now){if(playing&&frames.length){if(now-last>80/speed){if(i>=frames.length-1){if(loop){i=0;last=now;}else{setPlaying(false);}}else{i+=1;last=now;}}requestAnimationFrame(tick);}draw();}"
         << "function stopAt(at){setPlaying(false);i=Math.max(0,Math.min(frames.length-1,at));draw();}"
         << "const swingJump=document.getElementById('swing-jump');if(swingJump)swingJump.onclick=()=>stopAt(Number(swingJump.dataset.frame));"
         << "const closestJump=document.getElementById('closest-jump');if(closestJump)closestJump.onclick=()=>stopAt(Number(closestJump.dataset.frame));"
         << "const moveJump=document.getElementById('move-jump');if(moveJump)moveJump.onclick=()=>stopAt(Number(moveJump.dataset.frame));"
         << "const dropJump=document.getElementById('drop-jump');if(dropJump)dropJump.onclick=()=>stopAt(Number(dropJump.dataset.frame));"
         << "const streakJump=document.getElementById('streak-jump');if(streakJump)streakJump.onclick=()=>stopAt(Number(streakJump.dataset.frame));"
         << "const gapJump=document.getElementById('gap-jump');if(gapJump)gapJump.onclick=()=>stopAt(Number(gapJump.dataset.frame));"
         << "const rhythmJump=document.getElementById('rhythm-jump');if(rhythmJump)rhythmJump.onclick=()=>stopAt(Number(rhythmJump.dataset.frame));"
         << "const burstJump=document.getElementById('burst-jump');if(burstJump)burstJump.onclick=()=>stopAt(Number(burstJump.dataset.frame));"
         << "const firstJump=document.getElementById('first-jump');if(firstJump)firstJump.onclick=()=>stopAt(Number(firstJump.dataset.frame));"
         << "const hsJump=document.getElementById('hitstreak-jump');if(hsJump)hsJump.onclick=()=>stopAt(Number(hsJump.dataset.frame));"
         << "document.querySelectorAll('.recap-jump').forEach((b)=>{b.onclick=()=>stopAt(Number(b.dataset.frame));});"
         << "play.onclick=()=>{if(!playing&&frames.length&&i>=frames.length-1)i=0;setPlaying(!playing);if(playing){last=performance.now();requestAnimationFrame(tick);}};"
         << "prev.onclick=()=>stopAt(i-1);next.onclick=()=>stopAt(i+1);if(prevEvent)prevEvent.onclick=()=>stepEvent(-1);if(nextEvent)nextEvent.onclick=()=>stepEvent(1);if(prevDown)prevDown.onclick=()=>stepDown(-1);if(nextDown)nextDown.onclick=()=>stepDown(1);if(speedSel)speedSel.onchange=()=>{speed=Number(speedSel.value)||1;document.documentElement.dataset.speed=String(speed);try{localStorage.setItem(speedKey,String(speed));}catch{}};if(rgbBtn)rgbBtn.onclick=()=>setAccent(accent==='rgb'?'amber':'rgb');"
         << "const loopBtn=document.getElementById('loop'),loopKey='cw-loop',speedKey='cw-speed';"
         << "function setLoop(next){loop=!!next;if(loopBtn)loopBtn.setAttribute('aria-pressed',String(loop));try{localStorage.setItem(loopKey,loop?'1':'0');}catch{}}"
         << "try{loop=localStorage.getItem(loopKey)==='1';}catch{loop=false;}if(loopBtn)loopBtn.setAttribute('aria-pressed',String(loop));"
         << "try{const savedSpeed=Number(localStorage.getItem(speedKey));if([0.5,1,2,4].includes(savedSpeed)){speed=savedSpeed;if(speedSel)speedSel.value=String(savedSpeed);document.documentElement.dataset.speed=String(savedSpeed);}}catch{}"
         << "const modeKey='cw-mode';"
         << "function setMode(next){const adv=next==='advanced';document.documentElement.dataset.mode=adv?'advanced':'simple';const s=document.getElementById('mode-simple'),a=document.getElementById('mode-advanced');if(s)s.setAttribute('aria-pressed',String(!adv));if(a)a.setAttribute('aria-pressed',String(adv));try{localStorage.setItem(modeKey,adv?'advanced':'simple');}catch{}}"
         << "try{setMode(localStorage.getItem(modeKey)==='advanced'?'advanced':'simple');}catch{setMode('simple');}"
         << "const modeSimple=document.getElementById('mode-simple'),modeAdvanced=document.getElementById('mode-advanced');if(modeSimple)modeSimple.onclick=()=>setMode('simple');if(modeAdvanced)modeAdvanced.onclick=()=>setMode('advanced');"
         << "if(loopBtn)loopBtn.onclick=()=>setLoop(!loop);"
         << "const trailsBtn=document.getElementById('trails');if(trailsBtn)trailsBtn.onclick=()=>{showTrails=!showTrails;trailsBtn.setAttribute('aria-pressed',String(showTrails));draw();};"
         << "if(heatBtn)heatBtn.onclick=()=>{showHeat=!showHeat;heatBtn.setAttribute('aria-pressed',String(showHeat));draw();};"
         << "const exportBtn=document.getElementById('export'),exportStatus=document.getElementById('export-status');"
         << "const csvBtn=document.getElementById('csv'),csvStatus=document.getElementById('csv-status');"
         << "function csvCell(v){let s=String(v);if(s.indexOf(',')>=0||s.indexOf('\"')>=0||s.indexOf('\\n')>=0)return '\"'+s.replace(/\"/g,'\"\"')+'\"';return s;}"
         << "function csvText(){const lines=['frame,time_s,player,team,slot,x,z,hp'];for(let k=0;k<frames.length;k++){const f=frames[k]||{t:0,players:[]};const slots={};for(const p of (f.players||[])){const team=Number(p.team);const key=String(team);slots[key]=(slots[key]||0)+1;const side=team===1?'red':team===0?'blue':'other';lines.push([k+1,Number((f.t||0).toFixed(2)),side+' '+slots[key],team,slots[key],Number((p.x||0).toFixed(2)),Number((p.z||0).toFixed(2)),typeof p.hp==='number'?p.hp:-1].map(csvCell).join(','));}}return lines.join('\\n')+'\\n';}"
         << "function exportCsv(){const text=csvText();const name='combat-wraith-replay-'+frames.length+'-frames.csv';const rows=Math.max(0,text.split('\\n').length-2);let ok=false;try{const blob=new Blob([text],{type:'text/csv'});const url=URL.createObjectURL(blob);const a=document.createElement('a');a.href=url;a.download=name;a.style.display='none';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);ok=true;}catch{ok=false;}if(csvBtn)csvBtn.dataset.csv=name;if(csvStatus){csvStatus.dataset.saved=String(ok);csvStatus.textContent=ok?'csv saved · '+rows+(rows===1?' row':' rows'):'csv export failed';}return ok;}"
         << "if(csvBtn)csvBtn.onclick=exportCsv;"
         << "function manifestText(){const cur=frames[i]||{t:0};const doc={app:'combat-wraith',version:buildVersion,frames:frames.length,duration_s:frames.length?Number(frames[frames.length-1].t.toFixed(2)):0,current:{frame:frames.length?i+1:0,t:Number((cur.t||0).toFixed(2))},bookmarks:bookmarks.map((n)=>({frame:n+1,t:Number(((frames[n]&&frames[n].t)||0).toFixed(2)),label:bookmarkLabel(n)})),events:events.map((e)=>({t:Number(e.t.toFixed(2)),team:e.team,type:e.type,text:e.text}))};return JSON.stringify(doc,null,2);}"
         << "function exportManifest(){const text=manifestText();const name='combat-wraith-replay-'+frames.length+'-frames.json';let ok=false;try{const blob=new Blob([text],{type:'application/json'});const url=URL.createObjectURL(blob);const a=document.createElement('a');a.href=url;a.download=name;a.style.display='none';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);ok=true;}catch{ok=false;}if(exportBtn)exportBtn.dataset.manifest=name;if(exportStatus){exportStatus.dataset.saved=String(ok);exportStatus.textContent=ok?'manifest saved · '+(bookmarks.length===1?'1 bookmark':bookmarks.length+' bookmarks'):text;}return ok;}"
         << "if(exportBtn)exportBtn.onclick=exportManifest;"
         << "const reportBtn=document.getElementById('report'),reportStatus=document.getElementById('report-status');"
         << "function escHtml(v){return String(v).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(new RegExp(String.fromCharCode(34),'g'),'&quot;').replace(/'/g,'&#39;');}"
         << "function reportSummary(){const lastFrame=frames[frames.length-1]||{t:0};let blueLost=0,redLost=0,blueDowns=0,redDowns=0,prevB=0,prevR=0,prevBA=0,prevRA=0;for(let k=0;k<frames.length;k++){const f=frames[k]||{t:0,players:[]};let b=0,r=0,ba=0,ra=0;for(const p of (f.players||[])){const hp=Number(p.hp);if(!(hp>0))continue;const team=Number(p.team);if(team===0){b+=hp;ba++;}else if(team===1){r+=hp;ra++;}}if(k>0){if(b<prevB)blueLost+=prevB-b;if(r<prevR)redLost+=prevR-r;if(ba<prevBA)blueDowns+=prevBA-ba;if(ra<prevRA)redDowns+=prevRA-ra;}prevB=b;prevR=r;prevBA=ba;prevRA=ra;}return {frames:frames.length,duration:frames.length?Number((lastFrame.t||0).toFixed(2)):0,events:events.length,bookmarks:bookmarks.length,blueLost:Number(blueLost.toFixed(2)),redLost:Number(redLost.toFixed(2)),blueDowns:blueDowns,redDowns:redDowns};}"
         << "function reportText(){const r=reportSummary();const rows=[['frames',r.frames],['duration',r.duration+' s'],['events',r.events],['bookmarks',r.bookmarks],['blue health lost',r.blueLost],['red health lost',r.redLost],['blue downs',r.blueDowns],['red downs',r.redDowns]];const ev=events.length?events.map(function(e){return '<tr><td>'+escHtml(Number(e.t).toFixed(2))+' s</td><td>'+escHtml(e.type)+'</td><td>'+escHtml(e.text)+'</td></tr>';}).join(''):'<tr><td colspan=3>no events recorded</td></tr>';const bm=bookmarks.length?bookmarks.map(function(n){return '<tr><td>'+escHtml(n+1)+'</td><td>'+escHtml((((frames[n]&&frames[n].t)||0)).toFixed(2))+' s</td><td>'+escHtml(bookmarkLabel(n)||'—')+'</td></tr>';}).join(''):'<tr><td colspan=3>no bookmarks saved</td></tr>';return `<!doctype html><html lang=en><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>combat-wraith replay report</title><style>body{margin:0;background:#0f1317;color:#e6edf3;font:14px/1.5 system-ui,sans-serif}main{max-width:820px;margin:0 auto;padding:28px 20px}h1{font-size:22px;margin:0 0 4px}h2{font-size:15px;margin:24px 0 8px}.meta{color:#93a1ad;margin:0 0 18px}table{width:100%;border-collapse:collapse;table-layout:fixed}th,td{text-align:left;padding:7px 8px;border-bottom:1px solid #26303a;overflow-wrap:anywhere}th{color:#93a1ad;font-weight:500}td:first-child{width:38%}.note{color:#93a1ad;font-size:12px}</style></head><body><main><h1>combat-wraith replay report</h1><p class=meta>v${escHtml(buildVersion)} · generated from the loaded trace</p><h2>summary</h2><table><tbody>${rows.map(function(x){return '<tr><td>'+escHtml(x[0])+'</td><td>'+escHtml(x[1])+'</td></tr>';}).join('')}</tbody></table><h2>events</h2><table><thead><tr><th>time</th><th>type</th><th>event</th></tr></thead><tbody>${ev}</tbody></table><h2>bookmarks</h2><table><thead><tr><th>frame</th><th>time</th><th>label</th></tr></thead><tbody>${bm}</tbody></table><p class=note>Team 0 is blue and team 1 is red. Health lost is the sum of drops between recorded frames; downs count living players that disappear on the next frame. The trace has no player ids.</p></main></body></html>`;}"
         << "function exportReport(){const text=reportText();const name='combat-wraith-replay-'+frames.length+'-frames-report.html';let ok=false;try{const blob=new Blob([text],{type:'text/html'});const url=URL.createObjectURL(blob);const a=document.createElement('a');a.href=url;a.download=name;a.style.display='none';document.body.appendChild(a);a.click();a.remove();setTimeout(function(){URL.revokeObjectURL(url);},1000);ok=true;}catch{ok=false;}if(reportBtn)reportBtn.dataset.report=name;if(reportStatus){reportStatus.dataset.saved=String(ok);reportStatus.textContent=ok?'report saved · '+frames.length+' frames':'report export failed';}return ok;}"
         << "if(reportBtn)reportBtn.onclick=exportReport;"
         << "const snapshotBtn=document.getElementById('snapshot'),snapshotStatus=document.getElementById('snapshot-status');"
         << "function exportSnapshot(){const frameNo=frames.length?i+1:0;const name='combat-wraith-replay-'+frames.length+'-frames-frame-'+frameNo+'.png';const finish=(ok)=>{if(snapshotBtn)snapshotBtn.dataset.snapshot=name;if(snapshotStatus){snapshotStatus.dataset.saved=String(ok);snapshotStatus.textContent=ok?'snapshot saved · frame '+frameNo:'snapshot export failed';}};try{draw();c.toBlob(function(blob){if(!blob){finish(false);return;}try{const url=URL.createObjectURL(blob);const a=document.createElement('a');a.href=url;a.download=name;a.style.display='none';document.body.appendChild(a);a.click();a.remove();setTimeout(function(){URL.revokeObjectURL(url);},1000);finish(true);}catch{finish(false);}},'image/png');}catch{finish(false);}}"
         << "if(snapshotBtn)snapshotBtn.onclick=exportSnapshot;"
         << "cells.onclick=()=>{showCells=!showCells;cells.setAttribute('aria-pressed',String(showCells));draw();};"
         << "scrub.oninput=()=>{setPlaying(false);i=+scrub.value;draw();};"
         << "if(share){share.onclick=async()=>{const f=frames[i]||{t:0,players:[]};const url=frameUrl(f);share.dataset.copied='true';let ok=false;try{if(navigator.clipboard&&navigator.clipboard.writeText){await navigator.clipboard.writeText(url);ok=true;}}catch{ok=false;}if(!ok){try{const ta=document.createElement('textarea');ta.value=url;ta.setAttribute('readonly','');ta.style.position='fixed';ta.style.opacity='0';document.body.appendChild(ta);ta.select();ok=document.execCommand('copy');ta.remove();}catch{ok=false;}}share.dataset.copied='true';shareStatus.dataset.url=url;shareStatus.dataset.keep='1';shareStatus.dataset.ok=String(ok);shareStatus.textContent=(ok?'link copied · ':'link: ')+(ok?f.t.toFixed(1)+' s':url);};}"
         << "const bookmarkBtn=document.getElementById('bookmark'),bookmarksRow=document.getElementById('bookmarks'),doctorBookmarks=document.getElementById('doctor-bookmarks');"
         << "const bookmarkKey='cw-bookmarks';let bookmarks=[];"
         << "try{const raw=localStorage.getItem(bookmarkKey);const list=raw?JSON.parse(raw):[];if(Array.isArray(list))bookmarks=list.filter((n)=>Number.isInteger(n)&&n>=0&&n<frames.length);}catch{bookmarks=[];}"
         << "const labelKey='cw-bookmark-labels';let bookmarkLabels={};"
         << "try{const raw=localStorage.getItem(labelKey);const obj=raw?JSON.parse(raw):{};if(obj&&typeof obj==='object'&&!Array.isArray(obj)){for(const k of Object.keys(obj)){const n=Number(k);if(Number.isInteger(n)&&n>=0&&n<frames.length&&typeof obj[k]==='string'){const v=obj[k].trim().slice(0,40);if(v)bookmarkLabels[n]=v;}}}}catch{bookmarkLabels={};}"
         << "function bookmarkLabel(n){return bookmarkLabels[n]||'';}"
         << "function saveBookmarkLabels(){try{localStorage.setItem(labelKey,JSON.stringify(bookmarkLabels));}catch{}}"
         << "function saveBookmarks(){try{localStorage.setItem(bookmarkKey,JSON.stringify(bookmarks));}catch{}}"
         << "function paintBookmarks(){if(!bookmarksRow)return;bookmarksRow.textContent='';bookmarksRow.dataset.count=String(bookmarks.length);if(!bookmarks.length){const p=document.createElement('span');p.className='bookmarks-empty';p.textContent='no bookmarks yet · press B to save this frame';bookmarksRow.appendChild(p);}else{for(const n of bookmarks){const f=frames[n]||{t:0};const label=bookmarkLabel(n);const wrap=document.createElement('span');wrap.className='bookmark';const jump=document.createElement('button');jump.type='button';jump.className='bookmark-jump';jump.dataset.frame=String(n);jump.dataset.label=label;jump.textContent=f.t.toFixed(1)+' s'+(label?' · '+label:'');jump.title='Jump to the bookmark at '+f.t.toFixed(1)+' s'+(label?' · '+label:'');jump.setAttribute('aria-label','Jump to bookmark at '+f.t.toFixed(1)+' seconds'+(label?' '+label:''));jump.onclick=()=>stopAt(n);const edit=document.createElement('button');edit.type='button';edit.className='bookmark-edit';edit.dataset.frame=String(n);edit.textContent=label?'edit':'label';edit.title='Edit the bookmark label';edit.setAttribute('aria-label','Edit bookmark label at '+f.t.toFixed(1)+' seconds');edit.onclick=()=>editBookmarkLabel(n);const rm=document.createElement('button');rm.type='button';rm.className='bookmark-remove';rm.dataset.frame=String(n);rm.textContent='×';rm.title='Remove the bookmark at '+f.t.toFixed(1)+' s';rm.setAttribute('aria-label','Remove bookmark at '+f.t.toFixed(1)+' seconds');rm.onclick=()=>{bookmarks=bookmarks.filter((m)=>m!==n);delete bookmarkLabels[n];saveBookmarkLabels();saveBookmarks();paintBookmarks();paintBookmarkButton();if(typeof buildEventList==='function')buildEventList();};wrap.appendChild(jump);wrap.appendChild(edit);wrap.appendChild(rm);bookmarksRow.appendChild(wrap);}}if(doctorBookmarks)doctorBookmarks.textContent=bookmarks.length+' saved';}"
         << "function editBookmarkLabel(n){if(!bookmarksRow)return;const f=frames[n]||{t:0};const chip=bookmarksRow.querySelector('.bookmark-edit[data-frame=\"'+n+'\"]');if(!chip)return;const wrap=chip.parentElement;wrap.textContent='';const input=document.createElement('input');input.type='text';input.className='bookmark-label-input';input.maxLength=40;input.value=bookmarkLabel(n);input.placeholder='label';input.setAttribute('aria-label','Bookmark label for '+f.t.toFixed(1)+' seconds');let done=false;const finish=(commit)=>{if(done)return;done=true;if(commit){const v=input.value.trim().slice(0,40);if(v)bookmarkLabels[n]=v;else delete bookmarkLabels[n];saveBookmarkLabels();}paintBookmarks();if(typeof buildEventList==='function')buildEventList();if(commit){const next=bookmarksRow.querySelector('.bookmark-jump[data-frame=\"'+n+'\"]');if(next)next.focus();}};input.onkeydown=(event)=>{if(event.key==='Enter'){event.preventDefault();finish(true);}else if(event.key==='Escape'){event.preventDefault();event.stopPropagation();finish(false);}};input.onblur=()=>finish(true);wrap.appendChild(input);input.focus();input.select();}"
         << "function paintBookmarkButton(){if(!bookmarkBtn)return;const on=bookmarks.includes(i);bookmarkBtn.setAttribute('aria-pressed',String(on));bookmarkBtn.disabled=!frames.length;}"
         << "function toggleBookmark(){if(!frames.length)return;if(bookmarks.includes(i)){bookmarks=bookmarks.filter((n)=>n!==i);delete bookmarkLabels[i];saveBookmarkLabels();}else bookmarks.push(i);bookmarks.sort((a,b)=>a-b);saveBookmarks();paintBookmarks();paintBookmarkButton();if(typeof buildEventList==='function')buildEventList();}"
         << "if(bookmarkBtn)bookmarkBtn.onclick=toggleBookmark;paintBookmarks();"
         << "const roster=document.getElementById('roster'),rosterRows=document.getElementById('roster-rows'),rosterCount=document.getElementById('roster-count'),doctorRoster=document.getElementById('doctor-roster');"
         << "function rosterNearest(players,self,live){let best=-1;for(const q of players){if(q===self||q.team===self.team||!live(q))continue;const dx=self.x-q.x,dz=self.z-q.z,d=Math.sqrt(dx*dx+dz*dz);if(best<0||d<best)best=d;}return best;}"
         << "function paintRoster(f){if(!rosterRows)return;rosterRows.textContent='';const players=(f&&f.players)||[];const live=(p)=>p.hp<0||p.hp>0.01;const slots={};let blue=0,red=0,rows=0;if(!players.length){const tr=document.createElement('tr');const td=document.createElement('td');td.colSpan=3;td.className='roster-empty';td.textContent='no players in this frame';tr.appendChild(td);rosterRows.appendChild(tr);}else{for(const p of players){const team=Number(p.team);const side=team===1?'red':team===0?'blue':'other';if(team===0)blue++;else if(team===1)red++;const key=String(team);slots[key]=(slots[key]||0)+1;const slot=slots[key];const alive=live(p);const enemy=alive?rosterNearest(players,p,live):-1;const hp=typeof p.hp==='number'?p.hp:-1;const tr=document.createElement('tr');tr.dataset.team=String(team);tr.dataset.slot=String(slot);tr.dataset.hp=hp<0?'-1':String(Math.round(hp*10)/10);tr.dataset.nearest=enemy<0?'-1':enemy.toFixed(1);const name=document.createElement('td');name.textContent=side+' '+slot;const health=document.createElement('td');health.textContent=hp<0?'unknown':String(Math.round(hp*10)/10);const near=document.createElement('td');near.textContent=enemy<0?'none':enemy.toFixed(1)+' units';tr.appendChild(name);tr.appendChild(health);tr.appendChild(near);rosterRows.appendChild(tr);rows++;}}if(roster){roster.dataset.rows=String(rows);roster.dataset.blue=String(blue);roster.dataset.red=String(red);}if(rosterCount)rosterCount.textContent=rows?(rows===1?'1 player':rows+' players'):'no players';if(doctorRoster)doctorRoster.textContent=rows+' rows at frame '+(frames.length?i+1:0);}"
         << "const eventList=document.getElementById('event-list'),eventRows=document.getElementById('event-rows'),eventsCount=document.getElementById('events-count'),doctorEvents=document.getElementById('doctor-events');"
         << "const eventFilterKey='cw-event-filter',filterOrder=['all','hits','downs','bookmarks','other'];let eventFilter='all';"
         << "const filterMatch={all:()=>true,hits:(e)=>e.type==='hit',downs:(e)=>e.type==='down'||e.type==='wipe',bookmarks:(e)=>e.type==='bookmark',other:(e)=>!['hit','down','wipe','bookmark'].includes(e.type)};"
         << "const filterBtns={all:document.getElementById('ev-filter-all'),hits:document.getElementById('ev-filter-hits'),downs:document.getElementById('ev-filter-downs'),bookmarks:document.getElementById('ev-filter-bookmarks'),other:document.getElementById('ev-filter-other')};"
         << "const filterCounts={all:document.getElementById('ev-count-all'),hits:document.getElementById('ev-count-hits'),downs:document.getElementById('ev-count-downs'),bookmarks:document.getElementById('ev-count-bookmarks'),other:document.getElementById('ev-count-other')};"
         << "try{const saved=localStorage.getItem(eventFilterKey);if(filterOrder.includes(saved))eventFilter=saved;}catch{}"
         << "const searchInput=document.getElementById('event-search'),searchClear=document.getElementById('event-search-clear'),eventsCopy=document.getElementById('events-copy'),eventsCopyStatus=document.getElementById('events-copy-status');let eventQuery='';"
         << "function eventMatchesQuery(row,query){if(!query)return true;return String(row.textContent||'').toLowerCase().includes(query);}"
         << "function paintEventsSummary(rows){const box=document.getElementById('events-summary');if(!box)return;let hits=0,downs=0,blue=0,red=0,first=-1,last=-1;for(const row of rows){if(row.hidden)continue;const t=row.dataset.event;const team=row.dataset.team;if(t==='hit'){hits++;}else if(t==='down'||t==='wipe'){downs++;}if(team==='0')blue++;else if(team==='1')red++;const at=parseFloat((row.querySelector('.ev-when')||{}).textContent||'');if(!isNaN(at)){if(first<0)first=at;last=at;}}const shown=hits+downs+rows.filter((r)=>!r.hidden&&!(r.dataset.event==='hit'||r.dataset.event==='down'||r.dataset.event==='wipe')).length;box.dataset.shown=String(shown);box.dataset.hits=String(hits);box.dataset.downs=String(downs);box.textContent='';const chip=(k,v)=>{const li=document.createElement('li');li.dataset.k=k;li.appendChild(document.createTextNode(k));const b=document.createElement('b');b.textContent=String(v);li.appendChild(b);box.appendChild(li);};if(!shown){const li=document.createElement('li');li.className='events-summary-empty';li.textContent='no shown events';box.appendChild(li);return;}chip('shown',shown);chip('hits',hits);chip('downs',downs);if(blue||red){chip('blue',blue);chip('red',red);}if(first>=0)chip('span',first.toFixed(1)+'–'+last.toFixed(1)+' s');}"
         << "function paintEventList(){if(!eventRows)return;let shown=0;const query=eventQuery.trim().toLowerCase();const rows=[...eventRows.querySelectorAll('.event-row')];const counts={all:0,hits:0,downs:0,bookmarks:0,other:0};for(const row of rows){const meta={type:row.dataset.event};for(const k of filterOrder){if(filterMatch[k](meta))counts[k]++;}const on=filterMatch[eventFilter](meta)&&eventMatchesQuery(row,query);row.hidden=!on;if(on)shown++;row.setAttribute('aria-current',String(Number(row.dataset.frame)===i));}if(eventList){eventList.dataset.filter=eventFilter;eventList.dataset.shown=String(shown);eventList.dataset.bookmarks=String(counts.bookmarks);eventList.dataset.query=eventQuery.trim();}if(eventsCount)eventsCount.textContent=shown+' of '+rows.length;if(doctorEvents)doctorEvents.textContent=rows.length+' listed · '+shown+' shown';for(const k of filterOrder){if(filterBtns[k])filterBtns[k].setAttribute('aria-pressed',String(k===eventFilter));if(filterCounts[k])filterCounts[k].textContent=String(counts[k]);}if(eventsCopy)eventsCopy.disabled=shown===0;if(eventsCsv)eventsCsv.disabled=shown===0;if(searchClear)searchClear.disabled=!eventQuery.trim();const empty=document.getElementById('events-empty');if(empty){empty.hidden=shown>0;if(shown===0)empty.textContent=rows.length===0?'no events in this trace':(query?'no events match \"'+eventQuery.trim()+'\"':(eventFilter==='bookmarks'?'no bookmarks yet · press B to save this frame':(eventFilter==='other'?'no other events in this trace':'no matching events')));}paintEventsSummary(rows);}"
         << "async function copyShownEvents(){if(!eventRows)return false;const rows=[...eventRows.querySelectorAll('.event-row')].filter((row)=>!row.hidden);if(!rows.length){if(eventsCopyStatus){eventsCopyStatus.dataset.ok='false';eventsCopyStatus.textContent='no shown events to copy';}return false;}const lines=rows.map((row)=>{const when=row.querySelector('.ev-when'),kind=row.querySelector('.ev-type');const t=(when?when.textContent:'').replace(/ s$/,'');return t+'\\t'+row.dataset.event+'\\t'+(kind?kind.textContent:'');});const text=lines.join('\\n');let ok=false;try{if(navigator.clipboard&&navigator.clipboard.writeText){await navigator.clipboard.writeText(text);ok=true;}}catch{ok=false;}if(!ok){try{const ta=document.createElement('textarea');ta.value=text;ta.setAttribute('readonly','');ta.style.position='fixed';ta.style.opacity='0';document.body.appendChild(ta);ta.select();ok=document.execCommand('copy');ta.remove();}catch{ok=false;}}if(eventsCopy){eventsCopy.dataset.copied=String(ok);eventsCopy.dataset.rows=String(rows.length);}if(eventsCopyStatus){eventsCopyStatus.dataset.ok=String(ok);eventsCopyStatus.textContent=ok?'events copied · '+rows.length+(rows.length===1?' event':' events'):'copy failed';}return ok;}"
         << "if(eventsCopy)eventsCopy.onclick=copyShownEvents;"
         << "const eventsCsv=document.getElementById('events-csv'),eventsCsvStatus=document.getElementById('events-csv-status');function shownEventRows(){return eventRows?[...eventRows.querySelectorAll('.event-row')].filter((row)=>!row.hidden):[];}function eventsCsvCell(v){let s=String(v==null?'':v);if(s.indexOf(',')>=0||s.indexOf('\"')>=0||s.indexOf('\\n')>=0)return '\"'+s.replace(/\"/g,'\"\"')+'\"';return s;}function eventsCsvText(){const lines=['time_s,type,label,frame,team'];for(const row of shownEventRows()){const when=row.querySelector('.ev-when'),kind=row.querySelector('.ev-type');const t=(when?when.textContent:'').replace(/ s$/,'');lines.push([t,row.dataset.event,(kind?kind.textContent:''),Number(row.dataset.frame)+1,row.dataset.team||''].map(eventsCsvCell).join(','));}return lines.join('\\n')+'\\n';}function downloadShownEvents(){if(!eventRows)return false;const rows=shownEventRows();if(!rows.length){if(eventsCsvStatus){eventsCsvStatus.dataset.ok='false';eventsCsvStatus.textContent='no shown events to download';}return false;}const text=eventsCsvText();const name='combat-wraith-replay-'+frames.length+'-frames-events.csv';let ok=false;try{const blob=new Blob([text],{type:'text/csv'});const url=URL.createObjectURL(blob);const a=document.createElement('a');a.href=url;a.download=name;a.style.display='none';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);ok=true;}catch{ok=false;}if(eventsCsv){eventsCsv.dataset.saved=String(ok);eventsCsv.dataset.rows=String(rows.length);}if(eventsCsvStatus){eventsCsvStatus.dataset.ok=String(ok);eventsCsvStatus.textContent=ok?'events csv saved · '+rows.length+(rows.length===1?' event':' events'):'download failed';}return ok;}if(eventsCsv)eventsCsv.onclick=downloadShownEvents;"
         << "if(searchInput){searchInput.oninput=()=>{eventQuery=searchInput.value||'';paintEventList();};searchInput.addEventListener('keydown',(event)=>{if(event.key==='Escape'){event.preventDefault();eventQuery='';searchInput.value='';paintEventList();}});}"
         << "if(searchClear)searchClear.onclick=()=>{eventQuery='';if(searchInput){searchInput.value='';searchInput.focus();}paintEventList();};"
         << "function buildEventList(){if(!eventRows)return;eventRows.textContent='';const addRow=(frame,type,label,time,team)=>{const b=document.createElement('button');b.type='button';b.className='event-row '+type;b.dataset.event=type;b.dataset.frame=String(frame);if(type==='bookmark')b.dataset.bookmark='1';else b.dataset.team=String(team);const when=document.createElement('span');when.className='ev-when';when.textContent=time.toFixed(1)+' s';const kind=document.createElement('span');kind.className='ev-type';kind.textContent=label;b.appendChild(when);b.appendChild(kind);b.title='Jump to '+label+' at '+time.toFixed(1)+' s';b.setAttribute('aria-label','Jump to '+label+' at '+time.toFixed(1)+' seconds');b.onclick=()=>stopAt(frame);eventRows.appendChild(b);};for(const e of events)addRow(e.frame,e.type,e.text,e.t,e.team);for(const n of bookmarks){const f=frames[n]||{t:0};const lbl=bookmarkLabel(n);addRow(n,'bookmark',lbl?'bookmark · '+lbl:'bookmark',f.t,-1);}const p=document.createElement('p');p.className='events-empty';p.id='events-empty';p.hidden=true;eventRows.appendChild(p);paintEventList();}"
         << "function setEventFilter(k){if(!filterMatch[k])return;eventFilter=k;try{localStorage.setItem(eventFilterKey,eventFilter);}catch{}paintEventList();}"
         << "function cycleEventFilter(){setEventFilter(filterOrder[(filterOrder.indexOf(eventFilter)+1)%filterOrder.length]);}"
         << "for(const k of filterOrder){if(filterBtns[k])filterBtns[k].onclick=()=>setEventFilter(k);}buildEventList();"
         << "const themesHelp=document.getElementById('themes-help'),themesOpen=document.getElementById('themes-open'),themesClose=document.getElementById('themes-close');"
         << "const accentKey='cw-accent',accentNames=['carbon','amber','lime','sky','rose','rgb'];let accent='rgb';"
         << "const accentBtns={};for(const n of accentNames){accentBtns[n]=document.getElementById('accent-'+n);}"
         << "function paintAccent(){const root=document.documentElement;root.dataset.accent=accent;if(accent==='rgb')root.dataset.rgb='1';else delete root.dataset.rgb;if(rgbBtn)rgbBtn.setAttribute('aria-pressed',String(accent==='rgb'));for(const n of accentNames){if(accentBtns[n])accentBtns[n].setAttribute('aria-pressed',String(n===accent));}try{localStorage.setItem(accentKey,accent);}catch{}}"
         << "function setAccent(name){if(!accentNames.includes(name))return;accent=name;paintAccent();}"
         << "try{const savedAccent=localStorage.getItem(accentKey);if(accentNames.includes(savedAccent))accent=savedAccent;}catch{}paintAccent();"
         << "for(const n of accentNames){if(accentBtns[n])accentBtns[n].onclick=()=>setAccent(n);}"
         << "function openThemes(){if(!themesHelp)return;themesHelp.hidden=false;if(themesOpen)themesOpen.setAttribute('aria-expanded','true');if(themesClose)themesClose.focus();}"
         << "function closeThemes(){if(!themesHelp||themesHelp.hidden)return;themesHelp.hidden=true;if(themesOpen){themesOpen.setAttribute('aria-expanded','false');themesOpen.focus();}}"
         << "if(themesOpen)themesOpen.onclick=openThemes;if(themesClose)themesClose.onclick=closeThemes;if(themesHelp)themesHelp.addEventListener('click',(event)=>{if(event.target===themesHelp)closeThemes();});"
         << "const keysHelp=document.getElementById('keys-help'),keysOpen=document.getElementById('keys-open'),keysClose=document.getElementById('keys-close');"
         << "function openKeys(){if(!keysHelp)return;keysHelp.hidden=false;if(keysOpen)keysOpen.setAttribute('aria-expanded','true');if(keysClose)keysClose.focus();}"
         << "function closeKeys(){if(!keysHelp||keysHelp.hidden)return;keysHelp.hidden=true;if(keysOpen){keysOpen.setAttribute('aria-expanded','false');keysOpen.focus();}}"
         << "function toggleKeys(){if(!keysHelp)return;if(keysHelp.hidden)openKeys();else closeKeys();}"
         << "if(keysOpen)keysOpen.onclick=openKeys;if(keysClose)keysClose.onclick=closeKeys;if(keysHelp)keysHelp.addEventListener('click',(event)=>{if(event.target===keysHelp)closeKeys();});"
         << "document.addEventListener('keydown',(event)=>{if(event.key==='Escape'){if(keysHelp&&!keysHelp.hidden){event.preventDefault();closeKeys();return;}if(themesHelp&&!themesHelp.hidden){event.preventDefault();closeThemes();}return;}const tag=(event.target.tagName||'').toLowerCase();if(['input','select','textarea'].includes(tag))return;if(event.key==='?'){event.preventDefault();toggleKeys();}else if((event.key==='b'||event.key==='B')&&(!keysHelp||keysHelp.hidden)){event.preventDefault();toggleBookmark();}else if((event.key==='l'||event.key==='L')&&(!keysHelp||keysHelp.hidden)){event.preventDefault();setLoop(!loop);}});"
         << "document.addEventListener('keydown',(event)=>{const tag=(event.target.tagName||'').toLowerCase();if(['button','input','select','textarea','summary'].includes(tag))return;if(event.key==='m'||event.key==='M'){event.preventDefault();cells.click();}else if(event.key==='h'||event.key==='H'){event.preventDefault();if(heatBtn)heatBtn.click();}else if(event.key==='ArrowLeft'){event.preventDefault();stopAt(i-1);}else if(event.key==='ArrowRight'){event.preventDefault();stopAt(i+1);}else if(event.key==='Home'){event.preventDefault();stopAt(0);}else if(event.key==='End'){event.preventDefault();stopAt(frames.length-1);}else if(event.key==='['){event.preventDefault();stepEvent(-1);}else if(event.key===']'){event.preventDefault();stepEvent(1);}else if(event.key==='c'||event.key==='C'){event.preventDefault();if(rgbBtn)rgbBtn.click();}else if(event.key==='s'||event.key==='S'){event.preventDefault();if(share)share.click();}else if(event.key==='e'||event.key==='E'){event.preventDefault();cycleEventFilter();}else if(event.key==='t'||event.key==='T'){event.preventDefault();if(trailsBtn)trailsBtn.click();}else if(event.key==='x'||event.key==='X'){event.preventDefault();exportManifest();}else if(event.key==='v'||event.key==='V'){event.preventDefault();exportCsv();}else if(event.key==='r'||event.key==='R'){event.preventDefault();exportReport();}else if(event.key==='p'||event.key==='P'){event.preventDefault();exportSnapshot();}else if(event.key==='/'){event.preventDefault();if(searchInput){searchInput.focus();searchInput.select();}}else if(event.key===','){event.preventDefault();stepDown(-1);}else if(event.key==='.'){event.preventDefault();stepDown(1);}else if(event.key===' '){ event.preventDefault();play.click();}});"
         << "const timeline=document.getElementById('timeline'),span=Math.max(0.001,frames.length?frames[frames.length-1].t:0);for(const e of events){const b=document.createElement('button');b.type='button';b.className='event '+e.type;b.dataset.event=e.type;b.dataset.frame=e.frame;b.style.left='clamp(6px,'+Math.max(0,Math.min(100,e.t/span*100))+'%,calc(100% - 6px))';b.title=e.text+' at '+e.t.toFixed(1)+' s';b.setAttribute('aria-label',e.text+' at '+e.t.toFixed(1)+' seconds');b.onclick=()=>stopAt(e.frame);timeline.appendChild(b);}"
         << "const marks=document.getElementById('marks');for(let n=0;n<frames.length;n++){if(frames.length>12&&n%Math.ceil(frames.length/12)!==0)continue;const m=document.createElement('button');m.type='button';m.className='mark';m.dataset.frame=n;m.textContent=frames[n].t.toFixed(1)+' s';m.setAttribute('aria-label','Jump to '+frames[n].t.toFixed(1)+' seconds');m.onclick=()=>stopAt(n);marks.appendChild(m);}"
         << "const doctor=document.getElementById('doctor'),doctorLatest=document.getElementById('doctor-latest'),doctorError=document.getElementById('doctor-error'),doctorCause=document.getElementById('doctor-cause'),doctorRetry=document.getElementById('doctor-retry');"
         << "const buildVersion='" << WRAITH_VERSION << "';"
         << "function versionParts(value){return String(value||'').replace(/^v/,'').split('.').map((n)=>parseInt(n,10)||0);}"
         << "function isNewer(remote,local){const a=versionParts(remote),b=versionParts(local);for(let n=0;n<Math.max(a.length,b.length);n++){if((a[n]||0)!==(b[n]||0))return (a[n]||0)>(b[n]||0);}return false;}"
         << "async function checkLatest(){doctor.setAttribute('aria-busy','true');doctorRetry.hidden=true;doctorLatest.textContent='checking...';const control=typeof AbortController==='function'?new AbortController():null;const timer=setTimeout(()=>{if(control)control.abort();},4000);try{const r=await fetch('https://api.github.com/repos/ezurinho/combat-wraith/releases/latest',{headers:{Accept:'application/vnd.github+json'},signal:control?control.signal:undefined});if(!r.ok)throw new Error('GitHub returned '+r.status);const d=await r.json();const tag=String(d.tag_name||'unknown');doctorLatest.textContent=tag+(isNewer(tag,buildVersion)?' · newer release':' · up to date');}catch(e){doctorLatest.textContent='check failed';doctorCause.textContent='Cause: '+(e.name==='AbortError'?'release check timed out':e.message);doctorRetry.hidden=false;}finally{clearTimeout(timer);doctor.setAttribute('aria-busy','false');}}"
         << "doctorRetry.onclick=()=>checkLatest();"
         << "document.getElementById('doctor-open').onclick=()=>{doctor.hidden=false;document.getElementById('doctor-open').setAttribute('aria-expanded','true');checkLatest();};document.getElementById('doctor-close').onclick=()=>{doctor.hidden=true;document.getElementById('doctor-open').setAttribute('aria-expanded','false');document.getElementById('doctor-open').focus();};"
         << "window.addEventListener('error',(e)=>{doctorError.textContent=e.message||'page error';doctorCause.textContent='Cause: '+e.message;});"
         << "const drillPlan=document.getElementById('drill-plan'),drillHead=document.getElementById('drill-head'),drillSens=document.getElementById('drill-sens'),drillFov=document.getElementById('drill-fov'),drillCopy=document.getElementById('drill-copy'),drillStatus=document.getElementById('drill-status'),doctorDrill=document.getElementById('doctor-drill');"
         << "let aimProfile={sens:30,fov:90};"
         << "function clampNum(value,min,max,fallback){const n=Number(value);return Number.isFinite(n)?Math.max(min,Math.min(max,Math.round(n))):fallback;}"
         << "function drillCount(){return drillPlan?Number(drillPlan.dataset.drills||0):0;}"
         << "function paintProfile(){if(!drillPlan)return;const count=drillCount();const word=count===1?'drill':'drills';drillPlan.dataset.sens=String(aimProfile.sens);drillPlan.dataset.fov=String(aimProfile.fov);if(drillHead)drillHead.textContent=count+' '+word+' · sens '+aimProfile.sens+' · fov '+aimProfile.fov;if(drillSens)drillSens.value=String(aimProfile.sens);if(drillFov)drillFov.value=String(aimProfile.fov);if(doctorDrill)doctorDrill.textContent=count>0?'ready: '+count+' '+word+' · sens '+aimProfile.sens+' · fov '+aimProfile.fov:'missing: no drills';}"
         << "function loadProfile(){let saved=null;try{saved=JSON.parse(localStorage.getItem('cw-aim-profile')||'null');}catch{}if(saved&&typeof saved==='object'){aimProfile.sens=clampNum(saved.sens,1,100,30);aimProfile.fov=clampNum(saved.fov,60,120,90);}paintProfile();}"
         << "function saveProfile(){try{localStorage.setItem('cw-aim-profile',JSON.stringify(aimProfile));}catch{}paintProfile();}"
         << "if(drillSens){drillSens.oninput=()=>{aimProfile.sens=clampNum(drillSens.value,1,100,aimProfile.sens);saveProfile();};drillSens.onchange=()=>{aimProfile.sens=clampNum(drillSens.value,1,100,aimProfile.sens);saveProfile();};}"
         << "if(drillFov){drillFov.oninput=()=>{aimProfile.fov=clampNum(drillFov.value,60,120,aimProfile.fov);saveProfile();};drillFov.onchange=()=>{aimProfile.fov=clampNum(drillFov.value,60,120,aimProfile.fov);saveProfile();};}"
         << "loadProfile();document.querySelectorAll('.drill-jump').forEach((b)=>{b.onclick=()=>stopAt(Number(b.dataset.frame));});"
         << "function drillPlanText(){const lines=['Combat Wraith drill plan','sensitivity '+aimProfile.sens+' · fov '+aimProfile.fov];const items=[...document.querySelectorAll('#drill-plan .drill-item')];if(!items.length)lines.push('no drill plan yet');for(const item of items){const title=item.querySelector('b')?item.querySelector('b').textContent:'';const duration=item.querySelector('.drill-top span')?item.querySelector('.drill-top span').textContent:'';const why=item.querySelector('.drill-why')?item.querySelector('.drill-why').textContent:'';const frame=Number(item.dataset.frame);const jump=Number.isFinite(frame)&&frame>=0?' · jump frame '+(frame+1):'';lines.push('- '+title+' ('+duration+')'+jump+': '+why);}return lines.join('\\n');}"
         << "async function copyDrillPlan(){if(!drillCopy)return false;const text=drillPlanText();const count=drillCount();let ok=false;try{if(navigator.clipboard&&navigator.clipboard.writeText){await navigator.clipboard.writeText(text);ok=true;}}catch{ok=false;}if(!ok){try{const ta=document.createElement('textarea');ta.value=text;ta.setAttribute('readonly','');ta.style.position='fixed';ta.style.opacity='0';document.body.appendChild(ta);ta.select();ok=document.execCommand('copy');ta.remove();}catch{ok=false;}}drillCopy.dataset.copied=String(ok);drillCopy.dataset.drills=String(count);if(drillStatus){drillStatus.dataset.ok=String(ok);drillStatus.textContent=ok?'plan copied · '+count+' '+(count===1?'drill':'drills'):'copy failed';}return ok;}"
         << "if(drillCopy)drillCopy.onclick=copyDrillPlan;"
         << "const startT=Number(new URLSearchParams(location.search).get('t'));"
         << "if(Number.isFinite(startT)&&frames.length){let at=0;for(let k=1;k<frames.length;k++){if(Math.abs(frames[k].t-startT)<Math.abs(frames[at].t-startT))at=k;}i=Math.max(0,Math.min(frames.length-1,at));}"
         << "draw();"
         << "</script></main></body></html>\n";
    return html.str();
}

} // namespace app
