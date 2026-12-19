<div align="center">

<img src=".github/media/banner.jpg" alt="Metal Wolf Chaos XD: Unlock FPS" width="100%">

<br>

<img src="https://img.shields.io/badge/METAL%20WOLF%20CHAOS%20XD-Steam-14181c?style=for-the-badge&labelColor=0b0f12" alt="Metal Wolf Chaos XD on Steam">
<img src="https://img.shields.io/badge/FRAME%20RATE-30%20%E2%86%92%20480-4dd6be?style=for-the-badge&labelColor=0b0f12" alt="Frame rate 30 to 480">
<img src="https://img.shields.io/badge/INSTALL-DRAG%20%26%20DROP-f59628?style=for-the-badge&labelColor=0b0f12" alt="Drag and drop install">
<img src="https://img.shields.io/badge/LICENSE-GPL--3.0-c8ced2?style=for-the-badge&labelColor=0b0f12" alt="GPL-3.0">

**Metal Wolf Chaos XD runs at 30 FPS. This mod renders it at 60, 90, 120, 144, 165, 240, 360 or 480 FPS,<br>
without speeding up the game.**

<a href="https://github.com/abarchin/MetalWolfChaos-unlock-fps/releases/latest"><img src=".github/media/download.png" alt="Download the latest release" width="420"></a>

