#include "core/CabinetSetup.h"

namespace dusa {
namespace {

// Switch bits (active low): IN0 test 0x04, start 0x10, View1 (red) 0x20, View2 (yellow) 0x40; IN1 View4 (green) 0x01.
// Test menu: red = cursor down, green = cursor up, yellow = value up, blue (View 3) = value down, Start = select.
struct Press {
    uint64_t from, to;
    bool inIn1;
    uint8_t bit;
};

// Measured on the real game (headless, Revision A, factory EEPROM): the test menu is live from about frame 1500 and
// opens with the cursor on EXIT.
constexpr Press kScript[] = {
    {1200, 1209, false, 0x04}, // Test: open the test menu
    {1750, 1755, false, 0x20}, // red: EXIT -> BOOKKEEPING
    {1800, 1805, false, 0x20}, // red: -> GAME SYSTEM
    {1850, 1859, false, 0x10}, // Start: open GAME SYSTEM (its cursor starts on EXIT)
    {2000, 2005, false, 0x20}, // red: -> LINK ID
    {2060, 2065, false, 0x40}, // yellow: MASTER -> SINGLE
    {2120, 2125, true, 0x01},  // green: cursor up, wraps to EXIT
    {2180, 2189, false, 0x10}, // Start: back to the test menu (cursor on GAME SYSTEM)
    {2300, 2305, true, 0x01},  // green: -> BOOKKEEPING
    {2360, 2365, true, 0x01},  // green: wraps to EXIT
    {2420, 2429, false, 0x10}, // Start: EXIT TEST MODE; the game restarts with the new setting
};

} // namespace

rt::Inputs cabinetSetupInputs(uint64_t frame) {
    rt::Inputs in;
    for (const Press& p : kScript)
        if (frame >= p.from && frame <= p.to) (p.inIn1 ? in.in1 : in.in0) &= uint8_t(~p.bit);
    return in;
}

} // namespace dusa
