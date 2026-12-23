// The update check is mostly parsing and comparison, so it is tested without a
// socket: version lists, release JSON, SHA256SUMS.txt and the cache record.
#include "highlight.hpp"
#include "update.hpp"
#include "update_download.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#pragma comment(lib, "ws2_32.lib")
#endif

namespace {

int failures = 0;

void check(bool ok, const char* name)
{
    if (ok) {
        std::printf("  ok   %s\n", name);
        return;
    }
    std::printf("  FAIL %s\n", name);
    ++failures;
}

void checkVersion(const char* text, bool expect)
{
    std::vector<int> parts;
    const bool ok = wraith::update::parseVersion(text, parts);
    if (ok != expect) {
        std::printf("  FAIL parseVersion(%s) = %s\n", text, ok ? "true" : "false");
        ++failures;
    }
}

void checkOrder(const char* left, const char* right, int expect)
{
    bool ok = false;
    const int order = wraith::update::compareVersions(left, right, ok);
    if (!ok || order != expect) {
        std::printf("  FAIL compare(%s, %s) = %d, ok=%s; wanted %d\n", left, right, order,
            ok ? "true" : "false", expect);
        ++failures;
    }
}

std::string releaseBody(const std::string& tag, const std::string& asset, bool goodLinks)
{
    const std::string prefix = goodLinks
        ? "https://github.com/ezurinho/combat-wraith/releases/download/"
        : "https://evil.example/";
    const std::string page = goodLinks
        ? "https://github.com/ezurinho/combat-wraith/releases/tag/"
        : "https://evil.example/tag/";
    return std::string("{\"tag_name\":\"") + tag + "\","
        "\"html_url\":\"" + page + tag + "\","
        "\"body\":\"## What's new\\n\\n"
        "- **Replay deep link**: open at ?t=12.5\\n"
        "- Hover presses with reduce-motion\\n"
        "- A third bullet the panel never shows\\n\","
        "\"assets\":["
        "{\"name\":\"" + asset + "\",\"browser_download_url\":\"" + prefix + tag + "/" + asset + "\"},"
        "{\"name\":\"SHA256SUMS.txt\",\"browser_download_url\":\"" + prefix + tag + "/SHA256SUMS.txt\"}"
        "]}";
}

std::string shaOf(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    // Small deterministic stand-in hash for the state machine tests: FNV-1a hex.
    unsigned long long h = 1469598103934665603ULL;
    for (unsigned char c : data) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    char buf[17]{};
    std::snprintf(buf, sizeof(buf), "%016llx", h);
    return std::string(buf) + std::string(48, '0');
}

void writeBytes(const std::string& path, const std::string& data, bool append)
{
    std::ofstream out(path, std::ios::binary | (append ? std::ios::app : std::ios::trunc));
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
}

std::string readBytes(const std::string& path)
{
#ifdef _WIN32
    // Full sharing: the test polls the helper log while the helper appends to
    // it, and a plain ifstream handle used to block the helper's Add-Content.
    const int wideSize = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wideSize <= 1) return {};
    std::wstring wide(static_cast<size_t>(wideSize - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wide.data(), wideSize);
    HANDLE file = CreateFileW(wide.c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {};
    std::string data;
    char buffer[4096];
    DWORD got = 0;
    while (ReadFile(file, buffer, sizeof(buffer), &got, nullptr) && got > 0)
        data.append(buffer, got);
    CloseHandle(file);
    return data;
#else
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
#endif
}

void testAutoCheckAndHighlights()
{
    using namespace wraith::update;
    // Automatic check schedule: never checked, interval, focus after the gap,
    // focus inside the gap, clock moved backwards.
    const long long t = 5000000;
    check(autoCheckDue(0, t, false), "never checked: the first tick is due");
    check(!autoCheckDue(t, t + 599, false) && autoCheckDue(t, t + 600, false),
        "ten minutes after open: the interval tick is due");
    check(!autoCheckDue(t, t + 599, false), "less than ten minutes: not due");
    check(autoCheckDue(t, t + 120, true), "focus after a minute: due before the interval");
    check(!autoCheckDue(t, t + 30, true), "focus inside the minute gap: not due");
    check(autoCheckDue(t, t - 5, false), "clock moved backwards: due instead of trusting a future stamp");
    check(autoCheckDue(t, t + 600, true, 600, 60) && autoCheckDue(t, t + 600, false, 600, 60),
        "interval and focus rules agree at exactly ten minutes");

    // Highlight ring: window trim, caps, events, JSON and file names.
    wraith::highlight::Ring ring;
    for (int i = 0; i < 45; ++i) {
        wraith::highlight::Sample s;
        s.t = static_cast<double>(i);
        s.players = i % 3;
        s.blue = i % 2;
        s.red = 1;
        s.roots = i % 3;
        s.camera = i % 5 != 0;
        ring.pushSample(s);
    }
    check(ring.samples.size() <= wraith::highlight::kMaxSamples, "the sample ring stays capped");
    check(ring.samples.front().t >= ring.samples.back().t - wraith::highlight::kWindowSeconds,
        "samples older than the window are dropped");
    check(ring.peakPlayers == 2, "the ring keeps the peak player count");
    ring.pushEvent(44.0, "player gone (2 -> 1)");
    ring.pushEvent(1.0, "stale event");
    check(ring.events.size() == 1, "an event older than the window is ignored");
    const std::string doc = wraith::highlight::json(ring, "1.16.0", "2026-12-19T04:00:00");
    check(doc.find("\"version\": \"1.16.0\"") != std::string::npos, "clip JSON names the build");
    check(doc.find("\"peakPlayers\": 2") != std::string::npos, "clip JSON keeps the peak");
    check(doc.find("player gone (2 -> 1)") != std::string::npos, "clip JSON keeps the events");
    check(doc.find("\"samples\": [") != std::string::npos && doc.find("\"events\": [") != std::string::npos,
        "clip JSON has both arrays");
    check(wraith::highlight::fileName("20261219-040506") == "highlight-20261219040506.json",
        "a timestamp becomes the clip file name (digits only)");
    check(wraith::highlight::fileName("../../evil") == "highlight-00000000000000.json",
        "path characters never reach the clip file name");
    wraith::highlight::Ring empty;
    check(wraith::highlight::json(empty, "1.16.0", "x").find("\"samples\": []") != std::string::npos,
        "an empty ring still writes valid empty arrays");
    check(wraith::highlight::summaryLine(ring).find("events") != std::string::npos,
        "the toast line mentions the events");
}

void testDownloadStateMachine()
{
    using namespace wraith::update;
    const std::string part = (std::filesystem::temp_directory_path() / "cw-update-part-test.bin").string();
    const std::string payload = std::string(200000, 'A') + "tail";
    const std::string goodSha = shaOf((writeBytes(part, payload, false), part));
    int sleeps = 0;
    auto noSleep = [&](int) { ++sleeps; };

    // 503 twice then 200: three tries, then the hash passes.
    {
        removeQuiet(part);
        int calls = 0;
        const DownloadResult r = downloadResumable("u", part, goodSha,
            [&](const std::string&, unsigned long long offset, const std::string& path) {
                ++calls;
                if (calls < 3) return FetchOutcome{ true, 503, {} };
                writeBytes(path, payload, offset > 0);
                return FetchOutcome{ true, 200, {} };
            }, shaOf, noSleep);
        check(r.ok && r.attempts == 3 && calls == 3, "503 twice then 200 retries and verifies");
    }
    // Partial body, then a 206 resume that appends the rest.
    {
        removeQuiet(part);
        int calls = 0;
        const DownloadResult r = downloadResumable("u", part, goodSha,
            [&](const std::string&, unsigned long long offset, const std::string& path) {
                ++calls;
                if (calls == 1) {
                    writeBytes(path, payload.substr(0, 70000), false);
                    return FetchOutcome{ false, 0, "short body" };
                }
                check(offset == 70000, "resume asks for the bytes already on disk");
                writeBytes(path, payload.substr(static_cast<size_t>(offset)), true);
                return FetchOutcome{ true, 206, {} };
            }, shaOf, noSleep);
        check(r.ok && r.resumed && r.attempts == 2 && calls == 2, "partial body resumes with Range and verifies");
    }
    // A server that ignores Range (200) rewrites the part from zero.
    {
        removeQuiet(part);
        writeBytes(part, "stale-prefix", false);
        const DownloadResult r = downloadResumable("u", part, goodSha,
            [&](const std::string&, unsigned long long offset, const std::string& path) {
                writeBytes(path, payload, offset > 0);
                return FetchOutcome{ true, 200, {} };
            }, shaOf, noSleep);
        check(r.ok && readBytes(part) == payload, "200 ignoring Range restarts from zero");
    }
    // 416 with a complete part is accepted without a new body.
    {
        writeBytes(part, payload, false);
        const DownloadResult r = downloadResumable("u", part, goodSha,
            [&](const std::string&, unsigned long long, const std::string&) {
                return FetchOutcome{ true, 416, {} };
            }, shaOf, noSleep);
        check(r.ok && r.attempts == 1, "416 with a complete part is done");
    }
    // 404 fails at once, no retry.
    {
        removeQuiet(part);
        int calls = 0;
        const DownloadResult r = downloadResumable("u", part, goodSha,
            [&](const std::string&, unsigned long long, const std::string&) {
                ++calls;
                return FetchOutcome{ true, 404, {} };
            }, shaOf, noSleep);
        check(!r.ok && calls == 1 && r.attempts == 1, "404 is not retried");
    }
    // A body with the wrong hash drops the part and fails after the retries.
    {
        removeQuiet(part);
        int calls = 0;
        const DownloadResult r = downloadResumable("u", part, goodSha,
            [&](const std::string&, unsigned long long offset, const std::string& path) {
                ++calls;
                writeBytes(path, "wrong bytes", offset > 0);
                return FetchOutcome{ true, 200, {} };
            }, shaOf, noSleep);
        check(!r.ok && r.error.find("sha256 mismatch") != std::string::npos && calls <= 2,
            "a wrong hash drops the part and fails");
    }
    removeQuiet(part);
}

void testApplyHelpers()
{
    using namespace wraith::update;

    // GitHub asset digests: "sha256:<64 hex>" only, lowercase hex.
    const std::string hexA(64, 'a');
    const std::string hexB(64, 'b');
    check(parseDigest("sha256:" + hexA) == hexA, "digest: sha256 hex is accepted");
    check(parseDigest("sha256:" + std::string(64, 'A')) == hexA, "digest: uppercase hex is lowered");
    check(parseDigest("sha512:" + hexA).empty(), "digest: another algorithm is dropped");
    check(parseDigest("sha256:abc").empty(), "digest: a short hash is dropped");
    check(parseDigest("").empty(), "digest: an empty field is dropped");

    const std::string digestBody =
        "{\"tag_name\":\"v1.29.0\",\"html_url\":\"https://github.com/ezurinho/combat-wraith/releases/tag/v1.29.0\","
        "\"assets\":["
        "{\"name\":\"CombatWraith-1.29.0-windows-x64.zip\",\"browser_download_url\":\"https://github.com/ezurinho/combat-wraith/releases/download/v1.29.0/CombatWraith-1.29.0-windows-x64.zip\",\"digest\":\"sha256:" + hexA + "\"},"
        "{\"name\":\"combat-wraith.exe\",\"browser_download_url\":\"https://github.com/ezurinho/combat-wraith/releases/download/v1.29.0/combat-wraith.exe\",\"digest\":\"sha256:" + hexB + "\"},"
        "{\"name\":\"SHA256SUMS.txt\",\"browser_download_url\":\"https://github.com/ezurinho/combat-wraith/releases/download/v1.29.0/SHA256SUMS.txt\"}"
        "]}";
    const ReleaseInfo digestRelease = parseRelease(digestBody);
    check(digestRelease.ok && digestRelease.assetDigest == hexA && digestRelease.exeDigest == hexB,
        "digest: the release parse keeps the zip and exe digests");
    const ReleaseInfo badDigestRelease = parseRelease(
        "{\"tag_name\":\"v1.29.0\",\"assets\":["
        "{\"name\":\"CombatWraith-1.29.0-windows-x64.zip\",\"browser_download_url\":\"https://github.com/ezurinho/combat-wraith/releases/download/v1.29.0/CombatWraith-1.29.0-windows-x64.zip\",\"digest\":\"sha256:nope\"},"
        "{\"name\":\"combat-wraith.exe\",\"browser_download_url\":\"https://github.com/ezurinho/combat-wraith/releases/download/v1.29.0/combat-wraith.exe\",\"digest\":\"md5:1234\"}"
        "]}");
    check(badDigestRelease.ok && badDigestRelease.assetDigest.empty() && badDigestRelease.exeDigest.empty(),
        "digest: a malformed digest is ignored, not trusted");

    const Info digestInfo = classify("1.28.0", "v1.29.0", kReleasePage,
        "CombatWraith-1.29.0-windows-x64.zip",
        std::string(kDownloadPrefix) + "v1.29.0/CombatWraith-1.29.0-windows-x64.zip",
        std::string(kDownloadPrefix) + "v1.29.0/SHA256SUMS.txt", {}, hexA, hexB);
    check(digestInfo.assetDigest == hexA && digestInfo.exeDigest == hexB,
        "digest: classify keeps valid digests");
    const Info badDigestInfo = classify("1.28.0", "v1.29.0", kReleasePage, {}, {}, {}, {}, "x", "y");
    check(badDigestInfo.assetDigest.empty() && badDigestInfo.exeDigest.empty(),
        "digest: classify drops invalid digests");
    const long long cacheNow = 2000000;
    const Cache digestCache = parseCache(serializeCache(digestInfo, cacheNow), "1.28.0", cacheNow);
    check(digestCache.ok && digestCache.info.assetDigest == hexA && digestCache.info.exeDigest == hexB,
        "digest: the cache keeps the digests");

    check(tagVersion("v1.29.0") == "1.29.0" && tagVersion("1.29.0") == "1.29.0"
        && tagVersion("nightly").empty(), "tagVersion strips one leading v and rejects junk");

    // Zip entry rules: four plain root files, never offsets.json or a path.
    check(validateZipEntries({ kExeName, kDefaultOffsetsName, "README.md", "LICENSE" }).empty(),
        "zip: the four release files pass");
    check(validateZipEntries({ kExeName, kDefaultOffsetsName, "RELEASE_NOTES.txt" }).empty(),
        "zip: RELEASE_NOTES.txt is allowed");
    check(!validateZipEntries({ kDefaultOffsetsName }).empty(), "zip: a missing exe fails");
    check(!validateZipEntries({ kExeName }).empty(), "zip: missing offsets.default.json fails");
    check(!validateZipEntries({ kExeName, kDefaultOffsetsName, "offsets.json" }).empty(),
        "zip: offsets.json is rejected");
    check(!validateZipEntries({ kExeName, kDefaultOffsetsName, "settings.json" }).empty(),
        "zip: settings.json is rejected");
    check(!validateZipEntries({ kExeName, kDefaultOffsetsName, "../evil.exe" }).empty(),
        "zip: a ../ entry is rejected");
    check(!validateZipEntries({ kExeName, kDefaultOffsetsName, "sub/combat-wraith.exe" }).empty(),
        "zip: a folder entry is rejected");
    check(!validateZipEntries({ kExeName, kDefaultOffsetsName, "C:\\evil.exe" }).empty(),
        "zip: a drive path is rejected");
    check(!validateZipEntries({ kExeName, kDefaultOffsetsName, "a:b" }).empty(),
        "zip: a colon entry is rejected");
    check(!safeZipEntry("") && !safeZipEntry("..") && !safeZipEntry("a\nb"),
        "zip: empty, dot-dot and control characters are unsafe");

    // --version output: one exact line "combat-wraith <version>".
    check(versionOutputMatches("combat-wraith 1.29.0\n", "1.29.0"), "version output: exact line matches");
    check(versionOutputMatches("combat-wraith 1.29.0\r\n", "1.29.0"), "version output: CRLF matches");
    check(versionOutputMatches("noise\ncombat-wraith 1.29.0\n", "1.29.0"), "version output: a later line matches");
    check(!versionOutputMatches("combat-wraith 1.28.0\n", "1.29.0"), "version output: another version fails");
    check(!versionOutputMatches("combat-wraith 1.29.0 extra\n", "1.29.0"), "version output: extra text fails");
    check(!versionOutputMatches("combat-wraith 1.29.0\n", ""), "version output: empty version fails");

    check(psQuote("C:\\it's\\here") == "'C:\\it''s\\here'", "psQuote doubles single quotes");

    // Pending and failed records.
    PendingUpdate pending;
    pending.version = "1.29.0";
    pending.stagedDir = "C:\\Users\\x\\AppData\\Local\\combat-wraith\\staging\\1.29.0";
    pending.exeSha256 = hexA;
    pending.restartArgs = "--menu";
    pending.stagedAt = 1234;
    PendingUpdate parsedPending;
    check(parsePending(serializePending(pending), parsedPending) && parsedPending.version == "1.29.0"
        && parsedPending.stagedDir == pending.stagedDir && parsedPending.exeSha256 == hexA
        && parsedPending.restartArgs == "--menu" && parsedPending.stagedAt == 1234,
        "pending: the record round-trips");
    check(!parsePending("not json", parsedPending), "pending: broken JSON is rejected");
    check(!parsePending("{\"version\":\"../x\",\"staged_dir\":\"a\",\"exe_sha256\":\"" + hexA + "\"}", parsedPending),
        "pending: a version with path characters is rejected");
    check(!parsePending("{\"version\":\"1.29.0\",\"staged_dir\":\"a\",\"exe_sha256\":\"abc\"}", parsedPending),
        "pending: a short hash is rejected");
    check(!parsePending("{\"version\":\"1.29.0\"}", parsedPending), "pending: missing fields are rejected");

    FailedUpdate failed;
    failed.version = "1.29.0";
    failed.at = 5000;
    const std::string failedText = serializeFailed(failed);
    check(failedRecently(failedText, "1.29.0", 5000 + 3600), "failed: the same version is skipped for a day");
    check(!failedRecently(failedText, "1.29.0", 5000 + kFailedRetrySeconds),
        "failed: the skip ends after a day");
    check(!failedRecently(failedText, "1.29.1", 5000 + 60), "failed: another version is not skipped");
    check(!failedRecently(failedText, "1.29.0", 4000), "failed: a future stamp is not trusted");
    check(!failedRecently("junk", "1.29.0", 5000), "failed: broken JSON is ignored");

    const ApplyPlan plan = makeApplyPlan("C:\\app", "C:\\data", pending);
    check(plan.exePath == "C:\\app\\combat-wraith.exe"
        && plan.stagedExe == pending.stagedDir + "\\combat-wraith.exe"
        && plan.backupPath == "C:\\app\\combat-wraith.exe.bak"
        && plan.scriptPath == "C:\\data\\apply-update.ps1"
        && plan.logPath == "C:\\data\\update.log"
        && plan.pendingPath == "C:\\data\\pending-update.json"
        && plan.failedPath == "C:\\data\\failed-update.json"
        && plan.exeSha256 == hexA && plan.restartArgs == "--menu",
        "plan: every path sits under the install or data folder");

    const std::string script = buildApplyScript(plan, 4242);
    check(script.find("$waitPid = 4242") != std::string::npos, "script: the old pid is embedded");
    check(script.find("Get-Sha256") != std::string::npos
        && script.find("System.Security.Cryptography.SHA256") != std::string::npos,
        "script: the staged exe hash is checked again through .NET SHA-256");
    check(script.find("--version") != std::string::npos, "script: the new exe version is checked");
    check(script.find("rollback: old exe restored") != std::string::npos, "script: a failed start rolls back");
    check(script.find("function Write-Log") != std::string::npos
            && script.find("Start-Sleep -Milliseconds 100") != std::string::npos,
        "script: a locked log file never stops the helper");
    check(script.find("$restored = $false") != std::string::npos
            && script.find("function Remove-Stage") != std::string::npos,
        "script: the rollback retries the restore and the cleanup");
    size_t restartStarts = 0;
    for (size_t at = script.find("ArgumentList $restart"); at != std::string::npos;
         at = script.find("ArgumentList $restart", at + 1)) ++restartStarts;
    check(restartStarts >= 3,
        "script: the new exe and both fallback starts keep the saved args");
    check(script.find("Remove-Item -LiteralPath $pending") != std::string::npos,
        "script: the pending record is removed before the new exe starts");
    check(script.find("'offsets.json'") == std::string::npos && script.find("settings.json") == std::string::npos,
        "script: user offsets.json and settings.json are never copied");
    check(script.find("'offsets.default.json'") != std::string::npos,
        "script: offsets.default.json is copied");
    ApplyPlan quoted = plan;
    quoted.installDir = "C:\\it's\\app";
    quoted.exePath = "C:\\it's\\app\\combat-wraith.exe";
    check(buildApplyScript(quoted, 0).find("'C:\\it''s\\app'") != std::string::npos,
        "script: a single quote in a path is escaped");

    Info stagedInfo = digestInfo;
    stagedInfo.staged = "ready";
    stagedInfo.stagedDir = "C:\\data\\staging\\1.29.0";
    check(hasStagedUpdate(stagedInfo), "staged: ready with a folder is installable");
    stagedInfo.staged = "staging";
    check(!hasStagedUpdate(stagedInfo), "staged: a build still unpacking is not installable");
    stagedInfo.staged = "ready";
    stagedInfo.status = Status::Current;
    check(!hasStagedUpdate(stagedInfo), "staged: an up-to-date build is not installable");
}

#ifdef _WIN32
unsigned int crc32Of(const std::string& data)
{
    static unsigned int table[256];
    static bool ready = false;
    if (!ready) {
        for (unsigned int i = 0; i < 256; ++i) {
            unsigned int c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        ready = true;
    }
    unsigned int c = 0xFFFFFFFFu;
    for (unsigned char b : data) c = table[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

void put16(std::string& out, unsigned int value)
{
    out.push_back(static_cast<char>(value & 0xFF));
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
}

void put32(std::string& out, unsigned int value)
{
    put16(out, value & 0xFFFF);
    put16(out, (value >> 16) & 0xFFFF);
}

// Minimal stored zip writer for the unpack tests: no compression, no extra
// fields, deterministic bytes.
std::string makeZip(const std::vector<std::pair<std::string, std::string>>& entries)
{
    std::string out;
    std::string central;
    for (const auto& entry : entries) {
        const unsigned int crc = crc32Of(entry.second);
        const unsigned int offset = static_cast<unsigned int>(out.size());
        put32(out, 0x04034b50u);
        put16(out, 20); put16(out, 0); put16(out, 0); put16(out, 0); put16(out, 0);
        put32(out, crc);
        put32(out, static_cast<unsigned int>(entry.second.size()));
        put32(out, static_cast<unsigned int>(entry.second.size()));
        put16(out, static_cast<unsigned int>(entry.first.size()));
        put16(out, 0);
        out += entry.first;
        out += entry.second;
        put32(central, 0x02014b50u);
        put16(central, 20); put16(central, 20); put16(central, 0); put16(central, 0);
        put16(central, 0); put16(central, 0);
        put32(central, crc);
        put32(central, static_cast<unsigned int>(entry.second.size()));
        put32(central, static_cast<unsigned int>(entry.second.size()));
        put16(central, static_cast<unsigned int>(entry.first.size()));
        put16(central, 0); put16(central, 0); put16(central, 0); put16(central, 0);
        put32(central, 0);
        put32(central, offset);
        central += entry.first;
    }
    const unsigned int centralOffset = static_cast<unsigned int>(out.size());
    out += central;
    put32(out, 0x06054b50u);
    put16(out, 0); put16(out, 0);
    put16(out, static_cast<unsigned int>(entries.size()));
    put16(out, static_cast<unsigned int>(entries.size()));
    put32(out, static_cast<unsigned int>(central.size()));
    put32(out, centralOffset);
    put16(out, 0);
    return out;
}

std::string selfPath()
{
    wchar_t buffer[MAX_PATH]{};
    const DWORD got = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(std::wstring(buffer, got)).string();
}

void setEnv(const char* name, const std::string& value)
{
    _putenv_s(name, value.c_str());
}

void clearEnv(const char* name)
{
    _putenv_s(name, "");
}

bool waitFor(const std::function<bool()>& ready, int timeoutMs)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (ready()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
    }
    return ready();
}

void testApplyWindows()
{
    using namespace wraith::update;
    char oldLocalBuffer[1024]{};
    const DWORD oldLocalSize = GetEnvironmentVariableA("LOCALAPPDATA", oldLocalBuffer, sizeof(oldLocalBuffer));
    const std::string oldLocal = oldLocalSize > 0 && oldLocalSize < sizeof(oldLocalBuffer)
        ? std::string(oldLocalBuffer, oldLocalSize) : std::string();

    const std::filesystem::path root = std::filesystem::temp_directory_path() / "cw-update-apply-test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    const std::string installDir = (root / "install").string();
    const std::string appData = (root / "local" / "combat-wraith").string();
    std::filesystem::create_directories(installDir, ec);
    std::filesystem::create_directories(appData, ec);
    setEnv("LOCALAPPDATA", (root / "local").string());
    setEnv("CW_FAKE_APP", "1");
    setEnv("CW_FAKE_VERSION", "9.9.9");
    clearEnv("CW_FAKE_BROKEN");
    clearEnv("CW_FAKE_MARKER");

    const std::string self = selfPath();
    const std::string oldExe = (std::filesystem::path(installDir) / kExeName).string();
    std::filesystem::copy_file(self, oldExe, std::filesystem::copy_options::overwrite_existing, ec);
    const std::string newExe = (root / "new-exe.bin").string();
    {
        std::string data = readBytes(self);
        if (data.size() > 0x80) data[0x40] = static_cast<char>(data[0x40] ^ 0x01);
        writeBytes(newExe, data, false);
    }
    std::string oldSha, newSha, hashError;
    check(sha256FileHex(oldExe, oldSha, hashError), "apply: the old exe hashes");
    check(sha256FileHex(newExe, newSha, hashError), "apply: the new exe hashes");
    check(oldSha != newSha, "apply: the patched exe has a different hash");

    const std::string defaultText = "{\"default\":true}\n";
    const std::string defaultFile = (root / "offsets.default.json").string();
    writeBytes(defaultFile, defaultText, false);
    std::string defaultSha;
    check(sha256FileHex(defaultFile, defaultSha, hashError), "apply: offsets.default.json hashes");

    const std::string zipPath = (root / "good.zip").string();
    writeBytes(zipPath, makeZip({
        { kExeName, readBytes(newExe) },
        { kDefaultOffsetsName, defaultText },
        { "README.md", "# readme\n" },
        { "LICENSE", "MIT\n" },
    }), false);
    std::vector<std::string> names;
    std::string error;
    check(listZip(zipPath, names, error) && names.size() == 4, "apply: listZip reads the four entries");
    check(validateZipEntries(names).empty(), "apply: the release zip entries pass the allowlist");
    const std::string extractDir = (root / "extract").string();
    check(extractZip(zipPath, extractDir, error), "apply: extractZip unpacks the zip");
    check(readBytes((std::filesystem::path(extractDir) / kExeName).string()) == readBytes(newExe),
        "apply: the unpacked exe matches the zip bytes");

    const std::string slipZip = (root / "slip.zip").string();
    writeBytes(slipZip, makeZip({
        { "../evil.txt", "bad" },
        { kExeName, "x" },
        { kDefaultOffsetsName, "y" },
    }), false);
    std::vector<std::string> slipNames;
    check(listZip(slipZip, slipNames, error), "apply: listZip reads the slip zip");
    check(!validateZipEntries(slipNames).empty(), "apply: a ../ entry fails the allowlist");
    const std::string slipDir = (root / "slip-out").string();
    std::string slipError;
    const bool slipExtracted = extractZip(slipZip, slipDir, slipError);
    check(!slipExtracted && !std::filesystem::exists(root / "evil.txt"),
        "apply: extractZip refuses a ../ entry and writes nothing outside");

    Info info;
    info.installed = "1.0.0";
    info.latest = "v9.9.9";
    info.status = Status::Available;
    info.assetName = "CombatWraith-9.9.9-windows-x64.zip";
    info.assetUrl = "https://github.com/ezurinho/combat-wraith/releases/download/v9.9.9/CombatWraith-9.9.9-windows-x64.zip";
    info.sumsUrl = "https://github.com/ezurinho/combat-wraith/releases/download/v9.9.9/SHA256SUMS.txt";
    info.exeDigest = newSha;
    const std::string sums = newSha + "  " + kExeName + "\n"
        + std::string(64, 'a') + "  CombatWraith-9.9.9-windows-x64.zip\n"
        + defaultSha + "  " + kDefaultOffsetsName + "\n";

    std::string stagedDir;
    check(stageVerified(info, zipPath, sums, "--menu", stagedDir, error),
        "apply: stageVerified unpacks, checks hashes and runs --version");
    check(!stagedDir.empty() && std::filesystem::exists(std::filesystem::path(stagedDir) / kExeName),
        "apply: the staged folder holds the new exe");
    check(std::filesystem::exists(std::filesystem::path(appData) / kPendingName),
        "apply: stageVerified writes the pending record");

    Info noDigest = info;
    noDigest.exeDigest.clear();
    std::string badSums = sums;
    badSums.replace(0, 64, std::string(64, 'c'));
    std::string badDir;
    check(!stageVerified(noDigest, zipPath, badSums, "", badDir, error)
        && error.find("does not match") != std::string::npos,
        "apply: a staged exe with the wrong hash is refused");

    Info wrongVersion = info;
    wrongVersion.latest = "v9.9.8";
    wrongVersion.exeDigest.clear();
    std::string wrongDir;
    check(!stageVerified(wrongVersion, zipPath, sums, "", wrongDir, error)
        && error.find("did not report version") != std::string::npos,
        "apply: a new exe that reports another version is refused");

    const std::string badZip = (root / "bad.zip").string();
    writeBytes(badZip, makeZip({
        { kExeName, readBytes(newExe) },
        { kDefaultOffsetsName, defaultText },
        { "offsets.json", "{}" },
    }), false);
    std::string badZipDir;
    check(!stageVerified(info, badZip, sums, "", badZipDir, error)
        && error.find("unexpected file") != std::string::npos,
        "apply: a zip that carries offsets.json is refused");

    // A staged folder outside the update folder and a tampered staged exe are
    // both refused, and the bad pending record is removed.
    {
        PendingUpdate pending;
        pending.version = "9.9.9";
        pending.stagedDir = (root / "outside").string();
        pending.exeSha256 = newSha;
        writeBytes((std::filesystem::path(appData) / kPendingName).string(), serializePending(pending), false);
        ApplyPlan plan;
        check(!prepareApply(installDir, appData, plan, error) && error.find("outside") != std::string::npos,
            "apply: a staged folder outside the update folder is refused");
        check(!std::filesystem::exists(std::filesystem::path(appData) / kPendingName),
            "apply: a bad pending record is removed");
    }
    {
        const std::string stageDir = (std::filesystem::path(appData) / "staging" / "9.9.9").string();
        std::filesystem::create_directories(stageDir, ec);
        std::filesystem::copy_file(newExe, std::filesystem::path(stageDir) / kExeName,
            std::filesystem::copy_options::overwrite_existing, ec);
        writeBytes((std::filesystem::path(stageDir) / kExeName).string(), "x", true);
        PendingUpdate pending;
        pending.version = "9.9.9";
        pending.stagedDir = stageDir;
        pending.exeSha256 = newSha;
        writeBytes((std::filesystem::path(appData) / kPendingName).string(), serializePending(pending), false);
        ApplyPlan plan;
        check(!prepareApply(installDir, appData, plan, error) && error.find("does not match") != std::string::npos,
            "apply: a tampered staged exe is refused");
        check(!std::filesystem::exists(std::filesystem::path(appData) / kPendingName),
            "apply: the tampered pending record is removed");
    }

    // Success path: the hidden helper swaps the exe, keeps the backup, leaves
    // user files alone and starts the new build.
    {
        std::filesystem::remove_all(std::filesystem::path(appData) / "staging", ec);
        std::filesystem::remove(std::filesystem::path(appData) / kPendingName, ec);
        std::filesystem::remove(std::filesystem::path(appData) / kFailedName, ec);
        std::filesystem::remove(std::filesystem::path(appData) / kUpdateLogName, ec);
        std::filesystem::copy_file(self, oldExe, std::filesystem::copy_options::overwrite_existing, ec);
        const std::string userOffsets = (std::filesystem::path(installDir) / "offsets.json").string();
        const std::string userSettings = (std::filesystem::path(installDir) / "settings.json").string();
        writeBytes(userOffsets, "{\"user\":true}\n", false);
        writeBytes(userSettings, "{\"menuKey\":1}\n", false);
        const std::string stageDir = (std::filesystem::path(appData) / "staging" / "9.9.9").string();
        std::filesystem::create_directories(stageDir, ec);
        std::filesystem::copy_file(newExe, std::filesystem::path(stageDir) / kExeName,
            std::filesystem::copy_options::overwrite_existing, ec);
        writeBytes((std::filesystem::path(stageDir) / kDefaultOffsetsName).string(), defaultText, false);
        writeBytes((std::filesystem::path(stageDir) / "README.md").string(), "# readme\n", false);
        PendingUpdate pending;
        pending.version = "9.9.9";
        pending.stagedDir = stageDir;
        pending.exeSha256 = newSha;
        pending.stagedAt = 1000;
        writeBytes((std::filesystem::path(appData) / kPendingName).string(), serializePending(pending), false);
        ApplyPlan plan;
        check(prepareApply(installDir, appData, plan, error), "apply: prepareApply accepts the staged record");
        const std::string marker = (root / "started.txt").string();
        setEnv("CW_FAKE_MARKER", marker);
        clearEnv("CW_FAKE_BROKEN");
        check(launchApply(plan, 0, error), "apply: launchApply starts the hidden helper");
        const bool done = waitFor([&]() {
            const std::string log = readBytes((std::filesystem::path(appData) / kUpdateLogName).string());
            return log.find("apply ok") != std::string::npos || log.find("apply failed") != std::string::npos;
        }, 30000);
        check(done, "apply: the helper finishes");
        const std::string helperLog = readBytes((std::filesystem::path(appData) / kUpdateLogName).string());
        std::string installedSha;
        sha256FileHex(oldExe, installedSha, hashError);
        if (installedSha != newSha) std::printf("  update.log:\n%s\n", helperLog.c_str());
        check(installedSha == newSha, "apply: the new exe is in place");
        std::string backupSha;
        sha256FileHex((std::filesystem::path(installDir) / kBackupName).string(), backupSha, hashError);
        check(backupSha == oldSha, "apply: the old exe is kept as the backup");
        check(readBytes(userOffsets) == "{\"user\":true}\n", "apply: offsets.json is never touched");
        check(readBytes(userSettings) == "{\"menuKey\":1}\n", "apply: settings.json is never touched");
        check(readBytes(marker).find("9.9.9") != std::string::npos, "apply: the new exe was started");
        check(!std::filesystem::exists(std::filesystem::path(appData) / kPendingName),
            "apply: the pending record is removed");
        check(!std::filesystem::exists(stageDir), "apply: the staging folder is removed");
    }

    // Rollback path: a new exe that fails --version is replaced by the backup
    // and the failed version is recorded.
    {
        std::filesystem::remove_all(std::filesystem::path(appData) / "staging", ec);
        std::filesystem::remove(std::filesystem::path(appData) / kPendingName, ec);
        std::filesystem::remove(std::filesystem::path(appData) / kFailedName, ec);
        std::filesystem::remove(std::filesystem::path(appData) / kUpdateLogName, ec);
        std::filesystem::copy_file(self, oldExe, std::filesystem::copy_options::overwrite_existing, ec);
        const std::string stageDir = (std::filesystem::path(appData) / "staging" / "9.9.9").string();
        std::filesystem::create_directories(stageDir, ec);
        std::filesystem::copy_file(newExe, std::filesystem::path(stageDir) / kExeName,
            std::filesystem::copy_options::overwrite_existing, ec);
        writeBytes((std::filesystem::path(stageDir) / kDefaultOffsetsName).string(), defaultText, false);
        PendingUpdate pending;
        pending.version = "9.9.9";
        pending.stagedDir = stageDir;
        pending.exeSha256 = newSha;
        pending.stagedAt = 1000;
        writeBytes((std::filesystem::path(appData) / kPendingName).string(), serializePending(pending), false);
        ApplyPlan plan;
        check(prepareApply(installDir, appData, plan, error), "rollback: prepareApply accepts the staged record");
        setEnv("CW_FAKE_BROKEN", "1");
        check(launchApply(plan, 0, error), "rollback: launchApply starts the hidden helper");
        const bool done = waitFor([&]() {
            const std::string log = readBytes((std::filesystem::path(appData) / kUpdateLogName).string());
            return log.find("rollback: old exe restored") != std::string::npos
                && !std::filesystem::exists(stageDir);
        }, 30000);
        const std::string helperLog = readBytes((std::filesystem::path(appData) / kUpdateLogName).string());
        if (!done) std::printf("  update.log:\n%s\n", helperLog.c_str());
        check(done, "rollback: the helper rolls back a broken new exe");
        std::string installedSha;
        sha256FileHex(oldExe, installedSha, hashError);
        check(installedSha == oldSha, "rollback: the old exe is back in place");
        const std::string failedText = readBytes((std::filesystem::path(appData) / kFailedName).string());
        check(failedRecently(failedText, "9.9.9", static_cast<long long>(std::time(nullptr))),
            "rollback: the failed version is recorded");
        check(!std::filesystem::exists(std::filesystem::path(appData) / kPendingName),
            "rollback: the pending record is removed");
        check(!std::filesystem::exists(stageDir), "rollback: the staging folder is removed");
        clearEnv("CW_FAKE_BROKEN");
    }

    clearEnv("CW_FAKE_APP");
    clearEnv("CW_FAKE_VERSION");
    clearEnv("CW_FAKE_MARKER");
    clearEnv("CW_FAKE_BROKEN");
    if (oldLocal.empty()) clearEnv("LOCALAPPDATA");
    else setEnv("LOCALAPPDATA", oldLocal);
    std::filesystem::remove_all(root, ec);
}

// Loopback HTTP server: first request 503, then honours Range with 206, and a
// final path that lies about Content-Length to force a short-body retry.
struct MiniServer {
    SOCKET listener = INVALID_SOCKET;
    int port = 0;
    int requests = 0;
    std::string payload;
    bool failOnce = true;
    bool truncateFirst = false;
    std::thread worker;

    bool start()
    {
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
        listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listener == INVALID_SOCKET) return false;
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        if (bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) return false;
        int len = sizeof(addr);
        getsockname(listener, reinterpret_cast<sockaddr*>(&addr), &len);
        port = ntohs(addr.sin_port);
        listen(listener, 4);
        worker = std::thread([this]() { serve(); });
        return true;
    }

    void serve()
    {
        for (int i = 0; i < 8; ++i) {
            SOCKET client = accept(listener, nullptr, nullptr);
            if (client == INVALID_SOCKET) return;
            char buf[4096]{};
            const int got = recv(client, buf, sizeof(buf) - 1, 0);
            std::string request = got > 0 ? std::string(buf, static_cast<size_t>(got)) : std::string();
            ++requests;
            unsigned long long offset = 0;
            const size_t rangeAt = request.find("Range: bytes=");
            if (rangeAt != std::string::npos) offset = std::strtoull(request.c_str() + rangeAt + 13, nullptr, 10);
            std::string head;
            std::string body;
            if (failOnce && requests == 1) {
                head = "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            } else if (offset >= payload.size() && offset > 0) {
                head = "HTTP/1.1 416 Range Not Satisfiable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            } else if (offset > 0) {
                body = payload.substr(static_cast<size_t>(offset));
                head = "HTTP/1.1 206 Partial Content\r\nContent-Length: " + std::to_string(body.size())
                    + "\r\nConnection: close\r\n\r\n";
            } else {
                body = payload;
                head = "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(body.size())
                    + "\r\nConnection: close\r\n\r\n";
            }
            if (truncateFirst && requests == 2) body = body.substr(0, body.size() / 2);
            send(client, head.data(), static_cast<int>(head.size()), 0);
            if (!body.empty()) send(client, body.data(), static_cast<int>(body.size()), 0);
            closesocket(client);
        }
    }

    void stop()
    {
        if (listener != INVALID_SOCKET) {
            closesocket(listener);
            listener = INVALID_SOCKET;
        }
        if (worker.joinable()) worker.join();
    }
};

void testDownloadLoopback()
{
    using namespace wraith::update;
    MiniServer server;
    server.payload = std::string(90000, 'Z') + "end";
    if (!server.start()) {
        check(false, "loopback server starts");
        return;
    }
    const std::string url = "http://127.0.0.1:" + std::to_string(server.port) + "/asset.bin";
    const std::string part = (std::filesystem::temp_directory_path() / "cw-update-loopback.bin").string();
    removeQuiet(part);
    // Real hash: BCrypt is linked through update.cpp only, so compare the bytes
    // the transport produced instead of a hash here.
    const FetchOutcome first = winHttpFetchRange(url, 0, part, 1024u * 1024u, 10000, true);
    check(first.transportOk && first.status == 503, "loopback: first answer is 503");
    check(server.requests == 1, "loopback: one request so far");

    const FetchOutcome second = winHttpFetchRange(url, 0, part, 1024u * 1024u, 10000, true);
    check(second.transportOk && second.status == 200 && readBytes(part) == server.payload,
        "loopback: full 200 body lands in the part file");

    const std::string head = server.payload.substr(0, 40000);
    writeBytes(part, head, false);
    const FetchOutcome resumed = winHttpFetchRange(url, head.size(), part, 1024u * 1024u, 10000, true);
    check(resumed.transportOk && resumed.status == 206 && readBytes(part) == server.payload,
        "loopback: Range resume appends only the rest");

    writeBytes(part, head, false);
    const FetchOutcome complete = winHttpFetchRange(url, head.size(), part, 1024u * 1024u, 10000, true);
    check(complete.transportOk && complete.status == 206 && readBytes(part).size() > head.size(),
        "loopback: second resume appends to a kept part");

    const FetchOutcome beyond = winHttpFetchRange(url, server.payload.size() + 10, part, 1024u * 1024u, 10000, true);
    check(beyond.transportOk && beyond.status == 416, "loopback: range past the end answers 416");
    server.stop();
    removeQuiet(part);
}
#endif

} // namespace

std::string envValue(const char* name)
{
#ifdef _WIN32
    char* value = nullptr;
    size_t length = 0;
    if (_dupenv_s(&value, &length, name) != 0 || !value) return {};
    std::string out(value);
    std::free(value);
    return out;
#else
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
#endif
}

int main(int argc, char** argv)
{
    using namespace wraith::update;

    // The apply tests copy this exe as a stand-in combat-wraith.exe. The env
    // var keeps the real test run untouched.
    if (!envValue("CW_FAKE_APP").empty()) {
        const std::string version = envValue("CW_FAKE_VERSION");
        const std::string ver = version.empty() ? std::string("9.9.9") : version;
        if (argc > 1 && std::string(argv[1]) == "--version") {
            if (!envValue("CW_FAKE_BROKEN").empty()) return 1;
            std::printf("combat-wraith %s\n", ver.c_str());
            return 0;
        }
        const std::string marker = envValue("CW_FAKE_MARKER");
        if (!marker.empty()) {
            std::ofstream out(marker, std::ios::app);
            out << ver << "\n";
        }
        const std::string code = envValue("CW_FAKE_EXIT");
        return code.empty() ? 0 : std::atoi(code.c_str());
    }

    checkVersion("1.2.42", true);
    checkVersion("v1.2.42", true);
    checkVersion("1.2", true);
    checkVersion(" 1.2.42 ", true);
    checkVersion("", false);
    checkVersion("v", false);
    checkVersion("1..2", false);
    checkVersion("1.2.3.4.5.6.7", false);
    checkVersion("1.02.3", false);
    checkVersion("1.2-beta", false);
    checkVersion("-1.2", false);
    std::printf("  ok   version spellings decide accept or reject\n");

    checkOrder("1.2.42", "1.2.42", 0);
    checkOrder("1.2.42", "v1.2.43", -1);
    checkOrder("1.2.43", "1.2.42", 1);
    checkOrder("1.2", "1.2.0", 0);
    checkOrder("1.10.0", "1.9.9", 1);
    std::printf("  ok   versions compare as integer lists, not strings\n");

    bool ok = false;
    compareVersions("1.2.42", "1.2.42.0", ok);
    check(ok, "a trailing zero stays comparable");
    compareVersions("dev", "1.2.42", ok);
    check(!ok, "a dev build is unknown, not newer or older");

    const std::string body = releaseBody("v1.2.43", "CombatWraith-1.2.43-windows-x64.zip", true);
    const ReleaseInfo release = parseRelease(body);
    check(release.ok, "a well-formed release is accepted");
    check(release.tag == "v1.2.43", "the tag is kept as published");
    check(release.assetName == "CombatWraith-1.2.43-windows-x64.zip", "the zip name comes from the tag");
    check(release.assetUrl.find("/releases/download/v1.2.43/") != std::string::npos,
        "the zip link is kept");
    check(release.sumsUrl.find("SHA256SUMS.txt") != std::string::npos,
        "the checksum link is found");
    check(release.notes == "Replay deep link: open at ?t=12.5 · Hover presses with reduce-motion",
        "the release body keeps its first two bullets, markdown stripped");
    check(releaseNotes("no bullets here").empty(), "a body without bullets has no notes");
    check(releaseNotes("- one\n- two\n- three", 2) == "one · two", "the notes stop at two bullets");
    const std::string cut = releaseNotes("- a very long bullet that will not fit in the line", 2, 20);
    check(cut.size() <= 23 && cut.rfind("...", cut.size() - 3) == cut.size() - 3,
        "a long note is cut with an ellipsis");

    const ReleaseInfo badTag = parseRelease("{\"tag_name\":\"nightly\"}");
    check(!badTag.ok, "a non-version tag fails the parse");
    const ReleaseInfo badBody = parseRelease("not json");
    check(!badBody.ok, "a non-JSON body fails the parse");
    const ReleaseInfo offSite = parseRelease(releaseBody("v2.0.0", "x.zip", false));
    check(offSite.ok, "off-site assets do not fail the release");
    check(offSite.assetUrl.empty() && offSite.sumsUrl.empty(),
        "off-site asset links are dropped");
    check(offSite.releaseUrl == kReleasePage,
        "an off-site html_url falls back to the release page");

    const Info available = classify("1.2.42", "v1.2.43", release.releaseUrl,
        release.assetName, release.assetUrl, release.sumsUrl, release.notes);
    check(available.status == Status::Available, "an older build reports update available");
    check(available.notes == release.notes, "the update info carries the short changelog");
    check(hasVerifiedDownloadOffer(available), "zip plus checksum list enables the download");
    check(consoleLine(available).find("installed 1.2.42") == 0, "the console line names installed");
    check(consoleLine(available).find("update available") != std::string::npos,
        "the console line names update available");
    check(consoleLine(available).find("releases/tag/v1.2.43") != std::string::npos,
        "the console line carries the release page");

    const Info current = classify("1.2.42", "v1.2.42", release.releaseUrl,
        release.assetName, release.assetUrl, release.sumsUrl);
    check(current.status == Status::Current, "the same release reports up to date");
    check(!hasVerifiedDownloadOffer(current), "up to date does not offer a download");

    const Info unknown = classify("dev", "v1.2.43", release.releaseUrl);
    check(unknown.status == Status::Unknown, "an unparsable installed version stays unknown");
    check(statusLabel(unknown.status) == std::string("unknown"), "unknown has a visible label");
    check(checkExitCode(Status::Current) == 0, "--check-updates exits 0 when current");
    check(checkExitCode(Status::Available) == 1, "--check-updates exits 1 when a newer release exists");
    check(checkExitCode(Status::Unknown) == 2, "--check-updates exits 2 when the answer is unknown");

    const Info noAssets = classify("1.2.42", "v1.2.43", release.releaseUrl);
    check(noAssets.status == Status::Available, "a release without assets is still compared");
    check(!hasVerifiedDownloadOffer(noAssets), "a release without assets offers no download");

    const std::string sums = "aaaa\n"
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef  "
        "CombatWraith-1.2.43-windows-x64.zip\r\n"
        "bbbb  other.zip\n";
    std::string hash;
    check(sha256For(sums, "CombatWraith-1.2.43-windows-x64.zip", hash),
        "a checksum line is found");
    check(hash == "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "the checksum hash is lowercase hex");
    check(!sha256For(sums, "CombatWraith-1.2.44-windows-x64.zip", hash),
        "a missing asset has no checksum");
    check(!sha256For(sums, "", hash), "an empty asset has no checksum");
    check(!validSha256("abc"), "a short hash is invalid");
    check(validSha256("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"),
        "a full hex hash is valid");

    const long long now = 1000000;
    const Cache fresh = parseCache(serializeCache(available, now), "1.2.42", now);
    check(fresh.ok, "a fresh cache record is accepted");
    check(fresh.info.status == Status::Available && fresh.info.latest == "v1.2.43",
        "the cache keeps the release and the verdict");
    check(!parseCache(serializeCache(available, now), "1.2.40", now).ok,
        "a cache record for another installed version is rejected");
    check(!parseCache(serializeCache(available, now), "1.2.42", now + kCacheTtlSeconds).ok,
        "a cache record older than six hours is rejected");
    check(parseCache(serializeCache(available, now), "1.2.42", now + 60).ok,
        "a cache record inside six hours is accepted");
    check(!parseCache(serializeCache(available, now + 120), "1.2.42", now).ok,
        "a cache record from the future is rejected");
    check(!parseCache("not json", "1.2.42", now).ok, "a broken cache file is rejected");
    check(!parseCache("{\"checked_at\":1}", "1.2.42", 2).ok,
        "a cache record with missing fields is rejected");

    testAutoCheckAndHighlights();
    testDownloadStateMachine();
    testApplyHelpers();
#ifdef _WIN32
    testDownloadLoopback();
    testApplyWindows();
#endif
    if (failures) {
        std::printf("%d update test(s) failed\n", failures);
        return 1;
    }
    std::printf("update tests: versions, release JSON, checksums and the cache pass\n");
    return 0;
}
