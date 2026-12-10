#include "d3d11_application.h"
#include <cassert>

using namespace DirectX;

static LRESULT WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

        // The WM_MENUCHAR message is sent when a menu is active and the user presses 
        // a key that does not correspond to any mnemonic or accelerator key. 
    case WM_MENUCHAR:
        // Make it never beep
        return MAKELRESULT(0, MNC_CLOSE);

    case WM_ACTIVATE:
    case WM_ACTIVATEAPP:
        Mouse::ProcessMessage(msg, wParam, lParam);
        Keyboard::ProcessMessage(msg, wParam, lParam);
        break;

    case WM_KEYUP:
    case WM_KEYDOWN:
    case WM_SYSKEYUP:
    case WM_SYSKEYDOWN:
        Keyboard::ProcessMessage(msg, wParam, lParam);
        break;

    case WM_INPUT:
    case WM_MOUSEMOVE:
    case WM_MOUSEHOVER:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_MOUSEWHEEL:
    case WM_XBUTTONDOWN:
    case WM_XBUTTONUP:
        Mouse::ProcessMessage(msg, wParam, lParam);
        break;
    }

    return DefWindowProc(hWnd, msg, wParam, lParam);
}

D3D11Application::D3D11Application(const TCHAR* title, int width, int height)
    : title_(title), width_(width), height_(height)
{ }

D3D11Application::~D3D11Application()
{
    if (context_)
        context_->ClearState();
}

bool D3D11Application::init()
{
    bool ret = initWindow() && initDirect3d();
    initScene();
    return ret;
}

int D3D11Application::run()
{
    MSG msg = { };

    while (msg.message != WM_QUIT)
    {
        if (PeekMessage(&msg, 0, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        else {
            auto state = keyboard_->GetState();
            tracker_->Update(state);
            timer_.tick();

            updateScene();
            drawScene();
        }
    }

    return (int)msg.wParam;
}

void D3D11Application::initScene() { }
void D3D11Application::updateScene() { }
void D3D11Application::drawScene() { }

bool D3D11Application::keyDown(Key key)
{
    return keyboard_->GetState().IsKeyDown(key);
}

bool D3D11Application::keyHit(Key key)
{
    return tracker_->IsKeyPressed(key);
}

bool D3D11Application::initWindow()
{
    WNDCLASS wc = { };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = L"D3D11Application";
    wc.lpfnWndProc = WndProc;

    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);

    if (!RegisterClass(&wc))
        return false;

    DWORD flags = WS_OVERLAPPEDWINDOW & ~(WS_SIZEBOX | WS_MAXIMIZEBOX);
    RECT rect = { 0, 0, width_, height_ };
    AdjustWindowRect(&rect, flags, false);

    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;

    hWnd_ = CreateWindow(wc.lpszClassName, title_, flags,
        (GetSystemMetrics(SM_CXSCREEN) - width)/2,
        (GetSystemMetrics(SM_CYSCREEN) - height)/2,
        width, height, 0, 0, wc.hInstance, this);

    if (!hWnd_)
        return false;

    ShowWindow(hWnd_, SW_SHOW);
    UpdateWindow(hWnd_);

    return true;
}

bool D3D11Application::initDirect3d()
{
    HRESULT hr;
    UINT createDeviceFlags = 0;

#if defined(_DEBUG)  
    createDeviceFlags = D3D11_CREATE_DEVICE_DEBUG;
#endif

    D3D_DRIVER_TYPE driverTypes[] =
    {
        D3D_DRIVER_TYPE_HARDWARE,
        D3D_DRIVER_TYPE_WARP,
        D3D_DRIVER_TYPE_REFERENCE,
    };
    UINT numDriverTypes = ARRAYSIZE(driverTypes);

    D3D_FEATURE_LEVEL featureLevels[] =
    {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
    };
    UINT numFeatureLevels = ARRAYSIZE(featureLevels);

    for (UINT driverTypeIndex = 0; driverTypeIndex < numDriverTypes; driverTypeIndex++)
    {
        D3D_DRIVER_TYPE driverType = driverTypes[driverTypeIndex];

        for (UINT featureLevelIndex = 0; featureLevelIndex < numFeatureLevels; featureLevelIndex++)
        {
            hr = D3D11CreateDevice(nullptr, driverType, nullptr, createDeviceFlags,
                featureLevels + featureLevelIndex, numFeatureLevels - featureLevelIndex,
                D3D11_SDK_VERSION, &device_, nullptr, &context_);

            if (SUCCEEDED(hr))
                break;
        }

        if (SUCCEEDED(hr))
            break;
    }

    if (FAILED(hr))
        return false;

    device_->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, 4, &msaaQuality_);
    assert(msaaQuality_ > 0);

    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> dxgiAdapter;
    ComPtr<IDXGIFactory1> dxgiFactory1; // dx11.0 => dxgi 1.1
    ComPtr<IDXGIFactory2> dxgiFactory2; // dx11.1 => dxgi 1.2

    device_.As(&dxgiDevice);
    dxgiDevice->GetAdapter(&dxgiAdapter);
    dxgiAdapter->GetParent(IID_PPV_ARGS(&dxgiFactory1));

    dxgiFactory1.As(&dxgiFactory2);
    if (dxgiFactory2)
    {
        DXGI_SWAP_CHAIN_DESC1 swapchainDesc = { };

        swapchainDesc.Width = width_;
        swapchainDesc.Height = height_;
        swapchainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

        if (enableMsaa_)
        {
            swapchainDesc.SampleDesc.Count = 4;
            swapchainDesc.SampleDesc.Quality = msaaQuality_ - 1;
        }
        else
        {
            swapchainDesc.SampleDesc.Count = 1;
            swapchainDesc.SampleDesc.Quality = 0;
        }

        swapchainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swapchainDesc.BufferCount = 1;
        swapchainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        swapchainDesc.Flags = 0;

        DXGI_SWAP_CHAIN_FULLSCREEN_DESC fullscreenDesc;

        fullscreenDesc.RefreshRate.Numerator = 60;
        fullscreenDesc.RefreshRate.Denominator = 1;
        fullscreenDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
        fullscreenDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
        fullscreenDesc.Windowed = TRUE;

        ComPtr<IDXGISwapChain1> swapchain1;
        dxgiFactory2->CreateSwapChainForHwnd(device_.Get(), hWnd_, &swapchainDesc, &fullscreenDesc, nullptr, &swapchain1);
        swapchain1.As(&swapchain_);
    }
    else
    {
        DXGI_SWAP_CHAIN_DESC swapchainDesc = { };

        swapchainDesc.BufferDesc.Width = width_;
        swapchainDesc.BufferDesc.Height = height_;
        swapchainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

        swapchainDesc.BufferDesc.RefreshRate.Numerator = 60;
        swapchainDesc.BufferDesc.RefreshRate.Denominator = 1;
        swapchainDesc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
        swapchainDesc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;

        if (enableMsaa_)
        {
            swapchainDesc.SampleDesc.Count = 4;
            swapchainDesc.SampleDesc.Quality = msaaQuality_ - 1;
        }
        else
        {
            swapchainDesc.SampleDesc.Count = 1;
            swapchainDesc.SampleDesc.Quality = 0;
        }

        swapchainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swapchainDesc.BufferCount = 1;
        swapchainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        swapchainDesc.Flags = 0;

        swapchainDesc.OutputWindow = hWnd_;
        swapchainDesc.Windowed = TRUE;

        dxgiFactory1->CreateSwapChain(device_.Get(), &swapchainDesc, &swapchain_);
    }

    // Disable Alt+Enter toggle fullscreen.
    dxgiFactory1->MakeWindowAssociation(hWnd_, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);

    handleResize();

    keyboard_ = make_unique<Keyboard>();
    tracker_ = make_unique<Tracker>();
    mouse_ = make_unique<Mouse>();
    mouse_->SetWindow(hWnd_);

    return true;
}

