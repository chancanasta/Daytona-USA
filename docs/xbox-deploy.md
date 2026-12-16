# Putting Daytona USA on the Xbox Series S (Developer Mode)

Personal use only. You need your own legally owned `daytona.zip` (MAME `daytona`, Revision A). Nothing else is installed on the console, and no ROM is ever part of the app: you copy your own file in.

> The menu names below are the ones on the console and in Device Portal at the time of writing. Microsoft moves them around between OS versions; if one is missing, look for the nearest equivalent.

## 1. One-time: turn on Developer Mode

1. On the console, install **Xbox Dev Mode Activation** from the Microsoft Store.
2. Open it and follow the prompts (it needs a Microsoft Partner Center developer account, which has a one-time registration fee). The console restarts into **Dev Home**.
3. In Dev Home, note the console's **IP address** and open **Remote Access Settings**: tick **Enable Windows Device Portal**, set a user name and password, and note the port (11443 by default).

Developer Mode is a separate boot of the console. Retail games and apps are in the normal "Retail Home" and are untouched. Leaving Developer Mode (Dev Home > Leave Developer Mode) goes back to retail.

## 2. Build the package on the PC

From `C:\dev\XBox`:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\recompile.ps1        # once: turns your daytona.zip into code (slow, uses lots of RAM)
powershell -ExecutionPolicy Bypass -File scripts\build-uwp.ps1 -Store # the Release x64 app (one compile job at a time)
powershell -ExecutionPolicy Bypass -File scripts\package-xbox.ps1     # signs it
```

`package-xbox.ps1` makes a self-signed certificate for this app only (kept in your Windows user certificate store; it is not added to any trust list on the PC) and writes three files to `build-uwp\xbox\`:

- `DaytonaUSA.msix`: the signed app
- `DaytonaUSA.cer`: its certificate
- `Microsoft.VCLibs.x64.14.00.appx`: the Visual C++ runtime package the app depends on

## 3. Install on the console

1. On the PC, open `https://<console-ip>:11443` in a browser (accept the certificate warning, sign in with the Device Portal user name and password).
2. **Home > Add** (or **My games & apps > Add**): choose `DaytonaUSA.msix`. Under dependencies, add `Microsoft.VCLibs.x64.14.00.appx`. If the page asks for a certificate, give it `DaytonaUSA.cer`. Start the install and wait for it to finish.
3. Back in Dev Home, find **Daytona USA** in the list of apps. Set its **App type** to **Game** (a Game gets the full performance budget; an App gets less). The setting is on the app's entry in Dev Home / Device Portal, under the app's details.

## 4. Put your ROM on the console

1. Copy your own `daytona.zip` to the **top folder** of a USB drive (do not unzip it).
2. Plug the drive into the console and start **Daytona USA** from Dev Home.
3. On first start the app looks for `daytona.zip` on the drive, checks every file in it, and copies it into its own storage. If something is wrong it says so on screen: no USB drive, no `daytona.zip` in the top folder, or which files are missing or wrong. Fix the drive and choose **Try again**, or choose **Exit** to close the app.
4. After the import you can unplug the drive. The app does not need it again.

Then there is a pause of a few seconds on a "Setting up" screen the first time only, while the game sets itself up as a single cabinet; after that you reach the title screen.

If you prefer, Device Portal > **File explorer** > `LocalAppData` > `DaytonaUSA.Personal_dm8dpzdmcqsqp` > `LocalState` > `roms` will also take `daytona.zip` directly (create `roms` if needed). `LocalState\app-log.txt` records why an import or start failed.

## 5. The speed test (Task 7 go/no-go)

What has to be true on the Series S: **57.5 game frames per second, steady; no audio underruns in a race; no crash.** The PC build does all of that with a lot of headroom, but a PC says nothing about the console's CPU, so this test decides whether the project goes on.

**The overlay.** Hold **View + Menu together for 3 seconds** (any controller). Four lines appear at the top left. Hold again for 3 s to hide it.

```
FPS 57.5                  game frames per second (target 57.5)
MS 8.3 MAX 12.9           ms to run one game frame: average, worst (budget 17.4)
DUE 0:3 1:55 2:2          display ticks in the last second that needed 0, 1 or 2 game frames
AUDIO 71MS R1.003 UND 0   audio queued, playback ratio, underruns since the app started
```

**What to do** (about 15 minutes):

1. Start the app and let the attract mode run for a minute with the overlay on. Write down the four lines.
2. Insert a coin and start (controls below), pick any course and play **two full races**, glancing at the overlay during each. Note the worst `MS MAX`, the lowest `FPS`, and `UND` at the end of each race.

   Controls: left stick steers, **RT** accelerator, **LT** brake, **RB / LB** gear up / down, **A B X Y** the four views, **Menu** is Start. **View** inserts a coin. Tapping **Menu** opens the pause menu (it shares the button with Start; Start and Pause are the only two actions that may share one). The overlay chord is View + Menu held for 3 seconds; it inserts a coin and starts on the way, which is harmless, and does not open the pause menu.
3. Do this at the original 4:3 aspect, then repeat the whole test at 16:9 (Pause > Settings > Display > Aspect).

**Pass:** FPS stays at 57.5 (a dip to 56 for a moment is fine), `MS MAX` stays well under 17.4, `UND` stays 0 during races, the app does not crash. Both aspects.

**Fail:** anything else. Do not carry on building: send the overlay numbers (and which screen you were on) and the work stops there until we agree what to do.

Also worth noting for the report: whether the picture looks right (nothing missing, correct colours), whether the sound is clean, whether the controls react, and whether the overlay chord works.
