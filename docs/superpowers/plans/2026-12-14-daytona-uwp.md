# Daytona USA (recompiled) — UWP Port Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A self-contained `DaytonaUSA.appx` for Xbox Series S Dev Mode that runs alphanu1's recompiled Daytona USA (set `daytona`) from the user's own ROM, with its own controller-driven UI and settings.

**Architecture:** A new C++/WinRT UWP front end, modelled on upstream's PS Vita port, sits over upstream's SDL-free `rt::GameLoop` runtime and the game code recompiled on the PC from the user's ROM. D3D11 presents the software-rendered screen, XAudio2 plays the resampled sound board output, Windows.Gaming.Input feeds `rt::Inputs`, and Dear ImGui (DX11 backend) draws the UI. Platform-neutral logic lives in `uwp/core` with desktop unit tests.

**Tech Stack:**
- Upstream daytona-arcade-recomp `de1fc57` (C++20, BSD-3).
- Visual Studio 2022 (v143), with CMake `CMAKE_SYSTEM_NAME=WindowsStore` and `CMAKE_SYSTEM_VERSION=10.0`.
- C++/WinRT, D3D11, XAudio2.
- Dear ImGui (the version upstream pins), doctest.

**Spec:** `docs/superpowers/specs/2026-12-14-daytona-uwp-design.md`

## Global Constraints

- One appx. Nothing else is installed, downloaded or configured besides the appx and `daytona.zip`.
- The only set is MAME `daytona` (Revision A): `M2_ROMSET="daytona"`. Generated code is built from the user's ROM, never committed or shared.
- Upstream is pinned at `de1fc57`. Don't edit files under `external/`; any change goes in `patches/` as a small `.patch` applied by the build script.
- Game rate: `rt::GameLoop::kFrameHz` (≈ 57.524 Hz). Full speed with no audio underruns in races is a hard requirement.
- The screen comes from `screen()`: `screen_width()×384`, 0xAARRGGBB. The width changes with aspect.
- Inputs (`rt::Inputs`):
  - steer/accel/brake are ADC values 0x20–0xe0 (steer centre 0x80, pedals rest 0x20);
  - `in0`/`in1`/`in2` are active-low in MAME's IN0/IN1/IN2 layout;
  - gear `g` (1–4) is set as `in1 = (in1 & ~0x70) | (gearvalue[g] << 4)` with `gearvalue = {0,2,1,6,5}`.
