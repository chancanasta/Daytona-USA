#include "app/Screens.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace dusa {
namespace screens {
namespace {

constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255);
constexpr ImU32 kNavy = IM_COL32(26, 51, 115, 235);
constexpr ImU32 kRed = IM_COL32(224, 51, 26, 255);
constexpr ImU32 kYellow = IM_COL32(255, 184, 13, 255);
constexpr ImU32 kBlue = IM_COL32(30, 90, 220, 255);
constexpr ImU32 kMuted = IM_COL32(158, 173, 204, 255);

float S() { return ImGui::GetStyle().FontScaleDpi; }

// A full-screen window with the menu background: opaque (title and setup screens) or a dim veil over the paused game.
void begin(const char* id, bool veil) {
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(sz);
    ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    if (veil) {
        bg->AddRectFilled({0, 0}, sz, IM_COL32(4, 8, 24, 170));
    } else {
        bg->AddRectFilledMultiColor({0, 0}, sz, IM_COL32(14, 32, 84, 255), IM_COL32(14, 32, 84, 255), IM_COL32(3, 6, 18, 255), IM_COL32(3, 6, 18, 255));
        // three diagonal stripes across the bottom, in the colours of the car
        const float h = sz.y, w = sz.x;
        const ImU32 cols[3] = {kRed, kWhite, kBlue};
        for (int i = 0; i < 3; ++i) {
            const float y0 = h * 0.86f + float(i) * 14.f * S();
            const float th = 8.f * S();
            bg->AddQuadFilled({0, y0 + 40.f * S()}, {w, y0 - 40.f * S()}, {w, y0 - 40.f * S() + th}, {0, y0 + 40.f * S() + th}, cols[i]);
        }
    }
}
void end() { ImGui::End(); }

void centeredText(const char* text, float y, float sizeScale, ImU32 col, bool shadow = false) {
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * sizeScale);
    const ImVec2 ts = ImGui::CalcTextSize(text);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p{(win.x - ts.x) * 0.5f, y};
    if (shadow) dl->AddText({p.x + 4.f * S(), p.y + 4.f * S()}, kRed, text);
    dl->AddText(p, col, text);
    ImGui::PopFont();
}

float textHeight(float sizeScale) {
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * sizeScale);
    const float h = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    return h;
}

bool backPressed() { return ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false); }

void hints(const char* text) {
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.8f);
    const ImVec2 ts = ImGui::CalcTextSize(text);
    ImGui::GetWindowDrawList()->AddText({(win.x - ts.x) * 0.5f, win.y - ts.y - 30.f * S()}, kMuted, text);
    ImGui::PopFont();
}

// Menu selection is our own (up/down move a highlighted row, A activates), not ImGui's spatial navigation: the layouts are plain lists.
struct ListSel {
    int idx = 0;
    bool moved = false;
    bool activate = false;
} g_sel;

bool anyPressed(std::initializer_list<ImGuiKey> keys, bool repeat) {
    for (ImGuiKey k : keys) if (ImGui::IsKeyPressed(k, repeat)) return true;
    return false;
}

// Once per frame before the rows are drawn. reset: select the first row (the screen was just shown).
void listNav(int count, bool reset, bool enabled = true) {
    if (reset) g_sel.idx = 0;
    g_sel.moved = false;
    g_sel.activate = false;
    if (!enabled || count <= 0) return;
    if (anyPressed({ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown, ImGuiKey_DownArrow}, true)) { g_sel.idx = (g_sel.idx + 1) % count; g_sel.moved = true; }
    if (anyPressed({ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp, ImGuiKey_UpArrow}, true)) { g_sel.idx = (g_sel.idx + count - 1) % count; g_sel.moved = true; }
    g_sel.idx = std::clamp(g_sel.idx, 0, count - 1);
    g_sel.activate = anyPressed({ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_Space}, false);
}

// A big button, red when it is the selected row. True when activated (A, Enter or a click).
bool menuButton(const char* label, float width, int index) {
    const float h = 76.f * S();
    ImGui::PushID(label);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("b", {width, h});
    if (clicked) g_sel.idx = index;
    const bool focus = g_sel.idx == index;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, {p.x + width, p.y + h}, focus ? kRed : kNavy, 8.f * S());
    if (focus) {
        dl->AddRect(p, {p.x + width, p.y + h}, kWhite, 8.f * S(), 0, 3.f * S());
        dl->AddRectFilled({p.x, p.y}, {p.x + 10.f * S(), p.y + h}, kYellow, 8.f * S(), ImDrawFlags_RoundCornersLeft);
    }
    const ImVec2 ts = ImGui::CalcTextSize(label);
    dl->AddText({p.x + (width - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f}, kWhite, label);
    ImGui::PopID();
    return clicked || (focus && g_sel.activate);
}

