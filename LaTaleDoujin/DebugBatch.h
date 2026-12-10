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

    void putLine(Vector2 point1, Vector2 point2, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void putHollowRect(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void putSolidRect(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void clearScene();
    void updateScene();

    void drawScene(Matrix transform = DirectX::XMMatrixIdentity());
    void drawHollowSprite(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0, Matrix transform = DirectX::XMMatrixIdentity());
    void drawSolidSprite(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0, Matrix transform = DirectX::XMMatrixIdentity());

private:
    void prepare(Matrix transform, Vector4 color);

private:
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<ID3D11VertexShader> vertexShader_;
    ComPtr<ID3D11PixelShader> pixelShader_;
    ComPtr<ID3D11InputLayout> layout_;

    struct { Matrix MVP; Vector4 color; } constants_;
    ComPtr<ID3D11Buffer> constantBuffer_;

    std::vector<float> lines_;
    std::vector<float> solids_;
    ComPtr<ID3D11Buffer> lineBuffer_;
    ComPtr<ID3D11Buffer> solidBuffer_;
};