- Default pad mapping: left stick = steer, RT = accelerate, LT = brake, LB/RB = shift down/up, A/B/X/Y = View 1–4, Start = start, Menu+View held = coin. View alone = pause.
- Data lives in `ApplicationData::Current().LocalFolder()`: `roms\daytona.zip`, `settings.ini`, `ioboard_eeprom.bin`, `backup_ram.bin`.
- UI copy says "Daytona USA". Never show "recomp", "emulator", "ROM set", "MAME" or file paths, except on the ROM error screen, which must name `daytona.zip` and the missing files.
- No Sega logos or art. Tile and splash art is our own.
- Never modify `C:\dev\XBox\daytona.zip` or anything in `C:\dev\XBox\backup\`. Copy the zip, don't move it.

## Review Focus

1. **The ROM on the USB drive is the wrong set or incomplete** (e.g. `daytona93`, `daytonase`, or a file missing). Expected: a message naming `daytona.zip` and up to 6 problem files, with no crash and no partial copy left behind. Pinned in Task 5 (`rejects wrong set`, `failed copy leaves no file`).
2. **The controller disconnects mid-race.** Expected: auto-pause into the overlay. Pinned in Task 4 (`disconnect requests pause`).
3. **`settings.ini` is corrupt or has out-of-range values.** Expected: defaults or clamped values, and the app starts. Pinned in Task 3.
4. **Suspend/resume (Guide button, quick resume) or termination while suspended.** Expected: no speed burst after resume, and high scores and EEPROM survive termination because they're saved on suspend. Pinned in Task 4 (`pacer pause no burst`) and Task 7 (manual).
5. **The aspect changes during play** (16:9 to original). Expected: the texture is resized with no stretched or garbage frame, and the scale stays correct. Pinned in Task 4 (`scale rect for wide screen`) and Task 7 (manual).

---

## File Structure

```
C:\dev\XBox\
├── .gitignore                 # roms/, build*/, external build dirs, *.zip, backup/
├── external\daytona-recomp\   # git submodule @ de1fc57
├── patches\                   # *.patch for upstream (only if needed)
├── scripts\
│   ├── recompile.ps1          # copies daytona.zip into upstream roms/, runs upstream setup for set daytona, applies patches
│   └── build-uwp.ps1          # configures and builds uwp/ (WindowsStore) and produces the appx
├── uwp\
│   ├── CMakeLists.txt         # targets: daytona_runtime (upstream sources), daytona_gen (generated), uwpcore, uwp_tests, DaytonaUSA (app)
│   ├── core\
│   │   ├── Settings.{h,cpp}       # settings model, ini read/write, clamping
│   │   ├── InputMapper.{h,cpp}    # device states -> rt::Inputs, pause/coin chords, device selection
│   │   ├── Pacing.{h,cpp}         # wraps upstream app::Pacer; scaleRect
│   │   ├── AudioQueue.{h,cpp}     # fm/pcm -> 48 kHz stereo s16, rate control (ported from vita audio.h/audio_rate.h)
│   │   └── RomStore.{h,cpp}       # validate (rt::check_rom_set) + atomic copy into LocalState
│   ├── app\
│   │   ├── App.cpp                # CoreApplication, main loop, lifecycle
│   │   ├── Game.{h,cpp}           # owns rt::GameLoop, save/load eeprom + backup RAM
│   │   ├── Presenter.{h,cpp}      # D3D11 swap chain, screen texture, Present.hlsl
│   │   ├── Present.hlsl
│   │   ├── AudioOut.{h,cpp}       # XAudio2 voice fed by AudioQueue
│   │   ├── Gamepads.{h,cpp}       # Windows.Gaming.Input -> InputMapper structs
│   │   ├── UsbImport.{h,cpp}      # KnownFolders::RemovableDevices scan -> RomStore
│   │   ├── Ui.{h,cpp}             # ImGui setup (dx11 backend, gamepad nav, fonts, style)
│   │   ├── Screens.{h,cpp}        # Title, Settings, Pause, Error, Importing
│   │   ├── Package.appxmanifest
│   │   └── Assets\                # our own tile/splash PNGs
│   └── tests\                     # doctest, desktop x64: SettingsTests, InputMapperTests, PacingTests, AudioQueueTests, RomStoreTests
├── docs\xbox-deploy.md
└── README.md
```

---

### Task 1: Recompile the game and check the desktop reference build

**Files:** Create `.gitignore`, `scripts/recompile.ps1`, and the submodule `external/daytona-recomp`

**Interfaces:**
- Produces: upstream's generated sources for set `daytona` (record the exact paths in `scripts/recompile.ps1` output, e.g. `<upstream build>/daytona/*.cpp`, `daytona_tgp/tgp_gen.cpp`, `daytona_snd/snd_gen.cpp`), and a working desktop `daytona-rev.exe`.

- [ ] **Step 1:** Run `git init` in `C:\dev\XBox` and add `.gitignore`. Check that `daytona.zip` and `backup/` aren't tracked. Commit `docs/`.
- [ ] **Step 2:** `git submodule add https://github.com/alphanu1/daytona-arcade-recomp external/daytona-recomp`, then check out `de1fc57`.
- [ ] **Step 3:** Write `scripts/recompile.ps1`. It should:
  - copy `C:\dev\XBox\daytona.zip` to `external\daytona-recomp\roms\daytona.zip` (a copy; the original is untouched);
  - run upstream `setup.ps1`, following its `docs/getting-started.md`;
  - print the generated-source directories.
- [ ] **Step 4: Verify.** Run `scripts\recompile.ps1`.
  - Expected: it finishes with no ROM rejection, the generated `daytona` sources exist, and `daytona-rev.exe` is built.
  - Launch `daytona-rev.exe`, play one race with a pad, and confirm picture, sound and controls. This is the reference everything else is compared against.
  - If the ROM is rejected, stop and report upstream's message to the user.
- [ ] **Step 5: Commit** with the message `build: pin daytona-arcade-recomp and recompile set daytona`.

### Task 2: Runtime builds as a UWP static library; headless smoke test

**Files:** Create `uwp/CMakeLists.txt`, `scripts/build-uwp.ps1`, `uwp/tests/SmokeRun.cpp` (desktop console target `uwp_smoke`), and `patches/*.patch` only if needed

**Interfaces:**
- Produces these CMake targets, usable in both desktop and WindowsStore configs:
  - `daytona_runtime`: upstream `src/runtime`, `src/i960`, `src/m68k`, softfloat, ymfm, lzma; mirror the source list in `platform/vita/CMakeLists.txt` and use upstream's own `geo.cpp`, not Vita's;
  - `daytona_gen`: the generated sources from Task 1.

  Both are built with `M2_ROMSET="daytona"` and `M2_FAST_BUS` (this removes the per-read `getenv`).

- [ ] **Step 1:** Write `uwp/CMakeLists.txt` with these targets. Expect two build trees, desktop (`build-desktop/`) for tests and smoke, and WindowsStore (`build-uwp/`) for the app. `scripts/build-uwp.ps1` configures both with VS 2022 x64.
- [ ] **Step 2:** `uwp_smoke <zip> <frames>`: `rt::GameLoop(rt::import_rom_set(zip))`, run N frames with default `rt::Inputs`, then print `frames=<n> width=<w> height=384 ms_per_frame=<x> nonblack=<count>`.
- [ ] **Step 3: Verify on desktop.** Run `uwp_smoke <scratch copy of daytona.zip> 3600`.
  - Expected: exit 0, `width=496`, `nonblack > 0`, and `ms_per_frame` well under 17.4. Record the value.
- [ ] **Step 4: Verify the WindowsStore build.** Build `daytona_runtime` and `daytona_gen` in `build-uwp/`.
  - Expected: it compiles and archives.
  - Fix each UWP CRT/API error with a define, a shim header in `uwp/core/compat/`, or a minimal patch in `patches/`, in that order of preference. List each fix in the commit message.
- [ ] **Step 5: Commit** with the message `build: upstream runtime and generated game as UWP static libs`.

### Task 3: Settings

**Files:** Create `uwp/core/Settings.{h,cpp}`, `uwp/tests/SettingsTests.cpp`, `uwp/tests/test_main.cpp`

**Interfaces:**
- Produces:
  ```cpp
  enum class Aspect { Original, W16x10, W16x9, W21x9 };
  enum class ScaleMode { Fit, Integer, Stretch };
  enum class Act { SteerLeft, SteerRight, Accelerate, Brake, GearUp, GearDown, View1, View2, View3, View4, Start, Coin, Pause, kCount };
  enum class Pad { A, B, X, Y, LB, RB, LT, RT, Start, View, Up, Down, Left, Right, LStickL, LStickR, LStickU, LStickD, RStickL, RStickR, None };
  struct Settings {
    Aspect aspect = Aspect::Original; bool hudEdges = false; bool stretchBackdrop = false;
    ScaleMode scale = ScaleMode::Fit; bool smoothing = true; bool crt = false; int drawDistance = 0; // -2..2
    float volume = 0.8f, music = 1.0f, effects = 1.0f;                                                 // 0..1
    float deadzone = 0.08f; float stickRange = 0.6f; float stickExpo = 2.6f; bool gamepadFix = true; bool steerInvert = false;
    std::array<Pad, size_t(Act::kCount)> bind;                                                        // defaults per Global Constraints
  };
  Settings defaultSettings();
  Settings readSettings(std::string_view ini);   // never throws; unknown keys ignored; bad values -> default; out of range -> clamped
  std::string writeSettings(const Settings&);
  double aspectRatio(Aspect);                     // Original -> 0 (upstream convention), 16:10 -> 1.6, ...
  ```
  `Coin` is bound to `Pad::None` by default. The coin chord (Menu+View held 1 s) is in InputMapper, which also sends a coin with Start when free play is off in the game.
- [ ] **Step 1: Write failing tests.**
  - `defaults match constraints`: RT→Accelerate, LT→Brake, LB→GearDown, RB→GearUp, A/B/X/Y→View1..4, Start→Start, View→Pause, LStickL/R→SteerLeft/Right.
  - `round trip`: a non-default value survives `write` then `read`.
  - `corrupt ini gives defaults`: `"\x01garbage==\n=="` reads as defaults.
  - `clamps`: volume=3 becomes 1, drawDistance=9 becomes 2, deadzone=-1 becomes 0.
  - `unknown keys ignored`.
  - `aspect ratios`: Original→0, W16x9→16/9.
- [ ] **Step 2:** Build `uwp_tests` and run `uwp_tests -tc="*settings*"`. Expected: FAIL.
- [ ] **Step 3:** Implement `key=value` lines. Use the same style as upstream `launcher.ini`, but our own keys.
- [ ] **Step 4:** Run the tests. Expected: PASS.
- [ ] **Step 5: Commit** with the message `feat(core): settings`.

### Task 4: Input mapping and pacing

**Files:** Create `uwp/core/InputMapper.{h,cpp}`, `uwp/core/Pacing.{h,cpp}`, `uwp/tests/InputMapperTests.cpp`, `uwp/tests/PacingTests.cpp`

**Interfaces:**
- Consumes: `Settings`, `Act`, `Pad` (Task 3), `rt::Inputs` (upstream `runtime/m2_board.h`), and `app::Pacer`/`choose_pacing` (upstream `src/app/pacing.{h,cpp}`, compiled into `uwpcore`; it's SDL-free).
- Produces:
  ```cpp
  struct PadState   { uint64_t id; bool connected; float lx, ly, rx, ry, lt, rt; uint32_t buttons; /* bit per Pad */ double lastActive; };
  struct WheelState { uint64_t id; bool connected; float wheel; float throttle, brake; uint32_t buttons; bool shiftUp, shiftDown; double lastActive; };
  struct MapResult  { rt::Inputs in; bool pause; int gear; };
  class InputMapper {
  public:
    explicit InputMapper(const Settings&);
    void setMenuScreen(bool menu);     // GameLoop::menu_screen(): upstream's slow steering on 2D menus
    MapResult map(const std::vector<PadState>&, const std::vector<WheelState>&, double now);
  };
  class FrameClock {                   // wraps app::Pacer in Clock mode
  public:
    explicit FrameClock(double refreshHz);
    int framesDue(uint64_t nowNs);     // never > 2
    void pause(uint64_t nowNs);        // UI open / suspended: nothing owed
  };
  struct Rect { float x, y, w, h; };
  Rect scaleRect(int srcW, int srcH, int dstW, int dstH, ScaleMode, double aspectOr0);
  ```
- [ ] **Step 1: Write failing tests.**
  - `steer centre and lock`: lx=0 gives steer 0x80, lx=1 gives 0xe0, lx=-1 gives 0x20.
  - `pedals`: rt=1 gives accel 0xe0, rt=0 gives 0x20; brake works the same way.
  - `deadzone`: lx=0.05 gives 0x80.
  - `gamepad fix` (if on, reuse upstream `Controls::sample` stick maths: `stick_range`/`stick_expo`; compare a few values against upstream's formula).
  - `views active low`: holding A clears in0 bit 0x20 (VR1); see the MAME port table for VR2–4 bits.
  - `start`: clears in0 bit 0x10.
  - `gears`: RB×2 from gear 1 gives gear 3 and in1 bits 0x70 equal `1<<4`. Gear clamps at 1–4.
  - `device selection`: a wheel beats pads, and the most recently active pad wins. Never sum devices.
  - `disconnect requests pause`: fires once.
  - `View edge pauses`: the edge triggers it, not the level.
  - `coin chord`: Menu+View held 1 s pulses coin (in0 bit 0x01 low) for ~3 frames.
  - `pacer averages 57.52`: 3600 ticks at 60 Hz give 3452±1 frames.
  - `pacer pause no burst`: pause, then a 5 s gap, gives ≤1 frame due.
  - `scale rect for wide screen`: a 682×384 source (16:9) in 1920×1080 Fit gives the full height and width 1920.
  - `scale rect original fit`: 496×384 with 4:3 display gives (240,0,1440,1080).
  - `integer`: 2×.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement. Copy the needed maths from upstream `src/app/controls.cpp` with the BSD notice kept at the top of `InputMapper.cpp`.
- [ ] **Step 4:** Run the tests. Expected: PASS.
- [ ] **Step 5: Commit** with the message `feat(core): input mapping and frame pacing`.

### Task 5: Audio queue and ROM store

**Files:** Create `uwp/core/AudioQueue.{h,cpp}`, `uwp/core/RomStore.{h,cpp}`, `uwp/tests/AudioQueueTests.cpp`, `uwp/tests/RomStoreTests.cpp`

**Interfaces:**
- Produces:
  ```cpp
  class AudioQueue {                     // producer: game thread; consumer: XAudio2 callback thread
  public:
    AudioQueue(double fmRate, double pcmRate, int outRate = 48000, double cushionMs = 60);
    void push(const std::vector<float>& fm, const std::vector<float>& pcm, float master, float music, float effects);
    size_t pull(int16_t* stereoOut, size_t frames);   // fills silence on underrun, counts it
    double queuedMs() const; double ratio() const; unsigned underruns() const;
    void reset();                                     // after pause/resume
  };
  enum class RomStatus { Ok, Missing, WrongSet, Incomplete, CopyFailed };
  struct RomReport { RomStatus status; std::vector<std::string> problems; };  // "<file>: missing|wrong size|wrong CRC"
  RomReport validateRom(const std::string& zipPath);                         // wraps rt::check_rom_set
  RomReport installRom(const std::string& sourceZip, const std::string& destDir); // validate, copy to destDir/daytona.zip.tmp, re-validate, rename
  ```
  Use upstream's names for the music/effects split. Port the mixing gains, silent-FM skipping and rate control from `platform/vita/audio.h` and `audio_rate.h`. Check how upstream separates music from effects (it's in `src/app/main.cpp`).
- [ ] **Step 1: Write failing tests.**
  - `resample length`: 1 s of pcm at `pcm_rate` gives about 48000 frames ±1%.
  - `underrun fills silence and counts`.
  - `ratio bounded`: the ratio stays within ±0.5% and moves toward the cushion.
  - `volume zero gives silence`.
  - `reset clears`.
  - `rejects wrong set`: a zip containing only `daytona93` program ROM names gives WrongSet or Incomplete, naming the files. Build the fake zips in the test with miniz, or with upstream's zip writer if one exists. CRC failures are expected; assert the status and that problems name the files.
  - `missing file`: a nonexistent path gives Missing.
  - `failed copy leaves no file`: a read-only or invalid dest gives CopyFailed, and no `daytona.zip` or `.tmp` is left.
  - `[real] user zip ok`: skipped unless `DAYTONA_ZIP` is set. Run it once against the scratch copy.
- [ ] **Step 2:** Run the tests. Expected: FAIL. Implement. Run again. Expected: PASS.
- [ ] **Step 3: Commit** with the message `feat(core): audio queue and ROM store`.

### Task 6: UWP app plays Daytona on the PC

**Files:** Create `uwp/app/{App.cpp, Game.{h,cpp}, Presenter.{h,cpp}, Present.hlsl, AudioOut.{h,cpp}, Gamepads.{h,cpp}, Package.appxmanifest}` and placeholder `Assets/`

**Interfaces:**
- Consumes: all of `uwpcore` (Tasks 3–5), `daytona_runtime`, `daytona_gen`.
- Produces:
  ```cpp
  class Game {
  public:
    bool start(const std::wstring& localDir, std::string& err); // import_rom_set(localDir\roms\daytona.zip), load eeprom/backup
    void applySettings(const Settings&);                         // set_aspect, set_hud_edges, set_stretch_backdrop, set_draw_distance
    void runFrame(const rt::Inputs&);
    const std::vector<uint32_t>& screen() const; int width() const;
    bool menuScreen() const;
    void takeAudio(AudioQueue&, const Settings&);
    void save();                                                  // eeprom + backup RAM, write-then-rename
    void reset();                                                 // recreate GameLoop (cold boot), keep saves
  };
  ```
- [ ] **Step 1: Manifest.** Name "Daytona USA". Capabilities: `removableStorage`. Add a `.zip` file type association. Placeholder assets for now. The app is set to Game in Device Portal, and the README covers it.
- [ ] **Step 2: Presenter.**
  - Flip-model swap chain with vsync.
  - A dynamic BGRA texture, recreated when `width()` changes.
  - `Present.hlsl`: a full-screen quad at `scaleRect`, point or linear sampling, and an optional scanline/mask term.
- [ ] **Step 3: AudioOut.** An XAudio2 source voice at 48 kHz s16 stereo. `OnBufferEnd` pulls from `AudioQueue` in 10 ms buffers, with 3 in flight.
- [ ] **Step 4: Main loop in App.cpp.**
  - Each tick: `ProcessEvents(ProcessAllIfPresent)`, poll Gamepads, map inputs, `framesDue`, `runFrame`×n (each followed by `takeAudio`), upload, draw, present.
  - Lifecycle: Suspending calls `save()`, then pause audio and the clock. Resuming resets the clock and `AudioQueue`.
  - For now, copy the ROM into `LocalState\roms\` by hand for testing.
- [ ] **Step 5: Verify on PC** (deploy to Local Machine).
  - The attract mode plays with sound, and you can start a race, steer, use the pedals, shift and change views.
  - Compare against `daytona-rev.exe` from Task 1: the same picture and sound.
  - VS Lifecycle Events Suspend/Resume: no speed burst. After Suspend and Terminate, a new high score is still there.
  - Switching the aspect setting (temporary debug key for now) changes the width cleanly.
- [ ] **Step 6: Commit** with the message `feat(app): UWP host plays Daytona`.

### Task 7: Series S deployment and speed gate (go/no-go)

**Files:** Create `docs/xbox-deploy.md`; modify `uwp/app/App.cpp` (debug overlay)

- [ ] **Step 1:** Add a debug overlay, toggled by holding View+Menu for 3 s. It shows game fps, ms per frame, frames-due histogram, audio queue ms, ratio and underruns.
- [ ] **Step 2:** Write `docs/xbox-deploy.md`. It covers:
  - enabling Dev Mode;
  - Device Portal at `https://<xbox-ip>:11443`;
  - installing the Release x64 appx and its certificate;
  - setting **App type: Game**;
  - for now, copying `daytona.zip` into LocalState via Device Portal's file explorer.
