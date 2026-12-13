#include "replay.hpp"
#include "fileio.hpp"

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <vector>

namespace app {

namespace {

std::string escapeHtml(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&#39;"; break;
        default: out += c;
        }
    }
    return out;
}

std::string hpText(double value)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << std::max(0.0, value);
    std::string text = out.str();
    if (text.size() > 2 && text.compare(text.size() - 2, 2, ".0") == 0) {
        text.resize(text.size() - 2);
    }
    return text;
}

std::string escapeScript(std::string text)
{
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '<' && i + 1 < text.size() && text[i + 1] == '/') {
            out += "<\\/";
            ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}

// A trace is a file a user can edit or an older build can write. `value()`
// only falls back when the key is missing: a key that holds a string or null
// throws a type error. Read every field through these checks instead, so one
// bad field costs that field and not the whole page.
double numberOr(const nlohmann::json& object, const char* key, double fallback)
{
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return fallback;
    return it->get<double>();
}

// A trace is a file a person can edit. One huge or negative timestamp used to
// make the damage strip allocate one bar per second: a hand-edited 1e9 meant
// gigabytes before the page was written. Six hours is longer than any match,
// and the strip keeps at most two hours of one-second bars.
constexpr double kMaxTraceSeconds = 6.0 * 3600.0;
constexpr size_t kMaxDpsBins = 7200;

double timeOr(const nlohmann::json& object, const char* key, double fallback)
{
    const double value = numberOr(object, key, fallback);
    if (!std::isfinite(value)) return fallback;
    return std::max(0.0, std::min(kMaxTraceSeconds, value));
}

std::string stringOr(const nlohmann::json& object, const char* key, const std::string& fallback)
{
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return fallback;
    return it->get<std::string>();
}

} // namespace