float columnWidth() { return std::min(ImGui::GetIO().DisplaySize.x * 0.8f, 520.f * S()); }

void placeColumn(float top) {
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    ImGui::SetCursorPos({(win.x - columnWidth()) * 0.5f, top});
}

} // namespace

TitleChoice title(bool first) {
    begin("title", false);
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    centeredText("DAYTONA USA", win.y * 0.13f, 3.6f, kWhite, true);
    // an underline of the three colours
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float y = win.y * 0.13f + textHeight(3.6f) + 10.f * S(), w = std::min(win.x * 0.5f, 760.f * S()), x = (win.x - w) * 0.5f;
        dl->AddRectFilled({x, y}, {x + w / 3, y + 8.f * S()}, kRed);
        dl->AddRectFilled({x + w / 3, y}, {x + 2 * w / 3, y + 8.f * S()}, kYellow);
        dl->AddRectFilled({x + 2 * w / 3, y}, {x + w, y + 8.f * S()}, kBlue);
    }
    TitleChoice r = TitleChoice::None;
    listNav(3, first);
    placeColumn(win.y * 0.45f);
    const float w = columnWidth();
    if (menuButton("PLAY", w, 0)) r = TitleChoice::Play;
    placeColumn(ImGui::GetCursorPosY());
    if (menuButton("SETTINGS", w, 1)) r = TitleChoice::Settings;
    placeColumn(ImGui::GetCursorPosY());
    if (menuButton("EXIT", w, 2)) r = TitleChoice::Exit;
    hints("A  SELECT");
    end();
    return r;
}

PauseChoice paused(bool first) {
    begin("paused", true);
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    centeredText("PAUSED", win.y * 0.10f, 2.2f, kWhite, true);
    PauseChoice r = PauseChoice::None;
    const float w = columnWidth();
    listNav(5, first);
    placeColumn(win.y * 0.27f);
    if (menuButton("RESUME", w, 0)) r = PauseChoice::Resume;
    placeColumn(ImGui::GetCursorPosY());
    if (menuButton("SETTINGS", w, 1)) r = PauseChoice::Settings;
    placeColumn(ImGui::GetCursorPosY());
    if (menuButton("RESET GAME", w, 2)) r = PauseChoice::Reset;
    placeColumn(ImGui::GetCursorPosY());
    if (menuButton("OPEN TEST MENU", w, 3)) r = PauseChoice::TestMenu;
    placeColumn(ImGui::GetCursorPosY());
    if (menuButton("QUIT TO TITLE", w, 4)) r = PauseChoice::Quit;
    if (backPressed()) r = PauseChoice::Resume;
    hints("A  SELECT      B  RESUME");
    end();
    return r;
}

RomErrorChoice romError(const std::vector<std::string>& lines, bool first) {
    begin("romerror", false);
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    centeredText("DAYTONA USA", win.y * 0.10f, 2.4f, kWhite, true);
    ImGui::SetCursorPos({win.x * 0.12f, win.y * 0.30f});
    ImGui::PushTextWrapPos(win.x * 0.88f);
    for (const std::string& l : lines) {
        ImGui::SetCursorPosX(win.x * 0.12f);
        ImGui::TextUnformatted(l.c_str());
    }
    ImGui::PopTextWrapPos();
    const float w = columnWidth();
    RomErrorChoice r = RomErrorChoice::None;
    listNav(2, first);
    placeColumn(win.y * 0.72f);
    if (menuButton("TRY AGAIN", w, 0)) r = RomErrorChoice::Retry;
    placeColumn(ImGui::GetCursorPosY());
    if (menuButton("EXIT", w, 1)) r = RomErrorChoice::Exit;
    hints("A  SELECT");
    end();
    return r;
}

void busy(const std::string& message, float progress) {
    begin("busy", false);
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    centeredText("DAYTONA USA", win.y * 0.13f, 3.6f, kWhite, true);
    centeredText(message.c_str(), win.y * 0.50f, 1.0f, kWhite);
    if (progress >= 0.f) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float w = std::min(win.x * 0.5f, 720.f * S()), h = 18.f * S(), x = (win.x - w) * 0.5f, y = win.y * 0.50f + 70.f * S();
        dl->AddRectFilled({x, y}, {x + w, y + h}, IM_COL32(255, 255, 255, 40), h * 0.5f);
        dl->AddRectFilled({x, y}, {x + w * std::clamp(progress, 0.f, 1.f), y + h}, kYellow, h * 0.5f);
    }
    end();
}

