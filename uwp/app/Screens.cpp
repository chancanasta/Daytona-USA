// The menu screens, drawn in the look of the game's own menus (checkered and striped top and bottom bands on white, a red
// italic banner, beveled colour panels with a red frame on the selected one, white plaques for the button hints, and the
// DAYTONA USA lettering and flags behind). Everything is drawn with ImGui's draw lists; there are no image assets.
#include "app/Screens.h"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace dusa {
namespace screens {
namespace {

constexpr ImU32 C(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }

constexpr ImU32 kInk = C(12, 12, 16);
constexpr ImU32 kWhite = C(255, 255, 255);
constexpr ImU32 kCream = C(255, 248, 176);       // the banner lettering
constexpr ImU32 kGold = C(255, 204, 36);         // values, like the lap counts
constexpr ImU32 kLine = C(255, 236, 0);          // the yellow line inside the banner
constexpr ImU32 kBannerRed = C(224, 6, 8);
constexpr ImU32 kFrameRed = C(222, 52, 22);      // the selection frame
constexpr ImU32 kFrameRedDark = C(150, 22, 8);
constexpr ImU32 kSilver = C(232, 234, 238);
constexpr ImU32 kSilverDark = C(150, 154, 162);

float S() { return ImGui::GetStyle().FontScaleDpi; }
ImVec2 disp() { return ImGui::GetIO().DisplaySize; }
float px(float scale) { return 30.f * S() * scale; }   // font pixels; 30 is the UI's base size at 1080p (Ui.cpp)

// ---- the frame of every screen ----

struct Lay {
    float W, H;
    float checkerH, stripeH, bandH;   // top and bottom bands, each
    float hintTop;                    // the white strip above the bottom band is for the hint plaques
    float hintH;
};

Lay lay() {
    Lay l;
    const ImVec2 d = disp();
    l.W = d.x; l.H = d.y;
    l.checkerH = 0.066f * l.H;
    l.stripeH = 0.044f * l.H;
    l.bandH = l.checkerH + l.stripeH;
    l.hintH = 0.07f * l.H;
    l.hintTop = l.H - l.bandH - l.hintH - 0.014f * l.H;
    return l;
}

// The stripes between the checkers and the white: black, then blue through purple and red to yellow (sampled from the game).
struct Stop { float t; ImU32 c; };
constexpr Stop kStripes[] = {
    {0.00f, C(0, 0, 0)},       {0.06f, C(0, 0, 0)},       {0.09f, C(221, 217, 255)}, {0.13f, C(30, 4, 149)},
    {0.26f, C(71, 0, 133)},    {0.38f, C(131, 0, 94)},    {0.50f, C(231, 1, 15)},    {0.60f, C(254, 55, 1)},
    {0.70f, C(255, 114, 0)},   {0.80f, C(255, 177, 3)},   {0.90f, C(255, 227, 20)},  {0.97f, C(255, 255, 211)},
    {1.00f, C(255, 255, 255)},
};

void stripes(ImDrawList* dl, float x0, float x1, float y0, float h, bool flip) {
    const int n = int(sizeof kStripes / sizeof kStripes[0]);
    for (int i = 0; i + 1 < n; ++i) {
        float a = kStripes[i].t, b = kStripes[i + 1].t;
        ImU32 ca = kStripes[i].c, cb = kStripes[i + 1].c;
        float ya = y0 + a * h, yb = y0 + b * h;
        if (flip) { ya = y0 + (1.f - a) * h; yb = y0 + (1.f - b) * h; }
        if (ya > yb) { std::swap(ya, yb); std::swap(ca, cb); }
        dl->AddRectFilledMultiColor({x0, ya}, {x1, yb}, ca, ca, cb, cb);
    }
}

// Rows of wide flat squares, black and grey, the grey getting lighter towards the white (as in the game).
void checkers(ImDrawList* dl, float W, float y0, float h, bool top) {
    constexpr int rows = 8;
    static const int grey[4] = {83, 118, 153, 186};
    const float rh = h / rows, cw = W * 60.f / 1280.f;
    const int cols = int(std::ceil(W / cw)) + 1;
    for (int r = 0; r < rows; ++r) {
        const int tone = grey[top ? r / 2 : 3 - r / 2];
        for (int c = 0; c < cols; ++c) {
            const bool lit = ((c + r) & 1) == 0;
            dl->AddRectFilled({c * cw, y0 + r * rh}, {std::min(W, (c + 1) * cw), y0 + (r + 1) * rh}, lit ? C(tone, tone, tone) : C(0, 0, 0));
        }
    }
}

void bands(ImDrawList* dl, const Lay& l) {
    checkers(dl, l.W, 0.f, l.checkerH, true);
    stripes(dl, 0.f, l.W, l.checkerH, l.stripeH, false);
    stripes(dl, 0.f, l.W, l.H - l.bandH, l.stripeH, true);
    checkers(dl, l.W, l.H - l.checkerH, l.checkerH, false);
}

// ---- lettering ----

struct TextStyle {
    float size = 30.f;
    ImU32 fill = kWhite, outline = 0, shadow = 0;
    float bold = 0.f;      // px: the glyphs are drawn around a ring this wide, so the strokes are heavier
    float outlineW = 0.f;  // px beyond the bold ring
    float shear = 0.f;     // italic slant (x per y)
    float scaleX = 1.f;    // < 1 condensed, > 1 extended
    float shadowOff = 0.f;
};

float textWidth(const char* t, const TextStyle& s) {
    const ImVec2 sz = ImGui::GetFont()->CalcTextSizeA(s.size, FLT_MAX, 0.f, t);
    return sz.x * s.scaleX + std::fabs(s.shear) * s.size * 0.7f + 2.f * (s.bold + s.outlineW);
}

// pos: the top left of the text's box. The shear and the stretch are applied to the vertices after ImGui lays the glyphs out.
void drawText(ImDrawList* dl, ImVec2 pos, const char* t, const TextStyle& s) {
    ImFont* f = ImGui::GetFont();
    const float cy = pos.y + s.size * 0.55f;
    auto put = [&](float ox, float oy, ImU32 c) {
        const int v0 = dl->VtxBuffer.Size;
        dl->AddText(f, s.size, {pos.x + ox, pos.y + oy}, c, t);
        if (s.shear == 0.f && s.scaleX == 1.f) return;
        for (int i = v0; i < dl->VtxBuffer.Size; ++i) {
            ImDrawVert& v = dl->VtxBuffer[i];
            v.pos.x = pos.x + (v.pos.x - pos.x) * s.scaleX + s.shear * (cy - v.pos.y);
        }
    };
    auto ring = [&](float r, ImU32 c) {
        if (r <= 0.01f) { put(0, 0, c); return; }
        const int n = r > 3.f * S() ? 28 : 12;
        for (int k = 0; k < n; ++k) {
            const float a = 6.2831853f * float(k) / float(n);
            put(std::cos(a) * r, std::sin(a) * r, c);
        }
    };
    const float lead = s.bold + s.outlineW;
    pos.x += lead;
    if (s.shadow) {   // the drop shadow is the same shape moved down and right
        const float o = s.shadowOff;
        pos.x += o; pos.y += o;
        ring(lead, s.shadow);
        pos.x -= o; pos.y -= o;
    }
    if (s.outline && s.outlineW > 0.f) ring(lead, s.outline);
    ring(s.bold, s.fill);
}

// Text centred on a point. (cx, cy) is the middle of the line.
void drawTextC(ImDrawList* dl, float cx, float cy, const char* t, const TextStyle& s) {
    drawText(dl, {cx - textWidth(t, s) * 0.5f, cy - s.size * 0.5f}, t, s);
}

// ---- polygons ----

void chamfer(ImDrawList* dl, float x0, float y0, float x1, float y1, float c, ImU32 col, bool tl, bool tr, bool br, bool bl) {
    ImVec2 p[8];
    int n = 0;
    if (tl) { p[n++] = {x0, y0 + c}; p[n++] = {x0 + c, y0}; } else p[n++] = {x0, y0};
    if (tr) { p[n++] = {x1 - c, y0}; p[n++] = {x1, y0 + c}; } else p[n++] = {x1, y0};
    if (br) { p[n++] = {x1, y1 - c}; p[n++] = {x1 - c, y1}; } else p[n++] = {x1, y1};
    if (bl) { p[n++] = {x0 + c, y1}; p[n++] = {x0, y1 - c}; } else p[n++] = {x0, y1};
    dl->AddConvexPolyFilled(p, n, col);
}

// ---- the banner (the red plate with the cream italic title) ----

float banner(const char* text) {
    const Lay l = lay();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float h = 0.105f * l.H, y0 = l.checkerH * 0.62f, y1 = y0 + h;
    TextStyle ts;
    ts.size = h * 0.66f; ts.fill = kCream; ts.shear = 0.26f; ts.bold = ts.size * 0.016f;
    const float w = std::max(textWidth(text, ts) + h * 1.3f, l.W * 0.30f);
    const float x0 = (l.W - w) * 0.5f, x1 = x0 + w, c = h * 0.2f, k = 3.f * S();
    chamfer(dl, x0, y0, x1, y1, c, kInk, true, true, true, true);
    chamfer(dl, x0 + k, y0 + k, x1 - k, y1 - k, c, kLine, true, true, true, true);
    chamfer(dl, x0 + 2 * k, y0 + 2 * k, x1 - 2 * k, y1 - 2 * k, c, kInk, true, true, true, true);
    chamfer(dl, x0 + 3 * k, y0 + 3 * k, x1 - 3 * k, y1 - 3 * k, c, kBannerRed, true, true, true, true);
    drawTextC(dl, (x0 + x1) * 0.5f, (y0 + y1) * 0.5f, text, ts);
    return y1;
}

// ---- the DAYTONA USA lettering and the flags ----

struct Poly { ImU32 col; int n; float p[24]; };   // x, y pairs in a 880 x 440 drawing of the flags

constexpr Poly kFlag[] = {
    {C(0, 152, 8), 11, {65, 330, 130, 215, 200, 165, 255, 170, 270, 200, 375, 185, 335, 235, 285, 265, 200, 300, 190, 285, 140, 280}},
    {C(190, 0, 0), 9, {265, 205, 300, 115, 405, 72, 420, 100, 555, 68, 510, 165, 450, 190, 380, 215, 375, 190}},
    {C(255, 232, 0), 10, {445, 215, 530, 130, 605, 110, 620, 130, 725, 130, 700, 170, 640, 200, 580, 200, 550, 215, 500, 190}},
    {C(12, 12, 14), 9, {160, 370, 210, 310, 345, 230, 380, 225, 430, 235, 420, 300, 350, 320, 300, 330, 200, 370}},
    {C(0, 38, 230), 6, {510, 370, 560, 320, 660, 300, 710, 305, 690, 340, 620, 370}},
    {C(0, 38, 230), 5, {690, 262, 800, 233, 780, 255, 735, 310, 665, 295}},
    {C(255, 232, 0), 4, {665, 295, 735, 310, 715, 345, 660, 330}},
};

void flag(ImDrawList* dl, float x0, float y0, float w, bool ghost) {
    const float sx = w / 740.f, sy = sx;   // the drawing's flags span about 740 x 305
    auto P = [&](float x, float y) { return ImVec2{x0 + (x - 65.f) * sx, y0 + (y - 68.f) * sy}; };
    for (const Poly& poly : kFlag) {
        ImVec2 pts[12];
        for (int i = 0; i < poly.n; ++i) pts[i] = P(poly.p[2 * i], poly.p[2 * i + 1]);
        ImU32 col = poly.col;
        if (ghost) { const int g = 214 + int(((col >> 8) & 0xff) % 8); col = C(g, g, g); }
        dl->AddConcavePolyFilled(pts, poly.n, col);
    }
    // the chequered flag: a grid of cells in the quad between the black flag and the blue one
    const ImVec2 q[4] = {P(435, 235), P(715, 200), P(650, 295), P(430, 305)};
    const int cols = 7, rows = 4;
    auto lerp = [](ImVec2 a, ImVec2 b, float t) { return ImVec2{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; };
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            if (((r + c) & 1) == 0) continue;
            auto at = [&](float u, float v) { return lerp(lerp(q[0], q[1], u), lerp(q[3], q[2], u), v); };
            const ImVec2 a = at(float(c) / cols, float(r) / rows), b = at(float(c + 1) / cols, float(r) / rows),
                         d = at(float(c + 1) / cols, float(r + 1) / rows), e = at(float(c) / cols, float(r + 1) / rows);
            dl->AddQuadFilled(a, b, d, e, ghost ? C(218, 218, 218) : C(12, 12, 14));
        }
}

// The logo in a box of width w whose top middle is (cx, y). Returns its height. ghost: pale grey, for behind other things.
float logo(ImDrawList* dl, float cx, float y, float w, bool ghost) {
    const float capH = 0.187f * w, size = capH / 0.711f;
    TextStyle ts;
    ts.size = size; ts.fill = ghost ? C(224, 224, 224) : C(8, 8, 10); ts.bold = size * 0.045f; ts.shear = 0.2f;
    const float base = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.f, "DAYTONA").x;
    ts.scaleX = std::clamp((w - 2.f * ts.bold - 0.2f * size) / base, 0.8f, 1.7f);
    const float x0 = cx - w * 0.5f;
    const float flagH = 0.187f * w;
    flag(dl, x0 + 0.40f * w, y, 0.43f * w, ghost);
    const float ascent = ImGui::GetFont()->GetFontBaked(size)->Ascent;
    const float top1 = y + flagH + 0.012f * w - (ascent - 0.711f * size);
    drawText(dl, {x0, top1}, "DAYTONA", ts);
    TextStyle us = ts;
    us.size = 0.9f * size;
    const float usaW = textWidth("USA", us);
    drawText(dl, {x0 + w * 0.96f - usaW, top1 + capH + 0.03f * w}, "USA", us);
    return 0.64f * w;
}

// ---- panels and buttons ----

enum class Theme { Blue, Green, Orange };

struct Look {
    ImU32 top, bottom, line, bright, text, textLine;
};

Look look(Theme t) {
    switch (t) {
        case Theme::Green: return {C(52, 168, 64), C(22, 112, 38), C(126, 224, 120), C(108, 214, 96), C(255, 255, 255), C(8, 60, 18)};
        case Theme::Orange: return {C(255, 124, 52), C(214, 70, 24), C(255, 178, 100), C(255, 190, 70), C(255, 255, 255), C(96, 20, 4)};
        default: return {C(70, 112, 240), C(34, 64, 184), C(150, 196, 255), C(70, 220, 230), C(204, 226, 255), C(8, 20, 100)};
    }
}

// A bevelled panel in the game's style. thick: the width of the frame. The selected one has the red frame around it.
void panel(ImDrawList* dl, ImVec2 a, ImVec2 b, Theme theme, bool selected, float thick) {
    const Look lk = look(theme);
    const float r = thick * 0.9f, e = thick * 0.95f;
    if (selected) {
        dl->AddRectFilled({a.x - e, a.y - e}, {b.x + e, b.y + e}, kFrameRed, r * 1.5f);
        dl->AddRect({a.x - e, a.y - e}, {b.x + e, b.y + e}, kFrameRedDark, r * 1.5f, 0, 2.f * S());
    }
    dl->AddRectFilled(a, b, selected ? lk.bright : kSilver, r);
    dl->AddRect(a, b, kInk, r, 0, 2.f * S());
    // a thin line inside the frame, red when selected
    const float i1 = thick * 0.42f;
    dl->AddRect({a.x + i1, a.y + i1}, {b.x - i1, b.y - i1}, selected ? kFrameRed : kSilverDark, r * 0.5f, 0, std::max(2.f, thick * 0.22f));
    const float i2 = thick * 0.82f;
    const ImVec2 ba{a.x + i2, a.y + i2}, bb{b.x - i2, b.y - i2};
    dl->AddRectFilledMultiColor(ba, bb, lk.top, lk.top, lk.bottom, lk.bottom);
    dl->AddRect(ba, bb, kInk, 0.f, 0, 1.5f * S());
    const float i3 = thick * 0.35f;
    dl->AddRect({ba.x + i3, ba.y + i3}, {bb.x - i3, bb.y - i3}, lk.line, 0.f, 0, std::max(1.5f, thick * 0.17f));
    // a pair of rivets top and bottom, like the panels in the game
    for (int k = 0; k < 2; ++k) {
        const float cx = a.x + (b.x - a.x) * (0.5f + (k ? 0.04f : -0.04f));
        dl->AddRectFilled({cx - 1.5f * S(), a.y + thick * 0.18f}, {cx + 1.5f * S(), a.y + thick * 0.34f}, kInk);
        dl->AddRectFilled({cx - 1.5f * S(), b.y - thick * 0.34f}, {cx + 1.5f * S(), b.y - thick * 0.18f}, kInk);
    }
}

TextStyle panelText(float size, Theme t) {
    const Look lk = look(t);
    TextStyle s;
    s.size = size; s.fill = lk.text; s.outline = lk.textLine; s.shadow = lk.textLine;
    s.bold = size * 0.03f; s.outlineW = size * 0.05f; s.shadowOff = size * 0.06f; s.scaleX = 0.92f;
    if (t != Theme::Blue) s.fill = kWhite;
    return s;
}

// ---- hint plaques ----

enum class Glyph { None, A, B, Arrows, Bumpers, UpDown };
struct Hint { Glyph glyph; const char* text; };

void arrow(ImDrawList* dl, float cx, float cy, float s, int dir /* -1 left, 1 right, -2 up, 2 down */, ImU32 col) {
    ImVec2 p[3];
    switch (dir) {
        case -1: p[0] = {cx - s, cy}; p[1] = {cx + s * 0.8f, cy - s}; p[2] = {cx + s * 0.8f, cy + s}; break;
        case 1: p[0] = {cx + s, cy}; p[1] = {cx - s * 0.8f, cy + s}; p[2] = {cx - s * 0.8f, cy - s}; break;
        case -2: p[0] = {cx, cy - s}; p[1] = {cx + s, cy + s * 0.8f}; p[2] = {cx - s, cy + s * 0.8f}; break;
        default: p[0] = {cx, cy + s}; p[1] = {cx - s, cy - s * 0.8f}; p[2] = {cx + s, cy - s * 0.8f}; break;
    }
    dl->AddConvexPolyFilled(p, 3, col);
}

void padButton(ImDrawList* dl, float cx, float cy, float r, const char* letter, ImU32 col) {
    dl->AddCircleFilled({cx, cy}, r, kInk, 28);
    dl->AddCircleFilled({cx, cy}, r * 0.86f, col, 28);
    TextStyle s; s.size = r * 1.35f; s.fill = kWhite; s.bold = r * 0.03f;
    drawTextC(dl, cx, cy, letter, s);
}

void hints(std::initializer_list<Hint> list) {
    const Lay l = lay();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float h = l.hintH, pad = h * 0.4f, gap = h * 0.7f, t = 3.5f * S();
    TextStyle ts; ts.size = h * 0.46f; ts.fill = kInk; ts.bold = ts.size * 0.028f; ts.scaleX = 1.05f;
    auto glyphW = [&](Glyph g) {
        switch (g) {
            case Glyph::A: case Glyph::B: return h * 0.56f + h * 0.2f;
            case Glyph::Arrows: return h * 0.5f;
            case Glyph::Bumpers: return h * 1.15f;
            case Glyph::UpDown: return h * 0.4f;
            default: return 0.f;
        }
    };
    float total = 0.f;
    std::vector<float> widths;
    for (const Hint& hi : list) {
        const float w = pad * 2.f + glyphW(hi.glyph) + textWidth(hi.text, ts) + (hi.glyph == Glyph::Arrows ? h * 0.5f : 0.f);
        widths.push_back(w);
        total += w;
    }
    total += gap * float(widths.size() - 1);
    float x = (l.W - total) * 0.5f;
    const float y0 = l.hintTop, y1 = y0 + h, c = h * 0.34f;
    const int n = int(widths.size());
    int i = 0;
    for (const Hint& hi : list) {
        const float x0 = x, x1 = x + widths[size_t(i)];
        const bool right = i < (n + 1) / 2;
        chamfer(dl, x0, y0, x1, y1, c, kInk, !right, right, false, false);
        chamfer(dl, x0 + t, y0 + t, x1 - t, y1 - t, c * 0.8f, kWhite, !right, right, false, false);
        float cx = x0 + pad;
        const float cy = (y0 + y1) * 0.5f;
        switch (hi.glyph) {
            case Glyph::A: padButton(dl, cx + h * 0.28f, cy, h * 0.28f, "A", C(34, 168, 60)); cx += glyphW(hi.glyph); break;
            case Glyph::B: padButton(dl, cx + h * 0.28f, cy, h * 0.28f, "B", C(214, 40, 30)); cx += glyphW(hi.glyph); break;
            case Glyph::Arrows: arrow(dl, cx + h * 0.16f, cy, h * 0.16f, -1, C(236, 20, 20)); cx += glyphW(hi.glyph); break;
            case Glyph::UpDown:
                arrow(dl, cx + h * 0.14f, cy - h * 0.17f, h * 0.13f, -2, C(236, 20, 20));
                arrow(dl, cx + h * 0.14f, cy + h * 0.17f, h * 0.13f, 2, C(236, 20, 20));
                cx += glyphW(hi.glyph);
                break;
            case Glyph::Bumpers: {
                TextStyle bs; bs.size = h * 0.3f; bs.fill = kWhite; bs.bold = 0.4f;
                const char* names[2] = {"LB", "RB"};
                for (int k = 0; k < 2; ++k) {
                    const float bx = cx + k * h * 0.56f;
                    dl->AddRectFilled({bx, cy - h * 0.18f}, {bx + h * 0.5f, cy + h * 0.18f}, kInk, h * 0.1f);
                    dl->AddRectFilled({bx + 1.5f * S(), cy - h * 0.18f + 1.5f * S()}, {bx + h * 0.5f - 1.5f * S(), cy + h * 0.18f - 1.5f * S()}, C(96, 100, 110), h * 0.08f);
                    drawTextC(dl, bx + h * 0.25f, cy, names[k], bs);
                }
                cx += glyphW(hi.glyph);
                break;
            }
            default: break;
        }
        drawText(dl, {cx, cy - ts.size * 0.5f}, hi.text, ts);
        if (hi.glyph == Glyph::Arrows) arrow(dl, cx + textWidth(hi.text, ts) + h * 0.2f, cy, h * 0.16f, 1, C(236, 20, 20));
        x = x1 + gap;
        ++i;
    }
}

// ---- screen frame ----

// A full-screen window: the white menu screen with its bands, or (veil) a dim layer over the paused game with the bands on it.
Lay begin(const char* id, bool veil, bool ghost = false) {
    const Lay l = lay();
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({l.W, l.H});
    ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    if (veil) bg->AddRectFilled({0, 0}, {l.W, l.H}, C(255, 255, 255, 218));   // the paused game shows faintly through
    else bg->AddRectFilled({0, 0}, {l.W, l.H}, kWhite);
    if (ghost) {   // the lettering and flags pale behind the content, between the bands
        const float areaH = l.H - 2.f * l.bandH, w = std::min(0.86f * l.W, areaH / 0.66f);
        logo(bg, l.W * 0.5f, l.bandH + (areaH - 0.64f * w) * 0.5f, w, true);
    }
    bands(bg, l);
    return l;
}
void end() { ImGui::End(); }

bool backPressed() { return ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false); }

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

