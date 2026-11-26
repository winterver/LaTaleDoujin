#pragma once
#include <d3d11_1.h>
#include "utility.h"
#include <SimpleMath.h>
#include <vector>

using namespace DirectX::SimpleMath;

class debug_batch
{
public:
    debug_batch(ID3D11Device* device);

    void put_line(Vector2 point1, Vector2 point2, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void put_hollow_rect(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void put_solid_rect(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0);
    void clear_scene();
    void update_scene();

    void draw_scene(Matrix transform = DirectX::XMMatrixIdentity());
    void draw_hollow_sprite(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0, Matrix transform = DirectX::XMMatrixIdentity());
    void draw_solid_sprite(Vector2 position, Vector2 size, Vector4 color = Vector4(1, 1, 1, 1), float depth = 0, Matrix transform = DirectX::XMMatrixIdentity());

private:
    void prepare(Matrix transform, Vector4 color);

private:
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<ID3D11VertexShader> vertex_shader_;
    ComPtr<ID3D11PixelShader> pixel_shader_;
    ComPtr<ID3D11InputLayout> layout_;

    struct { Matrix MVP; Vector4 Color; } constants_;
    ComPtr<ID3D11Buffer> constant_buffer_;

    std::vector<float> lines_;
    std::vector<float> solids_;
    ComPtr<ID3D11Buffer> line_buffer_;
    ComPtr<ID3D11Buffer> solid_buffer_;
};

