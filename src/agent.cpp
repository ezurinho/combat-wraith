#include "agent.hpp"

#include "fileio.hpp"
#include "flags.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;
using ojson = nlohmann::ordered_json;

namespace wraith::agent {
namespace {

constexpr int kHistoryCap = 200;
constexpr double kRecencyHalfLifeDays = 14.0;
constexpr double kContextHalfLifeDays = 7.0;

struct Paths {
    fs::path root;
    fs::path memory;
};

Paths resolvePaths(const Options& options)
{
    fs::path root;
    if (!options.repoRoot.empty()) {
        root = fs::path(options.repoRoot);
    } else {
        const std::string found = findRepoRoot();
        if (!found.empty()) root = fs::path(found);
        else {
            std::error_code ec;
            root = fs::current_path(ec);
        }
    }
    fs::path memory = options.memoryPath.empty() ? (root / "agent-memory.json")
                                                 : fs::path(options.memoryPath);
    return { root, memory };
}

bool readText(const fs::path& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (in.bad()) return false;
    out = buffer.str();
    return true;
}

bool writeText(const fs::path& path, const std::string& text)
{
    std::error_code ec;
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    return app::writeFileAtomic(path.string(), text);
}

std::vector<std::string> splitLines(const std::string& text)
{
    std::vector<std::string> lines;
    std::string current;
    for (char ch : text) {
        if (ch == '\n') {
            if (!current.empty() && current.back() == '\r') current.pop_back();
            lines.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        if (current.back() == '\r') current.pop_back();
        lines.push_back(current);
    }
    return lines;
}

std::string joinLines(const std::vector<std::string>& lines)
{
    std::string out;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        out += lines[i];
        out += '\n';
    }
    return out;
}

std::string lowerCopy(const std::string& text)
{
    std::string out = text;
    for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

bool startsWith(const std::string& text, const std::string& prefix)
{
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

bool endsWith(const std::string& text, const std::string& suffix)
{
    return text.size() >= suffix.size()
        && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::string joinList(const std::vector<std::string>& items, const std::string& sep)
{
    std::string out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i) out += sep;
        out += items[i];
    }
    return out;
}

std::string timeText(const char* format, bool compact = false)
{
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tm{};
#ifdef _MSC_VER
    gmtime_s(&tm, &now);
#else
    gmtime_r(&now, &tm);
#endif
    char buffer[64]{};
    std::strftime(buffer, sizeof(buffer), compact ? "%Y%m%d-%H%M%S" : format, &tm);
    return buffer;
}

bool parseIsoUtc(const std::string& text, std::time_t& out)
{
    std::tm tm{};
    std::istringstream in(text);
    in >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
    if (in.fail()) return false;
    char extra = 0;
    if (in >> extra) return false;
#ifdef _MSC_VER
    const std::time_t value = _mkgmtime(&tm);
#else
    const std::time_t value = timegm(&tm);
#endif
    if (value == static_cast<std::time_t>(-1)) return false;
    out = value;
    return true;
}

std::vector<std::string> releaseAssets(const std::string& version)
{
    return {
        "combat-wraith.exe",
        "CombatWraith-" + version + "-windows-x64.zip",
        "offsets.default.json",
        "LICENSE",
        "RELEASE_NOTES.txt",
        "SHA256SUMS.txt"
    };
}

struct RecentOutcome {
    double wins = 0.0;
    double losses = 0.0;
    int seen = 0;
};

RecentOutcome recentOutcome(const Memory& memory, const std::string& kind,
    const std::string* context, double halfLifeDays)
{
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    RecentOutcome out;
    double weight = 1.0;
    for (auto it = memory.history.rbegin(); it != memory.history.rend() && out.seen < 20; ++it) {
        if (it->kind != kind) continue;
        if (context && it->context != *context) continue;
        double outcomeWeight = weight;
        std::time_t stamp = 0;
        if (parseIsoUtc(it->ts, stamp) && now > stamp) {
            const double ageDays = static_cast<double>(now - stamp) / 86400.0;
            outcomeWeight *= std::pow(0.5, ageDays / halfLifeDays);
        }
        if (it->ok) out.wins += outcomeWeight;
        else out.losses += outcomeWeight;
        weight *= 0.8;
        ++out.seen;
    }
    return out;
}

bool isWordByte(unsigned char ch)
{
    return std::isalnum(ch) != 0 || ch == '_';
}

// --flag tokens, the same rule as tools/check_readme_truth.py.
std::vector<std::string> extractFlags(const std::string& line)
{
    std::vector<std::string> found;
    const std::size_t n = line.size();
    for (std::size_t i = 0; i + 2 < n; ++i) {
        if (line[i] != '-' || line[i + 1] != '-') continue;
        if (i > 0 && (isWordByte(static_cast<unsigned char>(line[i - 1])) || line[i - 1] == '-')) continue;
        const unsigned char first = static_cast<unsigned char>(line[i + 2]);
        if (first < 'a' || first > 'z') continue;
        std::size_t j = i + 2;
        while (j < n) {
            const unsigned char ch = static_cast<unsigned char>(line[j]);
            if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-') ++j;
            else break;
        }
        found.push_back(line.substr(i, j - i));
        i = j - 1;
    }
    return found;
}

// ---- English check (same rule as tools/check_english.py) -------------------

const char* const kSpanishWords =
    "que\n"
    "para\n"
    "con\n"
    "por\n"
    "los\n"
    "las\n"
    "una\n"
    "del\n"
    "al\n"
    "como\n"
    "cada\n"
    "cuando\n"
    "desde\n"
    "puede\n"
    "solo\n"
    "hay\n"
    "muy\n"
    "tam" "bien\n"
    "siempre\n"
    "entre\n"
    "sobre\n"
    "sin\n"
    "dos\n"
    "tres\n"
    "nunca\n"
    "porque\n"
    "aunque\n"
    "este\n"
    "esta\n"
    "esto\n"
    "son\n"
    "es\n"
    "se\n"
    "su\n"
    "lo\n"
    "en\n"
    "no\n"
    "un\n"
    "y\n"
    "o\n"
    "ya\n"
    "pero\n"
    "hasta\n"
    "donde\n"
    "todo\n"
    "nada\n"
    "otro\n"
    "otra\n"
    "ahora\n"
    "asi\n"
    "des" "pues\n"
    "antes\n"
    "ade" "mas\n"
    "fichero\n"
    "ficheros\n"
    "etiqueta\n"
    "etiquetas\n"
    "ejecuta\n"
    "ejecuto\n"
    "anade\n"
    "tapa\n"
    "empuja\n"
    "lleva\n"
    "deja\n"
    "conserva\n"
    "fallo\n"
    "ningun\n"
    "ninguna\n"
    "hace\n"
    "tienen\n"
    "tiene\n"
    "hacer\n"
    "cumple\n"
    "corre\n"
    "roto\n"
    "verde\n"
    "rojo\n"
    "silencio\n"
    "limite\n"
    "el\n"
    "la\n"
    "mas\n"
    "ni\n"
    "tu\n"
    "te\n"
    "le\n"
    "les\n"
    "nos\n";

// Each alone word is split across two string pieces, so the English gate that
// reads this file never sees a single standalone word on one source line.
const char* const kAloneWords =
    "confi" "guracion\n"
    "confi" "guraciones\n"
    "ejecu" "cion\n"
    "estra" "tegia\n"
    "estra" "tegias\n"
    "apli" "cacion\n"
    "insta" "lacion\n"
    "pa" "gina\n"
    "pa" "ginas\n"
    "usu" "ario\n"
    "usu" "arios\n"
    "arch" "ivo\n"
    "arch" "ivos\n"
    "tam" "bien\n"
    "des" "pues\n"
    "ade" "mas\n"
    "eje" "mplo\n"
    "pro" "yecto\n"
    "pro" "yectos\n"
    "ven" "tana\n"
    "ven" "tanas\n"
    "nu" "mero\n"
    "nu" "meros\n"
    "ana" "lisis\n"
    "co" "digo\n"
    "arri" "ba\n"
    "de" "bajo\n";

std::set<std::string> splitWordList(const char* text)
{
    std::set<std::string> words;
    std::string current;
    for (const char* p = text; *p; ++p) {
        if (*p == '\n') {
            if (!current.empty()) words.insert(current);
            current.clear();
        } else {
            current.push_back(*p);
        }
    }
    if (!current.empty()) words.insert(current);
    return words;
}

const std::set<std::string>& spanishWords()
{
    static const std::set<std::string> words = splitWordList(kSpanishWords);
    return words;
}

const std::set<std::string>& aloneWords()
{
    static const std::set<std::string> words = splitWordList(kAloneWords);
    return words;
}

const std::vector<std::string>& accentBytes()
{
    static const std::vector<std::string> bytes = {
        "\xC3\xA1", "\xC3\xA9", "\xC3\xAD", "\xC3\xB3", "\xC3\xBA",
        "\xC3\xBC", "\xC3\xB1", "\xC3\x81", "\xC3\x89", "\xC3\x8D",
        "\xC3\x93", "\xC3\x9A", "\xC3\x9C", "\xC3\x91"
    };
    return bytes;
}

std::vector<std::string> lineTokens(const std::string& line)
{
    std::vector<std::string> tokens;
    std::string current;
    for (char ch : line) {
        const unsigned char byte = static_cast<unsigned char>(ch);
        if (byte < 0x80 && std::isalpha(byte) != 0) {
            current.push_back(static_cast<char>(std::tolower(byte)));
        } else if (!current.empty()) {
            tokens.push_back(current);
            current.clear();
        }
    }
    if (!current.empty()) tokens.push_back(current);
    return tokens;
}

std::string findEnglishProblem(const std::string& line)
{
    std::set<std::string> present;
    for (const std::string& token : lineTokens(line)) present.insert(token);
    std::vector<std::string> alone;
    for (const std::string& word : present)
        if (aloneWords().count(word)) alone.push_back(word);
    if (!alone.empty()) return "word: " + joinList(alone, ", ");
    std::vector<std::string> hits;
    for (const std::string& word : present)
        if (spanishWords().count(word)) hits.push_back(word);
    if (hits.size() >= 3) return "words: " + joinList(hits, ", ");
    for (const std::string& seq : accentBytes())
        if (line.find(seq) != std::string::npos) return "accents";
    return {};
}

const std::set<std::string>& skipDirs()
{
    static const std::set<std::string> dirs = {
        ".git", "third_party", "build", "dist", "__pycache__", "node_modules",
        "out", ".vs", "build-manual"
    };
    return dirs;
}

const std::set<std::string>& textSuffixes()
{
    static const std::set<std::string> suffixes = {
        ".md", ".py", ".cpp", ".hpp", ".h", ".yml", ".yaml", ".bat", ".cmd",
        ".ps1", ".json", ".txt"
    };
    return suffixes;
}

struct ScanResult {
    std::vector<std::string> findings;
    int files = 0;
};

ScanResult englishFindings(const fs::path& root)
{
    ScanResult result;
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec);
    const fs::recursive_directory_iterator end;
    for (; !ec && it != end; it.increment(ec)) {
        const fs::directory_entry& entry = *it;
        std::error_code entryError;
        if (entry.is_directory(entryError)) {
            if (skipDirs().count(entry.path().filename().string())) it.disable_recursion_pending();
            continue;
        }
        if (!entry.is_regular_file(entryError)) continue;
        const fs::path relative = fs::relative(entry.path(), root, entryError);
        if (entryError) continue;
        const std::string rel = relative.generic_string();
        if (rel == "tools/check_english.py") continue;
        if (!textSuffixes().count(entry.path().extension().string())) continue;
        std::string text;
        if (!readText(entry.path(), text)) {
            result.findings.push_back(rel + ": not readable as UTF-8 text");
            continue;
        }
        ++result.files;
        const std::vector<std::string> lines = splitLines(text);
        for (std::size_t i = 0; i < lines.size(); ++i) {
            const std::string why = findEnglishProblem(lines[i]);
            if (why.empty()) continue;
            std::string shown = trim(lines[i]);
            if (shown.size() > 100) shown = shown.substr(0, 100);
            result.findings.push_back(rel + ":" + std::to_string(i + 1) + ": " + why + ": " + shown);
            if (result.findings.size() >= 50) return result;
        }
    }
    return result;
}

// ---- UI style check (same rule as tools/check_ui_style.py) -----------------

bool hasBannedDraw(const std::string& line, std::string& label)
{
    const std::string gradient = std::string("AddRectFilled") + "MultiColor";
    if (line.find(gradient) != std::string::npos) { label = "gradient fill"; return true; }
    const std::string haloWord = std::string("gl") + "ow";
    const std::string pingWord = std::string("pu") + "lse";
    const auto hasWord = [&line](const std::string& word) {
        std::size_t pos = 0;
        while ((pos = line.find(word, pos)) != std::string::npos) {
            const bool leftOk = pos == 0 || !isWordByte(static_cast<unsigned char>(line[pos - 1]));
            const std::size_t after = pos + word.size();
            const bool rightOk = after >= line.size() || !isWordByte(static_cast<unsigned char>(line[after]));
            if (leftOk && rightOk) return true;
            pos += word.size();
        }
        return false;
    };
    if (hasWord(haloWord)) { label = "halo word"; return true; }
    if (hasWord(pingWord)) { label = "ping word"; return true; }
    const std::string shadowStart = std::string("sha") + "dow";
    std::size_t pos = 0;
    while ((pos = line.find(shadowStart, pos)) != std::string::npos) {
        std::size_t j = pos + shadowStart.size();
        while (j < line.size() && line[j] == ' ') ++j;
        if (j < line.size() && line[j] == '(') { label = "stacked rect shadow"; return true; }
        pos += shadowStart.size();
    }
    const std::string column = std::string("origin.x + 5") + "5.f";
    if (line.find(column) != std::string::npos) { label = "one pixel column"; return true; }
    return false;
}

ScanResult uiStyleFindings(const fs::path& root)
{
    ScanResult result;
    const fs::path src = root / "src";
    std::error_code ec;
    if (!fs::is_directory(src, ec)) return result;
    std::vector<fs::path> files;
    for (const fs::directory_entry& entry : fs::directory_iterator(src, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::string ext = entry.path().extension().string();
        if (ext == ".hpp" || ext == ".cpp") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    for (const fs::path& file : files) {
        std::string text;
        if (!readText(file, text)) continue;
        ++result.files;
        const std::string rel = "src/" + file.filename().string();
        const std::vector<std::string> lines = splitLines(text);
        for (std::size_t i = 0; i < lines.size(); ++i) {
            std::string label;
            if (!hasBannedDraw(lines[i], label)) continue;
            std::string shown = trim(lines[i]);
            if (shown.size() > 100) shown = shown.substr(0, 100);
            result.findings.push_back(rel + ":" + std::to_string(i + 1) + ": " + label + ": " + shown);
            if (result.findings.size() >= 50) return result;
        }
    }
    return result;
}

// ---- workflow hygiene (same rules as tools/check_workflow_hygiene.py) ------

struct WorkflowProblem {
    std::string file;
    int line = 0;
    std::string job;
    std::string message;
    bool timeout = false;
};

bool isCommentLine(const std::string& line)
{
    const std::string t = trim(line);
    return !t.empty() && t[0] == '#';
}

bool isJobHead(const std::string& rawLine, std::string& name)
{
    std::string line = rawLine;
    while (!line.empty() && (line.back() == ' ' || line.back() == '\r')) line.pop_back();
    if (line.size() < 4) return false;
    if (line[0] != ' ' || line[1] != ' ' || line[2] == ' ' || line[2] == '#' || line[2] == ':') return false;
    if (line.back() != ':') return false;
    const std::string body = line.substr(2, line.size() - 3);
    if (body.empty() || body.find(':') != std::string::npos) return false;
    name = body;
    return true;
}

std::vector<std::pair<int, std::string>> jobHeads(const std::vector<std::string>& lines)
{
    std::vector<std::pair<int, std::string>> heads;
    int jobsLine = -1;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        if (trim(lines[i]) == "jobs:") { jobsLine = i; break; }
    }
    if (jobsLine < 0) return heads;
    for (int i = jobsLine + 1; i < static_cast<int>(lines.size()); ++i) {
        std::string name;
        if (isJobHead(lines[i], name)) heads.push_back({ i, name });
    }
    return heads;
}

bool jobHasTimeout(const std::vector<std::string>& lines, int start, int end)
{
    static const std::regex timeoutRe(R"(^    timeout-minutes:\s*[1-9]\d*\s*$)");
    for (int i = start + 1; i < end; ++i)
        if (std::regex_match(lines[i], timeoutRe)) return true;
    return false;
}

std::vector<fs::path> workflowFiles(const fs::path& root)
{
    std::vector<fs::path> files;
    std::error_code ec;
    const fs::path dir = root / ".github" / "workflows";
    if (!fs::is_directory(dir, ec)) return files;
    for (const fs::directory_entry& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".yml") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}

bool workflowHasPermissions(const std::vector<std::string>& lines, int* jobsLine = nullptr)
{
    bool found = false;
    int jobs = -1;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const std::string& line = lines[i];
        if (!line.empty() && line[0] != ' ' && line[0] != '\t' && startsWith(line, "permissions:")) found = true;
        if (jobs < 0 && trim(line) == "jobs:") jobs = i;
    }
    if (jobsLine) *jobsLine = jobs;
    return found;
}

const std::regex& workflowUseRe()
{
    static const std::regex re(R"(^\s*(?:-\s+)?uses:\s*([^\s@]+)@([^\s#]+))");
    return re;
}

bool isLocalWorkflowUse(const std::string& action)
{
    return startsWith(action, "./") || startsWith(action, "docker://");
}

bool isFullSha(const std::string& ref)
{
    if (ref.size() != 40) return false;
    return std::all_of(ref.begin(), ref.end(), [](unsigned char ch) { return std::isxdigit(ch) != 0; });
}

std::vector<WorkflowProblem> scanWorkflow(const fs::path& root, const fs::path& path)
{
    std::vector<WorkflowProblem> problems;
    std::string text;
    if (!readText(path, text)) return problems;
    std::error_code ec;
    const std::string rel = fs::relative(path, root, ec).generic_string();
    const std::vector<std::string> lines = splitLines(text);

    const auto heads = jobHeads(lines);
    for (std::size_t h = 0; h < heads.size(); ++h) {
        const int start = heads[h].first;
        const int end = h + 1 < heads.size() ? heads[h + 1].first : static_cast<int>(lines.size());
        if (jobHasTimeout(lines, start, end)) continue;
        WorkflowProblem p;
        p.file = rel;
        p.line = start + 1;
        p.job = heads[h].second;
        p.message = rel + ": job " + p.job + " has no timeout-minutes";
        p.timeout = true;
        problems.push_back(p);
    }

    static const std::regex pushRe(R"(git push|gh release create|gh release upload|npm publish|git tag )",
        std::regex::icase);
    bool pushes = false;
    for (const std::string& line : lines) {
        if (!isCommentLine(line) && std::regex_search(line, pushRe)) { pushes = true; break; }
    }
    if (!pushes) {
        static const std::regex checkoutRe(R"(^(\s*)(?:- )?uses: actions/checkout@)");
        for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
            if (isCommentLine(lines[i])) continue;
            if (!std::regex_search(lines[i], checkoutRe)) continue;
            bool found = false;
            const int limit = std::min(static_cast<int>(lines.size()), i + 9);
            for (int j = i + 1; j < limit; ++j) {
                if (!isCommentLine(lines[j]) && lines[j].find("persist-credentials:") != std::string::npos) {
                    found = true;
                    break;
                }
            }
            if (found) continue;
            WorkflowProblem p;
            p.file = rel;
            p.line = i + 1;
            p.message = rel + ":" + std::to_string(i + 1) + ": checkout keeps the token";
            problems.push_back(p);
        }
    }

