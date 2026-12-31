// 1.69.0: tests for the repo agent. They prove the learning rules with fixed
// numbers, the real checks and actions on temp repo fixtures, and one real
// cycle on this repository with its own checks.

#include "agent.hpp"
#include "flags.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using wraith::agent::ActionResult;
using wraith::agent::Candidate;
using wraith::agent::CycleReport;
using wraith::agent::Memory;
using wraith::agent::MemorySummary;
using wraith::agent::Observation;
using wraith::agent::Options;

namespace {

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* name)
{
    ++gChecks;
    if (condition) {
        std::printf("  ok   %s\n", name);
        std::fflush(stdout);
        return;
    }
    ++gFailures;
    std::printf("  FAIL %s\n", name);
    std::fflush(stdout);
}

bool near(double a, double b, double tolerance = 1e-9)
{
    return std::fabs(a - b) <= tolerance;
}

struct TempRepo {
    fs::path root;

    TempRepo()
    {
        const long long stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        root = fs::temp_directory_path() / ("combat-agent-test-" + std::to_string(stamp));
        fs::create_directories(root);
    }

    ~TempRepo()
    {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
};

void put(const fs::path& root, const std::string& rel, const std::string& text)
{
    const fs::path path = root / rel;
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::string get(const fs::path& root, const std::string& rel)
{
    std::ifstream in(root / rel, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

bool exists(const fs::path& path)
{
    std::error_code ec;
    return fs::exists(path, ec);
}

std::string flagsParagraph()
{
    std::string line;
    bool first = true;
    for (const std::string& flag : wraith::cli::flagNames()) {
        if (!first) line += ", ";
        first = false;
        line += "`" + flag + "`";
    }
    return line + ".";
}

std::string usageSource()
{
    std::string text;
    for (const std::string& flag : wraith::cli::flagNames()) text += "// " + flag + "\n";
    return text;
}

std::string isoAgo(long long seconds)
{
    const std::time_t stamp = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()) - seconds;
    std::tm tm{};
#ifdef _MSC_VER
    gmtime_s(&tm, &stamp);
#else
    gmtime_r(&stamp, &tm);
#endif
    char buffer[32]{};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buffer;
}

std::string embeddedHeader(const std::string& offsets)
{
    return "#pragma once\n\nnamespace wraith {\ninline constexpr const char* kEmbeddedOffsetsJson = R\"WRAITH_OFFSETS("
        + offsets + ")WRAITH_OFFSETS\";\n}\n";
}

void makeCleanRepo(const fs::path& root)
{
    put(root, ".github/version", "1.0.0\n");
    put(root, "README.md",
        "# demo\n\n"
        "Release [1.0.0](https://github.com/ezurinho/combat-wraith/releases/tag/v1.0.0) carries `combat-wraith.exe`, `CombatWraith-1.0.0-windows-x64.zip`, `offsets.default.json`, `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`. The zip carries `combat-wraith.exe` plus `offsets.default.json`.\n\n"
        "## Flags\n\n" + flagsParagraph() + "\n\n"
        "## Repo agent\n\n"
        "The loop runs OBSERVE, DECIDE, ACT and LEARN with `--agent-run`, `--agent-status`, `--agent-json` and `--agent-dry-run`; memory is `agent-memory.json`; the line shows hit rate.\n\n"
        "## Build\n\nbuild.bat\n");
    put(root, "CHANGELOG.md", "# Changelog\n\n## 1.0.0 - 2026-12-29\n\n- Start.\n");
    put(root, "docs/VERIFY.md", "# Check Demo\n\nThe current version is `1.0.0`.\n");
    put(root, "src/demo.cpp", "// clean source\n");
    put(root, "src/usage.cpp", usageSource());
    put(root, ".github/workflows/ci.yml",
        "name: ci\non: push\npermissions:\n  contents: read\njobs:\n  build:\n    runs-on: ubuntu-latest\n    timeout-minutes: 10\n    steps:\n      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1\n        with:\n          persist-credentials: false\n");
    put(root, ".github/workflows/windows-release.yml",
        "name: Windows .exe release\non:\n  workflow_dispatch:\npermissions:\n  contents: read\njobs:\n  release:\n"
        "    runs-on: windows-latest\n    timeout-minutes: 60\n    steps:\n"
        "      - run: |\n"
        "          $files = @(\n"
        "            \"dist/CombatWraith-$version-windows-x64.zip\",\n"
        "            \"build/Release/combat-wraith.exe\",\n"
        "            \"dist/CombatWraith-$version-windows-x64/offsets.default.json\",\n"
        "            \"dist/SHA256SUMS.txt\",\n"
        "            \"dist/RELEASE_NOTES.txt\",\n"
        "            \"LICENSE\"\n"
        "          )\n");
    put(root, "offsets.json", "{\"meta\":{\"module\":\"GameAssembly.dll\"},\"player\":{}}\n");
    put(root, "src/offsets_default_embedded.hpp",
        embeddedHeader("{\"meta\":{\"module\":\"GameAssembly.dll\"},\"player\":{}}\n"));
    put(root, "build.bat", "@echo off\n");
    put(root, "run.bat", "@echo off\n");
    put(root, "prepare.bat", "@echo off\n");
    put(root, "CMakeLists.txt", "cmake_minimum_required(VERSION 3.21)\n");
}

Options optionsFor(const fs::path& root, const std::string& memoryName = "agent-memory.json")
{
    Options options;
    options.repoRoot = root.string();
    options.memoryPath = (root / memoryName).string();
    return options;
}

const Observation::Check* findCheck(const Observation& observation, const std::string& name)
{
    for (const Observation::Check& item : observation.checks)
        if (item.name == name) return &item;
    return nullptr;
}

Candidate synthetic(const std::string& kind, const std::string& context, double base = 0.8)
{
    Candidate candidate;
    candidate.id = kind + ":" + context;
    candidate.kind = kind;
    candidate.context = context;
    candidate.title = kind;
    candidate.reason = "test";
    candidate.base = base;
    candidate.score = base * 0.625;
    candidate.expected = "test";
    return candidate;
}

Observation observationWithFailing(std::vector<std::string> names)
{
    Observation observation;
    observation.version = "1.0.0";
    observation.timestamp = wraith::agent::isoNow();
    for (const std::string& name : names) {
        Observation::Check item;
        item.name = name;
        item.ok = false;
        item.detail = name + " failed";
        observation.checks.push_back(item);
    }
    Observation::Check ok;
    ok.name = "version_file";
    ok.ok = true;
    ok.detail = "ok";
    observation.checks.push_back(ok);
    return observation;
}

void testInitialRateAndScore()
{
    const Memory fresh;
    check(near(fresh.rate("fix_readme_flags"), 0.5), "initial rate is 0.5");
    check(near(fresh.hitRate(), 0.0) && fresh.tries() == 0, "hit rate is 0 before any try");

    const Observation observation = observationWithFailing({ "version_readme" });
    const std::vector<Candidate> candidates = wraith::agent::decide(observation, fresh);
    check(!candidates.empty() && candidates.front().kind == "fix_version_docs",
        "the failing version check picks fix_version_docs first");
    check(near(candidates.front().base, 0.9), "the rule base is 0.9");
    check(near(candidates.front().score, 0.9 * 0.625), "the fresh score uses the 0.5 rate");
    check(!candidates.empty() && candidates.back().kind == "record_observation",
        "record_observation is the last candidate when a fix exists");
}

void testLearningChangesChoice()
{
    const Observation observation = observationWithFailing({ "version_readme", "readme_flags" });
    const Memory fresh;
    const std::vector<Candidate> before = wraith::agent::decide(observation, fresh);
    check(before.size() >= 2 && before[0].kind == "fix_version_docs" && before[1].kind == "fix_readme_flags",
        "fresh memory ranks the higher base first");

    Memory learned;
    learned.stats["fix_readme_flags"] = wraith::agent::KindStats{ 4, 0, 4, "" };
    learned.stats["fix_version_docs"] = wraith::agent::KindStats{ 0, 4, 4, "" };
    check(learned.rate("fix_readme_flags") > 0.5, "successes raise the learned rate");
    check(learned.rate("fix_version_docs") < 0.5, "failures lower the learned rate");
    check(near(learned.rate("fix_readme_flags"), 5.0 / 6.0), "the Laplace rate is (wins + 1) / (wins + losses + 2)");

    const std::vector<Candidate> after = wraith::agent::decide(observation, learned);
    check(after.size() >= 2 && after[0].kind == "fix_readme_flags",
        "learned memory makes the reliable action win");
    double freshScore = 0.0, learnedScore = 0.0;
    for (const Candidate& c : before) if (c.kind == "fix_readme_flags") freshScore = c.score;
    for (const Candidate& c : after) if (c.kind == "fix_readme_flags") learnedScore = c.score;
    check(learnedScore > freshScore, "the learned score of the reliable action goes up");
}

void testBlockAndSkip()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    // A flag the CLI rejects outside the Flags list cannot be fixed by the
    // agent, so act fails honestly on every try.
    put(repo.root, "README.md", get(repo.root, "README.md") + "\nTry `--bogus-flag` here.\n");
    const Options options = optionsFor(repo.root);

    const Observation observation = wraith::agent::observe(options);
    const Observation::Check* flags = findCheck(observation, "readme_flags");
    check(flags && !flags->ok && flags->detail.find("--bogus-flag") != std::string::npos,
        "readme_flags names the flag the CLI rejects");

    const CycleReport first = wraith::agent::run_cycle(options);
    check(first.hasChosen && first.chosen.kind == "fix_readme_flags",
        "the first cycle tries fix_readme_flags");
    check(!first.result.ok && first.result.detail.find("outside the Flags list") != std::string::npos,
        "act refuses to edit prose and says why");
    check(first.memory.blocked.empty() && first.memory.tries == 1,
        "one failure does not block the action yet");

    const CycleReport second = wraith::agent::run_cycle(options);
    check(second.hasChosen && second.chosen.kind == "fix_readme_flags",
        "the second cycle tries fix_readme_flags again");
    Memory memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.isBlocked("fix_readme_flags", "readme_flags"), "two failures block the action");
    bool entryOk = false;
    for (const auto& entry : memory.blocked)
        if (entry.kind == "fix_readme_flags" && entry.context == "readme_flags" && entry.failures == 2)
            entryOk = true;
    check(entryOk, "the blocked entry carries 2 failures and its context");
    check(near(memory.rate("fix_readme_flags"), 0.25), "two losses set the learned rate to 0.25");

    const std::string readmeBefore = get(repo.root, "README.md");
    const CycleReport third = wraith::agent::run_cycle(options);
    check(third.hasChosen && third.chosen.kind != "fix_readme_flags",
        "a blocked action is skipped on the next cycle");
    check(third.hasChosen && third.chosen.kind == "record_observation",
        "the next ranked action runs instead");
    check(get(repo.root, "README.md") == readmeBefore, "the skipped action writes nothing");
    memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.history.size() == 3, "every act lands in the history");
    check(memory.blocked.size() == 1, "one blocked entry is kept");
}

