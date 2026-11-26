#pragma once
#include "game_application.h"
#include <CommonStates.h>
#include <SpriteBatch.h>

class game_scene
{
    using CommonStates = DirectX::CommonStates;
    using SpriteBatch = DirectX::SpriteBatch;
    friend class game_application;

public:
    game_scene(game_application* game);
    virtual ~game_scene();

protected:
    virtual void init_scene();
    virtual void update_scene();
    virtual void draw_scene();

protected:
    game_application* game_;
    PROPERTY(timer, game_->timer())
    PROPERTY(device, game_->device())
    PROPERTY(context, game_->context())
    PROPERTY(swapchain, game_->swapchain())
    PROPERTY(render_target_view, game_->render_target_view())
    PROPERTY(depth_stencil_view, game_->depth_stencil_view())

    unique_ptr<CommonStates> common_states_;
    unique_ptr<SpriteBatch> sprite_batch_;
};

