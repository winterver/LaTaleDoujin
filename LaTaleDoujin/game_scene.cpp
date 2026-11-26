#include "game_scene.h"

using namespace DirectX;

game_scene::game_scene(game_application* game)
    : game_(game)
{
}

game_scene::~game_scene() = default;

void game_scene::init_scene()
{
    common_states_ = make_unique<CommonStates>(device());
    sprite_batch_ = make_unique<SpriteBatch>(context());
}

void game_scene::update_scene()
{

}

void game_scene::draw_scene()
{

}
