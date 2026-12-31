#pragma once

#include <map>
#include <string>
#include <vector>

// 1.69.0: the repo agent. One small self-learning loop with no LLM and no
// chat: OBSERVE the repo signals, DECIDE with rules and the learned success
// rate per action kind, ACT with safe idempotent fixes and LEARN from every
// outcome in agent-memory.json.
namespace wraith::agent {

struct Options {
    // Empty: find the repo from the working folder, then from the hint folder.
    std::string repoRoot;
    // Empty: <repoRoot>/agent-memory.json.
    std::string memoryPath;
    // Observe, decide and report without acting or learning.
    bool dryRun = false;
};

struct Observation {
    struct Tests {
        int total = 0;
        int passed = 0;
        int failed = 0;
        int skipped = 0;
        std::string command;
    };
    struct Check {
        std::string name;
        bool ok = false;
        std::string detail;
    };
    struct Deps {
        int missing = 0;
        int outdated = 0;
        int pinned = 0;
    };
    std::string version;
    Tests tests;
    std::vector<Check> checks;
    std::string ci = "unknown";
    std::vector<std::string> errors;
    Deps deps;
    std::string timestamp;
};

struct Candidate {
    std::string id;
    std::string kind;
    std::string context;
    std::string title;
    std::string reason;
    double base = 0.0;
    double score = 0.0;
    std::string expected;
};

struct ActionResult {
    bool ok = false;
    bool changed = false;
    std::string detail;
};

struct KindStats {
    int wins = 0;
    int losses = 0;
    int tries = 0;
    std::string last;
    // 1.70.0: consecutive losses for this kind or context, reset on a win.
    int streak = 0;
    bool operator==(const KindStats&) const = default;
    // 1.70.0: how much evidence backs the rate: tries / (tries + 2).
    double confidence() const;
    double rate() const;
};

struct BlockedEntry {
    std::string kind;
    std::string context;
    int failures = 0;
    std::string since;
};

struct HistoryEntry {
    std::string ts;
    std::string kind;
    std::string context;
    double score = 0.0;
    bool ok = false;
    std::string detail;
};

struct Memory {
    int version = 1;
    std::map<std::string, KindStats> stats;
    // 1.70.0: context-aware stats keyed by "<kind>|<context>".
    std::map<std::string, KindStats> contexts;
    std::vector<BlockedEntry> blocked;
    std::vector<HistoryEntry> history;

    // Learned success rate with a Laplace prior: (wins + 1) / (wins + losses + 2).
    double rate(const std::string& kind) const;
    // 1.70.0: rate from the newest outcomes of this kind, decayed by 0.8 each
    // step and by a 14-day half-life; falls back to rate(kind) when no history
    // for the kind exists.
    double recentRate(const std::string& kind) const;
    // 1.70.0: Laplace rate for one (kind, context) pair.
    double contextRate(const std::string& kind, const std::string& context) const;
    // 1.72.0: recent rate for one (kind, context) pair, decayed by 0.8 each
    // step and by a 7-day half-life; falls back to contextRate when no history
    // for the pair exists.
    double recentContextRate(const std::string& kind, const std::string& context) const;
    // 1.73.0: the rate decide uses. The kind rate and its recent rate form
    // kindRate; the context rate and its recent rate form contextMix; the
    // context confidence (tries / (tries + 2)) sets how much contextMix wins.
    double effectiveRate(const std::string& kind, const std::string& context) const;
    // Total wins divided by total tries, 0 when nothing ran yet.
    double hitRate() const;
    double confidence() const;
    int wins() const;
    int tries() const;
    bool isBlocked(const std::string& kind, const std::string& context) const;
    int blockedCount() const;
};

struct MemorySummary {
    double hitRate = 0.0;
    double confidence = 0.0;
    int wins = 0;
    int tries = 0;
    std::map<std::string, KindStats> perKind;
    std::map<std::string, KindStats> contexts;
    std::vector<BlockedEntry> blocked;
    bool hasLast = false;
    HistoryEntry last;
};

struct CycleReport {
    Observation observation;
    std::vector<Candidate> candidates;
    bool hasChosen = false;
    Candidate chosen;
    ActionResult result;
    MemorySummary memory;
    std::string reportLine;
};

// ---- helpers ---------------------------------------------------------------

std::string isoNow();
std::string trim(const std::string& text);
// Find the repo root: the working folder first, then the hint folder.
std::string findRepoRoot(const std::string& hint = {});
// The memory file: <repoRoot>/agent-memory.json, or next to the hint folder.
std::string defaultMemoryPath(const std::string& hint = {});
std::string kindTitle(const std::string& kind);
// "agent: <last> · hit rate NN% (wins/tries) · N blocked"
std::string formatLine(const std::string& last, const MemorySummary& summary);

// ---- the five entry points -------------------------------------------------

Observation observe(const Options& options = {});
std::vector<Candidate> decide(const Observation& observation, const Memory& memory);
std::vector<Candidate> decide(const Observation& observation);
ActionResult act(const Candidate& candidate, const Options& options = {});
MemorySummary learn(const Candidate& candidate, const ActionResult& result,
    const Options& options = {});
MemorySummary learn(const Candidate& candidate, const ActionResult& result);
CycleReport run_cycle(const Options& options = {});
MemorySummary status(const Options& options = {});

// ---- memory and text helpers ----------------------------------------------

Memory loadMemory(const std::string& path);
bool saveMemory(const std::string& path, const Memory& memory);
bool resetMemory(const Options& options, std::string& archivedPath, std::string& error);
std::string memoryToText(const Memory& memory);
MemorySummary summarize(const Memory& memory);
// The one line the menu shows on the info page.
std::string statusLine(const std::string& memoryPath = {});
std::string formatCycleJson(const CycleReport& report);
std::string formatStatusJson(const MemorySummary& summary);
std::string formatStatusText(const MemorySummary& summary);

} // namespace wraith::agent