// Once per frame before the rows are drawn. reset: select the first row (the screen was just shown). horizontal: a row of
// buttons that left and right move along (up and down work for any list).
void listNav(int count, bool reset, bool enabled = true, bool horizontal = false) {
    if (reset) g_sel.idx = 0;
    g_sel.moved = false;
    g_sel.activate = false;
    if (!enabled || count <= 0) return;
    const bool next = anyPressed({ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown, ImGuiKey_DownArrow}, true) ||
                      (horizontal && anyPressed({ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight, ImGuiKey_RightArrow}, true));
    const bool prev = anyPressed({ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp, ImGuiKey_UpArrow}, true) ||
                      (horizontal && anyPressed({ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft, ImGuiKey_LeftArrow}, true));
    if (next) { g_sel.idx = (g_sel.idx + 1) % count; g_sel.moved = true; }
    if (prev) { g_sel.idx = (g_sel.idx + count - 1) % count; g_sel.moved = true; }
    g_sel.idx = std::clamp(g_sel.idx, 0, count - 1);
    g_sel.activate = anyPressed({ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_Space}, false);
}

// A big panel button at (x, y). True when activated (A, Enter or a click).
bool menuButton(const char* label, float x, float y, float w, float h, int index, Theme theme) {
    ImGui::SetCursorScreenPos({x, y});
    ImGui::PushID(label);
    const bool clicked = ImGui::InvisibleButton("b", {w, h});
    if (clicked) g_sel.idx = index;
    const bool focus = g_sel.idx == index;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    panel(dl, {x, y}, {x + w, y + h}, theme, focus, std::min(h * 0.17f, 16.f * S() * 1.5f));
    drawTextC(dl, x + w * 0.5f, y + h * 0.5f, label, panelText(h * 0.46f, theme));
    ImGui::PopID();
    return clicked || (focus && g_sel.activate);
}

