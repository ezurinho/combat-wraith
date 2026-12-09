#pragma once

// The vendored ImGui tree calls std::sqrtf, which MSVC exports from <cmath> and
// libstdc++ does not. This header is force-included by the Linux preview build
// so the same imgui.h compiles on both compilers.
#include <cmath>

namespace std {
using ::sqrtf;
} // namespace std
