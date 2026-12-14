// The speed overlay's text, drawn with a tiny built-in 3x5 font into a CPU image the presenter lays over the picture.
#pragma once

#include "core/PerfMeter.h"

#include <cstdint>
#include <string>
#include <vector>

namespace dusa {

// The four lines the speed check reads: fps, ms per frame, ticks by frames due, audio.
std::vector<std::string> overlayLines(const PerfStats&);

struct OverlayImage {
    int w = 0, h = 0;
    std::vector<uint32_t> px; // 0xAARRGGBB: white glyphs (alpha ff) on a half-transparent black backing (alpha 80)
};
// Upper-case letters, digits and . : / - % = and space; anything else is a blank cell. scale >= 1.
OverlayImage renderOverlay(const std::vector<std::string>& lines, int scale);

} // namespace dusa
