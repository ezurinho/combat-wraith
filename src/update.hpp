#pragma once

// Pure update-check helpers: version parsing, release JSON, the six-hour cache
// and SHA256SUMS.txt lookup. No Windows type, no socket. The WinHTTP transport
// lives in update.cpp and the tests in update_test.cpp include this header on
// any platform.

#include "update_apply.hpp"

#include <nlohmann/json.hpp>

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace wraith::update {

inline constexpr const char* kOwnerRepo = "ezurinho/combat-wraith";
inline constexpr const char* kApiUrl =
    "https://api.github.com/repos/ezurinho/combat-wraith/releases/latest";
inline constexpr const char* kReleasePage =
    "https://github.com/ezurinho/combat-wraith/releases/latest";
inline constexpr const char* kReleasePagePrefix =
    "https://github.com/ezurinho/combat-wraith/releases/";
inline constexpr const char* kDownloadPrefix =
    "https://github.com/ezurinho/combat-wraith/releases/download/";
inline constexpr long long kCacheTtlSeconds = 6LL * 60LL * 60LL;
// Automatic release check: the overlay asks on its own at open, then every
// ten minutes and when its window comes back to the foreground. Focus never
// shortens the ten-minute interval; it only allows a check when at least a
// minute passed since the last answer, so alt-tabbing cannot spam GitHub.
inline constexpr long long kAutoCheckIntervalSeconds = 10LL * 60LL;
inline constexpr long long kFocusMinGapSeconds = 60LL;
inline constexpr size_t kMaxVersionParts = 6;

// Returns true when the periodic check must run now. lastCheck <= 0 means no
// check happened yet; a clock that moved backwards forces a check instead of
// trusting a future stamp.
inline bool autoCheckDue(long long lastCheck, long long now, bool focusGained,
    long long intervalSeconds = kAutoCheckIntervalSeconds,
    long long focusGapSeconds = kFocusMinGapSeconds)
{
    if (lastCheck <= 0) return true;
    if (now < lastCheck) return true;
    const long long elapsed = now - lastCheck;
    if (focusGained && elapsed >= focusGapSeconds) return true;
    return elapsed >= intervalSeconds;
}

enum class Status { Unknown, Current, Available };

struct Info {
    Status status = Status::Unknown;
    std::string installed;
    std::string latest;        // raw tag from the release, empty when unknown
    std::string releaseUrl;    // validated release page, kReleasePage fallback
    std::string assetName;     // CombatWraith-<version>-windows-x64.zip
    std::string assetUrl;      // validated browser_download_url
    std::string sumsUrl;       // validated SHA256SUMS.txt URL
    std::string error;         // why the status is Unknown, or why not compared
    bool checking = false;
    std::string download;      // empty, downloading, verified, failed
    std::string downloadFile;  // local path after a verified download
    std::string downloadAsset; // asset file name that was downloaded
    std::string downloadError;
    std::string notes;         // short changelog of the latest release, empty when none
    std::string assetDigest;   // sha256 hex from the GitHub zip digest, empty when absent
    std::string exeDigest;     // sha256 hex from the GitHub exe digest, empty when absent
    std::string exeSha256;     // sha256 hex for the exe from SHA256SUMS.txt
    std::string defaultOffsetsSha256; // sha256 hex for offsets.default.json
    std::string staged;        // empty, staging, ready, failed
    std::string stagedDir;     // staging folder after a verified unpack
    std::string stagedError;
    std::string apply;         // empty, applying, failed
    std::string applyError;
};

inline std::string trimmed(const std::string& text)
{
    size_t first = 0;
    while (first < text.size() &&
        (text[first] == ' ' || text[first] == '\t' || text[first] == '\r' || text[first] == '\n'))
        ++first;
    size_t last = text.size();
    while (last > first &&
        (text[last - 1] == ' ' || text[last - 1] == '\t' || text[last - 1] == '\r' || text[last - 1] == '\n'))
        --last;
    return text.substr(first, last - first);
}

inline std::string lowered(std::string text)
{
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

inline bool validSha256(const std::string& text)
{
    if (text.size() != 64) return false;
    for (char c : text) {
        const bool digit = c >= '0' && c <= '9';
        const bool lower = c >= 'a' && c <= 'f';
        const bool upper = c >= 'A' && c <= 'F';
        if (!digit && !lower && !upper) return false;
    }
    return true;
}

// Accepts "1.2.42", "v1.2.42" and nothing else. Leading zeros, signs, spaces
// inside the string and more than six parts are rejected, so two versions are
// compared as the same list of integers or not compared at all.
inline bool parseVersion(const std::string& raw, std::vector<int>& parts)
{
    parts.clear();
    std::string text = trimmed(raw);
    if (!text.empty() && (text[0] == 'v' || text[0] == 'V')) text.erase(0, 1);
    if (text.empty() || text.size() > 64) return false;

    size_t start = 0;
    for (;;) {
        const size_t dot = text.find('.', start);
        const std::string piece = text.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        if (piece.empty() || piece.size() > 6) return false;
        if (piece.size() > 1 && piece[0] == '0') return false;
        int value = 0;
        for (char c : piece) {
            if (c < '0' || c > '9') return false;
            value = value * 10 + (c - '0');
        }
        parts.push_back(value);
        if (parts.size() > kMaxVersionParts) return false;
        if (dot == std::string::npos) break;
        start = dot + 1;
    }
    return !parts.empty();
}

// The version part of a release tag: "v1.29.0" -> "1.29.0". Empty when the
// tag is not a version.
inline std::string tagVersion(const std::string& tag)
{
    const std::string text = trimmed(tag);
    if (text.empty()) return {};
    std::vector<int> parts;
    if (!parseVersion(text, parts)) return {};
    return text[0] == 'v' || text[0] == 'V' ? text.substr(1) : text;
}

// Missing trailing parts count as zero: 1.2 == 1.2.0. -1, 0, 1 for older,
// equal, newer.
inline int compareVersions(const std::string& left, const std::string& right, bool& ok)
{
    ok = false;
    std::vector<int> a;
    std::vector<int> b;
    if (!parseVersion(left, a) || !parseVersion(right, b)) return 0;
    ok = true;
    const size_t count = a.size() > b.size() ? a.size() : b.size();
    for (size_t i = 0; i < count; ++i) {
        const int av = i < a.size() ? a[i] : 0;
        const int bv = i < b.size() ? b[i] : 0;
        if (av < bv) return -1;
        if (av > bv) return 1;
    }
    return 0;
}

struct ReleaseInfo {
    bool ok = false;
    std::string tag;
    std::string releaseUrl = kReleasePage;
    std::string assetName;
    std::string assetUrl;
    std::string assetDigest; // GitHub zip digest as lowercase sha256 hex
    std::string exeDigest;   // GitHub exe digest as lowercase sha256 hex
    std::string sumsUrl;
    std::string notes;   // first bullets of the release body, one short line
    std::string error;
};

inline bool urlStartsWith(const std::string& url, const char* prefix)
{
    return url.rfind(prefix, 0) == 0 && url.find_first_of(" \t\r\n") == std::string::npos;
}

// First bullets of a release body as one short line: headings and prose are
// skipped, markdown links keep their text, and the line stops at `limit`
// bullets or `width` bytes. Empty when the body has no bullet.
inline std::string releaseNotes(const std::string& body, size_t limit = 2, size_t width = 160)
{
    std::string out;
    size_t taken = 0;
    size_t start = 0;
    while (start <= body.size() && taken < limit) {
        const size_t end = body.find('\n', start);
        std::string line = trimmed(body.substr(start, end == std::string::npos ? std::string::npos : end - start));
        start = end == std::string::npos ? body.size() + 1 : end + 1;
        if (line.size() < 2 || (line[0] != '-' && line[0] != '*')) continue;
        if (line[1] != ' ' && line[1] != '\t') continue;
        line = trimmed(line.substr(2));
        if (line.empty()) continue;
        // [text](url) -> text, then drop the emphasis markers.
        for (size_t open = line.find('['); open != std::string::npos; open = line.find('[', open)) {
            const size_t close = line.find(']', open);
            if (close == std::string::npos) break;
            const size_t paren = close + 1 < line.size() && line[close + 1] == '(' ? line.find(')', close) : std::string::npos;
            const std::string label = line.substr(open + 1, close - open - 1);
            line.replace(open, (paren == std::string::npos ? close : paren) - open + 1, label);
            open += label.size();
        }
        std::string clean;
        for (char c : line) {
            if (c == '*' || c == '`') continue;
            clean.push_back(c);
        }
        clean = trimmed(clean);
        if (clean.empty()) continue;
        if (!out.empty()) out += " · ";
        out += clean;
        ++taken;
    }
    if (out.size() > width) {
        out.resize(width);
        while (!out.empty() && (out.back() & 0xC0) == 0x80) out.pop_back();
        out += "...";
    }
    return out;
}

// Reads the fields of GET /repos/<owner>/<repo>/releases/latest. Any missing or
// malformed tag fails the whole parse; URLs outside the repository's own
// release pages are dropped and the caller falls back to kReleasePage.
inline ReleaseInfo parseRelease(const std::string& body)
{
    ReleaseInfo out;
    try {
        const nlohmann::json doc = nlohmann::json::parse(body);
        if (!doc.is_object()) {
            out.error = "release response is not an object";
            return out;
        }
        const auto tagIt = doc.find("tag_name");
        if (tagIt == doc.end() || !tagIt->is_string()) {
            out.error = "release response has no tag_name";
            return out;
        }
        out.tag = trimmed(tagIt->get<std::string>());
        std::vector<int> parts;
        if (!parseVersion(out.tag, parts)) {
            out.error = "release tag is not a version: " + out.tag;
            return out;
        }

        out.releaseUrl = kReleasePage;
        const auto urlIt = doc.find("html_url");
        if (urlIt != doc.end() && urlIt->is_string()) {
            const std::string url = urlIt->get<std::string>();
            if (urlStartsWith(url, kReleasePagePrefix)) out.releaseUrl = url;
        }

        out.assetName = "CombatWraith-" + out.tag.substr(out.tag[0] == 'v' || out.tag[0] == 'V' ? 1 : 0)
            + "-windows-x64.zip";
        out.sumsUrl.clear();
        const auto bodyIt = doc.find("body");
        if (bodyIt != doc.end() && bodyIt->is_string()) out.notes = releaseNotes(bodyIt->get<std::string>());

        const auto assetsIt = doc.find("assets");
        if (assetsIt == doc.end() || !assetsIt->is_array()) {
            out.ok = true;
            return out;
        }
        for (const auto& asset : *assetsIt) {
            if (!asset.is_object()) continue;
            const auto nameIt = asset.find("name");
            const auto linkIt = asset.find("browser_download_url");
            if (nameIt == asset.end() || !nameIt->is_string()) continue;
            if (linkIt == asset.end() || !linkIt->is_string()) continue;
            const std::string name = nameIt->get<std::string>();
            const std::string link = linkIt->get<std::string>();
            if (!urlStartsWith(link, kDownloadPrefix)) continue;
            std::string digest;
            const auto digestIt = asset.find("digest");
            if (digestIt != asset.end() && digestIt->is_string())
                digest = parseDigest(digestIt->get<std::string>());
            if (name == out.assetName) {
                out.assetUrl = link;
                out.assetDigest = digest;
            } else if (name == "SHA256SUMS.txt") {
                out.sumsUrl = link;
            } else if (name == kExeName) {
                out.exeDigest = digest;
            }
        }
        out.ok = true;
        return out;
    } catch (const std::exception& error) {
        out.error = std::string("release response is not JSON: ") + error.what();
        return out;
    }
}

inline Info classify(const std::string& installed, const std::string& latestTag,
    const std::string& releaseUrl, const std::string& assetName = {},
    const std::string& assetUrl = {}, const std::string& sumsUrl = {},
    const std::string& notes = {}, const std::string& assetDigest = {},
    const std::string& exeDigest = {})
{
    Info info;
    info.installed = installed;
    info.latest = trimmed(latestTag);
    info.releaseUrl = urlStartsWith(releaseUrl, kReleasePagePrefix) ? releaseUrl : kReleasePage;
    info.assetName = assetName;
    info.assetUrl = urlStartsWith(assetUrl, kDownloadPrefix) ? assetUrl : std::string();
    info.sumsUrl = urlStartsWith(sumsUrl, kDownloadPrefix) ? sumsUrl : std::string();
    info.notes = notes;
    if (validSha256(assetDigest)) info.assetDigest = lowered(assetDigest);
    if (validSha256(exeDigest)) info.exeDigest = lowered(exeDigest);

    bool ok = false;
    compareVersions(installed, info.latest, ok);
    if (!ok) {
        info.status = Status::Unknown;
        info.error = "cannot compare installed \"" + installed + "\" with latest \"" + info.latest + "\"";
        return info;
    }
    info.status = compareVersions(installed, info.latest, ok) < 0 ? Status::Available : Status::Current;
    return info;
}

inline const char* statusLabel(Status status)
{
    switch (status) {
    case Status::Current: return "up to date";
    case Status::Available: return "update available";
    default: return "unknown";
    }
}

// Exit code for --check-updates: 0 when the build is current, 1 when a newer
// release exists and 2 when the answer is unknown.
inline int checkExitCode(Status status)
{
    switch (status) {
    case Status::Current: return 0;
    case Status::Available: return 1;
    default: return 2;
    }
}

inline std::string statusText(const Info& info)
{
    if (info.checking) return "checking...";
    return statusLabel(info.status);
}

inline std::string consoleLine(const Info& info)
{
    std::string line = "installed " + info.installed + " | latest "
        + (info.latest.empty() ? "unknown" : info.latest) + " | " + statusLabel(info.status);
    if (info.status == Status::Unknown) {
        if (!info.error.empty()) line += " | " + info.error;
        return line;
    }
    line += " | " + (info.releaseUrl.empty() ? std::string(kReleasePage) : info.releaseUrl);
    return line;
}

inline bool hasVerifiedDownloadOffer(const Info& info)
{
    return info.status == Status::Available && !info.assetName.empty()
        && urlStartsWith(info.assetUrl, kDownloadPrefix)
        && urlStartsWith(info.sumsUrl, kDownloadPrefix);
}

inline bool hasStagedUpdate(const Info& info)
{
    return info.status == Status::Available && info.staged == "ready" && !info.stagedDir.empty();
}

// Looks up one asset in a SHA256SUMS.txt body. Lines are "<64 hex>  <name>"
// or "<64 hex> *<name>"; the name must match whole, after trimming spaces.
inline bool sha256For(const std::string& sums, const std::string& asset, std::string& hash)
{
    hash.clear();
    if (asset.empty()) return false;
    size_t start = 0;
    while (start <= sums.size()) {
        const size_t end = sums.find('\n', start);
        const std::string line = trimmed(sums.substr(start, end == std::string::npos ? std::string::npos : end - start));
        start = end == std::string::npos ? sums.size() + 1 : end + 1;
        if (line.empty()) continue;
        size_t split = 0;
        while (split < line.size() && line[split] != ' ' && line[split] != '\t') ++split;
        const std::string token = line.substr(0, split);
        std::string name = trimmed(line.substr(split));
        if (!name.empty() && name[0] == '*') name.erase(0, 1);
        if (name != asset) continue;
        if (!validSha256(token)) return false;
        hash = lowered(token);
        return true;
    }
    return false;
}

inline const char* sha256Hex(const unsigned char* digest, size_t length)
{
    static const char* digits = "0123456789abcdef";
    static thread_local char text[65];
    if (!digest || length < 32) return "";
    for (size_t i = 0; i < 32; ++i) {
        text[i * 2] = digits[digest[i] >> 4];
        text[i * 2 + 1] = digits[digest[i] & 0x0F];
    }
    text[64] = '\0';
    return text;
}

struct Cache {
    bool ok = false;
    long long checkedAt = 0;
    Info info;
};

// Cache JSON: {checked_at, installed, latest, release_url, asset_name,
// asset_url, sums_url, asset_digest, exe_digest}. A record from another
// installed version, a future timestamp or one older than the TTL is rejected
// so the caller re-checks.
inline std::string serializeCache(const Info& info, long long now)
{
    nlohmann::json doc;
    doc["checked_at"] = now;
    doc["installed"] = info.installed;
    doc["latest"] = info.latest;
    doc["release_url"] = info.releaseUrl;
    doc["asset_name"] = info.assetName;
    doc["asset_url"] = info.assetUrl;
    doc["sums_url"] = info.sumsUrl;
    doc["asset_digest"] = info.assetDigest;
    doc["exe_digest"] = info.exeDigest;
    return doc.dump(2);
}

inline Cache parseCache(const std::string& text, const std::string& installed, long long now,
    long long ttlSeconds = kCacheTtlSeconds)
{
    Cache out;
    try {
        const nlohmann::json doc = nlohmann::json::parse(text);
        if (!doc.is_object()) return out;
        const auto checkedIt = doc.find("checked_at");
        const auto installedIt = doc.find("installed");
        const auto latestIt = doc.find("latest");
        if (checkedIt == doc.end() || !checkedIt->is_number_integer()) return out;
        if (installedIt == doc.end() || !installedIt->is_string()) return out;
        if (latestIt == doc.end() || !latestIt->is_string()) return out;
        const long long checkedAt = checkedIt->get<long long>();
        if (installedIt->get<std::string>() != installed) return out;
        if (checkedAt > now || now - checkedAt >= ttlSeconds) return out;

        auto stringOr = [&doc](const char* key) -> std::string {
            const auto it = doc.find(key);
            return it != doc.end() && it->is_string() ? it->get<std::string>() : std::string();
        };
        const Info info = classify(installed, latestIt->get<std::string>(), stringOr("release_url"),
            stringOr("asset_name"), stringOr("asset_url"), stringOr("sums_url"), {},
            stringOr("asset_digest"), stringOr("exe_digest"));
        if (info.status == Status::Unknown) return out;
        out.ok = true;
        out.checkedAt = checkedAt;
        out.info = info;
        return out;
    } catch (const std::exception&) {
        return out;
    }
}

// ---- Windows transport (update.cpp) ----------------------------------------

// Start the background startup check once. Reuses the six-hour cache: a fresh
// record prints immediately without a socket; a stale or missing one starts a
// bounded WinHTTP request on a detached thread. With autoDownload the newest
// release is downloaded, checked and staged on its own. restartArgs are passed
// to the new exe when the staged update is installed.
void start(const std::string& installed, const std::string& restartArgs = {},
    bool autoDownload = false);

// Force a fresh release lookup in the background, ignoring the cache. A click
// on "check now"; refuses while a check is already running.
void refresh(const std::string& installed);

// Called every overlay frame with whether the overlay window just regained the
// foreground. Starts a fresh background lookup (ignoring the cache) when the
// ten-minute interval passed or the window regained focus after the gap.
// Does nothing while a check or a download is running.
void autoTick(const std::string& installed, bool focusGained);

// Synchronous lookup for --check-updates. Ignores the cache, writes it on a
// known answer and returns Unknown with the reason on any failure.
Info checkNow(const std::string& installed);

// Copy of the shared state: the last known Info plus checking/download state.
Info snapshot();

// Download the offered zip asset, verify its SHA-256 against SHA256SUMS.txt
// and the GitHub digest, unpack it, check the new exe and stage it. Never
// replaces the running exe.
std::string download();

// Install the staged update: launch the hidden helper for this process and ask
// the overlay loop to exit. Returns a short status line.
std::string installNow(const std::string& installDir);

// True after installNow launched the helper; the overlay loop must exit.
bool exitRequested();

// Apply a staged update before the overlay starts. Returns true when the
// helper was launched and this process must exit now.
bool applyPendingAtStartup(const std::string& installDir, const std::string& restartArgs);

// Open the release page, or the latest releases page when the URL is not a
// release URL for this repository.
bool openReleasePage(const std::string& url);

// ---- Windows install steps (update.cpp, used by the tests) -----------------

// Lowercase hex SHA-256 of a file through BCrypt.
bool sha256FileHex(const std::string& path, std::string& hex, std::string& error);

// List the entry names of a zip file through PowerShell.
bool listZip(const std::string& zipPath, std::vector<std::string>& names, std::string& error);

// Unpack a zip file into an empty folder through PowerShell.
bool extractZip(const std::string& zipPath, const std::string& destDir, std::string& error);

// Unpack the verified zip, check the exe and offsets.default.json hashes, run
// the new exe with --version and write the pending update record.
bool stageVerified(const Info& info, const std::string& zipPath, const std::string& sumsText,
    const std::string& restartArgs, std::string& stagedDir, std::string& error);

// Read the pending update record and check the staged exe hash.
bool prepareApply(const std::string& installDir, const std::string& dataDir, ApplyPlan& plan,
    std::string& error);

// Write the helper script and start it hidden. waitPid 0 skips the wait.
bool launchApply(const ApplyPlan& plan, unsigned long waitPid, std::string& error);

} // namespace wraith::update
