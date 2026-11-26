#include "game_application.h"
#include "game_scene.h"

game_application::game_application(const TCHAR* title, int width, int height)
    : d3d11_application(title, width, height)
{
}

game_application::~game_application() = default;

void game_application::init_scene()
{
    throw_if_failed(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
}

void game_application::update_scene()
{
    if (next_scene_)
    {
        if (!loader_)
        {
            (loader_ = make_unique<std::thread>([&] {
                next_scene_->init_scene();
                loader_finished_ = true;
            }))->detach();
        }
        else if (loader_finished_)
        {
            current_scene_ = std::move(next_scene_);
            loader_finished_ = false;
			loader_.reset();
        }
    }

    if (current_scene_)
        current_scene_->update_scene();
}

void game_application::draw_scene()
{
    if (current_scene_)
        current_scene_->draw_scene();
}

void game_application::change_scene(unique_ptr<game_scene> scene)
{
    next_scene_ = std::move(scene);
}
