#include "GameApplication.h"
#include "GameScene.h"
#include <WICTextureLoader.h>
#include <SimpleMath.h>

#include "entt.hpp"
#include "DebugBatch.h"

#include <iostream>
#include <tchar.h>

using namespace DirectX;
using namespace DirectX::SimpleMath;
using Key = Keyboard::Keys;

struct Position : Vector2 { using Vector2::Vector2; };
struct Velocity : Vector2 { using Vector2::Vector2; };
struct BoxCollider : Vector2 { using Vector2::Vector2; };
struct DebugBox { bool IsSolid{}; };

struct Oneway { int _dummy; };
struct Gravity {};
struct Player {};

struct Sprite {
    ID3D11ShaderResourceView* Image{};
    float LayerDepth{};
};

class TestScene : public GameScene
{
public:
    TestScene(GameApplication* game) : GameScene(game) { }

protected:
    unique_ptr<DebugBatch> mDebugBatch;
    ComPtr<ID3D11ShaderResourceView> mIrisTexture;
    entt::registry mWorld;
    entt::entity mPlayer{};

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
        mWorld.emplace<BoxCollider>(ground1, BoxCollider(1600, 50));
        mWorld.emplace<BoxCollider>(ground2, BoxCollider(800, 90));
        mWorld.emplace<BoxCollider>(ground3, BoxCollider(50, 800));
        mWorld.emplace<BoxCollider>(ground4, BoxCollider(10, 900));
        mWorld.emplace<DebugBox>(ground1, true);
        mWorld.emplace<DebugBox>(ground2);
        mWorld.emplace<DebugBox>(ground3);
        mWorld.emplace<Oneway>(ground2);

        auto iris1 = mWorld.create();
        auto iris2 = mWorld.create();
        mWorld.emplace<Position>(iris1, Position(0, 0));
        mWorld.emplace<Position>(iris2, Position(100, 100));
        mWorld.emplace<Sprite>(iris1, mIrisTexture.Get());
        mWorld.emplace<Sprite>(iris2, mIrisTexture.Get());

        mPlayer = mWorld.create();
        mWorld.emplace<Position>(mPlayer, Position(200, 450));
        mWorld.emplace<BoxCollider>(mPlayer, BoxCollider(64, 150));
        mWorld.emplace<Velocity>(mPlayer);
        mWorld.emplace<Gravity>(mPlayer);
        mWorld.emplace<Player>(mPlayer);

        mWorld.view<Position, BoxCollider, DebugBox>().each(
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

        auto position = mWorld.get<Position>(mPlayer);
        auto size = mWorld.get<BoxCollider>(mPlayer);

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

        // draw player
        mDebugBatch->DrawHollowSprite(position, size, Vector4(1, 1, 1, 1), 0, view);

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