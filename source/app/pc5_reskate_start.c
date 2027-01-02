/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "pc5_reskate_start.h"
#ifdef RESKATE_LEAN
#include "pc5_controls.h"
#include "pc5_reskate.h"
#include "pc5_tile.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>


/* Direct3D 12 through VKD3D-Proton, the rest through DXVK; AMD's GPU library is Wine's, as the game's finds no driver. */
#define LIBRARIES "d3d8,d3d9,d3d10core,d3d11,d3d12,d3d12core,dxgi=n;amd_ags_x64=b"

static const char *desktop(const Pc5Controls *c)
{
    static const char *const sizes[] = { "1920x1080", "2560x1440", "3840x2160", "3440x1440", "2560x1080" };
    return sizes[c->resolution >= 0 && c->resolution < 5 ? c->resolution : 0];
}

/* A list of profiles, when the console has one (another program made it), names ours too. */
static int listed(const char *root)
{
    char path[PC5_PATH];
    Pc5Buf text = { 0 };
    int status = 0;
    if (pc5_format(path, sizeof(path), "%s/profiles/profiles.lst", root) || !pc5_is_file(path)) return 0;
    if (pc5_read_file(path, &text, 64 * 1024) || pc5_buf_terminate(&text)) status = -1;
    else if (!strstr((const char *)text.data, PC5_RESKATE_ID ".profile")) {
        int line = text.len && text.data[text.len - 1] != '\n';
        status = (line && pc5_buf_puts(&text, "\n")) || pc5_buf_puts(&text, PC5_RESKATE_ID ".profile\n") ||
                 pc5_write_file(path, text.data, text.len);
    }
    pc5_buf_free(&text);
    return status;
}

int pc5_reskate_profile(const char *root, const char *folder, const char *exe, const char *arguments, char *error, size_t size)
{
    static char text[4096];
    char path[PC5_PATH], program[PC5_PATH], beside[PC5_PATH], own[256], dlls[256], input[1600];
    Pc5Controls controls;
    Pc5Buf old = { 0 };
    char *slash;
    int status = 0;

    if (pc5_format(path, sizeof(path), "%s/prefixes/" PC5_RESKATE_ID "/drive_c/Games/%s/%s", root, folder, exe) ||
        pc5_format(program, sizeof(program), "C:\\Games\\%s\\%s", folder, exe) || strlen(program) >= 260)
        goto long_path;
    for (char *p = path; *p; p++) if (*p == '\\') *p = '/';
    for (char *p = program; *p; p++) if (*p == '/') *p = '\\';
    pc5_copy(beside, sizeof(beside), path);
    if ((slash = strrchr(beside, '/'))) *slash = 0;
    pc5_controls_load(root, PC5_RESKATE_ID, &controls);
    if (pc5_controls_input(&controls, input, sizeof(input))) goto long_path;
    /* Microsoft libraries beside the program come before Wine's: whole names, as many as the title takes. */
    pc5_own_dlls(beside, own, sizeof(own));
    pc5_copy(dlls, sizeof(dlls), LIBRARIES);
    if (own[0]) {
        size_t room = 256 - strlen(dlls) - 5, n = strlen(own);
        while (n > room) do n--; while (n && own[n] != ',');
        if (n) snprintf(dlls + strlen(dlls), sizeof(dlls) - strlen(dlls), ";%.*s=n,b", (int)n, own);
    }
    slash = strrchr(program, '\\');
    if (pc5_format(text, sizeof(text),
            "; ReSkate 5 writes this file again at each start: launch options go in launch.txt beside Skate.exe.\n"
            "[application]\nid = " PC5_RESKATE_ID "\nname = ReSkate\nexecutable = %s\nworking_directory = %.*s\n%s%s%s"
            "dll_overrides = %s\nprefix = " PC5_RESKATE_ID "\nruntime = wine-wow64\narchitecture = pe64\ngraphics = dxvk\n"
            "\n[display]\ndesktop = %s\nscaling = %s\nshow_fps = false\n\n%s\n[debug]\nenv = WINE_D3D_CONFIG=renderer=vulkan\n",
            program, (int)(slash - program), program, arguments[0] ? "arguments = " : "", arguments, arguments[0] ? "\n" : "",
            dlls, desktop(&controls), controls.stretch ? "stretch" : "fit", input) ||
        pc5_format(path, sizeof(path), "%s/profiles", root) || pc5_mkdirs(path) ||
        pc5_format(path, sizeof(path), "%s/profiles/" PC5_RESKATE_ID ".profile", root))
        goto long_path;
    if (pc5_read_file(path, &old, sizeof(text)) || old.len != strlen(text) || memcmp(old.data, text, old.len))
        status = pc5_write_file(path, text, strlen(text));
    pc5_buf_free(&old);
    if (status || listed(root)) {
        snprintf(error, size, "ReSkate 5 can't write its start settings: %s.", strerror(errno));
        return -1;
    }
    return 0;
long_path:
    snprintf(error, size, "ReSkate 5's folder path or its launch options are too long.");
    return -1;
}

