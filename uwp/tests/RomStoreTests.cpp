#include "doctest.h"
#include "core/RomStore.h"
#include "runtime/zip.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace dusa;
namespace fs = std::filesystem;

namespace {
void put16(std::string& s, uint16_t v) { s.push_back(char(v)); s.push_back(char(v >> 8)); }
void put32(std::string& s, uint32_t v) { put16(s, uint16_t(v)); put16(s, uint16_t(v >> 16)); }

// A zip with stored (uncompressed) members, enough for the central-directory checks.
std::string makeZip(const std::vector<std::pair<std::string, std::string>>& files) {
    std::string out, dir;
    for (const auto& [name, data] : files) {
        const uint32_t crc = rt::crc32(reinterpret_cast<const uint8_t*>(data.data()), data.size());
        const uint32_t off = uint32_t(out.size());
        put32(out, 0x04034b50); put16(out, 20); put16(out, 0); put16(out, 0); put16(out, 0); put16(out, 0);
        put32(out, crc); put32(out, uint32_t(data.size())); put32(out, uint32_t(data.size()));
        put16(out, uint16_t(name.size())); put16(out, 0); out += name; out += data;
        put32(dir, 0x02014b50); put16(dir, 20); put16(dir, 20); put16(dir, 0); put16(dir, 0); put16(dir, 0); put16(dir, 0);
        put32(dir, crc); put32(dir, uint32_t(data.size())); put32(dir, uint32_t(data.size()));
        put16(dir, uint16_t(name.size())); put16(dir, 0); put16(dir, 0); put16(dir, 0); put16(dir, 0); put32(dir, 0); put32(dir, off);
        dir += name;
    }
    const uint32_t dirOff = uint32_t(out.size());
    out += dir;
    put32(out, 0x06054b50); put16(out, 0); put16(out, 0); put16(out, uint16_t(files.size())); put16(out, uint16_t(files.size()));
    put32(out, uint32_t(dir.size())); put32(out, dirOff); put16(out, 0);
    return out;
}

struct TempDir {
    fs::path p;
    TempDir() { p = fs::temp_directory_path() / ("dusa_test_" + std::to_string(std::rand()) + "_" + std::to_string(reinterpret_cast<uintptr_t>(this))); fs::create_directories(p); }
    ~TempDir() { std::error_code ec; fs::remove_all(p, ec); }
    std::string str(const std::string& f = "") const { return (f.empty() ? p : p / f).string(); }
};

void write(const fs::path& f, const std::string& bytes) { std::ofstream(f, std::ios::binary) << bytes; }
std::string slurp(const fs::path& f) { std::ifstream i(f, std::ios::binary); return {std::istreambuf_iterator<char>(i), {}}; }
bool mentions(const RomReport& r, const std::string& s) {
    for (const auto& p : r.problems) if (p.find(s) != std::string::npos) return true;
    return false;
}
} // namespace

TEST_CASE("rom validate missing path reports Missing") {
    TempDir t;
    CHECK(validateRom(t.str("nope.zip")).status == RomStatus::Missing);
}

TEST_CASE("rom validate rejects the wrong set and names the files") {
    TempDir t;
    write(t.p / "d93.zip", makeZip({{"epr-16530a.12", "x"}, {"epr-16531a.13", "y"}})); // Deluxe '93 program ROMs
    RomReport r = validateRom(t.str("d93.zip"));
    CHECK(r.status == RomStatus::WrongSet);
    CHECK(mentions(r, "epr-16722a.12: missing"));
}

TEST_CASE("rom validate incomplete set with the right program ROM names") {
    TempDir t;
    write(t.p / "bad.zip", makeZip({{"epr-16722a.12", "x"}, {"epr-16723a.13", "y"}}));
    RomReport r = validateRom(t.str("bad.zip"));
    CHECK(r.status == RomStatus::Incomplete);
    CHECK(mentions(r, "mpr-16808.8: missing"));
    CHECK(mentions(r, "epr-16722a.12: wrong size"));
}

