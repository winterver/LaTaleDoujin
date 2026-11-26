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

d3d11_application::d3d11_application(const TCHAR* title, int width, int height)
    : title_(title), width_(width), height_(height)
{ }

d3d11_application::~d3d11_application()
{
    if (context_)
        context_->ClearState();
}

bool d3d11_application::init()
{
    bool ret = init_window() && init_direct3d();
    init_scene();
    return ret;
}

int d3d11_application::run()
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

            update_scene();
            draw_scene();
        }
    }

    return (int)msg.wParam;
}

void d3d11_application::init_scene() { }
void d3d11_application::update_scene() { }
void d3d11_application::draw_scene() { }

bool d3d11_application::is_key_down(Key key)
{
    return keyboard_->GetState().IsKeyDown(key);
}

bool d3d11_application::is_key_hit(Key key)
{
    return tracker_->IsKeyPressed(key);
}

bool d3d11_application::init_window()
{
    WNDCLASS wc = { };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = L"d3d11_application";
    wc.lpfnWndProc = WndProc;

    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);

    if (!RegisterClass(&wc))
        return false;

    RECT rect = { 0, 0, width_, height_ };
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, false);

    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;

    hwnd_ = CreateWindow(L"d3d11_application", title_, WS_OVERLAPPEDWINDOW & ~(WS_SIZEBOX|WS_MAXIMIZEBOX),
        (GetSystemMetrics(SM_CXSCREEN) - width)/2, (GetSystemMetrics(SM_CYSCREEN) - height)/2,
        width, height, 0, 0, wc.hInstance, this);

    if (!hwnd_)
        return false;

    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);

    return true;
}

bool d3d11_application::init_direct3d()
{
    HRESULT hr;
    UINT create_device_flags = 0;

#if defined(_DEBUG)  
    create_device_flags = D3D11_CREATE_DEVICE_DEBUG;
#endif

    D3D_DRIVER_TYPE driver_types[] =
    {
        D3D_DRIVER_TYPE_HARDWARE,
        D3D_DRIVER_TYPE_WARP,
        D3D_DRIVER_TYPE_REFERENCE,
    };
    UINT num_driver_types = ARRAYSIZE(driver_types);

    D3D_FEATURE_LEVEL feature_levels[] =
    {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
    };
    UINT num_feature_levels = ARRAYSIZE(feature_levels);

    for (UINT driver_type_index = 0; driver_type_index < num_driver_types; driver_type_index++)
    {
        D3D_DRIVER_TYPE driver_type = driver_types[driver_type_index];

        for (UINT feature_level_index = 0; feature_level_index < num_feature_levels; feature_level_index++)
        {
            hr = D3D11CreateDevice(nullptr, driver_type, nullptr, create_device_flags,
                feature_levels + feature_level_index, num_feature_levels - feature_level_index,
                D3D11_SDK_VERSION, &device_, nullptr, &context_);

            if (SUCCEEDED(hr))
                break;
        }

        if (SUCCEEDED(hr))
            break;
    }

    if (FAILED(hr))
        return false;

    device_->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, 4, &msaa_quality_);
    assert(msaa_quality_ > 0);

    ComPtr<IDXGIDevice> dxgi_device;
    ComPtr<IDXGIAdapter> dxgi_adapter;
    ComPtr<IDXGIFactory1> dxgi_factory1; // dx11.0 => dxgi 1.1
    ComPtr<IDXGIFactory2> dxgi_factory2; // dx11.1 => dxgi 1.2

    device_.As(&dxgi_device);
    dxgi_device->GetAdapter(&dxgi_adapter);
    dxgi_adapter->GetParent(IID_PPV_ARGS(&dxgi_factory1));

    dxgi_factory1.As(&dxgi_factory2);
    if (dxgi_factory2)
    {
        DXGI_SWAP_CHAIN_DESC1 swapchain_desc = { };

        swapchain_desc.Width = width_;
        swapchain_desc.Height = height_;
        swapchain_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

        if (enable_msaa_)
        {
            swapchain_desc.SampleDesc.Count = 4;
            swapchain_desc.SampleDesc.Quality = msaa_quality_ - 1;
        }
        else
        {
            swapchain_desc.SampleDesc.Count = 1;
            swapchain_desc.SampleDesc.Quality = 0;
        }

        swapchain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swapchain_desc.BufferCount = 1;
        swapchain_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        swapchain_desc.Flags = 0;

        DXGI_SWAP_CHAIN_FULLSCREEN_DESC fullscreen_desc;

        fullscreen_desc.RefreshRate.Numerator = 60;
        fullscreen_desc.RefreshRate.Denominator = 1;
        fullscreen_desc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
        fullscreen_desc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
        fullscreen_desc.Windowed = TRUE;

        ComPtr<IDXGISwapChain1> swapchain1;
        dxgi_factory2->CreateSwapChainForHwnd(device_.Get(), hwnd_, &swapchain_desc, &fullscreen_desc, nullptr, &swapchain1);
        swapchain1.As(&swapchain_);
    }
    else
    {
        DXGI_SWAP_CHAIN_DESC swapchain_desc = { };

        swapchain_desc.BufferDesc.Width = width_;
        swapchain_desc.BufferDesc.Height = height_;
        swapchain_desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

        swapchain_desc.BufferDesc.RefreshRate.Numerator = 60;
        swapchain_desc.BufferDesc.RefreshRate.Denominator = 1;
        swapchain_desc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
        swapchain_desc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;

        if (enable_msaa_)
        {
            swapchain_desc.SampleDesc.Count = 4;
            swapchain_desc.SampleDesc.Quality = msaa_quality_ - 1;
        }
        else
        {
            swapchain_desc.SampleDesc.Count = 1;
            swapchain_desc.SampleDesc.Quality = 0;
        }

        swapchain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swapchain_desc.BufferCount = 1;
        swapchain_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        swapchain_desc.Flags = 0;

        swapchain_desc.OutputWindow = hwnd_;
        swapchain_desc.Windowed = TRUE;

        dxgi_factory1->CreateSwapChain(device_.Get(), &swapchain_desc, &swapchain_);
    }

    // Disable Alt+Enter toggle fullscreen.
    dxgi_factory1->MakeWindowAssociation(hwnd_, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);

    on_resize();

    keyboard_ = make_unique<Keyboard>();
    tracker_ = make_unique<Tracker>();
    mouse_ = make_unique<Mouse>();
    mouse_->SetWindow(hwnd_);

    return true;
}

