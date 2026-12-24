#pragma once

#include <windows.h>
#include <d3d11.h>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include "app.hpp"
#include "hud.hpp"
#include "theme.hpp"

#include <cstdio>
#include <cstring>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

// Declared in imgui_impl_win32.h only inside an '#if 0' block, so forward it here.
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace wraith {

// Layered, click-through overlay pinned to the game client area.
//
// D3D11 renders into an offscreen target, the pixels are read back into a DIB
// section and UpdateLayeredWindow composites it with per-pixel alpha. A DXGI
// swap chain cannot be used here: DXGI refuses one on a layered window, and the
// DWM-glass alternative drops the alpha channel on this desktop.
class Overlay {
public:
    Overlay() = default;
    ~Overlay() { shutdown(); }
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;

    bool init(DWORD pid, bool capturable = false, bool solid = false)
    {
        solid_ = solid;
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

        // WS_EX_LAYERED is required for UpdateLayeredWindow; it is what DXGI
        // cannot work with, which is why there is no swap chain here.
        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            wc.lpszClassName, L"", WS_POPUP,
            0, 0, client.right - client.left, client.bottom - client.top,
            nullptr, nullptr, wc.hInstance, this);
        if (!hwnd_) {
            std::printf("[overlay] CreateWindowEx failed %lu\n", GetLastError());
            return false;
        }

        // 1.65.0: raw mouse input for mouse blend. RIDEV_INPUTSINK delivers
        // the mouse to this window even while the game has the focus.
        {
            RAWINPUTDEVICE rid{};
            rid.usUsagePage = 0x01;
            rid.usUsage = 0x02;
            rid.dwFlags = RIDEV_INPUTSINK;
            rid.hwndTarget = hwnd_;
            if (!RegisterRawInputDevices(&rid, 1, sizeof(rid)))
                std::printf("[overlay] RegisterRawInputDevices failed %lu\n", GetLastError());
        }

        if (!createDevice()) return false;

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ImGui::StyleColorsDark();
        theme::applyStyle();
        theme::loadFonts();
        ImGui_ImplWin32_Init(hwnd_);
        ImGui_ImplDX11_Init(device_, context_);

        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        UpdateWindow(hwnd_);
        visible_ = true;

        // Keeps the overlay out of screenshots, recordings and stream captures.
        // --capturable turns it off so the overlay can be diagnosed on screen.
        capturable_ = capturable;
        captureSafe_ = !capturable;
        if (!capturable && !SetWindowDisplayAffinity(hwnd_,
                static_cast<DWORD>(displayAffinityValue(true))))
            SetWindowDisplayAffinity(hwnd_, WDA_MONITOR);

        imguiReady_ = true;
        if (!resizeSurface(width_ = client.right - client.left, height_ = client.bottom - client.top))
            return false;

        RECT placed{};
        GetWindowRect(hwnd_, &placed);
        std::printf("[overlay] placed %ld,%ld %ldx%ld visible %d\n",
            placed.left, placed.top, placed.right - placed.left, placed.bottom - placed.top,
            IsWindowVisible(hwnd_) ? 1 : 0);
        return true;
    }

    // A plain desktop window for --preview. It renders the menu without a
    // game process, which is what lets a Windows runner capture the UI.
    bool initPreview(bool capturable = false)
    {
        target_ = nullptr;
        targetPid_ = 0;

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

        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            wc.lpszClassName, L"combat wraith preview", WS_POPUP,
            80, 80, 720, 680, nullptr, nullptr, wc.hInstance, this);
        if (!hwnd_) {
            std::printf("[overlay] CreateWindowEx failed %lu\n", GetLastError());
            return false;
        }

        if (!createDevice()) return false;
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ImGui::StyleColorsDark();
        theme::applyStyle();
        theme::loadFonts();
        ImGui_ImplWin32_Init(hwnd_);
        ImGui_ImplDX11_Init(device_, context_);

        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        UpdateWindow(hwnd_);
        visible_ = true;
        capturable_ = capturable;
        captureSafe_ = !capturable;
        if (!capturable) SetWindowDisplayAffinity(hwnd_,
            static_cast<DWORD>(displayAffinityValue(true)));

        imguiReady_ = true;
        width_ = 720;
        height_ = 680;
        if (!resizeSurface(width_, height_)) return false;
        std::printf("[overlay] preview %dx%d visible %d\n", width_, height_,
            IsWindowVisible(hwnd_) ? 1 : 0);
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
        releaseSurface();
        if (context_) { context_->Release(); context_ = nullptr; }
        if (device_) { device_->Release(); device_ = nullptr; }
        if (hwnd_ && IsWindow(hwnd_)) DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }

    bool running() const { return hwnd_ && IsWindow(hwnd_) && (!target_ || IsWindow(target_)); }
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
        if (width_ <= 0 || height_ <= 0) return false;
        if (!renderTarget_ || width_ != surfaceW_ || height_ != surfaceH_) {
            if (!resizeSurface(width_, height_)) return false;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        // The theme row writes the setting mid-run; the ImGui colours refresh on
        // the next frame instead of at the next start.
        static bool appliedDark = app::gSet.dark.load();
        if (appliedDark != app::gSet.dark.load()) {
            appliedDark = app::gSet.dark.load();
            theme::applyStyle();
        }
        ImGui::NewFrame();
        return true;
    }

    void endFrame()
    {
        if (!context_ || !renderTarget_ || !staging_ || !dibBits_) return;
        ImGui::Render();

        const float clear[4]{ solid_ ? 0.15f : 0.f, solid_ ? 0.05f : 0.f,
            solid_ ? 0.25f : 0.f, solid_ ? 1.f : 0.f };
        context_->OMSetRenderTargets(1, &renderTarget_, nullptr);
        context_->ClearRenderTargetView(renderTarget_, clear);

        D3D11_VIEWPORT vp{};
        vp.Width = static_cast<float>(width_);
        vp.Height = static_cast<float>(height_);
        vp.MaxDepth = 1.f;
        context_->RSSetViewports(1, &vp);
        context_->OMSetBlendState(nullptr, nullptr, 0xffffffff);

        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        context_->CopyResource(staging_, texture_);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(context_->Map(staging_, 0, D3D11_MAP_READ, 0, &mapped))) {
            const size_t rowBytes = static_cast<size_t>(width_) * 4u;
            for (int y = 0; y < height_; ++y) {
                std::memcpy(static_cast<uint8_t*>(dibBits_) + static_cast<size_t>(y) * rowBytes,
                    static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch,
                    rowBytes);
            }
            context_->Unmap(staging_, 0);
        }

        present();

        // 60 fps is plenty for an ESP and keeps the read-back cost predictable.
        // 1.52.0: the 30 fps option sleeps longer, so a weak machine can keep
        // the overlay on with less work.
        Sleep(1);
        const DWORD interval = static_cast<DWORD>(
            wraith::overlayFrameMs(app::gSet.overlayFps.load()));
        const auto now = GetTickCount64();
        if (lastFrameTick_ && now - lastFrameTick_ < interval) {
            Sleep(static_cast<DWORD>(interval - (now - lastFrameTick_)));
        }
        lastFrameTick_ = GetTickCount64();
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

    // Panic hide: a hidden window draws nothing and stays out of captures.
    // The frame loop keeps running so the panic key can bring it back.
    void setVisible(bool visible)
    {
        if (!hwnd_) return;
        visible_ = visible;
        ShowWindow(hwnd_, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    }

    bool visible() const { return visible_; }

    // 1.54.0: stream proof switch. It changes the window capture affinity
    // while the overlay runs; --capturable keeps the CLI answer and skips it.
    void setCaptureSafe(bool on)
    {
        if (!hwnd_ || capturable_ || captureSafe_ == on) return;
        captureSafe_ = on;
        const DWORD affinity = static_cast<DWORD>(displayAffinityValue(on));
        if (affinity == 0) SetWindowDisplayAffinity(hwnd_, WDA_NONE);
        else if (!SetWindowDisplayAffinity(hwnd_, affinity))
            SetWindowDisplayAffinity(hwnd_, WDA_MONITOR);
    }

    bool captureSafe() const { return captureSafe_; }

private:
    struct EnumCtx {
        DWORD pid = 0;
        HWND found = nullptr;
    };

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
        const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        const D3D_FEATURE_LEVEL levels[]{ D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1 };
        const HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
            levels, 2, D3D11_SDK_VERSION, &device_, nullptr, &context_);
        if (FAILED(hr)) {
            std::printf("[overlay] D3D11CreateDevice 0x%08lX\n", static_cast<unsigned long>(hr));
            return false;
        }
        return true;
    }

    bool resizeSurface(int w, int h)
    {
        if (w <= 0 || h <= 0) return false;
        releaseSurface();

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = static_cast<UINT>(w);
        desc.Height = static_cast<UINT>(h);
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(device_->CreateTexture2D(&desc, nullptr, &texture_))) return false;
        if (FAILED(device_->CreateRenderTargetView(texture_, nullptr, &renderTarget_))) return false;

        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(device_->CreateTexture2D(&desc, nullptr, &staging_))) return false;

        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h; // top-down: matches the D3D row order
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        dib_ = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &dibBits_, nullptr, 0);
        if (!dib_) return false;

        surfaceW_ = w;
        surfaceH_ = h;
        return true;
    }

    void releaseSurface()
    {
        if (renderTarget_) { renderTarget_->Release(); renderTarget_ = nullptr; }
        if (staging_) { staging_->Release(); staging_ = nullptr; }
        if (texture_) { texture_->Release(); texture_ = nullptr; }
        if (dib_) { DeleteObject(dib_); dib_ = nullptr; dibBits_ = nullptr; }
        surfaceW_ = 0;
        surfaceH_ = 0;
    }

    void present()
    {
        if (!hwnd_ || !dib_ || !dibBits_) return;

        // A preview has no game window: keep the overlay where it was created
        // instead of asking GetClientRect(nullptr) and moving it to 0,0.
        POINT origin{ 0, 0 };
        if (target_) {
            RECT client{};
            GetClientRect(target_, &client);
            origin = POINT{ client.left, client.top };
            ClientToScreen(target_, &origin);
        } else {
            RECT window{};
            GetWindowRect(hwnd_, &window);
            origin = POINT{ window.left, window.top };
        }

        const HDC screen = GetDC(nullptr);
        const HDC memory = CreateCompatibleDC(screen);
        const HGDIOBJ previous = SelectObject(memory, dib_);

        POINT destination{ origin.x, origin.y };
        SIZE size{ width_, height_ };
        POINT source{ 0, 0 };
        BLENDFUNCTION blend{};
        blend.BlendOp = AC_SRC_OVER;
        blend.SourceConstantAlpha = 255;
        blend.AlphaFormat = AC_SRC_ALPHA;
        if (!UpdateLayeredWindow(hwnd_, screen, &destination, &size, memory, &source, 0, &blend,
                ULW_ALPHA)
            && !layerReported_) {
            layerReported_ = true;
            std::printf("[overlay] UpdateLayeredWindow failed %lu\n", GetLastError());
        }

        SelectObject(memory, previous);
        DeleteDC(memory);
        ReleaseDC(nullptr, screen);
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

        if (w != width_ || h != height_) {
            width_ = w;
            height_ = h;
        }
        // UpdateLayeredWindow positions the surface; this only keeps the window
        // topmost and the right size for hit-testing when the menu is open.
        // A hidden window (panic hide) must stay hidden, so SWP_SHOWWINDOW is
        // only passed while it is visible.
        SetWindowPos(hwnd_, HWND_TOPMOST, origin.x, origin.y, w, h,
            SWP_NOACTIVATE | (visible_ ? SWP_SHOWWINDOW : 0));
    }

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        // 1.65.0: raw mouse movement for mouse blend. The counters only grow;
        // the aim loop subtracts the steps it sent.
        if (msg == WM_INPUT) {
            RAWINPUT raw{};
            UINT size = sizeof(raw);
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &raw, &size,
                    sizeof(RAWINPUTHEADER)) != static_cast<UINT>(-1)
                && raw.header.dwType == RIM_TYPEMOUSE
                && (raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0) {
                app::gRawMouseDx.fetch_add(raw.data.mouse.lLastX);
                app::gRawMouseDy.fetch_add(raw.data.mouse.lLastY);
            }
            return 0;
        }
        if (ImGui::GetCurrentContext() != nullptr) {
            if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return 1;
        }
        if (msg == WM_DESTROY) {
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    HWND hwnd_ = nullptr;
    HWND target_ = nullptr;
    DWORD targetPid_ = 0;
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    ID3D11Texture2D* texture_ = nullptr;
    ID3D11Texture2D* staging_ = nullptr;
    ID3D11RenderTargetView* renderTarget_ = nullptr;
    HBITMAP dib_ = nullptr;
    void* dibBits_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    int surfaceW_ = 0;
    int surfaceH_ = 0;
    bool interactive_ = false;
    bool visible_ = false;
    bool imguiReady_ = false;
    bool solid_ = false;
    bool capturable_ = false;
    bool captureSafe_ = false;
    bool layerReported_ = false;
    ULONGLONG lastFrameTick_ = 0;
};

} // namespace wraith