const Theme kCycle[3] = {Theme::Blue, Theme::Green, Theme::Orange};

} // namespace

TitleChoice title(bool first) {
    const Lay l = begin("title", false);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float btnH = 0.13f * l.H, btnW = std::min(0.26f * l.W, 3.6f * btnH), gap = 0.035f * l.W;
    const float btnY = l.hintTop - 0.035f * l.H - btnH;
    const float areaTop = l.bandH + 0.012f * l.H, areaBottom = btnY - 0.03f * l.H;
    const float logoW = std::min(0.72f * l.W, (areaBottom - areaTop) / 0.64f);
    logo(dl, l.W * 0.5f, areaTop, logoW, false);

    TitleChoice r = TitleChoice::None;
    listNav(3, first, true, true);
    const float x0 = (l.W - (3 * btnW + 2 * gap)) * 0.5f;
    if (menuButton("PLAY", x0, btnY, btnW, btnH, 0, Theme::Blue)) r = TitleChoice::Play;
    if (menuButton("SETTINGS", x0 + btnW + gap, btnY, btnW, btnH, 1, Theme::Green)) r = TitleChoice::Settings;
    if (menuButton("EXIT", x0 + 2 * (btnW + gap), btnY, btnW, btnH, 2, Theme::Orange)) r = TitleChoice::Exit;
    hints({{Glyph::Arrows, "SELECT"}, {Glyph::A, "TO CHOOSE"}});
    end();
    return r;
}

