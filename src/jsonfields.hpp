#pragma once

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

namespace app {

// A settings file is a file a user can edit. `value()` only falls back when
// the key is missing, and `get<int>()` packs a float or an out-of-range number
// into whatever the cast produces. These readers keep the fallback unless the
// field has the type and the range the program can use.

// `used` tells a caller whether the file's value was read at all. A key with
// the wrong type (text where a number belongs) is not a clamp: the loader
// keeps the current value, and the settings check has to say so.

inline bool jsonBool(const nlohmann::json& object, const char* key, bool fallback,
    bool* used = nullptr)
{
    if (used) *used = false;
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    if (it == object.end() || !it->is_boolean()) return fallback;
    if (used) *used = true;
    return it->get<bool>();
}

inline int jsonInt(const nlohmann::json& object, const char* key, int fallback,
    bool* used = nullptr)
{
    if (used) *used = false;
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    if (it == object.end()) return fallback;
    if (it->is_number_unsigned()) {
        const auto value = it->get<uint64_t>();
        if (value > static_cast<uint64_t>(std::numeric_limits<int>::max())) return fallback;
        if (used) *used = true;
        return static_cast<int>(value);
    }
    if (it->is_number_float()) {
        // JSON does not tell 120 from 120.0: a writer that stores every
        // number as a double produced a whole float, and rejecting it made
        // the loader keep the old value and call the file clean of typos.
        const double value = it->get<double>();
        if (!std::isfinite(value) || std::floor(value) != value) return fallback;
        if (value < static_cast<double>(std::numeric_limits<int>::min())
            || value > static_cast<double>(std::numeric_limits<int>::max()))
            return fallback;
        if (used) *used = true;
        return static_cast<int>(value);
    }
    if (!it->is_number_integer()) return fallback;
    const auto value = it->get<int64_t>();
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
        return fallback;
    if (used) *used = true;
    return static_cast<int>(value);
}

inline float jsonFloat(const nlohmann::json& object, const char* key, float fallback,
    bool* used = nullptr)
{
    if (used) *used = false;
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return fallback;
    const double value = it->get<double>();
    if (!std::isfinite(value) || std::fabs(value) > std::numeric_limits<float>::max())
        return fallback;
    if (used) *used = true;
    return static_cast<float>(value);
}

inline std::string jsonString(const nlohmann::json& object, const char* key,
    const std::string& fallback, bool* used = nullptr)
{
    if (used) *used = false;
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return fallback;
    if (used) *used = true;
    return it->get<std::string>();
}

} // namespace app