void testSuccessClearsBlock()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const Candidate candidate = synthetic("fix_version_docs", "version_readme");

    wraith::agent::learn(candidate, ActionResult{ false, false, "boom" }, options);
    wraith::agent::learn(candidate, ActionResult{ false, false, "boom" }, options);
    Memory memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.isBlocked("fix_version_docs", "version_readme"), "two failures block the pair");

    const MemorySummary cleared = wraith::agent::learn(candidate,
        ActionResult{ true, false, "fixed" }, options);
    memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.blocked.empty() && !memory.isBlocked("fix_version_docs", "version_readme"),
        "a success clears the block");
    check(memory.stats["fix_version_docs"].wins == 1 && memory.stats["fix_version_docs"].losses == 2
            && memory.stats["fix_version_docs"].tries == 3,
        "stats count wins, losses and tries");
    check(near(cleared.hitRate, 1.0 / 3.0), "hit rate is total wins over total tries");
    check(near(memory.rate("fix_version_docs"), 0.4), "rate after one win and two losses is 0.4");

    // Other actions in between do not reset the failure streak of this pair.
    const Candidate other = synthetic("fix_readme_flags", "readme_flags");
    const Options second = optionsFor(repo.root, "second-memory.json");
    wraith::agent::learn(candidate, ActionResult{ false, false, "first" }, second);
    wraith::agent::learn(other, ActionResult{ true, false, "other" }, second);
    wraith::agent::learn(candidate, ActionResult{ false, false, "second" }, second);
    memory = wraith::agent::loadMemory(second.memoryPath);
    check(memory.isBlocked("fix_version_docs", "version_readme"),
        "two failures of the same pair block it even with another action between");
}

void testPersistence()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const Candidate candidate = synthetic("fix_readme_flags", "readme_flags");
    wraith::agent::learn(candidate, ActionResult{ true, true, "updated" }, options);
    const Memory first = wraith::agent::loadMemory(options.memoryPath);
    check(first.history.size() == 1 && first.stats.at("fix_readme_flags").wins == 1,
        "learn writes agent-memory.json");
    const Memory second = wraith::agent::loadMemory(options.memoryPath);
    check(second.stats == first.stats && second.history.size() == first.history.size()
            && second.history[0].detail == "updated",
        "memory reloads with the same stats and history");
    const MemorySummary summary = wraith::agent::status(options);
    check(summary.tries == 1 && summary.wins == 1 && summary.hasLast
            && summary.last.kind == "fix_readme_flags",
        "status reads the saved memory");
}

void testDryRunAndRealCycle()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    put(repo.root, ".github/version", "2.0.0\n");
    const std::string readmeBefore = get(repo.root, "README.md");
    const std::string verifyBefore = get(repo.root, "docs/VERIFY.md");
    const std::string changelogBefore = get(repo.root, "CHANGELOG.md");

    Options dry = optionsFor(repo.root);
    dry.dryRun = true;
    const CycleReport report = wraith::agent::run_cycle(dry);
    check(report.hasChosen && report.chosen.kind == "fix_version_docs"
            && report.chosen.context == "version_readme",
        "dry run decides the README version fix");
    check(report.result.ok && !report.result.changed
            && report.result.detail.find("dry run") != std::string::npos,
        "dry run reports without acting");
    check(get(repo.root, "README.md") == readmeBefore, "dry run leaves README.md alone");
    check(!exists(dry.memoryPath), "dry run writes no memory file");
    check(report.memory.tries == 0, "dry run does not learn");
    check(report.reportLine.find("agent: fix README version") == 0,
        "dry run prints the chosen action line");

    const Options options = optionsFor(repo.root);
    const Candidate readmeCandidate = report.chosen;
    const ActionResult would = wraith::agent::act(readmeCandidate, dry);
    check(would.ok && would.changed && would.detail.find("would update") == 0,
        "act in dry run says what would change");
    check(get(repo.root, "README.md") == readmeBefore, "act in dry run writes nothing");

    const CycleReport first = wraith::agent::run_cycle(options);
    check(first.hasChosen && first.chosen.kind == "fix_version_docs" && first.result.ok && first.result.changed,
        "the real cycle fixes README.md");
    check(get(repo.root, "README.md").find("Release [2.0.0]") != std::string::npos
            && get(repo.root, "README.md").find("CombatWraith-2.0.0-windows-x64.zip") != std::string::npos,
        "README.md now names version 2.0.0");
    check(exists(options.memoryPath), "the real cycle writes agent-memory.json");
    Memory memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.history.size() == 1 && memory.history[0].ok
            && memory.stats["fix_version_docs"].wins == 1,
        "the real cycle learns a win");

    const ActionResult again = wraith::agent::act(readmeCandidate, options);
    check(again.ok && !again.changed, "the same action is idempotent the second time");

    const CycleReport second = wraith::agent::run_cycle(options);
    check(second.hasChosen && second.chosen.context == "version_verify" && second.result.ok,
        "the next cycle fixes docs/VERIFY.md");
    check(get(repo.root, "docs/VERIFY.md").find("current version is `2.0.0`") != std::string::npos,
        "docs/VERIFY.md now names version 2.0.0");

    const CycleReport third = wraith::agent::run_cycle(options);
    check(third.hasChosen && third.chosen.context == "version_changelog" && third.result.ok,
        "the next cycle adds the CHANGELOG.md heading");
    check(get(repo.root, "CHANGELOG.md").find("## 2.0.0 - ") != std::string::npos,
        "CHANGELOG.md starts with version 2.0.0");

    const CycleReport fourth = wraith::agent::run_cycle(options);
    check(fourth.hasChosen && fourth.chosen.kind == "record_observation"
            && fourth.chosen.title == "nothing to do" && fourth.result.ok && !fourth.result.changed,
        "a clean repo picks nothing to do and still records the cycle");
    memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.history.size() == 4 && memory.tries() == 4, "every cycle is kept in memory");
    const Observation clean = wraith::agent::observe(options);
    check(findCheck(clean, "version_readme")->ok && findCheck(clean, "version_verify")->ok
            && findCheck(clean, "version_changelog")->ok,
        "version checks pass after the fixes");
    check(get(repo.root, "docs/VERIFY.md") != verifyBefore, "docs/VERIFY.md was rewritten");
    check(get(repo.root, "CHANGELOG.md") != changelogBefore, "CHANGELOG.md was rewritten");
}