TEST_CASE("rom validate a file that is not a zip") {
    TempDir t;
    write(t.p / "text.zip", "this is not a zip archive at all, just text");
    RomReport r = validateRom(t.str("text.zip"));
    CHECK(r.status == RomStatus::Incomplete);
    CHECK(!r.problems.empty());
    // the player sees these lines: no file system paths and no developer instructions
    for (const auto& line : r.problems) {
        CHECK(line.find('\\') == std::string::npos);
        CHECK(line.find('/') == std::string::npos);
        CHECK(line.find(t.str("text.zip")) == std::string::npos);
        CHECK(line.find("scripts") == std::string::npos);
    }
}

TEST_CASE("rom install copies atomically and leaves no tmp") {
    TempDir t;
    write(t.p / "src.zip", "ROMBYTES");
    RomValidator ok = [](const std::string&) { return RomReport{RomStatus::Ok, {}}; };
    RomReport r = installRom(t.str("src.zip"), t.str("dest"), ok);
    CHECK(r.status == RomStatus::Ok);
    CHECK(slurp(t.p / "dest" / "daytona.zip") == "ROMBYTES");
    CHECK(!fs::exists(t.p / "dest" / "daytona.zip.tmp"));
}

TEST_CASE("rom install refuses an invalid source and writes nothing") {
    TempDir t;
    write(t.p / "src.zip", "junk");
    RomValidator bad = [](const std::string&) { return RomReport{RomStatus::Incomplete, {"x: missing"}}; };
    RomReport r = installRom(t.str("src.zip"), t.str("dest"), bad);
    CHECK(r.status == RomStatus::Incomplete);
    CHECK(!fs::exists(t.p / "dest" / "daytona.zip"));
    CHECK(!fs::exists(t.p / "dest" / "daytona.zip.tmp"));
}

TEST_CASE("rom failed copy leaves no file and keeps the previous one") {
    TempDir t;
    fs::create_directories(t.p / "dest");
    write(t.p / "dest" / "daytona.zip", "OLD");
    write(t.p / "src.zip", "NEW");
    int calls = 0;
    RomValidator corruptCopy = [&](const std::string&) { // the source validates, the copy does not
        return ++calls == 1 ? RomReport{RomStatus::Ok, {}} : RomReport{RomStatus::Incomplete, {"y: wrong CRC"}};
    };
    RomReport r = installRom(t.str("src.zip"), t.str("dest"), corruptCopy);
    CHECK(r.status == RomStatus::CopyFailed);
    CHECK(slurp(t.p / "dest" / "daytona.zip") == "OLD");
    CHECK(!fs::exists(t.p / "dest" / "daytona.zip.tmp"));
}

TEST_CASE("rom install into an impossible folder reports CopyFailed with nothing left") {
    TempDir t;
    write(t.p / "src.zip", "NEW");
    write(t.p / "afile", "i am a file, not a folder");
    RomValidator ok = [](const std::string&) { return RomReport{RomStatus::Ok, {}}; };
    RomReport r = installRom(t.str("src.zip"), t.str("afile"), ok);
    CHECK(r.status == RomStatus::CopyFailed);
    CHECK(slurp(t.p / "afile") == "i am a file, not a folder");
}

TEST_CASE("rom [real] the user's daytona.zip validates" * doctest::skip(std::getenv("DAYTONA_ZIP") == nullptr)) {
    RomReport r = validateRom(std::getenv("DAYTONA_ZIP"));
    for (const auto& p : r.problems) MESSAGE(p);
    CHECK(r.status == RomStatus::Ok);
}

TEST_CASE("rom [real] install of the user's daytona.zip into a temp folder" * doctest::skip(std::getenv("DAYTONA_ZIP") == nullptr)) {
    TempDir t;
    RomReport r = installRom(std::getenv("DAYTONA_ZIP"), t.str("roms"));
    CHECK(r.status == RomStatus::Ok);
    CHECK(fs::exists(t.p / "roms" / "daytona.zip"));
    CHECK(!fs::exists(t.p / "roms" / "daytona.zip.tmp"));
}
