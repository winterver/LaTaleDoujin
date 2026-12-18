#include "GameApplication.h"
#include "GameScene.h"
#include "DebugBatch.h"
#include <WICTextureLoader.h>

#include "entt.hpp"
#include <lua.hpp>

#include <unordered_map>
#include <unordered_set>
#include <iostream>
#include <ctime>
#include <chrono>

using namespace DirectX;

using Registry = entt::registry;
using Entity = entt::entity;
using entt::exclude;

struct Position : Vector2 { using Vector2::Vector2; };
struct Velocity : Vector2 { using Vector2::Vector2; };
struct Collider : Vector2 { using Vector2::Vector2; };
struct DebugBox { bool Solid{}; };

struct Oneway { int _Dummy; };
struct Gravity { bool Ground{}; };
struct Player {};

struct Sprite {
    ID3D11ShaderResourceView* Image{};
    float LayerDepth{};
};

struct Endpoint
{
    Entity ID;
    float Width;

    Endpoint(Registry& world, Entity id, bool start)
    {
        this->ID = id;
        Width = start ? 0 : world.get<Collider>(id).x;
    }

    bool Start()
    {
        return !Width;
    }

    float Get(Registry& world, float delta)
    {
        auto pos = world.get<Position>(ID);
        if (!world.all_of<Velocity>(ID))
            return pos.x + Width;

        float x = world.get<Velocity>(ID).x * delta;
        if ((x < 0 && Start()) || (x > 0 && !Start()))
            return pos.x + Width + x;
        return pos.x + Width;
    }
};

class Physics
{
public:
    Physics(Registry& world, SysTimer* timer)
        : World(world), Timer(timer) { }

    void AddEntity(Entity id)
    {
        Endpoints.push_back(Endpoint(World, id, true));
        Endpoints.push_back(Endpoint(World, id, false));

        if (World.all_of<Velocity>(id))
            Pairs[id] = {};
    }

    void Prepare()
    {
        if (First)
            Broadphase();
    }

    void UpdateCollision()
    {
        for (auto& [mobile, others] : Broadphase())
        {
            UpdateEntityCollision(mobile, others);
        }

        for (auto& [mobile, others] : Broadphase())
        {
            UpdateEntityGround(mobile, others);
        }
    }

private:
    Registry& World;
    SysTimer* Timer;

    std::unordered_map<Entity, std::vector<Entity>> Pairs;
    std::unordered_set<Entity> Active;
    std::vector<Endpoint> Endpoints;
    bool First = true;

    decltype(Pairs)& Broadphase()
    {
        bool changed;

        if (First)
        {
            First = false;
            changed = true;
            std::sort(Endpoints.begin(), Endpoints.end(),
                [&](Endpoint& l, Endpoint& r)
                {
                    return l.Get(World, 0) < r.Get(World, 0);
                }
            );
        }
        else
        {
            changed = InsertionSort(World, Endpoints, Timer->DeltaTime);
        }

        if (!changed)
            return Pairs;

        for (auto& [_, vec] : Pairs)
        {
            vec.clear();
        }

        Active.clear();

        auto b = std::chrono::high_resolution_clock::now();
        auto a = b - b;

        for (auto& e : Endpoints)
        {
            if (e.Start())
            {
                for (auto o : Active)
                {
                    // WARN: in entt, any functions that check existence of components is SLOW
                    // TODO: drop entt!
                    auto t = std::chrono::high_resolution_clock::now();
                    auto eMobile = World.try_get<Velocity>(e.ID);
                    auto oMobile = World.try_get<Velocity>(o);
                    a += std::chrono::high_resolution_clock::now() - t;

                    if (eMobile == oMobile)
                        continue;

                    Entity mobile = eMobile ? e.ID : o;
                    Entity statik = eMobile ? o : e.ID;

                    Pairs[mobile].push_back(statik);
                }
                Active.insert(e.ID);
            }
            else
            {
                Active.erase(e.ID);
            }
        }

        std::cout << a << "\n";

        return Pairs;
    }

    void UpdateEntityCollision(Entity mobile, std::vector<Entity>& others)
    {
        float delta = Timer->DeltaTime;
        float time = 1.0f;
        Vector2 normal;

        // find the least collision time
        for (auto statik : others)
        {
            Vector2 tmp;
            float time2 = SweptAABB(GetAABB(mobile), GetAABB(statik), World.get<Velocity>(mobile) * delta, tmp);
            if (tmp.y >= 0 && World.all_of<Oneway>(statik)) continue;

            if (time2)
                time = std::min(time2, time);
            else
                normal = tmp;
        }

        if (normal.LengthSquared())
        {
            time = 1.0f;
            for (auto statik : others)
            {
                Vector2 tmp;
                float time2 = SweptAABB(GetAABB(mobile), GetAABB(statik), reject(World.get<Velocity>(mobile), normal) * delta, tmp);
                if (tmp.y >= 0 && World.all_of<Oneway>(statik)) continue;
                time = std::min(time2, time);
            }
        }

        auto& pos = World.get<Position>(mobile);
        auto& vel = World.get<Velocity>(mobile);
        pos += reject(vel, normal) * time * delta;
    }

