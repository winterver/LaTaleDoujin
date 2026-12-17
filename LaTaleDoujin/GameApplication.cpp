#include "GameApplication.h"
#include "GameScene.h"

GameApplication::~GameApplication() = default;

void GameApplication::ChangeScene(std::unique_ptr<GameScene> scene)
{
    NextScene = std::move(scene);
}

void GameApplication::InitScene()
{
    ThrowIfFailed(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
}

void GameApplication::UpdateScene()
{
    if (NextScene)
    {
        if (!Loader)
        {
            (Loader = std::make_unique<std::thread>([&] {
                NextScene->InitScene();
                Finished = true;
            }))->detach();
        }
        else if (Finished)
        {
            CurrentScene = std::move(NextScene);
            Finished = false;
			Loader.reset();
        }
    }

    if (CurrentScene)
        CurrentScene->UpdateScene();
}

void GameApplication::DrawScene()
{
    if (CurrentScene)
        CurrentScene->DrawScene();
}
