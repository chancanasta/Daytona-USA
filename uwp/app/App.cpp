// Daytona USA for Xbox: the UWP host. A CoreApplication view with its own main loop.
#include "app/AudioOut.h"
#include "app/Diag.h"
#include "app/Game.h"
#include "app/Gamepads.h"
#include "app/Presenter.h"
#include "core/AudioQueue.h"
#include "core/InputMapper.h"
#include "core/Overlay.h"
#include "core/Pacing.h"
#include "core/PerfMeter.h"
#include "core/Settings.h"

#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Core.h>

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

using namespace winrt;
using namespace winrt::Windows::ApplicationModel;
using namespace winrt::Windows::ApplicationModel::Core;
using namespace winrt::Windows::UI::Core;

namespace {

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
        window.KeyDown([this](auto&&, KeyEventArgs const& e) {
            if (e.VirtualKey() == Windows::System::VirtualKey::F1) cycleAspect_ = true; // temporary debug key (Task 6)
            if (e.VirtualKey() == Windows::System::VirtualKey::F3) overlayOn_ = !overlayOn_;
        });
    }
    void Load(hstring const&) {}
    void Uninitialize() {}

    void Run() {
        window_.Activate();
        if (!init()) { fatalLoop(); return; }
        const double refreshHz = 60.0;
        clock_ = std::make_unique<dusa::FrameClock>(refreshHz);
        clock_->resume(nsNow());
        while (!quit_) {
            window_.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
            if (quit_) break;
            if (!tick()) break;
        }
        game_.save();
        audio_.stop();
        if (diag_.active()) CoreApplication::Exit();
    }

