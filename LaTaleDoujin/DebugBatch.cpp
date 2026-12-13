#include "DebugBatch.h"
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

    CD3D11_BUFFER_DESC bufferDesc(sizeof(constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);

    this->device = device;
    this->device->GetImmediateContext(&context);

    ThrowIfFailed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "VSMain", "vs_5_0", 0, 0, &vertexBlob, nullptr));
    ThrowIfFailed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "PSMain", "ps_5_0", 0, 0, &pixelBlob, nullptr));
    ThrowIfFailed(device->CreateVertexShader(vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), nullptr, &vertexShader));
    ThrowIfFailed(device->CreatePixelShader(pixelBlob->GetBufferPointer(), pixelBlob->GetBufferSize(), nullptr, &pixelShader));
    ThrowIfFailed(device->CreateInputLayout(layoutDesc, ARRAYSIZE(layoutDesc), vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), &layout));
    ThrowIfFailed(device->CreateBuffer(&bufferDesc, nullptr, &constantBuffer));

    putHollowRect(Vector2(0, 0), Vector2(1, 1));
    putSolidRect(Vector2(0, 0), Vector2(1, 1));
    updateScene();
}

void DebugBatch::putLine(Vector2 point1, Vector2 point2, Vector4 color, float depth)
{
    lines.push_back(point1.x); lines.push_back(point1.y); lines.push_back(depth);
    lines.push_back(color.x); lines.push_back(color.y); lines.push_back(color.z); lines.push_back(color.w);
    lines.push_back(point2.x); lines.push_back(point2.y); lines.push_back(depth);
    lines.push_back(color.x); lines.push_back(color.y); lines.push_back(color.z); lines.push_back(color.w);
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
    solids.push_back(position.x); solids.push_back(position.y); solids.push_back(depth);
    solids.push_back(color.x); solids.push_back(color.y); solids.push_back(color.z); solids.push_back(color.w);
    solids.push_back(position.x+size.x); solids.push_back(position.y); solids.push_back(depth);
    solids.push_back(color.x); solids.push_back(color.y); solids.push_back(color.z); solids.push_back(color.w);
    solids.push_back(position.x+size.x); solids.push_back(position.y+size.y); solids.push_back(depth);
    solids.push_back(color.x); solids.push_back(color.y); solids.push_back(color.z); solids.push_back(color.w);

    solids.push_back(position.x+size.x); solids.push_back(position.y+size.y); solids.push_back(depth);
    solids.push_back(color.x); solids.push_back(color.y); solids.push_back(color.z); solids.push_back(color.w);
    solids.push_back(position.x); solids.push_back(position.y+size.y); solids.push_back(depth);
    solids.push_back(color.x); solids.push_back(color.y); solids.push_back(color.z); solids.push_back(color.w);
    solids.push_back(position.x); solids.push_back(position.y); solids.push_back(depth);
    solids.push_back(color.x); solids.push_back(color.y); solids.push_back(color.z); solids.push_back(color.w);
}

void DebugBatch::clearScene()
{
    lineBuffer.Reset();
    solidBuffer.Reset();
    lines.clear();
    solids.clear();

    putHollowRect(Vector2(0, 0), Vector2(1, 1));
    putSolidRect(Vector2(0, 0), Vector2(1, 1));
    updateScene();
}

void DebugBatch::updateScene()
{
    {
        CD3D11_BUFFER_DESC desc(lines.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { lines.data(), 0, 0 };
        ThrowIfFailed(device->CreateBuffer(&desc, &data, &lineBuffer));
    }

    {
        CD3D11_BUFFER_DESC desc(solids.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { solids.data(), 0, 0 };
        ThrowIfFailed(device->CreateBuffer(&desc, &data, &solidBuffer));
    }
}

void DebugBatch::drawScene(Matrix transform)
{
    if (!lineBuffer && !solidBuffer)
        return;

    prepare(transform, Vector4(1, 1, 1, 1));

    UINT stride = 28;
    UINT offset = 0;
    D3D11_BUFFER_DESC desc;

    lineBuffer->GetDesc(&desc);
    int count = desc.ByteWidth / 28;

    if (count > 8)
    {
        context->IASetVertexBuffers(0, 1, lineBuffer.GetAddressOf(), &stride, &offset);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        context->Draw(count - 8, 8);
    }

    solidBuffer->GetDesc(&desc);
    count = desc.ByteWidth / 28;

    if (count > 6)
    {
        context->IASetVertexBuffers(0, 1, solidBuffer.GetAddressOf(), &stride, &offset);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->Draw(count - 6, 6);
    }
}

void DebugBatch::drawHollowSprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    context->IASetVertexBuffers(0, 1, lineBuffer.GetAddressOf(), &stride, &offset);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    context->Draw(8, 0);
}

void DebugBatch::drawSolidSprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    context->IASetVertexBuffers(0, 1, solidBuffer.GetAddressOf(), &stride, &offset);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->Draw(6, 0);
}

void DebugBatch::prepare(Matrix transform, Vector4 color)
{
    UINT numViewports = 1;
    D3D11_VIEWPORT viewport;
    context->RSGetViewports(&numViewports, &viewport);

    Matrix view = XMMatrixOrthographicOffCenterLH(0, viewport.Width, viewport.Height, 0, 0, 1);
    constants.MVP = (transform * view).Transpose();
    constants.color = color;

    D3D11_MAPPED_SUBRESOURCE map;
    ThrowIfFailed(context->Map(constantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &map));
    CopyMemory(map.pData, &constants, sizeof(constants));
    context->Unmap(constantBuffer.Get(), 0);

    context->IASetInputLayout(layout.Get());
    context->VSSetShader(vertexShader.Get(), nullptr, 0);
    context->PSSetShader(pixelShader.Get(), nullptr, 0);
    context->VSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());
}
