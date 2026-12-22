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

#include <atomic>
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

bool writeSmallFile(const std::filesystem::path& path, const std::string& text)
{
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) return false;
    std::filesystem::path temp = path;
    temp += L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) {
            out.close();
            std::filesystem::remove(temp, ec);
            return false;
        }
    }
    if (!MoveFileExW(temp.c_str(), path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(temp, ec);
        return false;
    }
    return true;
}

long long nowSeconds()
{
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

void writeCache(const Info& info, long long now)
{
    writeSmallFile(cachePath(), serializeCache(info, now));
}

void appendUpdateLog(const std::string& line)
{
    const std::filesystem::path path = localDataDir() / widen(kUpdateLogName);
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::app);
    if (!out) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char stamp[32]{};
    std::snprintf(stamp, sizeof(stamp), "%04u-%02u-%02u %02u:%02u:%02u ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    out << stamp << line << "\n";
}

void markFailed(const std::string& version)
{
    if (version.empty()) return;
    FailedUpdate failed;
    failed.version = version;
    failed.at = nowSeconds();
    writeSmallFile(localDataDir() / widen(kFailedName), serializeFailed(failed));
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
        release.assetUrl, release.sumsUrl, release.notes, release.assetDigest, release.exeDigest);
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

struct VerifiedDownload {
    std::string path;
    std::string sumsText;
    std::string exeSha256;
    std::string defaultOffsetsSha256;
};

bool downloadVerified(const Info& info, VerifiedDownload& out, std::string& error)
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
    if (!info.assetDigest.empty() && info.assetDigest != expected) {
        error = "SHA256SUMS.txt and the GitHub digest disagree for the zip";
        return false;
    }
    std::string exeSha;
    if (!sha256For(sums, kExeName, exeSha)) {
        error = std::string("SHA256SUMS.txt does not list a valid hash for ") + kExeName;
        return false;
    }
    if (!info.exeDigest.empty() && info.exeDigest != exeSha) {
        error = "SHA256SUMS.txt and the GitHub digest disagree for the exe";
        return false;
    }
    std::string defaultSha;
    if (!sha256For(sums, kDefaultOffsetsName, defaultSha)) {
        error = std::string("SHA256SUMS.txt does not list a valid hash for ") + kDefaultOffsetsName;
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
    out.path = narrow(final.wstring());
    out.sumsText = sums;
    out.exeSha256 = exeSha;
    out.defaultOffsetsSha256 = defaultSha;
    return true;
}

std::wstring powershellPath()
{
    const std::wstring root = environmentValue(L"SystemRoot");
    if (!root.empty()) {
        const std::wstring full = root + L"\\System32\\WindowsPowerShell\\v1.0\\powershell.exe";
        if (GetFileAttributesW(full.c_str()) != INVALID_FILE_ATTRIBUTES) return full;
    }
    return L"powershell.exe";
}

// Run one hidden process with stdout and stderr captured to temp files. The
// window is never shown: CREATE_NO_WINDOW and SW_HIDE.
bool runHidden(const std::wstring& commandLine, DWORD timeoutMs, std::string& output,
    int& exitCode, std::string& error)
{
    output.clear();
    exitCode = -1;
    const std::filesystem::path dir = localDataDir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    static std::atomic<unsigned> counter{ 0 };
    const std::wstring tag = std::to_wstring(GetCurrentProcessId()) + L"-"
        + std::to_wstring(++counter);
    const std::filesystem::path outPath = dir / (L"step-" + tag + L".out");
    const std::filesystem::path errPath = dir / (L"step-" + tag + L".err");
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE outHandle = CreateFileW(outPath.c_str(), GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE errHandle = CreateFileW(errPath.c_str(), GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (outHandle == INVALID_HANDLE_VALUE || errHandle == INVALID_HANDLE_VALUE) {
        if (outHandle != INVALID_HANDLE_VALUE) CloseHandle(outHandle);
        if (errHandle != INVALID_HANDLE_VALUE) CloseHandle(errHandle);
        error = "cannot create the step log files";
        return false;
    }
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = outHandle;
    si.hStdError = errHandle;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    std::wstring cmd = commandLine;
    const BOOL started = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(outHandle);
    CloseHandle(errHandle);
    if (!started) {
        error = "cannot start the helper (" + std::to_string(GetLastError()) + ")";
        std::filesystem::remove(outPath, ec);
        std::filesystem::remove(errPath, ec);
        return false;
    }
    const DWORD waited = WaitForSingleObject(pi.hProcess, timeoutMs);
    if (waited == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 2000);
        error = "the helper timed out";
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    exitCode = static_cast<int>(code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    output = readSmallFile(outPath, 256u * 1024u);
    const std::string errText = readSmallFile(errPath, 256u * 1024u);
    if (!errText.empty()) {
        if (!output.empty() && output.back() != '\n') output += "\n";
        output += errText;
    }
    std::filesystem::remove(outPath, ec);
    std::filesystem::remove(errPath, ec);
    if (waited == WAIT_TIMEOUT) return false;
    return true;
}

bool runPowerShell(const std::string& scriptText, DWORD timeoutMs, std::string& output,
    int& exitCode, std::string& error)
{
    static std::atomic<unsigned> counter{ 0 };
    const std::filesystem::path scriptPath = localDataDir()
        / (L"update-step-" + std::to_wstring(GetCurrentProcessId()) + L"-"
            + std::to_wstring(++counter) + L".ps1");
    if (!writeSmallFile(scriptPath, scriptText)) {
        error = "cannot write the update step script";
        return false;
    }
    const std::wstring cmd = L"\"" + powershellPath()
        + L"\" -NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -File \""
        + scriptPath.wstring() + L"\"";
    const bool ok = runHidden(cmd, timeoutMs, output, exitCode, error);
    std::error_code ec;
    std::filesystem::remove(scriptPath, ec);
    return ok;
}

struct UpdateState {
    std::mutex mutex;
    Info info;
    bool started = false;
    bool checking = false;
    bool downloading = false;
    bool autoDownload = false;
    std::string autoDownloadVersion;
    std::string restartArgs;
    long long lastAutoCheck = 0;
    std::atomic<bool> exitRequested{ false };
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

void beginDownload(const std::shared_ptr<UpdateState>& state);

void maybeAutoDownload(const std::shared_ptr<UpdateState>& state, const Info& info)
{
    bool startNow = false;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!state->autoDownload || state->downloading) return;
        if (info.status != Status::Available || !hasVerifiedDownloadOffer(info)) return;
        if (info.staged == "ready" || info.staged == "staging") return;
        if (state->autoDownloadVersion == info.latest) return;
        const std::string version = tagVersion(info.latest);
        const std::string failedText = readSmallFile(localDataDir() / widen(kFailedName), kMaxCacheBytes);
        state->autoDownloadVersion = info.latest;
        if (failedRecently(failedText, version, nowSeconds())) return;
        startNow = true;
    }
    if (startNow) beginDownload(state);
}

void finishCheck(const std::shared_ptr<UpdateState>& state, const Info& fresh)
{
    if (fresh.status != Status::Unknown) writeCache(fresh, nowSeconds());
    Info result = fresh;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (fresh.status == Status::Unknown && state->info.status != Status::Unknown) {
            // A failed re-check keeps the last known answer and any staged
            // update; only the error line changes.
            result = state->info;
            result.error = fresh.error;
        } else if (!state->info.latest.empty() && state->info.latest == fresh.latest) {
            result.download = state->info.download;
            result.downloadFile = state->info.downloadFile;
            result.downloadAsset = state->info.downloadAsset;
            result.downloadError = state->info.downloadError;
            result.exeSha256 = state->info.exeSha256;
            result.defaultOffsetsSha256 = state->info.defaultOffsetsSha256;
            result.staged = state->info.staged;
            result.stagedDir = state->info.stagedDir;
            result.stagedError = state->info.stagedError;
            result.apply = state->info.apply;
            result.applyError = state->info.applyError;
        }
        state->info = result;
        state->checking = false;
        state->info.checking = false;
    }
    printInfo(result);
    maybeAutoDownload(state, result);
}

void beginDownload(const std::shared_ptr<UpdateState>& state)
{
    Info base;
    std::string restartArgs;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->downloading) return;
        base = state->info;
        if (base.status == Status::Current) return;
        if (base.status != Status::Available) return;
        if (!hasVerifiedDownloadOffer(base)) return;
        if (base.staged == "ready" || base.staged == "staging") return;
        state->downloading = true;
        state->info.download = "downloading";
        state->info.downloadAsset = base.assetName;
        state->info.downloadFile.clear();
        state->info.downloadError.clear();
        state->info.staged.clear();
        state->info.stagedDir.clear();
        state->info.stagedError.clear();
        state->info.apply.clear();
        state->info.applyError.clear();
        restartArgs = state->restartArgs;
    }
    std::printf("[update] downloading %s; SHA256SUMS.txt and the GitHub digest are checked\n",
        base.assetName.c_str());
    std::fflush(stdout);
    std::thread([state, base, restartArgs]() {
        VerifiedDownload verified;
        std::string error;
        if (!downloadVerified(base, verified, error)) {
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->downloading = false;
                state->info.download = "failed";
                state->info.downloadFile.clear();
                state->info.downloadError = error;
                state->info.staged.clear();
            }
            std::printf("[update] download failed: %s\n", error.c_str());
            std::fflush(stdout);
            return;
        }
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->info.download = "verified";
            state->info.downloadFile = verified.path;
            state->info.downloadAsset = base.assetName;
            state->info.downloadError.clear();
            state->info.exeSha256 = verified.exeSha256;
            state->info.defaultOffsetsSha256 = verified.defaultOffsetsSha256;
            state->info.staged = "staging";
            state->info.stagedError.clear();
        }
        std::printf("[update] verified %s sha256 against SHA256SUMS.txt and the GitHub digest -> %s\n",
            base.assetName.c_str(), verified.path.c_str());
        std::fflush(stdout);

        std::string stagedDir;
        std::string stageError;
        const bool staged = stageVerified(base, verified.path, verified.sumsText, restartArgs,
            stagedDir, stageError);
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->downloading = false;
            if (staged) {
                state->info.staged = "ready";
                state->info.stagedDir = stagedDir;
                state->info.stagedError.clear();
            } else {
                state->info.staged = "failed";
                state->info.stagedDir.clear();
                state->info.stagedError = stageError;
            }
        }
        if (staged) {
            std::printf("[update] staged %s in %s; it installs on the next start\n",
                base.latest.c_str(), stagedDir.c_str());
        } else {
            std::printf("[update] stage failed: %s\n", stageError.c_str());
            markFailed(tagVersion(base.latest));
        }
        std::fflush(stdout);
    }).detach();
}

} // namespace