void testReadmeFlagsFix()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    std::string readme = get(repo.root, "README.md");
    const std::string needle = "`--shot-size`, ";
    const std::size_t pos = readme.find(needle);
    check(pos != std::string::npos, "fixture README lists --shot-size in the Flags line");
    readme.erase(pos, needle.size());
    put(repo.root, "README.md", readme);
    const Options options = optionsFor(repo.root);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* flags = findCheck(before, "readme_flags");
    check(flags && !flags->ok && flags->detail.find("--shot-size") != std::string::npos,
        "readme_flags reports the missing flag");

    Options dry = options;
    dry.dryRun = true;
    const ActionResult would = wraith::agent::act(synthetic("fix_readme_flags", "readme_flags", 0.85), dry);
    check(would.ok && would.changed && get(repo.root, "README.md") == readme,
        "the README flags fix honors dry run");

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "fix_readme_flags" && report.result.ok && report.result.changed,
        "the cycle rewrites the README Flags line");
    const Observation after = wraith::agent::observe(options);
    check(findCheck(after, "readme_flags")->ok, "readme_flags passes after the fix");
    const std::string fixed = get(repo.root, "README.md");
    const ActionResult again = wraith::agent::act(report.chosen, options);
    check(again.ok && !again.changed && get(repo.root, "README.md") == fixed,
        "the README flags fix is idempotent");
}

void testWorkflowTimeoutFix()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    std::string workflow = get(repo.root, ".github/workflows/ci.yml");
    const std::string timeout = "    timeout-minutes: 10\n";
    const std::size_t pos = workflow.find(timeout);
    check(pos != std::string::npos, "fixture workflow has a timeout");
    workflow.erase(pos, timeout.size());
    put(repo.root, ".github/workflows/ci.yml", workflow);
    const Options options = optionsFor(repo.root);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* hygiene = findCheck(before, "workflow_hygiene");
    check(hygiene && !hygiene->ok && hygiene->detail.find("no timeout-minutes") != std::string::npos,
        "workflow_hygiene names the job without a timeout");
    const std::vector<Candidate> candidates = wraith::agent::decide(before, Memory{});
    const Candidate* timeoutCandidate = nullptr;
    for (const Candidate& c : candidates)
        if (c.kind == "fix_workflow_timeout") timeoutCandidate = &c;
    check(timeoutCandidate && timeoutCandidate->context == ".github/workflows/ci.yml",
        "decide picks the workflow file as the context");

    Options dry = options;
    dry.dryRun = true;
    const ActionResult would = wraith::agent::act(*timeoutCandidate, dry);
    check(would.ok && would.changed && get(repo.root, ".github/workflows/ci.yml") == workflow,
        "the workflow fix honors dry run");

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "fix_workflow_timeout" && report.result.ok && report.result.changed,
        "the cycle adds the missing timeout");
    const std::string fixed = get(repo.root, ".github/workflows/ci.yml");
    check(fixed.find("    timeout-minutes: 60\n") != std::string::npos,
        "the job gets timeout-minutes: 60");
    check(findCheck(wraith::agent::observe(options), "workflow_hygiene")->ok,
        "workflow_hygiene passes after the fix");
    const ActionResult again = wraith::agent::act(report.chosen, options);
    check(again.ok && !again.changed, "the workflow timeout fix is idempotent");

    // 1.70.0: a checkout that keeps the token gets its own safe fix.
    std::string noToken = get(repo.root, ".github/workflows/ci.yml");
    const std::string persist = "          persist-credentials: false\n";
    const std::size_t at = noToken.find(persist);
    noToken.erase(at, persist.size());
    put(repo.root, ".github/workflows/ci.yml", noToken);
    const Observation second = wraith::agent::observe(options);
    const Observation::Check* tokenCheck = findCheck(second, "workflow_hygiene");
    check(tokenCheck && !tokenCheck->ok && tokenCheck->detail.find("checkout keeps the token") != std::string::npos,
        "workflow_hygiene catches a checkout that keeps the token");
    const std::vector<Candidate> secondCandidates = wraith::agent::decide(second, Memory{});
    const Candidate* tokenCandidate = nullptr;
    bool hasTimeoutFix = false;
    for (const Candidate& c : secondCandidates) {
        if (c.kind == "fix_workflow_token") tokenCandidate = &c;
        if (c.kind == "fix_workflow_timeout") hasTimeoutFix = true;
    }
    check(tokenCandidate && tokenCandidate->context == ".github/workflows/ci.yml",
        "decide picks fix_workflow_token for the workflow file");
    check(!hasTimeoutFix, "no timeout action is offered for a token problem");

    Options tokenDry = options;
    tokenDry.dryRun = true;
    const std::string beforeTokenFix = get(repo.root, ".github/workflows/ci.yml");
    const ActionResult tokenWould = wraith::agent::act(*tokenCandidate, tokenDry);
    check(tokenWould.ok && tokenWould.changed && get(repo.root, ".github/workflows/ci.yml") == beforeTokenFix,
        "the workflow token fix honors dry run");

    const CycleReport tokenReport = wraith::agent::run_cycle(options);
    check(tokenReport.hasChosen && tokenReport.chosen.kind == "fix_workflow_token"
            && tokenReport.result.ok && tokenReport.result.changed,
        "the cycle restores persist-credentials: false");
    const std::string tokenFixed = get(repo.root, ".github/workflows/ci.yml");
    check(tokenFixed.find("        with:\n          persist-credentials: false\n") != std::string::npos,
        "persist-credentials: false lands under the existing with block");
    check(findCheck(wraith::agent::observe(options), "workflow_hygiene")->ok,
        "workflow_hygiene passes after the token fix");
    const ActionResult tokenAgain = wraith::agent::act(tokenReport.chosen, options);
    check(tokenAgain.ok && !tokenAgain.changed, "the workflow token fix is idempotent");
}

void testWorkflowTokenWithoutWith()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    put(repo.root, ".github/workflows/ci.yml",
        "name: ci\non: push\npermissions:\n  contents: read\njobs:\n  build:\n    runs-on: ubuntu-latest\n    timeout-minutes: 10\n"
        "    steps:\n      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1\n");
    const Options options = optionsFor(repo.root);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* hygiene = findCheck(before, "workflow_hygiene");
    check(hygiene && !hygiene->ok && hygiene->detail.find("checkout keeps the token") != std::string::npos,
        "workflow_hygiene catches a checkout with no with block");
    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "fix_workflow_token" && report.result.ok && report.result.changed,
        "the cycle adds a with block to the bare checkout");
    const std::string fixed = get(repo.root, ".github/workflows/ci.yml");
    check(fixed.find("      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1\n"
                     "        with:\n          persist-credentials: false\n") != std::string::npos,
        "the bare checkout gets with: and persist-credentials: false at the right indent");
    check(findCheck(wraith::agent::observe(options), "workflow_hygiene")->ok,
        "workflow_hygiene passes after the bare checkout fix");
}

void testAgentDocsFix()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    std::string readme = get(repo.root, "README.md");
    const std::size_t start = readme.find("## Repo agent");
    const std::size_t end = readme.find("## Build");
    check(start != std::string::npos && end != std::string::npos, "fixture README has the agent section");
    readme.erase(start, end - start);
    put(repo.root, "README.md", readme);
    const Options options = optionsFor(repo.root);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* docs = findCheck(before, "agent_docs");
    check(docs && !docs->ok, "agent_docs fails when the section is missing");

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "fix_agent_docs" && report.result.ok && report.result.changed,
        "the cycle adds the Repo agent section");
    check(findCheck(wraith::agent::observe(options), "agent_docs")->ok,
        "agent_docs passes after the fix");
    const std::string fixed = get(repo.root, "README.md");
    const ActionResult again = wraith::agent::act(report.chosen, options);
    check(again.ok && !again.changed && get(repo.root, "README.md") == fixed,
        "the agent docs fix is idempotent");
}

