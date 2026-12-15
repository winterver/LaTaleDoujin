using System;
using System.Numerics;
using Vortice.D3DCompiler;
using Vortice.Direct3D11;

namespace MyDXLibrary;

public class SpriteBatch : IDisposable
{
    private static readonly string _source = """
        struct PSInput
        {
            float4 Position : SV_POSITION;
            float2 UV       : TEXCOORD0;
        };

        static const float3 vertices[6] =
        {
            float3(0, 1, 0),
            float3(0, 0, 0),
            float3(1, 0, 0),
            float3(0, 1, 0),
            float3(1, 0, 0),
            float3(1, 1, 0),
        };

        static const float2 texcoords[6] =
        {
            float2(0, 1),
            float2(0, 0),
            float2(1, 0),
            float2(0, 1),
            float2(1, 0),
            float2(1, 1),
        };

        cbuffer _1 : register(b0)
        {
            matrix MVP;
        }

        PSInput VSMain(uint id : SV_VertexID)
        {
            PSInput result;

            result.Position = mul(float4(vertices[id], 1), MVP);
            result.UV = texcoords[id];

            return result;
        }

        Texture2D tex : register(t0);
        SamplerState smp : register(s0);

        float4 PSMain(PSInput input) : SV_TARGET
        {
            return tex.Sample(smp, input.UV);
        }
    """;

    private ID3D11DeviceContext _context;
    private ID3D11VertexShader _vertexShader;
    private ID3D11PixelShader _pixelShader;
    private ID3D11Buffer _constantBuffer;

    public void Dispose()
    {
        _constantBuffer?.Dispose();
        _pixelShader?.Dispose();
        _vertexShader?.Dispose();
    }

    public SpriteBatch(ID3D11DeviceContext context)
    {
        _context = context;
        var vs = Compiler.Compile(_source, "VSMain", null, "vs_5_0");
        var ps = Compiler.Compile(_source, "PSMain", null, "ps_5_0");
        _vertexShader = _context.Device.CreateVertexShader(vs.Span);
        _pixelShader = _context.Device.CreatePixelShader(ps.Span);
        _constantBuffer = _context.Device.CreateBuffer(new(64, BindFlags.ConstantBuffer, ResourceUsage.Dynamic, CpuAccessFlags.Write));
    }

    public void Draw(ID3D11ShaderResourceView texture)
    {
        _prepare(texture, new(), Matrix4x4.Identity, 0);
        _context.Draw(6, 0);
    }

    private void _prepare(ID3D11ShaderResourceView texture, Vector2 position, Matrix4x4 transform, float depth)
    {
        var viewport = _context.RSGetViewport();
        var (w, h) = Utility.GetTextureSize(texture);
        var projection = Matrix4x4.CreateOrthographicOffCenterLeftHanded(0, viewport.Width, viewport.Height, 0, 0, 1);
        var translation = Matrix4x4.CreateTranslation(new Vector3(position.X, position.Y, depth));
        var scale = Matrix4x4.CreateScale(new Vector3(w, h, 1));
        var mvp = scale * translation * transform * projection;

        var map = _context.Map(_constantBuffer, MapMode.WriteDiscard);
        unsafe
        {
            *(Matrix4x4*)map.DataPointer = Matrix4x4.Transpose(mvp);
        }
        _context.Unmap(_constantBuffer);

        _context.VSSetShader(_vertexShader);
        _context.PSSetShader(_pixelShader);
        _context.PSSetShaderResource(0, texture);
        _context.VSSetConstantBuffer(0, _constantBuffer);
        _context.PSSetConstantBuffer(0, _constantBuffer);
    }
}