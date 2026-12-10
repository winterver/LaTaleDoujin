#include "GameApplication.h"
#include "GameScene.h"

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
    if (m_nextScene)
    {
        if (!m_loader)
        {
            (m_loader = make_unique<std::thread>([&] {
                m_nextScene->initScene();
                m_finished = true;
            }))->detach();
        }
        else if (m_finished)
        {
            m_currentScene = std::move(m_nextScene);
            m_finished = false;
			m_loader.reset();
        }
    }

    if (m_currentScene)
        m_currentScene->updateScene();
}

void GameApplication::drawScene()
{
    if (m_currentScene)
        m_currentScene->drawScene();
}

void GameApplication::changeScene(unique_ptr<GameScene> scene)
{
    m_nextScene = std::move(scene);
}
