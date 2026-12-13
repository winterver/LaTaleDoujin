#include "GameApplication.h"
#include "GameScene.h"

GameApplication::GameApplication(const TCHAR* title, int width, int height)
    : D3D11Application(title, width, height) { }

GameApplication::~GameApplication() = default;

void GameApplication::initScene()
{
    ThrowIfFailed(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
}

void GameApplication::updateScene()
{
    if (nextScene)
    {
        if (!loader)
        {
            (loader = make_unique<std::thread>([&] {
                nextScene->initScene();
                finished = true;
            }))->detach();
        }
        else if (finished)
        {
            currentScene = std::move(nextScene);
            finished = false;
			loader.reset();
        }
    }

    if (currentScene)
        currentScene->updateScene();
}

void GameApplication::drawScene()
{
    if (currentScene)
        currentScene->drawScene();
}

void GameApplication::changeScene(unique_ptr<GameScene> scene)
{
    nextScene = std::move(scene);
}
