#include "software.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <zlib.h>

namespace software {

namespace {

uint8_t mixChannel(uint8_t src, uint8_t dst, float alpha)
{
    return static_cast<uint8_t>(std::clamp(src * alpha + dst * (1.f - alpha), 0.f, 255.f));
}

struct Texture {
    const uint8_t* pixels = nullptr;
    int width = 0;
    int height = 0;
};

// Bilinear sample; the font atlas is the only texture the menu uses.
void sample(const Texture& tex, float u, float v, uint8_t out[4])
{
    if (!tex.pixels || tex.width <= 0 || tex.height <= 0) {
        out[0] = out[1] = out[2] = out[3] = 255;
        return;
    }
    const float x = std::clamp(u * static_cast<float>(tex.width - 1), 0.f, static_cast<float>(tex.width - 1));
    const float y = std::clamp(v * static_cast<float>(tex.height - 1), 0.f, static_cast<float>(tex.height - 1));
    const int x0 = static_cast<int>(x);
    const int y0 = static_cast<int>(y);
    const int x1 = std::min(x0 + 1, tex.width - 1);
    const int y1 = std::min(y0 + 1, tex.height - 1);
    const float fx = x - static_cast<float>(x0);
    const float fy = y - static_cast<float>(y0);
    for (int c = 0; c < 4; ++c) {
        const float a = tex.pixels[(y0 * tex.width + x0) * 4 + c];
        const float b = tex.pixels[(y0 * tex.width + x1) * 4 + c];
        const float d = tex.pixels[(y1 * tex.width + x0) * 4 + c];
        const float e = tex.pixels[(y1 * tex.width + x1) * 4 + c];
        out[c] = static_cast<uint8_t>((a * (1.f - fx) + b * fx) * (1.f - fy)
            + (d * (1.f - fx) + e * fx) * fy);
    }
}

float edge(const ImVec2& a, const ImVec2& b, const ImVec2& p)
{
    return (p.x - a.x) * (b.y - a.y) - (p.y - a.y) * (b.x - a.x);
}

void triangle(Image& out, const Texture& tex, const ImDrawVert& v0, const ImDrawVert& v1,
    const ImDrawVert& v2, float clipMinX, float clipMinY, float clipMaxX, float clipMaxY)
{
    const ImVec2 p0 = v0.pos;
    const ImVec2 p1 = v1.pos;
    const ImVec2 p2 = v2.pos;
    const float area = edge(p0, p1, p2);
    if (std::fabs(area) < 0.0001f) return;

    const int minX = std::max(static_cast<int>(std::floor(std::min({ p0.x, p1.x, p2.x }))), static_cast<int>(clipMinX));
    const int maxX = std::min(static_cast<int>(std::ceil(std::max({ p0.x, p1.x, p2.x }))), static_cast<int>(clipMaxX));
    const int minY = std::max(static_cast<int>(std::floor(std::min({ p0.y, p1.y, p2.y }))), static_cast<int>(clipMinY));
    const int maxY = std::min(static_cast<int>(std::ceil(std::max({ p0.y, p1.y, p2.y }))), static_cast<int>(clipMaxY));
    if (minX >= maxX || minY >= maxY) return;

    const float inv = 1.f / area;
    for (int y = minY; y < maxY; ++y) {
        for (int x = minX; x < maxX; ++x) {
            const ImVec2 p(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
            const float w0 = edge(p1, p2, p) * inv;
            const float w1 = edge(p2, p0, p) * inv;
            const float w2 = edge(p0, p1, p) * inv;
            if (w0 < 0.f || w1 < 0.f || w2 < 0.f) continue;

            const float u = w0 * v0.uv.x + w1 * v1.uv.x + w2 * v2.uv.x;
            const float v = w0 * v0.uv.y + w1 * v1.uv.y + w2 * v2.uv.y;
            uint8_t pixel[4]{};
            sample(tex, u, v, pixel);

            auto channel = [&](int shift) {
                return static_cast<float>((w0 * static_cast<float>((v0.col >> shift) & 0xFF))
                    + (w1 * static_cast<float>((v1.col >> shift) & 0xFF))
                    + (w2 * static_cast<float>((v2.col >> shift) & 0xFF)));
            };
            const float r = channel(0);
            const float g = channel(8);
            const float b = channel(16);
            const float a = channel(24) / 255.f;
            const float srcR = r * (static_cast<float>(pixel[0]) / 255.f);
            const float srcG = g * (static_cast<float>(pixel[1]) / 255.f);
            const float srcB = b * (static_cast<float>(pixel[2]) / 255.f);
            const float srcA = a * (static_cast<float>(pixel[3]) / 255.f);
            if (srcA <= 0.f) continue;

            uint8_t* dst = out.pixels.data() + (static_cast<size_t>(y) * out.width + x) * 4;
            dst[0] = mixChannel(static_cast<uint8_t>(srcR), dst[0], srcA);
            dst[1] = mixChannel(static_cast<uint8_t>(srcG), dst[1], srcA);
            dst[2] = mixChannel(static_cast<uint8_t>(srcB), dst[2], srcA);
            dst[3] = 255;
        }
    }
}

void putBE32(std::vector<uint8_t>& out, uint32_t value)
{
    out.push_back(static_cast<uint8_t>(value >> 24));
    out.push_back(static_cast<uint8_t>(value >> 16));
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value));
}

void chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& data)
{
    putBE32(out, static_cast<uint32_t>(data.size()));
    const size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    const uint32_t crc = static_cast<uint32_t>(crc32(0L, out.data() + start,
        static_cast<uInt>(out.size() - start)));
    putBE32(out, crc);
}

} // namespace

