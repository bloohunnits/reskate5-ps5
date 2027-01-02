/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ReSkate 5's own message screen, in place of PC5's library screens (RESKATE_LEAN). */
#ifndef PC5_RESKATE_SCREEN_H
#define PC5_RESKATE_SCREEN_H
#include "pc5_draw.h"
/* circle: the console accepts with Circle (Japan), not Cross. */
void pc5_reskate_screen_draw(Pc5Canvas *c, const Pc5Fonts *fonts, const char *body, int circle);
/* The language PC5's screens had here: its setting, else the console's (-1 unknown); with the letters of Chinese, Japanese and
 * Korean. Its code. */
const char *pc5_reskate_screen_language(const char *root, const char *app, int console_language, Pc5Fonts *fonts);
#endif
