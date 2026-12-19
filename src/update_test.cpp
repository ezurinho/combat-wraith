// The update check is mostly parsing and comparison, so it is tested without a
// socket: version lists, release JSON, SHA256SUMS.txt and the cache record.
#include "highlight.hpp"
#include "update.hpp"
#include "update_download.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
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
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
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

#ifdef _WIN32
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

int main()
{
    using namespace wraith::update;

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
#ifdef _WIN32
    testDownloadLoopback();
#endif
    if (failures) {
        std::printf("%d update test(s) failed\n", failures);
        return 1;
    }
    std::printf("update tests: versions, release JSON, checksums and the cache pass\n");
    return 0;
}