bool sha256FileHex(const std::string& path, std::string& hex, std::string& error)
{
    return sha256File(std::filesystem::path(widen(path)), hex, error);
}

bool listZip(const std::string& zipPath, std::vector<std::string>& names, std::string& error)
{
    names.clear();
    const std::string script =
        "$ErrorActionPreference = 'Stop'\n"
        "Add-Type -AssemblyName System.IO.Compression.FileSystem\n"
        "$zip = [System.IO.Compression.ZipFile]::OpenRead(" + psQuote(zipPath) + ")\n"
        "try { foreach ($e in $zip.Entries) { Write-Output $e.FullName } } finally { $zip.Dispose() }\n";
    std::string output;
    int code = -1;
    if (!runPowerShell(script, 30000, output, code, error)) return false;
    if (code != 0) {
        error = "cannot read the zip: " + trimmed(output);
        return false;
    }
    size_t start = 0;
    while (start <= output.size()) {
        const size_t end = output.find('\n', start);
        std::string line = output.substr(start, end == std::string::npos ? std::string::npos : end - start);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        if (!line.empty()) names.push_back(line);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    if (names.empty()) {
        error = "the zip is empty";
        return false;
    }
    return true;
}

bool extractZip(const std::string& zipPath, const std::string& destDir, std::string& error)
{
    const std::string script =
        "$ErrorActionPreference = 'Stop'\n"
        "Add-Type -AssemblyName System.IO.Compression.FileSystem\n"
        "$dest = " + psQuote(destDir) + "\n"
        "if (-not (Test-Path -LiteralPath $dest)) { New-Item -ItemType Directory -Force -Path $dest | Out-Null }\n"
        "[System.IO.Compression.ZipFile]::ExtractToDirectory(" + psQuote(zipPath) + ", $dest)\n";
    std::string output;
    int code = -1;
    if (!runPowerShell(script, 60000, output, code, error)) return false;
    if (code != 0) {
        error = "cannot unpack the zip: " + trimmed(output);
        return false;
    }
    return true;
}

bool stageVerified(const Info& info, const std::string& zipPath, const std::string& sumsText,
    const std::string& restartArgs, std::string& stagedDir, std::string& error)
{
    stagedDir.clear();
    const std::string version = tagVersion(info.latest);
    if (version.empty()) {
        error = "release tag is not a version";
        return false;
    }
    std::string exeSha;
    std::string defaultSha;
    if (!sha256For(sumsText, kExeName, exeSha)) {
        error = std::string("SHA256SUMS.txt does not list a valid hash for ") + kExeName;
        return false;
    }
    if (!sha256For(sumsText, kDefaultOffsetsName, defaultSha)) {
        error = std::string("SHA256SUMS.txt does not list a valid hash for ") + kDefaultOffsetsName;
        return false;
    }
    if (!info.exeDigest.empty() && info.exeDigest != exeSha) {
        error = "SHA256SUMS.txt and the GitHub digest disagree for the exe";
        return false;
    }

    const std::filesystem::path dir = localDataDir() / L"staging" / widen(version);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        error = "cannot create the staging folder";
        return false;
    }
    const std::string dirText = narrow(dir.wstring());
    std::vector<std::string> names;
    if (!listZip(zipPath, names, error)) return false;
    const std::string bad = validateZipEntries(names);
    if (!bad.empty()) {
        error = bad;
        return false;
    }
    if (!extractZip(zipPath, dirText, error)) return false;

    std::string hex;
    std::string hashError;
    if (!sha256File(dir / widen(kExeName), hex, hashError)) {
        error = "cannot hash the staged exe: " + hashError;
        return false;
    }
    if (hex != exeSha) {
        error = "the staged exe does not match SHA256SUMS.txt";
        return false;
    }
    if (!sha256File(dir / widen(kDefaultOffsetsName), hex, hashError)) {
        error = "cannot hash the staged offsets.default.json: " + hashError;
        return false;
    }
    if (hex != defaultSha) {
        error = "the staged offsets.default.json does not match SHA256SUMS.txt";
        return false;
    }

    const std::filesystem::path stagedExe = dir / widen(kExeName);
    const std::wstring cmd = L"\"" + stagedExe.wstring() + L"\" --version";
    std::string output;
    int code = -1;
    if (!runHidden(cmd, 15000, output, code, error)) return false;
    if (code != 0 || !versionOutputMatches(output, version)) {
        error = "the new exe did not report version " + version;
        return false;
    }

    PendingUpdate pending;
    pending.version = version;
    pending.stagedDir = dirText;
    pending.exeSha256 = exeSha;
    pending.restartArgs = restartArgs;
    pending.stagedAt = nowSeconds();
    if (!writeSmallFile(localDataDir() / widen(kPendingName), serializePending(pending))) {
        error = "cannot write the pending update record";
        return false;
    }
    stagedDir = dirText;
    return true;
}