void D3D11Application::handleResize()
{
    assert(context_);
    assert(device_);
    assert(swapchain_);

    renderTargetView_.Reset();
    depthStencilView_.Reset();

    ComPtr<ID3D11Texture2D> backBuffer;
    swapchain_->ResizeBuffers(1, width_, height_, DXGI_FORMAT_R8G8B8A8_UNORM, 0);
    swapchain_->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    device_->CreateRenderTargetView(backBuffer.Get(), nullptr, &renderTargetView_);

    D3D11_TEXTURE2D_DESC depthStencilDesc;

    depthStencilDesc.Width = width_;
    depthStencilDesc.Height = height_;
    depthStencilDesc.MipLevels = 1;
    depthStencilDesc.ArraySize = 1;
    depthStencilDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;

    if (enableMsaa_)
    {
        depthStencilDesc.SampleDesc.Count = 4;
        depthStencilDesc.SampleDesc.Quality = msaaQuality_ - 1;
    }
    else
    {
        depthStencilDesc.SampleDesc.Count = 1;
        depthStencilDesc.SampleDesc.Quality = 0;
    }

    depthStencilDesc.Usage = D3D11_USAGE_DEFAULT;
    depthStencilDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    depthStencilDesc.CPUAccessFlags = 0;
    depthStencilDesc.MiscFlags = 0;

    ComPtr<ID3D11Texture2D> depthStencilBuffer;
    device_->CreateTexture2D(&depthStencilDesc, nullptr, &depthStencilBuffer);
    device_->CreateDepthStencilView(depthStencilBuffer.Get(), nullptr, &depthStencilView_);

    // ComPtr::operator& => reference_count--, equivalent to ComPtr::ReleaseAndGetAddressOf
    context_->OMSetRenderTargets(1, renderTargetView_.GetAddressOf(), depthStencilView_.Get());

    viewport_.TopLeftX = 0;
    viewport_.TopLeftY = 0;
    viewport_.Width = static_cast<float>(width_);
    viewport_.Height = static_cast<float>(height_);
    viewport_.MinDepth = 0.0f;
    viewport_.MaxDepth = 1.0f;

    context_->RSSetViewports(1, &viewport_);
}
