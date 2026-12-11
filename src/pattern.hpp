#pragma once

// Byte-pattern helpers shared by the patch table, the signature scan and the
// pure tests. They do not touch Windows, memory or a game process.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace wraith {

inline int hexNibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

inline bool splitPattern(const std::string& text, std::vector<std::string>& tokens)
{
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && text[i] == ' ') ++i;
        if (i >= text.size()) break;
        const size_t start = i;
        while (i < text.size() && text[i] != ' ') ++i;
        tokens.push_back(text.substr(start, i - start));
    }
    return !tokens.empty();
}

inline bool wildcardToken(const std::string& token)
{
    return token == "?" || token == "??";
}

// "42 89 7C C2 20" / "48 8B ?? ??" -> byte mask scan, every match returned.
// A malformed token rejects the whole pattern: applying the valid prefix would
// patch or scan bytes the user did not ask for.
inline std::vector<size_t> findPattern(const std::vector<uint8_t>& image, const std::string& pattern)
{
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> mask;
    std::vector<std::string> tokens;
    if (!splitPattern(pattern, tokens)) return {};

    for (const std::string& token : tokens) {
        if (wildcardToken(token)) {
            bytes.push_back(0);
            mask.push_back(0);
            continue;
        }
        if (token.size() != 2) return {};
        const int h = hexNibble(token[0]);
        const int l = hexNibble(token[1]);
        if (h < 0 || l < 0) return {};
        bytes.push_back(static_cast<uint8_t>((h << 4) | l));
        mask.push_back(0xFF);
    }

    std::vector<size_t> hits;
    if (bytes.empty() || bytes.size() > image.size()) return hits;

    const size_t last = image.size() - bytes.size();
    if (!mask[0]) {
        for (size_t off = 0; off <= last; ++off) {
            bool ok = true;
            for (size_t k = 0; k < bytes.size(); ++k) {
                if (mask[k] && image[off + k] != bytes[k]) { ok = false; break; }
            }
            if (ok) hits.push_back(off);
        }
        return hits;
    }

    // First byte is concrete, so memchr carries the scan: a 120 MB module with a
    // 40 byte window is otherwise tens of billions of comparisons.
    const uint8_t* cursor = image.data();
    size_t remaining = image.size();
    while (remaining >= bytes.size()) {
        const void* found = std::memchr(cursor, bytes[0], remaining - bytes.size() + 1);
        if (!found) break;
        const size_t off = static_cast<size_t>(static_cast<const uint8_t*>(found) - image.data());
        bool ok = true;
        for (size_t k = 1; k < bytes.size(); ++k) {
            if (mask[k] && image[off + k] != bytes[k]) { ok = false; break; }
        }
        if (ok) hits.push_back(off);
        cursor = static_cast<const uint8_t*>(found) + 1;
        remaining = image.size() - (off + 1);
    }
    return hits;
}

// Hex string -> bytes, used for the patch table verification.
inline std::vector<uint8_t> parseBytes(const std::string& text)
{
    std::vector<uint8_t> out;
    std::vector<std::string> tokens;
    if (!splitPattern(text, tokens)) return out;
    for (const std::string& token : tokens) {
        if (token.size() != 2) return {};
        const int h = hexNibble(token[0]);
        const int l = hexNibble(token[1]);
        if (h < 0 || l < 0) return {};
        out.push_back(static_cast<uint8_t>((h << 4) | l));
    }
    return out;
}

} // namespace wraith
