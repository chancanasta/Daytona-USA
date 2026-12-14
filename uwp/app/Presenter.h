// Direct3D 11 presentation of the game picture to a CoreWindow swap chain.
#pragma once

#include "core/Overlay.h"
#include "core/Pacing.h" // Rect

#include <d3d11.h>
#include <dxgi1_2.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/base.h>

#include <cstdint>
#include <string>
#include <vector>

namespace dusa {

class Presenter {
public:
    bool init(const winrt::Windows::UI::Core::CoreWindow& window, std::string& err);
    int width() const { return w_; }   // back buffer, pixels
    int height() const { return h_; }
    // One frame: beginFrame (resize if the window changed, bind and clear the back buffer to black), then any of drawGame /
    // drawOverlay, UI drawing through context(), and endFrame (optionally capturing the back buffer, then present with vsync).
    // endFrame returns false if the device was lost.
    bool beginFrame();
    // Uploads `pixels` (srcW x srcH, 0xAARRGGBB) and draws them into `rect` (back-buffer pixels). dim 0..1 darkens the picture.
    bool drawGame(const uint32_t* pixels, int srcW, int srcH, const Rect& rect, bool smoothing, bool crt, float dim = 0.f);
    // The speed overlay at the top left, 1:1 in window pixels.
    bool drawOverlay(const OverlayImage&);
    bool endFrame(std::vector<uint32_t>* capture = nullptr);   // capture: the finished back buffer (w x h, 0xAARRGGBB)

    ID3D11Device* device() const { return dev_.get(); }
    ID3D11DeviceContext* context() const { return ctx_.get(); }

private:
    bool resizeIfNeeded();
    bool makeTexture(int w, int h);
    void capture(std::vector<uint32_t>&);
    void bindPipeline();
    bool makeTarget();
    void backBufferPixels(int& w, int& h) const;

    winrt::Windows::UI::Core::CoreWindow window_{nullptr};
    winrt::com_ptr<ID3D11Device> dev_;
    winrt::com_ptr<ID3D11DeviceContext> ctx_;
    winrt::com_ptr<IDXGISwapChain1> swap_;
    winrt::com_ptr<ID3D11RenderTargetView> rtv_;
    winrt::com_ptr<ID3D11VertexShader> vs_;
    winrt::com_ptr<ID3D11PixelShader> ps_;
    winrt::com_ptr<ID3D11Buffer> cb_;
    winrt::com_ptr<ID3D11SamplerState> point_, linear_;
    winrt::com_ptr<ID3D11RasterizerState> raster_;
    winrt::com_ptr<ID3D11Texture2D> tex_;
    winrt::com_ptr<ID3D11ShaderResourceView> srv_;
    winrt::com_ptr<ID3D11Texture2D> ovTex_;
    winrt::com_ptr<ID3D11ShaderResourceView> ovSrv_;
    winrt::com_ptr<ID3D11BlendState> blend_;
    int w_ = 0, h_ = 0, texW_ = 0, texH_ = 0, ovW_ = 0, ovH_ = 0;
};

} // namespace dusa