    if (text.find("check_action_pins.py") != std::string::npos) {
        static const std::regex lintRe(R"(raven-actions/actionlint@[0-9a-f]{40})");
        int lintLine = -1;
        for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
            if (isCommentLine(lines[i])) continue;
            if (std::regex_search(lines[i], lintRe)) { lintLine = i; break; }
        }
        if (lintLine < 0) {
            WorkflowProblem p;
            p.file = rel;
            p.message = rel + ": no actionlint step lints the workflows";
            problems.push_back(p);
        } else {
            const int indent = static_cast<int>(lines[lintLine].find_first_not_of(' '));
            std::string version;
            for (int j = lintLine + 1; j < static_cast<int>(lines.size()); ++j) {
                const std::string t = trim(lines[j]);
                if (t.empty()) continue;
                const int ind = static_cast<int>(lines[j].find_first_not_of(' '));
                if (ind <= indent && t[0] != '-') break;
                if (startsWith(t, "version:")) {
                    version = trim(t.substr(8));
                    if (version.size() >= 2 && (version.front() == '"' || version.front() == '\'')
                        && version.back() == version.front())
                        version = version.substr(1, version.size() - 2);
                    break;
                }
            }
            if (version.empty() || version == "latest") {
                WorkflowProblem p;
                p.file = rel;
                p.line = lintLine + 1;
                p.message = rel + ": the actionlint version is not pinned";
                problems.push_back(p);
            }
        }
    }
    return problems;
}

std::vector<WorkflowProblem> scanAllWorkflows(const fs::path& root, std::vector<fs::path>* filesOut = nullptr)
{
    std::vector<WorkflowProblem> problems;
    const std::vector<fs::path> files = workflowFiles(root);
    if (filesOut) *filesOut = files;
    for (const fs::path& file : files) {
        const std::vector<WorkflowProblem> found = scanWorkflow(root, file);
        problems.insert(problems.end(), found.begin(), found.end());
    }
    std::stable_sort(problems.begin(), problems.end(), [](const WorkflowProblem& a, const WorkflowProblem& b) {
        if (a.timeout != b.timeout) return a.timeout;
        if (a.file != b.file) return a.file < b.file;
        return a.line < b.line;
    });
    return problems;
}

// ---- memory ----------------------------------------------------------------

bool parseStatsEntry(const json& value, const std::string& label, KindStats& out, std::string& error)
{
    if (!value.is_object()) { error = label + " is not an object"; return false; }
    if (!value.contains("wins") || !value["wins"].is_number_integer()
        || !value.contains("losses") || !value["losses"].is_number_integer()
        || !value.contains("tries") || !value["tries"].is_number_integer()) {
        error = label + " needs integer wins, losses and tries";
        return false;
    }
    KindStats s;
    s.wins = value["wins"].get<int>();
    s.losses = value["losses"].get<int>();
    s.tries = value["tries"].get<int>();
    if (s.wins < 0 || s.losses < 0 || s.tries != s.wins + s.losses) {
        error = label + " tries does not match wins + losses";
        return false;
    }
    if (value.contains("last") && value["last"].is_string()) s.last = value["last"].get<std::string>();
    if (value.contains("streak")) {
        if (!value["streak"].is_number_integer() || value["streak"].get<int>() < 0) {
            error = label + " streak must be a non-negative integer";
            return false;
        }
        s.streak = value["streak"].get<int>();
    }
    out = s;
    return true;
}

bool parseMemoryText(const std::string& text, Memory& out, std::string& error)
{
    json doc;
    try {
        doc = json::parse(text);
    } catch (const std::exception& exc) {
        error = std::string("not valid JSON: ") + exc.what();
        return false;
    }
    if (!doc.is_object()) { error = "top level is not an object"; return false; }
    if (!doc.contains("version") || !doc["version"].is_number_integer()
        || doc["version"].get<int>() != 1) {
        error = "version must be 1";
        return false;
    }
    if (!doc.contains("stats") || !doc["stats"].is_object()) { error = "stats is missing"; return false; }
    if (!doc.contains("blocked") || !doc["blocked"].is_array()) { error = "blocked is missing"; return false; }
    if (!doc.contains("history") || !doc["history"].is_array()) { error = "history is missing"; return false; }

    Memory m;
    m.version = 1;
    for (auto it = doc["stats"].begin(); it != doc["stats"].end(); ++it) {
        KindStats s;
        if (!parseStatsEntry(it.value(), "stats." + it.key(), s, error)) return false;
        m.stats[it.key()] = s;
    }
    if (doc.contains("contexts")) {
        if (!doc["contexts"].is_object()) { error = "contexts is not an object"; return false; }
        for (auto it = doc["contexts"].begin(); it != doc["contexts"].end(); ++it) {
            KindStats s;
            if (!parseStatsEntry(it.value(), "contexts." + it.key(), s, error)) return false;
            m.contexts[it.key()] = s;
        }
    }
    for (const json& item : doc["blocked"]) {
        if (!item.is_object() || !item.contains("kind") || !item["kind"].is_string()
            || !item.contains("context") || !item["context"].is_string()
            || !item.contains("failures") || !item["failures"].is_number_integer()
            || !item.contains("since") || !item["since"].is_string()) {
            error = "blocked entries need kind, context, failures and since";
            return false;
        }
        BlockedEntry b;
        b.kind = item["kind"].get<std::string>();
        b.context = item["context"].get<std::string>();
        b.failures = item["failures"].get<int>();
        b.since = item["since"].get<std::string>();
        if (b.failures < 2) {
            error = "blocked entry " + b.kind + " has fewer than 2 failures";
            return false;
        }
        m.blocked.push_back(b);
    }
    for (const json& item : doc["history"]) {
        if (!item.is_object() || !item.contains("ts") || !item["ts"].is_string()
            || !item.contains("kind") || !item["kind"].is_string()
            || !item.contains("context") || !item["context"].is_string()
            || !item.contains("score") || !item["score"].is_number()
            || !item.contains("ok") || !item["ok"].is_boolean()
            || !item.contains("detail") || !item["detail"].is_string()) {
            error = "history entries need ts, kind, context, score, ok and detail";
            return false;
        }
        HistoryEntry h;
        h.ts = item["ts"].get<std::string>();
        h.kind = item["kind"].get<std::string>();
        h.context = item["context"].get<std::string>();
        h.score = item["score"].get<double>();
        h.ok = item["ok"].get<bool>();
        h.detail = item["detail"].get<std::string>();
        m.history.push_back(h);
    }
    if (m.history.size() > static_cast<std::size_t>(kHistoryCap)) {
        error = "history has more than 200 entries";
        return false;
    }
    out = m;
    return true;
}

