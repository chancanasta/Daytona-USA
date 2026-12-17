# Daytona USA for Xbox Series S
<img width="1300" height="1960" alt="app_walkthrough" src="https://github.com/user-attachments/assets/84bb411c-3bf9-483a-a923-247dccca457e" />

A self-contained Xbox app (UWP, Developer Mode) that runs the 1994 arcade game **Daytona USA** natively. It has its own title screen, pause menu, settings and controller mapping. There is no emulator to install.

The app does not contain the game. You bring your own legally owned `daytona.zip`

## What it is

- The game logic is **[alphanu1/daytona-arcade-recomp](https://github.com/alphanu1/daytona-arcade-recomp)** (BSD-3-Clause, pinned at `de1fc57448b1165864a1000241414aca244d7a80`): the arcade program statically recompiled to C++, plus a native Model 2 board runtime. It is checked out under `external/daytona-recomp`. Credit to its author and contributors. Its licence notice, and the notices of the other components, ship in the app as `Assets\LICENSES.txt`.
- This repository adds the Xbox front end in `uwp/`: Direct3D 11 presentation, XAudio2 audio, Windows.Gaming.Input pads and wheels, the screens (Dear ImGui), USB ROM import, settings and saves, and the packaging scripts.
- The generated game code (`uwp/gen`) is produced on your PC from your own ROM and is never committed.

## Prerequisites

- Windows 11 PC with Visual Studio 2022 (Desktop C++ and **UWP / Universal Windows Platform** workloads, Windows SDK 10.0.22621), CMake, Python 3 (Pillow only for regenerating the package art).
- Plenty of free RAM: compiling the generated game is memory-hungry, so builds run one job at a time.
- Your `daytona.zip`: the MAME **`daytona`** set, **Revision A**, kept zipped. `scripts\recompile.ps1` reads it from the repository root.
- An Xbox Series S or X in Developer Mode (see the deployment guide).

## Build

```powershell
powershell -ExecutionPolicy Bypass -File scripts\recompile.ps1        # once: turns your daytona.zip into code (slow, lots of RAM)
powershell -ExecutionPolicy Bypass -File scripts\build-uwp.ps1        # desktop build (unit tests) + the WindowsStore app, one compile job at a time
powershell -ExecutionPolicy Bypass -File scripts\package-xbox.ps1     # signs the msix for the console
```

`scripts\register-pc.ps1` registers the unsigned build on this PC for quick tests (Developer Mode on Windows).

## Put it on the console

Follow [docs/xbox-deploy.md](docs/xbox-deploy.md): turn on Developer Mode, install the signed package through Device Portal, set the app type to **Game**, then copy `daytona.zip` to the **top folder of a USB drive** and plug it in. On first start the app finds the file, checks it and copies it into its own storage. After that you do not need the USB drive again.

## Controls (defaults, all rebindable in Settings > Controls)

| Action | Control |
| --- | --- |
| Steer | Left stick (or a racing wheel) |
| Accelerator / brake | RT / LT |
| Gear up / down | RB / LB |
| Views 1 to 4 | A, B, X, Y |
| Start | Menu |
| Insert coin | View |
| Pause menu | Tap Menu (it opens when you let go; Pause shares Menu with Start by default) |
| Show or hide the speed overlay | Hold Menu + View for 3 seconds |

The pause menu has Resume, Settings, Reset game, **Open test menu** (the game's own service menu: set free play and difficulty there, it is saved) and Quit to title. Menus use the D-pad or left stick, **A** to select and **B** to go back; **LB / RB** change tabs in Settings.

A racing wheel steers and works the pedals and gear shifter. Wheels have no Menu or View button, so keep a controller connected for Start, coin and pause (or rebind those to wheel buttons in Settings > Controls). The menus accept either.

Settings, high scores, the game's own test-menu settings and the machine set-up are saved in the app's local storage and kept between runs.

## Known issues (from the upstream project)

- [#76](https://github.com/alphanu1/daytona-arcade-recomp/issues/76): a freeze around lap 34 of the Grand Prix (long races).
- [#42](https://github.com/alphanu1/daytona-arcade-recomp/issues/42): the world can jump when steering.
- [#17](https://github.com/alphanu1/daytona-arcade-recomp/issues/17): wide aspect ratios can break the picture; the default is the original 4:3.

Revision A of the ROM starts as a linked cabinet that waits for a second machine. The app sets it up as a single cabinet automatically on its first start (a short "Setting up" screen).

Building on a PC whose Windows user name has non-ASCII characters can fail to open the ROM during PC test runs (paths are narrow strings upstream); the console is not affected.

## Licences

The Xbox front end in this repository is BSD 3-Clause (`LICENSE`). The bundled notices for everything it builds on (daytona-arcade-recomp, MAME-derived code, ymfm, SoftFloat, Dear ImGui, Roboto) are in `uwp/app/Assets/LICENSES.txt`, which also ships inside the app. The game itself is not part of this repository or the app: you supply your own legally owned `daytona.zip`.