std::string replayHtml(const nlohmann::json& trace)
{
    nlohmann::json frames = nlohmann::json::array();
    if (trace.contains("frames") && trace["frames"].is_array()) {
        for (const auto& f : trace["frames"]) {
            if (!f.is_object()) continue;
            nlohmann::json row;
            row["t"] = timeOr(f, "t", 0.0);
            row["players"] = nlohmann::json::array();
            if (f.contains("players") && f["players"].is_array()) {
                for (const auto& p : f["players"]) {
                    if (!p.is_object()) continue;
                    const nlohmann::json* pos = nullptr;
                    if (p.contains("head") && p["head"].is_array() && p["head"].size() == 3) pos = &p["head"];
                    else if (p.contains("body") && p["body"].is_array() && p["body"].size() == 3) pos = &p["body"];
                    if (!pos || !(*pos)[0].is_number() || !(*pos)[2].is_number()) continue;
                    row["players"].push_back({
                        { "x", (*pos)[0] }, { "z", (*pos)[2] },
                        { "team", static_cast<int>(numberOr(p, "team", 0.0)) },
                        { "hp", numberOr(p, "health", -1.0) }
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
            if (static_cast<int>(numberOr(p, "team", 0.0)) != team) continue;
            const double hp = numberOr(p, "hp", -1.0);
            if (hp < 0.0) continue;
            out.present += 1;
            out.total += hp;
            if (hp > 0.01) out.alive += 1;
        }
        return out;
    };
    TeamStats first[2];
    double hitBase[2] = { 0.0, 0.0 };
    if (!frames.empty()) {
        first[0] = teamStats(frames[0], 0);
        first[1] = teamStats(frames[0], 1);
        hitBase[0] = first[0].total;
        hitBase[1] = first[1].total;
    }
    for (size_t k = 1; k < frames.size(); ++k) {
        const double at = timeOr(frames[k], "t", 0.0);
        for (int team = 0; team < 2; ++team) {
            const TeamStats now = teamStats(frames[k], team);
            const TeamStats prev = teamStats(frames[k - 1], team);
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
    // Time with a man advantage: while both teams are present, count the
    // seconds where one side has more players alive. The trace has no kills or
    // economy, so this is the honest space-control signal it can support.
    double advantage[2] = { 0.0, 0.0 };
    int advantageSamples = 0;
    for (size_t k = 1; k < frames.size(); ++k) {
        const TeamStats before[2] = { teamStats(frames[k - 1], 0), teamStats(frames[k - 1], 1) };
        const TeamStats after[2] = { teamStats(frames[k], 0), teamStats(frames[k], 1) };
        if (before[0].present == 0 || before[1].present == 0
            || after[0].present == 0 || after[1].present == 0) continue;
        const double previous = timeOr(frames[k - 1], "t", 0.0);
        const double now = timeOr(frames[k], "t", 0.0);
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
    if (!frames.empty()) {
        const TeamStats open[2] = { teamStats(frames[0], 0), teamStats(frames[0], 1) };
        const double base[2] = { open[0].total, open[1].total };
        if (base[0] > 0.0 && base[1] > 0.0) {
            for (const auto& frame : frames) {
                const TeamStats now[2] = { teamStats(frame, 0), teamStats(frame, 1) };
                if (now[0].present == 0 || now[1].present == 0) continue;
                const double at = timeOr(frame, "t", 0.0);
                for (int team = 0; team < 2; ++team) {
                    const int pct = static_cast<int>(std::round(std::max(0.0, std::min(100.0,
                        (now[team].total / base[team]) * 100.0))));
                    if (lowPct[team] < 0 || pct < lowPct[team]) {
                        lowPct[team] = pct;
                        lowAt[team] = at;
                    }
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
    // Damage per second: each pair of frames adds the health both teams lost
    // in that second. The strip is a plain histogram, not a moving average.
    std::vector<double> dpsBins;
    double taken[2] = { 0.0, 0.0 };
    if (!frames.empty()) {
        const double lastAt = timeOr(frames.back(), "t", 0.0);
        // The last second of a trace is the second the last frame belongs to,
        // not the next one: `ceil` always added an empty bar at the right edge
        // of a trace that ended mid-second, and the bucket count said so too.
        const size_t bins = std::min(kMaxDpsBins,
            static_cast<size_t>(std::max(0.0, std::floor(lastAt))) + 1);
        dpsBins.assign(std::max<size_t>(1, bins), 0.0);
        for (size_t k = 1; k < frames.size(); ++k) {
            const double at = timeOr(frames[k], "t", 0.0);
            const size_t bin = std::min(dpsBins.size() - 1,
                static_cast<size_t>(std::max(0.0, std::floor(at))));
            double damage = 0.0;
            for (int team = 0; team < 2; ++team) {
                const TeamStats now = teamStats(frames[k], team);
                const TeamStats prev = teamStats(frames[k - 1], team);
                if (now.present == 0 || prev.present == 0) continue;
                if (prev.total > now.total) {
                    const double lost = prev.total - now.total;
                    damage += lost;
                    taken[team] += lost;
                    if (firstHit[team] < 0.0) firstHit[team] = at;
                }
            }
            dpsBins[bin] += damage;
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
        const TeamStats open[2] = { teamStats(frames[0], 0), teamStats(frames[0], 1) };
        const TeamStats close = teamStats(frames.back(), 0);
        const TeamStats closeRed = teamStats(frames.back(), 1);
        const double base[2] = { open[0].total, open[1].total };
        const double span = std::max(0.001, timeOr(frames.back(), "t", 0.0));
        const size_t step = std::max<size_t>(1, frames.size() / 64);
        std::string bluePoints;
        std::string redPoints;
        size_t samples = 0;
        auto addPoint = [&](size_t index) {
            if (index >= frames.size()) return;
            const TeamStats now[2] = { teamStats(frames[index], 0), teamStats(frames[index], 1) };
            if (now[0].present == 0 || now[1].present == 0) return;
            if (base[0] <= 0.0 || base[1] <= 0.0) return;
            const double at = timeOr(frames[index], "t", 0.0);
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
            if (static_cast<int>(numberOr(player, "team", -1.0)) != team) continue;
            if (numberOr(player, "hp", -1.0) <= 0.01) continue;
            points.emplace_back(numberOr(player, "x", 0.0), numberOr(player, "z", 0.0));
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
        // The chart keeps the last frame as well as the sampled ones: a
        // 20k-frame trace samples every 312th frame, so the final split used
        // to stop seconds before the end while the health chart reached it.
        auto addSpread = [&](size_t index) {
            if (index >= frames.size()) return;
            const double blue = teamSpread(frames[index], 0);
            const double red = teamSpread(frames[index], 1);
            if (blue < 0.0 || red < 0.0) return;
            const double at = timeOr(frames[index], "t", 0.0);
            if (!spreadSamples.empty() && spreadSamples.back().t == at) return;
            spreadSamples.push_back({ at, blue, red });
        };
        for (size_t k = 0; k < frames.size(); k += step) addSpread(k);
        addSpread(frames.size() - 1);
    }
    double spreadMax = 0.0;
    double spreadPeak = 0.0;
    double spreadPeakAt = -1.0;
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
    const double spreadSpan = std::max(0.001, frames.empty() ? 0.0 : timeOr(frames.back(), "t", 0.0));
    for (const auto& sample : spreadSamples) {
        const double x = std::max(0.0, std::min(100.0, (sample.t / spreadSpan) * 100.0));
        const double by = 100.0 - (spreadMax > 0.0 ? (sample.blue / spreadMax) * 100.0 : 0.0);
        const double ry = 100.0 - (spreadMax > 0.0 ? (sample.red / spreadMax) * 100.0 : 0.0);
        spreadBlue += hpText(x) + "," + hpText(by) + " ";
        spreadRed += hpText(x) + "," + hpText(ry) + " ";
    }
    const std::string spreadText = spreadSamples.empty()
        ? std::string("both teams need two living players")
        : "blue " + hpText(spreadSamples.back().blue) + " · red "
            + hpText(spreadSamples.back().red) + " units";
    std::string spreadNote = "<p class=\"spread-note\">Average distance between living teammates. "
        "Lower means they hold together.";
    if (!spreadSamples.empty()) {
        const std::string peakSide = spreadPeakTeam == 0 ? "blue" : "red";
        spreadNote += " Widest split: " + peakSide + " " + hpText(spreadPeak)
            + " units at " + hpText(spreadPeakAt) + " s.";
    }
    spreadNote += "</p>";
    const std::string spreadBlock = "<div class=\"spread\" id=\"team-spread\" data-blue=\""
        + (spreadSamples.empty() ? std::string("") : hpText(spreadSamples.back().blue))
        + "\" data-red=\"" + (spreadSamples.empty() ? std::string("") : hpText(spreadSamples.back().red))
        + "\" data-points=\"" + std::to_string(spreadSamples.size())
        + "\" data-peak=\"" + (spreadSamples.empty() ? std::string("") : hpText(spreadPeak))
        + "\" data-peak-team=\"" + (spreadSamples.empty() ? std::string("") : (spreadPeakTeam == 0 ? "blue" : "red"))
        + "\" data-peak-t=\"" + (spreadSamples.empty() ? std::string("") : hpText(spreadPeakAt))
        + "\" aria-label=\"Team spread: " + spreadText + "\">"
        + "<div class=\"spread-head\"><span>team spread</span><b>" + spreadText + "</b></div>"
        + (spreadSamples.empty()
            ? std::string("<p class=\"spread-empty\">Both teams need two living players in one frame.</p>")
            : "<svg viewBox=\"0 0 100 100\" preserveAspectRatio=\"none\" role=\"img\" aria-label=\"Average distance between living teammates over time\"><polyline class=\"blue\" points=\""
                + spreadBlue + "\"></polyline><polyline class=\"red\" points=\"" + spreadRed
                + "\"></polyline></svg>")
        + spreadNote + "</div>";

    const std::string data = escapeScript(frames.dump());
    const std::string eventData = escapeScript(events.dump());
    const size_t count = frames.size();
    const std::string captured = escapeHtml(stringOr(trace, "captured", "unknown"));
    const std::string traceError = escapeHtml(stringOr(trace, "error", "none"));
    const std::string doctorData = count == 0
        ? std::string("missing: this trace has no frames")
        : std::to_string(count) + " frames from " + captured;
    const std::string doctorCause = count == 0
        ? std::string("Open a saved trace with at least one frame.")
        : std::string("none");
    std::ostringstream html;
    html << "<!doctype html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">"
         << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
         << "<title>Combat Wraith fight replay</title><style>"
         << "body{margin:0;background:#10151d;color:#e6ecf8;font:14px system-ui,sans-serif}"
         << "main{max-width:960px;margin:0 auto;padding:20px}"
         << "h1{font-size:20px;margin:0 0 4px}p{margin:0 0 14px;color:#9aa7bc}"
         << "canvas{display:block;width:100%;height:auto;background:#151c27;border:1px solid #2a3546}"
         << "div.bar{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin-top:12px}"
         << "button,select{background:#1d2735;color:#e6ecf8;border:1px solid #35445a;padding:6px 10px;font:inherit}"
         << "input[type=range]{flex:1 1 160px;min-width:100px;accent-color:#7d9cff}"
         << "#frame,#clock{white-space:nowrap}"
         << "div.marks{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}"
         << "button.mark{padding:3px 7px;font-size:12px;color:#9aa7bc}"
         << "div.timeline{position:relative;height:26px;margin-top:10px;border:1px solid #2a3546;background:#151c27}"
         << "div.timeline button{position:absolute;top:2px;width:8px;height:20px;padding:0;border:1px solid #10151d;transform:translateX(-50%)}"
         << "div.timeline button.hit{background:#e0a33a}"
         << "div.timeline button.down,div.timeline button.wipe{background:#e46a6a}"
         << "div.legend{display:flex;gap:14px;align-items:center;margin-top:6px;font-size:12px;color:#9aa7bc}"
         << "div.legend i{display:inline-block;width:9px;height:9px;margin-right:4px;vertical-align:-1px}"
         << "div.legend i.hit{background:#e0a33a}div.legend i.down{background:#e46a6a}"
         << "div.dps{margin-top:12px;border:1px solid #2a3546;background:#151c27;padding:8px}"
         << "div.dps-head{display:flex;justify-content:space-between;color:#9aa7bc;font-size:12px;margin-bottom:6px}"
         << "div.dps-head b{color:#e0a33a;font-weight:600}"
         << "div.dps-bars{display:flex;align-items:flex-end;gap:1px;height:48px}"
         << "div.dps-bars i{flex:1 1 0;min-width:2px;min-height:1px;background:#e0a33a}"
         << "div.health{margin-top:12px;border:1px solid #2a3546;background:#151c27;padding:8px}"
         << "div.health-head{display:flex;justify-content:space-between;color:#9aa7bc;font-size:12px;margin-bottom:6px}"
         << "div.health-head b{color:#e6ecf8;font-weight:600}"
         << "div.first-down{display:flex;justify-content:space-between;gap:8px;margin-top:8px;border:1px solid #2a3546;background:#151c27;padding:8px;color:#9aa7bc;font-size:12px}"
         << "div.first-down b{color:#e6ecf8;font-weight:600}"
         << "div.health svg{display:block;width:100%;height:96px;background:#151c27}"
         << "div.health svg .grid{stroke:#2a3546;stroke-width:1}"
         << "div.health svg polyline{fill:none;stroke-width:2;vector-effect:non-scaling-stroke}"
         << "div.health svg polyline.blue{stroke:#7d9cff}"
         << "div.health svg polyline.red{stroke:#e46a6a}"
         << "p.health-empty{margin:0;color:#9aa7bc;font-size:12px}"
         << "div.share{margin-top:12px;border:1px solid #2a3546;background:#151c27;padding:8px}"
         << "div.share-head{display:flex;justify-content:space-between;color:#9aa7bc;font-size:12px;margin-bottom:6px}"
         << "div.share-head b{color:#e6ecf8;font-weight:600}"
         << "div.share-row{display:grid;grid-template-columns:46px minmax(80px,1fr) 118px;gap:8px;align-items:center;margin-top:6px;font-size:12px}"
         << "div.share-track{height:10px;background:#1d2735}"
         << "div.share-track i{display:block;height:10px;background:#7d9cff}"
         << "div.share-row.red i{background:#e46a6a}"
         << "div.share-row b{text-align:right;font-weight:400;color:#e6ecf8}"
         << "p.share-empty{margin:6px 0 0;color:#9aa7bc;font-size:12px}"
         << "div.trade{margin-top:12px;border:1px solid #2a3546;background:#151c27;padding:8px}"
         << "div.trade-head{display:flex;justify-content:space-between;color:#9aa7bc;font-size:12px;margin-bottom:6px}"
         << "div.trade-head b{color:#e6ecf8;font-weight:400}"
         << "div.trade-head .dealt-key{color:#74dcb8}div.trade-head .taken-key{color:#e0a33a}"
         << "div.trade-row{display:grid;grid-template-columns:46px minmax(120px,1fr) 190px;gap:8px;align-items:center;margin-top:6px;font-size:12px}"
         << "div.trade-meters{display:grid;gap:3px}"
         << "div.trade-track{height:7px;background:#1d2735}"
         << "div.trade-track i{display:block;height:7px}"
         << "div.trade-track i.dealt{background:#74dcb8}"
         << "div.trade-track i.taken{background:#e0a33a}"
         << "div.trade-row b{text-align:right;font-weight:400;color:#e6ecf8}"
         << "p.trade-empty{margin:6px 0 0;color:#9aa7bc;font-size:12px}"
         << "div.spread{margin-top:12px;border:1px solid #2a3546;background:#151c27;padding:8px}"
         << "div.spread-head{display:flex;justify-content:space-between;color:#9aa7bc;font-size:12px;margin-bottom:6px}"
         << "div.spread-head b{color:#e6ecf8;font-weight:400}"
         << "div.spread svg{display:block;width:100%;height:86px;background:#151c27}"
         << "div.spread svg polyline{fill:none;stroke-width:2;vector-effect:non-scaling-stroke}"
         << "div.spread svg polyline.blue{stroke:#7d9cff}div.spread svg polyline.red{stroke:#e46a6a}"
         << "p.spread-note,p.spread-empty{margin:6px 0 0;color:#9aa7bc;font-size:12px}"
         << "div.doctor-bar{margin:8px 0 12px}div.doctor-bar button{border-color:#7d9cff;color:#e6ecf8}"
         << "section.doctor{border:1px solid #35445a;background:#151c27;padding:10px;margin:0 0 12px}"
         << "section.doctor h2{font-size:15px;margin:0 0 8px}section.doctor[hidden]{display:none}"
         << "div.doctor-row{display:flex;justify-content:space-between;gap:12px;border-top:1px solid #2a3546;padding:5px 0;font-size:12px;color:#9aa7bc}"
         << "div.doctor-row b{color:#e6ecf8;font-weight:400;text-align:right}"
         << "p.doctor-cause{margin:8px 0;color:#e0a33a;font-size:12px}"
         << "@media(max-width:520px){div.trade-head{display:block}div.trade-head b{display:block;margin-top:4px}div.trade-row{grid-template-columns:40px minmax(90px,1fr)}div.trade-row b{grid-column:2;text-align:left}div.doctor-row{display:block}div.doctor-row b{display:block;text-align:left;margin-top:2px}}"
         << "footer{margin-top:16px;color:#7f8ca1;font-size:12px}"
         << "</style></head><body><main>"
         << "<h1>Combat Wraith fight replay</h1>"
         << "<p data-replay=\"" << count << "\">" << count << " frames from a real trace, captured "
         << captured << ".</p>"
         << "<div class=\"doctor-bar\"><button id=\"doctor-open\" type=\"button\">Check my setup</button></div>"
         << "<section class=\"doctor\" id=\"doctor\" hidden aria-label=\"Setup check\">"
         << "<h2>Check my setup</h2>"
         << "<div class=\"doctor-row\"><span>installed version</span><b id=\"doctor-version\">" << WRAITH_VERSION << "</b></div>"
         << "<div class=\"doctor-row\"><span>newer release</span><b id=\"doctor-latest\">not checked</b></div>"
         << "<div class=\"doctor-row\"><span>browser</span><b id=\"doctor-browser\">this page is open</b></div>"
         << "<div class=\"doctor-row\"><span>account or trace</span><b id=\"doctor-account\">"
         << (count == 0 ? "missing trace" : "trace loaded, no account needed") << "</b></div>"
         << "<div class=\"doctor-row\"><span>data</span><b id=\"doctor-data\">" << doctorData << "</b></div>"
         << "<div class=\"doctor-row\"><span>last error</span><b id=\"doctor-error\">" << traceError << "</b></div>"
         << "<p class=\"doctor-cause\" id=\"doctor-cause\">Cause: " << doctorCause << "</p>"
         << "<button id=\"doctor-close\" type=\"button\">Close</button></section>"
         << "<canvas id=\"stage\" width=\"920\" height=\"560\"></canvas>"
         << "<div class=\"bar\"><button id=\"play\">Play</button>"
         << "<button id=\"prev\" title=\"Go back one frame\">Prev</button>"
         << "<button id=\"next\" title=\"Go forward one frame\">Next</button>"
         << "<input id=\"scrub\" type=\"range\" min=\"0\" max=\"" << (count ? count - 1 : 0) << "\" value=\"0\">"
         << "<span id=\"frame\">Frame 0 / " << count << "</span>"
         << "<span id=\"clock\">0.0 s</span></div>"
         << "<div class=\"timeline\" id=\"timeline\" data-events=\"" << events.size() << "\" aria-label=\"Event timeline\"></div>"
         << "<div class=\"legend\"><span><i class=\"hit\"></i>health drop</span><span><i class=\"down\"></i>player down</span><span>click a mark to jump</span></div>"
         << "<div class=\"dps\" id=\"dps\" data-peak=\"" << hpText(dpsPeak)
         << "\" data-buckets=\"" << dpsBins.size()
         << "\" aria-label=\"Damage per second, peak " << hpText(dpsPeak) << " hp per second\">"
         << "<div class=\"dps-head\"><span>damage per second</span><b>peak " << hpText(dpsPeak) << " hp/s</b></div>"
         << "<div class=\"dps-bars\">" << dpsBars << "</div></div>"
         << healthBlock
         << spreadBlock
         << firstHitBlock
         << firstDownBlock
         << lowBlock
         << downCountBlock
         << advantageBlock
         << "<div class=\"share\" id=\"damage-share\" data-total=\"" << hpText(dealtTotal)
         << "\" aria-label=\"Damage dealt, total " << hpText(dealtTotal) << " hp: blue "
         << hpText(dealt[0]) << " hp, " << sharePct[0] << "%; red " << hpText(dealt[1])
         << " hp, " << sharePct[1] << "%\">"
         << "<div class=\"share-head\"><span>damage share</span><b>total " << hpText(dealtTotal)
         << " hp</b></div>" << shareRows << "</div>"
         << tradeBlock
         << "<div class=\"marks\" id=\"marks\" aria-label=\"Time marks\"></div>"
         << "<footer>Positions are the recorded head or body points. Team 0 is blue, team 1 is red. Health bars show the recorded value. made by ezur</footer>"
         << "<script>const frames=" << data << ";const events=" << eventData << ";"
         << "const c=document.getElementById('stage'),g=c.getContext('2d');"
         << "const play=document.getElementById('play'),prev=document.getElementById('prev'),next=document.getElementById('next'),scrub=document.getElementById('scrub'),clock=document.getElementById('clock'),frame=document.getElementById('frame');"
         << "let i=0,playing=false,last=0;"
         << "function bounds(){let x0=1e9,x1=-1e9,z0=1e9,z1=-1e9;for(const f of frames)for(const p of f.players){x0=Math.min(x0,p.x);x1=Math.max(x1,p.x);z0=Math.min(z0,p.z);z1=Math.max(z1,p.z);}if(x0>x1)return{x0:-10,x1:10,z0:-10,z1:10};const pad=4;return{x0:x0-pad,x1:x1+pad,z0:z0-pad,z1:z1+pad};}"
         << "const B=bounds();"
         << "function draw(){g.fillStyle='#151c27';g.fillRect(0,0,c.width,c.height);const f=frames[i]||{t:0,players:[]};g.strokeStyle='#2a3546';g.lineWidth=1;for(let n=1;n<8;n++){const x=n*c.width/8,y=n*c.height/8;g.beginPath();g.moveTo(x,0);g.lineTo(x,c.height);g.moveTo(0,y);g.lineTo(c.width,y);g.stroke();}const sx=c.width/(B.x1-B.x0),sz=c.height/(B.z1-B.z0);for(const p of f.players){const x=(p.x-B.x0)*sx,z=(p.z-B.z0)*sz;g.fillStyle=p.team===1?'#e46a6a':p.team===0?'#7d9cff':'#8fd694';g.beginPath();g.arc(x,z,6,0,Math.PI*2);g.fill();if(p.hp>=0){g.fillStyle='#e6ecf8';g.fillRect(x-8,z-14,16,3);g.fillStyle='#8fd694';g.fillRect(x-8,z-14,16*Math.max(0,Math.min(1,p.hp)),3);}}clock.textContent=f.t.toFixed(1)+' s';frame.textContent='Frame '+(frames.length?i+1:0)+' / '+frames.length;scrub.value=i;}"
         << "function tick(now){if(playing&&frames.length){if(now-last>80){if(i>=frames.length-1){playing=false;play.textContent='Play';}else{i+=1;last=now;}}requestAnimationFrame(tick);}draw();}"
         << "function stopAt(at){playing=false;play.textContent='Play';i=Math.max(0,Math.min(frames.length-1,at));draw();}"
         << "play.onclick=()=>{if(!playing&&frames.length&&i>=frames.length-1)i=0;playing=!playing;play.textContent=playing?'Pause':'Play';if(playing){last=performance.now();requestAnimationFrame(tick);}};"
         << "prev.onclick=()=>stopAt(i-1);next.onclick=()=>stopAt(i+1);"
         << "scrub.oninput=()=>{playing=false;play.textContent='Play';i=+scrub.value;draw();};"
         << "const timeline=document.getElementById('timeline'),span=Math.max(0.001,frames.length?frames[frames.length-1].t:0);for(const e of events){const b=document.createElement('button');b.type='button';b.className='event '+e.type;b.dataset.event=e.type;b.dataset.frame=e.frame;b.style.left=Math.max(0,Math.min(100,e.t/span*100))+'%';b.title=e.text+' at '+e.t.toFixed(1)+' s';b.setAttribute('aria-label',e.text+' at '+e.t.toFixed(1)+' seconds');b.onclick=()=>stopAt(e.frame);timeline.appendChild(b);}"
         << "const marks=document.getElementById('marks');for(let n=0;n<frames.length;n++){if(frames.length>12&&n%Math.ceil(frames.length/12)!==0)continue;const m=document.createElement('button');m.type='button';m.className='mark';m.dataset.frame=n;m.textContent=frames[n].t.toFixed(1)+' s';m.onclick=()=>stopAt(n);marks.appendChild(m);}"
         << "const doctor=document.getElementById('doctor'),doctorLatest=document.getElementById('doctor-latest'),doctorError=document.getElementById('doctor-error'),doctorCause=document.getElementById('doctor-cause');"
         << "const buildVersion='" << WRAITH_VERSION << "';"
         << "function versionParts(value){return String(value||'').replace(/^v/,'').split('.').map((n)=>parseInt(n,10)||0);}"
         << "function isNewer(remote,local){const a=versionParts(remote),b=versionParts(local);for(let n=0;n<Math.max(a.length,b.length);n++){if((a[n]||0)!==(b[n]||0))return (a[n]||0)>(b[n]||0);}return false;}"
         << "async function checkLatest(){doctorLatest.textContent='checking...';try{const r=await fetch('https://api.github.com/repos/ezurinho/combat-wraith/releases/latest',{headers:{Accept:'application/vnd.github+json'}});if(!r.ok)throw new Error('GitHub returned '+r.status);const d=await r.json();const tag=String(d.tag_name||'unknown');doctorLatest.textContent=tag+(isNewer(tag,buildVersion)?' · newer release':' · up to date');}catch(e){doctorLatest.textContent='check failed';doctorCause.textContent='Cause: '+e.message;}}"
         << "document.getElementById('doctor-open').onclick=()=>{doctor.hidden=false;checkLatest();};document.getElementById('doctor-close').onclick=()=>{doctor.hidden=true;};"
         << "window.addEventListener('error',(e)=>{doctorError.textContent=e.message||'page error';doctorCause.textContent='Cause: '+e.message;});"
         << "draw();"
         << "</script></main></body></html>\n";
    return html.str();
}

std::string replaySummary(const nlohmann::json& trace)
{
    size_t count = 0;
    size_t maxPlayers = 0;
    size_t twoTeams = 0;
    double duration = 0.0;
    size_t emptyFrames = 0;
    double largestGap = 0.0;
    double gapAt = 0.0;
    std::vector<double> times;
    if (trace.is_object() && trace.contains("frames") && trace["frames"].is_array()) {
        for (const auto& frame : trace["frames"]) {
            if (!frame.is_object()) continue;
            count += 1;
            const double at = timeOr(frame, "t", 0.0);
            times.push_back(at);
            size_t players = 0;
            bool blue = false;
            bool red = false;
            if (frame.contains("players") && frame["players"].is_array()) {
                for (const auto& player : frame["players"]) {
                    if (!player.is_object()) continue;
                    players += 1;
                    const int team = static_cast<int>(numberOr(player, "team", 0.0));
                    if (team == 0) blue = true;
                    else if (team == 1) red = true;
                }
            }
            if (players > maxPlayers) maxPlayers = players;
            if (players == 0) emptyFrames += 1;
            if (blue && red) twoTeams += 1;
        }
        // A hand-edited trace can list frames out of order. The gap is a
        // property of time, so sorting first reports the real stall instead
        // of whatever the file order happened to do.
        std::sort(times.begin(), times.end());
        // The length is the span the trace covers, not the last timestamp: a
        // trace that starts at 10 s is 3 s long, not 13.
        if (!times.empty()) duration = times.back() - times.front();
        for (size_t i = 1; i < times.size(); ++i) {
            const double gap = times[i] - times[i - 1];
            if (gap > largestGap) {
                largestGap = gap;
                gapAt = times[i];
            }
        }
    }
    const std::string captured = stringOr(trace, "captured", "");
    std::ostringstream out;
    if (!captured.empty()) out << captured << ": ";
    out << count << (count == 1 ? " frame, " : " frames, ")
        << std::fixed << std::setprecision(1) << duration << " s, "
        << maxPlayers << (maxPlayers == 1 ? " player max, " : " players max, ")
        << twoTeams << (twoTeams == 1 ? " frame with two teams" : " frames with two teams");
    if (emptyFrames) out << ", " << emptyFrames
                         << (emptyFrames == 1 ? " frame with no players" : " frames with no players");
    // A trace cut short by a lost overlay carries the reason. The one-line
    // check has to show it, or the missing frames look like a quiet match.
    const std::string traceError = stringOr(trace, "error", "");
    if (!traceError.empty()) out << ", error: " << traceError;
    if (largestGap > 0.0) out << ", largest gap " << std::fixed << std::setprecision(1)
                              << largestGap << " s before " << gapAt << " s";
    return out.str();
}

bool writeReplay(const std::string& tracePath, const std::string& outPath)
{
    std::ifstream in(tracePath);
    if (!in) {
        std::printf("[replay] cannot read %s\n", tracePath.c_str());
        return false;
    }
    // The page is renamed over its target, so writing it onto the trace it just
    // read destroys the only copy of the source. Compare the file identity, not
    // the spelled path: ./trace.json and an absolute path are the same file.
    std::error_code sameFile;
    if (std::filesystem::equivalent(tracePath, outPath, sameFile)) {
        std::printf("[replay] the page cannot replace the trace it reads: %s\n",
            outPath.c_str());
        return false;
    }
    nlohmann::json trace;
    try {
        in >> trace;
    } catch (const std::exception& exc) {
        std::printf("[replay] %s is not valid JSON: %s\n", tracePath.c_str(), exc.what());
        return false;
    }
    std::string html;
    try {
        html = replayHtml(trace);
    } catch (const std::exception& exc) {
        std::printf("[replay] cannot build the page: %s\n", exc.what());
        return false;
    }
    // The page is written beside the target and renamed into place: a reader
    // never opens a half-written replay, and a failed write keeps the old one.
    if (!writeFileAtomic(outPath, html)) {
        std::printf("[replay] cannot write %s\n", outPath.c_str());
        return false;
    }
    std::printf("[replay] wrote %s\n", outPath.c_str());
    // One line beside the file says what the page holds. A user who opens the
    // wrong trace sees zero frames or a short length here before the browser.
    std::printf("%s\n", replaySummary(trace).c_str());
    return true;
}

} // namespace app
