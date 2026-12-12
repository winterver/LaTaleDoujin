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

static bool InsertionSort(Registry& world, std::vector<Endpoint>& endpoints, float delta)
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

static Vector2 reject(Vector2 v, Vector2 n)
{
    return v - v.Dot(n) * n;
}

class TestScene : public GameScene
{
public:
    TestScene(GameApplication* game) : GameScene(game) { }

protected:
    unique_ptr<DebugBatch> m_debugBatch;
    ComPtr<ID3D11ShaderResourceView> m_irisTexture;
    Registry m_world;
    Entity m_player{};

    std::vector<Endpoint> m_endpoints;
    std::unordered_map<Entity, std::vector<Entity>> m_pairs;
    std::unordered_set<Entity> m_active;
    bool m_first = true;

    decltype(m_pairs)& broadphase()
    {
        bool changed;

        if (m_first)
        {
            m_first = false;
            changed = true;
            std::sort(m_endpoints.begin(), m_endpoints.end(),
                [&] (Endpoint& l, Endpoint& r)
                {
                    return l.get(m_world, 0) < r.get(m_world, 0);
                }
            );
        }
        else
        {
            changed = InsertionSort(m_world, m_endpoints, timer()->deltaTime());
        }

        if (!changed)
            return m_pairs;

        for (auto& [_, vec] : m_pairs)
        {
            vec.clear();
        }

        m_active.clear();

        for (auto& e : m_endpoints)
        {
            if (e.start())
            {
                for (auto o : m_active)
                {
                    // WARN: all_of is slow on first call
                    bool eMobile = m_world.all_of<Velocity>(e.id);
                    bool oMobile = m_world.all_of<Velocity>(o);

                    if (eMobile == oMobile)
                        continue;

                    Entity mobile = eMobile ? e.id : o;
                    Entity statik = eMobile ? o : e.id;

                    m_pairs[mobile].push_back(statik);
                }
                m_active.insert(e.id);
            }
            else
            {
                m_active.erase(e.id);
            }
        }

        return m_pairs;
    }

    AABB getAABB(Entity id)
    {
        auto& pos = m_world.get<Position>(id);
        auto& col = m_world.get<Collider>(id);
        return AABB{pos.x, pos.y, col.x, col.y};
    }

    void updateEntityCollision(Entity mobile, std::vector<Entity>& others)
    {
        float delta = timer()->deltaTime();
        float time = 1.0f;
        Vector2 normal;

        // find the least collision time
        for (auto statik : others)
        {
            Vector2 tmp;
            float time2 = SweptAABB(getAABB(mobile), getAABB(statik), m_world.get<Velocity>(mobile) * delta, tmp);
            if (tmp.y >= 0 && m_world.all_of<Oneway>(statik)) continue;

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
                float time2 = SweptAABB(getAABB(mobile), getAABB(statik), reject(m_world.get<Velocity>(mobile), normal) * delta, tmp);
                if (tmp.y >= 0 && m_world.all_of<Oneway>(statik)) continue;
                time = min(time2, time);
            }
        }