bool prepareApply(const std::string& installDir, const std::string& dataDir, ApplyPlan& plan,
    std::string& error)
{
    const std::filesystem::path dataPath = std::filesystem::path(widen(dataDir));
    const std::filesystem::path pendingPath = dataPath / widen(kPendingName);
    const std::string text = readSmallFile(pendingPath, kMaxCacheBytes);
    PendingUpdate pending;
    if (!parsePending(text, pending)) {
        std::error_code ec;
        if (!text.empty()) std::filesystem::remove(pendingPath, ec);
        error = text.empty() ? "no pending update" : "the pending update record is not valid";
        return false;
    }
    std::error_code ec;
    const std::filesystem::path staged = std::filesystem::path(widen(pending.stagedDir));
    const std::filesystem::path root = dataPath / L"staging";
    const std::string stagedAbs = lowered(narrow(std::filesystem::weakly_canonical(staged, ec).wstring()));
    if (ec) {
        std::filesystem::remove(pendingPath, ec);
        error = "the staged folder is not valid";
        return false;
    }
    const std::string rootAbs = lowered(narrow(std::filesystem::weakly_canonical(root, ec).wstring()));
    if (ec || stagedAbs.size() <= rootAbs.size() || stagedAbs.compare(0, rootAbs.size(), rootAbs) != 0
        || stagedAbs[rootAbs.size()] != '\\') {
        std::filesystem::remove(pendingPath, ec);
        error = "the staged folder is outside the update folder";
        return false;
    }
    const std::filesystem::path stagedExe = staged / widen(kExeName);
    std::string hex;
    std::string hashError;
    if (!sha256File(stagedExe, hex, hashError)) {
        std::filesystem::remove(pendingPath, ec);
        error = "the staged exe is missing";
        return false;
    }
    if (hex != pending.exeSha256) {
        std::filesystem::remove(pendingPath, ec);
        error = "the staged exe does not match the pending record";
        return false;
    }
    plan = makeApplyPlan(installDir, dataDir, pending);
    return true;
}

