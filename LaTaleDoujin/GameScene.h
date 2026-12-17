#pragma once
#include "GameApplication.h"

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

    const std::unique_ptr<DXCommonStates> CommonStates;
    const std::unique_ptr<DXSpriteBatch> SpriteBatch;
};
