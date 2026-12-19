#include "update.hpp"
#include "update_download.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <bcrypt.h>
#include <shellapi.h>
#include <winhttp.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

namespace wraith::update {

namespace {

constexpr size_t kMaxReleaseBody = 512u * 1024u;
constexpr size_t kMaxSumsBody = 64u * 1024u;
constexpr size_t kMaxAssetBytes = 128u * 1024u * 1024u;
constexpr size_t kMaxCacheBytes = 64u * 1024u;
constexpr int kCheckBudgetMs = 8000;
constexpr int kSumsBudgetMs = 10000;
constexpr int kAssetBudgetMs = 60000;
constexpr DWORD kConnectTimeoutMs = 3000;
constexpr DWORD kResolveTimeoutMs = 3000;
constexpr DWORD kSendTimeoutMs = 3000;
constexpr DWORD kMaxReceiveTimeoutMs = 15000;

std::wstring widen(const std::string& text)
{
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) return {};
    std::wstring out(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

std::string narrow(const std::wstring& text)
{
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
        nullptr, 0, nullptr, nullptr);
    if (size <= 0) return {};
    std::string out(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size,
        nullptr, nullptr);
    return out;
}

std::string winError(const char* what)
{
    return std::string(what) + " (winhttp " + std::to_string(GetLastError()) + ")";
}

struct InternetHandle {
    HINTERNET value = nullptr;

    InternetHandle() = default;
    InternetHandle(const InternetHandle&) = delete;
    InternetHandle& operator=(const InternetHandle&) = delete;
    ~InternetHandle()
    {
        if (value) WinHttpCloseHandle(value);
    }
};

// One GET with bounded connect, send and receive timeouts and a wall-clock
// budget across the whole response body. Writes to *body when body is set,
// otherwise streams to filePath. No partial file survives a false return.
bool httpGet(const std::wstring& url, std::string* body, const std::wstring& filePath,
    size_t maxBytes, int budgetMs, std::string& error)
{
    const bool toFile = !filePath.empty();
    if (!body && !toFile) {
        error = "no destination";
        return false;
    }

    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    wchar_t host[256]{};
    wchar_t path[2048]{};
    wchar_t extra[2048]{};
    parts.lpszHostName = host;
    parts.dwHostNameLength = static_cast<DWORD>(std::size(host) - 1);
    parts.lpszUrlPath = path;
    parts.dwUrlPathLength = static_cast<DWORD>(std::size(path) - 1);
    parts.lpszExtraInfo = extra;
    parts.dwExtraInfoLength = static_cast<DWORD>(std::size(extra) - 1);

    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &parts)) {
        error = "cannot parse URL";
        return false;
    }
    if (parts.nScheme != INTERNET_SCHEME_HTTPS) {
        error = "URL is not https";
        return false;
    }
    const std::wstring target = std::wstring(path) + std::wstring(extra);

    const std::wstring agent = L"combat-wraith/" + widen(WRAITH_VERSION);
    InternetHandle session;
    session.value = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.value) {
        session.value = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!session.value) {
        error = winError("WinHttpOpen");
        return false;
    }
    const DWORD receiveTimeout = static_cast<DWORD>(budgetMs) < kMaxReceiveTimeoutMs
        ? static_cast<DWORD>(budgetMs) : kMaxReceiveTimeoutMs;
    WinHttpSetTimeouts(session.value, kResolveTimeoutMs, kConnectTimeoutMs, kSendTimeoutMs, receiveTimeout);

    InternetHandle connection;
    connection.value = WinHttpConnect(session.value, parts.lpszHostName, parts.nPort, 0);
    if (!connection.value) {
        error = winError("WinHttpConnect");
        return false;
    }

    InternetHandle request;
    request.value = WinHttpOpenRequest(connection.value, L"GET", target.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request.value) {
        error = winError("WinHttpOpenRequest");
        return false;
    }

    const wchar_t* headers = body
        ? L"Accept: application/vnd.github+json\r\nAccept-Encoding: identity\r\n"
        : L"Accept-Encoding: identity\r\n";
    if (!WinHttpSendRequest(request.value, headers, static_cast<DWORD>(-1L),
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        error = winError("WinHttpSendRequest");
        return false;
    }
    if (!WinHttpReceiveResponse(request.value, nullptr)) {
        error = winError("WinHttpReceiveResponse");
        return false;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
        error = winError("WinHttpQueryHeaders");
        return false;
    }
    if (status != 200) {
        error = "HTTP " + std::to_string(status);
        return false;
    }

    std::ofstream file;
    if (toFile) {
        file.open(std::filesystem::path(filePath), std::ios::binary | std::ios::trunc);
        if (!file) {
            error = "cannot open temp file";
            return false;
        }
    }
    if (body) body->clear();

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(budgetMs);
    size_t total = 0;
    std::vector<char> chunk(16384);
    for (;;) {
        if (std::chrono::steady_clock::now() >= deadline) {
            error = "timed out";
            break;
        }
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.value, &available)) {
            error = winError("WinHttpQueryDataAvailable");
            break;
        }
        if (available == 0) {
            if (file) {
                file.flush();
                if (!file) error = "write failed";
                file.close();
            }
            if (!error.empty()) break;
            return true;
        }
        const DWORD want = available < chunk.size() ? available : static_cast<DWORD>(chunk.size());
        DWORD read = 0;
        if (!WinHttpReadData(request.value, chunk.data(), want, &read)) {
            error = winError("WinHttpReadData");
            break;
        }
        if (read == 0) {
            if (file) {
                file.flush();
                if (!file) error = "write failed";
                file.close();
            }
            if (!error.empty()) break;
            return true;
        }
        if (total + read > maxBytes) {
            error = "response larger than " + std::to_string(maxBytes) + " bytes";
            break;
        }
        total += read;
        if (body) body->append(chunk.data(), read);
        else {
            file.write(chunk.data(), static_cast<std::streamsize>(read));
            if (!file) {
                error = "write failed";
                break;
            }
        }
    }
    if (file.is_open()) file.close();
    if (toFile) {
        std::error_code ec;
        std::filesystem::remove(std::filesystem::path(filePath), ec);
    }
    return false;
}

