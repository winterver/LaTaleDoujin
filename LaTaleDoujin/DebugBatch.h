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
    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<ID3D11VertexShader> m_vertexShader;
    ComPtr<ID3D11PixelShader> m_pixelShader;
    ComPtr<ID3D11InputLayout> m_layout;

    struct Buffer { Matrix MVP; Vector4 color; };

    Buffer m_constants;
    std::vector<float> m_lines;
    std::vector<float> m_solids;

    ComPtr<ID3D11Buffer> m_constantBuffer;
    ComPtr<ID3D11Buffer> m_lineBuffer;
    ComPtr<ID3D11Buffer> m_solidBuffer;
};

