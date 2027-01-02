/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ReSkate 5's start-up step (pc5_reskate.h). In order, each start:
 *   1. the upload folder made, and a game folder uploaded one level off moved into it
 *   2. the game's Windows made from the app's template when it isn't there (the first start)
 *   3. the game looked for, and said on screen when it is missing, another version or not
 *      copied all the way (each data file's size is looked at); the
 *      app's own ReSkate.dll put in place of an older one, which is kept as a backup
 *      ReSkate's small content cache fetched when it is missing (pc5_reskate_cache.h)
 *   4. this port's loader put in place of any file of its name; its two settings files added
 *      when missing; the two memory settings in the game's own scripts set
 *   5. PC5's notes and settings for the game written when missing
 * Nothing of the player's is deleted. A start with everything in place writes nothing. */
#include "pc5_reskate.h"
#include "pc5_library.h"
#include "pc5_i18n.h"
#include "pc5_reskate_files.h"
#include "pc5_reskate_start.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define FOLDER "ReSkate"
#define LOADER "api-ms-win-core-debug-minidump-l1-1-0.dll"
#define SWITCHES "pc5/reskate5.txt"
#define MOD "ReSkate.dll"
#define BACKUP "pc5/reskate-before-update.dll"

/* The one version of Skate.exe every ReSkate so far works with: its link time and size. */
#define GAME_STAMP 0x6aaf1f8bu
#define GAME_SIZE 144567168

enum { UPLOAD, WINDOWS_LIST, WINDOWS, GAME, CACHE, PORT_FILES, NOTES, READY };

/* Memory sizes the port was tested with: replay MB; models, their headroom and textures KB. */
enum { REPLAY_MB = 200, MESH_KB = 413344, MESH_HEAD_KB = 16384, TEXTURE_KB = 641040 };

/* memmem, which the console's C library doesn't have. */
static const char *find_bytes(const void *in, size_t length, const void *what, size_t size)
{
    const char *at = in;
    for (; length >= size; at++, length--)
        if (!memcmp(at, what, size)) return at;
    return NULL;
}

static char problem[PC5_ERROR];

static int active, left;

const char *pc5_reskate_problem(void) { return problem; }
void pc5_reskate_note(const char *text) { if (active && !problem[0]) pc5_copy(problem, sizeof(problem), text); }
int pc5_reskate_active(void) { return active; }
void pc5_reskate_leave(void) { left = 1; }
int pc5_reskate_left(void) { return left; }

static int stop(Pc5ReskatePrep *prep, const char *text)
{
    pc5_copy(prep->error, sizeof(prep->error), text);
    pc5_copy(problem, sizeof(problem), text);
    return -1;
}

static int stop_errno(Pc5ReskatePrep *prep, const char *what)
{
    char text[PC5_ERROR];
    if (errno == EPERM || errno == EACCES || errno == EROFS) {
        snprintf(text, sizeof(text), "ReSkate 5 isn't allowed to write %s. Restart the PS5, run your jailbreak again, then start "
                                     "ReSkate 5. If it stays, set the folder /data/prospero-win to 0777 in your file program.", what);
        return stop(prep, text);
    }
    snprintf(text, sizeof(text), "ReSkate 5 couldn't write %s: %s.", what,
             errno == ENOSPC ? "the console's storage is full" : strerror(errno));
    return stop(prep, text);
}

int pc5_reskate_app(const char *app, const char *id)
{
    char path[PC5_PATH];
    return app && app[0] && id && !strcmp(id, PC5_RESKATE_ID) &&
           !pc5_format(path, sizeof(path), "%s/pc5/reskate/" LOADER, app) && pc5_is_file(path);
}

void pc5_reskate_begin(Pc5ReskatePrep *prep, const char *root, const char *app)
{
    memset(prep, 0, sizeof(*prep));
    problem[0] = 0;
    active = 1;
    pc5_copy(prep->root, sizeof(prep->root), root);
    pc5_copy(prep->app, sizeof(prep->app), app);
    if (pc5_format(prep->prefix, sizeof(prep->prefix), "%s/prefixes/" PC5_RESKATE_ID, root) ||
        pc5_format(prep->game, sizeof(prep->game), "%s/drive_c/Games/" FOLDER, prep->prefix))
        stop(prep, "ReSkate 5's folder path is too long.");
}

void pc5_reskate_end(Pc5ReskatePrep *prep) { pc5_buf_free(&prep->list); }

/* 1 when folder holds the game's program. ReSkate.dll may be missing: the app has its own. */
static int holds_game(const char *folder)
{
    char skate[PC5_PATH];
    return !pc5_join(skate, sizeof(skate), folder, "Skate.exe") && pc5_is_file(skate);
}

/* A Windows program's link time and size on disk; -1 when path isn't a whole header. */
static int program(const char *path, uint32_t *stamp, int64_t *size)
{
    uint8_t head[4096];
    struct stat st;
    uint32_t at;
    ssize_t got = 0, part;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    if (fstat(fd, &st)) { close(fd); return -1; }
    while (got < (ssize_t)sizeof(head) && (part = read(fd, head + got, sizeof(head) - (size_t)got)) > 0) got += part;
    close(fd);
    if (got < (ssize_t)sizeof(head) || head[0] != 'M' || head[1] != 'Z') return -1;
    memcpy(&at, head + 0x3c, 4);
    if (at > sizeof(head) - 12 || memcmp(head + at, "PE\0\0", 4)) return -1;
    memcpy(stamp, head + at + 8, 4);
    *size = st.st_size;
    return 0;
}

/* The one folder in dir that holds the game; -1 when none does, or more than one. */
static int find_inside(const char *dir, char *out, size_t size)
{
    DIR *d = opendir(dir);
    struct dirent *entry;
    int found = 0;
    if (!d) return -1;
    while ((entry = readdir(d))) {
        char path[PC5_PATH];
        if (entry->d_name[0] == '.' || pc5_join(path, sizeof(path), dir, entry->d_name) || !pc5_is_dir(path) || !holds_game(path))
            continue;
        if (++found == 1) pc5_copy(out, size, path);
    }
    closedir(d);
    return found == 1 ? 0 : -1;
}

static int switched_off(Pc5ReskatePrep *prep, const char *line)
{
    char path[PC5_PATH];
    Pc5Buf text = { 0 };
    int off = !pc5_join(path, sizeof(path), prep->prefix, SWITCHES) && !pc5_read_file(path, &text, 65536) &&
              !pc5_buf_terminate(&text) && strstr((const char *)text.data, line);
    pc5_buf_free(&text);
    return off;
}

/* The first data file in folder that is missing or cut short, or NULL. A larger one is left
 * alone, and so is another version of the game, which this list doesn't fit. */
static const char *not_whole(const char *folder, int *count)
{
    const char *first = NULL;
    *count = 0;
    {
        char game[PC5_PATH];
        uint32_t stamp;
        int64_t size;
        if (pc5_join(game, sizeof(game), folder, "Skate.exe") || program(game, &stamp, &size) || stamp != GAME_STAMP) return NULL;
    }
    for (size_t i = 0; i < sizeof(game_files) / sizeof(game_files[0]); i++) {
        char path[PC5_PATH];
        struct stat st;
        if (pc5_join(path, sizeof(path), folder, game_files[i].path)) continue;
        if (!stat(path, &st) && S_ISREG(st.st_mode) && (long long)st.st_size >= game_files[i].size) continue;
        if (!(*count)++) first = game_files[i].path;
    }
    return first;
}

static int stop_not_whole(Pc5ReskatePrep *prep, const char *first, int count)
{
    char text[PC5_ERROR];
    const char *name = strrchr(first, '/');
    snprintf(text, sizeof(text), "Your game didn't copy all the way: %d of its %d data files %s missing or cut short (%s). Copy your "
             "ReSkate folder again, wait for the copy to finish, then start ReSkate 5 again.", count,
             (int)(sizeof(game_files) / sizeof(game_files[0])), count == 1 ? "is" : "are", name ? name + 1 : first);
    return stop(prep, text);
}

/* The upload folder made; a game uploaded as Games/ReSkate/<its folder> or Games/<its folder>
 * (or beside Games, one or two levels up) moved to Games/ReSkate, once it is whole: a copy
 * still running would go on in the old place. What was in Games/ReSkate is kept beside it
 * under another name. */
static int upload_folder(Pc5ReskatePrep *prep)
{
    char games[PC5_PATH], drive[PC5_PATH], found[PC5_PATH], moving[PC5_PATH], aside[PC5_PATH];
    const char *missing;
    int exists = 0, count;

    if (pc5_mkdirs(prep->game)) {
        /* The reason from the first part that can't be made: pc5_mkdirs doesn't keep it. */
        char part[PC5_PATH];
        struct stat st;
        pc5_copy(part, sizeof(part), prep->game);
        for (char *at = part + 1; ; at++) {
            char was = *at;
            if (was && was != '/') continue;
            *at = 0;
            if (stat(part, &st) && mkdir(part, 0777) && errno != EEXIST) return stop_errno(prep, "its game folder");
            if (!was) break;
            *at = was;
        }
    }
    if (holds_game(prep->game)) return 0;
    if (pc5_format(games, sizeof(games), "%s/drive_c/Games", prep->prefix)) return 0;
    if (pc5_format(drive, sizeof(drive), "%s/drive_c", prep->prefix)) return 0;
    if (find_inside(prep->game, found, sizeof(found)) && find_inside(games, found, sizeof(found)) &&
        find_inside(drive, found, sizeof(found)) && find_inside(prep->prefix, found, sizeof(found))) return 0;
    if (!switched_off(prep, "check_game_files = off") && (missing = not_whole(found, &count))) return stop_not_whole(prep, missing, count);
    if (pc5_format(moving, sizeof(moving), "%s/.reskate-moving", games) || pc5_exists(moving) || rename(found, moving)) return 0;
    if (rmdir(prep->game)) {
        for (int i = 1; i < 100; i++) {
            if (pc5_format(aside, sizeof(aside), "%s/" FOLDER "-other-%d", games, i)) break;
            if (!(exists = pc5_exists(aside))) break;
        }
        if (exists || rename(prep->game, aside)) {
            rename(moving, found);
            return 0;
        }
    }
    if (rename(moving, prep->game)) {
        int saved = errno;
        rename(moving, found);
        pc5_mkdirs(prep->game);
        errno = saved;
        return stop_errno(prep, "its game folder");
    }
    prep->changed++;
    return 0;
}

/* A move that stopped halfway (the console switched off): finished. */
static void finish_move(Pc5ReskatePrep *prep)
{
    char moving[PC5_PATH];
    if (pc5_format(moving, sizeof(moving), "%s/drive_c/Games/.reskate-moving", prep->prefix) || !holds_game(moving)) return;
    if (!pc5_exists(prep->game) || !rmdir(prep->game)) rename(moving, prep->game);
}

static int windows_list(Pc5ReskatePrep *prep)
{
    char path[PC5_PATH];
    if (pc5_format(path, sizeof(path), "%s/pc5/prefix.list", prep->app) || pc5_read_file(path, &prep->list, 4u << 20) ||
        pc5_buf_terminate(&prep->list))
        return stop(prep, "ReSkate 5's Windows files are missing from the app. Install the app again.");
    for (size_t i = 0; i < prep->list.len; i++)
        if (prep->list.data[i] == '\n' || prep->list.data[i] == '\r') prep->list.data[i] = 0;
    return 0;
}

static int copy_over(const char *from, const char *to)
{
    Pc5Buf data = { 0 };
    int status = pc5_read_file(from, &data, 256u << 20) || pc5_write_file(to, data.data, data.len);
    int saved = errno;
    pc5_buf_free(&data);
    errno = saved;
    return status ? -1 : 0;
}

/* One path of the template, in this pass or not. system.reg goes last: it marks a whole
 * Windows, so a first start that stopped halfway is made again from the beginning. */
static int windows_entry(Pc5ReskatePrep *prep, const char *line)
{
    char from[PC5_PATH], to[PC5_PATH], *slash;
    size_t length = strlen(line);
    if (!length || line[0] == '/' || strstr(line, "..")) return 0;
    int registry = length > 4 && !strchr(line, '/') && !strcmp(line + length - 4, ".reg");
    int system = !strcmp(line, "system.reg");
    if ((system ? 2 : registry ? 1 : 0) != prep->pass) return 0;
    if (pc5_join(to, sizeof(to), prep->prefix, line) || pc5_format(from, sizeof(from), "%s/pc5/prefix/%s", prep->app, line))
        return stop(prep, "A path in ReSkate 5's Windows files is too long.");
    if (line[length - 1] == '/') {
        to[strlen(to) - 1] = 0;
        return pc5_mkdirs(to) ? stop_errno(prep, "its Windows folders") : 0;
    }
    slash = strrchr(to, '/');
    *slash = 0;
    if (pc5_mkdirs(to)) return stop_errno(prep, "its Windows folders");
    *slash = '/';
    if (!pc5_is_file(from)) return stop(prep, "ReSkate 5's Windows files are missing from the app. Install the app again.");
    if (copy_over(from, to)) return stop_errno(prep, "its Windows files");
    prep->copied++;
    return 0;
}

static int windows_step(Pc5ReskatePrep *prep, uint64_t until)
{
    while (prep->pass < 3) {
        while (prep->at < prep->list.len) {
            const char *line = (const char *)prep->list.data + prep->at;
            prep->at += strlen(line) + 1;
            if (windows_entry(prep, line)) return -1;
            if (pc5_now_ms() >= until) return 0;
        }
        prep->at = 0;
        prep->pass++;
    }
    pc5_buf_free(&prep->list);
    return 1;
}

/* A file of the app's pc5/reskate/ put at to: always when it differs, or only when missing. */
static int place(Pc5ReskatePrep *prep, const char *name, const char *to, int always)
{
    char from[PC5_PATH];
    Pc5Buf ours = { 0 }, theirs = { 0 };
    int status = 0;
    if (pc5_exists(to) && !always) return 0;
    if (pc5_format(from, sizeof(from), "%s/pc5/reskate/%s", prep->app, name) || pc5_read_file(from, &ours, 16u << 20)) {
        status = stop(prep, "A file is missing from the ReSkate 5 app. Install the app again.");
    } else if (pc5_read_file(to, &theirs, 16u << 20) || theirs.len != ours.len || memcmp(theirs.data, ours.data, ours.len)) {
        if (pc5_write_file(to, ours.data, ours.len)) status = stop_errno(prep, name);
        else prep->changed++;
    }
    pc5_buf_free(&ours);
    pc5_buf_free(&theirs);
    return status;
}

/* The app's ReSkate.dll put in place of a missing, cut short or older one. A newer one is the
 * player's choice and stays, but not on the very first start: there it only came along with the
 * folder from the computer, and this port's memory settings fit the app's own version. The old file is copied aside first, and the new one only takes
 * its name when it is whole, so a start cut off here leaves a game that still starts. */
static int update_mod(Pc5ReskatePrep *prep)
{
    char from[PC5_PATH], to[PC5_PATH], backup[PC5_PATH];
    uint32_t ours, theirs;
    int64_t our_size, their_size;
    int there, first;

    if (pc5_format(from, sizeof(from), "%s/pc5/reskate/" MOD, prep->app) || pc5_join(to, sizeof(to), prep->game, MOD) ||
        pc5_join(backup, sizeof(backup), prep->prefix, BACKUP))
        return stop(prep, "ReSkate 5's folder path is too long.");
    if (program(from, &ours, &our_size)) return stop(prep, "A file is missing from the ReSkate 5 app. Install the app again.");
    there = !program(to, &theirs, &their_size);
    if (pc5_join(backup, sizeof(backup), prep->prefix, SWITCHES)) return stop(prep, "ReSkate 5's folder path is too long.");
    first = !pc5_exists(backup);
    if (pc5_join(backup, sizeof(backup), prep->prefix, BACKUP)) return stop(prep, "ReSkate 5's folder path is too long.");
    if (first && there && theirs > ours) {
        uint32_t stamp;
        int64_t size;
        char game[PC5_PATH];
        first = !pc5_join(game, sizeof(game), prep->game, "Skate.exe") && !program(game, &stamp, &size) && stamp == GAME_STAMP;
    }
    if (there && ((theirs > ours && !first) || (theirs == ours && their_size == our_size))) return 0;
    if (there && theirs != ours) {
        if (switched_off(prep, "reskate_update = off")) return 0;
        backup[strlen(backup) - strlen(strrchr(backup, '/'))] = 0;
        if (pc5_mkdirs(backup) || pc5_join(backup, sizeof(backup), prep->prefix, BACKUP) || copy_over(to, backup))
            return stop_errno(prep, "a backup of your ReSkate.dll");
    }
    if (copy_over(from, to)) return stop_errno(prep, MOD);
    prep->changed++;
    return 0;
}

/* Another version of the game: ReSkate would refuse it. Only said when the ReSkate that will
 * run is the app's or older; a newer one may work with a newer game. */
static int right_game(Pc5ReskatePrep *prep)
{
    char path[PC5_PATH];
    uint32_t stamp, ours = 0, theirs = 0;
    int64_t size, ignored;
    if (!pc5_format(path, sizeof(path), "%s/pc5/reskate/" MOD, prep->app)) program(path, &ours, &ignored);
    if (!pc5_join(path, sizeof(path), prep->game, MOD)) program(path, &theirs, &ignored);
    if (theirs > ours || pc5_join(path, sizeof(path), prep->game, "Skate.exe")) return 0;
    if (!program(path, &stamp, &size) && stamp == GAME_STAMP) {
        if (size == GAME_SIZE) return 0;
        return stop(prep, "Skate.exe didn't copy all the way. Copy your ReSkate folder again, wait for the copy to "
                          "finish, then start ReSkate 5 again.");
    }
    return stop(prep, "This is a different version of Skate than ReSkate needs. Steam's own copy is usually too new. ReSkate's "
                      "launcher on a Windows PC downloads the right one: copy that folder here, then start ReSkate 5 again.");
}

/* Every "<key> <number>" in text with its number made value, into out. */
static int set_numbers(const Pc5Buf *text, const char *key, unsigned value, Pc5Buf *out)
{
    const char *at = (const char *)text->data, *end = at + text->len;
    size_t length = strlen(key);
    char number[16];
    snprintf(number, sizeof(number), "%u", value);
    while (at < end) {
        const char *hit = find_bytes(at, (size_t)(end - at), key, length);
        const char *digits = hit ? hit + length : NULL, *after = digits;
        if (!hit) return pc5_buf_put(out, at, (size_t)(end - at));
        while (after < end && *after >= '0' && *after <= '9') after++;
        if (pc5_buf_put(out, at, (size_t)(digits - at)) || (after > digits && pc5_buf_puts(out, number))) return -1;
        at = after;
    }
    return 0;
}

static int write_changed(Pc5ReskatePrep *prep, const char *path, const Pc5Buf *old, const Pc5Buf *now)
{
    if (old->len == now->len && !memcmp(old->data, now->data, old->len)) return 0;
    if (pc5_write_file(path, now->data, now->len)) return stop_errno(prep, "the game's memory settings");
    prep->changed++;
    return 0;
}

/* The two memory settings in the game's own scripts, as release/install.py writes them. A
 * game without these scripts starts as it is. */
static int memory_settings(Pc5ReskatePrep *prep)
{
    static const struct { const char *key; unsigned value; } pools[] = {
        { "MeshStreaming.PoolSize ", MESH_KB }, { "MeshStreaming.PoolHeadroomSize ", MESH_HEAD_KB },
        { "TextureStreaming.PoolSize ", TEXTURE_KB },
    };
    static const char line[] = "\tReplay.RamDisk true // no writing the replay buffer to disk on windows";
    char path[PC5_PATH];
    Pc5Buf old = { 0 }, now = { 0 };
    int status = 0;

    if (!pc5_format(path, sizeof(path), "%s/scripts/Game/Licensee/DefaultSettings/Platform/Win32.lua", prep->game) &&
        !pc5_read_file(path, &old, 4u << 20) && old.len) {
        const char *text = (const char *)old.data, *end = text + old.len;
        const char *nl = find_bytes(text, old.len, "\r\n", 2) ? "\r\n" : "\n";
        const char *hit = find_bytes(text, old.len, line, sizeof(line) - 1), *after = hit ? hit + sizeof(line) - 1 : NULL;
        if (hit && (size_t)(end - after) >= strlen(nl) && !memcmp(after, nl, strlen(nl)) &&
            !find_bytes(after, (size_t)(end - after), line, sizeof(line) - 1) &&
            !find_bytes(text, old.len, "Replay.BufferSizeInMB", 21)) {
            char added[200];
            after += strlen(nl);
            snprintf(added, sizeof(added), "\t// Port: smaller replay memory (the game's own is 800 MB)%s\tReplay.BufferSizeInMB %d%s",
                     nl, REPLAY_MB, nl);
            if (pc5_buf_put(&now, text, (size_t)(after - text)) || pc5_buf_puts(&now, added) ||
                pc5_buf_put(&now, after, (size_t)(end - after)))
                status = stop(prep, "ReSkate 5 ran out of memory.");
            else status = write_changed(prep, path, &old, &now);
        }
    }
    pc5_buf_free(&old);
    pc5_buf_free(&now);
    if (!status && !pc5_format(path, sizeof(path), "%s/scripts/Game/Licensee/QualitySettings/GraphicsPC.lua", prep->game) &&
        !pc5_read_file(path, &old, 4u << 20) && old.len) {
        Pc5Buf from = { 0 };
        if (pc5_buf_put(&from, old.data, old.len)) status = -1;
        for (size_t i = 0; i < sizeof(pools) / sizeof(pools[0]) && !status; i++) {
            pc5_buf_free(&now);
            if ((status = set_numbers(&from, pools[i].key, pools[i].value, &now))) break;
            pc5_buf_free(&from);
            from = now;
            now = (Pc5Buf){ 0 };
        }
        if (status) stop(prep, "ReSkate 5 ran out of memory.");
        else status = write_changed(prep, path, &old, &from);
        pc5_buf_free(&from);
    }
    pc5_buf_free(&old);
    pc5_buf_free(&now);
    return status;
}

/* 1 when text has the line "<key> = <anything>" that isn't a comment. */
static int has_key(const char *text, const char *key)
{
    size_t length = strlen(key);
    for (const char *line = text; line; line = strchr(line, '\n')) {
        line += *line == '\n';
        const char *at = line + strspn(line, " \t");
        if (!strncmp(at, key, length) && at[length + strspn(at + length, " \t")] == '=') return 1;
    }
    return 0;
}

int pc5_reskate_cover(const char *root)
{
    char path[PC5_PATH];
    Pc5Buf text = { 0 };
    int on = 1;
    if (pc5_format(path, sizeof(path), "%s/prefixes/" PC5_RESKATE_ID "/drive_c/Games/" FOLDER "/reskate-loader.txt", root)) return 1;
    if (!pc5_read_file(path, &text, 1 << 20) && !pc5_buf_terminate(&text))
        for (const char *line = (const char *)text.data; line; line = strchr(line, '\n')) {
            line += *line == '\n';
            line += strspn(line, " \t");
            if (!strncmp(line, "RESKATE_LOADER_COVER=", 21)) on = line[21] != '0';
        }
    pc5_buf_free(&text);
    return on;
}

/* The app's settings for the game: the tested file when there is none. One that is there is
 * the player's: the two this port needs are added once, when it doesn't name them. */
static int settings(Pc5ReskatePrep *prep, int first)
{
    static const char *const needs[][2] = { { "video_memory", "5gb" }, { "resolution", "1440p" } };
    char path[PC5_PATH], line[64];
    Pc5Buf text = { 0 };
    int status = 0, added = 0;
    if (pc5_join(path, sizeof(path), prep->prefix, "pc5/controls.txt")) return 0;
    if (!pc5_exists(path)) return place(prep, "controls.txt", path, 0);
    if (!first || pc5_read_file(path, &text, 1u << 20) || pc5_buf_terminate(&text)) goto out;
    for (int i = 0; i < 2; i++) {
        if (has_key((const char *)text.data, needs[i][0])) continue;
        snprintf(line, sizeof(line), "%s%s = %s\n", text.len && text.data[text.len - 1] != '\n' ? "\n" : "", needs[i][0], needs[i][1]);
        if (pc5_buf_puts(&text, line) || pc5_buf_terminate(&text)) { status = stop(prep, "ReSkate 5 ran out of memory."); goto out; }
        added = 1;
    }
    if (added) {
        if (pc5_write_file(path, text.data, text.len)) status = stop_errno(prep, "its settings");
        else prep->changed++;
    }
out:
    pc5_buf_free(&text);
    return status;
}

#include "pc5_reskate_cache.h"
#include "pc5_reskate_size.h"

static int port_files(Pc5ReskatePrep *prep)
{
    char path[PC5_PATH];
    int first, memory, status;

    if (pc5_join(path, sizeof(path), prep->prefix, "pc5") || pc5_mkdirs(path) ||
        pc5_join(path, sizeof(path), prep->prefix, SWITCHES))
        return stop_errno(prep, "its settings folder");
    first = !pc5_exists(path);
    memory = first || !switched_off(prep, "memory_settings = off");
    if ((status = settings(prep, first))) return status;
    if (first && (status = place(prep, "reskate5.txt", path, 0))) return status;
    if (pc5_join(path, sizeof(path), prep->game, LOADER)) return stop(prep, "ReSkate 5's folder path is too long.");
    if ((status = place(prep, LOADER, path, 1))) return status;
    if (pc5_join(path, sizeof(path), prep->game, "reskate-loader.txt") || (status = place(prep, "reskate-loader.txt", path, 0)))
        return status ? status : stop(prep, "ReSkate 5's folder path is too long.");
    if (pc5_join(path, sizeof(path), prep->game, "launch.txt") || (status = place(prep, "launch.txt", path, 0)))
        return status ? status : stop(prep, "ReSkate 5's folder path is too long.");
    /* Skate.exe looks for this file: without it the city draws and stays on "Loading...". It comes with the game. */
    if (pc5_join(path, sizeof(path), prep->game, "steam.txt")) return stop(prep, "ReSkate 5's folder path is too long.");
    if (!pc5_exists(path) && pc5_write_file(path, "steam.txt\r\n", 11)) return stop_errno(prep, "steam.txt");
    menu_size(prep);
    return memory ? memory_settings(prep) : 0;
}

/* PC5's notes on the game and its profile, which PC5's own Install writes. */
static int notes(Pc5ReskatePrep *prep)
{
    char path[PC5_PATH], text[2048], error[PC5_ERROR] = "";
    Pc5Info info;
    if (pc5_info_read(prep->root, PC5_RESKATE_ID, &info)) {
        memset(&info, 0, sizeof(info));
        pc5_copy(info.title, sizeof(info.title), "ReSkate");
        pc5_copy(info.folder, sizeof(info.folder), FOLDER);
        pc5_copy(info.exe, sizeof(info.exe), "Skate.exe");
        pc5_copy(info.cover, sizeof(info.cover), "icon");
        info.bits = 64;
        info.api = PC5_API_D3D12;
        if (pc5_info_text(&info, text, sizeof(text)) || pc5_join(path, sizeof(path), prep->prefix, "pc5/info.txt") ||
            pc5_write_file(path, text, strlen(text)))
            return stop_errno(prep, "its notes");
        prep->changed++;
    }
    if (pc5_format(path, sizeof(path), "%s/profiles", prep->root) || pc5_mkdirs(path)) return stop_errno(prep, "its profile");
    if (pc5_format(path, sizeof(path), "%s/profiles/" PC5_RESKATE_ID ".profile", prep->root)) return stop_errno(prep, "its profile");
    if (!pc5_is_file(path)) {
#ifdef RESKATE_LEAN
        if (pc5_reskate_profile_usual(prep->root, error, sizeof(error))) return stop(prep, error);
#else
        if (pc5_profile_refresh(prep->root, PC5_RESKATE_ID, error, sizeof(error))) return stop(prep, error);
#endif
        prep->changed++;
    }
    return 0;
}

int pc5_reskate_step(Pc5ReskatePrep *prep, int budget_ms)
{
    uint64_t until = pc5_now_ms() + (uint64_t)(budget_ms > 0 ? budget_ms : 1);
    char path[PC5_PATH];
    const char *missing;
    int step, count;

    if (prep->error[0]) return -1;
    while (prep->stage != READY) {
        switch (prep->stage) {
        case UPLOAD: {
            /* Added through PC5 under another folder name: that folder is the game's. */
            char added[PC5_PATH];
            if (!pc5_game_folder(prep->root, PC5_RESKATE_ID, added, sizeof(added)) && holds_game(added)) {
                pc5_copy(prep->game, sizeof(prep->game), added);
            } else {
                finish_move(prep);
                if (upload_folder(prep)) return -1;
            }
            if (pc5_join(path, sizeof(path), prep->prefix, "system.reg")) return stop(prep, "ReSkate 5's folder path is too long.");
            prep->stage = pc5_is_file(path) ? GAME : WINDOWS_LIST;
            break;
        }
        case WINDOWS_LIST:
            if (windows_list(prep)) return -1;
            prep->stage = WINDOWS;
            break;
        case WINDOWS:
            if ((step = windows_step(prep, until)) < 0) return -1;
            if (!step) return 0;
            prep->stage = GAME;
            break;
        case GAME:
            if (!holds_game(prep->game))
                return stop(prep, "Your ReSkate game isn't on the console yet. Copy everything inside your ReSkate folder "
                                  "(the one with Skate.exe) to /data/prospero-win/prefixes/reskate/drive_c/Games/ReSkate, "
                                  "then start ReSkate 5 again.");
            if (pc5_join(path, sizeof(path), prep->game, "Data") || !pc5_is_dir(path))
                return stop(prep, "Your ReSkate folder isn't all there: its Data folder is missing. Copy it again, wait for "
                                  "the copy to finish, then start ReSkate 5 again.");
            if (right_game(prep)) return -1;
            if (!switched_off(prep, "check_game_files = off") && (missing = not_whole(prep->game, &count)))
                return stop_not_whole(prep, missing, count);
            if (update_mod(prep)) return -1;
            prep->stage = CACHE;
            break;
        case CACHE:
            if (!switched_off(prep, "fetch_game_cache = off") && content_cache(prep)) return -1;
            prep->stage = PORT_FILES;
            break;
        case PORT_FILES:
            if (port_files(prep)) return -1;
            prep->stage = NOTES;
            break;
        default:
            if (notes(prep)) return -1;
            prep->stage = READY;
            break;
        }
        if (prep->stage != READY && pc5_now_ms() >= until) return 0;
    }
    return 1;
}
