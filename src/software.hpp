#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct ImDrawData;

// A second backend that turns an ImGui draw list into pixels with no GPU and
// no Windows API. The live overlay hands the same ImDrawData to the D3D11
// backend.
namespace software {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels; // RGBA, row major
};

Image render(const ImDrawData& data, int width, int height);

// Writes RGBA pixels as a PNG.
bool writePng(const std::string& path, const Image& image);

} // namespace software