Image render(const ImDrawData& data, int width, int height)
{
    Image image;
    image.width = width;
    image.height = height;
    image.pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);
    for (size_t i = 0; i < image.pixels.size(); i += 4) {
        image.pixels[i] = 14;
        image.pixels[i + 1] = 16;
        image.pixels[i + 2] = 20;
        image.pixels[i + 3] = 255;
    }

    unsigned char* atlas = nullptr;
    int atlasWidth = 0;
    int atlasHeight = 0;
    ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&atlas, &atlasWidth, &atlasHeight);
    const Texture tex{ atlas, atlasWidth, atlasHeight };

    for (int listIndex = 0; listIndex < data.CmdListsCount; ++listIndex) {
        const ImDrawList* list = data.CmdLists[listIndex];
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            if (cmd.UserCallback) continue;
            const float cx = std::clamp(cmd.ClipRect.x, 0.f, static_cast<float>(width));
            const float cy = std::clamp(cmd.ClipRect.y, 0.f, static_cast<float>(height));
            const float cz = std::clamp(cmd.ClipRect.z, 0.f, static_cast<float>(width));
            const float cw = std::clamp(cmd.ClipRect.w, 0.f, static_cast<float>(height));
            if (cx >= cz || cy >= cw) continue;

            for (unsigned int i = 0; i + 2 < cmd.ElemCount; i += 3) {
                const ImDrawIdx i0 = list->IdxBuffer[cmd.IdxOffset + i];
                const ImDrawIdx i1 = list->IdxBuffer[cmd.IdxOffset + i + 1];
                const ImDrawIdx i2 = list->IdxBuffer[cmd.IdxOffset + i + 2];
                const ImDrawVert& v0 = list->VtxBuffer[cmd.VtxOffset + i0];
                const ImDrawVert& v1 = list->VtxBuffer[cmd.VtxOffset + i1];
                const ImDrawVert& v2 = list->VtxBuffer[cmd.VtxOffset + i2];
                triangle(image, tex, v0, v1, v2, cx, cy, cz, cw);
            }
        }
    }
    return image;
}

bool writePng(const std::string& path, const Image& image)
{
    if (image.width <= 0 || image.height <= 0 || image.pixels.empty()) return false;

    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(image.height) * (static_cast<size_t>(image.width) * 4 + 1));
    for (int y = 0; y < image.height; ++y) {
        raw.push_back(0); // no filter
        const uint8_t* row = image.pixels.data() + static_cast<size_t>(y) * image.width * 4;
        raw.insert(raw.end(), row, row + static_cast<size_t>(image.width) * 4);
    }

    uLongf packedSize = compressBound(static_cast<uLong>(raw.size()));
    std::vector<uint8_t> packed(packedSize);
    if (compress2(packed.data(), &packedSize, raw.data(), static_cast<uLong>(raw.size()), 6) != Z_OK)
        return false;
    packed.resize(packedSize);

    std::vector<uint8_t> png;
    const uint8_t signature[8]{ 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    png.insert(png.end(), signature, signature + 8);

    std::vector<uint8_t> header;
    putBE32(header, static_cast<uint32_t>(image.width));
    putBE32(header, static_cast<uint32_t>(image.height));
    header.push_back(8); // bit depth
    header.push_back(6); // RGBA
    header.push_back(0);
    header.push_back(0);
    header.push_back(0);
    chunk(png, "IHDR", header);
    chunk(png, "IDAT", packed);
    chunk(png, "IEND", {});

    FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    const size_t written = std::fwrite(png.data(), 1, png.size(), file);
    std::fclose(file);
    return written == png.size();
}

} // namespace software
