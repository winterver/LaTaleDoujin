#include "GameScene.h"

using namespace DirectX;

GameScene::GameScene(GameApplication* game)
    : m_game(game)
{
}

GameScene::~GameScene() = default;

void GameScene::initScene()
{
    m_commonStates = make_unique<CommonStates>(device());
    m_spriteBatch = make_unique<SpriteBatch>(context());
}

void GameScene::updateScene()
{

}

void GameScene::drawScene()
{

}