[Install](#deployment--install-in-30-seconds) · [Settings](#armory--settings) · [How it works](#intel--how-it-works) · [Performance](#field-report--performance) · [FAQ](#comms--troubleshooting)

</div>

---

## ▌MISSION BRIEFING

Metal Wolf Chaos XD runs its game logic (physics, AI, timers and animation) 30 times per second, and simply unlocking the frame rate makes everything run too fast. This mod leaves the 30 Hz game logic alone. Between two game updates it renders extra frames, blending the camera, every object and every animated bone smoothly from one update to the next.

- 🎯 **Smooth gameplay at up to 480 FPS.** Game speed, physics and timing stay exactly as the developers made them.
- 🎛️ **Native in-game option.** A new **FRAME RATE** row in **Options › Graphics** looks and works like the game's own settings, with keyboard, gamepad and mouse.
- 📦 **Drag and drop.** Copy the files into the game folder, start the game. No installer, no launcher, no extra runtimes.
- 🛡️ **Safe by design.** The mod checks that `wilson.exe` is the exact Steam release before touching anything. It never modifies game files or saves.

<table>
<tr>
<td width="50%"><img src=".github/media/menu.jpg" alt="The new FRAME RATE row in Options, Graphics"></td>
<td width="50%"><img src=".github/media/gameplay.jpg" alt="Gameplay on the White House lawn"></td>
</tr>
<tr>
<td align="center"><sub><b>OPTIONS › GRAPHICS</b>: the new FRAME RATE row</sub></td>
<td align="center"><sub><b>IN MISSION</b>: game logic at 30 Hz, picture at your frame rate</sub></td>
</tr>
<tr>
<td width="50%"><img src=".github/media/cutscene.jpg" alt="In-engine cutscene, the Metal Wolf bursting out of the White House"></td>
<td width="50%"><img src=".github/media/whitehouse.jpg" alt="The White House at the start of the first mission"></td>
</tr>
<tr>
<td align="center"><sub><b>IN-ENGINE CUTSCENES</b>: interpolated as well</sub></td>
<td align="center"><sub><b>MISSION 1</b>: the White House, smooth at any frame rate</sub></td>
</tr>
</table>

---

## ▌DEPLOYMENT · Install in 30 seconds

<img src=".github/media/install.png" alt="Extract the release zip into the game folder, next to wilson.exe" width="100%">

1. **Download** `MetalWolfChaos-unlock-fps-vX.Y.Z.zip` from the **[latest release](https://github.com/abarchin/MetalWolfChaos-unlock-fps/releases/latest)**.
2. **Open the game folder.** In Steam, right-click **Metal Wolf Chaos XD** › **Manage** › **Browse local files**. It's the folder that contains `wilson.exe`.
3. **Extract** the zip into the game folder, or open it and drag its files in. Accept if Windows asks to replace files.
4. **Play.** Pick your frame rate in **Options › Graphics › FRAME RATE**. The default is **60 FPS**.

> [!TIP]
> Only `dinput8.dll` is required; `MetalWolfChaos-unlock-fps.ini` holds your settings. The repository root is the same drop-in package, so **Code › Download ZIP** works too: drag everything in, and the extra files (`README.md`, `source`, …) are harmless.

> [!IMPORTANT]
> Only the **Steam** version of Metal Wolf Chaos XD is supported (build 4390642, the current one). On any other `wilson.exe` the mod stays inactive and the game runs normally at 30 FPS.

<details>
<summary><b>🐧 Steam Deck / Linux (Proton)</b></summary>
<br>

The mod runs under Proton like any other Windows game mod. Proton uses its own built-in `dinput8.dll` unless told otherwise, so one extra step is needed:

1. Install the mod as above. In Steam, **Manage › Browse local files** opens the game folder on Linux too.
2. In Steam, open the game's **Properties › General › Launch Options** and paste:
   ```
   WINEDLLOVERRIDES="dinput8=n,b" %command%
   ```
3. Start the game and check that `MetalWolfChaos-unlock-fps.log` appeared in the game folder:
   - The first line says **Steam 4390642 verified** and **GraphicsMenu=1**: the mod is running and **FRAME RATE** is in Options › Graphics.
   - **No log file:** the launch option isn't applied. Check it for typos and restart the game.

**Steam Deck tips**

- Each extra frame costs CPU time, and the Deck's CPU is modest. Start with **60**, and try **90** on a Deck OLED.
- In the quick access menu (**…**) › **Performance**, turn the **frame limit** off or set it to the same rate as the mod. Otherwise it caps the extra frames.

> [!NOTE]
> The mod is confirmed working on Steam Deck and on Linux with Proton. If something doesn't work, please open an issue and attach `MetalWolfChaos-unlock-fps.log`.
</details>

<details>
<summary><b>Updating and uninstalling</b></summary>
<br>

- **Update:** extract the [latest release](https://github.com/abarchin/MetalWolfChaos-unlock-fps/releases/latest) over the old files. To keep your saved frame rate, don't replace `MetalWolfChaos-unlock-fps.ini`.
- **Uninstall:** delete `dinput8.dll`, `MetalWolfChaos-unlock-fps.ini` and `MetalWolfChaos-unlock-fps.log` from the game folder. Steam's **Verify integrity of game files** isn't needed, since the mod never changes game files.
</details>

---

## ▌ARMORY · Settings

The **FRAME RATE** row sits under **QUALITY** in **Options › Graphics** (under DEPTH OF FIELD on the CUSTOM preset). It's also available from the pause menu during a mission.

| Input | Action |
|---|---|
| **← / →** | Choose **30, 60, 90, 120, 144, 165, 240, 360 or 480** |
| **Confirm** (Enter / Ⓐ) or click | Next rate; after 480 it goes back to 30 |
| **Mouse** | Hover the row; click the ◁ ▷ arrows |
| **RETURN** | Save. **BACK** discards changes, like every other option |
| **DEFAULT** | Resets the frame rate to 60, along with the game's own defaults |
| **F8** (in gameplay) | Switch between the mod and the original 30 FPS on the fly, for comparison |

Pick a rate that your monitor's refresh rate is a multiple of (60 on a 60 Hz screen, 120 or 240 on a 240 Hz screen, and so on) for the most even motion. **30** turns the mod off and gives you the original renderer.

Settings live in `MetalWolfChaos-unlock-fps.ini` next to `wilson.exe`:

```ini
[UnlockFps]
FrameRate=60     ; 30-480. Also set from Options > Graphics.
Enabled=1        ; 0 = start at the original 30 FPS (F8 still toggles).
Diagnostics=0    ; 1 = log frame pacing every 2 s to MetalWolfChaos-unlock-fps.log
```

> [!TIP]
> The game's **Motion Blur** (in the same Graphics menu) was tuned for 30 FPS. At high frame rates the picture is sharper with it **OFF**.

---

## ▌INTEL · How it works

<img src=".github/media/how-it-works.png" alt="Game logic updates at 30 Hz; extra frames are blended between updates" width="100%">

The game still runs **one update every 33.3 ms**, so gameplay, physics, AI, mission timers and difficulty are identical to the original. After each update the mod draws several frames instead of one. Each extra frame places the camera, every object and every skeleton bone part of the way between the previous update and the current one. With a fast monitor, the Metal Wolf's movement looks continuous instead of stepping 30 times a second.

<details>
<summary><b>Under the hood</b></summary>
<br>

- **Loader.** `dinput8.dll` is a DirectInput proxy that Windows loads from the game folder automatically. It passes DirectInput creation straight to the system DLL, so input works exactly as before.
- **Safety first.** Before changing anything the mod hashes `wilson.exe` (SHA-256 of the Steam 4390642 build) and compares every instruction it is about to patch against the expected bytes. Any mismatch leaves the game untouched and logs why.
- **One hook for missions.** The mission loop's display call is redirected. The game updates once; the mod then rebuilds and submits the scene for each extra frame and presents it at a precise time, using a high-resolution waitable timer. Menus, loading screens and pre-rendered movies keep their original timing.
- **Real interpolation, not frame blending.** World matrices are split into rotation (quaternion), position and scale. Rotations use spherical interpolation along the shortest arc, so spinning parts never shrink or skew. Skinned characters are interpolated per bone through their skinning palettes, and mirrored transforms are handled correctly.
- **Cuts stay cuts.** A transform that jumps (camera cuts, teleports, respawns, sudden scale or handedness changes) is shown as-is rather than smeared across frames.
- **The game never sees blended data.** Each blended matrix is written only if memory still holds the value the game left there, and the original is restored right after the frame is submitted. Every step is wrapped in crash guards that fall back to the normal frame.
- **Frame pacing.** A scheduler spreads frames evenly over each 33.3 ms update window, at any rate from 30 to 480. If the PC can't keep up, frames go out as soon as they're ready with the exact blend for that moment, instead of stuttering.
- **Native menu row.** The Graphics screen's input, drawing, help text, DEFAULT, RETURN and BACK handlers are extended in place, using the game's own textures, fonts and sounds.
- **Tested.** `source/tests` covers the frame scheduler (even spacing at 60/90/120/144/165/240/360/480, slow-PC behaviour, stalls, rate changes) and the interpolation maths (slerp accuracy, angle wrap-around, mirrored rigs, rejection of cuts).
</details>

---

## ▌FIELD REPORT · Performance

Measured in the first mission on the development PC with Diagnostics enabled:

| Setting | Result | Game logic |
|:-:|:-:|:-:|
| **60** | 60 FPS, frame time 16.67 ms ± 0.06 | 30.00 Hz |
| **120** | 120 FPS, frame time 8.33 ms ± 0.1 | 30.00 Hz |
| **240** | 237–240 FPS | 30.00 Hz |
| **360** and **480** | ~235–255 FPS (CPU limited) | 30.00 Hz |

Each extra frame re-runs the game's scene build on the CPU (about 3–4 ms in busy scenes), so very high rates are limited by CPU speed. When the PC can't reach the target, the game still runs at the correct speed; you just get fewer extra frames.

---

## ▌COMMS · Troubleshooting

<details>
<summary><b>There's no FRAME RATE row in Options › Graphics</b></summary>
<br>

Open `MetalWolfChaos-unlock-fps.log` in the game folder:

- **No log file:** `dinput8.dll` isn't being loaded. Check that it's in the same folder as `wilson.exe`. On Steam Deck or Linux, set the launch option above.
- **"Unsupported wilson.exe":** your game isn't the current Steam build. The mod stays off on purpose.
</details>

<details>
<summary><b>I get fewer FPS than I selected</b></summary>
<br>

Your CPU is the limit (see Performance). Pick a lower rate, ideally one your monitor's refresh rate is a multiple of. Gameplay speed is never affected.
</details>

<details>
<summary><b>The picture looks smeared or ghosted</b></summary>
<br>

Turn **Motion Blur** off in **Options › Graphics**. It was designed around 30 FPS.
</details>

<details>
<summary><b>My antivirus flags dinput8.dll</b></summary>
<br>

DLL-proxy mods are sometimes flagged by heuristics. The full source is in `source/`, and you can build the DLL yourself (below).
</details>

---

## ▌ENGINEERING · Build from source

Requirements: Visual Studio 2022 (or Build Tools) with the C++ x86/x64 tools, and the Windows 10/11 SDK.

```powershell
powershell -ExecutionPolicy Bypass -File source\build.ps1
```

The script compiles and runs the unit tests, then builds the 32-bit `dinput8.dll` into the repository root, ready to drop into the game folder. Without a Windows SDK, add `-FetchSdk` to download Microsoft's SDK packages into `build/` (checksums verified).

```
dinput8.dll                     ← the mod (drop-in)
MetalWolfChaos-unlock-fps.ini   ← settings (drop-in)
source/
├─ build.ps1                    ← build + tests
├─ src/                         ← proxy, frame loop, interpolation, menu
└─ tests/                       ← scheduler and interpolation tests
```

---

<div align="center">

**Let's party, Mr. President. At 360 FPS.** 🇺🇸🐺

<sub>A fan-made mod, not affiliated with or endorsed by FromSoftware or Devolver Digital. No game files are included.<br>
Metal Wolf Chaos is a trademark of its respective owners. Code released under the <a href="LICENSE">GPL-3.0</a>.</sub>

</div>
