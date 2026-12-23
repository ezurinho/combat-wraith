#pragma once

// Pure helpers for the install step of the update: zip entry checks, the
// pending update record, the failed update record, the helper script text and
// the version check. No Windows type, no socket. update.cpp runs the script
// and update_test.cpp covers every rule on any platform.

#include <nlohmann/json.hpp>

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace wraith::update {

inline constexpr const char* kExeName = "combat-wraith.exe";
inline constexpr const char* kDefaultOffsetsName = "offsets.default.json";
inline constexpr const char* kBackupName = "combat-wraith.exe.bak";
inline constexpr const char* kPendingName = "pending-update.json";
inline constexpr const char* kFailedName = "failed-update.json";
inline constexpr const char* kApplyScriptName = "apply-update.ps1";
inline constexpr const char* kUpdateLogName = "update.log";
inline constexpr long long kFailedRetrySeconds = 24LL * 60LL * 60LL;

struct ApplyPlan {
    std::string version;      // tag without v, e.g. 1.29.0
    std::string installDir;
    std::string exePath;
    std::string stagedDir;
    std::string stagedExe;
    std::string backupPath;
    std::string scriptPath;
    std::string logPath;
    std::string pendingPath;
    std::string failedPath;
    std::string exeSha256;
    std::string restartArgs;
};

struct PendingUpdate {
    std::string version;
    std::string stagedDir;
    std::string exeSha256;
    std::string restartArgs;
    long long stagedAt = 0;
};

struct FailedUpdate {
    std::string version;
    long long at = 0;
};

// A zip entry must be a plain file name at the top of the archive. No folder
// prefix, no .., no drive letter, no backslash, no colon (NTFS stream) and no
// control character. The release zip carries four files at its root.
inline bool safeZipEntry(const std::string& name)
{
    if (name.empty() || name.size() > 96) return false;
    if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos) return false;
    if (name.find(':') != std::string::npos) return false;
    if (name == "." || name == "..") return false;
    if (name.find("..") != std::string::npos) return false;
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7F) return false;
    }
    return true;
}

// The files the release zip may carry. offsets.json and settings.json are
// never in the list: a zip that names them is rejected as a whole.
inline bool allowedZipEntry(const std::string& name)
{
    return name == kExeName || name == kDefaultOffsetsName || name == "README.md"
        || name == "LICENSE" || name == "RELEASE_NOTES.txt";
}

// Empty when every entry is safe and allowed and both required files are
// present; otherwise one short reason.
inline std::string validateZipEntries(const std::vector<std::string>& names)
{
    bool hasExe = false;
    bool hasOffsets = false;
    for (const std::string& name : names) {
        if (!safeZipEntry(name)) return "unsafe zip entry: " + name;
        if (!allowedZipEntry(name)) return "unexpected file in the zip: " + name;
        if (name == kExeName) hasExe = true;
        if (name == kDefaultOffsetsName) hasOffsets = true;
    }
    if (!hasExe) return std::string("the zip has no ") + kExeName;
    if (!hasOffsets) return std::string("the zip has no ") + kDefaultOffsetsName;
    return {};
}

// "sha256:<64 hex>" from the GitHub release asset digest. Returns the
// lowercase hex or an empty string when the field is absent or not sha256.
inline std::string parseDigest(const std::string& digest)
{
    const std::string prefix = "sha256:";
    if (digest.size() != prefix.size() + 64) return {};
    for (size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(digest[i])) != prefix[i]) return {};
    }
    std::string hex = digest.substr(prefix.size());
    for (char& c : hex) {
        if (c >= 'A' && c <= 'F') c = static_cast<char>(c - 'A' + 'a');
        const bool digit = c >= '0' && c <= '9';
        const bool lower = c >= 'a' && c <= 'f';
        if (!digit && !lower) return {};
    }
    return hex;
}

