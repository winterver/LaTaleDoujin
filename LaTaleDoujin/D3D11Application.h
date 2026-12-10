#pragma once
#include <Windows.h>
#include <d3d11_1.h>
#include "utility.h"
#include "SysTimer.h"
#include <Keyboard.h>
#include <Mouse.h>

class D3D11Application
{
    using Keyboard = DirectX::Keyboard;
    using Mouse = DirectX::Mouse;
    using Key = Keyboard::Keys;
    using Tracker = Keyboard::KeyboardStateTracker;

public:
    D3D11Application(const TCHAR* title, int width, int height);
    ~D3D11Application();

    bool init();
    int run();

    bool keyDown(Key key);
    bool keyHit(Key key);

	PROPERTY(timer, &m_timer)
    PROPERTY(device, m_device.Get())
    PROPERTY(context, m_context.Get())
    PROPERTY(swapchain, m_swapchain.Get())
    PROPERTY(renderTargetView, m_renderTargetView.Get())
    PROPERTY(depthStencilView, m_depthStencilView.Get())

protected:
    virtual void initScene();
    virtual void updateScene();
    virtual void drawScene();

private:
    bool initWindow();
    bool initDirect3d();
    void handleResize();

protected:
    const TCHAR* m_title;
    int m_width;
    int m_height;

    HWND m_hwnd = nullptr;
    UINT m_msaaQuality = 0;
    bool m_enableMsaa = true;

    SysTimer m_timer;

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<IDXGISwapChain> m_swapchain;

    ComPtr<ID3D11RenderTargetView> m_renderTargetView;
    ComPtr<ID3D11DepthStencilView> m_depthStencilView;
    D3D11_VIEWPORT m_viewport = { };

    unique_ptr<Keyboard> m_keyboard;
    unique_ptr<Tracker> m_tracker;
    unique_ptr<Mouse> m_mouse;
};

