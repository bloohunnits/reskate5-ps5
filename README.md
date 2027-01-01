# ReSkate 5

![ReSkate 5](art/grid_920x430.png)

ReSkate 5 runs [ReSkate](https://thunderstore.io/c/reskate/), the offline mod of EA's skate., on a jailbroken PS5 as its own home screen app: 2560x1440 at 60 FPS, with ReSkate's mods, custom maps and in-game Mod Manager.

**You need your own copy of the game.** Nothing of the game is in this project. The app holds only open-source parts (Wine, the graphics drivers, the PC5 runtime) and a small loader written for this port.

This is not a recompilation. skate. is a closed Windows program, so it runs through a Windows layer inside the app.

> **Version 0.1.0 does not start on a PS5 where ReSkate was never added through PC5.** It stops with "It isn't in PC5 any more". The app needs Windows folders and records that only PC5 makes, and this version does not make them itself. If that is your PS5, follow "First, if ReSkate was never in PC5" under Install. Version 0.2.0 needs no PC5 and no installer: you only copy your ReSkate folder. Its code is in `source/app`; it is released once a first start with a copied game has been run on a PS5.

> Everything below was measured on **one PS5, firmware 14.42, ReSkate 20261215**, on 31 December 2026. Nobody else has run it yet. Read "Not tested" before you rely on it.

## What works

| | Result | How it was measured |
|---|---|---|
| Starts as its own app | Yes, from the home screen tile | Started many times |
| Resolution | True 2560x1440, shown on a 4K TV | The app's own log of the picture size |
| Speed, stock city, no mods | 59.9 FPS | 15 minutes of skating |
| Speed, 12 mods | 59.87 to 59.92 FPS, 0 to 5 repeated pictures a minute | 20 minutes, skating |
| Speed, a mid-size custom map | 59.65 FPS, about 17 repeated pictures a minute | About 2 minutes, skating |
| Speed, 35 mods loaded | 59.9 FPS in the stock city and on the largest maps | Short runs, see limits |
| Mods from the `Mods` folder | 35 combined at once, none left out | ReSkate's own merge report |
| Plugins (Lua mods) | 9 loaded by themselves | ReSkate's log |
| In-game Mod Manager | Downloaded and installed a map on the PS5, then loaded it | One map, once |
| Custom maps | Six different maps loaded, each in about 30 seconds | ReSkate's log |
| Costume mods | Loaded; wearing them was not inspected closely | |
| Controller | Works | Played |
| Saves | Kept across about ten restarts | |

## What does not work

- **Starting on a PS5 where ReSkate was never added through PC5.** The test console had the game in PC5 before this app existed, which hid the problem. It was found on 1 January 2027 by running the app's own start-up check on a computer against the files `install.py` leaves: it stops at "It isn't in PC5 any more".

## What is rough

- **The largest custom maps can show missing parts.** The game is told how much video memory it has, and ReSkate gives a map's models only half of what is free. With 4 GB, a map with 1.8 GB of models got 0.8 GB, and parts of it did not appear, at a steady 60 FPS. The setting is now 5 GB; whether that cures it is **not tested yet**.
- **The first start after the set of mods changes is slow.** 14 mods took about a minute, 35 mods about 7 minutes. The screen stays on loading and the game's log is silent meanwhile. Later starts skip it.
- **Menus stutter.** Browsing ReSkate's menus gave late frames up to 69 ms. Skating did not.
- **A heavy mod set eats the spare time.** With 35 mods each picture took about 12 ms of the 16.7 ms available, against under 1 ms with 12 mods. It still held 60, with little room left.
- **ReSkate may switch a slow plugin off.** One physics plugin was stopped by ReSkate itself for taking 24 ms a tick.
- **A single button can be bound to "Open the ReSkate menu"** in MOD OPTIONS, and then every press opens the menu. Bind two buttons together. This is ReSkate's own screen, not this port.
- **Memory is the ceiling.** The app used 7.9 GB with 12 mods and 9.8 GB with 35, out of roughly 11 GB a PS5 app can have.

## Not tested

- **The PC5 steps under Install, from start to finish on a new PS5.** They follow how the test console was set up and how PC5 names its games.
- **`install.py` against a real PS5.** It has only had dry runs and offline checks. The test console got its files another way.
- **Online and network play.** Off by default and never tried.
- **Any other console or firmware.**
- **Long sessions.** The longest was about 30 minutes.
- **Sound quality.** It plays; it was not checked carefully, and headsets were not tried.
- **The replay editor, HDR, rest mode with the game open.**
- **The rebuilt loader.** The `game-files` loader is the exact file that was played. A fresh build from `source/loader` differs from it by a few bytes of code and has not been run on a PS5.

## What you need

- [PC5](https://github.com/bornaradusin/PC5) 2.7.5 on the PS5, for version 0.1.0 (see Install).
- A jailbroken PS5 with an FTP server running (most jailbreak setups start one on port 2121).
- A working ReSkate setup on a computer: the folder that holds `Skate.exe` and `ReSkate.dll`. ReSkate 20261215 is the version the memory savings were checked against; on another version they switch themselves off.
- About 15 GB free on the PS5, and about as much again if you add many mods.
- Python 3 on the computer.

## Install

### First, if ReSkate was never in PC5

Do this once, before running `install.py`:

1. Install PC5 2.7.5 on the PS5.
2. Name your game folder exactly `ReSkate` and add it in PC5 as a game, with `Skate.exe` as its program. PC5 names its records after the folder, and ReSkate 5 looks for `reskate`.
3. If you already ran `install.py`, first rename `/data/prospero-win/prefixes/reskate` on the PS5 to something else. Otherwise PC5 calls the game `reskate-2` and ReSkate 5 does not find it.

Keep the game in PC5 afterwards: uninstalling it there removes what ReSkate 5 needs.

### Then

1. Put the app on the PS5: download `PPSA99224.zip` from the [releases page](https://github.com/bloohunnits/reskate5-ps5/releases), unzip it, copy the `PPSA99224` folder to `/data/homebrew/` on the PS5 and register it with your homebrew launcher. The zip holds only open-source parts and this port's art; no game files.
2. On the computer, send your game to the PS5:

   ```
   python3 install.py --game "/path/to/your ReSkate folder" --ps5 PS5-ADDRESS
   ```

   It sends your game folder and five small files of this port to `/data/prospero-win/prefixes/reskate/drive_c/Games/ReSkate`. Run it again at any time; it only sends what is missing. `--dry-run` lists the files and sends nothing.
3. Start ReSkate 5 from the PS5 home screen. The first start takes a few minutes.

## Mods

- In the pause menu, the ReSkate tabs hold MOD OPTIONS and the Mod Manager. The Mod Manager downloads and installs mods on the PS5 itself.
- Custom maps are picked in the ReSkate menu under MODS. One map is loaded at a time.
- To switch a mod off without the game, set `"enabled": false` for it in `Mods/mods.json`.

## Settings

`reskate-loader.txt` in the game folder on the PS5 holds every switch of this port, one per line with a note. Each can be turned off.

| Setting | What it does | Default |
|---|---|---|
| `RESKATE_LOADER_PACE` | Shorter input delay with even picture pacing | 2 (on) |
| `RESKATE_LOADER_SPARE_MS` | Finished picture kept in hand; more hides hitches, less is quicker | 27 |
| `RESKATE_LOADER_LIGHT_POOL` | Less memory kept for a custom map's models | 1 (on) |
| `RESKATE_LOADER_MORPH_MB`, `RESKATE_LOADER_BODIES` | Smaller body and clothes memory | 0 (smallest) |
| `RESKATE_LOADER_FAST_READ` | Quicker memory checks through Wine | 1 (on) |
| `RESKATE_LOADER_SCREEN_SLOT` | Keeps the game on the full 1440p screen | 14 |
| `RESKATE_LOADER_STATS` | Writes frame statistics to `logs/pace.txt` every N seconds | 60 |

Screen size and the video memory told to the game are in `pc5/controls.txt` beside the Windows folders (`resolution = 1440p`, `video_memory = 5gb`). The installer writes both.

## How it is built

- **The app** is PC5 2.7.5 under its own title, without the parts this game does not use. It starts one game and shows no PC5 screens. Its sources are listed in `SOURCES.txt` inside the app.
- **The loader** (`source/loader`, about 800 lines of C) is a small DLL the game loads at start. It reads `reskate-loader.txt`, applies the memory savings, and paces the picture. Build it with `source/loader/build.sh` (needs mingw-w64).
- **`install.py`** copies your game and writes three memory sizes into your own copy of two of the game's settings scripts. No game file is shipped.

## Credits and licences

See `NOTICE.md`. This port's own code is GPL-3.0-or-later. skate. is EA's game; this project is not made or endorsed by EA.