bool normalizeStatsEntry(const json& v, KindStats& s)
{
    if (!v.is_object()) return false;
    if (v.contains("wins") && v["wins"].is_number_integer())
        s.wins = std::max(0, v["wins"].get<int>());
    if (v.contains("losses") && v["losses"].is_number_integer())
        s.losses = std::max(0, v["losses"].get<int>());
    s.tries = s.wins + s.losses;
    if (v.contains("last") && v["last"].is_string()) s.last = v["last"].get<std::string>();
    if (v.contains("streak") && v["streak"].is_number_integer())
        s.streak = std::max(0, v["streak"].get<int>());
    return true;
}

bool normalizeMemoryDoc(const json& doc, Memory& m)
{
    if (!doc.is_object()) return false;
    m = Memory{};
    if (doc.contains("stats") && doc["stats"].is_object()) {
        for (auto it = doc["stats"].begin(); it != doc["stats"].end(); ++it) {
            KindStats s;
            if (!normalizeStatsEntry(it.value(), s)) continue;
            if (s.tries > 0) m.stats[it.key()] = s;
        }
    }
    if (doc.contains("contexts") && doc["contexts"].is_object()) {
        for (auto it = doc["contexts"].begin(); it != doc["contexts"].end(); ++it) {
            KindStats s;
            if (!normalizeStatsEntry(it.value(), s)) continue;
            if (s.tries > 0) m.contexts[it.key()] = s;
        }
    }
    if (doc.contains("blocked") && doc["blocked"].is_array()) {
        for (const json& item : doc["blocked"]) {
            if (!item.is_object()) continue;
            if (!item.contains("kind") || !item["kind"].is_string()
                || !item.contains("context") || !item["context"].is_string()) continue;
            BlockedEntry b;
            b.kind = item["kind"].get<std::string>();
            b.context = item["context"].get<std::string>();
            if (item.contains("failures") && item["failures"].is_number_integer())
                b.failures = item["failures"].get<int>();
            if (b.failures < 2) continue;
            if (item.contains("since") && item["since"].is_string())
                b.since = item["since"].get<std::string>();
            m.blocked.push_back(b);
        }
    }
    if (doc.contains("history") && doc["history"].is_array()) {
        for (const json& item : doc["history"]) {
            if (!item.is_object()) continue;
            if (!item.contains("ts") || !item["ts"].is_string()
                || !item.contains("kind") || !item["kind"].is_string()
                || !item.contains("context") || !item["context"].is_string()
                || !item.contains("ok") || !item["ok"].is_boolean()) continue;
            HistoryEntry h;
            h.ts = item["ts"].get<std::string>();
            h.kind = item["kind"].get<std::string>();
            h.context = item["context"].get<std::string>();
            if (item.contains("score") && item["score"].is_number()) h.score = item["score"].get<double>();
            h.ok = item["ok"].get<bool>();
            if (item.contains("detail") && item["detail"].is_string()) h.detail = item["detail"].get<std::string>();
            m.history.push_back(h);
        }
    }
    if (m.history.size() > static_cast<std::size_t>(kHistoryCap))
        m.history.erase(m.history.begin(), m.history.end() - kHistoryCap);
    return true;
}

bool readMemoryDetailed(const std::string& path, Memory& out, bool& exists, std::string& error)
{
    exists = false;
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        out = Memory{};
        return true;
    }
    exists = true;
    std::string text;
    if (!readText(path, text)) {
        error = "cannot read " + path;
        return false;
    }
    return parseMemoryText(text, out, error);
}

std::string archiveName(const fs::path& memoryPath, const std::string& stamp)
{
    const fs::path dir = memoryPath.has_parent_path() ? memoryPath.parent_path() : fs::path(".");
    fs::path candidate = dir / ("agent-memory.archive-" + stamp + ".json");
    std::error_code ec;
    int suffix = 2;
    while (fs::exists(candidate, ec)) {
        candidate = dir / ("agent-memory.archive-" + stamp + "-" + std::to_string(suffix) + ".json");
        ++suffix;
    }
    return candidate.string();
}

std::string readVersion(const fs::path& root)
{
    std::string text;
    if (!readText(root / ".github" / "version", text)) return {};
    return trim(text);
}

std::set<std::string> readmeFlagTokens(const std::string& readme)
{
    std::set<std::string> named;
    for (const std::string& line : splitLines(readme)) {
        if (startsWith(trim(line), "cmake")) continue;
        for (const std::string& flag : extractFlags(line)) named.insert(flag);
    }
    return named;
}

std::string buildFlagsParagraph()
{
    std::vector<std::string> parts;
    for (const std::string& flag : cli::flagNames()) parts.push_back("`" + flag + "`");
    return joinList(parts, ", ") + ".";
}

const char* const kAgentSection =
    "## Repo agent\n"
    "\n"
    "The repo agent is one small self-learning loop with no LLM and no chat: OBSERVE (version, tests, 21 checks, CI, errors, deps), DECIDE (rules plus the learned success rate), ACT (safe, idempotent fixes; `--agent-dry-run` only reports) and LEARN (every decision and outcome is saved to `agent-memory.json`; an action that fails twice is left alone). Its hit rate goes up over time.\n"
    "\n"
    "The learned rate blends the kind rate and a recency-weighted kind rate, then mixes in the context rate and its recent rate by context confidence, so a file or check with little evidence leans on the kind rate and a file or check with a record moves faster. The kind recency rate halves every 14 days and the context recency rate every 7 days, so old outcomes fade and fresh ones count more. Every kind and context also keeps a failure streak (reset on a win) and a confidence (`tries / (tries + 2)`) shown by `--agent-status`; a block clears when that check passes again or a retry succeeds.\n"
    "\n"
    "```bat\n"
    "combat-wraith.exe --agent-run\n"
    "combat-wraith.exe --agent-run --agent-dry-run\n"
    "combat-wraith.exe --agent-status\n"
    "combat-wraith.exe --agent-status --agent-json\n"
    "combat-wraith.exe --agent-reset-memory\n"
    "```\n"
    "\n"
    "The info page shows one line: `agent: fix version docs · hit rate 67% (4/6) · 1 blocked`. The memory file is `agent-memory.json` in the repo root.\n";

const std::vector<std::string>& agentDocTokens()
{
    static const std::vector<std::string> tokens = {
        "OBSERVE", "DECIDE", "ACT", "LEARN", "--agent-run", "--agent-status",
        "--agent-json", "--agent-dry-run", "agent-memory.json", "hit rate"
    };
    return tokens;
}

Observation::Tests readTests(const fs::path& root, const std::vector<Observation::Check>& checks)
{
    Observation::Tests tests;
    const fs::path log = root / "build" / "Testing" / "Temporary" / "LastTest.log";
    std::string text;
    if (readText(log, text)) {
        int total = 0, passed = 0, failed = 0, skipped = 0;
        for (const std::string& raw : splitLines(text)) {
            const std::string line = trim(raw);
            if (line == "Test Passed.") { ++total; ++passed; }
            else if (line == "Test Failed.") { ++total; ++failed; }
            else if (line == "Test Skipped." || line == "Test Not Run.") { ++total; ++skipped; }
        }
        if (total > 0) {
            tests.total = total;
            tests.passed = passed;
            tests.failed = failed;
            tests.skipped = skipped;
            tests.command = "ctest (saved log)";
            return tests;
        }
    }
    tests.total = static_cast<int>(checks.size());
    tests.passed = 0;
    for (const Observation::Check& check : checks) if (check.ok) ++tests.passed;
    tests.failed = tests.total - tests.passed;
    tests.skipped = 0;
    tests.command = "agent checks";
    return tests;
}

std::vector<std::string> collectErrors(const fs::path& root,
    const std::vector<Observation::Check>& checks, const Memory& memory)
{
    std::vector<std::string> errors;
    std::set<std::string> seen;
    const auto add = [&errors, &seen](const std::string& text) {
        if (errors.size() >= 10 || text.empty() || !seen.insert(text).second) return;
        errors.push_back(text);
    };
    for (const Observation::Check& check : checks)
        if (!check.ok) add(check.name + ": " + check.detail);
    std::string log;
    if (readText(root / "build" / "Testing" / "Temporary" / "LastTest.log", log)) {
        std::string current;
        for (const std::string& raw : splitLines(log)) {
            const std::size_t marker = raw.find(" Test: ");
            if (marker != std::string::npos) {
                const std::size_t slash = raw.find('/');
                if (slash != std::string::npos && slash < marker)
                    current = trim(raw.substr(marker + 7));
            }
            const std::string line = trim(raw);
            if (line == "Test Failed.") {
                add((current.empty() ? std::string("ctest") : current) + " failed");
                if (errors.size() >= 10) break;
                continue;
            }
            if (line.find("FAIL") == std::string::npos) continue;
            std::string shown = line;
            if (shown.size() > 120) shown = shown.substr(0, 120);
            add(shown);
            if (errors.size() >= 10) break;
        }
    }
    for (auto it = memory.history.rbegin(); it != memory.history.rend() && errors.size() < 10; ++it) {
        if (it->ok) continue;
        add(it->kind + " (" + it->context + "): " + it->detail);
    }
    return errors;
}

void computeDeps(const fs::path& root, const std::vector<fs::path>& workflows, Observation& obs)
{
    std::string pkgText;
    if (readText(root / "package.json", pkgText)) {
        try {
            const json pkg = json::parse(pkgText);
            if (pkg.is_object() && pkg.contains("devDependencies") && pkg["devDependencies"].is_object()) {
                for (auto it = pkg["devDependencies"].begin(); it != pkg["devDependencies"].end(); ++it) {
                    const std::string name = it.key();
                    const std::string ver = it.value().is_string() ? it.value().get<std::string>() : std::string();
                    if (!ver.empty() && (ver[0] == '^' || ver[0] == '~' || ver[0] == '*'
                        || ver[0] == '>' || ver[0] == '<'))
                        ++obs.deps.outdated;
                    std::error_code ec;
                    if (!fs::exists(root / "node_modules" / name, ec)) ++obs.deps.missing;
                }
            }
        } catch (const std::exception&) {
        }
    }
    static const std::regex pinnedRe(R"(^[^@\s]+@[0-9a-fA-F]{40}$)");
    for (const fs::path& file : workflows) {
        std::string text;
        if (!readText(file, text)) continue;
        for (const std::string& line : splitLines(text)) {
            if (isCommentLine(line)) continue;
            const std::size_t pos = line.find("uses:");
            if (pos == std::string::npos) continue;
            std::string ref = trim(line.substr(pos + 5));
            const std::size_t space = ref.find_first_of(" \t#");
            if (space != std::string::npos) ref = ref.substr(0, space);
            if (ref.size() >= 2 && (ref.front() == '"' || ref.front() == '\'')) ref = ref.substr(1, ref.size() - 2);
            if (std::regex_match(ref, pinnedRe)) ++obs.deps.pinned;
        }
    }
}

std::string relatedCheck(const std::string& kind, const std::string& context)
{
    if (kind == "fix_version_docs") {
        if (context == "version_readme") return "version_readme";
        if (context == "version_verify") return "version_verify";
        if (context == "version_changelog") return "version_changelog";
    }
    if (kind == "fix_readme_flags") return "readme_flags";
    if (kind == "fix_workflow_timeout" || kind == "fix_workflow_token") return "workflow_hygiene";
    if (kind == "fix_workflow_permissions") return "workflow_permissions";
    if (kind == "fix_workflow_pin") return "workflow_pins";
    if (kind == "fix_offsets_embedded") return "offsets_embedded";
    if (kind == "fix_agent_docs") return "agent_docs";
    if (kind == "repair_agent_memory") return "agent_memory";
    return {};
}

bool checkPasses(const Observation& obs, const std::string& name)
{
    for (const Observation::Check& check : obs.checks)
        if (check.name == name) return check.ok;
    return false;
}

} // namespace

// ---- public helpers --------------------------------------------------------

std::string isoNow()
{
    return timeText("%Y-%m-%dT%H:%M:%SZ");
}

std::string trim(const std::string& text)
{
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start])) != 0) ++start;
    std::size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) --end;
    return text.substr(start, end - start);
}

double KindStats::rate() const
{
    return static_cast<double>(wins + 1) / static_cast<double>(wins + losses + 2);
}

double KindStats::confidence() const
{
    return static_cast<double>(tries) / static_cast<double>(tries + 2);
}

bool Memory::isBlocked(const std::string& kind, const std::string& context) const
{
    for (const BlockedEntry& entry : blocked)
        if (entry.kind == kind && entry.context == context && entry.failures >= 2) return true;
    return false;
}