void testMemoryRepairResetAndCap()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    put(repo.root, "agent-memory.json", "{not json");
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* memoryCheck = findCheck(before, "agent_memory");
    check(memoryCheck && !memoryCheck->ok, "agent_memory fails on a broken file");

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "repair_agent_memory" && report.result.ok && report.result.changed,
        "the cycle repairs the broken memory");
    check(report.result.detail.find("archived broken memory") != std::string::npos,
        "the broken memory is archived, not deleted");
    int archives = 0;
    for (const fs::directory_entry& entry : fs::directory_iterator(repo.root))
        if (entry.path().filename().string().find("agent-memory.archive-") == 0) ++archives;
    check(archives == 1, "one archive file is written");
    Memory memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.history.size() == 1 && memory.stats["repair_agent_memory"].wins == 1,
        "the repaired memory records the repair win");
    check(findCheck(wraith::agent::observe(options), "agent_memory")->ok,
        "agent_memory passes after the repair");

    // History is capped at 200 newest entries.
    Memory big;
    for (int i = 0; i < 200; ++i) {
        wraith::agent::HistoryEntry entry;
        entry.ts = "t" + std::to_string(i);
        entry.kind = "record_observation";
        entry.context = "repo";
        entry.ok = true;
        entry.detail = "old";
        big.history.push_back(entry);
    }
    const std::string capPath = (repo.root / "cap-memory.json").string();
    wraith::agent::saveMemory(capPath, big);
    Options capOptions = options;
    capOptions.memoryPath = capPath;
    const Candidate record = synthetic("record_observation", "repo", 0.2);
    const MemorySummary capped = wraith::agent::learn(record, ActionResult{ true, false, "new" }, capOptions);
    memory = wraith::agent::loadMemory(capPath);
    check(memory.history.size() == 200 && memory.history.front().ts == "t1"
            && memory.history.back().detail == "new",
        "history keeps the 200 newest entries");
    check(capped.tries == 1, "the capped summary counts the new try");

    // reset-memory archives the current file and starts fresh.
    std::string archived, error;
    check(wraith::agent::resetMemory(options, archived, error) && !archived.empty() && error.empty(),
        "reset-memory archives the memory file");
    check(exists(archived), "the archive file exists");
    Memory fresh = wraith::agent::loadMemory(options.memoryPath);
    check(fresh.history.empty() && fresh.stats.empty() && fresh.blocked.empty(),
        "reset-memory starts from an empty memory");
}

void testStatusTextAndJson()
{
    MemorySummary summary;
    summary.hitRate = 4.0 / 6.0;
    summary.wins = 4;
    summary.tries = 6;
    summary.blocked.push_back(wraith::agent::BlockedEntry{ "fix_version_docs", "version_readme", 2, "2026-12-29T00:00:00Z" });
    const std::string line = wraith::agent::formatLine("fix version docs", summary);
    check(line == "agent: fix version docs · hit rate 67% (4/6) · 1 blocked",
        "the report line follows the shared format");

    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const Candidate candidate = synthetic("fix_readme_flags", "readme_flags");
    wraith::agent::learn(candidate, ActionResult{ true, true, "updated README Flags" }, options);

    const MemorySummary status = wraith::agent::status(options);
    const std::string statusJson = wraith::agent::formatStatusJson(status);
    const nlohmann::json parsedStatus = nlohmann::json::parse(statusJson);
    check(parsedStatus.contains("hit_rate") && parsedStatus.contains("per_kind")
            && parsedStatus.contains("blocked") && parsedStatus.contains("last")
            && parsedStatus["last"]["kind"] == "fix_readme_flags",
        "status JSON carries hit_rate, per_kind, blocked and last");
    const std::string statusText = wraith::agent::formatStatusText(status);
    check(statusText.find("agent: fix README flags · hit rate 100% (1/1) · 0 blocked") == 0
            && statusText.find("kinds:") != std::string::npos
            && statusText.find("blocked: none") != std::string::npos,
        "status text names the line, kinds and blocked count");
    check(wraith::agent::statusLine(options.memoryPath).find("agent: fix README flags") == 0,
        "statusLine reads the memory file for the menu");

    Options dry = options;
    dry.dryRun = true;
    const CycleReport dryReport = wraith::agent::run_cycle(dry);
    const std::string cycleJson = wraith::agent::formatCycleJson(dryReport);
    const nlohmann::json parsedCycle = nlohmann::json::parse(cycleJson);
    check(parsedCycle.contains("observation") && parsedCycle.contains("candidates")
            && parsedCycle.contains("chosen") && parsedCycle.contains("result")
            && parsedCycle.contains("memory") && parsedCycle.contains("report_line"),
        "cycle JSON carries the full report");
    check(parsedCycle["observation"].contains("version") && parsedCycle["observation"].contains("tests")
            && parsedCycle["observation"].contains("checks") && parsedCycle["observation"].contains("ci")
            && parsedCycle["observation"].contains("errors") && parsedCycle["observation"].contains("deps")
            && parsedCycle["observation"].contains("timestamp"),
        "observation JSON carries version, tests, checks, ci, errors, deps and timestamp");
}

void testChecksCatchProblems()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const std::string spanish = std::string("The arch") + "ivo is here\n";
    put(repo.root, "docs/note.md", spanish);
    const std::string gradient = std::string("AddRect") + "Filled" + "MultiColor";
    put(repo.root, "src/bad.cpp", "// " + gradient + "(a, b, c);\n");
    put(repo.root, "offsets.json", "{broken");
    put(repo.root, "package.json", "{\"devDependencies\":{\"playwright\":\"^1.66.0\"}}\n");
    const Options options = optionsFor(repo.root);
    const Observation observation = wraith::agent::observe(options);
    const Observation::Check* english = findCheck(observation, "english");
    check(english && !english->ok && english->detail.find("docs/note.md") != std::string::npos,
        "english catches a Spanish word in docs");
    const Observation::Check* style = findCheck(observation, "ui_style");
    check(style && !style->ok && style->detail.find("src/bad.cpp") != std::string::npos,
        "ui_style catches a banned draw in src");
    const Observation::Check* offsets = findCheck(observation, "offsets_json");
    check(offsets && !offsets->ok, "offsets_json catches a broken offsets file");
    check(observation.deps.outdated == 1 && observation.deps.missing == 1 && observation.deps.pinned == 1,
        "deps counts the range, missing package and pinned action");
    check(findCheck(observation, "deps_manifest")->ok
            && findCheck(observation, "deps_manifest")->detail.find("missing 1") != std::string::npos,
        "deps_manifest passes and names the dependency counts");
    const std::vector<Candidate> candidates = wraith::agent::decide(observation, Memory{});
    bool recordReview = false;
    for (const Candidate& c : candidates)
        if (c.kind == "record_observation" && c.title == "review failing checks") recordReview = true;
    check(recordReview, "a failing check with no safe fix is reported for review");
    check(observation.errors.size() >= 3 && observation.errors.size() <= 10,
        "errors keep up to 10 recent problems");
}

void testSavedTestLog()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    put(repo.root, "build/Testing/Temporary/LastTest.log",
        "1/2 Testing: alpha\n1/2 Test: alpha\nOutput:\nall good\nTest Passed.\n"
        "2/2 Testing: beta\n2/2 Test: beta\nOutput:\nFAIL beta check\nTest Failed.\n");
    const Options options = optionsFor(repo.root);
    const Observation observation = wraith::agent::observe(options);
    check(observation.tests.total == 2 && observation.tests.passed == 1
            && observation.tests.failed == 1 && observation.tests.skipped == 0
            && observation.tests.command == "ctest (saved log)",
        "the saved ctest log feeds the tests counts");
    bool named = false;
    for (const std::string& error : observation.errors)
        if (error == "beta failed") named = true;
    check(named, "the saved ctest log names the failing test");
    check(observation.ci == "unknown", "ci stays unknown without a run status");
}

