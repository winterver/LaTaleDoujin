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
    GameApplication* game_;
    PROPERTY(timer, game_->timer())
    PROPERTY(device, game_->device())
    PROPERTY(context, game_->context())
    PROPERTY(swapchain, game_->swapchain())
    PROPERTY(renderTargetView, game_->renderTargetView())
    PROPERTY(depthStencilView, game_->depthStencilView())

    unique_ptr<CommonStates> m_commonStates;
    unique_ptr<SpriteBatch> m_spriteBatch;
};

