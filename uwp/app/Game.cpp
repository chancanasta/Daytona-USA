#include "app/Game.h"

#include "runtime/rom_import.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace dusa {
namespace {

template <typename C> void loadFile(const std::string& path, C& into) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return;
    std::vector<uint8_t> d{std::istreambuf_iterator<char>(f), {}};
    if (d.size() == into.size()) std::copy(d.begin(), d.end(), into.begin());
}

template <typename C> void saveFile(const std::string& path, const C& from) {
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char*>(from.data()), std::streamsize(from.size()));
        if (!f) { std::error_code ec; std::filesystem::remove(tmp, ec); return; }
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec); // replaces the previous save
    if (ec) std::filesystem::remove(tmp, ec);
}

} // namespace

bool Game::start(const std::string& romPath, const std::string& saveDir, const Settings& settings, std::string& err) {
    try {
        loop_.reset();
        loop_ = std::make_unique<rt::GameLoop>(rt::import_rom_set(romPath));
    } catch (const std::exception& e) {
        loop_.reset();
        err = e.what();
        return false;
    }
    rom_ = romPath;
    dir_ = saveDir;
    drive_ = rt::DriveBoard{};
    speed_ = 0.f;
    spring_ = 7.f / 31.f;
    dirtyWait_ = 0;
    fresh_ = !std::filesystem::exists(dir_ + "ioboard_eeprom.bin");
    setupFrame_ = 0;
    loadFile(dir_ + "ioboard_eeprom.bin", loop_->board().io().eeprom);
    loadFile(dir_ + "backup_ram.bin", loop_->board().backup_ram());
    applySettings(settings);
    return true;
}

void Game::applySettings(const Settings& s) {
    settings_ = s;
    if (!loop_) return;
    loop_->set_aspect(aspectRatio(s.aspect));
    loop_->set_hud_edges(s.hudEdges);
    loop_->set_stretch_backdrop(s.stretchBackdrop);
    loop_->set_frame_skip(0);
    loop_->set_draw_budget(0); // Automatic
    rt::GameLoop::set_draw_distance(s.drawDistance);
}

void Game::runFrame(const rt::Inputs& in) {
    if (!loop_) return;
    loop_->run_frame(in);
    for (uint8_t cmd : std::exchange(loop_->board().io().drive_commands, {})) drive_.command(cmd);
    using E = rt::DriveBoard::Effect;
    if (drive_.motor_on && (drive_.effect == E::Centre || drive_.effect == E::CentreDeadZone)) spring_ = drive_.level(drive_.effect);
    else if (!drive_.motor_on || drive_.effect == E::None || drive_.effect == E::Resistance) spring_ = 7.f / 31.f;
    // car speed from the game's memory (upstream main.cpp): an integer at 0x505198, HUD km/h ~ 1.055 * x - 14.5
    const int32_t raw = int32_t(loop_->board().read_dword(0x505198));
    const float kmh = raw > 0 && raw < 400 ? std::max(0.f, 1.055f * float(raw) - 14.5f) : 0.f;
    speed_ = kmh / 215.f;
    // Rankings and settings are written to the EEPROM during play: keep them on disk within ~2 s, so a kill loses nothing.
    if (loop_->board().io().eeprom_dirty && dirtyWait_ == 0) dirtyWait_ = 120;
    if (dirtyWait_ > 0 && --dirtyWait_ == 0) { loop_->board().io().eeprom_dirty = false; save(); }
}

void Game::takeAudio(AudioQueue& q, const Settings& s) {
    if (!loop_) return;
    if (snd::SoundBoard* sb = loop_->sound()) {
        sb->set_volumes(s.music, s.effects);
        q.push(sb->take_fm(), sb->take_pcm(), s.volume);
    }
}

float Game::stepCabinetSetup(int frames) {
    if (!loop_ || !fresh_) return 1.f;
    for (int i = 0; i < frames && setupFrame_ < kCabinetSetupFrames; ++i, ++setupFrame_) {
        loop_->run_frame(cabinetSetupInputs(setupFrame_));
        if (snd::SoundBoard* sb = loop_->sound()) { sb->take_fm(); sb->take_pcm(); } // nobody is listening yet
    }
    if (setupFrame_ < kCabinetSetupFrames) return float(setupFrame_) / float(kCabinetSetupFrames);
    fresh_ = false;
    save();
    return 1.f;
}

void Game::save() {
    if (!loop_) return;
    saveFile(dir_ + "ioboard_eeprom.bin", loop_->board().io().eeprom);
    saveFile(dir_ + "backup_ram.bin", loop_->board().backup_ram());
}

void Game::stop() {
    if (!loop_) return;
    save();
    loop_.reset();
}

bool Game::reset() {
    if (!loop_) return false;
    save();
    std::string err;
    return start(rom_, dir_, settings_, err);
}

} // namespace dusa
