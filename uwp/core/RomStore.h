// The user's daytona.zip: validate it with upstream's checker, install it into the app's local folder.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace dusa {

enum class RomStatus { Ok, Missing, WrongSet, Incomplete, CopyFailed };

struct RomReport {
    RomStatus status = RomStatus::Missing;
    std::vector<std::string> problems; // "<file>: missing" / "<file>: wrong size" / "<file>: wrong CRC ..."
};

using RomValidator = std::function<RomReport(const std::string&)>;

// Wraps rt::check_rom_set for the set this build was recompiled from (MAME `daytona`, Revision A).
RomReport validateRom(const std::string& zipPath);

// Validates the source, copies it to <destDir>/daytona.zip.tmp, validates the copy, then renames it over
// <destDir>/daytona.zip. Any failure leaves the previous daytona.zip untouched and no .tmp behind.
RomReport installRom(const std::string& sourceZip, const std::string& destDir, const RomValidator& validate = validateRom);

} // namespace dusa
