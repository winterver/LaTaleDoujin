#include "GameApplication.h"
#include "GameScene.h"
#include "Registry.h"
#include "DebugBatch.h"
#include <WICTextureLoader.h>

#include "Registry.h"
#include <lua.hpp>

#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <iostream>
#include <ctime>

using namespace DirectX;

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

using Entity = int;
using Registry = Registry2<
    Position,
    Velocity,
    Collider,
    DebugBox,
    Oneway,
    Gravity,
    Player,
    Sprite
>;

struct Endpoint
{
    Entity ID;
    float Width;

    Endpoint(Registry& world, Entity id, bool start)
    {
        this->ID = id;
        Width = start ? 0 : world.Get<Collider>(id).x;
    }

    bool Start()
    {
        return !Width;
    }

    float Get(Registry& world, float delta)
    {
        auto& pos = world.Get<Position>(ID);
        if (!world.Has<Velocity>(ID))
            return pos.x + Width;

        float x = world.Get<Velocity>(ID).x * delta;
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

        if (World.Has<Velocity>(id))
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

        for (auto& e : Endpoints)
        {
            if (e.Start())
            {
                for (auto o : Active)
                {
                    // WARN: in entt, any functions that check existence of components is SLOW
                    // TODO: drop entt!
                    auto eMobile = World.Has<Velocity>(e.ID);
                    auto oMobile = World.Has<Velocity>(o);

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
            float time2 = SweptAABB(GetAABB(mobile), GetAABB(statik), World.Get<Velocity>(mobile) * delta, tmp);
            if (tmp.y >= 0 && World.Has<Oneway>(statik)) continue;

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
                float time2 = SweptAABB(GetAABB(mobile), GetAABB(statik), reject(World.Get<Velocity>(mobile), normal) * delta, tmp);
                if (tmp.y >= 0 && World.Has<Oneway>(statik)) continue;
                time = std::min(time2, time);
            }
        }

        auto& pos = World.Get<Position>(mobile);
        auto& vel = World.Get<Velocity>(mobile);
        pos += reject(vel, normal) * time * delta;
    }

    void UpdateEntityGround(Entity mobile, std::vector<Entity>& others)
    {
        for (auto statik : others)
        {
            Vector2 tmp;
            float time2 = SweptAABB(GetAABB(mobile), GetAABB(statik), Vector2(0, 100), tmp);
            if (World.Has<Gravity>(mobile))
            {
                auto& g = World.Get<Gravity>(mobile);
                auto& vel = World.Get<Velocity>(mobile);
                g.Ground = vel.y >= 0 && !time2 && tmp.y < 0;
                if (g.Ground) { vel = Vector2(); break; }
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
        auto& pos = World.Get<Position>(id);
        auto& col = World.Get<Collider>(id);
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
        lua_pushboolean(L, t->World.Get<Gravity>(t->Player).Ground);
        return 1;
    }
    static int la_setplayervelx(lua_State* L)
    {
        auto t = userdata(L);
        t->World.Get<Velocity>(t->Player).x = lua_tonumber(L, -1);
        return 0;
    }
    static int la_setplayervely(lua_State* L)
    {
        auto t = userdata(L);
        t->World.Get<Velocity>(t->Player).y = lua_tonumber(L, -1);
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

        auto ground1 = World.New();
        auto ground2 = World.New();
        auto ground3 = World.New();
        auto ground4 = World.New();
        World.Add<Position>(ground1, Position(0, 825));
        World.Add<Position>(ground2, Position(800, 660));
        World.Add<Position>(ground3, Position(1200, 50));
        World.Add<Position>(ground4, Position(-10, 0));
        World.Add<Collider>(ground1, Collider(1600, 50));
        World.Add<Collider>(ground2, Collider(800, 90));
        World.Add<Collider>(ground3, Collider(50, 800));
        World.Add<Collider>(ground4, Collider(10, 900));
        World.Add<DebugBox>(ground1, true);
        World.Add<DebugBox>(ground2);
        World.Add<DebugBox>(ground3);
        World.Add<Oneway>(ground2);

        for (int i = 0; i < 1000; i++)
        {
            auto e = World.New();
            World.Add<Position>(e, Position(-800, 0));
            World.Add<Collider>(e, Collider(1, 1));
        }

        auto iris1 = World.New();
        auto iris2 = World.New();
        World.Add<Position>(iris1, Position(0, 0));
        World.Add<Position>(iris2, Position(100, 100));
        World.Add<Sprite>(iris1, Iris.Get());
        World.Add<Sprite>(iris2, Iris.Get());

        Player = World.New();
        World.Add<Position>(Player, Position(200, -450));
        World.Add<Collider>(Player, Collider(64, 150));
        World.Add<Velocity>(Player);
        World.Add<DebugBox>(Player);
        World.Add<Gravity>(Player);
        World.Add<::Player>(Player);

        // build scene vertices
        for (auto id : World.View<Position, Collider, DebugBox>(Registry::Exclude<Velocity>))
        {
            auto& position = World.Get<Position>(id);
            auto& size = World.Get<Collider>(id);
            auto& debug = World.Get<DebugBox>(id);

            auto one = World.Has<Oneway>(id);
            auto color = one ? Vector4(0, 0, 1, 1) : Vector4(1, 1, 1, 1);
            if (debug.Solid)
                Debug->PutSolidRect(position, size, color);
            else
                Debug->PutHollowRect(position, size, color);
        }
        Debug->UpdateScene();

        // build endpoints
        for (auto id : World.View<Position, Collider>())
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

        /*
        World.View<Velocity, Gravity>().each(
            [delta] (auto& velocity, auto& gravity) {
                if (!gravity.Ground)
                    velocity += Vector2(0, 1000) * delta;
                auto v = Vector2(1000, 2000);
                velocity.Clamp(-v, v);
            }
        );
        */
        for (auto id : World.View<Velocity, Gravity>())
        {
            auto& velocity = World.Get<Velocity>(id);
            auto& gravity = World.Get<Gravity>(id);

            if (!gravity.Ground)
                velocity += Vector2(0, 1000) * delta;
            auto v = Vector2(1000, 2000);
            velocity.Clamp(-v, v);
        }

        for (auto id : World.View<Position, Velocity>(Registry::Exclude<Collider>))
        {
            auto& position = World.Get<Position>(id);
            auto& velocity = World.Get<Velocity>(id);
            position += velocity * delta;
        }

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

        auto& pos = World.Get<Position>(Player);
        auto& size = World.Get<Collider>(Player);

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

        for (auto id : World.View<Sprite, Position>())
        {
            auto& sprite = World.Get<Sprite>(id);
            auto& position = World.Get<Position>(id);
            SpriteBatch->Draw(sprite.Image, position, nullptr, Colors::White, 0, Vector2(), 1, SpriteEffects_None, sprite.LayerDepth);
        }

        SpriteBatch->End();

        Context->OMSetBlendState(CommonStates->Opaque(), nullptr, 0xFFFFFFFF);
        Context->OMSetDepthStencilState(CommonStates->DepthDefault(), 0);
        Context->RSSetState(CommonStates->CullNone());
        Debug->DrawScene(view);

        // draw player and other moveable objects
        for (auto id : World.View<Position, Velocity, Collider, DebugBox>())
        {
            auto& pos = World.Get<Position>(id);
            auto& size = World.Get<Collider>(id);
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