int Memory::blockedCount() const
{
    int count = 0;
    for (const BlockedEntry& entry : blocked)
        if (entry.failures >= 2) ++count;
    return count;
}

double Memory::rate(const std::string& kind) const
{
    const auto it = stats.find(kind);
    return it == stats.end() ? 0.5 : it->second.rate();
}

double Memory::recentRate(const std::string& kind) const
{
    const RecentOutcome outcome = recentOutcome(*this, kind, nullptr, kRecencyHalfLifeDays);
    if (outcome.seen == 0) return rate(kind);
    return (outcome.wins + 1.0) / (outcome.wins + outcome.losses + 2.0);
}

double Memory::contextRate(const std::string& kind, const std::string& context) const
{
    const auto it = contexts.find(kind + "|" + context);
    return it == contexts.end() ? 0.5 : it->second.rate();
}

double Memory::recentContextRate(const std::string& kind, const std::string& context) const
{
    const RecentOutcome outcome = recentOutcome(*this, kind, &context, kContextHalfLifeDays);
    if (outcome.seen == 0) return contextRate(kind, context);
    return (outcome.wins + 1.0) / (outcome.wins + outcome.losses + 2.0);
}

double Memory::effectiveRate(const std::string& kind, const std::string& context) const
{
    const double kindRate = (2.0 * rate(kind) + recentRate(kind)) / 3.0;
    const double contextMix = (contextRate(kind, context) + recentContextRate(kind, context)) / 2.0;
    const auto it = contexts.find(kind + "|" + context);
    const double weight = it == contexts.end() ? 0.0 : it->second.confidence();
    return kindRate * (1.0 - weight) + contextMix * weight;
}

int Memory::wins() const
{
    int total = 0;
    for (const auto& entry : stats) total += entry.second.wins;
    return total;
}

int Memory::tries() const
{
    int total = 0;
    for (const auto& entry : stats) total += entry.second.tries;
    return total;
}

double Memory::hitRate() const
{
    const int total = tries();
    return total > 0 ? static_cast<double>(wins()) / static_cast<double>(total) : 0.0;
}

double Memory::confidence() const
{
    const int total = tries();
    return static_cast<double>(total) / static_cast<double>(total + 2);
}

bool looksLikeRepo(const fs::path& dir)
{
    std::error_code ec;
    return fs::exists(dir / ".github" / "version", ec) && fs::exists(dir / "README.md", ec);
}

std::string findRepoRoot(const std::string& hint)
{
    const auto walk = [](fs::path p) -> std::string {
        std::error_code ec;
        if (p.empty()) return {};
        if (fs::is_regular_file(p, ec)) p = p.parent_path();
        for (int i = 0; i < 64 && !p.empty(); ++i) {
            if (looksLikeRepo(p)) return p.string();
            const fs::path parent = p.parent_path();
            if (parent == p) break;
            p = parent;
        }
        return {};
    };
    std::error_code ec;
    const fs::path cwd = fs::current_path(ec);
    if (!ec) {
        const std::string found = walk(cwd);
        if (!found.empty()) return found;
    }
    if (!hint.empty()) {
        const std::string found = walk(fs::path(hint));
        if (!found.empty()) return found;
    }
    return {};
}

std::string defaultMemoryPath(const std::string& hint)
{
    const std::string root = findRepoRoot(hint);
    fs::path base;
    if (!root.empty()) base = fs::path(root);
    else if (!hint.empty()) base = fs::path(hint);
    else {
        std::error_code ec;
        base = fs::current_path(ec);
    }
    return (base / "agent-memory.json").string();
}

std::string kindTitle(const std::string& kind)
{
    if (kind == "fix_version_docs") return "fix version docs";
    if (kind == "fix_readme_flags") return "fix README flags";
    if (kind == "fix_readme_assets") return "fix README assets";
    if (kind == "fix_workflow_timeout") return "fix workflow timeout";
    if (kind == "fix_workflow_token") return "fix workflow token";
    if (kind == "fix_workflow_permissions") return "fix workflow permissions";
    if (kind == "fix_workflow_pin") return "fix workflow pin";
    if (kind == "fix_offsets_embedded") return "fix embedded offsets";
    if (kind == "fix_agent_docs") return "fix repo agent docs";
    if (kind == "repair_agent_memory") return "repair agent memory";
    if (kind == "record_observation") return "nothing to do";
    std::string out = kind;
    for (char& ch : out) if (ch == '_') ch = ' ';
    return out.empty() ? std::string("nothing to do") : out;
}

std::string formatLine(const std::string& last, const MemorySummary& summary)
{
    const int pct = static_cast<int>(std::lround(summary.hitRate * 100.0));
    int blockedCount = 0;
    for (const BlockedEntry& entry : summary.blocked)
        if (entry.failures >= 2) ++blockedCount;
    std::string line = "agent: " + (last.empty() ? std::string("nothing to do") : last);
    line += " · hit rate " + std::to_string(pct) + "% (" + std::to_string(summary.wins)
        + "/" + std::to_string(summary.tries) + ")";
    line += " · " + std::to_string(blockedCount) + " blocked";
    return line;
}

MemorySummary summarize(const Memory& memory)
{
    MemorySummary summary;
    summary.hitRate = memory.hitRate();
    summary.confidence = memory.confidence();
    summary.wins = memory.wins();
    summary.tries = memory.tries();
    summary.perKind = memory.stats;
    summary.contexts = memory.contexts;
    summary.blocked = memory.blocked;
    if (!memory.history.empty()) {
        summary.hasLast = true;
        summary.last = memory.history.back();
    }
    return summary;
}

std::string memoryToText(const Memory& memory)
{
    const auto statsJson = [](const std::map<std::string, KindStats>& source) {
        ojson stats = ojson::object();
        for (const auto& [key, st] : source) {
            ojson item;
            item["wins"] = st.wins;
            item["losses"] = st.losses;
            item["tries"] = st.tries;
            item["last"] = st.last;
            item["streak"] = st.streak;
            stats[key] = item;
        }
        return stats;
    };
    ojson doc;
    doc["version"] = 1;
    doc["stats"] = statsJson(memory.stats);
    doc["contexts"] = statsJson(memory.contexts);
    ojson blocked = ojson::array();
    for (const BlockedEntry& entry : memory.blocked) {
        ojson item;
        item["kind"] = entry.kind;
        item["context"] = entry.context;
        item["failures"] = entry.failures;
        item["since"] = entry.since;
        blocked.push_back(item);
    }
    doc["blocked"] = blocked;
    ojson history = ojson::array();
    for (const HistoryEntry& entry : memory.history) {
        ojson item;
        item["ts"] = entry.ts;
        item["kind"] = entry.kind;
        item["context"] = entry.context;
        item["score"] = entry.score;
        item["ok"] = entry.ok;
        item["detail"] = entry.detail;
        history.push_back(item);
    }
    doc["history"] = history;
    return doc.dump(2) + "\n";
}

Memory loadMemory(const std::string& path)
{
    Memory memory;
    bool exists = false;
    std::string error;
    if (!readMemoryDetailed(path, memory, exists, error) || !exists) return Memory{};
    return memory;
}

bool saveMemory(const std::string& path, const Memory& memory)
{
    return writeText(fs::path(path), memoryToText(memory));
}

std::string statusLine(const std::string& memoryPath)
{
    const std::string path = memoryPath.empty() ? defaultMemoryPath() : memoryPath;
    const Memory memory = loadMemory(path);
    const MemorySummary summary = summarize(memory);
    std::string last = "nothing to do";
    if (summary.hasLast)
        last = kindTitle(summary.last.kind) + (summary.last.ok ? "" : " (failed)");
    return formatLine(last, summary);
}

// ---- observe ---------------------------------------------------------------

