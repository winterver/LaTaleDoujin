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

    CD3D11_BUFFER_DESC bufferDesc(sizeof(m_constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);

    m_device = device;
    m_device->GetImmediateContext(&m_context);

    ThrowIfFailed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "VSMain", "vs_5_0", 0, 0, &vertexBlob, nullptr));
    ThrowIfFailed(D3DCompile(source, sizeof(source), nullptr, nullptr, nullptr, "PSMain", "ps_5_0", 0, 0, &pixelBlob, nullptr));
    ThrowIfFailed(device->CreateVertexShader(vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), nullptr, &m_vertexShader));
    ThrowIfFailed(device->CreatePixelShader(pixelBlob->GetBufferPointer(), pixelBlob->GetBufferSize(), nullptr, &m_pixelShader));
    ThrowIfFailed(device->CreateInputLayout(layoutDesc, ARRAYSIZE(layoutDesc), vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), &m_layout));
    ThrowIfFailed(device->CreateBuffer(&bufferDesc, nullptr, &m_constantBuffer));

    putHollowRect(Vector2(0, 0), Vector2(1, 1));
    putSolidRect(Vector2(0, 0), Vector2(1, 1));
    updateScene();
}

void DebugBatch::putLine(Vector2 point1, Vector2 point2, Vector4 color, float depth)
{
    m_lines.push_back(point1.x); m_lines.push_back(point1.y); m_lines.push_back(depth);
    m_lines.push_back(color.x); m_lines.push_back(color.y); m_lines.push_back(color.z); m_lines.push_back(color.w);
    m_lines.push_back(point2.x); m_lines.push_back(point2.y); m_lines.push_back(depth);
    m_lines.push_back(color.x); m_lines.push_back(color.y); m_lines.push_back(color.z); m_lines.push_back(color.w);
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
    m_solids.push_back(position.x); m_solids.push_back(position.y); m_solids.push_back(depth);
    m_solids.push_back(color.x); m_solids.push_back(color.y); m_solids.push_back(color.z); m_solids.push_back(color.w);
    m_solids.push_back(position.x+size.x); m_solids.push_back(position.y); m_solids.push_back(depth);
    m_solids.push_back(color.x); m_solids.push_back(color.y); m_solids.push_back(color.z); m_solids.push_back(color.w);
    m_solids.push_back(position.x+size.x); m_solids.push_back(position.y+size.y); m_solids.push_back(depth);
    m_solids.push_back(color.x); m_solids.push_back(color.y); m_solids.push_back(color.z); m_solids.push_back(color.w);

    m_solids.push_back(position.x+size.x); m_solids.push_back(position.y+size.y); m_solids.push_back(depth);
    m_solids.push_back(color.x); m_solids.push_back(color.y); m_solids.push_back(color.z); m_solids.push_back(color.w);
    m_solids.push_back(position.x); m_solids.push_back(position.y+size.y); m_solids.push_back(depth);
    m_solids.push_back(color.x); m_solids.push_back(color.y); m_solids.push_back(color.z); m_solids.push_back(color.w);
    m_solids.push_back(position.x); m_solids.push_back(position.y); m_solids.push_back(depth);
    m_solids.push_back(color.x); m_solids.push_back(color.y); m_solids.push_back(color.z); m_solids.push_back(color.w);
}

void DebugBatch::clearScene()
{
    m_lineBuffer.Reset();
    m_solidBuffer.Reset();
    m_lines.clear();
    m_solids.clear();

    putHollowRect(Vector2(0, 0), Vector2(1, 1));
    putSolidRect(Vector2(0, 0), Vector2(1, 1));
    updateScene();
}

void DebugBatch::updateScene()
{
    {
        CD3D11_BUFFER_DESC desc(m_lines.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { m_lines.data(), 0, 0 };
        ThrowIfFailed(m_device->CreateBuffer(&desc, &data, &m_lineBuffer));
    }

    {
        CD3D11_BUFFER_DESC desc(m_solids.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA data = { m_solids.data(), 0, 0 };
        ThrowIfFailed(m_device->CreateBuffer(&desc, &data, &m_solidBuffer));
    }
}

void DebugBatch::drawScene(Matrix transform)
{
    if (!m_lineBuffer && !m_solidBuffer)
        return;

    prepare(transform, Vector4(1, 1, 1, 1));

    UINT stride = 28;
    UINT offset = 0;
    D3D11_BUFFER_DESC desc;

    m_lineBuffer->GetDesc(&desc);
    int count = desc.ByteWidth / 28;

    if (count > 8)
    {
        m_context->IASetVertexBuffers(0, 1, m_lineBuffer.GetAddressOf(), &stride, &offset);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        m_context->Draw(count - 8, 8);
    }

    m_solidBuffer->GetDesc(&desc);
    count = desc.ByteWidth / 28;

    if (count > 6)
    {
        m_context->IASetVertexBuffers(0, 1, m_solidBuffer.GetAddressOf(), &stride, &offset);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->Draw(count - 6, 6);
    }
}

void DebugBatch::drawHollowSprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    m_context->IASetVertexBuffers(0, 1, m_lineBuffer.GetAddressOf(), &stride, &offset);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    m_context->Draw(8, 0);
}

void DebugBatch::drawSolidSprite(Vector2 position, Vector2 size, Vector4 color, float depth, Matrix transform)
{
    Matrix scale = XMMatrixScalingFromVector(Vector3(size.x, size.y, 1));
    Matrix translation = XMMatrixTranslationFromVector(Vector3(position.x, position.y, depth));
    prepare(scale * translation * transform, color);

    UINT stride = 28;
    UINT offset = 0;

    m_context->IASetVertexBuffers(0, 1, m_solidBuffer.GetAddressOf(), &stride, &offset);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->Draw(6, 0);
}

void DebugBatch::prepare(Matrix transform, Vector4 color)
{
    UINT numViewports = 1;
    D3D11_VIEWPORT viewport;
    m_context->RSGetViewports(&numViewports, &viewport);

    Matrix view = XMMatrixOrthographicOffCenterLH(0, viewport.Width, viewport.Height, 0, 0, 1);
    m_constants.MVP = (transform * view).Transpose();
    m_constants.color = color;

    D3D11_MAPPED_SUBRESOURCE map;
    ThrowIfFailed(m_context->Map(m_constantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &map));
    CopyMemory(map.pData, &m_constants, sizeof(m_constants));
    m_context->Unmap(m_constantBuffer.Get(), 0);

    m_context->IASetInputLayout(m_layout.Get());
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
}
