// Owns the running recompiled game: the rt::GameLoop, its saves, and the drive-board state the steering model needs.
#pragma once

#include "core/AudioQueue.h"
#include "core/CabinetSetup.h"
#include "core/Settings.h"
#include "runtime/drive_board.h"
#include "runtime/game_loop.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace dusa {

class Game {
public:
    // romPath: .../roms/daytona.zip. saveDir: where ioboard_eeprom.bin and backup_ram.bin live (with trailing separator).
    bool start(const std::string& romPath, const std::string& saveDir, const Settings& settings, std::string& err);
    bool running() const { return bool(loop_); }

    void applySettings(const Settings&);
    void runFrame(const rt::Inputs&);
    void takeAudio(AudioQueue&, const Settings&);

    const std::vector<uint32_t>& screen() const { return loop_->screen(); } // width() x 384, 0xAARRGGBB
    int width() const { return loop_->screen_width(); }
    uint64_t frames() const { return loop_ ? loop_->frames() : 0; }
    bool menuScreen() const { return loop_ && loop_->menu_screen(); } // 2D menu scene (circuit/car select)
    float speed() const { return speed_; }    // 0..~1.2 (km/h / 215), from the game's memory
    float spring() const { return spring_; }  // the wheel's centring spring the game commands

    double fmRate() const { return loop_ && loop_->sound() ? loop_->sound()->fm_rate() : 55556.0; }
    double pcmRate() const { return loop_ && loop_->sound() ? loop_->sound()->pcm_rate() : 32000.0; }

    // True when there were no saved settings at start: the game is still at its factory settings (a linked pair).
    bool fresh() const { return fresh_; }
    // The cabinet setup script, headless, a few frames per call so the screen stays alive. Returns progress 0..1;
    // at 1 the settings are saved and fresh() is false.
    float stepCabinetSetup(int frames);

    void save();   // EEPROM (settings, rankings) and backup RAM, written to a temp file then renamed
    void stop();   // saves and unloads the game (back to the title)
    bool reset();  // a cold boot of the same ROM; saves kept

private:
    std::unique_ptr<rt::GameLoop> loop_;
    rt::DriveBoard drive_;
    std::string rom_, dir_;
    Settings settings_;
    float speed_ = 0.f, spring_ = 7.f / 31.f;
    bool fresh_ = false;
    uint64_t setupFrame_ = 0;
    int dirtyWait_ = 0; // frames until a pending EEPROM change is written out
};

} // namespace dusa