    void UpdateEntityGround(Entity mobile, std::vector<Entity>& others)
    {
        for (auto statik : others)
        {
            Vector2 tmp;
            float time2 = SweptAABB(GetAABB(mobile), GetAABB(statik), Vector2(0, 100), tmp);
            if (Gravity* g = World.try_get<Gravity>(mobile))
            {
                auto& vel = World.get<Velocity>(mobile);
                g->Ground = vel.y >= 0 && !time2 && tmp.y < 0;
                if (g->Ground) { vel = Vector2(); break; }
            }
        }
    }

private:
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
            normal = Vector2();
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

        entryTime = std::max(xEntry, yEntry);
        exitTime  = std::min(xExit, yExit);

        if (entryTime > exitTime || (xEntry < 0 && yEntry < 0) || xEntry > 1.0f || yEntry > 1.0f)
        {
            normal = Vector2();
            return 1.0f;
        }

        if (xEntry > yEntry)
            normal = Vector2(xInvEntry < 0 ? 1.0f : -1.0f, 0.0f);
        else
            normal = Vector2(0.0f, yInvEntry < 0 ? 1.0f : -1.0f);

        return entryTime;
    }

    static bool InsertionSort(Registry& world, std::vector<Endpoint>& endpoints, float delta)
    {
        bool changed = false;
        auto first = endpoints.begin();
        auto last = endpoints.end();

        auto comp = [&] (Endpoint& l, Endpoint& r)
        {
            return l.Get(world, delta) < r.Get(world, delta);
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

    AABB GetAABB(Entity id)
    {
        auto& pos = World.get<Position>(id);
        auto& col = World.get<Collider>(id);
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
    using GameScene::GameScene;

protected:
    std::unique_ptr<DebugBatch> Debug;
    ComPtr<ID3D11ShaderResourceView> Iris;
    std::unique_ptr<Physics> Phys;

    Registry World;
    Entity Player{};

    lua_State* L;
    static TestScene* userdata(lua_State* L)
    {
        lua_getglobal(L, "la");
        lua_getfield(L, -1, "_userdata");
        auto t = (TestScene*)lua_touserdata(L, -1);
        lua_pop(L, 2);
        return t;
    }
    static int la_keydown(lua_State* L)
    {
        auto t = userdata(L);
        DXKey key = (DXKey)lua_tointeger(L, -1);
        lua_pushboolean(L, t->Keyboard->GetState().IsKeyDown(key));
        return 1;
    }
    static int la_keyhit(lua_State* L)
    {
        auto t = userdata(L);
        DXKey key = (DXKey)lua_tointeger(L, -1);
        lua_pushboolean(L, t->Tracker->IsKeyPressed(key));
        return 1;
    }
    static int la_playeronground(lua_State* L)
    {
        auto t = userdata(L);
        lua_pushboolean(L, t->World.get<Gravity>(t->Player).Ground);
        return 1;
    }
    static int la_setplayervelx(lua_State* L)
    {
        auto t = userdata(L);
        t->World.get<Velocity>(t->Player).x = lua_tonumber(L, -1);
        return 0;
    }
    static int la_setplayervely(lua_State* L)
    {
        auto t = userdata(L);
        t->World.get<Velocity>(t->Player).y = lua_tonumber(L, -1);
        return 0;
    }
    static constexpr luaL_Reg lalib[] = {
        { "keydown", la_keydown },
        { "keyhit", la_keyhit },
        { "playeronground", la_playeronground },
        { "setplayervelx", la_setplayervelx },
        { "setplayervely", la_setplayervely },
        { nullptr, nullptr },
    };

    void InitScene() override
    {
        Debug = std::make_unique<DebugBatch>(Device);

        CreateWICTextureFromFile(Device, nullptr, _T("Resource/IRIS.PNG"), nullptr, &Iris);

        Phys = std::make_unique<Physics>(World, Timer);

        L = luaL_newstate();
        luaL_newlib(L, lalib);
        lua_pushlightuserdata(L, this);
        lua_setfield(L, -2, "_userdata");
        lua_setglobal(L, "la");

        luaL_dofile(L, "Resource/player.lua"); // #1

        auto ground1 = World.create();
        auto ground2 = World.create();
        auto ground3 = World.create();
        auto ground4 = World.create();
        World.emplace<Position>(ground1, Position(0, 825));
        World.emplace<Position>(ground2, Position(800, 660));
        World.emplace<Position>(ground3, Position(1200, 50));
        World.emplace<Position>(ground4, Position(-10, 0));
        World.emplace<Collider>(ground1, Collider(1600, 50));
        World.emplace<Collider>(ground2, Collider(800, 90));
        World.emplace<Collider>(ground3, Collider(50, 800));
        World.emplace<Collider>(ground4, Collider(10, 900));
        World.emplace<DebugBox>(ground1, true);
        World.emplace<DebugBox>(ground2);
        World.emplace<DebugBox>(ground3);
        World.emplace<Oneway>(ground2);

        for (int i = 0; i < 1000; i++)
        {
            auto e = World.create();
            World.emplace<Position>(e, Position(-800, 0));
            World.emplace<Collider>(e, Collider(1, 1));
        }

        auto iris1 = World.create();
        auto iris2 = World.create();
        World.emplace<Position>(iris1, Position(0, 0));
        World.emplace<Position>(iris2, Position(100, 100));
        World.emplace<Sprite>(iris1, Iris.Get());
        World.emplace<Sprite>(iris2, Iris.Get());

        Player = World.create();
        World.emplace<Position>(Player, Position(200, -450));
        World.emplace<Collider>(Player, Collider(64, 150));
        World.emplace<Velocity>(Player);
        World.emplace<DebugBox>(Player);
        World.emplace<Gravity>(Player);
        World.emplace<::Player>(Player);

        // build scene vertices
        World.view<Position, Collider, DebugBox>(exclude<Velocity>).each(
            [&] (const auto& id, const auto& position, const auto& size, const auto& debug)
            {
                auto one = World.all_of<Oneway>(id);
                auto color = one ? Vector4(0, 0, 1, 1) : Vector4(1, 1, 1, 1);
                if (debug.Solid)
                    Debug->PutSolidRect(position, size, color);
                else
                    Debug->PutHollowRect(position, size, color);
            }
        );
        Debug->UpdateScene();

        // build endpoints
        for (auto id : World.view<Position, Collider>())
        {
            Phys->AddEntity(id);
        }

        // build caches
        Phys->Prepare();

        // prevent large delta time at initial frame
        Timer->Synchronize();
    }

    void UpdateScene() override
    {
        lua_pushvalue(L, 1); // #1
        lua_pcall(L, 0, 0, 0);

        float delta = Timer->DeltaTime;

        World.view<Velocity, Gravity>().each(
            [=] (auto& velocity, auto& gravity) {
                if (!gravity.Ground)
                    velocity += Vector2(0, 1000) * delta;
                auto v = Vector2(1000, 2000);
                velocity.Clamp(-v, v);
            }
        );

        World.view<Position, Velocity>(exclude<Collider>).each(
            [=] (auto& position, auto& velocity) {
                position += velocity * delta;
            }
        );

        Phys->UpdateCollision();
    }

    void DrawScene() override
    {
        Context->ClearRenderTargetView(RenderTargetView, Colors::CornflowerBlue);
        Context->ClearDepthStencilView(DepthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

        static float a = 0;
        //a += Timer()->DeltaTime();

        float cx = 1600 / 2;
        float cy = 900 / 2;

        float x = cx * cos(a) - cy * sin(a);
        float y = cx * sin(a) + cy * cos(a);

        auto& pos = World.get<Position>(Player);
        auto& size = World.get<Collider>(Player);

        auto view = XMMatrixLookToLH(
            Vector3(pos + size/2) - Vector3(x, y, 0),
            Vector3(0, 0, 1),
            Vector3(sin(-a), cos(-a), 0));

        SpriteBatch->Begin(
            SpriteSortMode_Deferred,
            CommonStates->AlphaBlend(),
            CommonStates->LinearWrap(),
            CommonStates->DepthDefault(),
            CommonStates->CullNone(),
            nullptr, view);

        World.view<Sprite, Position>().each(
            [&] (const auto& sprite, const auto& position)
            {
                SpriteBatch->Draw(sprite.Image, position, nullptr, Colors::White, 0, Vector2(), 1, SpriteEffects_None, sprite.LayerDepth);
            }
        );

        SpriteBatch->End();

        Context->OMSetBlendState(CommonStates->Opaque(), nullptr, 0xFFFFFFFF);
        Context->OMSetDepthStencilState(CommonStates->DepthDefault(), 0);
        Context->RSSetState(CommonStates->CullNone());
        Debug->DrawScene(view);

        // draw player and other moveable objects
        for (auto& id : World.view<Position, Velocity, Collider, DebugBox>())
        {
            auto& pos = World.get<Position>(id);
            auto& size = World.get<Collider>(id);
            Debug->DrawHollowSprite(pos, size, Vector4(1, 1, 1, 1), 0, view);
        }

        Swapchain->Present(0, 0);
    }
};

class LaTaleDoujin : public GameApplication
{
public:
    LaTaleDoujin()
        : GameApplication(_T("La Tale Doujin"), 1600, 900)
    { }

private:
    void InitScene() override
    {
        GameApplication::InitScene();
        ChangeScene(std::make_unique<TestScene>(this));
    }
};

#include <crtdbg.h>

extern "C"
{
    // Prioritize NVIDIA and AMD GPUs over others.
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 0x00000001;
}

#ifndef NDEBUG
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
