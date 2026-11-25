#include "GameApplication.h"
#include "GameScene.h"
#include <WICTextureLoader.h>
#include <SimpleMath.h>

#include "entt.hpp"
#include "DebugBatch.h"

#include <unordered_map>
#include <unordered_set>
#include <map>
#include <set>
#include <chrono>
#include <iostream>
#include <ctime>
#include <tchar.h>

using namespace DirectX;
using namespace DirectX::SimpleMath;
using Key = Keyboard::Keys;

struct Position : Vector2 { using Vector2::Vector2; };
struct Velocity : Vector2 { using Vector2::Vector2; };
struct Collider : Vector2 { using Vector2::Vector2; };
struct DebugBox { bool IsSolid{}; };

struct Oneway { int _dummy; };
struct Gravity { bool IsGrounded{}; };
struct Player {};

struct Sprite {
    ID3D11ShaderResourceView* Image{};
    float LayerDepth{};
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
    entt::entity Entity;
    float Width;

    Endpoint(entt::registry& world, entt::entity entity, bool isstart)
    {
        Entity = entity;
        Width = isstart ? 0 : world.get<Collider>(Entity).x;
    }

    bool IsStart()
    {
        return bool(Width);
    }

    float GetX(entt::registry& world, float delta)
    {
        auto position = world.get<Position>(Entity);
        auto velocity = world.try_get<Velocity>(Entity);
        if (!velocity) return position.x + Width;

        float x = velocity->x * delta;
        if ((x < 0 && IsStart()) || (x > 0 && !IsStart()))
            return position.x + Width + x;
        return position.x + Width;
    }
};

