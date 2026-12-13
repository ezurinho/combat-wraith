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

inline bool jsonBool(const nlohmann::json& object, const char* key, bool fallback)
{
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    return it != object.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

inline int jsonInt(const nlohmann::json& object, const char* key, int fallback)
{
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    if (it == object.end()) return fallback;
    if (it->is_number_unsigned()) {
        const auto value = it->get<uint64_t>();
        return value <= static_cast<uint64_t>(std::numeric_limits<int>::max())
            ? static_cast<int>(value) : fallback;
    }
    if (!it->is_number_integer()) return fallback;
    const auto value = it->get<int64_t>();
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
        return fallback;
    return static_cast<int>(value);
}

inline float jsonFloat(const nlohmann::json& object, const char* key, float fallback)
{
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return fallback;
    const double value = it->get<double>();
    if (!std::isfinite(value) || std::fabs(value) > std::numeric_limits<float>::max())
        return fallback;
    return static_cast<float>(value);
}

inline std::string jsonString(const nlohmann::json& object, const char* key,
    const std::string& fallback)
{
    if (!object.is_object()) return fallback;
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : fallback;
}

} // namespace app
