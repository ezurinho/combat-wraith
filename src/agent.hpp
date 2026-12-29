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
    bool operator==(const KindStats&) const = default;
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
    std::vector<BlockedEntry> blocked;
    std::vector<HistoryEntry> history;

    // Learned success rate with a Laplace prior: (wins + 1) / (wins + losses + 2).
    double rate(const std::string& kind) const;
    // Total wins divided by total tries, 0 when nothing ran yet.
    double hitRate() const;
    int wins() const;
    int tries() const;
    bool isBlocked(const std::string& kind, const std::string& context) const;
};

struct MemorySummary {
    double hitRate = 0.0;
    int wins = 0;
    int tries = 0;
    std::map<std::string, KindStats> perKind;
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
