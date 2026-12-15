#include "D3D11Application.h"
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
        DXMouse::ProcessMessage(msg, wParam, lParam);
        DXKeyboard::ProcessMessage(msg, wParam, lParam);
        break;

    case WM_KEYUP:
    case WM_KEYDOWN:
    case WM_SYSKEYUP:
    case WM_SYSKEYDOWN:
        DXKeyboard::ProcessMessage(msg, wParam, lParam);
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
        DXMouse::ProcessMessage(msg, wParam, lParam);
        break;
    }

    return DefWindowProc(hWnd, msg, wParam, lParam);
}

D3D11Application::D3D11Application(const TCHAR* title, int width, int height)
    : Title(title), Width(width), Height(height) { }

D3D11Application::~D3D11Application()
{
    if (Context)
        Context->ClearState();
}

bool D3D11Application::Init()
{
    bool ret = InitWindow() && InitDirect3D();
    InitScene();
    return ret;
}

int D3D11Application::Run()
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
            auto state = Keyboard->GetState();
            Tracker->Update(state);
            Timer.Tick();

            UpdateScene();
            DrawScene();
        }
    }

    return (int)msg.wParam;
}

void D3D11Application::InitScene() { }
void D3D11Application::UpdateScene() { }
void D3D11Application::DrawScene() { }

bool D3D11Application::InitWindow()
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
    RECT rect = { 0, 0, Width, Height };
    AdjustWindowRect(&rect, flags, false);

    int w = rect.right - rect.left;
    int h = rect.bottom - rect.top;

    hWnd = CreateWindow(wc.lpszClassName, Title, flags,
        (GetSystemMetrics(SM_CXSCREEN) - w)/2,
        (GetSystemMetrics(SM_CYSCREEN) - h)/2,
        w, h, 0, 0, wc.hInstance, this);

    if (!hWnd)
        return false;

    ShowWindow(hWnd, SW_SHOW);
    UpdateWindow(hWnd);

    return true;
}

bool D3D11Application::InitDirect3D()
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
                D3D11_SDK_VERSION, &Device, nullptr, &Context);

            if (SUCCEEDED(hr))
                break;
        }

        if (SUCCEEDED(hr))
            break;
    }

    if (FAILED(hr))
        return false;

    Device->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, 4, &MsaaQuality);
    assert(MsaaQuality > 0);

    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> dxgiAdapter;
    ComPtr<IDXGIFactory1> dxgiFactory1; // dx11.0 => dxgi 1.1
    ComPtr<IDXGIFactory2> dxgiFactory2; // dx11.1 => dxgi 1.2

    Device.As(&dxgiDevice);
    dxgiDevice->GetAdapter(&dxgiAdapter);
    dxgiAdapter->GetParent(IID_PPV_ARGS(&dxgiFactory1));

    dxgiFactory1.As(&dxgiFactory2);
    if (dxgiFactory2)
    {
        DXGI_SWAP_CHAIN_DESC1 swapchainDesc = { };

        swapchainDesc.Width = Width;
        swapchainDesc.Height = Height;
        swapchainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

        if (EnableMsaa)
        {
            swapchainDesc.SampleDesc.Count = 4;
            swapchainDesc.SampleDesc.Quality = MsaaQuality - 1;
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
        dxgiFactory2->CreateSwapChainForHwnd(Device.Get(), hWnd, &swapchainDesc, &fullscreenDesc, nullptr, &swapchain1);
        swapchain1.As(&Swapchain);
    }
    else
    {
        DXGI_SWAP_CHAIN_DESC swapchainDesc = { };

        swapchainDesc.BufferDesc.Width = Width;
        swapchainDesc.BufferDesc.Height = Height;
        swapchainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

        swapchainDesc.BufferDesc.RefreshRate.Numerator = 60;
        swapchainDesc.BufferDesc.RefreshRate.Denominator = 1;
        swapchainDesc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
        swapchainDesc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;

        if (EnableMsaa)
        {
            swapchainDesc.SampleDesc.Count = 4;
            swapchainDesc.SampleDesc.Quality = MsaaQuality - 1;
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

        swapchainDesc.OutputWindow = hWnd;
        swapchainDesc.Windowed = TRUE;

        dxgiFactory1->CreateSwapChain(Device.Get(), &swapchainDesc, &Swapchain);
    }

    // Disable Alt+Enter toggle fullscreen.
    dxgiFactory1->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);

    Resize();

    Keyboard = make_unique<DXKeyboard>();
    Tracker = make_unique<DXTracker>();
    Mouse = make_unique<DXMouse>();
    Mouse->SetWindow(hWnd);

    return true;
}

void D3D11Application::Resize()
{
    assert(Context);
    assert(Device);
    assert(Swapchain);

    RenderTargetView.Reset();
    DepthStencilView.Reset();

    ComPtr<ID3D11Texture2D> backBuffer;
    Swapchain->ResizeBuffers(1, Width, Height, DXGI_FORMAT_R8G8B8A8_UNORM, 0);
    Swapchain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    Device->CreateRenderTargetView(backBuffer.Get(), nullptr, &RenderTargetView);

    D3D11_TEXTURE2D_DESC depthStencilDesc;

    depthStencilDesc.Width = Width;
    depthStencilDesc.Height = Height;
    depthStencilDesc.MipLevels = 1;
    depthStencilDesc.ArraySize = 1;
    depthStencilDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;

    if (EnableMsaa)
    {
        depthStencilDesc.SampleDesc.Count = 4;
        depthStencilDesc.SampleDesc.Quality = MsaaQuality - 1;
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
    Device->CreateTexture2D(&depthStencilDesc, nullptr, &depthStencilBuffer);
    Device->CreateDepthStencilView(depthStencilBuffer.Get(), nullptr, &DepthStencilView);

    // ComPtr::operator& => reference_count--, equivalent to ComPtr::ReleaseAndGetAddressOf
    Context->OMSetRenderTargets(1, RenderTargetView.GetAddressOf(), DepthStencilView.Get());

    Viewport.TopLeftX = 0;
    Viewport.TopLeftY = 0;
    Viewport.Width = float(Width);
    Viewport.Height = float(Height);
    Viewport.MinDepth = 0.0f;
    Viewport.MaxDepth = 1.0f;

    Context->RSSetViewports(1, &Viewport);
}
