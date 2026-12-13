#include "GameApplication.h"
#include "GameScene.h"
#include <WICTextureLoader.h>
#include <SimpleMath.h>

#include "entt.hpp"
#include "DebugBatch.h"

#include <unordered_map>
#include <unordered_set>
#include <iostream>
#include <ctime>
#include <tchar.h>

using namespace DirectX;
using namespace DirectX::SimpleMath;
using Key = Keyboard::Keys;

using Registry = entt::registry;
using Entity = entt::entity;
using entt::exclude;

struct Position : Vector2 { using Vector2::Vector2; };
struct Velocity : Vector2 { using Vector2::Vector2; };
struct Collider : Vector2 { using Vector2::Vector2; };
struct DebugBox { bool solid{}; };

struct Oneway { int _dummy; };
struct Gravity { bool ground{}; };
struct Player {};

struct Sprite {
    ID3D11ShaderResourceView* image{};
    float layerDepth{};
};

struct AABB
{
    float x, y;
    float w, h;
};

static bool SimpleAABB(const AABB& b1, const AABB& b2) {
    float l = b2.x - (b1.x + b1.w);
    float r = (b2.x + b2.w) - b1.x;
    float t = (b2.y + b2.h) - b1.y;
    float b = b2.y - (b1.y + b1.h);
    return !(l >= 0 || r <= 0 || t <= 0 || b >= 0);
}

static float SweptAABB(const AABB& b1, const AABB& b2, const Vector2& vel, Vector2& normal) {
    float xInvEntry, yInvEntry;
    float xInvExit, yInvExit;
    float xEntry, yEntry;
    float xExit, yExit;
    float entryTime;
    float exitTime;

    AABB broad {
        vel.x > 0 ? b1.x : b1.x + vel.x,
        vel.y > 0 ? b1.y : b1.y + vel.y,
        b1.w + std::abs(vel.x),
        b1.h + std::abs(vel.y),
    };

    if (!SimpleAABB(broad, b2))
    {
        normal = { 0, 0 };
        return 1.0f;
    }

    xInvEntry = (vel.x > 0) ? b2.x - (b1.x + b1.w) : (b2.x + b2.w) - b1.x;
    xInvExit  = (vel.x > 0) ? (b2.x + b2.w) - b1.x : b2.x - (b1.x + b1.w);
    yInvEntry = (vel.y > 0) ? b2.y - (b1.y + b1.h) : (b2.y + b2.h) - b1.y;
    yInvExit  = (vel.y > 0) ? (b2.y + b2.h) - b1.y : b2.y - (b1.y + b1.h);

    // When distance < 1, make it zero.
    // So as to prevent accidental penetration caused by floating point error
    if (std::abs(xInvEntry) < 1.0f) xInvEntry = 0;
    if (std::abs(xInvExit) < 1.0f) xInvExit = 0;
    if (std::abs(yInvEntry) < 1.0f) yInvEntry = 0;
    if (std::abs(yInvExit) < 1.0f) yInvExit = 0;

    xEntry = std::abs(vel.x) < 1e-5f ? -INFINITY : xInvEntry / vel.x;
    xExit  = std::abs(vel.x) < 1e-5f ?  INFINITY : xInvExit  / vel.x;
    yEntry = std::abs(vel.y) < 1e-5f ? -INFINITY : yInvEntry / vel.y;
    yExit  = std::abs(vel.y) < 1e-5f ?  INFINITY : yInvExit  / vel.y;

    entryTime = max(xEntry, yEntry);
    exitTime  = min(xExit, yExit);

    if (entryTime > exitTime || (xEntry < 0 && yEntry < 0) || xEntry > 1.0f || yEntry > 1.0f)
    {
        normal = { 0, 0 };
        return 1.0f;
    }

    if (xEntry > yEntry)
        normal = { xInvEntry < 0 ? 1.0f : -1.0f, 0.0f };
    else
        normal = { 0.0f, yInvEntry < 0 ? 1.0f : -1.0f };

    return entryTime;
}

struct Endpoint
{
    Entity id;
    float width;

    Endpoint(Registry& world, Entity id, bool bStart)
    {
        this->id = id;
        width = bStart ? 0 : world.get<Collider>(id).x;
    }

    bool start()
    {
        return bool(width);
    }

    float get(Registry& world, float delta)
    {
        auto pos = world.get<Position>(id);
        if (!world.all_of<Velocity>(id))
            return pos.x + width;

        float x = world.get<Velocity>(id).x * delta;
        if ((x < 0 && start()) || (x > 0 && !start()))
            return pos.x + width + x;
        return pos.x + width;
    }
};

class PhysicsSystem
{
public:
    PhysicsSystem(Registry& world, SysTimer* timer)
        : world(world), timer(timer) { }

