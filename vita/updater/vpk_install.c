#include "update.h"
#include "archive.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

enum { LICENSE, ICON, BACKGROUND, STARTUP, TEMPLATE, UI, SFO, SELF, COUNT };
static const char *const names[COUNT] = {
    "COPYING.txt", "sce_sys/icon0.png", "sce_sys/livearea/contents/bg.png",
    "sce_sys/livearea/contents/startup.png", "sce_sys/livearea/contents/template.xml",
    "base/pak9_vita_ui.pk3", "sce_sys/param.sfo", "eboot.bin"
};

typedef struct {
    char app[256], stage[256], backup[256], hash[65];
    size_t length;
    int saved, placed;
} Entry;

static int valid_sfo(FILE *f, int version) {
    unsigned char b[16384];
    size_t n = fread(b, 1, sizeof b, f);
    if (n < 20 || n == sizeof b || ferror(f) || memcmp(b, "\0PSF\1\1\0\0", 8)) return 0;
    unsigned keys = le32(b+8), data = le32(b+12), count = le32(b+16);
    if (count > (n-20)/16 || 20+16*count > keys || keys > data || data > n) return 0;
    char expected[16];
    snprintf(expected, sizeof expected, "%02d.%02d", version/100, version%100);
    unsigned found = 0;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned char *p = b+20+16*i;
        unsigned k = le16(p), fmt = le16(p+2), len = le32(p+4), cap = le32(p+8), off = le32(p+12);
        if (k >= data-keys || len > cap || off > n-data || cap > n-data-off) return 0;
        const char *name = (const char *)b+keys+k;
        if (!memchr(name, 0, data-keys-k)) return 0;
        const unsigned char *value = b+data+off;
        if (!strcmp(name, "ATTRIBUTE2")) {
            if ((found & 4) || fmt != 0x404 || len != 4 || le32(value) != 12) return 0;
            found |= 4;
        } else {
            int id = !strcmp(name, "TITLE_ID");
            if (!id && strcmp(name, "APP_VER")) continue;
            const char *s = id ? "ALICE1001" : expected;
            unsigned bit = id ? 1 : 2;
            if ((found & bit) || fmt != 0x204 || len != strlen(s)+1 || memcmp(s, value, len)) return 0;
            found |= bit;
        }
    }
    return found == 7;
}

