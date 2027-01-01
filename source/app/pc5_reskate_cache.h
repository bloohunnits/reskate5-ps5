/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ReSkate 5: ReSkate's game content cache (item names, clothes, challenges). Without it the city loads
 * and no skater ever comes: seen on the PS5 2027-01-01 with a game folder alone. ReSkate's launcher, which
 * this port does without, downloads it once into the user's own folder on the computer, so a copied game
 * folder doesn't bring it. Here it is fetched as the launcher does (Engine/Vfs/content_cache_install.cpp,
 * supported_build.h): the same address, size and SHA-256, into reskate-appdata/cache/<build> in the game
 * folder, from where the loader puts it in the game's Windows. Only when it isn't there. The marker is
 * written last, so a fetch cut off is done again. Included by pc5_reskate.c only. */
#ifndef PC5_RESKATE_CACHE_H
#define PC5_RESKATE_CACHE_H
#include "pc5_net.h"
#include "pc5_upgrade.h"
#include "pc5_zip.h"

#define CACHE_BUILD "25414733"
#define CACHE_MARKER ".reskate-pack"
#define CACHE_MAX (64u << 20)
static const char *cache_url = "https://github.com/Dingo-Shenanigans/ReSkateCache/releases/download/" CACHE_BUILD "/" CACHE_BUILD ".zip";
static const char *cache_sha = "01867746b29301eead35a473ae523f8c84aa43784c244fcfafe0057a113045f4";

int stbi_zlib_decode_noheader_buffer(char *obuffer, int olen, const char *ibuffer, int ilen);

#ifdef PC5_RESKATE_HOST   /* the Mac test: the zip and its SHA-256 come from the test, nothing from the network */
static int cache_get(const char *app, Pc5Buf *zip)
{
    const char *file = getenv("RESKATE_TEST_ZIP"), *sha = getenv("RESKATE_TEST_SHA");
    (void)app; (void)cache_url;
    if (sha) cache_sha = sha;
    return !file || pc5_read_file(file, zip, CACHE_MAX) ? -1 : 0;
}
#else
void pc5_net_ps5_init(const char *app, void (*log)(const char *line));
static int cache_get(const char *app, Pc5Buf *zip)
{
    int status = 0;
    pc5_net_ps5_init(app, NULL);
    for (int i = 0; i < 2; i++) {
        zip->len = 0;
        if (!pc5_net_get(NULL, cache_url, zip, CACHE_MAX, &status) && status == 200) return 0;
    }
    return -1;
}
#endif

static uint32_t cache_u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t cache_u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }

/* A plain file name, as the launcher asks for. */
static int cache_name(const uint8_t *name, size_t size)
{
    if (!size || size > 64 || name[0] == '.') return 0;
    for (size_t i = 0; i < size; i++) {
        uint8_t c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) return 0;
    }
    return 1;
}