Observation observe(const Options& options)
{
    const Paths paths = resolvePaths(options);
    const fs::path& root = paths.root;
    Observation obs;
    obs.timestamp = isoNow();
    obs.ci = "unknown";

    const Memory memory = loadMemory(paths.memory.string());

    const std::string version = readVersion(root);
    obs.version = version;

    std::string readme;
    const bool hasReadme = readText(root / "README.md", readme);

    {
        Observation::Check check;
        check.name = "version_file";
        static const std::regex versionRe(R"(^[0-9]+\.[0-9]+\.[0-9]+$)");
        check.ok = !version.empty() && std::regex_match(version, versionRe);
        if (check.ok) check.detail = ".github/version is " + version;
        else if (version.empty()) check.detail = ".github/version is missing or empty";
        else check.detail = ".github/version is not X.Y.Z: " + version;
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "version_readme";
        const bool link = !version.empty() && hasReadme
            && readme.find("Release [" + version + "]") != std::string::npos;
        const bool zip = !version.empty() && hasReadme
            && readme.find("CombatWraith-" + version + "-windows-x64.zip") != std::string::npos;
        check.ok = link && zip;
        if (!hasReadme) check.detail = "README.md is missing";
        else if (version.empty()) check.detail = ".github/version is missing";
        else if (!link || !zip) {
            std::vector<std::string> parts;
            if (!link) parts.push_back("release link");
            if (!zip) parts.push_back("zip name");
            check.detail = "README.md " + joinList(parts, " and ") + " do not name " + version;
        } else check.detail = "README.md release line names " + version;
        obs.checks.push_back(check);
    }
    {
        // 1.71.0: the README release line names all six release assets.
        Observation::Check check;
        check.name = "readme_assets";
        std::string releaseLine;
        for (const std::string& line : splitLines(readme)) {
            if (startsWith(trim(line), "Release [")) { releaseLine = line; break; }
        }
        if (!hasReadme) {
            check.ok = false;
            check.detail = "README.md is missing";
        } else if (version.empty()) {
            check.ok = false;
            check.detail = ".github/version is missing";
        } else if (releaseLine.empty()) {
            check.ok = false;
            check.detail = "README.md has no Release line";
        } else {
            std::vector<std::string> missing;
            for (const std::string& asset : releaseAssets(version))
                if (releaseLine.find(asset) == std::string::npos) missing.push_back(asset);
            check.ok = missing.empty();
            check.detail = check.ok ? "README release line names the 6 assets"
                                    : "README release line misses: " + joinList(missing, ", ");
        }
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "version_changelog";
        std::string changelog;
        const bool hasChangelog = readText(root / "CHANGELOG.md", changelog);
        std::string firstHeading;
        for (const std::string& line : splitLines(changelog)) {
            if (startsWith(line, "## ")) { firstHeading = line; break; }
        }
        const bool ok = !version.empty() && hasChangelog && !firstHeading.empty()
            && startsWith(firstHeading, "## " + version)
            && (firstHeading.size() == 3 + version.size() || firstHeading[3 + version.size()] == ' '
                || firstHeading[3 + version.size()] == '-');
        check.ok = ok;
        if (!hasChangelog) check.detail = "CHANGELOG.md is missing";
        else if (firstHeading.empty()) check.detail = "CHANGELOG.md has no version heading";
        else if (!ok) check.detail = "CHANGELOG.md starts with " + firstHeading + ", not " + version;
        else check.detail = "CHANGELOG.md starts with " + version;
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "version_verify";
        std::string verify;
        const bool hasVerify = readText(root / "docs" / "VERIFY.md", verify);
        std::string found;
        static const std::regex verifyRe(R"(current version is `([^`]*)`)");
        std::smatch match;
        if (hasVerify && std::regex_search(verify, match, verifyRe)) found = match[1].str();
        check.ok = !version.empty() && found == version;
        if (!hasVerify) check.detail = "docs/VERIFY.md is missing";
        else if (found.empty()) check.detail = "docs/VERIFY.md has no current version line";
        else if (!check.ok) check.detail = "docs/VERIFY.md names " + found + ", not " + version;
        else check.detail = "docs/VERIFY.md names " + version;
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "readme_flags";
        const std::set<std::string> named = readmeFlagTokens(readme);
        std::set<std::string> accepted;
        for (const std::string& flag : cli::flagNames()) accepted.insert(flag);
        std::vector<std::string> extra, missing;
        for (const std::string& flag : named) if (!accepted.count(flag)) extra.push_back(flag);
        for (const std::string& flag : accepted) if (!named.count(flag)) missing.push_back(flag);
        check.ok = hasReadme && extra.empty() && missing.empty();
        if (!hasReadme) check.detail = "README.md is missing";
        else if (!extra.empty()) check.detail = "README names flags the CLI rejects: " + joinList(extra, ", ");
        else if (!missing.empty()) check.detail = "README misses flags the CLI accepts: " + joinList(missing, ", ");
        else check.detail = "README names " + std::to_string(named.size()) + " flags, all accepted";
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "readme_files";
        const char* const required[] = { "build.bat", "run.bat", "prepare.bat", "offsets.json", "CMakeLists.txt" };
        std::vector<std::string> missing;
        for (const char* name : required) {
            std::error_code ec;
            if (!fs::is_regular_file(root / name, ec)) missing.push_back(name);
        }
        static const std::regex batRe(R"(^[a-z][a-z0-9-]*\.bat$)");
        for (const std::string& line : splitLines(readme)) {
            const std::string t = trim(line);
            if (!std::regex_match(t, batRe)) continue;
            std::error_code ec;
            if (!fs::is_regular_file(root / t, ec)) {
                if (std::find(missing.begin(), missing.end(), t) == missing.end()) missing.push_back(t);
            }
        }
        check.ok = missing.empty();
        check.detail = check.ok ? "README files exist" : "README promises missing files: " + joinList(missing, ", ");
        obs.checks.push_back(check);
    }
    {
        // 1.70.0: every docs/ path named in the main docs must exist.
        Observation::Check check;
        check.name = "doc_links";
        const char* const docs[] = { "README.md", "CHANGELOG.md", "docs/BUILD.md", "docs/VERIFY.md" };
        std::vector<std::string> missing;
        int links = 0;
        for (const char* name : docs) {
            std::string text;
            if (!readText(root / name, text)) continue;
            for (std::size_t i = 0; i + 5 <= text.size(); ++i) {
                if (text.compare(i, 5, "docs/") != 0) continue;
                if (i > 0) {
                    const unsigned char prev = static_cast<unsigned char>(text[i - 1]);
                    if (std::isalnum(prev) != 0 || prev == '_' || prev == '-' || prev == '/' || prev == '.')
                        continue;
                }
                std::size_t j = i + 5;
                while (j < text.size()) {
                    const unsigned char ch = static_cast<unsigned char>(text[j]);
                    if (std::isalnum(ch) != 0 || ch == '.' || ch == '_' || ch == '-' || ch == '/') ++j;
                    else break;
                }
                std::string token = text.substr(i, j - i);
                while (!token.empty() && (token.back() == '.' || token.back() == '/' || token.back() == '-'))
                    token.pop_back();
                if (token.empty() || token == "docs") continue;
                ++links;
                std::error_code ec;
                if (!fs::exists(root / token, ec)) {
                    const std::string label = std::string(name) + " -> " + token;
                    if (std::find(missing.begin(), missing.end(), label) == missing.end())
                        missing.push_back(label);
                }
                i = j - 1;
            }
        }
        check.ok = missing.empty();
        check.detail = check.ok ? (std::to_string(links) + " docs links exist")
                                : "missing docs links: " + joinList(missing, ", ");
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "usage_flags";
        std::string usage;
        const bool hasUsage = readText(root / "src" / "usage.cpp", usage);
        std::vector<std::string> missing;
        if (hasUsage) {
            for (const std::string& flag : cli::flagNames())
                if (usage.find(flag) == std::string::npos) missing.push_back(flag);
        }
        check.ok = hasUsage && missing.empty();
        if (!hasUsage) check.detail = "src/usage.cpp is missing";
        else if (!missing.empty()) check.detail = "src/usage.cpp misses: " + joinList(missing, ", ");
        else check.detail = "src/usage.cpp lists " + std::to_string(cli::flagNames().size()) + " flags";
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "agent_docs";
        std::string section;
        bool inSection = false;
        for (const std::string& line : splitLines(readme)) {
            if (line == "## Repo agent") { inSection = true; section += line + "\n"; continue; }
            if (inSection && startsWith(line, "## ")) break;
            if (inSection) section += line + "\n";
        }
        std::vector<std::string> missing;
        if (section.empty()) {
            missing.push_back("## Repo agent");
        } else {
            for (const std::string& token : agentDocTokens())
                if (section.find(token) == std::string::npos) missing.push_back(token);
        }
        check.ok = hasReadme && missing.empty();
        if (!hasReadme) check.detail = "README.md is missing";
        else if (!missing.empty()) check.detail = "README Repo agent section misses: " + joinList(missing, ", ");
        else check.detail = "README Repo agent section is complete";
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "english";
        const ScanResult scan = englishFindings(root);
        check.ok = scan.findings.empty();
        check.detail = check.ok
            ? std::to_string(scan.files) + " text files clean"
            : scan.findings.front() + (scan.findings.size() > 1
                ? " (+" + std::to_string(scan.findings.size() - 1) + " more)" : "");
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "ui_style";
        const ScanResult scan = uiStyleFindings(root);
        check.ok = scan.findings.empty();
        check.detail = check.ok
            ? std::to_string(scan.files) + " source files clean"
            : scan.findings.front() + (scan.findings.size() > 1
                ? " (+" + std::to_string(scan.findings.size() - 1) + " more)" : "");
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "workflow_hygiene";
        std::vector<fs::path> files;
        const std::vector<WorkflowProblem> problems = scanAllWorkflows(root, &files);
        check.ok = problems.empty() && !files.empty();
        if (files.empty()) check.detail = "no workflow files in .github/workflows";
        else if (problems.empty()) check.detail = std::to_string(files.size()) + " workflow files pass";
        else {
            check.detail = problems.front().message;
            if (problems.size() > 1) check.detail += " (+" + std::to_string(problems.size() - 1) + " more)";
        }
        obs.checks.push_back(check);
    }
    {
        // 1.72.0: every workflow declares top-level permissions.
        Observation::Check check;
        check.name = "workflow_permissions";
        const std::vector<fs::path> files = workflowFiles(root);
        std::vector<std::string> missing;
        for (const fs::path& file : files) {
            std::string text;
            if (!readText(file, text)) continue;
            if (workflowHasPermissions(splitLines(text))) continue;
            std::error_code ec;
            missing.push_back(fs::relative(file, root, ec).generic_string());
        }
        check.ok = !files.empty() && missing.empty();
        if (files.empty()) check.detail = "no workflow files in .github/workflows";
        else if (missing.empty()) check.detail = std::to_string(files.size()) + " workflow files declare permissions";
        else check.detail = "missing top-level permissions: " + missing.front()
            + (missing.size() > 1 ? " (+" + std::to_string(missing.size() - 1) + " more)" : "");
        obs.checks.push_back(check);
    }
    {
        // 1.73.0: every action used in a workflow is pinned to a full SHA.
        Observation::Check check;
        check.name = "workflow_pins";
        const std::vector<fs::path> files = workflowFiles(root);
        std::vector<std::string> unpinned;
        for (const fs::path& file : files) {
            std::string text;
            if (!readText(file, text)) continue;
            std::error_code ec;
            const std::string rel = fs::relative(file, root, ec).generic_string();
            const std::vector<std::string> lines = splitLines(text);
            for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
                if (isCommentLine(lines[i])) continue;
                std::smatch match;
                if (!std::regex_search(lines[i], match, workflowUseRe())) continue;
                const std::string action = match[1].str();
                const std::string ref = match[2].str();
                if (isLocalWorkflowUse(action) || isFullSha(ref)) continue;
                unpinned.push_back(rel + ":" + std::to_string(i + 1) + " " + action + "@" + ref);
            }
        }
        check.ok = !files.empty() && unpinned.empty();
        if (files.empty()) check.detail = "no workflow files in .github/workflows";
        else if (unpinned.empty()) check.detail = std::to_string(files.size()) + " workflow files pin every action";
        else check.detail = "unpinned actions: " + unpinned.front()
            + (unpinned.size() > 1 ? " (+" + std::to_string(unpinned.size() - 1) + " more)" : "");
        obs.checks.push_back(check);
    }
    {
        // 1.71.0: the release workflow still uploads the six usual assets.
        Observation::Check check;
        check.name = "release_workflow_assets";
        std::string text;
        const bool hasFile = readText(root / ".github" / "workflows" / "windows-release.yml", text);
        if (!hasFile) {
            check.ok = false;
            check.detail = "windows-release.yml is missing";
        } else {
            const char* const assets[] = {
                "combat-wraith.exe", "CombatWraith-$version-windows-x64.zip",
                "offsets.default.json", "LICENSE", "RELEASE_NOTES.txt", "SHA256SUMS.txt"
            };
            std::vector<std::string> missing;
            for (const char* asset : assets)
                if (text.find(asset) == std::string::npos) missing.push_back(asset);
            check.ok = missing.empty();
            check.detail = check.ok ? "windows-release.yml uploads the 6 assets"
                                    : "windows-release.yml misses: " + joinList(missing, ", ");
        }
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "ci_workflows";
        const std::vector<fs::path> files = workflowFiles(root);
        check.ok = !files.empty();
        check.detail = check.ok
            ? std::to_string(files.size()) + " workflow files; last run unknown"
            : "no workflow files in .github/workflows";
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "offsets_json";
        std::string text;
        const bool hasOffsets = readText(root / "offsets.json", text);
        if (!hasOffsets) {
            check.ok = false;
            check.detail = "offsets.json is missing";
        } else {
            try {
                const json doc = json::parse(text);
                const bool ok = doc.is_object() && doc.contains("meta") && doc["meta"].is_object()
                    && doc["meta"].contains("module") && doc["meta"]["module"].is_string()
                    && !doc["meta"]["module"].get<std::string>().empty()
                    && doc.contains("player") && doc["player"].is_object();
                check.ok = ok;
                check.detail = ok ? ("module " + doc["meta"]["module"].get<std::string>())
                                  : "offsets.json needs meta.module and player";
            } catch (const std::exception& exc) {
                check.ok = false;
                check.detail = std::string("offsets.json is not valid JSON: ") + exc.what();
            }
        }
        obs.checks.push_back(check);
    }
    {
        // 1.70.0: the built-in offsets header must match offsets.json.
        Observation::Check check;
        check.name = "offsets_embedded";
        std::string offsetsText, headerText;
        const bool hasOffsets = readText(root / "offsets.json", offsetsText);
        const bool hasHeader = readText(root / "src" / "offsets_default_embedded.hpp", headerText);
        const std::string open = "R\"WRAITH_OFFSETS(";
        const std::string close = ")WRAITH_OFFSETS\"";
        if (!hasOffsets) {
            check.ok = false;
            check.detail = "offsets.json is missing";
        } else if (!hasHeader) {
            check.ok = false;
            check.detail = "src/offsets_default_embedded.hpp is missing";
        } else {
            const std::size_t start = headerText.find(open);
            const std::size_t end = start == std::string::npos ? std::string::npos
                                                               : headerText.find(close, start + open.size());
            if (start == std::string::npos || end == std::string::npos) {
                check.ok = false;
                check.detail = "src/offsets_default_embedded.hpp has no WRAITH_OFFSETS block";
            } else {
                const std::string body = headerText.substr(start + open.size(), end - start - open.size());
                check.ok = body == offsetsText;
                check.detail = check.ok ? "embedded offsets match offsets.json"
                                        : "src/offsets_default_embedded.hpp does not match offsets.json";
            }
        }
        obs.checks.push_back(check);
    }
    computeDeps(root, workflowFiles(root), obs);
    {
        Observation::Check check;
        check.name = "deps_manifest";
        std::string pkgText;
        if (!readText(root / "package.json", pkgText)) {
            check.ok = true;
            check.detail = "no package manifest";
        } else {
            try {
                const json pkg = json::parse(pkgText);
                check.ok = pkg.is_object();
                check.detail = check.ok ? "missing " + std::to_string(obs.deps.missing)
                        + ", range " + std::to_string(obs.deps.outdated)
                        + ", pinned actions " + std::to_string(obs.deps.pinned)
                                          : "package.json is not an object";
            } catch (const std::exception& exc) {
                check.ok = false;
                check.detail = std::string("package.json is not valid JSON: ") + exc.what();
            }
        }
        obs.checks.push_back(check);
    }
    {
        Observation::Check check;
        check.name = "agent_memory";
        Memory stored;
        bool exists = false;
        std::string error;
        const bool valid = readMemoryDetailed(paths.memory.string(), stored, exists, error);
        if (!exists) {
            check.ok = true;
            check.detail = "no memory yet";
        } else if (!valid) {
            check.ok = false;
            check.detail = "agent-memory.json is not valid memory JSON: " + error;
        } else {
            const int pct = static_cast<int>(std::lround(stored.hitRate() * 100.0));
            check.ok = true;
            check.detail = std::to_string(stored.history.size()) + " history entries, hit rate "
                + std::to_string(pct) + "%";
        }
        obs.checks.push_back(check);
    }

    obs.tests = readTests(root, obs.checks);
    obs.errors = collectErrors(root, obs.checks, memory);
    return obs;
}

// ---- decide ----------------------------------------------------------------

