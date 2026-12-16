// Daytona USA for Xbox: the UWP host. A CoreApplication view with its own main loop and a small screen state machine.
#include "app/AudioOut.h"
#include "app/Diag.h"
#include "app/Game.h"
#include "app/Gamepads.h"
#include "app/Presenter.h"
#include "app/Screens.h"
#include "app/Ui.h"
#include "app/UsbImport.h"
#include "core/AudioQueue.h"
#include "core/InputMapper.h"
#include "core/Overlay.h"
#include "core/Pacing.h"
#include "core/PerfMeter.h"
#include "core/RomMessages.h"
#include "core/RomStore.h"
#include "core/Settings.h"
#include "runtime/test_hold.h"

#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Core.h>

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

using namespace winrt;
using namespace winrt::Windows::ApplicationModel;
using namespace winrt::Windows::ApplicationModel::Core;
using namespace winrt::Windows::UI::Core;

namespace {

using dusa::Screen;

double nowSeconds() {
    static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) / double(f.QuadPart);
}

std::string readAll(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

std::string toUtf8(const hstring& h) { return winrt::to_string(h); }

const char* screenName(Screen s) {
    switch (s) {
        case Screen::Setup: return "Setup";
        case Screen::Importing: return "Importing";
        case Screen::RomError: return "RomError";
        case Screen::Title: return "Title";
        case Screen::Settings: return "Settings";
        case Screen::Playing: return "Playing";
        case Screen::Paused: return "Paused";
    }
    return "?";
}

struct App : implements<App, IFrameworkViewSource, IFrameworkView> {
    IFrameworkView CreateView() { return *this; }

    void Initialize(CoreApplicationView const& view) {
        view.Activated([](auto&&, auto&&) { CoreWindow::GetForCurrentThread().Activate(); });
        CoreApplication::Suspending([this](auto&&, auto&&) { onSuspending(); });
        CoreApplication::Resuming([this](auto&&, auto&&) { onResuming(); });
    }
    void SetWindow(CoreWindow const& window) {
        window_ = window;
        window.Closed([this](auto&&, auto&&) { quit_ = true; });
        window.KeyDown([this](auto&&, KeyEventArgs const& e) { onKey(e.VirtualKey(), true); });
        window.KeyUp([this](auto&&, KeyEventArgs const& e) { onKey(e.VirtualKey(), false); });
        // The Guide button, a notification or another app taking over only deactivate the window (the app is not suspended):
        // pause, so a race never runs unattended.
        window.Activated([this](auto&&, WindowActivatedEventArgs const& e) {
            if (e.WindowActivationState() == CoreWindowActivationState::Deactivated) enterPause();
        });
        window.VisibilityChanged([this](auto&&, VisibilityChangedEventArgs const& e) { if (!e.Visible()) enterPause(); });
        // B must never close the app: the screens handle it themselves.
        Windows::UI::Core::SystemNavigationManager::GetForCurrentView().BackRequested([](auto&&, BackRequestedEventArgs const& e) { e.Handled(true); });
    }
    void Load(hstring const&) {}
    void Uninitialize() {}

    void Run() {
        window_.Activate();
        if (!init()) { fatalLoop(); return; }
        while (!quit_) {
            window_.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
            if (quit_) break;
            if (!tick()) break;
        }
        game_.save();
        saveSettings();
        audio_.stop();
        ui_.shutdown();
        if (diag_.active()) CoreApplication::Exit();
    }

private:
    uint64_t nsNow() const { return uint64_t(nowSeconds() * 1e9); }

    void log(const std::string& line) {
        std::ofstream f(dir_ + "app-log.txt", std::ios::app);
        f << line << "\n";
    }

    void setScreen(Screen s) {
        if (s == screen_ && !firstScreen_) return;
        screen_ = s;
        screenFirst_ = 3;
        firstScreen_ = false;
        if (diag_.active()) diag_.note("screen tick=" + std::to_string(tick_) + " " + screenName(s));
    }

    bool init() {
        dir_ = toUtf8(Windows::Storage::ApplicationData::Current().LocalFolder().Path()) + "\\";
        std::string err;
        if (!presenter_.init(window_, err)) { log("presenter: " + err); return false; }
        const std::string fontPath = toUtf8(Package::Current().InstalledLocation().Path()) + "\\Assets\\Roboto-Medium.ttf";
        if (!ui_.init(presenter_, fontPath)) { log("ui: init failed"); return false; }
        settings_ = dusa::readSettings(readAll(dir_ + "settings.ini")); // never fails: a bad file gives defaults
        mapper_ = std::make_unique<dusa::InputMapper>(settings_);
        pads_ = std::make_unique<dusa::Gamepads>();
        clock_ = std::make_unique<dusa::FrameClock>(60.0);
        diag_.load(dir_);
        romPath_ = dir_ + "roms\\daytona.zip";
        if (dusa::validateRom(romPath_).status == dusa::RomStatus::Ok) setScreen(Screen::Title);
        else startImport();
        return true;
    }

    // Nothing works (no D3D device or UI): the window stays dark until the app is closed.
    void fatalLoop() {
        while (!quit_) {
            window_.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
            Sleep(50);
        }
        if (diag_.active()) CoreApplication::Exit();
    }

    // ---- screens ----

    void startImport() {
        setScreen(Screen::Importing);
        std::wstring root;
        if (!diag_.usbFolder().empty()) root = winrt::to_hstring(dir_ + diag_.usbFolder()).c_str();
        importJob_ = dusa::importFromUsb(std::wstring(winrt::to_hstring(dir_).c_str()), root);
    }

    void startGame() {
        std::string err;
        if (!game_.start(romPath_, dir_, settings_, err)) {
            log("game: " + err);
            dusa::ImportResult r;
            r.outcome = dusa::ImportOutcome::Invalid;
            r.report = dusa::validateRom(romPath_);
            if (r.report.status == dusa::RomStatus::Ok) { r.report.status = dusa::RomStatus::Incomplete; r.report.problems = {"The game couldn't start."}; }
            romLines_ = dusa::romErrorLines(r);
            setScreen(Screen::RomError);
            return;
        }
        if (!queue_) {
            queue_ = std::make_unique<dusa::AudioQueue>(game_.fmRate(), game_.pcmRate());
            if (!audio_.start(queue_.get())) log("audio: XAudio2 unavailable, running silent");
        } else {
            queue_->reset();
            audio_.resume();
        }
        const bool setup = game_.fresh();
        diag_.note(std::string("cabinet_setup=") + (setup ? "ran" : "skipped"));
        if (setup) setScreen(Screen::Setup);
        else beginPlaying();
    }

    void beginPlaying() {
        mapper_->rebaseline();
        base_ = game_.frames();
        clock_->resume(nsNow());
        setScreen(Screen::Playing);
    }

    void enterPause() {
        if (screen_ != Screen::Playing) return;
        game_.save();
        audio_.pause();
        clock_->pause(nsNow());
        setScreen(Screen::Paused);
    }

    void leavePause() {
        mapper_->rebaseline();
        queue_->reset();
        audio_.resume();
        clock_->resume(nsNow());
        setScreen(Screen::Playing);
    }

    void saveSettings() {
        if (dir_.empty()) return;
        const std::string path = dir_ + "settings.ini", tmp = path + ".tmp";
        { std::ofstream f(tmp, std::ios::binary | std::ios::trunc); f << dusa::writeSettings(settings_); if (!f) return; }
        std::error_code ec;
        std::filesystem::rename(tmp, path, ec);
        if (ec) std::filesystem::remove(tmp, ec);
    }

    void applySettingsLive() {
        game_.applySettings(settings_);
        mapper_->setSettings(settings_);
    }

    void onKey(Windows::System::VirtualKey k, bool down) {
        using VK = Windows::System::VirtualKey;
        switch (k) {
            case VK::Up: ui_.key(ImGuiKey_UpArrow, down); break;
            case VK::Down: ui_.key(ImGuiKey_DownArrow, down); break;
            case VK::Left: ui_.key(ImGuiKey_LeftArrow, down); break;
            case VK::Right: ui_.key(ImGuiKey_RightArrow, down); break;
            case VK::Enter: ui_.key(ImGuiKey_Enter, down); break;
            case VK::Space: ui_.key(ImGuiKey_Space, down); break;
            case VK::Escape: ui_.key(ImGuiKey_Escape, down); break;
            case VK::F3: if (down) overlayOn_ = !overlayOn_; break;
            default: break;
        }
    }

    const dusa::PadState* activePad(const std::vector<dusa::PadState>& pads) const {
        const dusa::PadState* best = nullptr;
        for (const auto& p : pads) if (p.connected && (!best || p.lastActive > best->lastActive)) best = &p;
        return best;
    }

    bool tick() {
        const double now = nowSeconds();
        const double dt = lastTick_ > 0 ? now - lastTick_ : 1.0 / 60;
        lastTick_ = now;

        std::vector<dusa::PadState> pads;
        std::vector<dusa::WheelState> wheels;
        pads_->poll(now, pads, wheels);
        if (diag_.hasPadScript()) pads.push_back(diag_.scriptedPad(tick_, now));
        // A racing wheel's buttons use the same layout: the menus and the overlay chord read them as another pad.
        std::vector<dusa::PadState> uiPads = pads;
        for (const auto& w : wheels) {
            dusa::PadState p;
            p.id = w.id; p.connected = w.connected; p.buttons = w.buttons; p.lastActive = w.lastActive;
            uiPads.push_back(p);
        }

        // View + Menu held for 3 s (on any pad) shows or hides the speed overlay
        bool chord = false;
        for (const auto& p : uiPads) chord |= (p.buttons & dusa::padBit(dusa::Pad::Start)) && (p.buttons & dusa::padBit(dusa::Pad::View));
        if (overlayHold_.update(chord, now)) overlayOn_ = !overlayOn_;
        // Menu is both Start and Pause: letting go of it at the end of this chord must not open the pause menu.
        chordSuppressPause_ = chord || chordPrev_;
        chordPrev_ = chord;

        if (resumeCheckAt_ > 0 && now >= resumeCheckAt_) resumeCheckAt_ = 0;

        bool gameVisible = false;
        float dim = 0.f;
        bool wantUi = true;
        if (screen_ == Screen::Playing) {
            wantUi = false;
            gameVisible = true;
            if (!playingTick(now, pads, wheels)) return false;
        } else {
            gameVisible = screen_ == Screen::Paused || (screen_ == Screen::Settings && settingsFrom_ == Screen::Paused);
            dim = gameVisible ? 0.55f : 0.f;
            uiTick(now, dt, uiPads);
            if (quit_) return false;
        }
        if (screen_ == Screen::Playing && !gameVisible) gameVisible = true;   // switched to Playing this tick

        // ---- draw ----
        if (!presenter_.beginFrame()) { log("device lost"); return false; }
        if (gameVisible && game_.running()) {
            const int w = game_.width(), h = 384;
            const dusa::Rect r = dusa::scaleRect(w, h, presenter_.width(), presenter_.height(), settings_.scale, w > 496 ? double(w) / double(h) : 0.0);
            presenter_.drawGame(game_.screen().data(), w, h, r, settings_.smoothing, settings_.crt, dim);
        }
        if (wantUi) ui_.render();
        const dusa::OverlayImage* ov = nullptr;
        if (overlayOn_) {
            if (now - overlayBuilt_ > 0.25 || overlayImg_.w == 0) { // text refreshed four times a second
                dusa::PerfStats s = perf_.stats(now);
                if (queue_) { s.queuedMs = queue_->queuedMs(); s.ratio = queue_->ratio(); s.underruns = queue_->underruns(); }
                overlayImg_ = dusa::renderOverlay(dusa::overlayLines(s), std::max(2, presenter_.height() / 270));
                overlayBuilt_ = now;
            }
            ov = &overlayImg_;
        }
        if (ov) presenter_.drawOverlay(*ov);
        const bool tickShot = diag_.active() && diag_.tickShotAt(tick_);
        const bool frameShot = diag_.active() && screen_ == Screen::Playing && diag_.windowShotAt(game_.frames() - base_);
        std::vector<uint32_t> shot;
        if (!presenter_.endFrame(tickShot || frameShot ? &shot : nullptr)) { log("device lost"); return false; }
        if (tickShot) diag_.saveTickShot(tick_, shot, presenter_.width(), presenter_.height());
        if (frameShot) diag_.saveWindowShot(game_.frames() - base_, shot, presenter_.width(), presenter_.height());

        ++tick_;
        if (diag_.active() && diag_.onTick(tick_, nowSeconds())) return false;
        return true;
    }

    bool playingTick(double now, const std::vector<dusa::PadState>& pads, const std::vector<dusa::WheelState>& wheels) {
        mapper_->setGameState(game_.speed(), game_.spring());
        const dusa::MapResult m = mapper_->map(pads, wheels, now);
        if (m.pause && !chordSuppressPause_) { enterPause(); return true; }

        const int due = clock_->framesDue(nsNow());
        const double t0 = nowSeconds();
        for (int i = 0; i < due; ++i) {
            rt::Inputs in = diag_.active() ? diag_.inputs(game_.frames() - base_) : m.in;
            if (diag_.active()) {
                const int a = diag_.aspectAt(game_.frames() - base_);
                if (a >= 0) { settings_.aspect = dusa::Aspect(a); game_.applySettings(settings_); }
            }
            testHold_.apply(game_.frames(), in.in0);
            game_.runFrame(in);
            game_.takeAudio(*queue_, settings_);
            if (diag_.active()) {
                const int ov = diag_.overlayAt(game_.frames() - base_);
                if (ov >= 0) overlayOn_ = ov != 0;
                if (diag_.onFrame(game_, audio_, *queue_, nowSeconds(), game_.frames() - base_)) return false;
            }
        }
        perf_.tick(now, due, due ? (nowSeconds() - t0) * 1000.0 / due : 0.0);
        return true;
    }

    void uiTick(double now, double dt, const std::vector<dusa::PadState>& pads) {
        // Setup runs a slice of the first-run script each tick, so the window stays alive
        if (screen_ == Screen::Setup) {
            float p = 0.f;
            const double t0 = nowSeconds();
            do { p = game_.stepCabinetSetup(10); } while (p < 1.f && nowSeconds() - t0 < 0.008);
            setupProgress_ = p;
            if (p >= 1.f) { beginPlaying(); return; }
        }
        if (screen_ == Screen::Importing && importJob_ && importJob_->done) {
            const dusa::ImportResult r = importJob_->result;
            importJob_.reset();
            if (r.outcome == dusa::ImportOutcome::Ok) setScreen(Screen::Title);
            else { romLines_ = dusa::romErrorLines(r); setScreen(Screen::RomError); }
        }

        ui_.newFrame(presenter_.width(), presenter_.height(), dt, pads);
        const bool first = screenFirst_ > 0;   // ask for the focus on the first few frames: a window's very first frame can miss it
        if (screenFirst_ > 0) --screenFirst_;
        switch (screen_) {
            case Screen::Setup:
                dusa::screens::busy("Setting up Daytona USA...", setupProgress_);
                break;
            case Screen::Importing: {
                const int dots = int(now * 2) % 4;
                dusa::screens::busy(std::string("Looking for daytona.zip on a USB drive") + std::string(size_t(dots), '.'), -1.f);
                break;
            }
            case Screen::RomError:
                switch (dusa::screens::romError(romLines_, first)) {
                    case dusa::RomErrorChoice::Retry: startImport(); break;
                    case dusa::RomErrorChoice::Exit: quit_ = true; break;
                    default: break;
                }
                break;
            case Screen::Title:
                switch (dusa::screens::title(first)) {
                    case dusa::TitleChoice::Play: startGame(); break;
                    case dusa::TitleChoice::Settings: openSettings(Screen::Title); break;
                    case dusa::TitleChoice::Exit: quit_ = true; break;
                    default: break;
                }
                break;
            case Screen::Paused:
                switch (dusa::screens::paused(first)) {
                    case dusa::PauseChoice::Resume: leavePause(); break;
                    case dusa::PauseChoice::Settings: openSettings(Screen::Paused); break;
                    case dusa::PauseChoice::Reset:
                        if (game_.reset()) { queue_->reset(); beginPlayingAfterReset(); }
                        break;
                    case dusa::PauseChoice::TestMenu: testHold_.arm(); leavePause(); break;
                    case dusa::PauseChoice::Quit:
                        game_.stop();
                        audio_.pause();
                        setScreen(Screen::Title);
                        break;
                    default: break;
                }
                break;
            case Screen::Settings: {
                bool changed = false;
                const bool back = dusa::screens::settings(settings_, settingsState_, activePad(pads), now, changed);
                if (changed) applySettingsLive();
                if (back) {
                    saveSettings();
                    applySettingsLive();
                    setScreen(settingsFrom_);
                }
                break;
            }
            case Screen::Playing: break;
        }
    }

    void beginPlayingAfterReset() {
        mapper_->rebaseline();
        audio_.resume();
        clock_->resume(nsNow());
        base_ = game_.frames();
        setScreen(Screen::Playing);
    }

    void openSettings(Screen from) {
        settingsFrom_ = from;
        settingsState_ = dusa::SettingsState{};
        setScreen(Screen::Settings);
    }

    void onSuspending() {
        game_.save();
        saveSettings();
        if (screen_ == Screen::Playing) enterPause();   // come back to the pause screen, not into a running race
    }
    void onResuming() {
        resumeCheckAt_ = nowSeconds() + 2.0;
    }

    CoreWindow window_{nullptr};
    std::string dir_, romPath_;
    dusa::Settings settings_;
    dusa::Presenter presenter_;
    dusa::Ui ui_;
    dusa::Game game_;
    dusa::AudioOut audio_;
    dusa::Diag diag_;
    std::unique_ptr<dusa::AudioQueue> queue_;
    std::unique_ptr<dusa::InputMapper> mapper_;
    std::unique_ptr<dusa::Gamepads> pads_;
    std::unique_ptr<dusa::FrameClock> clock_;
    dusa::PerfMeter perf_;
    dusa::HoldToggle overlayHold_{3.0};
    bool chordPrev_ = false, chordSuppressPause_ = false;
    dusa::OverlayImage overlayImg_;
    rt::TestHold testHold_;
    std::shared_ptr<dusa::ImportJob> importJob_;
    std::vector<std::string> romLines_;
    dusa::SettingsState settingsState_;
    Screen screen_ = Screen::Importing, settingsFrom_ = Screen::Title;
    float setupProgress_ = 0;
    double overlayBuilt_ = 0, lastTick_ = 0, resumeCheckAt_ = 0;
    uint64_t base_ = 0, tick_ = 0;
    bool quit_ = false, overlayOn_ = false, firstScreen_ = true;
    int screenFirst_ = 3;
};

} // namespace

int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    winrt::init_apartment();
    CoreApplication::Run(make<App>());
    return 0;
}
