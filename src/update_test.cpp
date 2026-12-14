// The update check is mostly parsing and comparison, so it is tested without a
// socket: version lists, release JSON, SHA256SUMS.txt and the cache record.
#include "update.hpp"

#include <cstdio>
#include <string>
#include <vector>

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
        "\"assets\":["
        "{\"name\":\"" + asset + "\",\"browser_download_url\":\"" + prefix + tag + "/" + asset + "\"},"
        "{\"name\":\"SHA256SUMS.txt\",\"browser_download_url\":\"" + prefix + tag + "/SHA256SUMS.txt\"}"
        "]}";
}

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
        release.assetName, release.assetUrl, release.sumsUrl);
    check(available.status == Status::Available, "an older build reports update available");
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

    if (failures) {
        std::printf("%d update test(s) failed\n", failures);
        return 1;
    }
    std::printf("update tests: versions, release JSON, checksums and the cache pass\n");
    return 0;
}