/* The zip's files written to folder: 0, -1 a file can't be written (errno), -2 not a zip this reads. */
static int cache_unpack(const Pc5Buf *zip, const char *folder)
{
    const uint8_t *z = zip->data;
    size_t n = zip->len, end, at, count;
    if (n < 22) return -2;
    for (end = n - 22; cache_u32(z + end) != 0x06054b50u; end--) if (!end || n - end > 65557) return -2;
    count = cache_u16(z + end + 10);
    at = cache_u32(z + end + 16);
    if (!count || count > 4096) return -2;
    while (count--) {
        char name[65], path[PC5_PATH];
        uint8_t *out = NULL;
        const uint8_t *from;
        if (at > n || n - at < 46 || cache_u32(z + at) != 0x02014b50u) return -2;
        size_t method = cache_u16(z + at + 10), packed = cache_u32(z + at + 20), size = cache_u32(z + at + 24);
        size_t length = cache_u16(z + at + 28), local = cache_u32(z + at + 42), crc = cache_u32(z + at + 16);
        if (n - at - 46 < length || !cache_name(z + at + 46, length) || (cache_u16(z + at + 8) & 1) || size > CACHE_MAX ||
            local > n || n - local < 30 || cache_u32(z + local) != 0x04034b50u) return -2;
        memcpy(name, z + at + 46, length); name[length] = 0;
        at += 46 + length + cache_u16(z + at + 30) + cache_u16(z + at + 32);
        local += 30 + cache_u16(z + local + 26) + cache_u16(z + local + 28);
        if (local > n || n - local < packed) return -2;
        from = z + local;
        if (method == 8) {
            if (!(out = pc5_alloc(size + 1))) return -2;
            if (size && stbi_zlib_decode_noheader_buffer((char *)out, (int)size, (const char *)from, (int)packed) != (int)size) { pc5_free(out); return -2; }
            from = out;
        } else if (method || packed != size) return -2;
        int bad = pc5_crc32(from, size) != crc ? -2 : pc5_join(path, sizeof(path), folder, name) ? -2 : pc5_write_file(path, from, size) ? -1 : 0;
        int kept = errno;
        pc5_free(out);
        errno = kept;
        if (bad) return bad;
    }
    return 0;
}

/* 1 when folder holds the whole cache: its marker says which one. */
static int cache_there(const char *folder)
{
    char path[PC5_PATH];
    Pc5Buf text = { 0 };
    int there = !pc5_join(path, sizeof(path), folder, CACHE_MARKER) && !pc5_read_file(path, &text, 4096) && !pc5_buf_terminate(&text) &&
                !strncmp((const char *)text.data, cache_sha, 64);
    pc5_buf_free(&text);
    return there;
}

static int content_cache(Pc5ReskatePrep *prep)
{
    char folder[PC5_PATH], users[PC5_PATH], path[PC5_PATH], hex[65];
    uint8_t digest[32];
    Pc5Sha256 sha;
    Pc5Buf zip = { 0 };
    struct dirent *entry;
    DIR *d;
    int bad, there = 0;

#ifdef PC5_RESKATE_HOST
    if (getenv("RESKATE_TEST_SHA")) cache_sha = getenv("RESKATE_TEST_SHA");
#endif
    if (pc5_join(folder, sizeof(folder), prep->game, "reskate-appdata/cache/" CACHE_BUILD) ||
        pc5_join(users, sizeof(users), prep->prefix, "drive_c/users")) return stop(prep, "ReSkate 5's folder path is too long.");
    if (cache_there(folder)) return 0;
    if ((d = opendir(users))) {
        while (!there && (entry = readdir(d)))
            there = entry->d_name[0] != '.' && !pc5_format(path, sizeof(path), "%s/%s/AppData/Local/ReSkate/cache/" CACHE_BUILD, users, entry->d_name) && cache_there(path);
        closedir(d);
    }
    if (there) return 0;
    if (cache_get(prep->app, &zip)) {
        pc5_buf_free(&zip);
        return stop(prep, "ReSkate needs one small download (9 MB, clothes and challenges) the first time. Connect the PS5 to the internet, "
                          "then start ReSkate 5 again. The README says how to copy it from a PC instead.");
    }
    pc5_sha256_init(&sha);
    pc5_sha256_update(&sha, zip.data, zip.len);
    pc5_sha256_final(&sha, digest);
    for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    bad = strcmp(hex, cache_sha) ? -2 : pc5_mkdirs(folder) ? -1 : cache_unpack(&zip, folder);
    pc5_buf_free(&zip);
    if (!bad && (pc5_join(path, sizeof(path), folder, CACHE_MARKER) || pc5_write_file(path, cache_sha, 64))) bad = -1;
    if (bad == -1) return stop_errno(prep, "ReSkate's clothes and challenges");
    if (bad) return stop(prep, "ReSkate's small download (clothes and challenges) arrived damaged. Start ReSkate 5 again to fetch it again.");
    prep->changed++;
    return 0;
}
#endif
