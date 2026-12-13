#include "GameScene.h"

using namespace DirectX;

GameScene::GameScene(GameApplication* game)
    : game(game)
{
}

GameScene::~GameScene() = default;

void GameScene::initScene()
{
    commonStates = make_unique<CommonStates>(device());
    spriteBatch = make_unique<SpriteBatch>(context());
}

void GameScene::updateScene()
{

}

void GameScene::drawScene()
{

}