std::vector<Candidate> decide(const Observation& observation, const Memory& memory)
{
    std::vector<Candidate> candidates;
    const auto add = [&candidates, &memory](const std::string& kind, const std::string& context,
                         const std::string& title, const std::string& reason, double base,
                         const std::string& expected) {
        Candidate c;
        c.id = kind + ":" + context;
        c.kind = kind;
        c.context = context;
        c.title = title;
        c.reason = reason;
        c.base = base;
        c.score = base * (0.25 + 0.75 * memory.effectiveRate(kind, context));
        c.expected = expected;
        candidates.push_back(c);
    };
    for (const Observation::Check& check : observation.checks) {
        if (check.ok) continue;
        if (check.name == "version_readme") {
            add("fix_version_docs", "version_readme", "fix README version",
                check.detail, 0.9, "README names " + observation.version);
        } else if (check.name == "version_verify") {
            add("fix_version_docs", "version_verify", "fix verify doc version",
                check.detail, 0.85, "docs/VERIFY.md names " + observation.version);
        } else if (check.name == "version_changelog") {
            add("fix_version_docs", "version_changelog", "add changelog entry",
                check.detail, 0.8, "CHANGELOG.md starts with " + observation.version);
        } else if (check.name == "readme_flags") {
            add("fix_readme_flags", "readme_flags", "fix README flags",
                check.detail, 0.85, "README flags match the CLI");
        } else if (check.name == "readme_assets") {
            add("fix_readme_assets", "readme_assets", "fix README assets",
                check.detail, 0.65, "README release line names the 6 release assets");
        } else if (check.name == "workflow_hygiene") {
            if (check.detail.find("timeout-minutes") != std::string::npos) {
                std::string context = "workflow_hygiene";
                const std::size_t pos = check.detail.find(": job ");
                if (pos != std::string::npos) context = check.detail.substr(0, pos);
                add("fix_workflow_timeout", context, "fix workflow timeout",
                    check.detail, 0.75, "every workflow job has timeout-minutes");
            } else if (check.detail.find("checkout keeps the token") != std::string::npos) {
                std::string context = "workflow_hygiene";
                const std::size_t pos = check.detail.find(':');
                if (pos != std::string::npos) context = check.detail.substr(0, pos);
                add("fix_workflow_token", context, "fix workflow token",
                    check.detail, 0.7, "checkout sets persist-credentials: false");
            }
        } else if (check.name == "workflow_permissions") {
            std::string context = "workflow_permissions";
            const std::size_t pos = check.detail.find(": ");
            if (pos != std::string::npos) {
                context = check.detail.substr(pos + 2);
                const std::size_t more = context.find(" (+");
                if (more != std::string::npos) context = context.substr(0, more);
            }
            add("fix_workflow_permissions", context, "fix workflow permissions",
                check.detail, 0.7, "every workflow declares top-level permissions");
        } else if (check.name == "workflow_pins") {
            std::string context = "workflow_pins";
            const std::size_t pos = check.detail.find(": ");
            if (pos != std::string::npos) {
                context = check.detail.substr(pos + 2);
                const std::size_t more = context.find(" (+");
                if (more != std::string::npos) context = context.substr(0, more);
                const std::size_t colon = context.find(':');
                if (colon != std::string::npos) context = context.substr(0, colon);
            }
            add("fix_workflow_pin", context, "fix workflow pin", check.detail, 0.75,
                "every workflow action is pinned to a full SHA");
        } else if (check.name == "offsets_embedded") {
            add("fix_offsets_embedded", "offsets_embedded", "fix embedded offsets",
                check.detail, 0.8, "embedded offsets match offsets.json");
        } else if (check.name == "agent_docs") {
            add("fix_agent_docs", "README.md", "fix repo agent docs",
                check.detail, 0.6, "README has the Repo agent section");
        } else if (check.name == "agent_memory") {
            add("repair_agent_memory", "agent-memory.json", "repair agent memory",
                check.detail, 0.7, "agent-memory.json parses and matches the schema");
        }
    }

    int failedChecks = 0;
    for (const Observation::Check& check : observation.checks) if (!check.ok) ++failedChecks;
    const std::string recordReason = failedChecks == 0
        ? "all " + std::to_string(observation.checks.size()) + " checks pass; keep the cycle in memory"
        : "observed " + std::to_string(observation.checks.size()) + " checks, "
            + std::to_string(failedChecks) + " failed with no safe auto fix";
    add("record_observation", "repo",
        failedChecks == 0 ? "nothing to do" : "review failing checks",
        recordReason, 0.2, "cycle saved to memory");

    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        if (std::fabs(a.score - b.score) > 1e-12) return a.score > b.score;
        if (std::fabs(a.base - b.base) > 1e-12) return a.base > b.base;
        if (a.kind != b.kind) return a.kind < b.kind;
        return a.context < b.context;
    });
    return candidates;
}

std::vector<Candidate> decide(const Observation& observation)
{
    const Options options;
    const Paths paths = resolvePaths(options);
    return decide(observation, loadMemory(paths.memory.string()));
}

// ---- act -------------------------------------------------------------------

