#include "game_application.h"
#include "game_scene.h"

GameApplication::GameApplication(const TCHAR* title, int width, int height)
    : D3D11Application(title, width, height)
{
}

GameApplication::~GameApplication() = default;

void GameApplication::initScene()
{
    ThrowIfFailed(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
}

void GameApplication::updateScene()
{
    if (nextScene_)
    {
        if (!loader_)
        {
            (loader_ = make_unique<std::thread>([&] {
                nextScene_->initScene();
                finished_ = true;
            }))->detach();
        }
        else if (finished_)
        {
            currentScene_ = std::move(nextScene_);
            finished_ = false;
			loader_.reset();
        }
    }

    if (currentScene_)
        currentScene_->updateScene();
}

void GameApplication::drawScene()
{
    if (currentScene_)
        currentScene_->drawScene();
}

void GameApplication::changeScene(unique_ptr<GameScene> scene)
{
    nextScene_ = std::move(scene);
}
