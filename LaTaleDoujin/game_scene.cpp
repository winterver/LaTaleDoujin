#include "game_scene.h"

using namespace DirectX;

GameScene::GameScene(GameApplication* game)
    : game_(game)
{
}

GameScene::~GameScene() = default;

void GameScene::initScene()
{
    commonStates_ = make_unique<CommonStates>(device());
    spriteBatch_ = make_unique<SpriteBatch>(context());
}

void GameScene::updateScene()
{

}

void GameScene::drawScene()
{

}