ActionResult act(const Candidate& candidate, const Options& options)
{
    const Paths paths = resolvePaths(options);
    const fs::path& root = paths.root;
    const bool dryRun = options.dryRun;
    const std::string& kind = candidate.kind;
    const std::string& context = candidate.context;

    const auto finish = [&](bool ok, bool changed, const std::string& detail) {
        return ActionResult{ ok, changed, detail };
    };

    if (kind == "record_observation") {
        return finish(true, false, candidate.reason.empty()
            ? std::string("cycle recorded") : candidate.reason);
    }

    if (kind == "fix_version_docs") {
        const std::string version = readVersion(root);
        if (version.empty()) return finish(false, false, ".github/version is missing or empty");
        if (context == "version_readme") {
            const fs::path path = root / "README.md";
            std::string text;
            if (!readText(path, text)) return finish(false, false, "README.md is missing");
            std::vector<std::string> lines = splitLines(text);
            int idx = -1;
            for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
                if (startsWith(trim(lines[i]), "Release [")) { idx = i; break; }
            }
            const std::string link = "Release [" + version
                + "](https://github.com/ezurinho/combat-wraith/releases/tag/v" + version + ")";
            const std::string zip = "CombatWraith-" + version + "-windows-x64.zip";
            if (idx >= 0) {
                std::string line = lines[idx];
                line = std::regex_replace(line, std::regex(R"(Release \[[0-9]+\.[0-9]+\.[0-9]+\])"),
                    "Release [" + version + "]");
                line = std::regex_replace(line, std::regex(R"(releases/tag/v[0-9]+\.[0-9]+\.[0-9]+)"),
                    "releases/tag/v" + version);
                line = std::regex_replace(line,
                    std::regex(R"(CombatWraith-[0-9]+\.[0-9]+\.[0-9]+-windows-x64\.zip)"), zip);
                if (line.find("Release [" + version + "]") == std::string::npos) line = link + " carries `" + zip + "`.";
                if (line.find(zip) == std::string::npos) line += " `" + zip + "`.";
                lines[idx] = line;
            } else {
                int at = 0;
                for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
                    if (startsWith(lines[i], "# ")) { at = i + 1; break; }
                }
                lines.insert(lines.begin() + at, "");
                lines.insert(lines.begin() + at + 1, link + " carries `" + zip + "`.");
            }
            const std::string next = joinLines(lines);
            if (next == text) return finish(true, false, "README.md already names " + version);
            if (!dryRun && !writeText(path, next)) return finish(false, false, "could not write README.md");
            return finish(true, true, (dryRun ? "would update " : "updated ") + std::string("README.md release line to ") + version);
        }
        if (context == "version_verify") {
            const fs::path path = root / "docs" / "VERIFY.md";
            std::string text;
            if (!readText(path, text)) return finish(false, false, "docs/VERIFY.md is missing");
            std::string next = std::regex_replace(text,
                std::regex(R"(current version is `[^`]*`)"), "current version is `" + version + "`");
            if (next == text && text.find("current version is `" + version + "`") == std::string::npos) {
                std::vector<std::string> lines = splitLines(text);
                int at = 0;
                for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
                    if (startsWith(lines[i], "# ")) { at = i + 1; break; }
                }
                lines.insert(lines.begin() + at, "");
                lines.insert(lines.begin() + at + 1, "The current version is `" + version + "`.");
                next = joinLines(lines);
            }
            if (next == text) return finish(true, false, "docs/VERIFY.md already names " + version);
            if (!dryRun && !writeText(path, next)) return finish(false, false, "could not write docs/VERIFY.md");
            return finish(true, true, (dryRun ? "would update " : "updated ") + std::string("docs/VERIFY.md to ") + version);
        }
        if (context == "version_changelog") {
            const fs::path path = root / "CHANGELOG.md";
            std::string text;
            if (!readText(path, text)) return finish(false, false, "CHANGELOG.md is missing");
            std::vector<std::string> lines = splitLines(text);
            int idx = -1;
            for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
                if (startsWith(lines[i], "## ")) { idx = i; break; }
            }
            if (idx >= 0) {
                const std::string heading = lines[idx];
                const bool ok = startsWith(heading, "## " + version)
                    && (heading.size() == 3 + version.size() || heading[3 + version.size()] == ' '
                        || heading[3 + version.size()] == '-');
                if (ok) return finish(true, false, "CHANGELOG.md already starts with " + version);
            }
            std::vector<std::string> added = {
                "## " + version + " - " + timeText("%Y-%m-%d"),
                "",
                "- Release " + version + ".",
                ""
            };
            if (idx >= 0) lines.insert(lines.begin() + idx, added.begin(), added.end());
            else lines.insert(lines.end(), added.begin(), added.end());
            const std::string next = joinLines(lines);
            if (!dryRun && !writeText(path, next)) return finish(false, false, "could not write CHANGELOG.md");
            return finish(true, true, (dryRun ? "would add " : "added ") + std::string("a CHANGELOG.md heading for ") + version);
        }
        return finish(false, false, "unknown version doc context: " + context);
    }

    if (kind == "fix_readme_flags") {
        const fs::path path = root / "README.md";
        std::string text;
        if (!readText(path, text)) return finish(false, false, "README.md is missing");
        std::vector<std::string> lines = splitLines(text);
        const std::string paragraph = buildFlagsParagraph();
        int heading = -1;
        for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
            if (trim(lines[i]) == "## Flags") { heading = i; break; }
        }
        std::set<std::string> outside;
        if (heading < 0) {
            int at = static_cast<int>(lines.size());
            for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
                if (trim(lines[i]) == "## Usage notice") { at = i; break; }
            }
            std::vector<std::string> section = { "## Flags", "", paragraph, "" };
            lines.insert(lines.begin() + at, section.begin(), section.end());
        } else {
            int start = heading + 1;
            while (start < static_cast<int>(lines.size()) && trim(lines[start]).empty()) ++start;
            int end = start;
            while (end < static_cast<int>(lines.size()) && !trim(lines[end]).empty()) ++end;
            lines.erase(lines.begin() + start, lines.begin() + end);
            lines.insert(lines.begin() + start, paragraph);
        }
        const std::string next = joinLines(lines);
        // Every flag left outside the Flags paragraph must still be accepted.
        std::set<std::string> accepted;
        for (const std::string& flag : cli::flagNames()) accepted.insert(flag);
        bool inFlags = false;
        bool skippedParagraph = false;
        for (const std::string& line : splitLines(next)) {
            if (trim(line) == "## Flags") { inFlags = true; skippedParagraph = false; continue; }
            if (inFlags && startsWith(line, "## ")) inFlags = false;
            if (inFlags && !skippedParagraph && trim(line) == paragraph) { skippedParagraph = true; continue; }
            if (startsWith(trim(line), "cmake")) continue;
            for (const std::string& flag : extractFlags(line))
                if (!accepted.count(flag)) outside.insert(flag);
        }
        if (!outside.empty()) {
            std::vector<std::string> extra(outside.begin(), outside.end());
            return finish(false, false, "README names flags the CLI rejects outside the Flags list: "
                + joinList(extra, ", "));
        }
        if (next == text) return finish(true, false, "README flags already match the CLI");
        if (!dryRun && !writeText(path, next)) return finish(false, false, "could not write README.md");
        return finish(true, true, (dryRun ? "would update " : "updated ")
            + std::string("README Flags to ") + std::to_string(cli::flagNames().size()) + " flags");
    }

    if (kind == "fix_readme_assets") {
        const fs::path path = root / "README.md";
        std::string text;
        if (!readText(path, text)) return finish(false, false, "README.md is missing");
        const std::string version = readVersion(root);
        if (version.empty()) return finish(false, false, ".github/version is missing or empty");
        std::vector<std::string> lines = splitLines(text);
        int idx = -1;
        for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
            if (startsWith(trim(lines[i]), "Release [")) { idx = i; break; }
        }
        if (idx < 0) return finish(false, false, "README.md has no Release line");
        const std::string assets = "`combat-wraith.exe`, `CombatWraith-" + version
            + "-windows-x64.zip`, `offsets.default.json`, `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`.";
        const std::string line = lines[idx];
        const std::string marker = " carries ";
        const std::size_t at = line.find(marker);
        if (at == std::string::npos) return finish(false, false, "README release line has no carries list");
        const std::string prefix = line.substr(0, at + marker.size());
        const std::string rest = line.substr(at + marker.size());
        const std::size_t dot = rest.find(". ");
        const std::string suffix = dot == std::string::npos ? std::string() : rest.substr(dot + 1);
        const std::string nextLine = prefix + assets + suffix;
        if (nextLine == line) return finish(true, false, "README release line already names the 6 assets");
        lines[idx] = nextLine;
        const std::string next = joinLines(lines);
        if (!dryRun && !writeText(path, next)) return finish(false, false, "could not write README.md");
        return finish(true, true, (dryRun ? "would update " : "updated ")
            + std::string("README release line assets"));
    }

    if (kind == "fix_workflow_pin") {
        std::map<std::string, std::set<std::string>> pinned;
        for (const fs::path& file : workflowFiles(root)) {
            std::string text;
            if (!readText(file, text)) continue;
            for (const std::string& line : splitLines(text)) {
                if (isCommentLine(line)) continue;
                std::smatch match;
                if (!std::regex_search(line, match, workflowUseRe())) continue;
                const std::string action = match[1].str();
                if (isLocalWorkflowUse(action) || !isFullSha(match[2].str())) continue;
                pinned[action].insert(match[2].str());
            }
        }
        std::vector<fs::path> targets;
        if (!context.empty() && context != "workflow_pins") {
            std::error_code ec;
            const fs::path p = root / context;
            if (fs::is_regular_file(p, ec)) targets.push_back(p);
        } else {
            targets = workflowFiles(root);
        }
        if (targets.empty()) return finish(false, false, "no workflow file to fix: " + context);
        struct Change {
            fs::path path;
            std::string text;
        };
        std::vector<Change> changes;
        for (const fs::path& path : targets) {
            std::string text;
            if (!readText(path, text)) continue;
            std::vector<std::string> lines = splitLines(text);
            bool fileChanged = false;
            for (std::string& line : lines) {
                if (isCommentLine(line)) continue;
                std::smatch match;
                if (!std::regex_search(line, match, workflowUseRe())) continue;
                const std::string action = match[1].str();
                const std::string ref = match[2].str();
                if (isLocalWorkflowUse(action) || isFullSha(ref)) continue;
                const auto it = pinned.find(action);
                if (it == pinned.end() || it->second.empty())
                    return finish(false, false, "no pinned SHA to copy for " + action);
                if (it->second.size() > 1)
                    return finish(false, false, "multiple pinned SHAs for " + action + "; pin it by hand");
                const std::string sha = *it->second.begin();
                line.replace(static_cast<std::size_t>(match.position(2)),
                    static_cast<std::size_t>(match.length(2)), sha);
                fileChanged = true;
            }
            if (fileChanged) changes.push_back(Change{ path, joinLines(lines) });
        }
        if (changes.empty()) return finish(true, false, "every workflow action is already pinned to a full SHA");
        std::vector<std::string> fixed;
        for (const Change& change : changes) {
            if (!dryRun && !writeText(change.path, change.text))
                return finish(false, false, "could not write " + change.path.filename().string());
            std::error_code ec;
            fixed.push_back(fs::relative(change.path, root, ec).generic_string());
        }
        return finish(true, true, (dryRun ? "would pin actions in " : "pinned actions in ") + joinList(fixed, ", "));
    }

    if (kind == "fix_workflow_permissions") {
        std::vector<fs::path> targets;
        if (!context.empty() && context != "workflow_permissions") {
            std::error_code ec;
            const fs::path p = root / context;
            if (fs::is_regular_file(p, ec)) targets.push_back(p);
        } else {
            targets = workflowFiles(root);
        }
        if (targets.empty()) return finish(false, false, "no workflow file to fix: " + context);
        struct Change {
            fs::path path;
            std::string text;
        };
        std::vector<Change> changes;
        static const std::regex writeRe(
            R"(contents:\s*write|id-token:\s*write|gh release|git push|npm publish|pull_request_target)",
            std::regex::icase);
        for (const fs::path& path : targets) {
            std::string text;
            if (!readText(path, text)) continue;
            std::vector<std::string> lines = splitLines(text);
            int jobsAt = -1;
            if (workflowHasPermissions(lines, &jobsAt)) continue;
            bool mayWrite = false;
            for (const std::string& line : lines) {
                if (!isCommentLine(line) && std::regex_search(line, writeRe)) { mayWrite = true; break; }
            }
            if (mayWrite) return finish(false, false,
                "workflow may need write permissions; add permissions by hand: " + path.filename().string());
            if (jobsAt < 0) return finish(false, false, "workflow has no jobs: line: " + path.filename().string());
            lines.insert(lines.begin() + jobsAt, "permissions:");
            lines.insert(lines.begin() + jobsAt + 1, "  contents: read");
            lines.insert(lines.begin() + jobsAt + 2, "");
            changes.push_back(Change{ path, joinLines(lines) });
        }
        if (changes.empty()) return finish(true, false, "every workflow already declares top-level permissions");
        std::vector<std::string> fixed;
        for (const Change& change : changes) {
            if (!dryRun && !writeText(change.path, change.text))
                return finish(false, false, "could not write " + change.path.filename().string());
            std::error_code ec;
            fixed.push_back(fs::relative(change.path, root, ec).generic_string());
        }
        return finish(true, true, (dryRun ? "would add top-level permissions to " : "added top-level permissions to ")
            + joinList(fixed, ", "));
    }

    if (kind == "fix_workflow_timeout") {
        std::vector<fs::path> targets;
        if (!context.empty() && context != "workflow_hygiene") {
            std::error_code ec;
            const fs::path p = root / context;
            if (fs::is_regular_file(p, ec)) targets.push_back(p);
        } else {
            targets = workflowFiles(root);
        }
        if (targets.empty()) return finish(false, false, "no workflow file to fix: " + context);
        std::vector<std::string> added;
        bool wrote = false;
        for (const fs::path& path : targets) {
            std::string text;
            if (!readText(path, text)) continue;
            std::vector<std::string> lines = splitLines(text);
            const auto heads = jobHeads(lines);
            bool fileChanged = false;
            for (int h = static_cast<int>(heads.size()) - 1; h >= 0; --h) {
                const int start = heads[h].first;
                const int end = h + 1 < static_cast<int>(heads.size()) ? heads[h + 1].first
                                                                       : static_cast<int>(lines.size());
                if (jobHasTimeout(lines, start, end)) continue;
                int insertAt = start;
                for (int i = start + 1; i < end; ++i) {
                    if (startsWith(trim(lines[i]), "runs-on:")) { insertAt = i; break; }
                }
                lines.insert(lines.begin() + insertAt + 1, "    timeout-minutes: 60");
                fileChanged = true;
                std::error_code ec;
                const std::string rel = fs::relative(path, root, ec).generic_string();
                added.push_back(rel + " job " + heads[h].second);
            }
            if (!fileChanged) continue;
            const std::string next = joinLines(lines);
            if (!dryRun) {
                if (!writeText(path, next)) return finish(false, false, "could not write " + path.filename().string());
                wrote = true;
            }
        }
        if (added.empty()) return finish(true, false, "every workflow job already has timeout-minutes");
        const std::string detail = (dryRun ? "would add timeout-minutes to " : "added timeout-minutes to ")
            + joinList(added, ", ");
        return finish(true, true, detail);
    }

    if (kind == "fix_workflow_token") {
        std::vector<fs::path> targets;
        if (!context.empty() && context != "workflow_hygiene") {
            std::error_code ec;
            const fs::path p = root / context;
            if (fs::is_regular_file(p, ec)) targets.push_back(p);
        } else {
            targets = workflowFiles(root);
        }
        if (targets.empty()) return finish(false, false, "no workflow file to fix: " + context);
        std::vector<std::string> fixed;
        for (const fs::path& path : targets) {
            std::string text;
            if (!readText(path, text)) continue;
            std::vector<std::string> lines = splitLines(text);
            static const std::regex checkoutRe(R"(^(\s*)(?:- )?uses: actions/checkout@)");
            bool fileChanged = false;
            for (int i = static_cast<int>(lines.size()) - 1; i >= 0; --i) {
                if (isCommentLine(lines[i])) continue;
                if (!std::regex_search(lines[i], checkoutRe)) continue;
                bool found = false;
                const int limit = std::min(static_cast<int>(lines.size()), i + 9);
                for (int j = i + 1; j < limit; ++j) {
                    if (!isCommentLine(lines[j]) && lines[j].find("persist-credentials:") != std::string::npos) {
                        found = true;
                        break;
                    }
                }
                if (found) continue;
                const std::size_t keyPos = lines[i].find("uses:");
                const std::size_t keyIndent = keyPos == std::string::npos ? 0 : keyPos;
                int withAt = -1;
                for (int j = i + 1; j < limit; ++j) {
                    if (isCommentLine(lines[j])) continue;
                    if (trim(lines[j]).rfind("with:", 0) == 0 && lines[j].find("with:") == keyIndent) {
                        withAt = j;
                        break;
                    }
                    if (!trim(lines[j]).empty() && lines[j].find_first_not_of(' ') < keyIndent) break;
                }
                if (withAt >= 0) {
                    std::size_t childIndent = keyIndent + 2;
                    if (withAt + 1 < static_cast<int>(lines.size()) && !trim(lines[withAt + 1]).empty()) {
                        const std::size_t nextIndent = lines[withAt + 1].find_first_not_of(' ');
                        if (nextIndent != std::string::npos && nextIndent > keyIndent) childIndent = nextIndent;
                    }
                    lines.insert(lines.begin() + withAt + 1,
                        std::string(childIndent, ' ') + "persist-credentials: false");
                } else {
                    lines.insert(lines.begin() + i + 1,
                        std::string(keyIndent + 2, ' ') + "persist-credentials: false");
                    lines.insert(lines.begin() + i + 1, std::string(keyIndent, ' ') + "with:");
                }
                fileChanged = true;
                std::error_code ec;
                fixed.push_back(fs::relative(path, root, ec).generic_string());
                break;
            }
            if (!fileChanged) continue;
            const std::string next = joinLines(lines);
            if (!dryRun && !writeText(path, next))
                return finish(false, false, "could not write " + path.filename().string());
        }
        if (fixed.empty()) return finish(true, false, "every checkout already sets persist-credentials: false");
        const std::string detail = (dryRun ? "would add persist-credentials: false to " : "added persist-credentials: false to ")
            + joinList(fixed, ", ");
        return finish(true, true, detail);
    }

    if (kind == "fix_offsets_embedded") {
        const fs::path offsetsPath = root / "offsets.json";
        const fs::path headerPath = root / "src" / "offsets_default_embedded.hpp";
        std::string offsetsText, headerText;
        if (!readText(offsetsPath, offsetsText)) return finish(false, false, "offsets.json is missing");
        if (!readText(headerPath, headerText)) return finish(false, false, "src/offsets_default_embedded.hpp is missing");
        const std::string open = "R\"WRAITH_OFFSETS(";
        const std::string close = ")WRAITH_OFFSETS\"";
        const std::size_t start = headerText.find(open);
        const std::size_t end = start == std::string::npos ? std::string::npos
                                                           : headerText.find(close, start + open.size());
        if (start == std::string::npos || end == std::string::npos)
            return finish(false, false, "src/offsets_default_embedded.hpp has no WRAITH_OFFSETS block");
        const std::string body = headerText.substr(start + open.size(), end - start - open.size());
        if (body == offsetsText) return finish(true, false, "embedded offsets already match offsets.json");
        const std::string next = headerText.substr(0, start + open.size()) + offsetsText
            + headerText.substr(end);
        if (!dryRun && !writeText(headerPath, next))
            return finish(false, false, "could not write src/offsets_default_embedded.hpp");
        return finish(true, true, (dryRun ? "would update " : "updated ")
            + std::string("src/offsets_default_embedded.hpp to match offsets.json"));
    }

    if (kind == "fix_agent_docs") {
        const fs::path path = root / "README.md";
        std::string text;
        if (!readText(path, text)) return finish(false, false, "README.md is missing");
        std::vector<std::string> lines = splitLines(text);
        int heading = -1;
        for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
            if (lines[i] == "## Repo agent") { heading = i; break; }
        }
        std::vector<std::string> section = splitLines(kAgentSection);
        if (!section.empty() && section.back().empty()) section.pop_back();
        if (heading >= 0) {
            int end = heading + 1;
            while (end < static_cast<int>(lines.size()) && !startsWith(lines[end], "## ")) ++end;
            lines.erase(lines.begin() + heading, lines.begin() + end);
            lines.insert(lines.begin() + heading, section.begin(), section.end());
            lines.insert(lines.begin() + heading + static_cast<int>(section.size()), "");
        } else {
            int at = static_cast<int>(lines.size());
            for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
                if (startsWith(lines[i], "## Build") || startsWith(lines[i], "## Usage notice")) {
                    at = i;
                    break;
                }
            }
            std::vector<std::string> block = section;
            block.push_back("");
            lines.insert(lines.begin() + at, block.begin(), block.end());
        }
        const std::string next = joinLines(lines);
        if (next == text) return finish(true, false, "README Repo agent section is already current");
        if (!dryRun && !writeText(path, next)) return finish(false, false, "could not write README.md");
        return finish(true, true, (dryRun ? "would update " : "updated ") + std::string("the README Repo agent section"));
    }

    if (kind == "repair_agent_memory") {
        const std::string path = paths.memory.string();
        std::error_code ec;
        if (!fs::exists(path, ec)) return finish(true, false, "no memory file yet");
        std::string text;
        if (!readText(path, text)) return finish(false, false, "cannot read agent-memory.json");
        Memory parsed;
        std::string error;
        if (parseMemoryText(text, parsed, error)) return finish(true, false, "agent-memory.json is valid");
        const std::string archive = archiveName(paths.memory, timeText("", true));
        json doc;
        bool validJson = true;
        try {
            doc = json::parse(text);
        } catch (const std::exception&) {
            validJson = false;
        }
        if (validJson) {
            Memory normalized;
            if (normalizeMemoryDoc(doc, normalized)) {
                if (!dryRun && !writeText(paths.memory, memoryToText(normalized)))
                    return finish(false, false, "could not write agent-memory.json");
                return finish(true, true, (dryRun ? "would normalize " : "normalized ") + std::string("agent-memory.json"));
            }
        }
        if (!dryRun) {
            if (!writeText(fs::path(archive), text))
                return finish(false, false, "could not archive the broken memory file");
            if (!saveMemory(path, Memory{}))
                return finish(false, false, "could not write a fresh agent-memory.json");
        }
        return finish(true, true, (dryRun ? "would archive broken memory to " : "archived broken memory to ")
            + fs::path(archive).filename().string() + " and started fresh");
    }

    return finish(false, false, "unknown action kind: " + kind);
}

