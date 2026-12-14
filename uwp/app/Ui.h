// Dear ImGui on our D3D11 presenter, driven by Xbox pads and the keyboard. Owns the context, the font and the style.
#pragma once

#include "app/Presenter.h"
#include "core/InputMapper.h"

#include <imgui.h>

#include <string>
#include <vector>

namespace dusa {

class Ui {
public:
    bool init(Presenter&, const std::string& fontPath);
    void shutdown();

    // Once per display tick, before drawing any widgets. The pads feed ImGui's gamepad navigation (all of them at once).
    void newFrame(int width, int height, double deltaSeconds, const std::vector<PadState>& pads);
    void render();                       // draws the frame's widgets into the bound render target

    void key(ImGuiKey, bool down);       // keyboard
    float scale() const { return scale_; }   // 1.0 at 1080p

private:
    void applyScale(float s);
    bool ready_ = false;
    float scale_ = 0;
    ImGuiStyle base_;
    uint32_t prevButtons_ = 0;
};

} // namespace dusa