std::wstring environmentValue(const wchar_t* name)
{
    const DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
    if (size == 0) return {};
    std::wstring value(size, L'\0');
    const DWORD got = GetEnvironmentVariableW(name, value.data(), size);
    if (got == 0 || got >= size) return {};
    value.resize(got);
    return value;
}

std::filesystem::path localDataDir()
{
    std::wstring base = environmentValue(L"LOCALAPPDATA");
    if (base.empty()) base = environmentValue(L"TEMP");
    if (base.empty()) {
        wchar_t temp[MAX_PATH]{};
        const DWORD got = GetTempPathW(MAX_PATH, temp);
        if (got > 0 && got < MAX_PATH) base.assign(temp, got);
    }
    return std::filesystem::path(base) / L"combat-wraith";
}

std::filesystem::path cachePath()
{
    return localDataDir() / L"update-cache.json";
}

std::string readSmallFile(const std::filesystem::path& path, size_t maxBytes)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size > maxBytes) return {};
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::string text(static_cast<size_t>(size), '\0');
    if (size > 0) in.read(text.data(), static_cast<std::streamsize>(size));
    if (in.bad()) return {};
    text.resize(static_cast<size_t>(in.gcount()));
    return text;
}

long long nowSeconds()
{
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

void writeCache(const Info& info, long long now)
{
    const std::filesystem::path path = cachePath();
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) return;
    std::filesystem::path temp = path;
    temp += L".tmp";
    const std::string text = serializeCache(info, now);
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return;
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) {
            out.close();
            std::filesystem::remove(temp, ec);
            return;
        }
    }
    if (!MoveFileExW(temp.c_str(), path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(temp, ec);
    }
}

Info fetchFresh(const std::string& installed)
{
    Info info;
    info.installed = installed;
    std::string body;
    std::string error;
    if (!httpGet(widen(kApiUrl), &body, L"", kMaxReleaseBody, kCheckBudgetMs, error)) {
        info.error = "release check failed: " + error;
        return info;
    }
    const ReleaseInfo release = parseRelease(body);
    if (!release.ok) {
        info.latest = release.tag;
        info.error = release.error;
        return info;
    }
    return classify(installed, release.tag, release.releaseUrl, release.assetName,
        release.assetUrl, release.sumsUrl, release.notes);
}

bool sha256File(const std::filesystem::path& path, std::string& hex, std::string& error)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
        error = "cannot open sha256 provider";
        return false;
    }
    DWORD objectSize = 0;
    DWORD hashSize = 0;
    DWORD written = 0;
    const bool sized = BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
            reinterpret_cast<PUCHAR>(&objectSize), sizeof(objectSize), &written, 0) == 0
        && BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH,
            reinterpret_cast<PUCHAR>(&hashSize), sizeof(hashSize), &written, 0) == 0
        && objectSize > 0 && hashSize > 0;
    if (!sized) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        error = "cannot size sha256 state";
        return false;
    }
    std::vector<unsigned char> object(objectSize);
    std::vector<unsigned char> digest(hashSize);
    BCRYPT_HASH_HANDLE hashHandle = nullptr;
    if (BCryptCreateHash(algorithm, &hashHandle, object.data(), objectSize, nullptr, 0, 0) != 0) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        error = "cannot start sha256";
        return false;
    }

    bool ok = false;
    {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            error = "cannot open downloaded file";
        } else {
            std::vector<char> buffer(65536);
            bool hashOk = true;
            while (in) {
                in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
                const std::streamsize got = in.gcount();
                if (got > 0 && BCryptHashData(hashHandle, reinterpret_cast<PUCHAR>(buffer.data()),
                        static_cast<ULONG>(got), 0) != 0) {
                    hashOk = false;
                    error = "sha256 update failed";
                    break;
                }
            }
            if (hashOk && in.bad()) {
                hashOk = false;
                error = "read failed while hashing";
            }
            if (hashOk && BCryptFinishHash(hashHandle, digest.data(), hashSize, 0) != 0) {
                hashOk = false;
                error = "sha256 finish failed";
            }
            if (hashOk) {
                hex = sha256Hex(digest.data(), digest.size());
                ok = !hex.empty();
            }
        }
    }
    BCryptDestroyHash(hashHandle);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return ok;
}

