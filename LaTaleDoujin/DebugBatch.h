#pragma once
#include <d3d11_1.h>
#include "utility.h"
#include <SimpleMath.h>
#include <vector>

using namespace DirectX::SimpleMath;

class DebugBatch
{
public:
    DebugBatch(ID3D11Device* device);

    void PutLine(Vector2 point1, Vector2 point2, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void PutHollowRect(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void PutSolidRect(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void ClearScene();
    void UpdateScene();

    void DrawScene(Matrix transform = DirectX::XMMatrixIdentity());
    void DrawHollowSprite(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0, Matrix transform = DirectX::XMMatrixIdentity());
    void DrawSolidSprite(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0, Matrix transform = DirectX::XMMatrixIdentity());

private:
    void Prepare(Matrix transform, Vector4 color);

private:
    ComPtr<ID3D11Device> Device;
    ComPtr<ID3D11DeviceContext> Context;
    ComPtr<ID3D11VertexShader> VertexShader;
    ComPtr<ID3D11PixelShader> PixelShader;
    ComPtr<ID3D11InputLayout> Layout;

    struct Buffer { Matrix MVP; Vector4 Color; };

    Buffer Constants;
    std::vector<float> Lines;
    std::vector<float> Solids;

    ComPtr<ID3D11Buffer> ConstantBuffer;
    ComPtr<ID3D11Buffer> LineBuffer;
    ComPtr<ID3D11Buffer> SolidBuffer;
};

