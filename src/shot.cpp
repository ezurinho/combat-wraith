#include "app.hpp"
#include "theme.hpp"

#include <windows.h>
#include <d3d11.h>
#include <wincodec.h>

#include "imgui.h"
#include "imgui_impl_dx11.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// Renders the menu offscreen and writes it to a PNG.
//
// The overlay needs the game window to exist, so tuning the interface used to
// mean launching Combat Master, attaching and taking a screenshot by hand. This
// mode draws the real drawMenu() into a D3D11 texture with no game, no window
// and no input, which makes a visual regression checkable.
namespace app {

namespace {

template <typename T>
void release(T*& pointer)
{
    if (pointer) {
        pointer->Release();
        pointer = nullptr;
    }
}

bool writePng(const std::wstring& path, const std::vector<uint8_t>& pixels, int width, int height)
{
    IWICImagingFactory* factory = nullptr;
    const HRESULT factoryResult = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
        CLSCTX_INPROC_SERVER, __uuidof(IWICImagingFactory), reinterpret_cast<void**>(&factory));
    if (FAILED(factoryResult) || !factory) {
        std::printf("[shot] WIC factory unavailable 0x%08lX\n",
            static_cast<unsigned long>(factoryResult));
        return false;
    }

    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    bool ok = false;

    do {
        if (FAILED(factory->CreateStream(&stream))) break;
        if (FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE))) break;
        if (FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder))) break;
        if (FAILED(encoder->Initialize(stream, WICBitmapEncoderNoCache))) break;
        if (FAILED(encoder->CreateNewFrame(&frame, nullptr))) break;
        if (FAILED(frame->Initialize(nullptr))) break;
        if (FAILED(frame->SetSize(static_cast<UINT>(width), static_cast<UINT>(height)))) break;

        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
        if (FAILED(frame->SetPixelFormat(&format))) break;
        if (FAILED(frame->WritePixels(static_cast<UINT>(height), static_cast<UINT>(width) * 4u,
                static_cast<UINT>(pixels.size()), const_cast<BYTE*>(pixels.data()))))
            break;
        if (FAILED(frame->Commit())) break;
        if (FAILED(encoder->Commit())) break;
        ok = true;
    } while (false);

    release(frame);
    release(encoder);
    release(stream);
    release(factory);
    return ok;
}

} // namespace

bool renderShot(const std::string& path, int page, int width, int height)
{
    if (width < 320) width = 320;
    if (height < 240) height = 240;

    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    const D3D_FEATURE_LEVEL levels[]{ D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1 };

    // Hardware first, WARP second: CI runners have no GPU but still need the
    // shot to come out.
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 2,
        D3D11_SDK_VERSION, &device, nullptr, &context);
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 2,
            D3D11_SDK_VERSION, &device, nullptr, &context);
    }
    if (FAILED(hr) || !device) {
        std::printf("[shot] D3D11CreateDevice failed 0x%08lX\n", static_cast<unsigned long>(hr));
        return false;
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = static_cast<UINT>(width);
    desc.Height = static_cast<UINT>(height);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;

    ID3D11Texture2D* target = nullptr;
    ID3D11RenderTargetView* view = nullptr;
    if (FAILED(device->CreateTexture2D(&desc, nullptr, &target))
        || FAILED(device->CreateRenderTargetView(target, nullptr, &view))) {
        std::printf("[shot] render target failed\n");
        release(target);
        release(view);
        release(context);
        release(device);
        return false;
    }

    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* staging = nullptr;
    if (FAILED(device->CreateTexture2D(&desc, nullptr, &staging))) {
        std::printf("[shot] staging texture failed\n");
        release(view);
        release(target);
        release(context);
        release(device);
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    io.DeltaTime = 1.f / 60.f;
    ImGui::StyleColorsDark();
    theme::applyStyle();
    theme::loadFonts();
    ImGui_ImplDX11_Init(device, context);

    // A detached process is enough: every menu page falls back to its empty
    // state, which is exactly what a layout regression check wants to see.
    wraith::Process process;
    wraith::Offsets offsets;
    wraith::Game game(process, offsets);
    gMenuPage = page;

    bool menuOpen = true;
    bool quit = false;
    const int frames = 48; // long enough for every entry animation to settle

    for (int i = 0; i < frames; ++i) {
        io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
        io.DeltaTime = 1.f / 60.f;
        ImGui_ImplDX11_NewFrame();
        ImGui::NewFrame();
        drawMenu(process, game, exeDir() + "settings.json", menuOpen, quit);
        ImGui::Render();

        context->OMSetRenderTargets(1, &view, nullptr);
        const float clear[4]{ 0.055f, 0.061f, 0.078f, 1.f };
        context->ClearRenderTargetView(view, clear);
        D3D11_VIEWPORT viewport{};
        viewport.Width = static_cast<float>(width);
        viewport.Height = static_cast<float>(height);
        viewport.MaxDepth = 1.f;
        context->RSSetViewports(1, &viewport);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    }

    context->CopyResource(staging, target);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    std::vector<uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 0);
    bool copied = false;
    if (SUCCEEDED(context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
        const size_t rowBytes = static_cast<size_t>(width) * 4u;
        for (int y = 0; y < height; ++y) {
            std::memcpy(pixels.data() + static_cast<size_t>(y) * rowBytes,
                static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch,
                rowBytes);
        }
        context->Unmap(staging, 0);
        copied = true;
    }

    ImGui_ImplDX11_Shutdown();
    ImGui::DestroyContext();
    release(staging);
    release(view);
    release(target);
    release(context);
    release(device);

    if (!copied) {
        std::printf("[shot] read back failed\n");
        if (SUCCEEDED(com)) CoUninitialize();
        return false;
    }

    const bool written = writePng(widen(path), pixels, width, height);
    if (SUCCEEDED(com)) CoUninitialize();
    if (!written) return false;

    std::printf("[shot] %s %dx%d page %d\n", path.c_str(), width, height, page);
    return true;
}

} // namespace app
