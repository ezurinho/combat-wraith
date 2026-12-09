#include "software.hpp"

#include "fonts_poppins.h"

// The embedded TrueType bytes are rasterized here directly. STBTT_STATIC keeps
// these helpers local, so the preview never links ImGui.
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include <imstb_truetype.h>
#pragma GCC diagnostic pop

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <zlib.h>

namespace software {

namespace {

struct FontFace {
    stbtt_fontinfo info{};
    bool ready = false;
};

FontFace& face(bool medium)
{
    static FontFace regular;
    static FontFace bold;
    FontFace& f = medium ? bold : regular;
    if (!f.ready) {
        const unsigned char* bytes = medium ? kPoppinsMedium : kPoppinsRegular;
        f.ready = stbtt_InitFont(&f.info, bytes, stbtt_GetFontOffsetForIndex(bytes, 0)) != 0;
    }
    return f;
}

uint8_t mix(uint8_t src, uint8_t dst, float a)
{
    return static_cast<uint8_t>(std::clamp(src * a + dst * (1.f - a), 0.f, 255.f));
}

void blend(Image& image, int x, int y, const draw::Color& color, float coverage)
{
    if (x < 0 || y < 0 || x >= image.width || y >= image.height) return;
    const float a = std::clamp((static_cast<float>(color.a) / 255.f) * coverage, 0.f, 1.f);
    if (a <= 0.f) return;
    uint8_t* dst = image.pixels.data() + (static_cast<size_t>(y) * image.width + x) * 4;
    dst[0] = mix(color.r, dst[0], a);
    dst[1] = mix(color.g, dst[1], a);
    dst[2] = mix(color.b, dst[2], a);
}

// Signed distance to a rounded box centred at (cx, cy). Negative means inside.
float roundedBox(float px, float py, float cx, float cy, float hw, float hh, float r)
{
    r = std::min(r, std::min(hw, hh));
    const float qx = std::fabs(px - cx) - (hw - r);
    const float qy = std::fabs(py - cy) - (hh - r);
    const float ax = std::max(qx, 0.f);
    const float ay = std::max(qy, 0.f);
    return std::sqrt(ax * ax + ay * ay) + std::min(std::max(qx, qy), 0.f) - r;
}

void rect(Image& image, const draw::Rect& r, float ox, float oy)
{
    if (r.w <= 0.f || r.h <= 0.f) return;
    const float cx = ox + r.x + r.w * 0.5f;
    const float cy = oy + r.y + r.h * 0.5f;
    const float hw = r.w * 0.5f;
    const float hh = r.h * 0.5f;
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - hw)) - 1);
    const int x1 = std::min(image.width, static_cast<int>(std::ceil(cx + hw)) + 1);
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - hh)) - 1);
    const int y1 = std::min(image.height, static_cast<int>(std::ceil(cy + hh)) + 1);

    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const float sd = roundedBox(static_cast<float>(x) + 0.5f,
                static_cast<float>(y) + 0.5f, cx, cy, hw, hh, r.radius);
            if (r.fill.a > 0) {
                const float cov = std::clamp(0.5f - sd, 0.f, 1.f);
                if (cov > 0.f) blend(image, x, y, r.fill, cov);
            }
            if (r.stroke.a > 0 && r.strokeWidth > 0.f) {
                const float cov = std::clamp(0.5f + r.strokeWidth * 0.5f - std::fabs(sd), 0.f, 1.f);
                if (cov > 0.f) blend(image, x, y, r.stroke, cov);
            }
        }
    }
}

