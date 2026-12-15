#pragma once
#include "GameApplication.h"
#include <CommonStates.h>
#include <SpriteBatch.h>

using DXCommonStates = DirectX::CommonStates;
using DXSpriteBatch = DirectX::SpriteBatch;

class GameScene
{
    friend class GameApplication;

public:
    GameScene(GameApplication* game);
    virtual ~GameScene();

protected:
    virtual void InitScene();
    virtual void UpdateScene();
    virtual void DrawScene();

protected:
    SysTimer* const Timer;
    ID3D11Device* const Device;
    ID3D11DeviceContext* const Context;
    IDXGISwapChain* const Swapchain;
    ID3D11RenderTargetView* const RenderTargetView;
    ID3D11DepthStencilView* const DepthStencilView;
    DXKeyboard* const Keyboard;
    DXTracker* const Tracker;
    DXMouse* const Mouse;

    const unique_ptr<DXCommonStates> CommonStates;
    const unique_ptr<DXSpriteBatch> SpriteBatch;
};

