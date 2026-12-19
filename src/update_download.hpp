#pragma once

// Resumable, retrying asset download. The state machine is pure: it asks a
// fetch callback for one HTTP attempt (offset, part path), hashes the finished
// part with a callback and sleeps through another one. update.cpp plugs WinHTTP
// and BCrypt in; the tests plug fakes and, on Windows, a loopback HTTP server.

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#endif

namespace wraith::update {

struct FetchOutcome {
    bool transportOk = false; // false: network error, timeout or short body
    int status = 0;           // HTTP status when transportOk is true
    std::string error;
};

struct DownloadResult {
    bool ok = false;
    std::string error;
    int attempts = 0;
    bool resumed = false; // at least one attempt started from existing bytes
};

inline unsigned long long fileBytes(const std::string& path)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size(std::filesystem::path(path), ec);
    return ec ? 0ULL : static_cast<unsigned long long>(size);
}

inline void removeQuiet(const std::string& path)
{
    std::error_code ec;
    std::filesystem::remove(std::filesystem::path(path), ec);
}

// fetch(url, offset, partPath) appends to partPath when offset > 0 and
// truncates it when offset == 0. It must keep the bytes it already read when
// it reports transportOk = false so the next attempt can resume.
// hash(path) returns the lowercase hex SHA-256 of the file or "" on error.
// sleep(attempt) waits before the next try; attempt starts at 1.
template <class Fetch, class Hash, class Sleep>
DownloadResult downloadResumable(const std::string& url, const std::string& partPath,
    const std::string& expectedSha, Fetch fetch, Hash hash, Sleep sleep, int maxAttempts = 4)
{
    DownloadResult result;
    if (expectedSha.size() != 64) {
        result.error = "expected SHA-256 is not 64 hex characters";
        return result;
    }
    if (maxAttempts < 1) maxAttempts = 1;
    std::string lastError = "download failed";
    int mismatches = 0;
    for (int attempt = 1; attempt <= maxAttempts; ++attempt) {
        result.attempts = attempt;
        unsigned long long have = fileBytes(partPath);
        if (have > 0) result.resumed = true;
        const FetchOutcome out = fetch(url, have, partPath);
        if (!out.transportOk) {
            // Keep whatever landed in the part file; the next attempt resumes.
            lastError = out.error.empty() ? "network error" : out.error;
            if (attempt < maxAttempts) sleep(attempt);
            continue;
        }
        if (out.status == 404 || out.status == 403 || out.status == 400 || out.status == 410) {
            result.error = "HTTP " + std::to_string(out.status);
            return result;
        }
        if (out.status == 416) {
            // The part is already at least as long as the file on the server.
            // It is only done when it hashes right; otherwise start over.
            if (hash(partPath) == expectedSha) {
                result.ok = true;
                result.resumed = true;
                return result;
            }
            removeQuiet(partPath);
            lastError = "range not satisfiable, restarted";
            if (attempt < maxAttempts) sleep(attempt);
            continue;
        }
        if (out.status != 200 && out.status != 206) {
            lastError = "HTTP " + std::to_string(out.status);
            if (attempt < maxAttempts) sleep(attempt);
            continue;
        }
        if (out.status == 206 && fileBytes(partPath) <= have) {
            lastError = "resume made no progress";
            if (attempt < maxAttempts) sleep(attempt);
            continue;
        }
        const std::string actual = hash(partPath);
        if (actual.empty()) {
            removeQuiet(partPath);
            result.error = "cannot hash the downloaded file";
            return result;
        }
        if (actual != expectedSha) {
            // A wrong hash is not fixed by waiting: drop the part and fetch
            // it again from zero at most once, then give up.
            removeQuiet(partPath);
            lastError = "sha256 mismatch: got " + actual + ", expected " + expectedSha;
            if (++mismatches > 1) {
                result.error = lastError;
                return result;
            }
            if (attempt < maxAttempts) sleep(attempt);
            continue;
        }
        result.ok = true;
        return result;
    }
    result.error = lastError;
    return result;
}

#ifdef _WIN32