static unsigned be32(const unsigned char *p) {
    return (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

static int valid_png(FILE *f, int index) {
    static const unsigned width[] = {0, 128, 840, 350}, height[] = {0, 128, 500, 166};
    unsigned char b[4096], header[8];
    if (fread(b, 1, 8, f) != 8 || memcmp(b, "\x89PNG\r\n\x1a\n", 8)) return 0;
    int ihdr = 0, pixels = 0;
    while (fread(header, 1, 8, f) == 8) {
        unsigned n = be32(header);
        if (!ihdr && (n != 13 || memcmp(header+4, "IHDR", 4))) return 0;
        if (n && !memcmp(header+4, "IDAT", 4)) pixels = 1;
        int end = !memcmp(header+4, "IEND", 4);
        if (end && n) return 0;
        uLong crc = crc32(0, header+4, 4);
        while (n) {
            unsigned part = n < sizeof b ? n : sizeof b;
            if (fread(b, 1, part, f) != part) return 0;
            if (!ihdr && (be32(b) != width[index] || be32(b+4) != height[index])) return 0;
            crc = crc32(crc, b, part);
            n -= part;
        }
        ihdr = 1;
        if (fread(b, 1, 4, f) != 4 || be32(b) != crc) return 0;
        if (end) return pixels && fgetc(f) == EOF && !ferror(f);
    }
    return 0;
}

static int valid_ui(FILE *f) {
    static const char *const required[] = {
        "INT/controls2.urc", "FRA/controls2.urc", "DEU/controls2.urc",
        "ESN/controls2.urc", "scripts/vita_ui.shader"
    };
    Member items[128];
    int count = up_directory(f, items, 128);
    unsigned found = 0;
    for (int i = 0; i < count; ++i) {
        if (!up_extract(f, &items[i], NULL, NULL)) return 0;
        for (unsigned k = 0; k < sizeof required/sizeof *required; ++k)
            if (!strcmp(items[i].name, required[k])) ++found;
    }
    return found == sizeof required/sizeof *required;
}

static int valid_file(const char *path, int index, int version) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char text[8192];
    int ok = 0;
    switch (index) {
    case LICENSE: ok = fgetc(f) != EOF; break;
    case SELF: ok = fread(text, 1, 4, f) == 4 && !memcmp(text, "SCE\0", 4); break;
    case SFO: ok = valid_sfo(f, version); break;
    case UI: ok = valid_ui(f); break;
    case TEMPLATE: {
        size_t n = fread(text, 1, sizeof text, f);
        if (n < sizeof text && !memchr(text, 0, n)) {
            text[n] = 0;
            ok = strstr(text, "<livearea ") && strstr(text, "</livearea>") &&
                 strstr(text, "bg.png") && strstr(text, "startup.png") && strstr(text, "psla:eboot");
        }
        break;
    }
    default: ok = valid_png(f, index);
    }
    int error = ferror(f);
    return !fclose(f) && !error && ok;
}

static int matches(const Entry *e, const char *path) {
    char hash[65];
    return up_hash_file(path, e->length, hash) && !strcmp(hash, e->hash);
}

static int stage(FILE *f, Entry *files, int version, const Install *fs) {
    Member items[COUNT];
    if (up_directory(f, items, COUNT) != COUNT) return 0;
    for (int i = 0; i < COUNT; ++i) {
        int k = 0;
        while (k < COUNT && strcmp(items[k].name, names[i])) ++k;
        if (k == COUNT) return 0;
        Entry *e = files+i;
        e->length = items[k].length;
        FILE *out = fopen(e->stage, "wb");
        if (!out) return 0;
        int ok = up_extract(f, items+k, out, e->hash);
        if (fclose(out) || !ok || !matches(e, e->stage) || !valid_file(e->stage, i, version)) return 0;
        fs->progress(74 + (i+1)*20/COUNT);
    }
    return 1;
}

// Same-volume renames preserve the originals until all installed bytes
// have been read back. Never erase a backup that could not be restored.
static int swap(const Install *fs, Entry *files) {
    if (!fs->flush() || !fs->release_mount()) return UP_FAILED;
    fs->progress(96);
    for (int i = 0; i < COUNT; ++i) {
        Entry *e = files+i;
        if (fs->move(e->app, e->backup)) goto undo;
        e->saved = 1;
        if (fs->move(e->stage, e->app)) goto undo;
        e->placed = 1;
    }
    if (!fs->flush()) goto undo;
    for (int i = 0; i < COUNT; ++i)
        if (!matches(files+i, files[i].app)) goto undo;
    return UP_OK;

undo:;
    int restored = 1;
    for (int i = COUNT-1; i >= 0; --i) {
        Entry *e = files+i;
        if (e->placed && fs->move(e->app, e->stage) && unlink(e->app)) restored = 0;
        if (e->saved && fs->move(e->backup, e->app)) restored = 0;
    }
    return fs->flush() && restored ? UP_FAILED : UP_RECOVER;
}

int up_install(const Install *fs, const Release *r, int current) {
    Entry files[COUNT] = {0};
    char archive[256], actual[65];
    if (current <= 0 || r->version <= current || up_version(r->tag) != r->version ||
        !r->bytes || r->bytes > UP_MAX_VPK || strlen(r->hash) != 64 ||
        strlen(fs->tmp) > 200 || strlen(fs->bak) > 200 || strlen(fs->app) > 200) return UP_FAILED;
    snprintf(archive, sizeof archive, "%s/update.vpk", fs->tmp);
    for (int i = 0; i < COUNT; ++i) {
        Entry *e = files+i;
        snprintf(e->app, sizeof e->app, "%s/%s", fs->app, names[i]);
        snprintf(e->stage, sizeof e->stage, "%s/%d", fs->tmp, i);
        snprintf(e->backup, sizeof e->backup, "%s/%d", fs->bak, i);
        struct stat st;
#ifdef __vita__
        if (stat(e->app, &st) || !S_ISREG(st.st_mode)) return UP_FAILED;
#else
        if (lstat(e->app, &st) || !S_ISREG(st.st_mode)) return UP_FAILED;
#endif
    }
    if (!valid_file(files[SFO].app, SFO, current) || mkdir(fs->tmp, 0777)) return UP_FAILED;
    if (mkdir(fs->bak, 0777)) {
        rmdir(fs->tmp);
        return UP_FAILED;
    }
    int result = UP_FAILED;
    if (fs->fetch(r, archive) && up_hash_file(archive, r->bytes, actual) && !strcmp(actual, r->hash)) {
        fs->progress(74);
        FILE *f = fopen(archive, "rb");
        if (f) {
            int ok = stage(f, files, r->version, fs);
            if (!fclose(f) && ok && !matches(&files[SELF], files[SELF].app))
                result = swap(fs, files);
        }
    }
    if (result == UP_RECOVER) return result;
    unlink(archive);
    for (int i = 0; i < COUNT; ++i) {
        unlink(files[i].stage);
        if (result == UP_OK) unlink(files[i].backup);
    }
    int clean = rmdir(fs->tmp) == 0;
    if (rmdir(fs->bak)) clean = 0;
    if (result == UP_OK) {
        fs->progress(100);
        if (!clean) return UP_CLEANUP;
    }
    return result;
}
