# The app's start-up step (version 0.5.0)

With this step the player only copies their own ReSkate folder to the PS5. It is a small addition to [PC5](https://github.com/bornaradusin/PC5) 2.7.5 (commit `f04ddc3`), GPL-3.0-or-later.

At each start it:

- makes the upload folder, and accepts a game copied one folder too deep or beside it
- builds the Windows folder from the app's own template when there is none
- says on screen what is missing and where to copy it; closing the message closes the app
- says so when `Skate.exe` is another version than ReSkate needs, or only half copied
- looks at the size of the game's 98 data files and says so when some are missing or cut short (`check_game_files = off` turns that off; the list is ReSkate's own)
- says so when it may not write to the console
- fetches ReSkate's content cache once when it is missing, from the address and with the SHA-256 in ReSkate's own source (`fetch_game_cache = off` turns that off)
- puts its own `ReSkate.dll` in place of a missing or older one and keeps the old file (`reskate_update = off` turns that off; a newer one is left alone)
- puts this port's loader in place, and adds the settings files that are missing
- puts the resolution page in ReSkate's menu (`files/menu`, a ReSkate plugin) and takes over what was picked there (`pc5_reskate_size.h`; `resolution_menu = off` turns that off)
- sets the game's memory sizes (`memory_settings = off` in `prefixes/reskate/pc5/reskate5.txt` turns that off)

It deletes nothing of the player's, and keeps settings they changed.

- `pc5_reskate*.c` and `pc5_reskate*.h`: go into PC5's `title/`. `pc5-hooks.patch`: the lines that call them, and the loading screen (`git apply`). `pc5_loading_art.h`: its picture, in place of PC5's. `0276-...patch`: goes into PC5's `patches/prospero-win/`; the console's launch picture stays until the game draws. `0277-...patch`, same place: a notice when the app gets no access to the console's files.
- `files/`: go into the app's `pc5/reskate/`, with the loader from `game-files/`, `ReSkate.dll` from [ReSkate's release 20261215](https://github.com/Dingo-Shenanigans/ReSkate/releases/tag/20261215), and its licenses in `ReSkate-licenses/`.
- `docker/`: how the program was built. `Dockerfile` starts from a local image, `ps5dev`: Ubuntu 24.04 with Clang 18, LLD 18, git, make, ninja, Python 3, rsync and the zlib headers. `build_in.sh` runs PC5's own `tools/build.sh title`. The app is the `lean` build (`build_in.sh lean`, `RESKATE_LEAN`): without PC5's library, stores and installers. `tools/make_lean.py` in the kit then leaves their files out of the app.
