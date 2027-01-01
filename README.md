# ReSkate 5

![ReSkate 5](art/grid_920x430.png)

ReSkate 5 runs [ReSkate](https://thunderstore.io/c/reskate/), the offline mod of EA's skate., on a jailbroken PS5 as its own home screen app: 2560x1440 at 60 FPS, with ReSkate's mods, custom maps and in-game Mod Manager.

**You need your own copy of the game.** Nothing of the game is in this project. The app holds only open-source parts (Wine, the graphics drivers, the PC5 runtime) and a small loader written for this port.

This is not a recompilation. skate. is a closed Windows program, so it runs through a Windows layer inside the app.

> **Use the newest version.** From 0.3.0 the app carries ReSkate itself and updates an older copy for you. You only copy your ReSkate folder and start the app: no PC5, no installer. Version 0.1.0 needed the game added through PC5 first, and stopped with "It isn't in PC5 any more" without it.

> Everything below was measured on **one PS5, firmware 14.42, ReSkate 20261215**, on 31 December 2026 and 1 January 2027. Nobody else has run it yet. Read "Not tested" before you rely on it.

## What works

| | Result | How it was measured |
|---|---|---|
| Starts as its own app | Yes, from the home screen tile | Started many times |
| First start with only a copied game (0.2.0) | Built its own setup, loaded the city, about 58 to 60 FPS | Once, with a separate test app on the same PS5. Its biggest game files were read from a copy already on the console |
| A mod copied into the `Mods` folder of that new setup | Merged and mounted, city loaded | One mod, once |
| Message when the game is missing (0.2.0) | Shown on screen | Once |
| Updating an older ReSkate (0.3.0) | 2.1.1 became 20261215 at the start, the old file was kept, the city loaded on that same start | One game with one mod, in a separate test app |
| Updating the app itself to 0.3.0 | Settings, mod list and game data unchanged, city at 59.9 FPS with a large mod set | One start, standing still |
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

## What is rough

- **The largest custom maps can show missing parts.** The game is told how much video memory it has, and ReSkate gives a map's models only half of what is free. With 4 GB, a map with 1.8 GB of models got 0.8 GB, and parts of it did not appear, at a steady 60 FPS. The setting is now 5 GB; whether that cures it is **not tested yet**.
- **The first start after the set of mods changes is slow.** 14 mods took about a minute, 35 mods about 7 minutes. The screen stays on loading and the game's log is silent meanwhile. Later starts skip it.
- **Menus stutter.** Browsing ReSkate's menus gave late frames up to 69 ms. Skating did not.
- **A heavy mod set eats the spare time.** With 35 mods each picture took about 12 ms of the 16.7 ms available, against under 1 ms with 12 mods. It still held 60, with little room left.
- **ReSkate may switch a slow plugin off.** One physics plugin was stopped by ReSkate itself for taking 24 ms a tick.
- **A single button can be bound to "Open the ReSkate menu"** in MOD OPTIONS, and then every press opens the menu. Bind two buttons together. This is ReSkate's own screen, not this port.
- **Memory is the ceiling.** The app used 7.9 GB with 12 mods and 9.8 GB with 35, out of roughly 11 GB a PS5 app can have.

## Not tested

- **A PS5 that never had PC5 or its data folder.** The test console had both, for other setups. 0.2.0 makes its own folders, but that exact case has not been run.
- **A complete upload of the whole game followed by a first start.** See the table above for what was run.
- **Closing the "game isn't on the console" message.** It should close the app; only built, not run on a PS5.
- **`install.py` against a real PS5.** It is optional now. It has only had dry runs and offline checks.
- **Online and network play.** Off by default and never tried.
- **Any other console or firmware.**
- **Long sessions.** The longest was about 30 minutes.
- **Sound quality.** It plays; it was not checked carefully, and headsets were not tried.
- **The replay editor, HDR, rest mode with the game open.**
- **Skating in 0.3.0.** Its starts were checked while standing in the city. The speeds from skating in the table are from earlier versions.
- **The "wrong version of the game" message on a PS5.** It was only checked on a computer.

## What you need

- A jailbroken PS5, and a way to copy files to it: PS5Upload, or any FTP program.
- Your own copy of skate. in the version ReSkate needs: the folder that holds `Skate.exe`. Every ReSkate release so far uses the same one. Steam's own folder is usually too new. On a Windows PC, [ReSkate's launcher](https://github.com/Dingo-Shenanigans/ReSkate/releases) checks your copy and can download the right version with your Steam account. If the version is wrong, ReSkate 5 says so at the start.
- ReSkate itself is inside the app (20261215, the version the memory savings were checked against).
- About 15 GB free on the PS5, and about as much again if you add many mods.

## Install

1. **Install the app.** Download `PPSA99224.zip` from the [releases page](https://github.com/bloohunnits/reskate5-ps5/releases), unzip it, copy the `PPSA99224` folder to `/data/homebrew/` on the PS5 and register it with your homebrew launcher.
2. **Copy your game.** Copy everything inside your own ReSkate folder (the one with `Skate.exe`, your `Mods` folder included) to:

   ```
   /data/prospero-win/prefixes/reskate/drive_c/Games/ReSkate
   ```

   If you copy the whole folder in there by mistake, the app sorts it out.
3. **Start ReSkate 5.** The first start takes a few minutes. If something is missing, the app says what and where it goes.

## Updating

Update the app, then start it. You do not copy the game again. The app puts its ReSkate in place of an older one and keeps your old file as `pc5/reskate-before-update.dll` in `/data/prospero-win/prefixes/reskate`. Your game, saves, mods and settings stay.

- A newer `ReSkate.dll` that you copied yourself is left alone, but the memory savings that are tied to 20261215 switch off with it.
- To stay on an older ReSkate, add the line `reskate_update = off` to `pc5/reskate5.txt` in the same folder.

`install.py` in the kit zip still works as another way to send the game (`python3 install.py --game "/path/to/ReSkate" --ps5 PS5-ADDRESS`), but you do not need it.

## Mods

- In the pause menu, the ReSkate tabs hold MOD OPTIONS and the Mod Manager. The Mod Manager downloads and installs mods on the PS5 itself.
- Custom maps are picked in the ReSkate menu under MODS. One map is loaded at a time.
- To switch a mod off without the game, set `"enabled": false` for it in `Mods/mods.json`.

## Settings

`reskate-loader.txt` in the game folder on the PS5 holds this port's switches, one per line. Each can be turned off. Add a line for one that isn't in your file.

| Setting | What it does | Default |
|---|---|---|
| `RESKATE_LOADER_PACE` | Shorter input delay with even picture pacing | 2 (on) |
| `RESKATE_LOADER_SPARE_MS` | Finished picture kept in hand; more hides hitches, less is quicker | 27 |
| `RESKATE_LOADER_LIGHT_POOL` | Less memory kept for a custom map's models | 1 (on) |
| `RESKATE_LOADER_MORPH_MB`, `RESKATE_LOADER_BODIES` | Smaller body and clothes memory | 0 (smallest) |
| `RESKATE_LOADER_FAST_READ` | Quicker memory checks through Wine | 1 (on) |
| `RESKATE_LOADER_RUN_AGAIN` | Carries on when the PS5 refuses to run a small piece of code ReSkate just made. Without it, the first start after a ReSkate update crashed | 1 (on) |
| `RESKATE_LOADER_SCREEN_SLOT` | Keeps the game on the full 1440p screen | 14 |
| `RESKATE_LOADER_STATS` | Writes frame statistics to `logs/pace.txt` every N seconds | 60 |

Screen size and the video memory told to the game are in `pc5/controls.txt` beside the Windows folders (`resolution = 1440p`, `video_memory = 5gb`). The app adds both when they are missing.

## How it is built

- **The app** is PC5 2.7.5 under its own title, without the parts this game does not use. It starts one game. A small start-up step (`source/app`) sets everything up, and only its messages use a PC5 screen. Its sources are listed in `SOURCES.txt` inside the app.
- **The loader** (`source/loader`, about 600 lines of C, without its measuring tools) is a small DLL the game loads at start. It reads `reskate-loader.txt`, applies the memory savings, and paces the picture. Build it with `source/loader/build.sh` (needs mingw-w64).
- **The start-up step** also writes three memory sizes into your own copy of two of the game's settings scripts. No game file is shipped.

## Credits and licences

See `NOTICE.md`. This port's own code is GPL-3.0-or-later. skate. is EA's game; this project is not made or endorsed by EA.
