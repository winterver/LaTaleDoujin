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

    CD3D11_BUFFER_DESC bufferDesc(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);

    Device = device;
    Device->GetImmediateContext(&Context);

    ThrowIfFailed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "VSMain", "vs_5_0", 0, 0, &vertexBlob, nullptr));
    ThrowIfFailed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "PSMain", "ps_5_0", 0, 0, &pixelBlob, nullptr));
    ThrowIfFailed(device->CreateVertexShader(vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), nullptr, &VertexShader));
    ThrowIfFailed(device->CreatePixelShader(pixelBlob->GetBufferPointer(), pixelBlob->GetBufferSize(), nullptr, &PixelShader));
    ThrowIfFailed(device->CreateInputLayout(layoutDesc, ARRAYSIZE(layoutDesc), vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), &Layout));
    ThrowIfFailed(device->CreateBuffer(&bufferDesc, nullptr, &ConstantBuffer));

    PutHollowRect(Vector2(0, 0), Vector2(1, 1));
    PutSolidRect(Vector2(0, 0), Vector2(1, 1));
    UpdateScene();
}

void DebugBatch::PutLine(Vector2 point1, Vector2 point2, Vector4 color, float depth)
{
    Lines.push_back(point1.x); Lines.push_back(point1.y); Lines.push_back(depth);
    Lines.push_back(color.x); Lines.push_back(color.y); Lines.push_back(color.z); Lines.push_back(color.w);
    Lines.push_back(point2.x); Lines.push_back(point2.y); Lines.push_back(depth);
    Lines.push_back(color.x); Lines.push_back(color.y); Lines.push_back(color.z); Lines.push_back(color.w);
}

void DebugBatch::PutHollowRect(Vector2 position, Vector2 size, Vector4 color, float depth)
{
    PutLine(position, position+Vector2(size.x, 0), color, depth);
    PutLine(position+Vector2(size.x, 0), position+size, color, depth);
    PutLine(position+size, position+Vector2(0, size.y), color, depth);
    PutLine(position+Vector2(0, size.y), position, color, depth);
}

void DebugBatch::PutSolidRect(Vector2 position, Vector2 size, Vector4 color, float depth)
{
    Solids.push_back(position.x); Solids.push_back(position.y); Solids.push_back(depth);
    Solids.push_back(color.x); Solids.push_back(color.y); Solids.push_back(color.z); Solids.push_back(color.w);
    Solids.push_back(position.x+size.x); Solids.push_back(position.y); Solids.push_back(depth);
    Solids.push_back(color.x); Solids.push_back(color.y); Solids.push_back(color.z); Solids.push_back(color.w);
    Solids.push_back(position.x+size.x); Solids.push_back(position.y+size.y); Solids.push_back(depth);
    Solids.push_back(color.x); Solids.push_back(color.y); Solids.push_back(color.z); Solids.push_back(color.w);

    Solids.push_back(position.x+size.x); Solids.push_back(position.y+size.y); Solids.push_back(depth);
    Solids.push_back(color.x); Solids.push_back(color.y); Solids.push_back(color.z); Solids.push_back(color.w);
    Solids.push_back(position.x); Solids.push_back(position.y+size.y); Solids.push_back(depth);
    Solids.push_back(color.x); Solids.push_back(color.y); Solids.push_back(color.z); Solids.push_back(color.w);
    Solids.push_back(position.x); Solids.push_back(position.y); Solids.push_back(depth);
    Solids.push_back(color.x); Solids.push_back(color.y); Solids.push_back(color.z); Solids.push_back(color.w);
}

void DebugBatch::ClearScene()
{
    LineBuffer.Reset();
    SolidBuffer.Reset();
    Lines.clear();
    Solids.clear();

    PutHollowRect(Vector2(0, 0), Vector2(1, 1));
    PutSolidRect(Vector2(0, 0), Vector2(1, 1));
    UpdateScene();
}

void DebugBatch::UpdateScene()
{
    {
        CD3D11_BUFFER_DESC desc(Lines.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { Lines.data(), 0, 0 };
        ThrowIfFailed(Device->CreateBuffer(&desc, &data, &LineBuffer));
    }

    {
        CD3D11_BUFFER_DESC desc(Solids.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { Solids.data(), 0, 0 };
        ThrowIfFailed(Device->CreateBuffer(&desc, &data, &SolidBuffer));
    }
}

void DebugBatch::DrawScene(Matrix transform)
{
    if (!LineBuffer && !SolidBuffer)
        return;

    Prepare(transform, Vector4(1, 1, 1, 1));

    UINT stride = 28;
    UINT offset = 0;
    D3D11_BUFFER_DESC desc;

    LineBuffer->GetDesc(&desc);
    int count = desc.ByteWidth / 28;

    if (count > 8)
    {
        Context->IASetVertexBuffers(0, 1, LineBuffer.GetAddressOf(), &stride, &offset);
        Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        Context->Draw(count - 8, 8);
    }

    SolidBuffer->GetDesc(&desc);
    count = desc.ByteWidth / 28;

    if (count > 6)
    {
        Context->IASetVertexBuffers(0, 1, SolidBuffer.GetAddressOf(), &stride, &offset);
        Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        Context->Draw(count - 6, 6);
    }
}

void DebugBatch::DrawHollowSprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    Prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    Context->IASetVertexBuffers(0, 1, LineBuffer.GetAddressOf(), &stride, &offset);
    Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    Context->Draw(8, 0);
}

void DebugBatch::DrawSolidSprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    Prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    Context->IASetVertexBuffers(0, 1, SolidBuffer.GetAddressOf(), &stride, &offset);
    Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    Context->Draw(6, 0);
}

void DebugBatch::Prepare(Matrix transform, Vector4 color)
{
    UINT numViewports = 1;
    D3D11_VIEWPORT viewport;
    Context->RSGetViewports(&numViewports, &viewport);

    Matrix view = XMMatrixOrthographicOffCenterLH(0, viewport.Width, viewport.Height, 0, 0, 1);
    Constants.MVP = (transform * view).Transpose();
    Constants.Color = color;

    D3D11_MAPPED_SUBRESOURCE map;
    ThrowIfFailed(Context->Map(ConstantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &map));
    CopyMemory(map.pData, &Constants, sizeof(Constants));
    Context->Unmap(ConstantBuffer.Get(), 0);

    Context->IASetInputLayout(Layout.Get());
    Context->VSSetShader(VertexShader.Get(), nullptr, 0);
    Context->PSSetShader(PixelShader.Get(), nullptr, 0);
    Context->VSSetConstantBuffers(0, 1, ConstantBuffer.GetAddressOf());
}