static void note_path(char *out, size_t size, const char *root, const char *name)
{
    if (pc5_format(out, size, "%s/prefixes/" PC5_RESKATE_ID "/pc5/%s", root, name)) out[0] = 0;
}

int pc5_reskate_profile_usual(const char *root, char *error, size_t size)
{
    char options[512] = "", path[PC5_PATH];
    Pc5Info info;
    if (pc5_info_read(root, PC5_RESKATE_ID, &info)) {
        snprintf(error, size, "ReSkate 5's notes on your game are missing.");
        return -1;
    }
    /* A game put on a USB drive through PC5: its folder is a link, made again for where the drive is now. */
    if (info.usb[0] && pc5_usb_link(root, PC5_RESKATE_ID, &info, error, size)) return -1;
    (void)pc5_game_launch_options(root, PC5_RESKATE_ID, options, sizeof(options));
    note_path(path, sizeof(path), root, "handoff-count.txt");
    unlink(path);
    return pc5_reskate_profile(root, info.folder, info.exe, options, error, size);
}

/* ---- before a start, a step at a time so a picture can move ------------------------------- */

enum { FILES, SETTINGS, DONE };

void pc5_tile_prepare_begin(Pc5TilePrep *prep, const char *root, const char *app, const char *id)
{
    memset(prep, 0, sizeof(*prep));
    pc5_copy(prep->root, sizeof(prep->root), root ? root : "");
    pc5_copy(prep->app, sizeof(prep->app), app ? app : "");
    pc5_copy(prep->id, sizeof(prep->id), id ? id : "");
    pc5_copy(prep->title, sizeof(prep->title), "ReSkate 5");
    prep->stage = FILES;
    if (pc5_reskate_app(prep->app, prep->id)) pc5_reskate_begin(&prep->reskate, prep->root, prep->app);
    else {
        pc5_copy(prep->error, sizeof(prep->error), "ReSkate 5's own files aren't all there: install the app again.");
        pc5_reskate_note(prep->error);
    }
}

int pc5_tile_prepare_step(Pc5TilePrep *prep, int budget_ms)
{
    int step;
    if (prep->error[0]) return -1;
    if (prep->stage == FILES) {
        step = pc5_reskate_step(&prep->reskate, budget_ms);
        if (!step) return 0;
        if (step < 0) pc5_copy(prep->error, sizeof(prep->error), prep->reskate.error);
        else prep->stage = SETTINGS;
        pc5_reskate_end(&prep->reskate);
    }
    if (!prep->error[0] && prep->stage == SETTINGS) {
        char why[PC5_ERROR] = "";
        if (pc5_reskate_profile_usual(prep->root, why, sizeof(why)))
            pc5_copy(prep->error, sizeof(prep->error), why[0] ? why : "ReSkate 5 can't write its start settings.");
        else {
            prep->stage = DONE;
            prep->found = prep->pc5 = 1;
        }
    }
    if (!prep->error[0]) return 1;
    pc5_reskate_note(prep->error);
    return -1;
}

void pc5_tile_prepare_end(Pc5TilePrep *prep)
{
    pc5_reskate_end(&prep->reskate);
}
#else
typedef int pc5_reskate_start_unused;
#endif
