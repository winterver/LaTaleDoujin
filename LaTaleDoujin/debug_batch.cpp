#include "debug_batch.h"
#include "utility.h"
#include <d3dcompiler.h>

using namespace DirectX;

debug_batch::debug_batch(ID3D11Device* device)
{
    ComPtr<ID3DBlob> vertex_blob;
    ComPtr<ID3DBlob> pixel_blob;

    const char source[] = R"(
        struct PSInput
        {
            float4 Position : SV_POSITION;
            float4 Color : COLOR;
        };

        cbuffer Constants : register(b0)
        {
            matrix MVP;
            float4 Color;
        }

        PSInput VSMain(float3 position : POSITION, float4 color : COLOR)
        {
            PSInput result;

            result.Position = mul(float4(position, 1), MVP);
            result.Color = color * Color;

            return result;
        }

        float4 PSMain(PSInput input) : SV_TARGET
        {
            return input.Color;
        }
    )";

    const D3D11_INPUT_ELEMENT_DESC layout_desc[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    CD3D11_BUFFER_DESC buffer_desc(sizeof(constants_), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);

    device_ = device;
    device_->GetImmediateContext(&context_);

    throw_if_failed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "VSMain", "vs_5_0", 0, 0, &vertex_blob, nullptr));
    throw_if_failed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "PSMain", "ps_5_0", 0, 0, &pixel_blob, nullptr));
    throw_if_failed(device->CreateVertexShader(vertex_blob->GetBufferPointer(), vertex_blob->GetBufferSize(), nullptr, &vertex_shader_));
    throw_if_failed(device->CreatePixelShader(pixel_blob->GetBufferPointer(), pixel_blob->GetBufferSize(), nullptr, &pixel_shader_));
    throw_if_failed(device->CreateInputLayout(layout_desc, ARRAYSIZE(layout_desc), vertex_blob->GetBufferPointer(), vertex_blob->GetBufferSize(), &layout_));
    throw_if_failed(device->CreateBuffer(&buffer_desc, nullptr, &constant_buffer_));

    put_hollow_rect(Vector2(0, 0), Vector2(1, 1));
    put_solid_rect(Vector2(0, 0), Vector2(1, 1));
    update_scene();
}

void debug_batch::put_line(Vector2 point1, Vector2 point2, Vector4 color, float depth)
{
    lines_.push_back(point1.x); lines_.push_back(point1.y); lines_.push_back(depth);
    lines_.push_back(color.x); lines_.push_back(color.y); lines_.push_back(color.z); lines_.push_back(color.w);
    lines_.push_back(point2.x); lines_.push_back(point2.y); lines_.push_back(depth);
    lines_.push_back(color.x); lines_.push_back(color.y); lines_.push_back(color.z); lines_.push_back(color.w);
}

void debug_batch::put_hollow_rect(Vector2 position, Vector2 size, Vector4 color, float depth)
{
    put_line(position, position+Vector2(size.x, 0), color, depth);
    put_line(position+Vector2(size.x, 0), position+size, color, depth);
    put_line(position+size, position+Vector2(0, size.y), color, depth);
    put_line(position+Vector2(0, size.y), position, color, depth);
}

void debug_batch::put_solid_rect(Vector2 position, Vector2 size, Vector4 color, float depth)
{
    solids_.push_back(position.x); solids_.push_back(position.y); solids_.push_back(depth);
    solids_.push_back(color.x); solids_.push_back(color.y); solids_.push_back(color.z); solids_.push_back(color.w);
    solids_.push_back(position.x+size.x); solids_.push_back(position.y); solids_.push_back(depth);
    solids_.push_back(color.x); solids_.push_back(color.y); solids_.push_back(color.z); solids_.push_back(color.w);
    solids_.push_back(position.x+size.x); solids_.push_back(position.y+size.y); solids_.push_back(depth);
    solids_.push_back(color.x); solids_.push_back(color.y); solids_.push_back(color.z); solids_.push_back(color.w);

    solids_.push_back(position.x+size.x); solids_.push_back(position.y+size.y); solids_.push_back(depth);
    solids_.push_back(color.x); solids_.push_back(color.y); solids_.push_back(color.z); solids_.push_back(color.w);
    solids_.push_back(position.x); solids_.push_back(position.y+size.y); solids_.push_back(depth);
    solids_.push_back(color.x); solids_.push_back(color.y); solids_.push_back(color.z); solids_.push_back(color.w);
    solids_.push_back(position.x); solids_.push_back(position.y); solids_.push_back(depth);
    solids_.push_back(color.x); solids_.push_back(color.y); solids_.push_back(color.z); solids_.push_back(color.w);
}

void debug_batch::clear_scene()
{
    line_buffer_.Reset();
    solid_buffer_.Reset();
    lines_.clear();
    solids_.clear();

    put_hollow_rect(Vector2(0, 0), Vector2(1, 1));
    put_solid_rect(Vector2(0, 0), Vector2(1, 1));
    update_scene();
}

void debug_batch::update_scene()
{
    {
        CD3D11_BUFFER_DESC desc(lines_.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { lines_.data(), 0, 0 };
        throw_if_failed(device_->CreateBuffer(&desc, &data, &line_buffer_));
    }

    {
        CD3D11_BUFFER_DESC desc(solids_.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { solids_.data(), 0, 0 };
        throw_if_failed(device_->CreateBuffer(&desc, &data, &solid_buffer_));
    }
}

void debug_batch::draw_scene(Matrix transform)
{
    if (!line_buffer_ && !solid_buffer_)
        return;

    prepare(transform, Vector4(1, 1, 1, 1));

    UINT stride = 28;
    UINT offset = 0;
    D3D11_BUFFER_DESC desc;

    line_buffer_->GetDesc(&desc);
    int count = desc.ByteWidth / 28;

    if (count > 8)
    {
        context_->IASetVertexBuffers(0, 1, line_buffer_.GetAddressOf(), &stride, &offset);
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        context_->Draw(count - 8, 8);
    }

    solid_buffer_->GetDesc(&desc);
    count = desc.ByteWidth / 28;

    if (count > 6)
    {
        context_->IASetVertexBuffers(0, 1, solid_buffer_.GetAddressOf(), &stride, &offset);
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context_->Draw(count - 6, 6);
    }
}

void debug_batch::draw_hollow_sprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    context_->IASetVertexBuffers(0, 1, line_buffer_.GetAddressOf(), &stride, &offset);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    context_->Draw(8, 0);
}

void debug_batch::draw_solid_sprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    context_->IASetVertexBuffers(0, 1, solid_buffer_.GetAddressOf(), &stride, &offset);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->Draw(6, 0);
}

void debug_batch::prepare(Matrix transform, Vector4 color)
{
    UINT num_viewports = 1;
    D3D11_VIEWPORT viewport;
    context_->RSGetViewports(&num_viewports, &viewport);

    Matrix view = XMMatrixOrthographicOffCenterLH(0, viewport.Width, viewport.Height, 0, 0, 1);
    constants_.MVP = (transform * view).Transpose();
    constants_.Color = color;

    D3D11_MAPPED_SUBRESOURCE map;
    throw_if_failed(context_->Map(constant_buffer_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &map));
    CopyMemory(map.pData, &constants_, sizeof(constants_));
    context_->Unmap(constant_buffer_.Get(), 0);

    context_->IASetInputLayout(layout_.Get());
    context_->VSSetShader(vertex_shader_.Get(), nullptr, 0);
    context_->PSSetShader(pixel_shader_.Get(), nullptr, 0);
    context_->VSSetConstantBuffers(0, 1, constant_buffer_.GetAddressOf());
}
