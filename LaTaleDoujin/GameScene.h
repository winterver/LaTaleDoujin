#pragma once
#include "GameApplication.h"
#include <CommonStates.h>
#include <SpriteBatch.h>

class GameScene
{
    using CommonStates = DirectX::CommonStates;
    using SpriteBatch = DirectX::SpriteBatch;
    friend class GameApplication;

public:
    GameScene(GameApplication* game);
    virtual ~GameScene();

protected:
    virtual void initScene();
    virtual void updateScene();
    virtual void drawScene();

protected:
    GameApplication* game;
    PROPERTY(timer, &game->timer)
    PROPERTY(device, game->device.Get())
    PROPERTY(context, game->context.Get())
    PROPERTY(swapchain, game->swapchain.Get())
    PROPERTY(renderTargetView, game->renderTargetView.Get())
    PROPERTY(depthStencilView, game->depthStencilView.Get())

    unique_ptr<CommonStates> commonStates;
    unique_ptr<SpriteBatch> spriteBatch;
};