// The exe prints "combat-wraith <version>" for --version. Any other line or a
// different version fails the check.
inline bool versionOutputMatches(const std::string& output, const std::string& version)
{
    if (version.empty()) return false;
    const std::string want = "combat-wraith " + version;
    size_t start = 0;
    while (start <= output.size()) {
        const size_t end = output.find('\n', start);
        std::string line = output.substr(start, end == std::string::npos ? std::string::npos : end - start);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        size_t first = 0;
        while (first < line.size() && (line[first] == ' ' || line[first] == '\t')) ++first;
        if (line.substr(first) == want) return true;
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return false;
}

// PowerShell single-quoted string: '' is one quote, nothing expands.
inline std::string psQuote(const std::string& text)
{
    std::string out = "'";
    for (char c : text) {
        if (c == '\'') out += "''";
        else out.push_back(c);
    }
    out += "'";
    return out;
}

inline std::string serializePending(const PendingUpdate& pending)
{
    nlohmann::json doc;
    doc["version"] = pending.version;
    doc["staged_dir"] = pending.stagedDir;
    doc["exe_sha256"] = pending.exeSha256;
    doc["restart_args"] = pending.restartArgs;
    doc["staged_at"] = pending.stagedAt;
    return doc.dump(2);
}

inline bool parsePending(const std::string& text, PendingUpdate& out)
{
    try {
        const nlohmann::json doc = nlohmann::json::parse(text);
        if (!doc.is_object()) return false;
        auto str = [&doc](const char* key, std::string& value) {
            const auto it = doc.find(key);
            if (it == doc.end() || !it->is_string()) return false;
            value = it->get<std::string>();
            return true;
        };
        PendingUpdate pending;
        if (!str("version", pending.version) || !str("staged_dir", pending.stagedDir)
            || !str("exe_sha256", pending.exeSha256)) return false;
        const auto argsIt = doc.find("restart_args");
        if (argsIt != doc.end() && argsIt->is_string()) pending.restartArgs = argsIt->get<std::string>();
        const auto atIt = doc.find("staged_at");
        if (atIt != doc.end() && atIt->is_number_integer()) pending.stagedAt = atIt->get<long long>();
        if (pending.version.empty() || pending.version.size() > 32) return false;
        for (char c : pending.version) {
            if (!((c >= '0' && c <= '9') || c == '.')) return false;
        }
        if (pending.exeSha256.size() != 64) return false;
        for (char c : pending.exeSha256) {
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        }
        if (pending.stagedDir.empty() || pending.stagedDir.size() > 512) return false;
        if (pending.restartArgs.size() > 128) return false;
        out = pending;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

inline std::string serializeFailed(const FailedUpdate& failed)
{
    nlohmann::json doc;
    doc["version"] = failed.version;
    doc["at"] = failed.at;
    return doc.dump(2);
}

inline bool parseFailed(const std::string& text, FailedUpdate& out)
{
    try {
        const nlohmann::json doc = nlohmann::json::parse(text);
        if (!doc.is_object()) return false;
        const auto versionIt = doc.find("version");
        const auto atIt = doc.find("at");
        if (versionIt == doc.end() || !versionIt->is_string()) return false;
        if (atIt == doc.end() || !atIt->is_number_integer()) return false;
        FailedUpdate failed;
        failed.version = versionIt->get<std::string>();
        failed.at = atIt->get<long long>();
        if (failed.version.empty() || failed.version.size() > 32) return false;
        out = failed;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// A version that failed to install is skipped for a day, so a bad release
// cannot make every launch download and roll back again.
inline bool failedRecently(const std::string& text, const std::string& version, long long now,
    long long retrySeconds = kFailedRetrySeconds)
{
    FailedUpdate failed;
    if (!parseFailed(text, failed)) return false;
    if (failed.version != version) return false;
    if (failed.at > now) return false;
    return now - failed.at < retrySeconds;
}

inline ApplyPlan makeApplyPlan(const std::string& installDir, const std::string& dataDir,
    const PendingUpdate& pending)
{
    ApplyPlan plan;
    plan.version = pending.version;
    plan.installDir = installDir;
    plan.exePath = installDir + "\\" + kExeName;
    plan.stagedDir = pending.stagedDir;
    plan.stagedExe = pending.stagedDir + "\\" + kExeName;
    plan.backupPath = installDir + "\\" + kBackupName;
    plan.scriptPath = dataDir + "\\" + kApplyScriptName;
    plan.logPath = dataDir + "\\" + kUpdateLogName;
    plan.pendingPath = dataDir + "\\" + kPendingName;
    plan.failedPath = dataDir + "\\" + kFailedName;
    plan.exeSha256 = pending.exeSha256;
    plan.restartArgs = pending.restartArgs;
    return plan;
}

// The helper script runs hidden after the app exits. It waits for the old
// process, checks the staged exe hash again, keeps a backup, swaps the exe and
// the data files, checks --version, starts the new exe and rolls back when any
// step fails. It never copies offsets.json or settings.json.
inline std::string buildApplyScript(const ApplyPlan& plan, unsigned long waitPid)
{
    std::string s;
    s += "$ErrorActionPreference = 'Stop'\n";
    s += "$log = " + psQuote(plan.logPath) + "\n";
    s += "function Write-Log([string]$line) {\n";
    s += "  $stamp = (Get-Date).ToString('yyyy-MM-dd HH:mm:ss')\n";
    s += "  for ($i = 0; $i -lt 5; $i++) {\n";
    s += "    try {\n";
    s += "      Add-Content -LiteralPath $log -Value ($stamp + ' ' + $line) -Encoding UTF8\n";
    s += "      return\n";
    s += "    } catch {\n";
    s += "      Start-Sleep -Milliseconds 100\n";
    s += "    }\n";
    s += "  }\n";
    s += "}\n";
    s += "function Remove-Stage([string]$path) {\n";
    s += "  for ($i = 0; $i -lt 5; $i++) {\n";
    s += "    Remove-Item -LiteralPath $path -Recurse -Force -ErrorAction SilentlyContinue\n";
    s += "    if (-not (Test-Path -LiteralPath $path)) { return }\n";
    s += "    Start-Sleep -Milliseconds 200\n";
    s += "  }\n";
    s += "}\n";
    s += "function Get-Sha256([string]$path) {\n";
    s += "  $sha = [System.Security.Cryptography.SHA256]::Create()\n";
    s += "  try {\n";
    s += "    $stream = [System.IO.File]::OpenRead($path)\n";
    s += "    try { $bytes = $sha.ComputeHash($stream) } finally { $stream.Dispose() }\n";
    s += "    return ([System.BitConverter]::ToString($bytes) -replace '-', '').ToLower()\n";
    s += "  } finally { $sha.Dispose() }\n";
    s += "}\n";
    s += "$version = " + psQuote(plan.version) + "\n";
    s += "$staged = " + psQuote(plan.stagedDir) + "\n";
    s += "$install = " + psQuote(plan.installDir) + "\n";
    s += "$exe = " + psQuote(plan.exePath) + "\n";
    s += "$newExe = " + psQuote(plan.stagedExe) + "\n";
    s += "$backup = " + psQuote(plan.backupPath) + "\n";
    s += "$pending = " + psQuote(plan.pendingPath) + "\n";
    s += "$failed = " + psQuote(plan.failedPath) + "\n";
    s += "$expected = " + psQuote(plan.exeSha256) + "\n";
    s += "$restart = " + psQuote(plan.restartArgs) + "\n";
    s += "$waitPid = " + std::to_string(waitPid) + "\n";
    s += "$replaced = $false\n";
    s += "try {\n";
    s += "  Write-Log ('apply start version=' + $version)\n";
    s += "  if ($waitPid -gt 0) {\n";
    s += "    $deadline = (Get-Date).AddSeconds(30)\n";
    s += "    while ((Get-Process -Id $waitPid -ErrorAction SilentlyContinue) -and ((Get-Date) -lt $deadline)) {\n";
    s += "      Start-Sleep -Milliseconds 200\n";
    s += "    }\n";
    s += "    if (Get-Process -Id $waitPid -ErrorAction SilentlyContinue) {\n";
    s += "      Write-Log 'old process still running; stop'\n";
    s += "      if ($restart) { Start-Process -FilePath $exe -ArgumentList $restart -WindowStyle Hidden | Out-Null }\n";
    s += "      else { Start-Process -FilePath $exe -WindowStyle Hidden | Out-Null }\n";
    s += "      exit 2\n";
    s += "    }\n";
    s += "  }\n";
    s += "  if (-not (Test-Path -LiteralPath $newExe)) { throw 'staged exe is missing' }\n";
    s += "  $hash = Get-Sha256 $newExe\n";
    s += "  if ($hash -ne $expected) { throw ('staged exe hash mismatch: ' + $hash) }\n";
    s += "  if (Test-Path -LiteralPath $exe) {\n";
    s += "    Copy-Item -LiteralPath $exe -Destination $backup -Force\n";
    s += "  }\n";
    s += "  $temp = Join-Path $install 'combat-wraith.exe.new'\n";
    s += "  Copy-Item -LiteralPath $newExe -Destination $temp -Force\n";
    s += "  Move-Item -LiteralPath $temp -Destination $exe -Force\n";
    s += "  $replaced = $true\n";
    s += "  foreach ($name in @('offsets.default.json', 'README.md', 'LICENSE')) {\n";
    s += "    $src = Join-Path $staged $name\n";
    s += "    if (Test-Path -LiteralPath $src) {\n";
    s += "      Copy-Item -LiteralPath $src -Destination (Join-Path $install $name) -Force\n";
    s += "    }\n";
    s += "  }\n";
    s += "  $printed = (& $exe --version 2>&1 | Out-String)\n";
    s += "  if ($LASTEXITCODE -ne 0 -or ($printed -notmatch [regex]::Escape($version))) {\n";
    s += "    throw ('new exe --version failed: ' + $printed.Trim())\n";
    s += "  }\n";
    s += "  Remove-Item -LiteralPath $pending -Force -ErrorAction SilentlyContinue\n";
    s += "  Write-Log 'installed; starting new version'\n";
    s += "  if ($restart) {\n";
    s += "    $proc = Start-Process -FilePath $exe -ArgumentList $restart -WindowStyle Hidden -PassThru\n";
    s += "  } else {\n";
    s += "    $proc = Start-Process -FilePath $exe -WindowStyle Hidden -PassThru\n";
    s += "  }\n";
    s += "  Start-Sleep -Seconds 4\n";
    s += "  $proc.Refresh()\n";
    s += "  if ($proc.HasExited -and $proc.ExitCode -ne 0) {\n";
    s += "    throw ('new exe exited with code ' + $proc.ExitCode)\n";
    s += "  }\n";
    s += "  Remove-Stage $staged\n";
    s += "  Write-Log ('apply ok version=' + $version)\n";
    s += "  exit 0\n";
    s += "} catch {\n";
    s += "  Write-Log ('apply failed: ' + $_.Exception.Message)\n";
    s += "  Remove-Item -LiteralPath $pending -Force -ErrorAction SilentlyContinue\n";
    s += "  $stamp = [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()\n";
    s += "  try { Set-Content -LiteralPath $failed -Value ('{\"version\":\"' + $version + '\",\"at\":' + $stamp + '}') -Encoding ASCII } catch { }\n";
    s += "  if ($replaced -and (Test-Path -LiteralPath $backup)) {\n";
    s += "    $restored = $false\n";
    s += "    for ($i = 0; $i -lt 5; $i++) {\n";
    s += "      try { Copy-Item -LiteralPath $backup -Destination $exe -Force; $restored = $true; break } catch { Start-Sleep -Milliseconds 200 }\n";
    s += "    }\n";
    s += "    if ($restored) {\n";
    s += "      Write-Log 'rollback: old exe restored'\n";
    s += "      try {\n";
    s += "        if ($restart) { Start-Process -FilePath $exe -ArgumentList $restart -WindowStyle Hidden | Out-Null }\n";
    s += "        else { Start-Process -FilePath $exe -WindowStyle Hidden | Out-Null }\n";
    s += "      } catch { }\n";
    s += "    }\n";
    s += "  }\n";
    s += "  Remove-Stage $staged\n";
    s += "  exit 1\n";
    s += "}\n";
    return s;
}

} // namespace wraith::update