bool launchApply(const ApplyPlan& plan, unsigned long waitPid, std::string& error)
{
    const std::string script = buildApplyScript(plan, waitPid);
    if (!writeSmallFile(std::filesystem::path(widen(plan.scriptPath)), script)) {
        error = "cannot write the apply script";
        return false;
    }
    const std::wstring cmd = L"\"" + powershellPath()
        + L"\" -NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -File \""
        + widen(plan.scriptPath) + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::wstring mutableCmd = cmd;
    if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
            nullptr, nullptr, &si, &pi)) {
        error = "cannot start the apply helper (" + std::to_string(GetLastError()) + ")";
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

void start(const std::string& installed, const std::string& restartArgs, bool autoDownload)
{
    const auto state = sharedState();
    bool cached = false;
    Info cachedInfo;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->started) return;
        state->started = true;
        state->restartArgs = restartArgs;
        state->autoDownload = autoDownload;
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
        maybeAutoDownload(state, cachedInfo);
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
        state->autoDownloadVersion.clear();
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
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->downloading) return "download already in progress";
        if (state->info.staged == "ready") return "update already staged";
        if (state->info.status == Status::Current) return "already up to date";
        if (state->info.status != Status::Available) return "update check has not answered";
        if (!hasVerifiedDownloadOffer(state->info)) return "release has no zip asset with a checksum list";
    }
    std::error_code ec;
    std::filesystem::remove(localDataDir() / widen(kFailedName), ec);
    beginDownload(state);
    return "downloading " + snapshot().downloadAsset;
}

