# Daytona USA — Standalone UWP App for Xbox Series S (recompiled port)

Date: 2026-12-14
Status: Draft v2. It replaces the approved MAME-based v1 after the user chose to switch to the recompilation project.
Personal use only, never shared.

## Intent

A standalone **Daytona USA** for an Xbox Series S in Developer Mode that feels like wanszai's standalone Sega Rally:
install one `.appx`, supply your own legally owned ROM, launch, and race. It should feel like *running Daytona*, not an
emulator. It's a native port, not emulation, built on **alphanu1/daytona-arcade-recomp**. That project statically
recompiles Daytona's i960 main program, its TGP geometry program and its 68000 sound program to portable C++, and
implements the rest of the board natively. MAME is used only as a test oracle.

## Background (what the upstream project gives us)

Pinned upstream: `https://github.com/alphanu1/daytona-arcade-recomp` at **`de1fc57`** (2026-11-05). It's BSD-3-Clause.

- **The `rt::GameLoop` runtime (`src/runtime`, `src/i960`, `src/m68k`) has no SDL dependency.**
  - `run_frame(const rt::Inputs&)` runs one frame.
  - `screen()` returns `screen_width()×384` pixels as 0xAARRGGBB, wider than 496 when widescreen is on.
  - `sound()->take_fm()` / `take_pcm()` return float samples at `fm_rate()` / `pcm_rate()`.
  - `board().io().eeprom` and `board().backup_ram()` hold the save data.
  - The enhancements are `set_aspect`, `set_hud_edges`, `set_stretch_backdrop`, `set_draw_distance` and `set_frame_skip`.
  - The frame rate is `kFrameHz` = 16 MHz/(656×424) ≈ 57.524 Hz.
- **`rt::check_rom_set(zip)` / `rt::import_rom_set(zip)` validate and load the user's zip at runtime**, by CRC against
  MAME's ROM_START. The ROM is needed at runtime, because polygon, texture and sample data are read from it.
- **The game code is generated, not committed.** `scripts/setup.py` / `scripts/recompile.py` turn `roms/daytona.zip` into C++ on the PC at
  build time. One build covers one set. The user's zip is the MAME **`daytona`** set (Revision A, 1994); its program ROMs
  `epr-16722a.12` / `epr-16723a.13` match upstream's CRCs. Upstream supports only `daytona` and `daytona93`; other
  variants are rejected.
- **The desktop app (`src/app`, about 3.5k lines) is SDL3 + SDL_GPU + Dear ImGui.** SDL3 has no UWP backend, and its Xbox route
  needs the NDA GDK, so the desktop app can't be used on Xbox Dev Mode as it is.
- **The PS Vita port (`platform/vita`) is the template.** It's a separate front end over the same runtime. It uploads the
  software-rendered screen as a texture, mixes `take_fm`/`take_pcm` with a rate-controlled queue (`audio.h`,
  `audio_rate.h`), and has an ImGui launcher driven by the pad. It runs at full speed on a Vita, so a Series S has huge headroom.

## Goals