PauseChoice paused(bool first) {
    const Lay l = begin("paused", true);
    const float bottom = banner("Paused");
    PauseChoice r = PauseChoice::None;
    static const char* labels[5] = {"RESUME", "SETTINGS", "RESET GAME", "OPEN TEST MENU", "QUIT TO TITLE"};
    const float h = 0.088f * l.H, gap = 0.028f * l.H, w = std::min(0.5f * l.W, 9.f * h);
    const float top = bottom + 0.05f * l.H;
    listNav(5, first);
    for (int i = 0; i < 5; ++i)
        if (menuButton(labels[i], (l.W - w) * 0.5f, top + float(i) * (h + gap), w, h, i, kCycle[i % 3])) r = PauseChoice(i + 1);
    if (backPressed()) r = PauseChoice::Resume;
    hints({{Glyph::UpDown, "SELECT"}, {Glyph::A, "TO CHOOSE"}, {Glyph::B, "RESUME"}});
    end();
    return r;
}

RomErrorChoice romError(const std::vector<std::string>& lines, bool first) {
    const Lay l = begin("romerror", false, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float bottom = banner("Game Data");
    TextStyle ts; ts.size = px(1.05f); ts.fill = kInk; ts.bold = ts.size * 0.02f;
    float y = bottom + 0.09f * l.H;
    const float maxW = l.W * 0.74f;
    ImFont* f = ImGui::GetFont();
    for (const std::string& line : lines) {
        // wrap to the width, one word at a time
        std::string cur;
        size_t pos = 0;
        auto flush = [&]() {
            if (cur.empty()) return;
            drawTextC(dl, l.W * 0.5f, y + ts.size * 0.5f, cur.c_str(), ts);
            y += ts.size * 1.35f;
            cur.clear();
        };
        while (pos <= line.size()) {
            size_t sp = line.find(' ', pos);
            if (sp == std::string::npos) sp = line.size();
            const std::string word = line.substr(pos, sp - pos);
            const std::string trial = cur.empty() ? word : cur + " " + word;
            if (!cur.empty() && f->CalcTextSizeA(ts.size, FLT_MAX, 0.f, trial.c_str()).x > maxW) { flush(); cur = word; }
            else cur = trial;
            pos = sp + 1;
        }
        flush();
        y += ts.size * 0.2f;
    }
    const float btnH = 0.1f * l.H, btnW = std::min(0.28f * l.W, 4.f * btnH), gap = 0.04f * l.W;
    const float btnY = l.hintTop - 0.035f * l.H - btnH;
    const float x0 = (l.W - (2 * btnW + gap)) * 0.5f;
    RomErrorChoice r = RomErrorChoice::None;
    listNav(2, first, true, true);
    if (menuButton("TRY AGAIN", x0, btnY, btnW, btnH, 0, Theme::Blue)) r = RomErrorChoice::Retry;
    if (menuButton("EXIT", x0 + btnW + gap, btnY, btnW, btnH, 1, Theme::Orange)) r = RomErrorChoice::Exit;
    hints({{Glyph::Arrows, "SELECT"}, {Glyph::A, "TO CHOOSE"}});
    end();
    return r;
}

void busy(const std::string& message, float progress) {
    const Lay l = begin("busy", false);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float areaTop = l.bandH + 0.012f * l.H;
    const float logoW = std::min(0.72f * l.W, (l.H * 0.56f) / 0.64f);
    logo(dl, l.W * 0.5f, areaTop, logoW, false);
    // the message in gold on a black strip, like INSERT COIN(S) on the attract screen
    TextStyle ts; ts.size = px(1.15f); ts.fill = kGold; ts.bold = ts.size * 0.02f; ts.scaleX = 1.1f;
    const float tw = textWidth(message.c_str(), ts), h = ts.size * 1.5f, y = l.H * 0.70f;
    const float w = std::max(tw + h, l.W * 0.3f);
    dl->AddRectFilled({(l.W - w) * 0.5f, y}, {(l.W + w) * 0.5f, y + h}, kInk, h * 0.12f);
    drawTextC(dl, l.W * 0.5f, y + h * 0.5f, message.c_str(), ts);
    if (progress >= 0.f) {
        const float bw = std::min(l.W * 0.5f, 720.f * S()), bh = 22.f * S(), bx = (l.W - bw) * 0.5f, by = y + h + 0.03f * l.H;
        dl->AddRectFilled({bx - 4.f * S(), by - 4.f * S()}, {bx + bw + 4.f * S(), by + bh + 4.f * S()}, kInk, 6.f * S());
        dl->AddRectFilled({bx, by}, {bx + bw, by + bh}, C(70, 70, 76), 3.f * S());
        const float fw = bw * std::clamp(progress, 0.f, 1.f);
        if (fw > 1.f) dl->AddRectFilledMultiColor({bx, by}, {bx + fw, by + bh}, C(255, 235, 90), C(255, 235, 90), C(255, 150, 0), C(255, 150, 0));
    }
    end();
}

bool settings(Settings& s, SettingsState& st, const PadState* pad, double now, bool& changed) {
    bool back = false;
    const Lay l = begin("settings", false, true);
    ImDrawList* wdl = ImGui::GetWindowDrawList();
    const float bannerBottom = banner("Settings");

    // tab headers (LB / RB switch): drawn, not focusable
    const float tabH = 0.058f * l.H, tabY = bannerBottom + 0.03f * l.H;
    {
        const float tw = std::min(l.W * 0.22f, 330.f * S());
        const float total = tw * float(st.tabs.size()) + 14.f * S() * float(st.tabs.size() - 1);
        for (size_t i = 0; i < st.tabs.size(); ++i) {
            const float x = (l.W - total) * 0.5f + float(i) * (tw + 14.f * S());
            const bool sel = int(i) == st.tab;
            panel(wdl, {x, tabY}, {x + tw, tabY + tabH}, Theme::Blue, sel, tabH * 0.2f);
            TextStyle ts = panelText(tabH * 0.5f, Theme::Blue);
            drawTextC(wdl, x + tw * 0.5f, tabY + tabH * 0.5f, st.tabs[i].name.c_str(), ts);
        }
        TextStyle bs; bs.size = tabH * 0.5f; bs.fill = kWhite; bs.bold = 0.5f;
        const float lx = (l.W - total) * 0.5f - 62.f * S(), rx = (l.W + total) * 0.5f + 14.f * S();
        for (int k = 0; k < 2; ++k) {
            const float bx = k ? rx : lx;
            wdl->AddRectFilled({bx, tabY + tabH * 0.15f}, {bx + 48.f * S(), tabY + tabH * 0.85f}, kInk, 8.f * S());
            wdl->AddRectFilled({bx + 2.f * S(), tabY + tabH * 0.15f + 2.f * S()}, {bx + 46.f * S(), tabY + tabH * 0.85f - 2.f * S()}, C(96, 100, 110), 6.f * S());
            drawTextC(wdl, bx + 24.f * S(), tabY + tabH * 0.5f, k ? "RB" : "LB", bs);
        }
    }

    if (!st.capturing) {
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false)) { st.tab = (st.tab + int(st.tabs.size()) - 1) % int(st.tabs.size()); st.focusFirst = true; }
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false)) { st.tab = (st.tab + 1) % int(st.tabs.size()); st.focusFirst = true; }
    }

    const MenuTab& tab = st.tabs[size_t(st.tab)];
    listNav(int(tab.items.size()), st.focusFirst, !st.capturing);
    st.focusFirst = false;
    const float listW = std::min(l.W * 0.78f, 1180.f * S());
    const float listTop = tabY + tabH + 0.035f * l.H, listBottom = l.hintTop - 0.012f * l.H;
    ImGui::SetCursorScreenPos({(l.W - listW) * 0.5f, listTop});
    ImGui::BeginChild("rows", {listW, listBottom - listTop}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav);
    const float rowH = 0.058f * l.H, edge = 16.f * S();
    ImGui::Dummy({0, edge * 0.6f});
    for (size_t i = 0; i < tab.items.size(); ++i) {
        const MenuItem& it = tab.items[i];
        ImGui::PushID(int(i));
        ImGui::SetCursorPosX(edge);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float rowW = listW - edge * 2.f;
        const bool clicked = ImGui::InvisibleButton("row", {rowW, rowH});
        if (clicked) g_sel.idx = int(i);
        const bool focus = g_sel.idx == int(i);
        const bool activated = clicked || (focus && g_sel.activate);
        if (focus && g_sel.moved) ImGui::SetScrollHereY(0.5f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const Theme th = it.kind == ItemKind::Action ? Theme::Orange : Theme::Blue;
        panel(dl, p, {p.x + rowW, p.y + rowH}, th, focus, rowH * 0.16f);
        TextStyle lab = panelText(rowH * 0.5f, th);
        drawText(dl, {p.x + rowH * 0.45f, p.y + rowH * 0.5f - lab.size * 0.5f}, it.label.c_str(), lab);
        std::string value = it.text(s);
        const bool adjustable = it.kind == ItemKind::Choice || it.kind == ItemKind::Slider;
        if (st.capturing && st.captureAct == it.act && it.kind == ItemKind::Binding) value = "PRESS A BUTTON...";
        TextStyle val = lab;
        val.fill = kGold; val.outline = C(70, 40, 0); val.shadow = C(70, 40, 0);
        const float vw = textWidth(value.c_str(), val);
        const float vx = p.x + rowW - rowH * 0.45f - vw - (focus && adjustable ? rowH * 0.5f : 0.f);
        drawText(dl, {vx - (focus && adjustable ? 0.f : 0.f), p.y + rowH * 0.5f - val.size * 0.5f}, value.c_str(), val);
        if (focus && adjustable) {
            arrow(dl, vx - rowH * 0.28f, p.y + rowH * 0.5f, rowH * 0.17f, -1, C(236, 20, 20));
            arrow(dl, vx + vw + rowH * 0.28f, p.y + rowH * 0.5f, rowH * 0.17f, 1, C(236, 20, 20));
        }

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
        ImGui::Dummy({0, edge * 0.5f});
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
    if (st.capturing) hints({{Glyph::None, "PRESS THE BUTTON TO USE"}, {Glyph::None, "WAIT TO KEEP IT AS IT IS"}});
    else hints({{Glyph::UpDown, "SELECT"}, {Glyph::Arrows, "ADJUST"}, {Glyph::Bumpers, "TABS"}, {Glyph::A, "CHANGE"}, {Glyph::B, "BACK"}});
    end();
    return back;
}

} // namespace screens
} // namespace dusa