std::string installNow(const std::string& installDir)
{
    const auto state = sharedState();
    std::string restartArgs;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->info.staged != "ready" || state->info.stagedDir.empty()) return "no staged update";
        if (state->info.apply == "applying") return "install already running";
        restartArgs = state->restartArgs;
    }
    const std::string dataDir = narrow(localDataDir().wstring());
    ApplyPlan plan;
    std::string error;
    if (!prepareApply(installDir, dataDir, plan, error)) {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->info.apply = "failed";
        state->info.applyError = error;
        return "install failed: " + error;
    }
    plan.restartArgs = restartArgs;
    if (!launchApply(plan, GetCurrentProcessId(), error)) {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->info.apply = "failed";
        state->info.applyError = error;
        return "install failed: " + error;
    }
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->info.apply = "applying";
        state->info.applyError.clear();
    }
    state->exitRequested = true;
    return "installing update; the app restarts now";
}

bool exitRequested()
{
    return sharedState()->exitRequested.load();
}

bool applyPendingAtStartup(const std::string& installDir, const std::string& restartArgs)
{
    const std::string dataDir = narrow(localDataDir().wstring());
    std::error_code ec;
    if (!std::filesystem::exists(std::filesystem::path(widen(dataDir)) / widen(kPendingName), ec))
        return false;
    ApplyPlan plan;
    std::string error;
    if (!prepareApply(installDir, dataDir, plan, error)) {
        appendUpdateLog("pending update skipped: " + error);
        return false;
    }
    plan.restartArgs = restartArgs;
    if (!launchApply(plan, GetCurrentProcessId(), error)) {
        appendUpdateLog("cannot start the apply helper: " + error);
        return false;
    }
    appendUpdateLog("apply helper started for " + plan.version);
    return true;
}

bool openReleasePage(const std::string& url)
{
    const std::string safe = urlStartsWith(url, kReleasePagePrefix) ? url : std::string(kReleasePage);
    const std::wstring wide = widen(safe);
    const HINSTANCE result = ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<intptr_t>(result) > 32;
}

} // namespace wraith::update
