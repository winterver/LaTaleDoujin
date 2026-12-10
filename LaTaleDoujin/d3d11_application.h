#pragma once
#include <Windows.h>
#include <d3d11_1.h>
#include "utility.h"
#include "sys_timer.h"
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

	PROPERTY(timer, &timer_)
    PROPERTY(device, device_.Get())
    PROPERTY(context, context_.Get())
    PROPERTY(swapchain, swapchain_.Get())
    PROPERTY(renderTargetView, renderTargetView_.Get())
    PROPERTY(depthStencilView, depthStencilView_.Get())

protected:
    virtual void initScene();
    virtual void updateScene();
    virtual void drawScene();

private:
    bool initWindow();
    bool initDirect3d();
    void handleResize();

protected:
    const TCHAR* title_;
    int width_;
    int height_;

    HWND hWnd_ = nullptr;
    UINT msaaQuality_ = 0;
    bool enableMsaa_ = true;

    SysTimer timer_;

    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain> swapchain_;

    ComPtr<ID3D11RenderTargetView> renderTargetView_;
    ComPtr<ID3D11DepthStencilView> depthStencilView_;
    D3D11_VIEWPORT viewport_ = { };

    unique_ptr<Keyboard> keyboard_;
    unique_ptr<Tracker> tracker_;
    unique_ptr<Mouse> mouse_;
};

