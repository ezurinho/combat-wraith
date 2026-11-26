#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dwmapi.h>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include <cstdio>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

// Declared in imgui_impl_win32.h only inside an '#if 0' block, so forward it here.
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace wraith {

// Layered, click-through D3D11 overlay pinned to the game client area.
class Overlay {
public:
    Overlay() = default;
    ~Overlay() { shutdown(); }
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;

    bool init(DWORD pid)
    {
        targetPid_ = pid;
        target_ = findGameWindow(pid);
        if (!target_) {
            std::printf("[overlay] game window not found\n");
            return false;
        }

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &Overlay::wndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
        wc.lpszClassName = L"wraith_overlay_wnd";
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            std::printf("[overlay] RegisterClassEx failed %lu\n", GetLastError());
            return false;
        }

        RECT client{};
        GetClientRect(target_, &client);

        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            wc.lpszClassName, L"", WS_POPUP,
            0, 0, client.right - client.left, client.bottom - client.top,
            nullptr, nullptr, wc.hInstance, this);
        if (!hwnd_) {
            std::printf("[overlay] CreateWindowEx failed %lu\n", GetLastError());
            return false;
        }

        SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);
        const MARGINS margins{ -1, -1, -1, -1 };
        DwmExtendFrameIntoClientArea(hwnd_, &margins);

        if (!createDevice()) return false;

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ImGui::StyleColorsDark();
        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 6.f;
        style.FrameRounding = 4.f;
        style.PopupRounding = 4.f;
        style.WindowBorderSize = 0.f;
        style.WindowPadding = ImVec2(12.f, 10.f);
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.045f, 0.05f, 0.07f, 0.95f);
        style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.10f, 0.13f, 0.18f, 1.f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.18f, 0.26f, 0.36f, 1.f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.16f, 0.22f, 0.31f, 1.f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.24f, 0.33f, 0.45f, 1.f);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(1.f, 0.80f, 0.30f, 1.f);
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(1.f, 0.80f, 0.30f, 1.f);
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(1.f, 0.86f, 0.45f, 1.f);
        ImGui_ImplWin32_Init(hwnd_);
        ImGui_ImplDX11_Init(device_, context_);

        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        UpdateWindow(hwnd_);

        // Keeps the overlay out of screenshots, recordings and stream captures.
        if (!SetWindowDisplayAffinity(hwnd_, WDA_EXCLUDEFROMCAPTURE))
            SetWindowDisplayAffinity(hwnd_, WDA_MONITOR);

        imguiReady_ = true;
        return true;
    }

    void shutdown()
    {
        if (imguiReady_) {
            ImGui_ImplDX11_Shutdown();
            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext();
            imguiReady_ = false;
        }
        releaseTarget();
        if (context_) { context_->Release(); context_ = nullptr; }
        if (device_) { device_->Release(); device_ = nullptr; }
        if (swapchain_) { swapchain_->Release(); swapchain_ = nullptr; }
        if (hwnd_ && IsWindow(hwnd_)) DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }

    bool running() const { return target_ && IsWindow(target_) && IsWindow(hwnd_); }
    HWND hwnd() const { return hwnd_; }
    int width() const { return width_; }
    int height() const { return height_; }

    // Returns false when the caller should skip the frame.
    bool beginFrame()
    {
        if (!running()) return false;
        pumpMessages();
        if (!running()) return false;

        fitToGame();
        ensureTarget(width_, height_);

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        return true;
    }

    void endFrame()
    {
        if (!context_ || !renderTarget_) return;
        ImGui::Render();

        const float clear[4]{ 0.f, 0.f, 0.f, 0.f };
        context_->OMSetRenderTargets(1, &renderTarget_, nullptr);
        context_->ClearRenderTargetView(renderTarget_, clear);

        D3D11_VIEWPORT vp{};
        vp.Width = static_cast<float>(width_);
        vp.Height = static_cast<float>(height_);
        vp.MaxDepth = 1.f;
        context_->RSSetViewports(1, &vp);

        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        swapchain_->Present(0, 0);
    }

    void pumpMessages()
    {
        MSG msg{};
        while (PeekMessageW(&msg, hwnd_, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    // Controls whether the mouse passes through to the game.
    void setInteractive(bool interactive)
    {
        if (!hwnd_) return;
        LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        if (interactive)
            style &= ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
        else
            style |= static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, style);
        interactive_ = interactive;
    }

    bool interactive() const { return interactive_; }

private:
    static BOOL CALLBACK enumProc(HWND hwnd, LPARAM param)
    {
        auto* ctx = reinterpret_cast<EnumCtx*>(param);
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid != ctx->pid || !IsWindowVisible(hwnd)) return TRUE;

        wchar_t cls[256]{};
        GetClassNameW(hwnd, cls, 256);
        if (wcsstr(cls, L"Unity") == nullptr) return TRUE;

        RECT r{};
        GetClientRect(hwnd, &r);
        if (r.right - r.left < 320 || r.bottom - r.top < 240) return TRUE;

        ctx->found = hwnd;
        return FALSE;
    }

    static HWND findGameWindow(DWORD pid)
    {
        EnumCtx ctx{};
        ctx.pid = pid;
        EnumWindows(&Overlay::enumProc, reinterpret_cast<LPARAM>(&ctx));
        return ctx.found;
    }

    bool createDevice()
    {
        UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        const D3D_FEATURE_LEVEL levels[]{ D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1 };
        HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
            levels, 2, D3D11_SDK_VERSION, &device_, nullptr, &context_);
        if (FAILED(hr)) {
            std::printf("[overlay] D3D11CreateDevice 0x%08lX\n", static_cast<unsigned long>(hr));
            return false;
        }

        IDXGIDevice* dxgiDevice = nullptr;
        if (FAILED(device_->QueryInterface(IID_PPV_ARGS(&dxgiDevice)))) return false;
        IDXGIAdapter* adapter = nullptr;
        dxgiDevice->GetAdapter(&adapter);
        dxgiDevice->Release();
        if (!adapter) return false;

        IDXGIFactory2* factory = nullptr;
        if (FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) {
            adapter->Release();
            return false;
        }
        adapter->Release();

        RECT client{};
        GetClientRect(target_, &client);
        width_ = client.right - client.left;
        height_ = client.bottom - client.top;

        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width = static_cast<UINT>(width_);
        desc.Height = static_cast<UINT>(height_);
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

        hr = factory->CreateSwapChainForHwnd(device_, hwnd_, &desc, nullptr, nullptr, &swapchain_);
        factory->Release();
        if (FAILED(hr)) {
            std::printf("[overlay] CreateSwapChainForHwnd 0x%08lX\n", static_cast<unsigned long>(hr));
            return false;
        }
        return true;
    }

    void fitToGame()
    {
        if (!target_ || !hwnd_) return;
        RECT client{};
        GetClientRect(target_, &client);
        POINT origin{ client.left, client.top };
        ClientToScreen(target_, &origin);

        const int w = client.right - client.left;
        const int h = client.bottom - client.top;
        if (w <= 0 || h <= 0) return;

        SetWindowPos(hwnd_, HWND_TOPMOST, origin.x, origin.y, w, h,
            SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (w != width_ || h != height_) {
            width_ = w;
            height_ = h;
            resize_(true);
        }
    }

    void ensureTarget(int w, int h)
    {
        if (w <= 0 || h <= 0) return;
        if (!renderTarget_ && swapchain_) resize_(false);
        if (renderTarget_ && w == renderedW_ && h == renderedH_) return;
        resize_(false);
    }

    void resize_(bool releaseBuffers)
    {
        releaseTarget();
        if (!swapchain_) return;
        if (releaseBuffers) {
            swapchain_->ResizeBuffers(0, static_cast<UINT>(width_), static_cast<UINT>(height_),
                DXGI_FORMAT_UNKNOWN, 0);
        }
        ID3D11Texture2D* back = nullptr;
        if (FAILED(swapchain_->GetBuffer(0, IID_PPV_ARGS(&back)))) return;
        device_->CreateRenderTargetView(back, nullptr, &renderTarget_);
        back->Release();
        renderedW_ = width_;
        renderedH_ = height_;
    }

    void releaseTarget()
    {
        if (renderTarget_) { renderTarget_->Release(); renderTarget_ = nullptr; }
        renderedW_ = 0;
        renderedH_ = 0;
    }

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        if (ImGui::GetCurrentContext() != nullptr) {
            if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return 1;
        }
        switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    struct EnumCtx {
        DWORD pid = 0;
        HWND found = nullptr;
    };

    HWND hwnd_ = nullptr;
    HWND target_ = nullptr;
    DWORD targetPid_ = 0;
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    IDXGISwapChain1* swapchain_ = nullptr;
    ID3D11RenderTargetView* renderTarget_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    int renderedW_ = 0;
    int renderedH_ = 0;
    bool interactive_ = false;
    bool imguiReady_ = false;
};

} // namespace wraith
