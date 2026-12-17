#pragma once
#include "framework.h"
#include "SysTimer.h"

class D3D11Application
{
public:
    D3D11Application(const TCHAR* title, int width, int height);
    ~D3D11Application();

    bool Init();
    int Run();

private:
    bool InitWindow();
    bool InitDirect3D();
    void OnResize();

protected:
    virtual void InitScene();
    virtual void UpdateScene();
    virtual void DrawScene();

protected:
    const TCHAR* Title;
    int Width;
    int Height;

    HWND hWnd = nullptr;
    UINT MsaaQuality = 0;
    bool EnableMsaa = true;

    SysTimer Timer;

    ComPtr<ID3D11Device> Device;
    ComPtr<ID3D11DeviceContext> Context;
    ComPtr<IDXGISwapChain> Swapchain;

    ComPtr<ID3D11RenderTargetView> RenderTargetView;
    ComPtr<ID3D11DepthStencilView> DepthStencilView;
    D3D11_VIEWPORT Viewport = { };

    std::unique_ptr<DXKeyboard> Keyboard;
    std::unique_ptr<DXTracker> Tracker;
    std::unique_ptr<DXMouse> Mouse;
};
