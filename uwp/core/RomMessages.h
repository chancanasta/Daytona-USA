// What the player is told when the ROM can't be imported. The copy is fixed by the design; nothing here names the project's internals.
#pragma once

#include "core/RomStore.h"

#include <string>
#include <vector>

namespace dusa {

enum class ImportOutcome { Ok, NoUsb, NotFound, Invalid };

struct ImportResult {
    ImportOutcome outcome = ImportOutcome::NoUsb;
    RomReport report;  // meaningful for Invalid
};

// The lines of the error screen, in order; empty for Ok.
std::vector<std::string> romErrorLines(const ImportResult&);

} // namespace dusa
