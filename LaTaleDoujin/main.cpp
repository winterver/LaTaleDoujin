#include "game_application.h"
#include "game_scene.h"
#include <WICTextureLoader.h>
#include <SimpleMath.h>

#include "entt.hpp"
#include "debug_batch.h"

#include <unordered_map>
#include <unordered_set>
#include <iostream>
#include <ctime>
#include <tchar.h>

using namespace DirectX;
using namespace DirectX::SimpleMath;
using Key = Keyboard::Keys;

struct position : Vector2 { using Vector2::Vector2; };
struct velocity : Vector2 { using Vector2::Vector2; };
struct collider : Vector2 { using Vector2::Vector2; };
struct debug_box { bool is_solid{}; };

struct oneway { int _dummy; };
struct gravity { bool is_grounded{}; };
struct player {};

struct sprite {
    ID3D11ShaderResourceView* image{};
    float layer_depth{};
};

struct AABB
{
    float x, y;
    float w, h;
};

static bool simple_aabb(const AABB& b1, const AABB& b2) {
    float l = b2.x - (b1.x + b1.w);
    float r = (b2.x + b2.w) - b1.x;
    float t = (b2.y + b2.h) - b1.y;
    float b = b2.y - (b1.y + b1.h);
    return !(l >= 0 || r <= 0 || t <= 0 || b >= 0);
}

static float swept_aabb(const AABB& b1, const AABB& b2, const Vector2& vel, Vector2& normal) {
    float x_inv_entry, y_inv_entry;
    float x_inv_exit, y_inv_exit;
    float x_entry, y_entry;
    float x_exit, y_exit;
    float entry_time;
    float exit_time;

    AABB broad {
        vel.x > 0 ? b1.x : b1.x + vel.x,
        vel.y > 0 ? b1.y : b1.y + vel.y,
        b1.w + std::abs(vel.x),
        b1.h + std::abs(vel.y),
    };

    if (!simple_aabb(broad, b2))
    {
        normal = { 0, 0 };
        return 1.0f;
    }

    x_inv_entry = (vel.x > 0) ? b2.x - (b1.x + b1.w) : (b2.x + b2.w) - b1.x;
    x_inv_exit  = (vel.x > 0) ? (b2.x + b2.w) - b1.x : b2.x - (b1.x + b1.w);
    y_inv_entry = (vel.y > 0) ? b2.y - (b1.y + b1.h) : (b2.y + b2.h) - b1.y;
    y_inv_exit  = (vel.y > 0) ? (b2.y + b2.h) - b1.y : b2.y - (b1.y + b1.h);

    // When distance < 1, make it zero.
    // So as to prevent accidental penetration caused by floating point error
    if (std::abs(x_inv_entry) < 1.0f) x_inv_entry = 0;
    if (std::abs(x_inv_exit) < 1.0f) x_inv_exit = 0;
    if (std::abs(y_inv_entry) < 1.0f) y_inv_entry = 0;
    if (std::abs(y_inv_exit) < 1.0f) y_inv_exit = 0;

    x_entry = std::abs(vel.x) < 1e-5f ? -INFINITY : x_inv_entry / vel.x;
    x_exit  = std::abs(vel.x) < 1e-5f ?  INFINITY : x_inv_exit  / vel.x;
    y_entry = std::abs(vel.y) < 1e-5f ? -INFINITY : y_inv_entry / vel.y;
    y_exit  = std::abs(vel.y) < 1e-5f ?  INFINITY : y_inv_exit  / vel.y;

    entry_time = max(x_entry, y_entry);
    exit_time  = min(x_exit, y_exit);

    if (entry_time > exit_time || (x_entry < 0 && y_entry < 0) || x_entry > 1.0f || y_entry > 1.0f)
    {
        normal = { 0, 0 };
        return 1.0f;
    }

    if (x_entry > y_entry)
        normal = { x_inv_entry < 0 ? 1.0f : -1.0f, 0.0f };
    else
        normal = { 0.0f, y_inv_entry < 0 ? 1.0f : -1.0f };

    return entry_time;
}

struct endpoint
{
    entt::entity entity;
    float width;

    endpoint(entt::registry& world, entt::entity entity, bool is_start)
    {
        this->entity = entity;
        width = is_start ? 0 : world.get<collider>(entity).x;
    }

    bool is_start()
    {
        return bool(width);
    }

    float get(entt::registry& world, float delta)
    {
        auto pos = world.get<position>(entity);
        if (!world.all_of<velocity>(entity))
            return pos.x + width;

        float x = world.get<velocity>(entity).x * delta;
        if ((x < 0 && is_start()) || (x > 0 && !is_start()))
            return pos.x + width + x;
        return pos.x + width;
    }
};

static bool insertion_sort_changed(entt::registry& world, std::vector<endpoint>& endpoints, float delta)
{
    bool changed = false;
    auto first = endpoints.begin();
    auto last = endpoints.end();

    auto comp = [&] (endpoint& l, endpoint& r)
    {
        return l.get(world, delta) < r.get(world, delta);
    };

    for (auto it = first + 1; it != last; ++it)
    {
        auto value = std::move(*it);
        auto hole = it;

        while (hole != first && comp(value, *(hole - 1)))
        {
            *hole = std::move(*(hole - 1));
            --hole;
            changed = true;
        }

        *hole = std::move(value);
    }

    return changed;
}

