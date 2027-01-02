/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ReSkate 5: the one screen of its own, why it can't start (pc5_reskate_screen.h). */
#include "pc5_reskate_screen.h"
#include "pc5_i18n.h"
#include "pc5_settings.h"

const char *pc5_reskate_screen_language(const char *root, const char *app, int console_language, Pc5Fonts *fonts)
{
    Pc5Settings settings;
    char path[PC5_PATH];
    const char *code;
    const Pc5Language *language;

    (void)pc5_settings_load(root, &settings);
    code = pc5_language_choose(settings.language, pc5_language_of_console(console_language));
    language = pc5_language(pc5_language_find(code));
    if (!pc5_format(path, sizeof(path), "%s/pc5/lang", app)) (void)pc5_i18n_use(path, code, NULL, NULL);
    if (language && language->cjk && !pc5_format(path, sizeof(path), "%s/pc5/fonts-%s.bin", app, code)) (void)pc5_fonts_extra(fonts, path);
    return code;
}

void pc5_reskate_screen_draw(Pc5Canvas *c, const Pc5Fonts *fonts, const char *body, int circle)
{
    enum { WIDE = 1180, LINE = 44, MOST = 12 };
    int lines = pc5_text_lines(fonts, PC5_FACE_BODY, WIDE - 160, body = pc5_trx(body)), h, top;
    if (lines < 1) lines = 1;
    if (lines > MOST) lines = MOST;
    h = 250 + lines * LINE;
    top = (c->h - h) / 2;
    pc5_clear(c, pc5_rgba(13, 15, 20, 255));
    pc5_round_rect(c, (float)(c->w - WIDE) / 2, (float)top, WIDE, (float)h, 24, pc5_rgba(28, 32, 41, 255));
    pc5_round_rect(c, (float)(c->w - WIDE) / 2 + 80, (float)top + 64, 64, 6, 3, pc5_rgba(255, 138, 31, 255));
    pc5_text(c, fonts, PC5_FACE_HEAD, (c->w - WIDE) / 2 + 80, top + 122, pc5_rgba(255, 255, 255, 255),
             "ReSkate 5 can't start yet", WIDE - 160, 0);
    pc5_text_wrap(c, fonts, PC5_FACE_BODY, (c->w - WIDE) / 2 + 80, top + 180, WIDE - 160, MOST, LINE,
                  pc5_rgba(205, 211, 222, 255), body, 0);
    /* The button and its word, in the player's language. */
    {
        const uint32_t dim = pc5_rgba(150, 158, 173, 255);
        const int right = (c->w + WIDE) / 2 - 80, y = top + h - 34;
        const float x = (float)(right - pc5_text(c, fonts, PC5_FACE_BODY, right, y, dim, pc5_tr("OK"), 0, 2) - 32), mid = (float)y - 9;
        pc5_ring(c, x, mid, 17, 2.5f, dim);
        if (circle) pc5_ring(c, x, mid, 8, 2.5f, dim);
        else {
            pc5_line(c, x - 6, mid - 6, x + 6, mid + 6, 2.5f, dim);
            pc5_line(c, x - 6, mid + 6, x + 6, mid - 6, 2.5f, dim);
        }
    }
}