void testContextAndRecencyLearning()
{
    const Observation observation = observationWithFailing({ "version_readme", "version_verify" });
    Memory memory;
    memory.stats["fix_version_docs"] = wraith::agent::KindStats{ 1, 1, 2, "" };
    memory.contexts["fix_version_docs|version_readme"] = wraith::agent::KindStats{ 0, 3, 3, "" };
    memory.contexts["fix_version_docs|version_verify"] = wraith::agent::KindStats{ 3, 0, 3, "" };
    check(near(memory.contextRate("fix_version_docs", "version_readme"), 1.0 / 5.0),
        "context rate is the Laplace rate of the kind|context pair");
    check(near(memory.contextRate("fix_version_docs", "version_verify"), 4.0 / 5.0),
        "context rate rewards a context that worked");
    check(near(memory.contextRate("fix_version_docs", "version_changelog"), 0.5),
        "a new context starts at 0.5");
    const double kindRate = (2.0 * memory.rate("fix_version_docs")
        + memory.recentRate("fix_version_docs")) / 3.0;
    const double contextMix = (memory.contextRate("fix_version_docs", "version_verify")
        + memory.recentContextRate("fix_version_docs", "version_verify")) / 2.0;
    const double contextWeight = memory.contexts["fix_version_docs|version_verify"].confidence();
    const double expected = kindRate * (1.0 - contextWeight) + contextMix * contextWeight;
    check(near(memory.effectiveRate("fix_version_docs", "version_verify"), expected),
        "effective rate blends kind, recency and context rates");
    Memory low;
    low.stats["fix_version_docs"] = wraith::agent::KindStats{ 1, 1, 2, "" };
    low.contexts["fix_version_docs|version_readme"] = wraith::agent::KindStats{ 1, 0, 1, "" };
    const double lowKind = (2.0 * low.rate("fix_version_docs") + low.recentRate("fix_version_docs")) / 3.0;
    const double lowMix = (low.contextRate("fix_version_docs", "version_readme")
        + low.recentContextRate("fix_version_docs", "version_readme")) / 2.0;
    const double lowWeight = low.contexts["fix_version_docs|version_readme"].confidence();
    check(near(low.effectiveRate("fix_version_docs", "version_readme"),
            lowKind * (1.0 - lowWeight) + lowMix * lowWeight)
            && near(lowWeight, 1.0 / 3.0),
        "context signals count by context confidence");
    const std::vector<Candidate> candidates = wraith::agent::decide(observation, memory);
    check(candidates.size() >= 2 && candidates[0].kind == "fix_version_docs"
            && candidates[0].context == "version_verify",
        "context-aware memory picks the context that worked before");
    double readmeScore = 0.0, verifyScore = 0.0;
    for (const Candidate& c : candidates) {
        if (c.kind != "fix_version_docs") continue;
        if (c.context == "version_readme") readmeScore = c.score;
        if (c.context == "version_verify") verifyScore = c.score;
    }
    check(verifyScore > readmeScore, "the good context beats the higher base of the bad context");

    Memory recency;
    recency.stats["fix_readme_flags"] = wraith::agent::KindStats{ 0, 4, 4, "" };
    for (int i = 0; i < 4; ++i) {
        wraith::agent::HistoryEntry entry;
        entry.ts = "t" + std::to_string(i);
        entry.kind = "fix_readme_flags";
        entry.context = "readme_flags";
        entry.ok = false;
        entry.detail = "old";
        recency.history.push_back(entry);
    }
    for (int i = 0; i < 3; ++i) {
        wraith::agent::HistoryEntry entry;
        entry.ts = "w" + std::to_string(i);
        entry.kind = "fix_readme_flags";
        entry.context = "readme_flags";
        entry.ok = true;
        entry.detail = "new";
        recency.history.push_back(entry);
    }
    check(recency.recentRate("fix_readme_flags") > recency.rate("fix_readme_flags") + 0.25,
        "newest outcomes pull the recent rate above the old kind rate");
    double weightedWins = 0.0, weightedLosses = 0.0, weight = 1.0;
    for (int i = 0; i < 7; ++i) {
        if (i < 3) weightedWins += weight;
        else weightedLosses += weight;
        weight *= 0.8;
    }
    check(near(recency.recentRate("fix_readme_flags"),
            (weightedWins + 1.0) / (weightedWins + weightedLosses + 2.0)),
        "recent rate weights outcomes by 0.8 per step");
    check(near(recency.recentRate("fix_agent_docs"), recency.rate("fix_agent_docs")),
        "a kind with no history falls back to its Laplace rate");
}

void testStreakAndConfidence()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const Candidate candidate = synthetic("fix_version_docs", "version_readme");
    wraith::agent::learn(candidate, ActionResult{ false, false, "one" }, options);
    Memory memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.stats["fix_version_docs"].streak == 1
            && memory.contexts["fix_version_docs|version_readme"].streak == 1,
        "one loss starts a streak of 1 for the kind and the context");
    wraith::agent::learn(candidate, ActionResult{ false, false, "two" }, options);
    memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.stats["fix_version_docs"].streak == 2
            && memory.contexts["fix_version_docs|version_readme"].streak == 2,
        "two losses raise the streak to 2");
    check(memory.isBlocked("fix_version_docs", "version_readme"), "two losses block the pair");
    const MemorySummary failed = wraith::agent::status(options);
    check(near(failed.confidence, 2.0 / 4.0), "confidence is tries / (tries + 2)");
    const nlohmann::json failedJson = nlohmann::json::parse(wraith::agent::formatStatusJson(failed));
    check(failedJson.contains("confidence") && near(failedJson["confidence"].get<double>(), 0.5)
            && failedJson["per_kind"]["fix_version_docs"]["streak"] == 2
            && failedJson["contexts"].contains("fix_version_docs|version_readme")
            && failedJson["contexts"]["fix_version_docs|version_readme"]["streak"] == 2,
        "status JSON carries confidence, streak and contexts");
    const std::string failedText = wraith::agent::formatStatusText(failed);
    const std::size_t ctxPos = failedText.find("fix_version_docs|version_readme:");
    const std::size_t ctxEnd = ctxPos == std::string::npos ? std::string::npos : failedText.find('\n', ctxPos);
    check(failedText.find("confidence: 50%") != std::string::npos
            && failedText.find("streak 2") != std::string::npos
            && failedText.find("contexts:") != std::string::npos
            && ctxPos != std::string::npos && ctxEnd != std::string::npos
            && failedText.substr(ctxPos, ctxEnd - ctxPos).find("confidence 50%") != std::string::npos,
        "status text shows confidence, streaks and contexts");

    wraith::agent::learn(candidate, ActionResult{ true, false, "three" }, options);
    memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.stats["fix_version_docs"].streak == 0
            && memory.contexts["fix_version_docs|version_readme"].streak == 0,
        "a win resets the kind and context streaks");
    check(memory.stats["fix_version_docs"].wins == 1 && memory.stats["fix_version_docs"].losses == 2,
        "the win still counts in the kind stats");
    const MemorySummary won = wraith::agent::status(options);
    check(near(won.confidence, 3.0 / 5.0), "confidence after three tries is 3 / 5");
}

void testBlockPrunedWhenCheckPasses()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const std::string cleanReadme = get(repo.root, "README.md");
    put(repo.root, "README.md", cleanReadme + "\nTry `--bogus-flag` here.\n");
    const Candidate candidate = synthetic("fix_readme_flags", "readme_flags");
    wraith::agent::learn(candidate, ActionResult{ false, false, "boom" }, options);
    wraith::agent::learn(candidate, ActionResult{ false, false, "boom" }, options);
    Memory memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.isBlocked("fix_readme_flags", "readme_flags"), "the fixture starts with a blocked fix");

    const CycleReport whileFailing = wraith::agent::run_cycle(options);
    check(whileFailing.hasChosen && whileFailing.chosen.kind == "record_observation",
        "a still failing check keeps its blocked fix skipped");
    memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.isBlocked("fix_readme_flags", "readme_flags") && memory.blocked.size() == 1,
        "the block stays while the check fails");

    put(repo.root, "README.md", cleanReadme);
    const CycleReport afterPass = wraith::agent::run_cycle(options);
    check(afterPass.hasChosen && afterPass.chosen.kind == "record_observation" && afterPass.result.ok,
        "the cycle picks nothing to do once the check passes");
    memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.blocked.empty(), "a passing check prunes the stale block from memory");
    check(afterPass.memory.blocked.empty(), "the cycle report shows the pruned block list");
    check(memory.history.size() == 4, "the cycle still records its observation");
}