static Vector2 reject(Vector2 v, Vector2 n)
{
    return v - v.Dot(n) * n;
}

class test_scene : public game_scene
{
public:
    test_scene(game_application* game) : game_scene(game) { }

protected:
    unique_ptr<debug_batch> debug_batch_;
    ComPtr<ID3D11ShaderResourceView> iris_texture_;
    entt::registry world_;
    entt::entity player_{};

    std::vector<endpoint> endpoints_;
    std::unordered_map<entt::entity, std::vector<entt::entity>> pairs_;
    std::unordered_set<entt::entity> active_;

    decltype(pairs_)& broad_phase()
    {
        static bool first = true;
        bool changed;

        if (first)
        {
            first = false;
            changed = true;
            std::sort(endpoints_.begin(), endpoints_.end(),
                [&] (endpoint& l, endpoint& r)
                {
                    return l.get(world_, 0) < r.get(world_, 0);
                }
            );
        }
        else
        {
            changed = insertion_sort_changed(world_, endpoints_, timer()->delta_time());
        }

        if (!changed)
            return pairs_;

        for (auto& [_, vec] : pairs_)
        {
            vec.clear();
        }

        active_.clear();

        for (auto& e : endpoints_)
        {
            if (e.is_start())
            {
                for (auto o : active_)
                {
                    // WARN: all_of is slow on first call
                    bool e_is_mobile = world_.all_of<velocity>(e.entity);
                    bool o_is_mobile = world_.all_of<velocity>(o);

                    if (e_is_mobile == o_is_mobile)
                        continue;

                    entt::entity mobile = e_is_mobile ? e.entity : o;
                    entt::entity statik = e_is_mobile ? o : e.entity;

                    pairs_[mobile].push_back(statik);
                }
                active_.insert(e.entity);
            }
            else
            {
                active_.erase(e.entity);
            }
        }

        return pairs_;
    }

    AABB get_aabb(entt::entity entity)
    {
        auto& pos = world_.get<position>(entity);
        auto& col = world_.get<collider>(entity);
        return AABB{pos.x, pos.y, col.x, col.y};
    }

    void update_entity_collision(entt::entity mobile, std::vector<entt::entity>& others)
    {
        float delta = timer()->delta_time();
        float time = 1.0f;
        Vector2 normal;

        // find the least collision time
        for (auto statik : others)
        {
            Vector2 tmp;
            float time2 = swept_aabb(get_aabb(mobile), get_aabb(statik), world_.get<velocity>(mobile) * delta, tmp);
            if (tmp.y >= 0 && world_.all_of<oneway>(statik)) continue;

            if (time2)
                time = min(time2, time);
            else
                normal = tmp;
        }

        if (normal.LengthSquared())
        {
            time = 1.0f;
            for (auto statik : others)
            {
                Vector2 tmp;
                float time2 = swept_aabb(get_aabb(mobile), get_aabb(statik), reject(world_.get<velocity>(mobile), normal) * delta, tmp);
                if (tmp.y >= 0 && world_.all_of<oneway>(statik)) continue;
                time = min(time2, time);
            }
        }

        auto& pos = world_.get<position>(mobile);
        auto& vel = world_.get<velocity>(mobile);
        pos += reject(vel, normal) * time * delta;
    }

    void update_collision()
    {
        for (auto& [mobile, others] : broad_phase())
        {
            update_entity_collision(mobile, others);
        }
    }

