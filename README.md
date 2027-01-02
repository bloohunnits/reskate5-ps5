# ReSkate 5

![ReSkate 5](art/grid_920x430.png)

ReSkate 5 runs [ReSkate](https://thunderstore.io/c/reskate/), the offline mod of EA's skate., on a jailbroken PS5 as its own home screen app.

- **About 60 FPS at 2560x1440, or 4K with FSR.** Pick 1080p, 1440p or 4K in ReSkate's own menu. An [earlier experimental PS5 build of ReSkate](https://github.com/Xnos666/ReSkate-PS5) lists about 30 FPS (its README, read on 1 January 2027).
- **Tuned for the PS5.** Low input delay, steady picture pacing, map changes in 6 to 7 seconds instead of about 31, and memory savings that leave room for large mods. Each has its own switch.
- **Plugged into ReSkate's community.** It runs ReSkate itself, so it uses the mods the community already makes: maps, characters, physics and cameras, straight from ReSkate's in-game Mod Manager. Nothing is rebuilt or converted for the PS5.

**You need your own copy of the game.** Nothing of the game is in this project. The app holds only open-source parts (Wine, the graphics drivers, the PC5 runtime) and a small loader written for this port.

This is not a recompilation. skate. is a closed Windows program, so it runs through a Windows layer inside the app.

> **Use the newest version.** 0.5.0 adds the resolution choice to the menu, fixes a crash while loading, starts quicker and is smaller. Version 0.1.0 needed the game added through PC5 first, and stopped with "It isn't in PC5 any more" without it.

> Everything below was measured on **one PS5, firmware 14.42, ReSkate 20261215**, from 31 December 2026 to 2 January 2027. Other players have installed it, but their results are not in this table. Read "Not tested" before you rely on it.

## What works

| | Result | How it was measured |
|---|---|---|
| Starts as its own app | Yes, from the home screen tile | Started many times |
| A brand-new player: empty folder, copied game (0.4.0) | Made its own folders, fetched the 9 MB pack in under 7 seconds, skater in the city 1 min 41 s after starting. The very first start of all took longer: 2 min 37 s to the city | Once, with a separate test app on the same PS5. In 0.1.0 to 0.3.0 this case had no skater, because a 9 MB pack was missing |
| A mod copied into the `Mods` folder of that new setup | Merged and mounted, city loaded | One mod, once |
| Message when the game is missing (0.2.0) | Shown on screen | Once |
| Updating an older ReSkate (0.3.0) | 2.1.1 became 20261215 at the start, the old file was kept, the city loaded on that same start | One game with one mod, in a separate test app |
| Updating the app itself to 0.3.0 | Settings, mod list and game data unchanged, city at 59.9 FPS with a large mod set | One start, standing still |
| Resolution | True 2560x1440, shown on a 4K TV | The app's own log of the picture size |
| 4K output, FSR Balanced (0.5.0 work) | About 60 FPS, mostly 59.9. The game draws smaller and FSR enlarges it. The first 20 seconds in the city were about 56, and there was one freeze of a third of a second | One session of 30 minutes, skating, stock city with mods |
| Resolution page in the menu (0.5.0) | Approved, then 4K to 1440p and back to 4K. Each pick was used at the next start | Two picks and two restarts on the PS5, with 33 mods; the app's own log of the picture size |
| 4K output, FSR Quality | 58.7 to 59.3 FPS, so Balanced is the one to use | One short run |
| Speed, stock city, no mods | 59.9 FPS | 15 minutes of skating |
| Speed, 12 mods | 59.87 to 59.92 FPS, 0 to 5 repeated pictures a minute | 20 minutes, skating |
| Speed, a mid-size custom map | 59.65 FPS, about 17 repeated pictures a minute | About 2 minutes, skating |
| Speed, 35 mods loaded | 59.9 FPS in the stock city and on the largest maps | Short runs, see limits |
| Mods from the `Mods` folder | 35 combined at once, none left out | ReSkate's own merge report |
| Plugins (Lua mods) | 9 loaded by themselves | ReSkate's log |
| In-game Mod Manager | Downloaded and installed a map on the PS5, then loaded it | One map, once |
| Custom maps | Eight different maps loaded, each in about 30 seconds | ReSkate's log |
| Skate 1, 2 and 3 maps, one after another | All loaded and were skated, 58 to 60 FPS, short dips on arrival | One session of about 7 minutes with 33 mods |
| Putting 33 mods together (0.4.0) | 55 seconds, was about 6.5 minutes, and takes almost no extra disk space | Once from nothing |
| One picture from the tile until the skater is there (0.4.0) | Up before the game's first frame, gone when the skater appears | The app's log, two starts |
| Faster map changes, more map memory, later message (0.4.0) | Skate 1, 2 and 1 again loaded after 6.0, 6.5 and 6.7 seconds, was about 31. Model memory in Skate 1 went from 1234 to 1670 MB | One start with 33 mods. The first load after starting the app still takes about 30 seconds. About 60 FPS standing in Skate 1; Skate 2 was loaded, not played |
| Costume mods | Loaded; wearing them was not inspected closely | |
| Controller | Works | Played |
| Saves | Kept across many restarts and app updates | |
| Start to skater on screen (0.5.0) | 28 to 31 seconds with the game's shaders already made | Three starts, with mods |

## What is rough

- **The largest custom maps can show missing parts.** ReSkate gives a map's models only part of the free memory. 0.4.0 works that out from what is really free: on paper Skate 1 goes from 1.2 to 1.7 GB for 1.4 GB of models, and Skate 2 from 1.3 to 1.8 GB for 1.8 GB. Going straight from one big map to another leaves less.
- **Input delay drifts.** The time a picture waits climbs slowly and drops back, at 1440p and at 4K alike (about 12 to 40 ms by the app's own log). Not solved yet.
- **The first map after a start takes about 25 seconds to build its shaders.** The picture stays up meanwhile.
- **The first start after the set of mods changes takes longer.** 33 mods took about a minute.
- **Menus stutter.** Browsing ReSkate's menus gave late frames up to 69 ms. Skating did not.
- **A heavy mod set eats the spare time.** With 35 mods each picture took about 12 ms of the 16.7 ms available, against under 1 ms with 12 mods. It still held 60, with little room left.
- **ReSkate may switch a slow plugin off.** One physics plugin was stopped by ReSkate itself for taking 24 ms a tick.
- **A single button can be bound to "Open the ReSkate menu"** in MOD OPTIONS, and then every press opens the menu. Bind two buttons together. This is ReSkate's own screen, not this port.
- **Memory is the ceiling.** The app used 7.9 GB with 12 mods and 9.8 GB with 35, out of roughly 11 GB a PS5 app can have.

## Not tested

- **1080p on a PS5.** The menu offers it, but only 1440p and 4K have been played there.
- **0.5.0 for a brand-new player on a PS5.** That was done with 0.4.0. 0.5.0's first start passed the same checks on a computer only. If it gives you trouble, [0.4.0](https://github.com/bloohunnits/reskate5-ps5/releases/tag/v0.4.0) is still there.
- **A second console.** A separate test app with its own empty folder stood in for a PS5 that never had PC5. Everything ran on one PS5.
- **A complete upload of the whole game followed by a first start.** See the table above for what was run.
- **Closing the "game isn't on the console" message.** It should close the app; only built, not run on a PS5.
- **`install.py` against a real PS5.** It is optional now. It has only had dry runs and offline checks.
- **Online and network play.** Off by default and never tried.
- **Any other console or firmware.**
- **Long sessions.** The longest was about 30 minutes.
- **Sound quality.** It plays; it was not checked carefully, and headsets were not tried.
- **The replay editor, HDR, rest mode with the game open.**
- **The "wrong version of the game" message on a PS5.** It was only checked on a computer.

## What you need

- A jailbroken PS5 with homebrew apps working (the jailbreak must be run again after each restart), and a way to copy files to it: PS5Upload, or any FTP program.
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
3. **Wait until the copy is finished, then start ReSkate 5.** The first start takes a few minutes. You don't need PC5, and you don't add the game anywhere.

Not sure about the folder? Start ReSkate 5 once before step 2: it makes the folder and says where the game goes.

**If it doesn't start, it says why:**

| Message | What to do |
|---|---|
| Your ReSkate game isn't on the console yet | Copy the game to the folder in step 2 |
| Your game didn't copy all the way | Some of the 98 data files are missing or cut short. Copy the folder again and let it finish |
| This is a different version of Skate | Steam's own copy is usually too new. Get the right one with ReSkate's launcher on a Windows PC |
| ReSkate needs one small download | Connect the PS5 to the internet and start ReSkate 5 again, or copy it from a PC (below) |
| Couldn't get access to the PS5's files, or isn't allowed to write | Restart the PS5, run the jailbreak again, start ReSkate 5 |

**The small download.** ReSkate keeps a 9 MB pack (clothes, item names, challenges) outside the game folder, so copying the game doesn't bring it. Without it the city loads but your skater never appears. The first start fetches it from [ReSkate's own release page](https://github.com/Dingo-Shenanigans/ReSkateCache/releases), as ReSkate's PC launcher does, and checks it. To do it without internet on the PS5: start ReSkate once on the PC, then copy the folder `%LOCALAPPDATA%\ReSkate\cache` from the PC into a new folder `reskate-appdata` inside the game folder on the PS5.

On the very first start the app uses its own ReSkate, even if your folder has a newer one. Yours is kept as `pc5/reskate-before-update.dll`.

## Updating

Update the app, then start it. You do not copy the game again. The app puts its ReSkate in place of an older one and keeps your old file as `pc5/reskate-before-update.dll` in `/data/prospero-win/prefixes/reskate`. Your game, saves, mods and settings stay.

- A newer `ReSkate.dll` that you add after the first start is left alone, but the memory savings that are tied to 20261215 switch off with it.
- To stay on an older ReSkate, add the line `reskate_update = off` to `pc5/reskate5.txt` in the same folder.

`install.py` in the kit zip still works as another way to send the game (`python3 install.py --game "/path/to/ReSkate" --ps5 PS5-ADDRESS`), but you do not need it.

## Mods

- In the pause menu, the ReSkate tabs hold MOD OPTIONS and the Mod Manager. The Mod Manager downloads and installs mods on the PS5 itself.
- Custom maps are picked in the ReSkate menu under MODS. One map is loaded at a time.
- To switch a mod off without the game, set `"enabled": false` for it in `Mods/mods.json`.

## Resolution

1. In the ReSkate menu, open PLUGINS, then **ReSkate 5**. The first time, ReSkate asks whether this plugin may run, as it does for every plugin. It can only show its page and keep your choice.
2. Pick **1080p, 1440p or 4K**.
3. Wait a few seconds, close ReSkate 5 and start it again. The new size is used from that start.

For 4K, set FSR to Balanced in the game's graphics settings. For 1080p and 1440p, Native is the sharpest.

You can still set it by hand: `resolution = 1080p`, `1440p` or `2160p` in `/data/prospero-win/prefixes/reskate/pc5/controls.txt`. The newest change wins. To leave the page out, add `resolution_menu = off` to `reskate5.txt` in the same folder.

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
| `RESKATE_LOADER_KEEP_SETS` | Keeps the game's 25,000 shader sets between maps, so a map change doesn't build them again | 1 (on) |
| `RESKATE_LOADER_LATE_SETS`, `RESKATE_LOADER_LATE_LIST` | Graphics pieces are built when they are needed, not all while loading | 1 (on) |
| `RESKATE_LOADER_LATE_HOLD_S` | Seconds after loading before the rest is built quietly | 20 |
| `RESKATE_LOADER_SCREEN_SIZE` | The game's window follows the resolution you picked | 1 (on) |
| `RESKATE_LOADER_FAST_SHA` | Quicker check of the game's files at the start | 1 (on) |
| `RESKATE_LOADER_COVER_TAIL_MS` | How long the start picture stays once the skater is there | 500 |
| `RESKATE_LOADER_MAP_ROOM` | Gives big maps the video memory that is really free | 1 (on) |
| `RESKATE_LOADER_LATE_NOTICE` | The "This map is not loading" message waits 3 minutes, not 30 seconds. Big maps and a first start need longer and then work | 1 (on) |
| `RESKATE_LOADER_LINKS` | Mods are linked, not copied, when they are put together. To go back to 0, delete `Mods/.reskate` once | 1 (on) |
| `RESKATE_LOADER_TRY_AGAIN` | Tries a refused file write again while mods are put together | 1 (on) |
| `RESKATE_LOADER_COVER`, `RESKATE_LOADER_COVER_FIRST` | The start picture over the game until the skater is there, and from before the first frame | 1 (on) |
| `RESKATE_LOADER_SURE_HOOK` | Tries again when a small step fails while ReSkate patches the game at the start | 1 (on) |
| `RESKATE_LOADER_MENU_SCAN_S` | The open menu reads the mod folders every so many seconds (ReSkate: 1.5) | 4 |
| `RESKATE_LOADER_STATS` | Writes frame statistics to `logs/pace.txt` every N seconds | 60 |

The resolution (see above) and the video memory told to the game are in `pc5/controls.txt` beside the Windows folders (`resolution = 1440p`, `video_memory = 5gb`). The app adds both when they are missing.

## How it is built

- **The app** is PC5 2.7.5 under its own title, without PC5's game library, stores, installers and menus: this port has its own start program and message screen (`source/app`). It starts one game. Its sources are listed in `SOURCES.txt` inside the app.
- **The loader** (`source/loader`, in C) is a small DLL the game loads at start. It reads `reskate-loader.txt`, applies the memory savings, and paces the picture. Build it with `source/loader/build.sh` (needs mingw-w64).
- **The start-up step** also writes three memory sizes into your own copy of two of the game's settings scripts. No game file is shipped.

## Credits and licences

See `NOTICE.md`. This port's own code is GPL-3.0-or-later. skate. is EA's game; this project is not made or endorsed by EA.
