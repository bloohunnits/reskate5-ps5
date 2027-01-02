/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ReSkate 5's own start, in place of PC5's library, tile and launcher code (RESKATE_LEAN): it knows one game. */
#ifndef PC5_RESKATE_START_H
#define PC5_RESKATE_START_H
#include "pc5_library.h"
/* The profile the Wine title starts: exe is a path inside the game's folder, "/" or "\" between its parts. 0, or -1 with error. */
int pc5_reskate_profile(const char *root, const char *folder, const char *exe, const char *arguments, char *error, size_t size);
/* The same for Skate.exe, with the player's launch.txt. */
int pc5_reskate_profile_usual(const char *root, char *error, size_t size);
/* The game asked for a program to be started as it closed (ReSkate's own "restart to update"): 1 with the profile written for it,
 * 0 when it didn't, -1 refused. The Wine title calls it by the name PC5 has for it (pc5_library.h): pc5_handoff_take. */
#endif
