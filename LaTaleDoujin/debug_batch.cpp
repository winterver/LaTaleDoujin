#include "debug_batch.h"
#include "utility.h"
#include <d3dcompiler.h>

using namespace DirectX;

DebugBatch::DebugBatch(ID3D11Device* device)
{
    ComPtr<ID3DBlob> vertexBlob;
    ComPtr<ID3DBlob> pixelBlob;

    const char source[] = R"(
        struct PSInput
        {
            float4 position : SV_POSITION;
            float4 color : COLOR;
        };

        cbuffer constants : register(b0)
        {
            matrix MVP;
            float4 spriteColor;
        }

        PSInput VSMain(float3 position : POSITION, float4 color : COLOR)
        {
            PSInput result;

            result.position = mul(float4(position, 1), MVP);
            result.color = color * spriteColor;

            return result;
        }

        float4 PSMain(PSInput input) : SV_TARGET
        {
            return input.color;
        }
    )";

    const D3D11_INPUT_ELEMENT_DESC layoutDesc[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    CD3D11_BUFFER_DESC bufferDesc(sizeof(constants_), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);

    device_ = device;
    device_->GetImmediateContext(&context_);

    ThrowIfFailed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "VSMain", "vs_5_0", 0, 0, &vertexBlob, nullptr));
    ThrowIfFailed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "PSMain", "ps_5_0", 0, 0, &pixelBlob, nullptr));
    ThrowIfFailed(device->CreateVertexShader(vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), nullptr, &vertexShader_));
    ThrowIfFailed(device->CreatePixelShader(pixelBlob->GetBufferPointer(), pixelBlob->GetBufferSize(), nullptr, &pixelShader_));
    ThrowIfFailed(device->CreateInputLayout(layoutDesc, ARRAYSIZE(layoutDesc), vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), &layout_));
    ThrowIfFailed(device->CreateBuffer(&bufferDesc, nullptr, &constantBuffer_));

    putHollowRect(Vector2(0, 0), Vector2(1, 1));
    putSolidRect(Vector2(0, 0), Vector2(1, 1));
    updateScene();
}

void DebugBatch::putLine(Vector2 point1, Vector2 point2, Vector4 color, float depth)
{
    lines_.push_back(point1.x); lines_.push_back(point1.y); lines_.push_back(depth);
    lines_.push_back(color.x); lines_.push_back(color.y); lines_.push_back(color.z); lines_.push_back(color.w);
    lines_.push_back(point2.x); lines_.push_back(point2.y); lines_.push_back(depth);
    lines_.push_back(color.x); lines_.push_back(color.y); lines_.push_back(color.z); lines_.push_back(color.w);
}

void DebugBatch::putHollowRect(Vector2 position, Vector2 size, Vector4 color, float depth)
{
    putLine(position, position+Vector2(size.x, 0), color, depth);
    putLine(position+Vector2(size.x, 0), position+size, color, depth);
    putLine(position+size, position+Vector2(0, size.y), color, depth);
    putLine(position+Vector2(0, size.y), position, color, depth);
}

void DebugBatch::putSolidRect(Vector2 position, Vector2 size, Vector4 color, float depth)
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

void DebugBatch::clearScene()
{
    lineBuffer_.Reset();
    solidBuffer_.Reset();
    lines_.clear();
    solids_.clear();

    putHollowRect(Vector2(0, 0), Vector2(1, 1));
    putSolidRect(Vector2(0, 0), Vector2(1, 1));
    updateScene();
}

void DebugBatch::updateScene()
{
    {
        CD3D11_BUFFER_DESC desc(lines_.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { lines_.data(), 0, 0 };
        ThrowIfFailed(device_->CreateBuffer(&desc, &data, &lineBuffer_));
    }

    {
        CD3D11_BUFFER_DESC desc(solids_.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { solids_.data(), 0, 0 };
        ThrowIfFailed(device_->CreateBuffer(&desc, &data, &solidBuffer_));
    }
}

void DebugBatch::drawScene(Matrix transform)
{
    if (!lineBuffer_ && !solidBuffer_)
        return;

    prepare(transform, Vector4(1, 1, 1, 1));

    UINT stride = 28;
    UINT offset = 0;
    D3D11_BUFFER_DESC desc;

    lineBuffer_->GetDesc(&desc);
    int count = desc.ByteWidth / 28;

    if (count > 8)
    {
        context_->IASetVertexBuffers(0, 1, lineBuffer_.GetAddressOf(), &stride, &offset);
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        context_->Draw(count - 8, 8);
    }

    solidBuffer_->GetDesc(&desc);
    count = desc.ByteWidth / 28;

    if (count > 6)
    {
        context_->IASetVertexBuffers(0, 1, solidBuffer_.GetAddressOf(), &stride, &offset);
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context_->Draw(count - 6, 6);
    }
}

void DebugBatch::drawHollowSprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    context_->IASetVertexBuffers(0, 1, lineBuffer_.GetAddressOf(), &stride, &offset);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    context_->Draw(8, 0);
}

void DebugBatch::drawSolidSprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    context_->IASetVertexBuffers(0, 1, solidBuffer_.GetAddressOf(), &stride, &offset);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->Draw(6, 0);
}

void DebugBatch::prepare(Matrix transform, Vector4 color)
{
    UINT numViewports = 1;
    D3D11_VIEWPORT viewport;
    context_->RSGetViewports(&numViewports, &viewport);

    Matrix view = XMMatrixOrthographicOffCenterLH(0, viewport.Width, viewport.Height, 0, 0, 1);
    constants_.MVP = (transform * view).Transpose();
    constants_.color = color;

    D3D11_MAPPED_SUBRESOURCE map;
    ThrowIfFailed(context_->Map(constantBuffer_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &map));
    CopyMemory(map.pData, &constants_, sizeof(constants_));
    context_->Unmap(constantBuffer_.Get(), 0);

    context_->IASetInputLayout(layout_.Get());
    context_->VSSetShader(vertexShader_.Get(), nullptr, 0);
    context_->PSSetShader(pixelShader_.Get(), nullptr, 0);
    context_->VSSetConstantBuffers(0, 1, constantBuffer_.GetAddressOf());
}
