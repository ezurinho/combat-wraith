#pragma once

#include "drawlist.h"

#include <cstdint>
#include <string>
#include <vector>

// The software backend: turns the plain draw list into pixels with no GPU, no
// ImGui and no Windows API. The live overlay uses the ImGui backend instead.
namespace software {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels; // RGBA, row major
};

Image render(const draw::List& list, int width, int height, float offsetX = 0.f,
    float offsetY = 0.f);

// Writes RGBA pixels as a PNG.
bool writePng(const std::string& path, const Image& image);

} // namespace software
