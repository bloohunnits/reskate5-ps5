# The app's start-up step (version 0.2.0)

With this step the player only copies their own ReSkate folder to the PS5. It is a small addition to [PC5](https://github.com/bornaradusin/PC5) 2.7.5 (commit `f04ddc3`), GPL-3.0-or-later.

At each start it:

- makes the upload folder, and accepts a game copied one folder too deep or beside it
- builds the Windows folder from the app's own template when there is none
- says on screen what is missing and where to copy it; closing the message closes the app
- puts this port's loader in place, and adds the settings files that are missing
- sets the game's memory sizes (`memory_settings = off` in `prefixes/reskate/pc5/reskate5.txt` turns that off)

It deletes nothing of the player's, and keeps settings they changed.

- `pc5_reskate.c`, `pc5_reskate.h`: go into PC5's `title/`. `pc5-hooks.patch`: the lines that call them (`git apply`).
- `files/`: go into the app's `pc5/reskate/`, with the loader from `game-files/`.
- `docker/`: how the program was built. `Dockerfile` starts from a local image, `ps5dev`: Ubuntu 24.04 with Clang 18, LLD 18, git, make, ninja, Python 3, rsync and the zlib headers. `build_in.sh` runs PC5's own `tools/build.sh title`.