// One WinHTTP GET with Range support. offset == 0 truncates partPath; offset >
// 0 appends to it. A transport failure leaves the part file with the bytes
// received so far. Only https is accepted unless allowLoopback is set (tests).
inline FetchOutcome winHttpFetchRange(const std::string& url, unsigned long long offset,
    const std::string& partPath, size_t maxBytes, int budgetMs, bool allowLoopback = false)
{
    FetchOutcome out;
    const int wideLen = MultiByteToWideChar(CP_UTF8, 0, url.c_str(), static_cast<int>(url.size()), nullptr, 0);
    if (wideLen <= 0) {
        out.error = "cannot decode url";
        return out;
    }
    std::wstring wide(static_cast<size_t>(wideLen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, url.c_str(), static_cast<int>(url.size()), wide.data(), wideLen);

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
    if (!WinHttpCrackUrl(wide.c_str(), static_cast<DWORD>(wide.size()), 0, &parts)) {
        out.error = "cannot parse URL";
        return out;
    }
    const bool https = parts.nScheme == INTERNET_SCHEME_HTTPS;
    const bool loop = allowLoopback && parts.nScheme == INTERNET_SCHEME_HTTP
        && (std::wstring(host) == L"127.0.0.1" || std::wstring(host) == L"localhost");
    if (!https && !loop) {
        out.error = "URL is not https";
        return out;
    }
    const std::wstring target = std::wstring(path) + std::wstring(extra);

    HINTERNET session = WinHttpOpen(L"combat-wraith-updater", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        session = WinHttpOpen(L"combat-wraith-updater", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!session) {
        out.error = "WinHttpOpen failed (" + std::to_string(GetLastError()) + ")";
        return out;
    }
    WinHttpSetTimeouts(session, 3000, 3000, 3000, 15000);
    HINTERNET connection = WinHttpConnect(session, host, parts.nPort, 0);
    HINTERNET request = nullptr;
    if (connection) {
        request = WinHttpOpenRequest(connection, L"GET", target.c_str(), nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, https ? WINHTTP_FLAG_SECURE : 0);
    }
    auto closeAll = [&]() {
        if (request) WinHttpCloseHandle(request);
        if (connection) WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
    };
    if (!request) {
        out.error = "WinHttpConnect/OpenRequest failed (" + std::to_string(GetLastError()) + ")";
        closeAll();
        return out;
    }
    std::wstring rangeHeader;
    if (offset > 0) {
        rangeHeader = L"Range: bytes=" + std::to_wstring(offset) + L"-\r\n";
    }
    if (!WinHttpSendRequest(request, rangeHeader.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : rangeHeader.c_str(),
            rangeHeader.empty() ? 0 : static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        || !WinHttpReceiveResponse(request, nullptr)) {
        out.error = "send/receive failed (" + std::to_string(GetLastError()) + ")";
        closeAll();
        return out;
    }
    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
        out.error = "status query failed (" + std::to_string(GetLastError()) + ")";
        closeAll();
        return out;
    }
    out.status = static_cast<int>(status);
    out.transportOk = true;
    if (status != 200 && status != 206) {
        closeAll();
        return out;
    }

    // Content-Length tells us whether the body ended early.
    unsigned long long contentLength = 0;
    {
        wchar_t lengthText[64]{};
        DWORD lengthSize = sizeof(lengthText);
        if (WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                lengthText, &lengthSize, WINHTTP_NO_HEADER_INDEX)) {
            contentLength = _wcstoui64(lengthText, nullptr, 10);
        }
    }

    const bool append = status == 206 && offset > 0;
    std::FILE* file = nullptr;
    if (_wfopen_s(&file, std::filesystem::path(partPath).wstring().c_str(), append ? L"ab" : L"wb") != 0
        || !file) {
        out.transportOk = false;
        out.error = "cannot open part file";
        closeAll();
        return out;
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(budgetMs);
    unsigned long long total = append ? offset : 0ULL;
    unsigned long long received = 0;
    std::vector<char> chunk(16384);
    bool failed = false;
    for (;;) {
        if (std::chrono::steady_clock::now() >= deadline) {
            out.error = "timed out";
            failed = true;
            break;
        }
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request, &available)) {
            out.error = "WinHttpQueryDataAvailable failed (" + std::to_string(GetLastError()) + ")";
            failed = true;
            break;
        }
        if (available == 0) break;
        const DWORD want = available < chunk.size() ? available : static_cast<DWORD>(chunk.size());
        DWORD read = 0;
        if (!WinHttpReadData(request, chunk.data(), want, &read)) {
            out.error = "WinHttpReadData failed (" + std::to_string(GetLastError()) + ")";
            failed = true;
            break;
        }
        if (read == 0) break;
        if (total + read > maxBytes) {
            out.error = "response larger than " + std::to_string(maxBytes) + " bytes";
            failed = true;
            break;
        }
        if (std::fwrite(chunk.data(), 1, read, file) != read) {
            out.error = "write failed";
            failed = true;
            break;
        }
        total += read;
        received += read;
    }
    std::fflush(file);
    std::fclose(file);
    closeAll();
    if (!failed && contentLength > 0 && received < contentLength) {
        out.error = "short body: got " + std::to_string(received) + " of " + std::to_string(contentLength);
        failed = true;
    }
    if (failed) out.transportOk = false;
    return out;
}

#endif

} // namespace wraith::update
