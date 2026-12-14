#include "core/RomStore.h"

#include "runtime/rom_import.h"

#include <algorithm>
#include <filesystem>

namespace dusa {
namespace fs = std::filesystem;

RomReport validateRom(const std::string& zipPath) {
    RomReport r;
    std::error_code ec;
    if (!fs::exists(zipPath, ec)) {
        r.status = RomStatus::Missing;
        r.problems.push_back("daytona.zip: not found");
        return r;
    }
    std::vector<rt::RomCheck> checks;
    try {
        checks = rt::check_rom_set(zipPath);
    } catch (const std::exception&) {
        // the library's wording names paths and developer scripts: the player gets fixed copy instead
        r.status = RomStatus::Incomplete;
        r.problems.push_back("daytona.zip: not a usable zip file");
        return r;
    }
    auto missing = [&](const char* file) {
        return std::any_of(checks.begin(), checks.end(),
                           [&](const rt::RomCheck& c) { return c.file == file && !c.ok && c.problem == "missing"; });
    };
    for (const auto& c : checks)
        if (!c.ok) r.problems.push_back(c.file + ": " + c.problem);
    if (r.problems.empty()) r.status = RomStatus::Ok;
    else if (missing("epr-16722a.12") && missing("epr-16723a.13")) r.status = RomStatus::WrongSet; // another Daytona set
    else r.status = RomStatus::Incomplete;
    return r;
}

RomReport installRom(const std::string& sourceZip, const std::string& destDir, const RomValidator& validate) {
    RomReport src = validate(sourceZip);
    if (src.status != RomStatus::Ok) return src;

    auto failed = [](std::string why) { return RomReport{RomStatus::CopyFailed, {std::move(why)}}; };
    const fs::path dir(destDir), tmp = dir / "daytona.zip.tmp", dest = dir / "daytona.zip";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (!fs::is_directory(dir, ec)) return failed("cannot create " + destDir);
    if (fs::exists(dest, ec) && fs::equivalent(sourceZip, dest, ec)) return {RomStatus::Ok, {}}; // already in place

    fs::copy_file(sourceZip, tmp, fs::copy_options::overwrite_existing, ec);
    if (ec) { fs::remove(tmp, ec); return failed("cannot copy daytona.zip"); }
    RomReport copy = validate(tmp.string());
    if (copy.status != RomStatus::Ok) {
        fs::remove(tmp, ec);
        copy.status = RomStatus::CopyFailed;
        return copy; // the copy did not verify: the previous daytona.zip is untouched
    }
    fs::rename(tmp, dest, ec); // replaces an existing daytona.zip
    if (ec) { fs::remove(tmp, ec); return failed("cannot finish installing daytona.zip"); }
    return {RomStatus::Ok, {}};
}

} // namespace dusa
