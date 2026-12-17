#pragma once
#include "D3D11Application.h"
#include <thread>

class GameScene;

class GameApplication : private D3D11Application
{
    friend class GameScene;

public:
    using D3D11Application::D3D11Application;
    ~GameApplication();

    using D3D11Application::Init;
    using D3D11Application::Run;

protected:
    void ChangeScene(std::unique_ptr<GameScene> scene);

    virtual void InitScene() override;
    virtual void UpdateScene() override;
    virtual void DrawScene() override;

protected:
    using D3D11Application::MsaaQuality;
    using D3D11Application::EnableMsaa;

private:
    std::unique_ptr<GameScene> CurrentScene;
    std::unique_ptr<GameScene> NextScene;
    std::unique_ptr<std::thread> Loader;
    bool Finished{};
};