bool settings(Settings& s, SettingsState& st, const PadState* pad, double now, bool& changed) {
    bool back = false;
    begin("settings", false);
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    centeredText("SETTINGS", win.y * 0.04f, 1.6f, kWhite, true);

    // tab headers (LB / RB switch): drawn, not focusable
    {
        const float tw = std::min(win.x * 0.24f, 300.f * S());
        const float total = tw * float(st.tabs.size());
        const float y = win.y * 0.04f + textHeight(1.6f) + 22.f * S();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (size_t i = 0; i < st.tabs.size(); ++i) {
            const float x = (win.x - total) * 0.5f + float(i) * tw;
            const bool sel = int(i) == st.tab;
            dl->AddRectFilled({x + 4, y}, {x + tw - 4, y + 56.f * S()}, sel ? kRed : kNavy, 8.f * S());
            const ImVec2 ts = ImGui::CalcTextSize(st.tabs[i].name.c_str());
            dl->AddText({x + (tw - ts.x) * 0.5f, y + (56.f * S() - ts.y) * 0.5f}, kWhite, st.tabs[i].name.c_str());
        }
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.8f);
        dl->AddText({(win.x - total) * 0.5f - 70.f * S(), y + 14.f * S()}, kMuted, "LB");
        dl->AddText({(win.x + total) * 0.5f + 28.f * S(), y + 14.f * S()}, kMuted, "RB");
        ImGui::PopFont();
        ImGui::SetCursorPos({0, y + 56.f * S() + 20.f * S()});
    }

    if (!st.capturing) {
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false)) { st.tab = (st.tab + int(st.tabs.size()) - 1) % int(st.tabs.size()); st.focusFirst = true; }
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false)) { st.tab = (st.tab + 1) % int(st.tabs.size()); st.focusFirst = true; }
    }

    const MenuTab& tab = st.tabs[size_t(st.tab)];
    listNav(int(tab.items.size()), st.focusFirst, !st.capturing);
    st.focusFirst = false;
    const float listW = std::min(win.x * 0.82f, 1100.f * S());
    const float listTop = ImGui::GetCursorPosY();
    ImGui::SetCursorPosX((win.x - listW) * 0.5f);
    ImGui::BeginChild("rows", {listW, win.y - listTop - 110.f * S()}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav);
    const float rowH = 62.f * S();
    for (size_t i = 0; i < tab.items.size(); ++i) {
        const MenuItem& it = tab.items[i];
        ImGui::PushID(int(i));
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton("row", {listW - 8.f * S(), rowH});
        if (clicked) g_sel.idx = int(i);
        const bool focus = g_sel.idx == int(i);
        const bool activated = clicked || (focus && g_sel.activate);
        if (focus && g_sel.moved) ImGui::SetScrollHereY(0.5f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, {p.x + listW - 8.f * S(), p.y + rowH}, focus ? kRed : kNavy, 8.f * S());
        if (focus) dl->AddRect(p, {p.x + listW - 8.f * S(), p.y + rowH}, kWhite, 8.f * S(), 0, 3.f * S());
        const float ty = p.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f;
        dl->AddText({p.x + 22.f * S(), ty}, kWhite, it.label.c_str());
        std::string value = it.text(s);
        if (st.capturing && st.captureAct == it.act && it.kind == ItemKind::Binding) value = "PRESS A BUTTON...";
        else if (focus && (it.kind == ItemKind::Choice || it.kind == ItemKind::Slider)) value = "<  " + value + "  >";
        const ImVec2 vs = ImGui::CalcTextSize(value.c_str());
        dl->AddText({p.x + listW - 8.f * S() - vs.x - 22.f * S(), ty}, kWhite, value.c_str());

        if (focus && !st.capturing) {
            int dir = 0;
            if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, true) || ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true)) dir = -1;
            if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, true) || ImGui::IsKeyPressed(ImGuiKey_RightArrow, true)) dir = +1;
            if (dir != 0 && (it.kind == ItemKind::Choice || it.kind == ItemKind::Slider || it.kind == ItemKind::Toggle)) { it.adjust(s, dir); changed = true; }
            if (activated) {
                if (it.kind == ItemKind::Binding) { st.capturing = true; st.captureAct = it.act; st.capture.start(now); }
                else if (it.kind == ItemKind::Toggle || it.kind == ItemKind::Choice || it.kind == ItemKind::Action) { it.adjust(s, +1); changed = true; }
            }
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    if (st.capturing) {
        Pad got = Pad::None;
        PadState none; none.connected = true;
        const BindingCapture::Result r = st.capture.update(pad ? *pad : none, now, got);
        if (r == BindingCapture::Captured) { rebind(s, st.captureAct, got); changed = true; st.capturing = false; }
        else if (r == BindingCapture::TimedOut) st.capturing = false;
    } else if (backPressed()) {
        back = true;
    }
    hints(st.capturing ? "PRESS THE BUTTON TO USE      (NOTHING CHANGES IF YOU WAIT)" : "A  CHANGE      LEFT / RIGHT  ADJUST      LB / RB  TABS      B  BACK");
    end();
    return back;
}

} // namespace screens
} // namespace dusa