        auto& pos = m_world.get<Position>(mobile);
        auto& vel = m_world.get<Velocity>(mobile);
        pos += reject(vel, normal) * time * delta;
    }

    void updateCollision()
    {
        for (auto& [mobile, others] : broadphase())
        {
            updateEntityCollision(mobile, others);
        }
    }

    void initScene() override
    {
        GameScene::initScene();

        m_debugBatch = make_unique<DebugBatch>(device());

        ThrowIfFailed(CreateWICTextureFromFile(device(), nullptr, _T("Resource/IRIS.PNG"), nullptr, &m_irisTexture));

        auto ground1 = m_world.create();
        auto ground2 = m_world.create();
        auto ground3 = m_world.create();
        auto ground4 = m_world.create();
        m_world.emplace<Position>(ground1, Position(0, 825));
        m_world.emplace<Position>(ground2, Position(800, 660));
        m_world.emplace<Position>(ground3, Position(1200, 50));
        m_world.emplace<Position>(ground4, Position(-10, 0));
        m_world.emplace<Collider>(ground1, Collider(1600, 50));
        m_world.emplace<Collider>(ground2, Collider(800, 90));
        m_world.emplace<Collider>(ground3, Collider(50, 800));
        m_world.emplace<Collider>(ground4, Collider(10, 900));
        m_world.emplace<DebugBox>(ground1, true);
        m_world.emplace<DebugBox>(ground2);
        m_world.emplace<DebugBox>(ground3);
        m_world.emplace<Oneway>(ground2);

        for (int i = 0; i < 1000; i++)
        {
            auto e = m_world.create();
            m_world.emplace<Position>(e, Position(-800, 0));
            m_world.emplace<Collider>(e, Collider(1, 1));
        }

        auto iris1 = m_world.create();
        auto iris2 = m_world.create();
        m_world.emplace<Position>(iris1, Position(0, 0));
        m_world.emplace<Position>(iris2, Position(100, 100));
        m_world.emplace<Sprite>(iris1, m_irisTexture.Get());
        m_world.emplace<Sprite>(iris2, m_irisTexture.Get());

        m_player = m_world.create();
        m_world.emplace<Position>(m_player, Position(200, -450));
        m_world.emplace<Collider>(m_player, Collider(64, 150));
        m_world.emplace<Velocity>(m_player);
        m_world.emplace<DebugBox>(m_player);
        m_world.emplace<Gravity>(m_player);
        m_world.emplace<Player>(m_player);

        // build scene vertices
        m_world.view<Position, Collider, DebugBox>(exclude<Velocity>).each(
            [&] (const auto& id, const auto& position, const auto& size, const auto& debug)
            {
                auto one = m_world.all_of<Oneway>(id);
                auto color = one ? Vector4(0, 0, 1, 1) : Vector4(1, 1, 1, 1);
                if (debug.solid)
                    m_debugBatch->putSolidRect(position, size, color);
                else
                    m_debugBatch->putHollowRect(position, size, color);
            }
        );
        m_debugBatch->updateScene();

        // build endpoints
        for (auto id : m_world.view<Position, Collider>())
        {
            m_endpoints.push_back(Endpoint(m_world, id, true));
            m_endpoints.push_back(Endpoint(m_world, id, false));

            if (m_world.all_of<Velocity>(id))
                m_pairs[id] = {};
        }

        // build the caches
        broadphase();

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

        float delta = timer()->deltaTime();

        m_world.view<Velocity, Gravity>().each(
            [=] (auto& velocity, auto& gravity) {
                if (!gravity.ground)
                    velocity += Vector2(0, 1000) * delta;
                velocity.Clamp(Vector2(), Vector2(1000, 2000));
            }
        );

        m_world.view<Position, Velocity>(exclude<Collider>).each(
            [=] (auto& position, auto& velocity) {
                position += velocity * delta;
            }
        );

        updateCollision();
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

        auto& pos = m_world.get<Position>(m_player);
        auto& size = m_world.get<Collider>(m_player);

        auto view = XMMatrixLookToLH(
            pos + size/2 - Vector3(x, y, 0),
            Vector3(0, 0, 1),
            Vector3(sin(-a), cos(-a), 0));

        m_spriteBatch->Begin(
            SpriteSortMode_Deferred,
            m_commonStates->AlphaBlend(),
            m_commonStates->LinearWrap(),
            m_commonStates->DepthDefault(),
            m_commonStates->CullNone(),
            nullptr, view);

        m_world.view<Sprite, Position>().each(
            [&] (const auto& sprite, const auto& position)
            {
                m_spriteBatch->Draw(sprite.image, position, nullptr, Colors::White, 0, Vector2(), 1, SpriteEffects_None, sprite.layerDepth);
            }
        );

        m_spriteBatch->End();

        context()->OMSetBlendState(m_commonStates->Opaque(), nullptr, 0xFFFFFFFF);
        context()->OMSetDepthStencilState(m_commonStates->DepthDefault(), 0);
        context()->RSSetState(m_commonStates->CullNone());
        m_debugBatch->drawScene(view);

        // draw player and other moveable objects
        for (auto& id : m_world.view<Position, Velocity, Collider, DebugBox>())
        {
            auto& pos = m_world.get<Position>(id);
            auto& size = m_world.get<Collider>(id);
            m_debugBatch->drawHollowSprite(pos, size, Vector4(1, 1, 1, 1), 0, view);
        }

        swapchain()->Present(0, 0);
    }
};

class LataleDoujin : public GameApplication
{
public:
    LataleDoujin() : GameApplication(_T("La Tale Doujin"), 1600, 900) { }

protected:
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

	LataleDoujin latale;

	if (!latale.init())
		return -1;

	return latale.run();
}