- **One self-contained `.appx`**, sideloaded via Device Portal. It needs nothing else installed and downloads nothing.
- **Boots straight into its own controller-driven UI:**
  - **Title / selection:** Play / Settings / Exit.
  - **Pause overlay** (View button): Resume / Settings / Reset game / Quit to title.
  - **Settings**, saved between launches:
    - **Display:** aspect (original 4:3, 16:10, 16:9, 21:9), HUD at screen edges, stretched backdrop, scaling
      (fit / integer / stretch), smoothing, CRT/scanline filter, draw distance (-2..+2).
    - **Audio:** master, music and effects volume.
    - **Controls:** Xbox pad defaults, rebinding, steering deadzone and response, upstream's "gamepad steering fix",
      wheel support (Windows.Gaming.Input RacingWheel).
    - **Game:** "Open test menu" (upstream's Hold Test). That's where free play, difficulty and the other cabinet
      settings live, saved in the game's own EEPROM.
- **First-run ROM import:** find `daytona.zip` on a USB drive root, validate it with `rt::check_rom_set`, and copy it to
  LocalState. After that the USB drive isn't needed. Problems get clear on-screen messages naming the file.
- **Full speed (57.524 Hz game rate) with clean audio** on Series S.
- **EEPROM, backup RAM (high scores) and settings persist** in LocalState.

## Non-goals (v1)

- The hardware (GPU) renderer and supersampling. It's SDL_GPU upstream; porting its HLSL to D3D is a possible v2.
- Link play, force feedback, and upstream's experimental native audio engine.
- The `daytona93` set. Only the user's `daytona` set is built. That avoids upstream's clashing generated symbols.
- Store distribution, and Xbox One testing.

## Anti-goals

- It feels like a shell: emulator/launcher jargon, file browsers, a mouse/keyboard-style UI on a TV.
- It needs anything installed or configured besides the appx and the ROM.
- It distributes ROMs, generated game code, or Sega art.
- It runs below full speed or has crackling audio during races.
- It forks upstream in ways that make updating to a newer commit painful. Patches stay small and separate.

## Approaches considered

1. **Chosen: a new UWP front end over the upstream runtime, modelled on the Vita port.**
   - The front end is C++/WinRT CoreApplication with D3D11, XAudio2, Windows.Gaming.Input, and Dear ImGui (DX11 backend).
   - It compiles upstream's runtime and the generated game code into the app, unmodified wherever possible.
   - It uses the software (exact) renderer, scaled on the GPU.
   - This is the least upstream churn, it's proven by the Vita port, and it needs no NDA.
2. **Keep SDL3 and SDL_GPU via the Microsoft GDK.** This would be the least code, but it needs ID@Xbox/GDKX access. Dev Mode
   can't use it. Rejected.
3. **SDL2's old WinRT backend.** There's no SDL_GPU and SDL2 is end-of-life, so we'd still rewrite the renderer and the
   input and ImGui layers. It's no cheaper than option 1 and adds a dead dependency. Rejected.
4. **The MAME libretro core (the previous plan).** It's emulation, with no widescreen and lower fidelity. The user chose to switch. Rejected.

## Decisions made with the user

- Switch from MAME to the recompilation project, and port it to UWP for Xbox Series S Dev Mode.
- It's standalone, with its own selection screen and complete settings UI, and it feels like just running Daytona.
- Personal use only, never shared.

## Proposed design (my calls; the user can correct them)

### Layout

```
C:\dev\XBox\
├── external\daytona-recomp\   # upstream at the pinned commit (git submodule)
├── roms\daytona.zip           # copy of the user's zip for the recompile step (git-ignored)
├── patches\                   # small upstream patches, if any are needed (e.g. UWP CRT gaps)
├── uwp\                       # our front end (CMake, CMAKE_SYSTEM_NAME=WindowsStore)
│   ├── core\                  # platform-neutral, unit-tested: settings, input mapping, pacing, audio queue, ROM import logic
│   ├── app\                   # C++/WinRT app: main loop, D3D11 presenter, XAudio2, Gaming.Input, ImGui UI, lifecycle
│   └── tests\                 # desktop unit tests for uwp\core
└── docs\
```

### Build pipeline

1. Run upstream's own `setup.ps1` on the PC with `roms\daytona.zip` (set `daytona`). It recompiles the game into C++
   under upstream's build directory and builds the desktop `daytona-rev`, which is our **reference build**.
2. Our CMake project (WindowsStore, MSVC v143, x64) compiles upstream's runtime sources plus the generated `daytona`,
   `daytona_tgp` and `daytona_snd` sources plus our front end, the way `platform/vita/CMakeLists.txt` does, with
   `M2_ROMSET="daytona"`. It packages a self-signed appx.

### Runtime design

- **Main loop.** On each vsync (60 Hz), the frame pacer decides how many `run_frame` calls to make (0–2; long-run average
  57.524/s). Upstream's `app/pacing.{h,cpp}` is SDL-free and is reused, with its default Clock mode. The latest `screen()`
  is uploaded to a D3D11 dynamic texture (its width changes with the aspect setting) and drawn with the scale/CRT shader.
- **Audio.** `take_fm`/`take_pcm` are resampled to 48 kHz stereo and queued to XAudio2. A cushion is kept by small
  speed changes, following the Vita `audio.h`/`audio_rate.h` approach, with the logic ported and the SDL calls replaced.
  Silent FM is skipped, as on the Vita.
- **Input.** Windows.Gaming.Input Gamepad and RacingWheel feed our mapper, which builds `rt::Inputs`:
  - steer, accel and brake as ADC values 0x20–0xe0;
  - IN0/IN1 switches active-low;
  - gears via the `{0,2,1,6,5}` gearbox encoding in IN1 bits 0x70.

  The gamepad steering behaviour comes from upstream `app/controls.cpp`, with its maths reused and the SDL device code dropped.
- **UI.** Dear ImGui with `imgui_impl_dx11`, with gamepad navigation fed from Windows.Gaming.Input. Large TV-legible fonts and our own
  "DAYTONA USA" title treatment, with no Sega logos.
- **Lifecycle.**
  - On suspend: pause and save EEPROM and backup RAM. They're small (128 B plus the backup RAM), so saving is fast.
  - On resume: reset the pacer clock.
  - On Quit/Exit: save as well.
- **Storage.** `LocalState\roms\daytona.zip`, `settings.ini` (key=value, like upstream's `launcher.ini`), `ioboard_eeprom.bin` and `backup_ram.bin`.
- **Manifest.** Display name "Daytona USA", `removableStorage` capability, a `.zip` file type association, and our own
  neutral tile and splash art. The README tells the user to set **App type: Game** in Device Portal.

## Risks

- **UWP CRT gaps in upstream sources.** For example, `std::getenv` is used in debug-only paths
  (`m2_board.cpp:315`, `m2_replay_bus.cpp`, `m2_tgp_board.cpp`). Fix these with compile defines (`M2_FAST_BUS`), small shims, or
  a tiny patch in `patches\`. Don't fork.
- **Upstream is young and fast-moving.** We pin `de1fc57` and update deliberately.
- **Known upstream bugs:** #76 (freeze at lap 34 in Grand Prix), #42 (world jumps when steering) and #17 (widescreen breaks the
  attract banner). These are inherited, not ours to fix in v1.
- **Generated code size and compile time under MSVC** are unknown until the recompile runs.
- **Performance on Series S** is very likely fine, given the Vita result. It's still checked on the console before the UI work.

## Left to the builder

- How upstream sources are pulled into our CMake: a file list mirroring the Vita CMakeLists, or `add_subdirectory` with options.
- The exact shader and ImGui styling, within "clean, game-like, TV-legible".
- The settings file keys.