void testOffsetsEmbeddedFix()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const Observation clean = wraith::agent::observe(options);
    const Observation::Check* ok = findCheck(clean, "offsets_embedded");
    check(ok && ok->ok, "offsets_embedded passes on a clean fixture");
    const std::string newOffsets = "{\"meta\":{\"module\":\"GameAssembly.dll\"},\"player\":{\"health\":16}}\n";
    put(repo.root, "offsets.json", newOffsets);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* stale = findCheck(before, "offsets_embedded");
    check(stale && !stale->ok && stale->detail.find("does not match offsets.json") != std::string::npos,
        "offsets_embedded catches a stale embedded header");
    const std::vector<Candidate> candidates = wraith::agent::decide(before, Memory{});
    const Candidate* fix = nullptr;
    for (const Candidate& c : candidates) if (c.kind == "fix_offsets_embedded") fix = &c;
    check(fix && fix->context == "offsets_embedded" && near(fix->base, 0.8),
        "decide offers fix_offsets_embedded with base 0.8");

    Options dry = options;
    dry.dryRun = true;
    const std::string headerBefore = get(repo.root, "src/offsets_default_embedded.hpp");
    const ActionResult would = wraith::agent::act(*fix, dry);
    check(would.ok && would.changed && get(repo.root, "src/offsets_default_embedded.hpp") == headerBefore,
        "the embedded offsets fix honors dry run");

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "fix_offsets_embedded"
            && report.result.ok && report.result.changed,
        "the cycle updates the embedded offsets header");
    const std::string header = get(repo.root, "src/offsets_default_embedded.hpp");
    check(header.find("R\"WRAITH_OFFSETS(" + newOffsets + ")WRAITH_OFFSETS\"") != std::string::npos,
        "the embedded block now equals offsets.json");
    check(findCheck(wraith::agent::observe(options), "offsets_embedded")->ok,
        "offsets_embedded passes after the fix");
    const ActionResult again = wraith::agent::act(report.chosen, options);
    check(again.ok && !again.changed, "the embedded offsets fix is idempotent");

    put(repo.root, "src/offsets_default_embedded.hpp", "// no markers here\n");
    const ActionResult broken = wraith::agent::act(*fix, options);
    check(!broken.ok && broken.detail.find("no WRAITH_OFFSETS block") != std::string::npos,
        "act fails honestly when the header has no offsets block");
}

void testDocLinksCheck()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    put(repo.root, "docs/VERIFY.md",
        get(repo.root, "docs/VERIFY.md") + "\nMore notes live in `docs/RESEARCH-R1.md`.\n");
    const Options options = optionsFor(repo.root);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* links = findCheck(before, "doc_links");
    check(links && !links->ok && links->detail.find("docs/RESEARCH-R1.md") != std::string::npos,
        "doc_links names a docs path that does not exist");
    const std::vector<Candidate> candidates = wraith::agent::decide(before, Memory{});
    bool hasFix = false;
    for (const Candidate& c : candidates)
        if (c.kind != "record_observation") hasFix = true;
    check(!hasFix, "no auto fix is offered for a broken docs link");
    put(repo.root, "docs/RESEARCH-R1.md", "# Notes\n");
    const Observation after = wraith::agent::observe(options);
    const Observation::Check* fixed = findCheck(after, "doc_links");
    check(fixed && fixed->ok && fixed->detail.find("docs links exist") != std::string::npos,
        "doc_links passes once the docs file exists");
}

void testOldMemoryCompatibility()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root, "old-memory.json");
    put(repo.root, "old-memory.json",
        "{\n"
        "  \"version\": 1,\n"
        "  \"stats\": {\n"
        "    \"record_observation\": {\"wins\": 1, \"losses\": 0, \"tries\": 1, \"last\": \"2026-12-29T22:00:00Z\"}\n"
        "  },\n"
        "  \"blocked\": [],\n"
        "  \"history\": [\n"
        "    {\"ts\": \"2026-12-29T22:00:00Z\", \"kind\": \"record_observation\", \"context\": \"repo\","
        " \"score\": 0.2, \"ok\": true, \"detail\": \"cycle saved to memory\"}\n"
        "  ]\n"
        "}\n");
    const Memory old = wraith::agent::loadMemory(options.memoryPath);
    check(old.stats.size() == 1 && old.stats.at("record_observation").wins == 1
            && old.stats.at("record_observation").streak == 0 && old.contexts.empty(),
        "a 1.69 memory file loads without contexts or streak");
    const double oldRecent = old.recentRate("record_observation");
    check(near(old.rate("record_observation"), 2.0 / 3.0)
            && oldRecent >= 0.5 && oldRecent <= 2.0 / 3.0
            && near(old.effectiveRate("record_observation", "repo"),
                (2.0 * (2.0 / 3.0) + oldRecent) / 3.0),
        "a 1.69 memory keeps its learned rate and has no context bias yet");
    const nlohmann::json doc = nlohmann::json::parse(wraith::agent::memoryToText(old));
    check(doc.contains("contexts") && doc["contexts"].is_object()
            && doc["stats"]["record_observation"].contains("streak"),
        "saving memory writes the 1.70 fields");
    const std::string path2 = (repo.root / "roundtrip-memory.json").string();
    wraith::agent::saveMemory(path2, old);
    const Memory round = wraith::agent::loadMemory(path2);
    check(round.stats == old.stats && round.contexts == old.contexts
            && round.history.size() == old.history.size(),
        "memory with the new fields round-trips cleanly");

    Memory bad;
    bad.stats["record_observation"] = wraith::agent::KindStats{ 1, 0, 1, "" };
    wraith::agent::saveMemory(path2, bad);
    std::string text = get(repo.root, "roundtrip-memory.json");
    const std::string needle = "\"streak\": 0";
    const std::size_t pos = text.find(needle);
    check(pos != std::string::npos, "saved memory writes a streak field");
    text.replace(pos, needle.size(), "\"streak\": -1");
    put(repo.root, "roundtrip-memory.json", text);
    const Memory rejected = wraith::agent::loadMemory(path2);
    check(rejected.stats.empty() && rejected.history.empty(),
        "a negative streak is rejected and memory falls back to fresh");
}

void testReadmeAssetsCheckAndFix()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const Observation clean = wraith::agent::observe(options);
    const Observation::Check* ok = findCheck(clean, "readme_assets");
    check(ok && ok->ok, "readme_assets passes on a clean fixture");

    std::string readme = get(repo.root, "README.md");
    const std::string license = "`LICENSE`, ";
    const std::size_t pos = readme.find(license);
    check(pos != std::string::npos, "fixture README lists LICENSE in the release line");
    readme.erase(pos, license.size());
    put(repo.root, "README.md", readme);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* assets = findCheck(before, "readme_assets");
    check(assets && !assets->ok && assets->detail.find("LICENSE") != std::string::npos,
        "readme_assets names the missing release asset");
    const std::vector<Candidate> candidates = wraith::agent::decide(before, Memory{});
    const Candidate* fix = nullptr;
    for (const Candidate& c : candidates) if (c.kind == "fix_readme_assets") fix = &c;
    check(fix && fix->context == "readme_assets" && near(fix->base, 0.65),
        "decide offers fix_readme_assets with base 0.65");

    Options dry = options;
    dry.dryRun = true;
    const std::string beforeText = get(repo.root, "README.md");
    const ActionResult would = wraith::agent::act(*fix, dry);
    check(would.ok && would.changed && get(repo.root, "README.md") == beforeText,
        "the README assets fix honors dry run");

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "fix_readme_assets"
            && report.result.ok && report.result.changed,
        "the cycle restores the README release assets");
    const std::string fixed = get(repo.root, "README.md");
    check(fixed.find("`LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`") != std::string::npos
            && fixed.find("The zip carries `combat-wraith.exe` plus `offsets.default.json`.") != std::string::npos,
        "the README release line lists all six assets again and keeps the rest of the line");
    check(findCheck(wraith::agent::observe(options), "readme_assets")->ok,
        "readme_assets passes after the fix");
    const ActionResult again = wraith::agent::act(report.chosen, options);
    check(again.ok && !again.changed, "the README assets fix is idempotent");

    put(repo.root, "README.md", "# demo\n\nRelease [1.0.0](x) has no list.\n");
    const ActionResult noList = wraith::agent::act(*fix, options);
    check(!noList.ok && noList.detail.find("no carries list") != std::string::npos,
        "act fails honestly when the release line has no carries list");
}

void testReleaseWorkflowAssetsCheck()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    check(findCheck(wraith::agent::observe(options), "release_workflow_assets")->ok,
        "release_workflow_assets passes on a clean fixture");

    std::string workflow = get(repo.root, ".github/workflows/windows-release.yml");
    const std::string line = "            \"dist/SHA256SUMS.txt\",\n";
    const std::size_t pos = workflow.find(line);
    check(pos != std::string::npos, "fixture release workflow lists SHA256SUMS.txt");
    workflow.erase(pos, line.size());
    put(repo.root, ".github/workflows/windows-release.yml", workflow);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* assets = findCheck(before, "release_workflow_assets");
    check(assets && !assets->ok && assets->detail.find("SHA256SUMS.txt") != std::string::npos,
        "release_workflow_assets names the missing upload");
    const std::vector<Candidate> candidates = wraith::agent::decide(before, Memory{});
    bool hasFix = false;
    for (const Candidate& c : candidates) if (c.kind != "record_observation") hasFix = true;
    check(!hasFix, "no auto fix is offered for a release workflow asset gap");
}