bool safeAssetName(const std::string& name)
{
    if (name.empty() || name.size() > 96) return false;
    if (name.find("..") != std::string::npos) return false;
    for (char c : name) {
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!alnum && c != '.' && c != '-' && c != '_') return false;
    }
    return true;
}

bool downloadVerified(const Info& info, std::string& finalPath, std::string& error)
{
    if (!safeAssetName(info.assetName)) {
        error = "asset name is not a plain file name";
        return false;
    }
    if (!hasVerifiedDownloadOffer(info)) {
        error = "release has no zip asset with a checksum list";
        return false;
    }

    std::string sums;
    std::string transportError;
    bool sumsOk = false;
    for (int attempt = 0; attempt < 3 && !sumsOk; ++attempt) {
        if (attempt > 0) std::this_thread::sleep_for(std::chrono::milliseconds(800 * attempt));
        sumsOk = httpGet(widen(info.sumsUrl), &sums, L"", kMaxSumsBody, kSumsBudgetMs, transportError);
    }
    if (!sumsOk) {
        error = "SHA256SUMS.txt: " + transportError;
        return false;
    }
    std::string expected;
    if (!sha256For(sums, info.assetName, expected)) {
        error = "SHA256SUMS.txt does not list a valid hash for " + info.assetName;
        return false;
    }

    const std::filesystem::path dir = localDataDir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        error = "cannot create " + narrow(dir.wstring());
        return false;
    }
    const std::filesystem::path part = dir / widen(info.assetName + ".part");
    const std::string partPath = narrow(part.wstring());
    const std::string assetUrl = info.assetUrl;
    const DownloadResult download = downloadResumable(assetUrl, partPath, expected,
        [&](const std::string& url, unsigned long long offset, const std::string& target) {
            return winHttpFetchRange(url, offset, target, kMaxAssetBytes, kAssetBudgetMs, false);
        },
        [&](const std::string& path) {
            std::string hex;
            std::string hashError;
            if (!sha256File(std::filesystem::path(widen(path)), hex, hashError)) return std::string();
            return hex;
        },
        [](int attempt) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1000 * attempt));
        },
        4);
    if (!download.ok) {
        error = "download: " + download.error;
        return false;
    }
    std::printf("[update] asset verified after %d attempt(s)%s\n", download.attempts,
        download.resumed ? " (resumed)" : "");

    const std::filesystem::path final = dir / widen(info.assetName);
    if (!MoveFileExW(part.c_str(), final.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "cannot move file into place (win32 " + std::to_string(GetLastError()) + ")";
        std::filesystem::remove(part, ec);
        return false;
    }
    finalPath = narrow(final.wstring());
    return true;
}

struct UpdateState {
    std::mutex mutex;
    Info info;
    bool started = false;
    bool checking = false;
    bool downloading = false;
    long long lastAutoCheck = 0;
};

std::shared_ptr<UpdateState> sharedState()
{
    static const auto shared = std::make_shared<UpdateState>();
    return shared;
}

void printInfo(const Info& info)
{
    std::printf("[update] %s\n", consoleLine(info).c_str());
    std::fflush(stdout);
}

void finishCheck(const std::shared_ptr<UpdateState>& state, const Info& fresh)
{
    if (fresh.status != Status::Unknown) writeCache(fresh, nowSeconds());
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        const std::string download = state->info.download;
        const std::string downloadFile = state->info.downloadFile;
        const std::string downloadAsset = state->info.downloadAsset;
        const std::string downloadError = state->info.downloadError;
        state->info = fresh;
        state->info.download = download;
        state->info.downloadFile = downloadFile;
        state->info.downloadAsset = downloadAsset;
        state->info.downloadError = downloadError;
        state->checking = false;
        state->info.checking = false;
    }
    printInfo(fresh);
}

} // namespace