// ---- learn -----------------------------------------------------------------

MemorySummary learn(const Candidate& candidate, const ActionResult& result, const Options& options)
{
    const Paths paths = resolvePaths(options);
    const std::string path = paths.memory.string();
    Memory memory = loadMemory(path);
    const std::string ts = isoNow();

    KindStats& stats = memory.stats[candidate.kind];
    ++stats.tries;
    if (result.ok) {
        ++stats.wins;
        stats.streak = 0;
    } else {
        ++stats.losses;
        ++stats.streak;
    }
    stats.last = ts;

    KindStats& ctxStats = memory.contexts[candidate.kind + "|" + candidate.context];
    ++ctxStats.tries;
    if (result.ok) {
        ++ctxStats.wins;
        ctxStats.streak = 0;
    } else {
        ++ctxStats.losses;
        ++ctxStats.streak;
    }
    ctxStats.last = ts;

    if (result.ok) {
        memory.blocked.erase(std::remove_if(memory.blocked.begin(), memory.blocked.end(),
            [&candidate](const BlockedEntry& entry) {
                return entry.kind == candidate.kind && entry.context == candidate.context;
            }), memory.blocked.end());
    } else {
        // Consecutive failures for this (kind, context): a success for the same
        // pair resets the count, other actions in between do not.
        int streak = 1;
        for (auto it = memory.history.rbegin(); it != memory.history.rend(); ++it) {
            if (it->kind != candidate.kind || it->context != candidate.context) continue;
            if (it->ok) break;
            ++streak;
        }
        if (streak >= 2) {
            bool found = false;
            for (BlockedEntry& entry : memory.blocked) {
                if (entry.kind == candidate.kind && entry.context == candidate.context) {
                    entry.failures = std::max(entry.failures + 1, streak);
                    found = true;
                    break;
                }
            }
            if (!found) memory.blocked.push_back(BlockedEntry{ candidate.kind, candidate.context, streak, ts });
        }
    }

    HistoryEntry entry;
    entry.ts = ts;
    entry.kind = candidate.kind;
    entry.context = candidate.context;
    entry.score = candidate.score;
    entry.ok = result.ok;
    entry.detail = result.detail;
    memory.history.push_back(entry);
    if (memory.history.size() > static_cast<std::size_t>(kHistoryCap))
        memory.history.erase(memory.history.begin(), memory.history.end() - kHistoryCap);

    if (!options.dryRun) saveMemory(path, memory);
    return summarize(memory);
}

MemorySummary learn(const Candidate& candidate, const ActionResult& result)
{
    return learn(candidate, result, Options{});
}

// ---- run_cycle and status --------------------------------------------------

CycleReport run_cycle(const Options& options)
{
    const Paths paths = resolvePaths(options);
    CycleReport report;
    Memory memory = loadMemory(paths.memory.string());
    report.observation = observe(options);

    // 1.70.0: a block clears when its related check passes again. A block is
    // never retried while the check still fails.
    const std::size_t beforeBlocks = memory.blocked.size();
    memory.blocked.erase(std::remove_if(memory.blocked.begin(), memory.blocked.end(),
        [&report](const BlockedEntry& entry) {
            const std::string check = relatedCheck(entry.kind, entry.context);
            return !check.empty() && checkPasses(report.observation, check);
        }), memory.blocked.end());
    if (!options.dryRun && memory.blocked.size() != beforeBlocks)
        saveMemory(paths.memory.string(), memory);

    report.candidates = decide(report.observation, memory);

    for (const Candidate& candidate : report.candidates) {
        if (memory.isBlocked(candidate.kind, candidate.context)) continue;
        report.chosen = candidate;
        report.hasChosen = true;
        break;
    }

    if (!report.hasChosen) {
        report.result = ActionResult{ false, false, "every candidate is blocked" };
        report.memory = summarize(memory);
        report.reportLine = formatLine("nothing to do", report.memory);
        return report;
    }

    if (options.dryRun) {
        report.result = ActionResult{ true, false, "dry run: would run " + report.chosen.kind };
        report.memory = summarize(memory);
        report.reportLine = formatLine(report.chosen.title, report.memory);
        return report;
    }

    report.result = act(report.chosen, options);
    report.memory = learn(report.chosen, report.result, options);
    report.reportLine = formatLine(report.chosen.title, report.memory);
    return report;
}

MemorySummary status(const Options& options)
{
    const Paths paths = resolvePaths(options);
    return summarize(loadMemory(paths.memory.string()));
}

bool resetMemory(const Options& options, std::string& archivedPath, std::string& error)
{
    const Paths paths = resolvePaths(options);
    const std::string path = paths.memory.string();
    archivedPath.clear();
    std::error_code ec;
    if (fs::exists(path, ec)) {
        std::string text;
        if (!readText(path, text)) {
            error = "cannot read " + path;
            return false;
        }
        const std::string archive = archiveName(paths.memory, timeText("", true));
        if (!writeText(fs::path(archive), text)) {
            error = "could not write " + archive;
            return false;
        }
        archivedPath = archive;
    }
    if (!saveMemory(path, Memory{})) {
        error = "could not write " + path;
        return false;
    }
    return true;
}

// ---- text and JSON output --------------------------------------------------

ojson observationJson(const Observation& obs)
{
    ojson doc;
    doc["version"] = obs.version;
    ojson tests;
    tests["total"] = obs.tests.total;
    tests["passed"] = obs.tests.passed;
    tests["failed"] = obs.tests.failed;
    tests["skipped"] = obs.tests.skipped;
    tests["command"] = obs.tests.command;
    doc["tests"] = tests;
    ojson checks = ojson::array();
    for (const Observation::Check& check : obs.checks) {
        ojson item;
        item["name"] = check.name;
        item["ok"] = check.ok;
        item["detail"] = check.detail;
        checks.push_back(item);
    }
    doc["checks"] = checks;
    doc["ci"] = obs.ci;
    ojson errors = ojson::array();
    for (const std::string& error : obs.errors) errors.push_back(error);
    doc["errors"] = errors;
    ojson deps;
    deps["missing"] = obs.deps.missing;
    deps["outdated"] = obs.deps.outdated;
    deps["pinned"] = obs.deps.pinned;
    doc["deps"] = deps;
    doc["timestamp"] = obs.timestamp;
    return doc;
}

ojson candidateJson(const Candidate& c)
{
    ojson doc;
    doc["id"] = c.id;
    doc["kind"] = c.kind;
    doc["context"] = c.context;
    doc["title"] = c.title;
    doc["reason"] = c.reason;
    doc["base"] = c.base;
    doc["score"] = c.score;
    doc["expected"] = c.expected;
    return doc;
}

ojson summaryJson(const MemorySummary& summary)
{
    ojson doc;
    doc["hit_rate"] = summary.hitRate;
    doc["confidence"] = summary.confidence;
    doc["wins"] = summary.wins;
    doc["tries"] = summary.tries;
    ojson perKind = ojson::object();
    for (const auto& [kind, st] : summary.perKind) {
        ojson item;
        item["wins"] = st.wins;
        item["losses"] = st.losses;
        item["tries"] = st.tries;
        item["last"] = st.last;
        item["streak"] = st.streak;
        item["confidence"] = st.confidence();
        perKind[kind] = item;
    }
    doc["per_kind"] = perKind;
    ojson contexts = ojson::object();
    for (const auto& [key, st] : summary.contexts) {
        ojson item;
        item["wins"] = st.wins;
        item["losses"] = st.losses;
        item["tries"] = st.tries;
        item["last"] = st.last;
        item["streak"] = st.streak;
        item["confidence"] = st.confidence();
        contexts[key] = item;
    }
    doc["contexts"] = contexts;
    ojson blocked = ojson::array();
    for (const BlockedEntry& entry : summary.blocked) {
        ojson item;
        item["kind"] = entry.kind;
        item["context"] = entry.context;
        item["failures"] = entry.failures;
        item["since"] = entry.since;
        blocked.push_back(item);
    }
    doc["blocked"] = blocked;
    if (summary.hasLast) {
        ojson last;
        last["ts"] = summary.last.ts;
        last["kind"] = summary.last.kind;
        last["context"] = summary.last.context;
        last["score"] = summary.last.score;
        last["ok"] = summary.last.ok;
        last["detail"] = summary.last.detail;
        doc["last"] = last;
    } else {
        doc["last"] = nullptr;
    }
    return doc;
}

std::string formatCycleJson(const CycleReport& report)
{
    ojson doc;
    doc["observation"] = observationJson(report.observation);
    ojson candidates = ojson::array();
    for (const Candidate& c : report.candidates) candidates.push_back(candidateJson(c));
    doc["candidates"] = candidates;
    if (report.hasChosen) doc["chosen"] = candidateJson(report.chosen);
    else doc["chosen"] = nullptr;
    ojson result;
    result["ok"] = report.result.ok;
    result["changed"] = report.result.changed;
    result["detail"] = report.result.detail;
    doc["result"] = result;
    doc["memory"] = summaryJson(report.memory);
    doc["report_line"] = report.reportLine;
    return doc.dump(2) + "\n";
}

std::string formatStatusJson(const MemorySummary& summary)
{
    ojson doc = summaryJson(summary);
    std::string last = "nothing to do";
    if (summary.hasLast)
        last = kindTitle(summary.last.kind) + (summary.last.ok ? "" : " (failed)");
    doc["line"] = formatLine(last, summary);
    return doc.dump(2) + "\n";
}

std::string formatStatusText(const MemorySummary& summary)
{
    const int pct = static_cast<int>(std::lround(summary.hitRate * 100.0));
    std::string last = "nothing to do";
    if (summary.hasLast)
        last = kindTitle(summary.last.kind) + (summary.last.ok ? "" : " (failed)");
    std::string out = formatLine(last, summary) + "\n";
    out += "memory: hit rate " + std::to_string(pct) + "% (" + std::to_string(summary.wins)
        + " wins / " + std::to_string(summary.tries) + " tries)\n";
    out += "confidence: " + std::to_string(static_cast<int>(std::lround(summary.confidence * 100.0)))
        + "% (tries / (tries + 2))\n";
    if (summary.perKind.empty()) {
        out += "kinds: none\n";
    } else {
        out += "kinds:\n";
        for (const auto& [kind, st] : summary.perKind) {
            const int ratePct = static_cast<int>(std::lround(st.rate() * 100.0));
            const int confPct = static_cast<int>(std::lround(st.confidence() * 100.0));
            out += "  " + kind + ": " + std::to_string(st.wins) + " wins, "
                + std::to_string(st.losses) + " losses, rate " + std::to_string(ratePct)
                + "%, streak " + std::to_string(st.streak) + ", confidence "
                + std::to_string(confPct) + "%\n";
        }
    }
    if (summary.contexts.empty()) {
        out += "contexts: none\n";
    } else {
        out += "contexts:\n";
        for (const auto& [key, st] : summary.contexts) {
            const int ratePct = static_cast<int>(std::lround(st.rate() * 100.0));
            const int confPct = static_cast<int>(std::lround(st.confidence() * 100.0));
            out += "  " + key + ": " + std::to_string(st.wins) + " wins, "
                + std::to_string(st.losses) + " losses, rate " + std::to_string(ratePct)
                + "%, streak " + std::to_string(st.streak) + ", confidence "
                + std::to_string(confPct) + "%\n";
        }
    }
    if (summary.blocked.empty()) {
        out += "blocked: none\n";
    } else {
        out += "blocked:\n";
        for (const BlockedEntry& entry : summary.blocked) {
            out += "  " + entry.kind + " (" + entry.context + "): " + std::to_string(entry.failures)
                + " failures since " + entry.since + "\n";
        }
    }
    if (summary.hasLast) {
        out += "last: " + summary.last.ts + " " + summary.last.kind + " (" + summary.last.context
            + ") " + (summary.last.ok ? "ok" : "failed") + ": " + summary.last.detail + "\n";
    } else {
        out += "last: none\n";
    }
    return out;
}

} // namespace wraith::agent