void testTimeAwareRecency()
{
    const long long recent = 3600;
    const long long old = 90LL * 86400;
    Memory memory;
    memory.stats["fix_readme_flags"] = wraith::agent::KindStats{ 0, 4, 4, "" };
    for (int i = 0; i < 4; ++i) {
        wraith::agent::HistoryEntry entry;
        entry.ts = isoAgo(old);
        entry.kind = "fix_readme_flags";
        entry.context = "readme_flags";
        entry.ok = false;
        entry.detail = "old loss";
        memory.history.push_back(entry);
    }
    for (int i = 0; i < 3; ++i) {
        wraith::agent::HistoryEntry entry;
        entry.ts = isoAgo(recent);
        entry.kind = "fix_readme_flags";
        entry.context = "readme_flags";
        entry.ok = true;
        entry.detail = "fresh win";
        memory.history.push_back(entry);
    }
    const double fresh = memory.recentRate("fix_readme_flags");
    const double decay = std::pow(0.5, (90.0 * 86400.0) / 14.0);
    double wins = 0.0, losses = 0.0, weight = 1.0;
    for (int i = 0; i < 7; ++i) {
        if (i < 3) wins += weight;
        else losses += weight * decay;
        weight *= 0.8;
    }
    const double expected = (wins + 1.0) / (wins + losses + 2.0);
    check(near(fresh, expected, 0.005), "recent rate halves stale outcomes every 14 days");
    check(fresh > 0.75, "fresh wins outweigh losses that are 90 days old");

    Memory stepOnly = memory;
    for (wraith::agent::HistoryEntry& entry : stepOnly.history) entry.ts = "t";
    check(fresh > stepOnly.recentRate("fix_readme_flags") + 0.15,
        "a parseable age makes old losses count less than unparseable stamps");
}

void testWorkflowPermissionsCheckAndFix()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const Observation clean = wraith::agent::observe(options);
    const Observation::Check* ok = findCheck(clean, "workflow_permissions");
    check(ok && ok->ok && ok->detail.find("2 workflow files") != std::string::npos,
        "workflow_permissions passes on a clean fixture");

    std::string workflow = get(repo.root, ".github/workflows/ci.yml");
    const std::string block = "permissions:\n  contents: read\n";
    const std::size_t pos = workflow.find(block);
    check(pos != std::string::npos, "fixture workflow declares top-level permissions");
    workflow.erase(pos, block.size());
    put(repo.root, ".github/workflows/ci.yml", workflow);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* missing = findCheck(before, "workflow_permissions");
    check(missing && !missing->ok && missing->detail.find(".github/workflows/ci.yml") != std::string::npos,
        "workflow_permissions names the workflow without permissions");
    const std::vector<Candidate> candidates = wraith::agent::decide(before, Memory{});
    const Candidate* fix = nullptr;
    for (const Candidate& c : candidates) if (c.kind == "fix_workflow_permissions") fix = &c;
    check(fix && fix->context == ".github/workflows/ci.yml" && near(fix->base, 0.7),
        "decide offers fix_workflow_permissions with base 0.7");

    Options dry = options;
    dry.dryRun = true;
    const ActionResult would = wraith::agent::act(*fix, dry);
    check(would.ok && would.changed && get(repo.root, ".github/workflows/ci.yml") == workflow,
        "the workflow permissions fix honors dry run");

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "fix_workflow_permissions"
            && report.result.ok && report.result.changed,
        "the cycle adds top-level permissions");
    const std::string fixed = get(repo.root, ".github/workflows/ci.yml");
    check(fixed.find("on: push\npermissions:\n  contents: read\n\njobs:\n") != std::string::npos,
        "permissions land before jobs");
    check(findCheck(wraith::agent::observe(options), "workflow_permissions")->ok,
        "workflow_permissions passes after the fix");
    const ActionResult again = wraith::agent::act(report.chosen, options);
    check(again.ok && !again.changed, "the workflow permissions fix is idempotent");

    put(repo.root, ".github/workflows/ci.yml",
        "name: ci\non: push\njobs:\n  build:\n    runs-on: ubuntu-latest\n    timeout-minutes: 10\n"
        "    steps:\n      - run: gh release upload v1.0.0 file\n");
    const Observation writeObs = wraith::agent::observe(options);
    const Observation::Check* writeCheck = findCheck(writeObs, "workflow_permissions");
    check(writeCheck && !writeCheck->ok, "workflow_permissions catches a workflow with no permissions");
    const std::vector<Candidate> writeCandidates = wraith::agent::decide(writeObs, Memory{});
    const Candidate* writeFix = nullptr;
    for (const Candidate& c : writeCandidates) if (c.kind == "fix_workflow_permissions") writeFix = &c;
    check(writeFix != nullptr, "decide offers the permissions fix for the write workflow");
    const std::string writeBefore = get(repo.root, ".github/workflows/ci.yml");
    const ActionResult refused = wraith::agent::act(*writeFix, options);
    check(!refused.ok && refused.detail.find("add permissions by hand") != std::string::npos
            && get(repo.root, ".github/workflows/ci.yml") == writeBefore,
        "act refuses a workflow that may need write permissions");
}

void testContextRecentLearning()
{
    Memory memory;
    memory.stats["fix_version_docs"] = wraith::agent::KindStats{ 1, 1, 2, "" };
    memory.contexts["fix_version_docs|version_readme"] = wraith::agent::KindStats{ 0, 2, 2, "" };
    memory.contexts["fix_version_docs|version_verify"] = wraith::agent::KindStats{ 2, 0, 2, "" };
    check(near(memory.recentContextRate("fix_version_docs", "version_verify"),
            memory.contextRate("fix_version_docs", "version_verify")),
        "a context with no history falls back to its Laplace context rate");

    const long long recent = 3600;
    const long long old = 90LL * 86400;
    for (int i = 0; i < 2; ++i) {
        wraith::agent::HistoryEntry oldLoss;
        oldLoss.ts = isoAgo(old);
        oldLoss.kind = "fix_version_docs";
        oldLoss.context = "version_readme";
        oldLoss.ok = false;
        memory.history.push_back(oldLoss);
        wraith::agent::HistoryEntry oldWin;
        oldWin.ts = isoAgo(old);
        oldWin.kind = "fix_version_docs";
        oldWin.context = "version_verify";
        oldWin.ok = true;
        memory.history.push_back(oldWin);
    }
    for (int i = 0; i < 2; ++i) {
        wraith::agent::HistoryEntry recentWin;
        recentWin.ts = isoAgo(recent);
        recentWin.kind = "fix_version_docs";
        recentWin.context = "version_readme";
        recentWin.ok = true;
        memory.history.push_back(recentWin);
        wraith::agent::HistoryEntry recentLoss;
        recentLoss.ts = isoAgo(recent);
        recentLoss.kind = "fix_version_docs";
        recentLoss.context = "version_verify";
        recentLoss.ok = false;
        memory.history.push_back(recentLoss);
    }
    const double recentDecay = std::pow(0.5, 3600.0 / 86400.0 / 7.0);
    const double oldDecay = std::pow(0.5, 90.0 / 7.0);
    const double wins = (1.0 + 0.8) * recentDecay;
    const double losses = (0.64 + 0.512) * oldDecay;
    const double expected = (wins + 1.0) / (wins + losses + 2.0);
    check(near(memory.recentContextRate("fix_version_docs", "version_readme"), expected, 0.002),
        "recent context rate halves stale outcomes every 7 days");
    check(memory.recentContextRate("fix_version_docs", "version_readme") > 0.65
            && memory.recentContextRate("fix_version_docs", "version_verify") < 0.35,
        "recent context wins beat stale context losses and the other way round");
    check(memory.contextRate("fix_version_docs", "version_verify")
            > memory.contextRate("fix_version_docs", "version_readme"),
        "the all-time context rate still favors the old winner");

    const Observation observation = observationWithFailing({ "version_readme", "version_verify" });
    const std::vector<Candidate> candidates = wraith::agent::decide(observation, memory);
    check(candidates.size() >= 2 && candidates[0].kind == "fix_version_docs"
            && candidates[0].context == "version_readme",
        "recent context memory picks the context that just worked");
}