private:
    uint64_t nsNow() const { return uint64_t(nowSeconds() * 1e9); }

    void log(const std::string& line) {
        std::ofstream f(dir_ + "app-log.txt", std::ios::app);
        f << line << "\n";
    }

    bool init() {
        dir_ = toUtf8(Windows::Storage::ApplicationData::Current().LocalFolder().Path()) + "\\";
        std::string err;
        if (!presenter_.init(window_, err)) { log("presenter: " + err); return false; }
        settings_ = dusa::readSettings(readAll(dir_ + "settings.ini"));
        mapper_ = std::make_unique<dusa::InputMapper>(settings_);
        pads_ = std::make_unique<dusa::Gamepads>();
        diag_.load(dir_);
        const std::string rom = dir_ + "roms\\daytona.zip";
        if (!game_.start(rom, dir_, settings_, err)) { log("game: " + err); return false; }
        const bool setup = game_.fresh();
        if (setup) game_.runCabinetSetup(); // Task 8 shows this as a setup screen
        diag_.note(std::string("cabinet_setup=") + (setup ? "ran" : "skipped"));
        base_ = game_.frames();
        queue_ = std::make_unique<dusa::AudioQueue>(game_.fmRate(), game_.pcmRate());
        if (!audio_.start(queue_.get())) log("audio: XAudio2 unavailable, running silent");
        return true;
    }

    // Nothing to play (no ROM yet, or a start failure): a dark screen until the app is closed. Task 8 draws the error screen.
    void fatalLoop() {
        while (!quit_) {
            window_.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
            if (!presenter_.clear(0.25f, 0.f, 0.f)) break;
        }
        if (diag_.active()) CoreApplication::Exit();
    }

    bool tick() {
        const double now = nowSeconds();
        if (cycleAspect_) {
            cycleAspect_ = false;
            settings_.aspect = dusa::Aspect((int(settings_.aspect) + 1) % 4);
            game_.applySettings(settings_);
            mapper_->setSettings(settings_);
        }
        std::vector<dusa::PadState> pads;
        std::vector<dusa::WheelState> wheels;
        pads_->poll(now, pads, wheels);
        mapper_->setGameState(game_.speed(), game_.spring());
        const dusa::MapResult m = mapper_->map(pads, wheels, now);
        if (resumeCheckAt_ > 0 && now >= resumeCheckAt_) { // a burst after a resume would show as far more than ~115 frames in 2 s
            log("2 s after resume: frames run=" + std::to_string(game_.frames() - resumeCheckFrames_));
            resumeCheckAt_ = 0;
        }

        // View + Menu held for 3 s (on any pad) shows or hides the speed overlay
        bool chord = false;
        for (const auto& p : pads) chord |= (p.buttons & dusa::padBit(dusa::Pad::Start)) && (p.buttons & dusa::padBit(dusa::Pad::View));
        if (overlayHold_.update(chord, now)) overlayOn_ = !overlayOn_;

        const int due = clock_->framesDue(nsNow());
        const double frameT0 = nowSeconds();
        for (int i = 0; i < due; ++i) {
            if (diag_.active()) {
                const int a = diag_.aspectAt(game_.frames() - base_);
                if (a >= 0) { settings_.aspect = dusa::Aspect(a); game_.applySettings(settings_); }
                game_.runFrame(diag_.inputs(game_.frames() - base_));
            } else {
                game_.runFrame(m.in);
            }
            game_.takeAudio(*queue_, settings_);
            if (diag_.active()) {
                const int ov = diag_.overlayAt(game_.frames() - base_);
                if (ov >= 0) overlayOn_ = ov != 0;
            }
            if (diag_.active() && diag_.onFrame(game_, audio_, *queue_, nowSeconds(), game_.frames() - base_)) return false;
        }

        perf_.tick(now, due, due ? (nowSeconds() - frameT0) * 1000.0 / due : 0.0);

        const dusa::OverlayImage* ov = nullptr;
        if (overlayOn_) {
            if (now - overlayBuilt_ > 0.25 || overlayImg_.w == 0) { // text refreshed four times a second
                dusa::PerfStats s = perf_.stats(now);
                s.queuedMs = queue_->queuedMs();
                s.ratio = queue_->ratio();
                s.underruns = queue_->underruns();
                overlayImg_ = dusa::renderOverlay(dusa::overlayLines(s), std::max(2, presenter_.height() / 270));
                overlayBuilt_ = now;
            }
            ov = &overlayImg_;
        }
        const bool wantShot = diag_.active() && diag_.windowShotAt(game_.frames() - base_);
        std::vector<uint32_t> shot;

        const int w = game_.width(), h = 384;
        const dusa::Rect r = dusa::scaleRect(w, h, presenter_.width(), presenter_.height(), settings_.scale, dusa::aspectRatio(settings_.aspect));
        if (!presenter_.draw(game_.screen().data(), w, h, r, settings_.smoothing, settings_.crt, ov, wantShot ? &shot : nullptr)) {
            log("device lost");
            return false;
        }
        if (wantShot) diag_.saveWindowShot(game_.frames() - base_, shot, presenter_.width(), presenter_.height());
        return true;
    }

    void onSuspending() {
        log("suspending frames=" + std::to_string(game_.frames()));
        game_.save();
        audio_.pause();
        if (clock_) clock_->pause(nsNow());
    }
    void onResuming() {
        log("resuming frames=" + std::to_string(game_.frames()));
        resumeCheckAt_ = nowSeconds() + 2.0;
        resumeCheckFrames_ = game_.frames();
        if (queue_) queue_->reset();
        audio_.resume();
        if (clock_) clock_->resume(nsNow());
    }

    CoreWindow window_{nullptr};
    std::string dir_;
    dusa::Settings settings_;
    dusa::Presenter presenter_;
    dusa::Game game_;
    dusa::AudioOut audio_;
    dusa::Diag diag_;
    std::unique_ptr<dusa::AudioQueue> queue_;
    std::unique_ptr<dusa::InputMapper> mapper_;
    std::unique_ptr<dusa::Gamepads> pads_;
    std::unique_ptr<dusa::FrameClock> clock_;
    dusa::PerfMeter perf_;
    dusa::HoldToggle overlayHold_{3.0};
    dusa::OverlayImage overlayImg_;
    double overlayBuilt_ = 0;
    bool overlayOn_ = false;
    double resumeCheckAt_ = 0;
    uint64_t resumeCheckFrames_ = 0;
    uint64_t base_ = 0; // game frames run before play starts (the first-run setup)
    bool quit_ = false, cycleAspect_ = false;
};

} // namespace

int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    winrt::init_apartment();
    CoreApplication::Run(make<App>());
    return 0;
}