- [ ] **Step 3: User test on the Series S.** The user installs the app and plays two full races, plus attract, for 15 minutes.
  - Pass: a steady 57.5 fps game rate, 0 underruns during races, and no crash.
  - Test with both original and 16:9 aspect.
- [ ] **Step 4: If it fails, stop and report the overlay numbers. Don't continue without the user's go-ahead.**
- [ ] **Step 5: Commit** with the message `docs: Xbox deployment; perf overlay`.

### Task 8: USB import and the full UI

**Files:** Create `uwp/app/{UsbImport.{h,cpp}, Ui.{h,cpp}, Screens.{h,cpp}}`; modify `App.cpp`; add the ImGui DX11 backend sources from upstream's pinned ImGui

**Interfaces:**
- Consumes: `installRom`/`validateRom` (Task 5), `Settings` (3), `Game` (6).
- Produces: `enum class Screen { Importing, RomError, Title, Settings, Playing, Paused };`, a screen state machine in `App.cpp`, and `IAsyncOperation<RomReport> importFromUsb(std::wstring localDir)`.

Screen flow and copy:
```
Launch -> roms\daytona.zip valid? -> Title : Importing
Importing: "Looking for daytona.zip on a USB drive..." -> success -> Title
RomError (one message, A = Try again):
  no USB drive:       "Insert a USB drive with daytona.zip in its top folder."
  not found:          "daytona.zip wasn't found in the top folder of the USB drive."
  wrong/incomplete:   "This daytona.zip can't be used:" + up to 6 problems + "+N more"
Title:   DAYTONA USA   [ PLAY ]  [ SETTINGS ]  [ EXIT ]
Paused:  [ RESUME ] [ SETTINGS ] [ RESET GAME ] [ OPEN TEST MENU ] [ QUIT TO TITLE ]
Settings tabs (LB/RB switch tabs, B back; changes apply live, saved on leaving):
  Display  Aspect, HUD at edges, Stretch backdrop, Scaling, Smoothing, CRT filter, Draw distance
  Audio    Volume, Music, Effects
  Controls each action: "press a button" rebinding; Dead zone; Steering response; Gamepad steering fix; Invert; Restore defaults
```
- [ ] **Step 1: UsbImport.** Enumerate `KnownFolders::RemovableDevices()`. Take the first drive whose root has `daytona.zip`. Copy it via `StorageFile::CopyAsync` into `LocalState\import\` first, then `installRom` into `LocalState\roms\` (keeping `installRom`'s atomic rename), then delete the import copy.
- [ ] **Step 2: Ui.**
  - ImGui with `imgui_impl_dx11`. Feed navigation from Windows.Gaming.Input with `io.AddKeyEvent(ImGuiKey_Gamepad*)` and `ImGuiConfigFlags_NavEnableGamepad`.
  - Fonts and sizing: one TTF bundled from ImGui's misc fonts (ProggyClean is too small, so use an open-licence font shipped with ImGui, such as Roboto-Medium), at 32 px for 1080p and scaled for 4K.
  - Style: dark, a high-contrast focus bar, and the "DAYTONA USA" title drawn large in our own treatment.
- [ ] **Step 3: Screens.**
  - OPEN TEST MENU uses upstream's `rt::TestHold` (`runtime/test_hold.h`) to hold Test for 3 s. Free play and difficulty are set there in the game's own menu.
  - RESET GAME calls `Game::reset()`.
  - QUIT TO TITLE and EXIT call `save()` first.
  - Disconnect or View during play opens Paused, and the clock pauses while the UI is open.
- [ ] **Step 4: Verify manually on the PC.**
  - With no ROM in LocalState and no USB drive, the right message shows.
  - A USB drive with a scratch zip that has one file removed: the message names it.
  - A good USB drive: the import works, and the next launch skips the import.
  - Every menu item works with a pad only.
  - Rebinding persists across a relaunch.
  - A corrupted `settings.ini` still launches.
  - Changing aspect or CRT from Pause applies on Resume.
- [ ] **Step 5: Commit** with the message `feat(app): USB import, title, pause and settings UI`.

### Task 9: Assets, README, final console check

**Files:** Create `uwp/app/Assets/*` (our own), `README.md`

- [ ] **Step 1:** Make simple original tile, splash and store logo art at the manifest sizes: "DAYTONA USA" text on a coloured stripe, no Sega marks.
- [ ] **Step 2:** Write `README.md` covering:
  - what it is, and credit to alphanu1/daytona-arcade-recomp (BSD-3; keep its LICENSE notice in the app's About/licence text);
  - prerequisites;
  - `scripts\recompile.ps1` and `scripts\build-uwp.ps1`;
  - deployment (link `docs/xbox-deploy.md`);
  - ROM requirements (MAME `daytona`, Revision A);
  - controls;
  - known upstream bugs (#76, #42, #17);
  - personal use only.
- [ ] **Step 3: Verify on the Series S** with a fresh install and empty LocalState: USB import, Title, race, Pause, Settings, Test menu (turn on free play), Quit, relaunch. Settings, free play and high scores should all persist.
- [ ] **Step 4: Commit** with the message `docs: README; app assets`.
