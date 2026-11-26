#pragma once
#include "d3d11_application.h"
#include <thread>

class game_scene;

class game_application : public d3d11_application
{
public:
    game_application(const TCHAR* title, int width, int height);
    virtual ~game_application();

protected:
    virtual void init_scene() override;
    virtual void update_scene() override;
    virtual void draw_scene() override;

    void change_scene(unique_ptr<game_scene> scene);

private:
    unique_ptr<game_scene> current_scene_;
    unique_ptr<game_scene> next_scene_;
    unique_ptr<std::thread> loader_;
    bool loader_finished_{};
};

