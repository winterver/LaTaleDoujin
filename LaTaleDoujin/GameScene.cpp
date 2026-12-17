#include "GameScene.h"

GameScene::GameScene(GameApplication* game)
    : Timer(&game->Timer)
    , Device(game->Device.Get())
    , Context(game->Context.Get())
    , Swapchain(game->Swapchain.Get())
    , RenderTargetView(game->RenderTargetView.Get())
    , DepthStencilView(game->DepthStencilView.Get())
    , Keyboard(game->Keyboard.get())
    , Tracker(game->Tracker.get())
    , Mouse(game->Mouse.get())
    , CommonStates(std::make_unique<DXCommonStates>(Device))
    , SpriteBatch(std::make_unique<DXSpriteBatch>(Context))
{
}

GameScene::~GameScene() = default;

void GameScene::InitScene() { }
void GameScene::UpdateScene() { }
void GameScene::DrawScene() { }
