#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#define WINVER _WIN32_WINNT
#include <Windows.h>
#include <tchar.h>

#include <d3d11_1.h>
#include <Keyboard.h>
#include <Mouse.h>
#include <CommonStates.h>
#include <SpriteBatch.h>
#include <SimpleMath.h>
using DXKeyboard = DirectX::Keyboard;
using DXTracker = DXKeyboard::KeyboardStateTracker;
using DXMouse = DirectX::Mouse;
using DXKey = DXKeyboard::Keys;
using DXCommonStates = DirectX::CommonStates;
using DXSpriteBatch = DirectX::SpriteBatch;
using namespace DirectX::SimpleMath;

#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

#include <stdexcept>
#include <memory>
#include <vector>
#include <string>

inline std::string HrToString(HRESULT hr)
{
    char s_str[64] = {};
    sprintf_s(s_str, "HRESULT of 0x%08X", static_cast<UINT>(hr));
    return std::string(s_str);
}

class HrException : public std::runtime_error
{
public:
    HrException(HRESULT hr) : std::runtime_error(HrToString(hr)), m_hr(hr) {}
    HRESULT Error() const { return m_hr; }
private:
    const HRESULT m_hr;
};

#define SAFE_RELEASE(p) if (p) (p)->Release()

inline void ThrowIfFailed(HRESULT hr)
{
    if (FAILED(hr))
    {
        throw HrException(hr);
    }
}
