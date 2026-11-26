#pragma once
#include <Windows.h>
#include <d3d11_1.h>
#include "utility.h"
#include "sys_timer.h"
#include <Keyboard.h>
#include <Mouse.h>

class d3d11_application
{
    using Keyboard = DirectX::Keyboard;
    using Mouse = DirectX::Mouse;
    using Key = Keyboard::Keys;
    using Tracker = Keyboard::KeyboardStateTracker;

public:
    d3d11_application(const TCHAR* title, int width, int height);
    ~d3d11_application();

    bool init();
    int run();

    bool is_key_down(Key key);
    bool is_key_hit(Key key);

	PROPERTY(timer, &timer_)
    PROPERTY(device, device_.Get())
    PROPERTY(context, context_.Get())
    PROPERTY(swapchain, swapchain_.Get())
    PROPERTY(render_target_view, render_target_view_.Get())
    PROPERTY(depth_stencil_view, depth_stencil_view_.Get())

protected:
    virtual void init_scene();
    virtual void update_scene();
    virtual void draw_scene();

private:
    bool init_window();
    bool init_direct3d();
    void on_resize();

protected:
    const TCHAR* title_;
    int width_;
    int height_;

    HWND hwnd_ = nullptr;
    UINT msaa_quality_ = 0;
    bool enable_msaa_ = true;

    sys_timer timer_;

    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain> swapchain_;

    ComPtr<ID3D11RenderTargetView> render_target_view_;
    ComPtr<ID3D11DepthStencilView> depth_stencil_view_;
    D3D11_VIEWPORT viewport_ = { };

    unique_ptr<Keyboard> keyboard_;
    unique_ptr<Tracker> tracker_;
    unique_ptr<Mouse> mouse_;
};

