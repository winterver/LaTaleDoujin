using Vortice.Direct3D11;
using Vortice.Mathematics;

using MyDXLibrary;
using System;

namespace LaTaleDoujin;

public class LaTaleDoujin : GameApplication
{
    public LaTaleDoujin() : base("La Tale Doujin", 1600, 900)
    { }

    protected override void InitScene()
    {
        base.InitScene();
        ChangeScene(new TestScene(this));
    }
}

class TestScene : GameScene, IDisposable
{
    private SpriteBatch _spriteBatch;
    private ID3D11ShaderResourceView _irisTexture;

    public void Dispose()
    {
        _irisTexture?.Dispose();
        _spriteBatch?.Dispose();
    }

    public TestScene(GameApplication app) : base(app)
    { }

    protected override void InitScene()
    {
        _spriteBatch = new SpriteBatch(Context);
        _irisTexture = Utility.CreateTextureFromFile(Device, null, "Resource/IRIS.PNG");
    }

    protected override void DrawScene()
    {
        Context.ClearRenderTargetView(RenderTargetView, Colors.CornflowerBlue);
        Context.ClearDepthStencilView(DepthStencilView, DepthStencilClearFlags.Depth | DepthStencilClearFlags.Stencil, 1.0f, 0);

        _spriteBatch.Draw(_irisTexture);

        SwapChain.Present(0, 0);
    }
}