void start(const std::string& installed)
{
    const auto state = sharedState();
    bool cached = false;
    Info cachedInfo;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->started) return;
        state->started = true;
        // The startup lookup counts as the last automatic check, so the first
        // ten-minute tick cannot double-fetch right after opening.
        state->lastAutoCheck = nowSeconds();
        state->info.installed = installed.empty() ? std::string("dev") : installed;
        const Cache entry = parseCache(readSmallFile(cachePath(), kMaxCacheBytes),
            state->info.installed, nowSeconds());
        if (entry.ok) {
            state->info = entry.info;
            state->info.installed = installed.empty() ? std::string("dev") : installed;
            cached = true;
            cachedInfo = state->info;
        } else {
            state->checking = true;
            state->info.checking = true;
        }
    }
    if (cached) {
        printInfo(cachedInfo);
        return;
    }

    const std::string version = installed.empty() ? std::string("dev") : installed;
    std::printf("[update] checking %s (timeout %d ms)\n", kApiUrl, kCheckBudgetMs);
    std::fflush(stdout);
    std::thread([state, version]() {
        const Info fresh = fetchFresh(version);
        finishCheck(state, fresh);
    }).detach();
}

void refresh(const std::string& installed)
{
    const auto state = sharedState();
    std::string version;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->checking) return;
        state->started = true;
        state->checking = true;
        state->info.checking = true;
        state->lastAutoCheck = nowSeconds();
        if (!installed.empty()) state->info.installed = installed;
        if (state->info.installed.empty()) state->info.installed = "dev";
        version = state->info.installed;
    }
    std::thread([state, version]() {
        const Info fresh = fetchFresh(version);
        finishCheck(state, fresh);
    }).detach();
}

void autoTick(const std::string& installed, bool focusGained)
{
    const auto state = sharedState();
    std::string version;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->checking || state->downloading) return;
        const long long now = nowSeconds();
        if (!autoCheckDue(state->lastAutoCheck, now, focusGained)) return;
        state->started = true;
        state->checking = true;
        state->info.checking = true;
        state->lastAutoCheck = now;
        if (!installed.empty()) state->info.installed = installed;
        if (state->info.installed.empty()) state->info.installed = "dev";
        version = state->info.installed;
    }
    std::printf("[update] automatic check (%s)\n", focusGained ? "focus" : "interval");
    std::fflush(stdout);
    std::thread([state, version]() {
        const Info fresh = fetchFresh(version);
        finishCheck(state, fresh);
    }).detach();
}

Info checkNow(const std::string& installed)
{
    const std::string version = installed.empty() ? std::string("dev") : installed;
    const Info info = fetchFresh(version);
    if (info.status != Status::Unknown) writeCache(info, nowSeconds());
    return info;
}

Info snapshot()
{
    const auto state = sharedState();
    std::lock_guard<std::mutex> lock(state->mutex);
    Info copy = state->info;
    copy.checking = state->checking;
    return copy;
}

std::string download()
{
    const auto state = sharedState();
    Info base;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->downloading) return "download already in progress";
        base = state->info;
        if (base.status == Status::Current) return "already up to date";
        if (base.status != Status::Available) return "update check has not answered";
        if (!hasVerifiedDownloadOffer(base)) return "release has no zip asset with a checksum list";
        state->downloading = true;
        state->info.download = "downloading";
        state->info.downloadAsset = base.assetName;
        state->info.downloadFile.clear();
        state->info.downloadError.clear();
    }
    std::printf("[update] downloading %s; SHA256SUMS.txt is checked after the download\n",
        base.assetName.c_str());
    std::fflush(stdout);
    std::thread([state, base]() {
        std::string finalPath;
        std::string error;
        const bool ok = downloadVerified(base, finalPath, error);
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->downloading = false;
            state->info.downloadAsset = base.assetName;
            if (ok) {
                state->info.download = "verified";
                state->info.downloadFile = finalPath;
                state->info.downloadError.clear();
            } else {
                state->info.download = "failed";
                state->info.downloadFile.clear();
                state->info.downloadError = error;
            }
        }
        if (ok) {
            std::printf("[update] verified %s sha256 against SHA256SUMS.txt -> %s\n",
                base.assetName.c_str(), finalPath.c_str());
        } else {
            std::printf("[update] download failed: %s\n", error.c_str());
        }
        std::fflush(stdout);
    }).detach();
    return "downloading " + base.assetName;
}

bool openReleasePage(const std::string& url)
{
    const std::string safe = urlStartsWith(url, kReleasePagePrefix) ? url : std::string(kReleasePage);
    const std::wstring wide = widen(safe);
    const HINSTANCE result = ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<intptr_t>(result) > 32;
}

} // namespace wraith::update
