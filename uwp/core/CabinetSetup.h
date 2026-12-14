// First-run cabinet setup. Daytona USA Revision A ships set up as one half of a linked pair (LINK ID MASTER) and
// waits on a "NETWORK CHECKING" screen for a second cabinet. Setting LINK ID to SINGLE in the game's own test menu
// fixes that, and the game keeps it in its settings EEPROM. This is the button script that does it, from power-on.
#pragma once

#include "runtime/m2_board.h"

#include <cstdint>

namespace dusa {

// Frames to run the script from power-on (it finishes pressing at frame ~2430; the game then restarts itself).
constexpr uint64_t kCabinetSetupFrames = 2500;

// The inputs for game frame `frame` (frames since power-on). Idle after the script is done.
rt::Inputs cabinetSetupInputs(uint64_t frame);

} // namespace dusa
