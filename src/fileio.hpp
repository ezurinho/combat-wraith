#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace app {

// Write the whole content beside the target and rename it into place, so a
// crash, a full disk or a killed process leaves the previous file intact
// instead of half of the new one. The rename replaces an existing target
// (cppreference, std::filesystem::rename). The temporary file stays in the
// same folder because a rename across file systems is not atomic.
inline bool writeFileAtomic(const std::string& path, const std::string& content)
{
    const std::filesystem::path target(path);
    std::filesystem::path temporary = target;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out.good()) {
            out.close();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, target, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return false;
    }
    return true;
}

} // namespace app
