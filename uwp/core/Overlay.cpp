#include "core/Overlay.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace dusa {
namespace {

// 3 columns x 5 rows per glyph, one octal digit per row (top to bottom), bit 2 = left column.
struct Glyph { char c; uint8_t rows[5]; };
constexpr Glyph kFont[] = {
    {'0', {7, 5, 5, 5, 7}}, {'1', {2, 6, 2, 2, 7}}, {'2', {7, 1, 7, 4, 7}}, {'3', {7, 1, 7, 1, 7}}, {'4', {5, 5, 7, 1, 1}},
    {'5', {7, 4, 7, 1, 7}}, {'6', {7, 4, 7, 5, 7}}, {'7', {7, 1, 1, 1, 1}}, {'8', {7, 5, 7, 5, 7}}, {'9', {7, 5, 7, 1, 7}},
    {'A', {7, 5, 7, 5, 5}}, {'B', {6, 5, 6, 5, 6}}, {'C', {7, 4, 4, 4, 7}}, {'D', {6, 5, 5, 5, 6}}, {'E', {7, 4, 7, 4, 7}},
    {'F', {7, 4, 7, 4, 4}}, {'G', {7, 4, 5, 5, 7}}, {'H', {5, 5, 7, 5, 5}}, {'I', {7, 2, 2, 2, 7}}, {'J', {1, 1, 1, 5, 7}},
    {'K', {5, 5, 6, 5, 5}}, {'L', {4, 4, 4, 4, 7}}, {'M', {5, 7, 7, 5, 5}}, {'N', {6, 5, 5, 5, 5}}, {'O', {7, 5, 5, 5, 7}},
    {'P', {7, 5, 7, 4, 4}}, {'Q', {7, 5, 5, 7, 1}}, {'R', {7, 5, 6, 5, 5}}, {'S', {7, 4, 7, 1, 7}}, {'T', {7, 2, 2, 2, 2}},
    {'U', {5, 5, 5, 5, 7}}, {'V', {5, 5, 5, 5, 2}}, {'W', {5, 5, 7, 7, 5}}, {'X', {5, 5, 2, 5, 5}}, {'Y', {5, 5, 2, 2, 2}},
    {'Z', {7, 1, 2, 4, 7}}, {'.', {0, 0, 0, 0, 2}}, {':', {0, 2, 0, 2, 0}}, {'/', {1, 1, 2, 4, 4}}, {'-', {0, 0, 7, 0, 0}},
    {'%', {5, 1, 2, 4, 5}}, {'=', {0, 7, 0, 7, 0}},
};

const Glyph* find(char c) {
    c = char(std::toupper(static_cast<unsigned char>(c)));
    for (const Glyph& g : kFont) if (g.c == c) return &g;
    return nullptr;
}

} // namespace

std::vector<std::string> overlayLines(const PerfStats& s) {
    char b[96];
    std::vector<std::string> out;
    std::snprintf(b, sizeof b, "FPS %.1f", s.fps);
    out.push_back(b);
    std::snprintf(b, sizeof b, "MS %.1f MAX %.1f", s.msAvg, s.msWorst);
    out.push_back(b);
    std::snprintf(b, sizeof b, "DUE 0:%d 1:%d 2:%d", s.due[0], s.due[1], s.due[2]);
    out.push_back(b);
    std::snprintf(b, sizeof b, "AUDIO %.0fMS R%.3f UND %u", s.queuedMs, s.ratio, s.underruns);
    out.push_back(b);
    return out;
}

OverlayImage renderOverlay(const std::vector<std::string>& lines, int scale) {
    scale = std::max(1, scale);
    constexpr int kMargin = 2;
    size_t chars = 1;
    for (const auto& l : lines) chars = std::max(chars, l.size());
    OverlayImage img;
    img.w = kMargin * 2 + int(chars) * 4 * scale - scale;
    img.h = kMargin * 2 + int(std::max<size_t>(lines.size(), 1)) * 6 * scale - scale;
    img.px.assign(size_t(img.w) * size_t(img.h), 0x80000000u);
    for (size_t li = 0; li < lines.size(); ++li) {
        for (size_t ci = 0; ci < lines[li].size(); ++ci) {
            const Glyph* g = find(lines[li][ci]);
            if (!g) continue;
            for (int row = 0; row < 5; ++row)
                for (int col = 0; col < 3; ++col) {
                    if (!(g->rows[row] & (4 >> col))) continue;
                    for (int dy = 0; dy < scale; ++dy)
                        for (int dx = 0; dx < scale; ++dx) {
                            const int x = kMargin + (int(ci) * 4 + col) * scale + dx;
                            const int y = kMargin + (int(li) * 6 + row) * scale + dy;
                            img.px[size_t(y) * size_t(img.w) + size_t(x)] = 0xffffffffu;
                        }
                }
        }
    }
    return img;
}

} // namespace dusa
