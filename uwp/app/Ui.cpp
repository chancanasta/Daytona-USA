#include "app/Ui.h"

#include "backends/imgui_impl_dx11.h"

#include <algorithm>
#include <cmath>

namespace dusa {
namespace {

void styleColours(ImGuiStyle& s) {
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = {1.f, 1.f, 1.f, 1.f};
    c[ImGuiCol_TextDisabled] = {0.62f, 0.68f, 0.80f, 1.f};
    c[ImGuiCol_WindowBg] = {0.f, 0.f, 0.f, 0.f};
    c[ImGuiCol_Button] = {0.10f, 0.20f, 0.45f, 0.92f};
    c[ImGuiCol_ButtonHovered] = {0.88f, 0.20f, 0.10f, 1.f};
    c[ImGuiCol_ButtonActive] = {1.f, 0.72f, 0.05f, 1.f};
    c[ImGuiCol_Header] = {0.10f, 0.20f, 0.45f, 0.92f};
    c[ImGuiCol_HeaderHovered] = {0.88f, 0.20f, 0.10f, 1.f};
    c[ImGuiCol_HeaderActive] = {1.f, 0.72f, 0.05f, 1.f};
    c[ImGuiCol_NavCursor] = {1.f, 1.f, 1.f, 1.f};
    c[ImGuiCol_FrameBg] = {0.07f, 0.12f, 0.28f, 0.95f};
}

} // namespace

bool Ui::init(Presenter& p, const std::string& fontPath) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;   // menus read the pad keys directly (Screens.cpp): no ImGui spatial navigation
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;

    ImGuiStyle& st = ImGui::GetStyle();
    ImGui::StyleColorsDark(&st);
    styleColours(st);
    st.WindowBorderSize = 0.f;
    st.FrameRounding = 6.f; st.FramePadding = {14.f, 10.f}; st.ItemSpacing = {14.f, 14.f};
    st.ScrollbarSize = 0.f;
    st.FontSizeBase = 30.f;
    base_ = st;

    if (!io.Fonts->AddFontFromFileTTF(fontPath.c_str())) io.Fonts->AddFontDefault();
    if (!ImGui_ImplDX11_Init(p.device(), p.context())) return false;
    ready_ = true;
    applyScale(1.f);
    return true;
}

void Ui::shutdown() {
    if (!ready_) return;
    ImGui_ImplDX11_Shutdown();
    ImGui::DestroyContext();
    ready_ = false;
}

void Ui::applyScale(float s) {
    ImGuiStyle& st = ImGui::GetStyle();
    st = base_;
    st.ScaleAllSizes(s);
    st.FontScaleDpi = s;
    scale_ = s;
}

void Ui::key(ImGuiKey k, bool down) {
    if (ready_) ImGui::GetIO().AddKeyEvent(k, down);
}

void Ui::newFrame(int w, int h, double dt, const std::vector<PadState>& pads) {
    const float s = std::clamp(float(h) / 1080.f, 0.6f, 3.f);
    if (std::fabs(s - scale_) > 0.01f) applyScale(s);

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {float(w), float(h)};
    io.DeltaTime = float(std::max(dt, 1.0 / 1000.0));

    uint32_t buttons = 0;
    float lx = 0, ly = 0;
    for (const PadState& p : pads) {
        if (!p.connected) continue;
        buttons |= p.buttons;
        if (std::fabs(p.lx) > std::fabs(lx)) lx = p.lx;
        if (std::fabs(p.ly) > std::fabs(ly)) ly = p.ly;
    }
    struct Map { Pad pad; ImGuiKey key; };
    static const Map map[] = {
        {Pad::A, ImGuiKey_GamepadFaceDown}, {Pad::B, ImGuiKey_GamepadFaceRight}, {Pad::X, ImGuiKey_GamepadFaceLeft},
        {Pad::Y, ImGuiKey_GamepadFaceUp}, {Pad::LB, ImGuiKey_GamepadL1}, {Pad::RB, ImGuiKey_GamepadR1},
        {Pad::Start, ImGuiKey_GamepadStart}, {Pad::View, ImGuiKey_GamepadBack}, {Pad::Up, ImGuiKey_GamepadDpadUp},
        {Pad::Down, ImGuiKey_GamepadDpadDown}, {Pad::Left, ImGuiKey_GamepadDpadLeft}, {Pad::Right, ImGuiKey_GamepadDpadRight},
    };
    for (const Map& m : map) {
        const bool now = buttons & padBit(m.pad), was = prevButtons_ & padBit(m.pad);
        if (now != was) io.AddKeyEvent(m.key, now);
    }
    prevButtons_ = buttons;
    constexpr float kDead = 0.25f;
    auto axis = [&](ImGuiKey k, float v) { io.AddKeyAnalogEvent(k, v > kDead, v > kDead ? v : 0.f); };
    axis(ImGuiKey_GamepadLStickLeft, -lx);
    axis(ImGuiKey_GamepadLStickRight, lx);
    axis(ImGuiKey_GamepadLStickUp, ly);
    axis(ImGuiKey_GamepadLStickDown, -ly);

    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
}

void Ui::render() {
    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

} // namespace dusa