static bool insertion_sort_changed(entt::registry& world, std::vector<Endpoint>& endpoints, float delta)
{
    bool changed = false;
    auto first = endpoints.begin();
    auto last = endpoints.end();

    auto comp = [&] (Endpoint& l, Endpoint& r)
    {
        return l.GetX(world, delta) < r.GetX(world, delta);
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

static Vector2 Reject(Vector2 V, Vector2 N)
{
    return V - V.Dot(N) * N;
}

class TestScene : public GameScene
{
public:
    TestScene(GameApplication* game) : GameScene(game) { }

protected:
    unique_ptr<DebugBatch> mDebugBatch;
    ComPtr<ID3D11ShaderResourceView> mIrisTexture;
    entt::registry mWorld;
    entt::entity mPlayer{};

    std::vector<Endpoint> mEndpoints;
    std::unordered_map<entt::entity, std::vector<entt::entity>> mPairs;
    std::unordered_set<entt::entity> mActive;

    decltype(mPairs)& BroadPhase()
    {
        static bool first = true;
        bool changed;

        if (first)
        {
            first = false;
            changed = true;
            std::sort(mEndpoints.begin(), mEndpoints.end(),
                [&] (Endpoint& l, Endpoint& r)
                {
                    return l.GetX(mWorld, 0) < r.GetX(mWorld, 0);
                }
            );
        }
        else
        {
            changed = insertion_sort_changed(mWorld, mEndpoints, Timer()->DeltaTime());
        }

        if (!changed)
            return mPairs;

        for (auto& [_, vec] : mPairs)
        {
            vec.clear();
        }

        mActive.clear();

        for (auto& e : mEndpoints)
        {
            if (e.IsStart())
            {
                for (auto o : mActive)
                {
                    bool eIsMobile = mWorld.try_get<Velocity>(e.Entity);
                    bool oIsMobile = mWorld.try_get<Velocity>(o);

                    if (eIsMobile == oIsMobile)
                        continue;

                    entt::entity mobile = eIsMobile ? e.Entity : o;
                    entt::entity statik = eIsMobile ? o : e.Entity;

                    mPairs[mobile].push_back(statik);
                }
                mActive.insert(e.Entity);
            }
            else
            {
                mActive.erase(e.Entity);
            }
        }

        return mPairs;
    }

    AABB GetAABB(entt::entity entity)
    {
        auto& position = mWorld.get<Position>(entity);
        auto& collider = mWorld.get<Collider>(entity);
        return AABB{position.x, position.y, collider.x, collider.y};
    }

    void UpdateEntityCollision(entt::entity mobile, std::vector<entt::entity>& others)
    {
        float delta = Timer()->DeltaTime();
        float time = 1.0f;
        Vector2 normal;

        // find the least collision time
        for (auto statik : others)
        {
            Vector2 tmp;
            float time2 = SweptAABB(GetAABB(mobile), GetAABB(statik), mWorld.get<Velocity>(mobile) * delta, tmp);
            if (tmp.y >= 0 && mWorld.try_get<Oneway>(statik)) continue;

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
                float time2 = SweptAABB(GetAABB(mobile), GetAABB(statik), Reject(mWorld.get<Velocity>(mobile), normal) * delta, tmp);
                if (tmp.y >= 0 && mWorld.try_get<Oneway>(statik)) continue;
                time = min(time2, time);
            }
        }

        auto& position = mWorld.get<Position>(mobile);
        auto& velocity = mWorld.get<Velocity>(mobile);
        position += Reject(velocity, normal) * time * delta;
    }

    void UpdateCollision()
    {
        for (auto& [mobile, others] : BroadPhase())
        {
            UpdateEntityCollision(mobile, others);
        }
    }

    void InitScene() override
    {
        GameScene::InitScene();

        mDebugBatch = make_unique<DebugBatch>(Device());

        ThrowIfFailed(CreateWICTextureFromFile(Device(), nullptr, _T("Resource/IRIS.PNG"), nullptr, &mIrisTexture));

        auto ground1 = mWorld.create();
        auto ground2 = mWorld.create();
        auto ground3 = mWorld.create();
        auto ground4 = mWorld.create();
        mWorld.emplace<Position>(ground1, Position(0, 825));
        mWorld.emplace<Position>(ground2, Position(800, 660));
        mWorld.emplace<Position>(ground3, Position(1200, 50));
        mWorld.emplace<Position>(ground4, Position(-10, 0));
        mWorld.emplace<Collider>(ground1, Collider(1600, 50));
        mWorld.emplace<Collider>(ground2, Collider(800, 90));
        mWorld.emplace<Collider>(ground3, Collider(50, 800));
        mWorld.emplace<Collider>(ground4, Collider(10, 900));
        mWorld.emplace<DebugBox>(ground1, true);
        mWorld.emplace<DebugBox>(ground2);
        mWorld.emplace<DebugBox>(ground3);
        mWorld.emplace<Oneway>(ground2);

        for (int i = 0; i < 1000; i++)
        {
            auto e = mWorld.create();
            mWorld.emplace<Position>(e, Position(-800, 0));
            mWorld.emplace<Collider>(e, Collider(1, 1));
        }

        auto iris1 = mWorld.create();
        auto iris2 = mWorld.create();
        mWorld.emplace<Position>(iris1, Position(0, 0));
        mWorld.emplace<Position>(iris2, Position(100, 100));
        mWorld.emplace<Sprite>(iris1, mIrisTexture.Get());
        mWorld.emplace<Sprite>(iris2, mIrisTexture.Get());

        mPlayer = mWorld.create();
        mWorld.emplace<Position>(mPlayer, Position(200, -450));
        mWorld.emplace<Collider>(mPlayer, Collider(64, 150));
        mWorld.emplace<Velocity>(mPlayer);
        mWorld.emplace<DebugBox>(mPlayer);
        mWorld.emplace<Gravity>(mPlayer);
        mWorld.emplace<Player>(mPlayer);

        // build scene vertices
        mWorld.view<Position, Collider, DebugBox>(entt::exclude<Velocity>).each(
            [&] (const auto& entity, const auto& position, const auto& size, const auto& debug)
            {
                auto ptr = mWorld.try_get<Oneway>(entity);
                auto color = ptr ? Vector4(0, 0, 1, 1) : Vector4(1, 1, 1, 1);
                if (debug.IsSolid)
                    mDebugBatch->PutSolidRect(position, size, color);
                else
                    mDebugBatch->PutHollowRect(position, size, color);
            }
        );
        mDebugBatch->UpdateScene();

        // build endpoints
        for (auto entity : mWorld.view<Position, Collider>())
        {
            mEndpoints.push_back(Endpoint(mWorld, entity, true));
            mEndpoints.push_back(Endpoint(mWorld, entity, false));

            if (mWorld.try_get<Velocity>(entity))
                mPairs[entity] = {};
        }

        // build the caches
        BroadPhase();

        // prevent large delta time at initial frame
        Timer()->Sync();
    }

    void UpdateScene() override
    {
        GameScene::UpdateScene();

        /*
        mPlayer->Update();
        if (mGame->IsKeyDown(Key::Right)) { mPlayer->MoveRight(); }
        if (mGame->IsKeyDown(Key::Left)) { mPlayer->MoveLeft(); }
        if (mGame->IsKeyHit(Key::Space)) { mPlayer->Jump(mGame->IsKeyDown(Key::Down)); }

        mPhysicsSystem->Update(Timer()->DeltaTime());
        */

        float delta = Timer()->DeltaTime();

        mWorld.view<Velocity, Gravity>().each(
            [=] (auto& velocity, auto& gravity) {
                if (!gravity.IsGrounded)
                    velocity += Vector2(0, 1000) * delta;
                velocity.Clamp(Vector2(), Vector2(1000, 2000));
            }
        );

        mWorld.view<Position, Velocity>(entt::exclude<Collider>).each(
            [=] (auto& position, auto& velocity) {
                position += velocity * delta;
            }
        );

        UpdateCollision();
    }

    void DrawScene() override
    {
        GameScene::DrawScene();

        Context()->ClearRenderTargetView(RenderTargetView(), Colors::CornflowerBlue);
        Context()->ClearDepthStencilView(DepthStencilView(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

        static float a = 0;
        //a += Timer()->DeltaTime();

        float cx = 1600 / 2;
        float cy = 900 / 2;

        float x = cx * cos(a) - cy * sin(a);
        float y = cx * sin(a) + cy * cos(a);

        auto& position = mWorld.get<Position>(mPlayer);
        auto& size = mWorld.get<Collider>(mPlayer);

        auto view = XMMatrixLookToLH(
            position + size/2 - Vector3(x, y, 0),
            Vector3(0, 0, 1),
            Vector3(sin(-a), cos(-a), 0));

        mSpriteBatch->Begin(
            SpriteSortMode_Deferred,
            mCommonStates->AlphaBlend(),
            mCommonStates->LinearWrap(),
            mCommonStates->DepthDefault(),
            mCommonStates->CullNone(),
            nullptr, view);

        mWorld.view<Sprite, Position>().each(
            [&] (const auto& sprite, const auto& position)
            {
                mSpriteBatch->Draw(sprite.Image, position, nullptr, Colors::White, 0, Vector2(), 1, SpriteEffects_None, sprite.LayerDepth);
            }
        );

        mSpriteBatch->End();

        Context()->OMSetBlendState(mCommonStates->Opaque(), nullptr, 0xFFFFFFFF);
        Context()->OMSetDepthStencilState(mCommonStates->DepthDefault(), 0);
        Context()->RSSetState(mCommonStates->CullNone());
        mDebugBatch->DrawScene(view);

        // draw player and other moveable objects
        for (auto& entity : mWorld.view<Position, Velocity, Collider, DebugBox>())
        {
            auto& position = mWorld.get<Position>(entity);
            auto& size = mWorld.get<Collider>(entity);
            mDebugBatch->DrawHollowSprite(position, size, Vector4(1, 1, 1, 1), 0, view);
        }

        SwapChain()->Present(0, 0);
    }
};

class LaTaleDoujin : public GameApplication
{
public:
    LaTaleDoujin() : GameApplication(_T("La Tale Doujin"), 1600, 900) { }

protected:
    void InitScene() override
    {
        GameApplication::InitScene();
        ChangeScene(make_unique<TestScene>(this));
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

	if (!latale.Init())
		return -1;

	return latale.Run();
}