void line(Image& image, const draw::Line& l, float ox, float oy)
{
    const float ax = ox + l.x1;
    const float ay = oy + l.y1;
    const float bx = ox + l.x2;
    const float by = oy + l.y2;
    const float dx = bx - ax;
    const float dy = by - ay;
    const float len2 = dx * dx + dy * dy;
    const float half = std::max(l.width, 1.f) * 0.5f;
    const int x0 = std::max(0, static_cast<int>(std::floor(std::min(ax, bx) - half)) - 1);
    const int x1 = std::min(image.width, static_cast<int>(std::ceil(std::max(ax, bx) + half)) + 1);
    const int y0 = std::max(0, static_cast<int>(std::floor(std::min(ay, by) - half)) - 1);
    const int y1 = std::min(image.height, static_cast<int>(std::ceil(std::max(ay, by) + half)) + 1);

    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float py = static_cast<float>(y) + 0.5f;
            const float t = len2 > 0.f
                ? std::clamp(((px - ax) * dx + (py - ay) * dy) / len2, 0.f, 1.f)
                : 0.f;
            const float ex = ax + dx * t - px;
            const float ey = ay + dy * t - py;
            const float dist = std::sqrt(ex * ex + ey * ey);
            const float cov = std::clamp(half + 0.5f - dist, 0.f, 1.f);
            if (cov > 0.f) blend(image, x, y, l.color, cov);
        }
    }
}

void circle(Image& image, const draw::Circle& c, float ox, float oy)
{
    const float cx = ox + c.x;
    const float cy = oy + c.y;
    const float edge = c.filled ? c.radius : 1.f;
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - c.radius - edge)) - 1);
    const int x1 = std::min(image.width, static_cast<int>(std::ceil(cx + c.radius + edge)) + 1);
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - c.radius - edge)) - 1);
    const int y1 = std::min(image.height, static_cast<int>(std::ceil(cy + c.radius + edge)) + 1);

    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const float dx = static_cast<float>(x) + 0.5f - cx;
            const float dy = static_cast<float>(y) + 0.5f - cy;
            const float dist = std::sqrt(dx * dx + dy * dy);
            const float cov = c.filled
                ? std::clamp(c.radius + 0.5f - dist, 0.f, 1.f)
                : std::clamp(1.5f - std::fabs(dist - c.radius), 0.f, 1.f);
            if (cov > 0.f) blend(image, x, y, c.color, cov);
        }
    }
}

void text(Image& image, const draw::Text& t, float ox, float oy)
{
    if (t.text.empty()) return;
    FontFace& f = face(t.size >= 20.f);
    if (!f.ready) return;

    const float scale = stbtt_ScaleForPixelHeight(&f.info, t.size);
    int ascent = 0;
    int descent = 0;
    int gap = 0;
    stbtt_GetFontVMetrics(&f.info, &ascent, &descent, &gap);
    const float baseline = oy + t.y + ascent * scale;

    float pen = ox + t.x;
    for (unsigned char ch : t.text) {
        int advance = 0;
        int bearing = 0;
        stbtt_GetCodepointHMetrics(&f.info, ch, &advance, &bearing);

        int w = 0;
        int h = 0;
        int xoff = 0;
        int yoff = 0;
        unsigned char* bitmap = stbtt_GetCodepointBitmap(&f.info, scale, scale, ch, &w, &h, &xoff, &yoff);
        if (bitmap) {
            const int gx = static_cast<int>(std::floor(pen)) + xoff;
            const int gy = static_cast<int>(std::floor(baseline)) + yoff;
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const float cov = static_cast<float>(bitmap[y * w + x]) / 255.f;
                    if (cov > 0.f) blend(image, gx + x, gy + y, t.color, cov);
                }
            }
            stbtt_FreeBitmap(bitmap, nullptr);
        }
        pen += advance * scale;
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

Image render(const draw::List& list, int width, int height, float offsetX, float offsetY)
{
    Image image;
    image.width = width;
    image.height = height;
    image.pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);
    for (size_t i = 0; i < image.pixels.size(); i += 4) {
        image.pixels[i] = 12;
        image.pixels[i + 1] = 13;
        image.pixels[i + 2] = 16;
        image.pixels[i + 3] = 255;
    }

    for (const draw::Rect& r : list.rects) rect(image, r, offsetX, offsetY);
    for (const draw::Line& l : list.lines) line(image, l, offsetX, offsetY);
    for (const draw::Circle& c : list.circles) circle(image, c, offsetX, offsetY);
    for (const draw::Text& t : list.texts) text(image, t, offsetX, offsetY);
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
