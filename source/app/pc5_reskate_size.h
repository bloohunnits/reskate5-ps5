/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The output resolution picked in ReSkate's menu, part of pc5_reskate.c. The app's menu page is a
 * ReSkate plugin (Mods/ReSkate5_Screen), which keeps the player's pick as "resolution" in its own
 * storage.json. Each start takes a pick over into controls.txt once, then writes back what it
 * starts with as "using". So a pick wins over an older controls.txt, and a controls.txt edited by
 * hand later wins over the pick. Nothing here can keep the game from starting. */
#define MENU "Mods/ReSkate5_Screen"
#define MENU_STORE "drive_c/users/prospero/AppData/Local/ReSkate/Plugins/ReSkate5_Screen"

static int known_size(const char *value)
{
    static const char *const sizes[] = { "1080p", "1440p", "2160p", "3440x1440", "2560x1080" };
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) if (!strcmp(value, sizes[i])) return 1;
    return 0;
}

/* "key":"value" of the small flat file; value is empty when it isn't there or is no known size. */
static void stored_size(const char *text, const char *key, char *value, size_t size)
{
    char name[32];
    const char *at;
    size_t n = 0;
    snprintf(name, sizeof(name), "\"%s\"", key);
    value[0] = 0;
    if (!(at = strstr(text, name))) return;
    at += strlen(name);
    at += strspn(at, " \t\r\n");
    if (*at++ != ':') return;
    at += strspn(at, " \t\r\n");
    if (*at++ != '"') return;
    while (at[n] && at[n] != '"' && n + 1 < size) { value[n] = at[n]; n++; }
    value[n] = 0;
    if (at[n] != '"' || !known_size(value)) value[0] = 0;
}

/* The value of controls.txt's last resolution line, as pc5_controls_load reads it; where it is, too. */
static void controls_size(const char *text, char *value, size_t size, size_t *from, size_t *to)
{
    value[0] = 0;
    *from = *to = 0;
    for (const char *line = text; line; line = strchr(line, '\n')) {
        line += *line == '\n';
        const char *at = line + strspn(line, " \t");
        char found[16];
        size_t n;
        if (strncmp(at, "resolution", 10)) continue;
        at += 10; at += strspn(at, " \t");
        if (*at++ != '=') continue;
        at += strspn(at, " \t");
        n = strcspn(at, " \t\r\n");
        if (!n || n >= sizeof(found)) continue;
        memcpy(found, at, n); found[n] = 0;
        if (!known_size(found)) continue;
        pc5_copy(value, size, found);
        *from = (size_t)(at - text); *to = *from + n;
    }
}

static void menu_files(Pc5ReskatePrep *prep)
{
    static const char *const files[] = { "manifest.json", "reskate-plugin.json", "plugin/main.lua" };
    char path[PC5_PATH], name[64];
    if (pc5_join(path, sizeof(path), prep->game, MENU "/plugin") || pc5_mkdirs(path)) return;
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        Pc5Buf ours = { 0 }, theirs = { 0 };
        char from[PC5_PATH];
        snprintf(name, sizeof(name), MENU "/%s", files[i]);
        if (!pc5_format(from, sizeof(from), "%s/pc5/reskate/menu/%s", prep->app, files[i]) && !pc5_join(path, sizeof(path), prep->game, name) &&
            !pc5_read_file(from, &ours, 1u << 20) &&
            (pc5_read_file(path, &theirs, 1u << 20) || theirs.len != ours.len || memcmp(theirs.data, ours.data, ours.len)) &&
            !pc5_write_file(path, ours.data, ours.len))
            prep->changed++;
        pc5_buf_free(&ours);
        pc5_buf_free(&theirs);
    }
}

static void menu_size(Pc5ReskatePrep *prep)
{
    char controls[PC5_PATH], store[PC5_PATH], now[16], pick[16] = "", used[16] = "", text[96];
    Pc5Buf settings = { 0 }, kept = { 0 }, out = { 0 };
    size_t from, to;

    if (switched_off(prep, "resolution_menu = off")) return;
    menu_files(prep);
    if (pc5_join(controls, sizeof(controls), prep->prefix, "pc5/controls.txt") || pc5_join(store, sizeof(store), prep->prefix, MENU_STORE) ||
        pc5_read_file(controls, &settings, 1u << 20) || pc5_buf_terminate(&settings)) goto out;
    controls_size((const char *)settings.data, now, sizeof(now), &from, &to);
    if (!now[0]) goto out;
    if (pc5_mkdirs(store) || pc5_join(store, sizeof(store), prep->prefix, MENU_STORE "/storage.json")) goto out;
    if (!pc5_read_file(store, &kept, 65536) && !pc5_buf_terminate(&kept)) {
        stored_size((const char *)kept.data, "resolution", pick, sizeof(pick));
        stored_size((const char *)kept.data, "using", used, sizeof(used));
    }
    if (pick[0] && strcmp(pick, used) && strcmp(pick, now)) {
        size_t length = strlen((const char *)settings.data);
        if (!pc5_buf_put(&out, settings.data, from) && !pc5_buf_puts(&out, pick) &&
            !pc5_buf_put(&out, (const char *)settings.data + to, length - to) && !pc5_write_file(controls, out.data, out.len)) {
            pc5_copy(now, sizeof(now), pick);
            prep->changed++;
        } else goto out;   /* the pick stays for the next start */
    }
    snprintf(text, sizeof(text), "{\"resolution\":\"%s\",\"using\":\"%s\"}", now, now);
    if ((!kept.data || strcmp((const char *)kept.data, text)) && !pc5_write_file(store, text, strlen(text))) prep->changed++;
out:
    pc5_buf_free(&settings);
    pc5_buf_free(&kept);
    pc5_buf_free(&out);
}
