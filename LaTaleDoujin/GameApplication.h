#pragma once
#include "D3D11Application.h"
#include <thread>

class GameScene;

class GameApplication : public D3D11Application
{
    friend class GameScene;

public:
    GameApplication(const TCHAR* title, int width, int height);
    ~GameApplication();

protected:
    virtual void initScene() override;
    virtual void updateScene() override;
    virtual void drawScene() override;

    void changeScene(unique_ptr<GameScene> scene);

private:
    unique_ptr<GameScene> currentScene;
    unique_ptr<GameScene> nextScene;
    unique_ptr<std::thread> loader;
    bool finished{};
};