void testWorkflowPinsCheckAndFix()
{
    TempRepo repo;
    makeCleanRepo(repo.root);
    const Options options = optionsFor(repo.root);
    const Observation clean = wraith::agent::observe(options);
    const Observation::Check* ok = findCheck(clean, "workflow_pins");
    check(ok && ok->ok && ok->detail.find("2 workflow files") != std::string::npos,
        "workflow_pins passes on a clean fixture");

    std::string workflow = get(repo.root, ".github/workflows/ci.yml");
    const std::string sha = "3d3c42e5aac5ba805825da76410c181273ba90b1";
    const std::string pinned = "actions/checkout@" + sha;
    const std::size_t pos = workflow.find(pinned);
    check(pos != std::string::npos, "fixture workflow pins actions/checkout to a full SHA");
    std::string release = get(repo.root, ".github/workflows/windows-release.yml");
    release += "      - uses: " + pinned + "\n        with:\n          persist-credentials: false\n";
    put(repo.root, ".github/workflows/windows-release.yml", release);
    workflow.replace(pos, pinned.size(), "actions/checkout@v4");
    put(repo.root, ".github/workflows/ci.yml", workflow);
    const Observation before = wraith::agent::observe(options);
    const Observation::Check* unpinned = findCheck(before, "workflow_pins");
    check(unpinned && !unpinned->ok && unpinned->detail.find(".github/workflows/ci.yml") != std::string::npos
            && unpinned->detail.find("actions/checkout@v4") != std::string::npos,
        "workflow_pins names the unpinned action and file");
    const std::vector<Candidate> candidates = wraith::agent::decide(before, Memory{});
    const Candidate* fix = nullptr;
    for (const Candidate& c : candidates) if (c.kind == "fix_workflow_pin") fix = &c;
    check(fix && fix->context == ".github/workflows/ci.yml" && near(fix->base, 0.75),
        "decide offers fix_workflow_pin with base 0.75");

    Options dry = options;
    dry.dryRun = true;
    const ActionResult would = wraith::agent::act(*fix, dry);
    check(would.ok && would.changed && get(repo.root, ".github/workflows/ci.yml") == workflow,
        "the workflow pin fix honors dry run");

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "fix_workflow_pin"
            && report.result.ok && report.result.changed,
        "the cycle pins the action to the known SHA");
    const std::string fixed = get(repo.root, ".github/workflows/ci.yml");
    check(fixed.find("actions/checkout@" + sha) != std::string::npos,
        "the workflow action is pinned to the SHA from the other workflow");
    check(findCheck(wraith::agent::observe(options), "workflow_pins")->ok,
        "workflow_pins passes after the fix");
    const ActionResult again = wraith::agent::act(report.chosen, options);
    check(again.ok && !again.changed, "the workflow pin fix is idempotent");

    release = get(repo.root, ".github/workflows/windows-release.yml");
    release += "      - uses: some/action@v1\n";
    put(repo.root, ".github/workflows/windows-release.yml", release);
    const Observation unknown = wraith::agent::observe(options);
    const Observation::Check* unknownCheck = findCheck(unknown, "workflow_pins");
    check(unknownCheck && !unknownCheck->ok && unknownCheck->detail.find("some/action@v1") != std::string::npos,
        "workflow_pins catches an action with no known pin");
    const std::vector<Candidate> unknownCandidates = wraith::agent::decide(unknown, Memory{});
    const Candidate* unknownFix = nullptr;
    for (const Candidate& c : unknownCandidates) if (c.kind == "fix_workflow_pin") unknownFix = &c;
    check(unknownFix != nullptr, "decide offers the pin fix for the unknown action");
    const std::string releaseBefore = get(repo.root, ".github/workflows/windows-release.yml");
    const ActionResult refused = wraith::agent::act(*unknownFix, options);
    check(!refused.ok && refused.detail.find("no pinned SHA to copy") != std::string::npos
            && get(repo.root, ".github/workflows/windows-release.yml") == releaseBefore,
        "act refuses honestly when no pinned SHA exists for the action");
}

void testRealRepo()
{
    const std::string root = wraith::agent::findRepoRoot();
    check(!root.empty(), "the real repo root is found");
    if (root.empty()) return;

    TempRepo temp;
    Options options;
    options.repoRoot = root;
    options.memoryPath = (temp.root / "agent-memory.json").string();
    const Observation observation = wraith::agent::observe(options);
    const std::string expectedVersion = wraith::agent::trim(get(fs::path(root), ".github/version"));
    check(!expectedVersion.empty() && observation.version == expectedVersion,
        "observe reads the real .github/version");
    check(observation.checks.size() >= 21, "observe runs the repo checks");
    const char* const names[] = {
        "version_file", "version_readme", "readme_assets", "version_changelog",
        "version_verify", "readme_flags", "readme_files", "doc_links", "usage_flags",
        "agent_docs", "english", "ui_style", "workflow_hygiene", "workflow_permissions",
        "workflow_pins", "release_workflow_assets", "ci_workflows", "offsets_json",
        "offsets_embedded", "deps_manifest", "agent_memory"
    };
    bool allOk = true;
    std::string failed;
    for (const char* name : names) {
        const Observation::Check* item = findCheck(observation, name);
        if (!item) { allOk = false; failed += std::string(name) + " missing; "; continue; }
        if (!item->ok) { allOk = false; failed += std::string(name) + ": " + item->detail + "; "; }
    }
    if (!allOk) std::printf("  real repo failing checks: %s\n", failed.c_str());
    check(allOk, "every real repo check passes");
    check(observation.tests.total > 0, "observe reports test counts");
    if (observation.tests.command == "agent checks") {
        check(observation.tests.passed == observation.tests.total && observation.tests.failed == 0,
            "light check counts match the passing checks");
    }

    const CycleReport report = wraith::agent::run_cycle(options);
    check(report.hasChosen && report.chosen.kind == "record_observation"
            && report.chosen.title == "nothing to do",
        "the real cycle picks nothing to do when every check passes");
    check(report.result.ok && !report.result.changed, "the real cycle succeeds without a file change");
    check(exists(options.memoryPath), "the real cycle writes its memory file");
    const Memory memory = wraith::agent::loadMemory(options.memoryPath);
    check(memory.history.size() == 1 && memory.stats.at("record_observation").wins == 1,
        "the real cycle records its outcome");
    check(report.reportLine == "agent: nothing to do · hit rate 100% (1/1) · 0 blocked",
        "the real cycle prints the shared report line");

    Options dry = options;
    dry.dryRun = true;
    dry.memoryPath = (temp.root / "dry-memory.json").string();
    const CycleReport dryReport = wraith::agent::run_cycle(dry);
    check(dryReport.reportLine == "agent: nothing to do · hit rate 0% (0/0) · 0 blocked"
            && !exists(dry.memoryPath),
        "the real dry run reports without writing memory");
}

} // namespace

int main()
{
    std::printf("[initial rate and score]\n");
    testInitialRateAndScore();
    std::printf("[learning changes the choice]\n");
    testLearningChangesChoice();
    std::printf("[block after two failures]\n");
    testBlockAndSkip();
    std::printf("[success clears a block]\n");
    testSuccessClearsBlock();
    std::printf("[memory persistence]\n");
    testPersistence();
    std::printf("[dry run and real cycle]\n");
    testDryRunAndRealCycle();
    std::printf("[README flags fix]\n");
    testReadmeFlagsFix();
    std::printf("[workflow timeout and token fix]\n");
    testWorkflowTimeoutFix();
    testWorkflowTokenWithoutWith();
    std::printf("[agent docs fix]\n");
    testAgentDocsFix();
    std::printf("[memory repair, reset and cap]\n");
    testMemoryRepairResetAndCap();
    std::printf("[status and JSON]\n");
    testStatusTextAndJson();
    std::printf("[checks catch problems]\n");
    testChecksCatchProblems();
    std::printf("[saved test log]\n");
    testSavedTestLog();
    std::printf("[context and recency learning]\n");
    testContextAndRecencyLearning();
    std::printf("[streak and confidence]\n");
    testStreakAndConfidence();
    std::printf("[stale block pruning]\n");
    testBlockPrunedWhenCheckPasses();
    std::printf("[embedded offsets fix]\n");
    testOffsetsEmbeddedFix();
    std::printf("[docs links check]\n");
    testDocLinksCheck();
    std::printf("[old memory compatibility]\n");
    testOldMemoryCompatibility();
    std::printf("[README assets check and fix]\n");
    testReadmeAssetsCheckAndFix();
    std::printf("[release workflow assets check]\n");
    testReleaseWorkflowAssetsCheck();
    std::printf("[time-aware recency]\n");
    testTimeAwareRecency();
    std::printf("[workflow permissions check and fix]\n");
    testWorkflowPermissionsCheckAndFix();
    std::printf("[context recency learning]\n");
    testContextRecentLearning();
    std::printf("[workflow pins check and fix]\n");
    testWorkflowPinsCheckAndFix();
    std::printf("[real repo checks and cycle]\n");
    testRealRepo();

    if (gFailures == 0) {
        std::printf("\nagent tests: %d checks passed\n", gChecks);
        return 0;
    }
    std::printf("\nagent tests: %d of %d checks failed\n", gFailures, gChecks);
    return 1;
}