    void addEntity(Entity id)
    {
        endpoints.push_back(Endpoint(world, id, true));
        endpoints.push_back(Endpoint(world, id, false));

        if (world.all_of<Velocity>(id))
            pairs[id] = {};
    }

    void prepare()
    {
        if (first)
            broadphase();
    }

    void updateCollision()
    {
        for (auto& [mobile, others] : broadphase())
        {
            updateEntityCollision(mobile, others);
        }
    }

private:
    Registry& world;
    SysTimer* timer;

    std::unordered_map<Entity, std::vector<Entity>> pairs;
    std::unordered_set<Entity> active;
    std::vector<Endpoint> endpoints;
    bool first = true;

    decltype(pairs)& broadphase()
    {
        bool changed;

        if (first)
        {
            first = false;
            changed = true;
            std::sort(endpoints.begin(), endpoints.end(),
                [&](Endpoint& l, Endpoint& r)
                {
                    return l.get(world, 0) < r.get(world, 0);
                }
            );
        }
        else
        {
            changed = insertionSort(world, endpoints, timer->deltaTime);
        }

        if (!changed)
            return pairs;

        for (auto& [_, vec] : pairs)
        {
            vec.clear();
        }

        active.clear();

        for (auto& e : endpoints)
        {
            if (e.start())
            {
                for (auto o : active)
                {
                    // WARN: all_of is slow on first call
                    bool eMobile = world.all_of<Velocity>(e.id);
                    bool oMobile = world.all_of<Velocity>(o);

                    if (eMobile == oMobile)
                        continue;

                    Entity mobile = eMobile ? e.id : o;
                    Entity statik = eMobile ? o : e.id;

                    pairs[mobile].push_back(statik);
                }
                active.insert(e.id);
            }
            else
            {
                active.erase(e.id);
            }
        }

        return pairs;
    }

    void updateEntityCollision(Entity mobile, std::vector<Entity>& others)
    {
        float delta = timer->deltaTime;
        float time = 1.0f;
        Vector2 normal;

        // find the least collision time
        for (auto statik : others)
        {
            Vector2 tmp;
            float time2 = SweptAABB(getAABB(mobile), getAABB(statik), world.get<Velocity>(mobile) * delta, tmp);
            if (tmp.y >= 0 && world.all_of<Oneway>(statik)) continue;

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
                float time2 = SweptAABB(getAABB(mobile), getAABB(statik), reject(world.get<Velocity>(mobile), normal) * delta, tmp);
                if (tmp.y >= 0 && world.all_of<Oneway>(statik)) continue;
                time = min(time2, time);
            }
        }

        auto& pos = world.get<Position>(mobile);
        auto& vel = world.get<Velocity>(mobile);
        pos += reject(vel, normal) * time * delta;
    } 

private:
    static bool insertionSort(Registry& world, std::vector<Endpoint>& endpoints, float delta)
    {
        bool changed = false;
        auto first = endpoints.begin();
        auto last = endpoints.end();

        auto comp = [&] (Endpoint& l, Endpoint& r)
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

    AABB getAABB(Entity id)
    {
        auto& pos = world.get<Position>(id);
        auto& col = world.get<Collider>(id);
        return AABB{pos.x, pos.y, col.x, col.y};
    }

    static Vector2 reject(Vector2 v, Vector2 n)
    {
        return v - v.Dot(n) * n;
    }
};

class TestScene : public GameScene
{
public:
    TestScene(GameApplication* game) : GameScene(game) { }

protected:
    unique_ptr<DebugBatch> debugBatch;
    ComPtr<ID3D11ShaderResourceView> irisTexture;

    Registry world;
    unique_ptr<PhysicsSystem> phys;

    Entity player{};

