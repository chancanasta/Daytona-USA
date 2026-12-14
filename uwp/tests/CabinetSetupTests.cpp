#include "doctest.h"
#include "core/CabinetSetup.h"
#include "runtime/game_loop.h"
#include "runtime/rom_import.h"

#include <cstdlib>

using namespace dusa;

TEST_CASE("cabinet setup leaves the controls alone outside its button presses") {
    for (uint64_t f : {0ull, 100ull, 1199ull, 1300ull, 2500ull, 9999ull}) {
        const rt::Inputs in = cabinetSetupInputs(f);
        CHECK(in.in0 == 0xff);
        CHECK(in.in1 == 0x8f);
        CHECK(in.in2 == 0xff);
        CHECK(in.steer == 0x80);
        CHECK(in.accel == 0x20);
        CHECK(in.brake == 0x20);
    }
}

TEST_CASE("cabinet setup presses Test, then the view buttons and Start through the test menus") {
    CHECK((cabinetSetupInputs(1200).in0 & 0x04) == 0);   // Test: opens the test menu
    CHECK((cabinetSetupInputs(1750).in0 & 0x20) == 0);   // red (View 1): cursor down
    CHECK((cabinetSetupInputs(1850).in0 & 0x10) == 0);   // Start: select GAME SYSTEM
    CHECK((cabinetSetupInputs(2060).in0 & 0x40) == 0);   // yellow (View 2): LINK ID mode up -> SINGLE
    CHECK((cabinetSetupInputs(2120).in1 & 0x01) == 0);   // green (View 4): cursor up
    CHECK((cabinetSetupInputs(2420).in0 & 0x10) == 0);   // Start: EXIT TEST MODE
    CHECK(kCabinetSetupFrames > 2429);                   // the script's last press is done within the run
}

TEST_CASE("cabinet setup [real] takes a factory-fresh Revision A from the link screen to the attract mode" *
          doctest::skip(std::getenv("DAYTONA_ZIP") == nullptr)) {
    rt::GameLoop game(rt::import_rom_set(std::getenv("DAYTONA_ZIP")));
    for (uint64_t f = 0; f < kCabinetSetupFrames + 1200; ++f) {
        game.run_frame(cabinetSetupInputs(f));
        if (auto* s = game.sound()) { s->take_fm(); s->take_pcm(); }
    }
    size_t nonblack = 0;
    for (uint32_t px : game.screen()) nonblack += (px & 0xffffff) != 0;
    // the factory settings screen (LINK ID MASTER, "NETWORK CHECKING") lights about 4,000 pixels; the 3D attract far more
    CHECK(nonblack > 50000);
    CHECK(game.board().io().eeprom != std::array<uint8_t, 128>{[]{ std::array<uint8_t, 128> a; a.fill(0xff); return a; }()});
}
