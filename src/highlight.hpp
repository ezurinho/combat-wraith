#pragma once

// Highlight clips: a small, bounded ring buffer of the last seconds of match
// state (players, teams, camera) plus the events derived from it. Pure data
// and text so the same code runs in the overlay and in the tests, on any
// platform. The overlay samples the shared snapshot once per second and saves
// the buffer as clips/highlight-<timestamp>.json when F9 or the menu button is
// pressed.

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace wraith::highlight {

inline constexpr int kWindowSeconds = 30;
inline constexpr size_t kMaxSamples = 64;
inline constexpr size_t kMaxEvents = 96;

struct Sample {
    double t = 0.0; // seconds since the overlay started
    int players = 0;
    int blue = 0;
    int red = 0;
    int roots = 0;
    bool camera = false;
};

struct Event {
    double t = 0.0;
    std::string text;
};

struct Ring {
    std::vector<Sample> samples;
    std::vector<Event> events;
    int peakPlayers = 0;

    // Drop everything older than `t - windowSeconds` (inclusive of a zero
    // window, which keeps only what shares the newest timestamp), then append
    // and cap, so a long match never grows the buffer.
    void pushSample(const Sample& sample, double windowSeconds = kWindowSeconds)
    {
        const double floor = sample.t - (windowSeconds > 0.0 ? windowSeconds : 0.0);
        while (!samples.empty() && samples.front().t < floor) samples.erase(samples.begin());
        while (!events.empty() && events.front().t < floor) events.erase(events.begin());
        samples.push_back(sample);
        if (samples.size() > kMaxSamples) samples.erase(samples.begin());
        if (sample.players > peakPlayers) peakPlayers = sample.players;
    }

    void pushEvent(double t, std::string text, double windowSeconds = kWindowSeconds)
    {
        // An event belongs to a timestamp already inside the window; one that
        // is older than the oldest kept sample is a stale ping and is ignored.
        if (!samples.empty()) {
            const double floor = samples.back().t - (windowSeconds > 0.0 ? windowSeconds : 0.0);
            if (t < floor) return;
        }
        events.push_back(Event{ t, std::move(text) });
        if (events.size() > kMaxEvents) events.erase(events.begin());
    }

    void clear()
    {
        samples.clear();
        events.clear();
        peakPlayers = 0;
    }

    bool empty() const { return samples.empty(); }
};

inline std::string number(double value)
{
    char buffer[32]{};
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    return buffer;
}

inline std::string escape(const std::string& text)
{
    std::string out;
    out.reserve(text.size() + 8);
    for (char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                char buf[8]{};
                std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
                out += buf;
            } else {
                out += c;
            }
        }
    }
    return out;
}

// One flat JSON document: version, savedAt, windowSeconds, peakPlayers,
// samples[{t, players, blue, red, roots, camera}] and events[{t, text}].
inline std::string json(const Ring& ring, const std::string& installed,
    const std::string& savedAt)
{
    std::string out;
    out += "{\n  \"version\": \"" + escape(installed) + "\",\n";
    out += "  \"savedAt\": \"" + escape(savedAt) + "\",\n";
    out += "  \"windowSeconds\": " + std::to_string(kWindowSeconds) + ",\n";
    out += "  \"peakPlayers\": " + std::to_string(ring.peakPlayers) + ",\n";
    out += "  \"samples\": [";
    for (size_t i = 0; i < ring.samples.size(); ++i) {
        const Sample& s = ring.samples[i];
        out += i ? ",\n    " : "\n    ";
        out += "{ \"t\": " + number(s.t) + ", \"players\": " + std::to_string(s.players)
            + ", \"blue\": " + std::to_string(s.blue) + ", \"red\": " + std::to_string(s.red)
            + ", \"roots\": " + std::to_string(s.roots)
            + ", \"camera\": " + (s.camera ? "true" : "false") + " }";
    }
    out += ring.samples.empty() ? "],\n" : "\n  ],\n";
    out += "  \"events\": [";
    for (size_t i = 0; i < ring.events.size(); ++i) {
        const Event& e = ring.events[i];
        out += i ? ",\n    " : "\n    ";
        out += "{ \"t\": " + number(e.t) + ", \"text\": \"" + escape(e.text) + "\" }";
    }
    out += ring.events.empty() ? "]\n" : "\n  ]\n";
    out += "}\n";
    return out;
}

// File name for a local timestamp: only digits survive, so a stamp with
// separators or stray characters can never leave the clips folder.
inline std::string fileName(const std::string& stamp)
{
    std::string digits;
    for (char c : stamp) {
        if (c >= '0' && c <= '9') digits += c;
        if (digits.size() == 14) break;
    }
    if (digits.empty()) digits = "00000000000000";
    return "highlight-" + digits + ".json";
}

// One line for the toast and the menu status: "N samples · M events · K peak".
inline std::string summaryLine(const Ring& ring)
{
    return std::to_string(ring.samples.size()) + " samples, "
        + std::to_string(ring.events.size()) + " events, peak "
        + std::to_string(ring.peakPlayers) + " players";
}

} // namespace wraith::highlight