    void initScene() override
    {
        GameScene::initScene();

        debugBatch = make_unique<DebugBatch>(device());

        CreateWICTextureFromFile(device(), nullptr, _T("Resource/IRIS.PNG"), nullptr, &irisTexture);

        phys = make_unique<PhysicsSystem>(world, timer());

        auto ground1 = world.create();
        auto ground2 = world.create();
        auto ground3 = world.create();
        auto ground4 = world.create();
        world.emplace<Position>(ground1, Position(0, 825));
        world.emplace<Position>(ground2, Position(800, 660));
        world.emplace<Position>(ground3, Position(1200, 50));
        world.emplace<Position>(ground4, Position(-10, 0));
        world.emplace<Collider>(ground1, Collider(1600, 50));
        world.emplace<Collider>(ground2, Collider(800, 90));
        world.emplace<Collider>(ground3, Collider(50, 800));
        world.emplace<Collider>(ground4, Collider(10, 900));
        world.emplace<DebugBox>(ground1, true);
        world.emplace<DebugBox>(ground2);
        world.emplace<DebugBox>(ground3);
        world.emplace<Oneway>(ground2);

        for (int i = 0; i < 1000; i++)
        {
            auto e = world.create();
            world.emplace<Position>(e, Position(-800, 0));
            world.emplace<Collider>(e, Collider(1, 1));
        }

        auto iris1 = world.create();
        auto iris2 = world.create();
        world.emplace<Position>(iris1, Position(0, 0));
        world.emplace<Position>(iris2, Position(100, 100));
        world.emplace<Sprite>(iris1, irisTexture.Get());
        world.emplace<Sprite>(iris2, irisTexture.Get());

        player = world.create();
        world.emplace<Position>(player, Position(200, -450));
        world.emplace<Collider>(player, Collider(64, 150));
        world.emplace<Velocity>(player);
        world.emplace<DebugBox>(player);
        world.emplace<Gravity>(player);
        world.emplace<Player>(player);

        // build scene vertices
        world.view<Position, Collider, DebugBox>(exclude<Velocity>).each(
            [&] (const auto& id, const auto& position, const auto& size, const auto& debug)
            {
                auto one = world.all_of<Oneway>(id);
                auto color = one ? Vector4(0, 0, 1, 1) : Vector4(1, 1, 1, 1);
                if (debug.solid)
                    debugBatch->putSolidRect(position, size, color);
                else
                    debugBatch->putHollowRect(position, size, color);
            }
        );
        debugBatch->updateScene();

        // build endpoints
        for (auto id : world.view<Position, Collider>())
        {
            phys->addEntity(id);
        }

        // build caches
        phys->prepare();

        // prevent large delta time at initial frame
        timer()->synchronize();
    }

    void updateScene() override
    {
        GameScene::updateScene();

        /*
        player_->Update();
        if (mGame->IsKeyDown(Key::Right)) { player_->MoveRight(); }
        if (mGame->IsKeyDown(Key::Left)) { player_->MoveLeft(); }
        if (mGame->IsKeyHit(Key::Space)) { player_->Jump(mGame->IsKeyDown(Key::Down)); }

        mPhysicsSystem->Update(Timer()->DeltaTime());
        */

        float delta = timer()->deltaTime;

        world.view<Velocity, Gravity>().each(
            [=] (auto& velocity, auto& gravity) {
                if (!gravity.ground)
                    velocity += Vector2(0, 1000) * delta;
                velocity.Clamp(Vector2(), Vector2(1000, 2000));
            }
        );

        world.view<Position, Velocity>(exclude<Collider>).each(
            [=] (auto& position, auto& velocity) {
                position += velocity * delta;
            }
        );

        phys->updateCollision();
    }

    void drawScene() override
    {
        GameScene::drawScene();

        context()->ClearRenderTargetView(renderTargetView(), Colors::CornflowerBlue);
        context()->ClearDepthStencilView(depthStencilView(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

        static float a = 0;
        //a += Timer()->DeltaTime();

        float cx = 1600 / 2;
        float cy = 900 / 2;

        float x = cx * cos(a) - cy * sin(a);
        float y = cx * sin(a) + cy * cos(a);

        auto& pos = world.get<Position>(player);
        auto& size = world.get<Collider>(player);

        auto view = XMMatrixLookToLH(
            pos + size/2 - Vector3(x, y, 0),
            Vector3(0, 0, 1),
            Vector3(sin(-a), cos(-a), 0));

        spriteBatch->Begin(
            SpriteSortMode_Deferred,
            commonStates->AlphaBlend(),
            commonStates->LinearWrap(),
            commonStates->DepthDefault(),
            commonStates->CullNone(),
            nullptr, view);

        world.view<Sprite, Position>().each(
            [&] (const auto& sprite, const auto& position)
            {
                spriteBatch->Draw(sprite.image, position, nullptr, Colors::White, 0, Vector2(), 1, SpriteEffects_None, sprite.layerDepth);
            }
        );

        spriteBatch->End();

        context()->OMSetBlendState(commonStates->Opaque(), nullptr, 0xFFFFFFFF);
        context()->OMSetDepthStencilState(commonStates->DepthDefault(), 0);
        context()->RSSetState(commonStates->CullNone());
        debugBatch->drawScene(view);

        // draw player and other moveable objects
        for (auto& id : world.view<Position, Velocity, Collider, DebugBox>())
        {
            auto& pos = world.get<Position>(id);
            auto& size = world.get<Collider>(id);
            debugBatch->drawHollowSprite(pos, size, Vector4(1, 1, 1, 1), 0, view);
        }

        swapchain()->Present(0, 0);
    }
};

class LaTaleDoujin : public GameApplication
{
public:
    LaTaleDoujin()
        : GameApplication(_T("La Tale Doujin"), 1600, 900)
    { }

private:
    void initScene() override
    {
        GameApplication::initScene();
        changeScene(make_unique<TestScene>(this));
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

	LaTaleDoujin latale;

	if (!latale.init())
		return -1;

	return latale.run();
}