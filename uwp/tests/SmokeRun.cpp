// uwp_smoke <rom.zip> <frames>: boots the recompiled game headless through rt::GameLoop and reports.
#include "runtime/game_loop.h"
#include "runtime/rom_import.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>

int main(int argc, char **argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: uwp_smoke ROM.zip FRAMES\n"); return 2; }
    try {
        rt::GameLoop game(rt::import_rom_set(argv[1]));
        const unsigned long frames = std::strtoul(argv[2], nullptr, 10);
        rt::Inputs in;
        const auto t0 = std::chrono::steady_clock::now();
        for (unsigned long i = 0; i < frames; ++i) game.run_frame(in);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        size_t nonblack = 0;
        for (uint32_t px : game.screen()) nonblack += (px & 0xffffffu) != 0;
        std::printf("frames=%lu width=%d height=%d ms_per_frame=%.3f nonblack=%zu\n",
                    frames, game.screen_width(), rt::GameLoop::kHeight, ms / double(frames ? frames : 1), nonblack);
        return nonblack ? 0 : 1;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "uwp_smoke: %s\n", e.what());
        return 1;
    }
}