void d3d11_application::on_resize()
{
    assert(context_);
    assert(device_);
    assert(swapchain_);

    render_target_view_.Reset();
    depth_stencil_view_.Reset();

    ComPtr<ID3D11Texture2D> back_buffer;
    swapchain_->ResizeBuffers(1, width_, height_, DXGI_FORMAT_R8G8B8A8_UNORM, 0);
    swapchain_->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
    device_->CreateRenderTargetView(back_buffer.Get(), nullptr, &render_target_view_);

    D3D11_TEXTURE2D_DESC depth_stencil_desc;

    depth_stencil_desc.Width = width_;
    depth_stencil_desc.Height = height_;
    depth_stencil_desc.MipLevels = 1;
    depth_stencil_desc.ArraySize = 1;
    depth_stencil_desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;

    if (enable_msaa_)
    {
        depth_stencil_desc.SampleDesc.Count = 4;
        depth_stencil_desc.SampleDesc.Quality = msaa_quality_ - 1;
    }
    else
    {
        depth_stencil_desc.SampleDesc.Count = 1;
        depth_stencil_desc.SampleDesc.Quality = 0;
    }

    depth_stencil_desc.Usage = D3D11_USAGE_DEFAULT;
    depth_stencil_desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    depth_stencil_desc.CPUAccessFlags = 0;
    depth_stencil_desc.MiscFlags = 0;

    ComPtr<ID3D11Texture2D> depth_stencil_buffer;
    device_->CreateTexture2D(&depth_stencil_desc, nullptr, &depth_stencil_buffer);
    device_->CreateDepthStencilView(depth_stencil_buffer.Get(), nullptr, &depth_stencil_view_);

    // ComPtr::operator& => reference_count--, equivalent to ComPtr::ReleaseAndGetAddressOf
    context_->OMSetRenderTargets(1, render_target_view_.GetAddressOf(), depth_stencil_view_.Get());

    viewport_.TopLeftX = 0;
    viewport_.TopLeftY = 0;
    viewport_.Width = static_cast<float>(width_);
    viewport_.Height = static_cast<float>(height_);
    viewport_.MinDepth = 0.0f;
    viewport_.MaxDepth = 1.0f;

    context_->RSSetViewports(1, &viewport_);
}
