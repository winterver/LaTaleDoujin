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

private:
    bool initWindow();
    bool initDirect3D();
    void resize();

protected:
    virtual void initScene();
    virtual void updateScene();
    virtual void drawScene();

protected:
    const TCHAR* title;
    int width;
    int height;

    HWND hWnd = nullptr;
    UINT msaaQuality = 0;
    bool enableMsaa = true;

    SysTimer timer;

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain> swapchain;

    ComPtr<ID3D11RenderTargetView> renderTargetView;
    ComPtr<ID3D11DepthStencilView> depthStencilView;
    D3D11_VIEWPORT viewport = { };

    unique_ptr<Keyboard> keyboard;
    unique_ptr<Tracker> tracker;
    unique_ptr<Mouse> mouse;
};

