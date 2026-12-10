#pragma once
#include "d3d11_application.h"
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
    unique_ptr<GameScene> currentScene_;
    unique_ptr<GameScene> nextScene_;
    unique_ptr<std::thread> loader_;
    bool finished_{};
};

