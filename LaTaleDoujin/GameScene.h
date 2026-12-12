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
    GameApplication* m_game;
    PROPERTY(timer, m_game->timer())
    PROPERTY(device, m_game->device())
    PROPERTY(context, m_game->context())
    PROPERTY(swapchain, m_game->swapchain())
    PROPERTY(renderTargetView, m_game->renderTargetView())
    PROPERTY(depthStencilView, m_game->depthStencilView())

    unique_ptr<CommonStates> m_commonStates;
    unique_ptr<SpriteBatch> m_spriteBatch;
};

