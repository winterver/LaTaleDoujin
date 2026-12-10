#pragma once
#include "D3D11Application.h"
#include <thread>

class GameScene;

class GameApplication : public D3D11Application
{
public:
    GameApplication(const TCHAR* title, int width, int height);
    virtual ~GameApplication();

protected:
    virtual void initScene() override;
    virtual void updateScene() override;
    virtual void drawScene() override;

    void changeScene(unique_ptr<GameScene> scene);

private:
    unique_ptr<GameScene> m_currentScene;
    unique_ptr<GameScene> m_nextScene;
    unique_ptr<std::thread> m_loader;
    bool m_finished{};
};