    void init_scene() override
    {
        game_scene::init_scene();

        debug_batch_ = make_unique<debug_batch>(device());

        throw_if_failed(CreateWICTextureFromFile(device(), nullptr, _T("Resource/IRIS.PNG"), nullptr, &iris_texture_));

        auto ground1 = world_.create();
        auto ground2 = world_.create();
        auto ground3 = world_.create();
        auto ground4 = world_.create();
        world_.emplace<position>(ground1, position(0, 825));
        world_.emplace<position>(ground2, position(800, 660));
        world_.emplace<position>(ground3, position(1200, 50));
        world_.emplace<position>(ground4, position(-10, 0));
        world_.emplace<collider>(ground1, collider(1600, 50));
        world_.emplace<collider>(ground2, collider(800, 90));
        world_.emplace<collider>(ground3, collider(50, 800));
        world_.emplace<collider>(ground4, collider(10, 900));
        world_.emplace<debug_box>(ground1, true);
        world_.emplace<debug_box>(ground2);
        world_.emplace<debug_box>(ground3);
        world_.emplace<oneway>(ground2);

        for (int i = 0; i < 1000; i++)
        {
            auto e = world_.create();
            world_.emplace<position>(e, position(-800, 0));
            world_.emplace<collider>(e, collider(1, 1));
        }

        auto iris1 = world_.create();
        auto iris2 = world_.create();
        world_.emplace<position>(iris1, position(0, 0));
        world_.emplace<position>(iris2, position(100, 100));
        world_.emplace<sprite>(iris1, iris_texture_.Get());
        world_.emplace<sprite>(iris2, iris_texture_.Get());

        player_ = world_.create();
        world_.emplace<position>(player_, position(200, -450));
        world_.emplace<collider>(player_, collider(64, 150));
        world_.emplace<velocity>(player_);
        world_.emplace<debug_box>(player_);
        world_.emplace<gravity>(player_);
        world_.emplace<player>(player_);

        // build scene vertices
        world_.view<position, collider, debug_box>(entt::exclude<velocity>).each(
            [&] (const auto& entity, const auto& position, const auto& size, const auto& debug)
            {
                auto one = world_.all_of<oneway>(entity);
                auto color = one ? Vector4(0, 0, 1, 1) : Vector4(1, 1, 1, 1);
                if (debug.is_solid)
                    debug_batch_->put_solid_rect(position, size, color);
                else
                    debug_batch_->put_hollow_rect(position, size, color);
            }
        );
        debug_batch_->update_scene();

        // build endpoints
        for (auto entity : world_.view<position, collider>())
        {
            endpoints_.push_back(endpoint(world_, entity, true));
            endpoints_.push_back(endpoint(world_, entity, false));

            if (world_.all_of<velocity>(entity))
                pairs_[entity] = {};
        }

        // build the caches
        broad_phase();

        // prevent large delta time at initial frame
        timer()->sync();
    }

    void update_scene() override
    {
        game_scene::update_scene();

        /*
        player_->Update();
        if (mGame->IsKeyDown(Key::Right)) { player_->MoveRight(); }
        if (mGame->IsKeyDown(Key::Left)) { player_->MoveLeft(); }
        if (mGame->IsKeyHit(Key::Space)) { player_->Jump(mGame->IsKeyDown(Key::Down)); }

        mPhysicsSystem->Update(Timer()->DeltaTime());
        */

        float delta = timer()->delta_time();

        world_.view<velocity, gravity>().each(
            [=] (auto& velocity, auto& gravity) {
                if (!gravity.is_grounded)
                    velocity += Vector2(0, 1000) * delta;
                velocity.Clamp(Vector2(), Vector2(1000, 2000));
            }
        );

        world_.view<position, velocity>(entt::exclude<collider>).each(
            [=] (auto& position, auto& velocity) {
                position += velocity * delta;
            }
        );

        update_collision();
    }

    void draw_scene() override
    {
        game_scene::draw_scene();

        context()->ClearRenderTargetView(render_target_view(), Colors::CornflowerBlue);
        context()->ClearDepthStencilView(depth_stencil_view(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

        static float a = 0;
        //a += Timer()->DeltaTime();

        float cx = 1600 / 2;
        float cy = 900 / 2;

        float x = cx * cos(a) - cy * sin(a);
        float y = cx * sin(a) + cy * cos(a);

        auto& pos = world_.get<position>(player_);
        auto& size = world_.get<collider>(player_);

        auto view = XMMatrixLookToLH(
            pos + size/2 - Vector3(x, y, 0),
            Vector3(0, 0, 1),
            Vector3(sin(-a), cos(-a), 0));

        sprite_batch_->Begin(
            SpriteSortMode_Deferred,
            common_states_->AlphaBlend(),
            common_states_->LinearWrap(),
            common_states_->DepthDefault(),
            common_states_->CullNone(),
            nullptr, view);

        world_.view<sprite, position>().each(
            [&] (const auto& sprite, const auto& position)
            {
                sprite_batch_->Draw(sprite.image, position, nullptr, Colors::White, 0, Vector2(), 1, SpriteEffects_None, sprite.layer_depth);
            }
        );

        sprite_batch_->End();

        context()->OMSetBlendState(common_states_->Opaque(), nullptr, 0xFFFFFFFF);
        context()->OMSetDepthStencilState(common_states_->DepthDefault(), 0);
        context()->RSSetState(common_states_->CullNone());
        debug_batch_->draw_scene(view);

        // draw player and other moveable objects
        for (auto& entity : world_.view<position, velocity, collider, debug_box>())
        {
            auto& pos = world_.get<position>(entity);
            auto& size = world_.get<collider>(entity);
            debug_batch_->draw_hollow_sprite(pos, size, Vector4(1, 1, 1, 1), 0, view);
        }

        swapchain()->Present(0, 0);
    }
};

class latale_doujin : public game_application
{
public:
    latale_doujin() : game_application(_T("La Tale Doujin"), 1600, 900) { }

protected:
    void init_scene() override
    {
        game_application::init_scene();
        change_scene(make_unique<test_scene>(this));
    }
};

#include <crtdbg.h>

extern "C"
{
    // Prioritize NVIDIA and AMD GPUs over others.
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 0x00000001;
}

#if defined(_DEBUG)
int main() {
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#else
int WINAPI WinMain (
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPSTR lpCmdLine,
    _In_ int nShowCmd)
{
#endif

	latale_doujin latale;

	if (!latale.init())
		return -1;

	return latale.run();
}