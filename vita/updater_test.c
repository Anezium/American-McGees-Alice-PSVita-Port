#include "updater/update.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int moves, fail_at, released, percent, flushes;
static const char *mode;

static void vector(const char *text, int count, const char *want) {
    Sha256 sha;
    char actual[65];
    up_sha_init(&sha);
    while (count--) up_sha_add(&sha, text, strlen(text));
    up_sha_hex(&sha, actual);
    assert(!strcmp(actual, want));
}

static void units(void) {
    assert(up_version("02.00") == 200 && up_version("v2.0") == 200);
    assert(up_version("v2.0.1") == 201 && up_version("v2.01") == 201);
    assert(up_version("v2.1-beta") == 210 && up_version("v1.9") == 190);
    assert(up_version("02.01") == 201 && up_version("v2.1") == 210);
    const char *bad[] = {"", "v2", "v.1", "v2.00.1", "v2.1.12", "v2.1-", "v2.0/evil", "v2.01-rc"};
    for (unsigned i = 0; i < sizeof bad/sizeof *bad; ++i) assert(!up_version(bad[i]));
    assert(up_allowed(UP_FEED) && up_allowed("https://github.com/download"));
    assert(up_allowed("https://objects.githubusercontent.com/a?t=1"));
    assert(up_allowed("https://release-assets.githubusercontent.com/a"));
    assert(up_allowed("https://github-releases.githubusercontent.com/a"));
    const char *urls[] = {"http://github.com/a", "https://evil.org/a", "https://a@github.com/a",
        "https://github.com@evil.org/a", "https://github.com.evil/a", "https://github.com:80/",
        "https://github.com\\@evil.org/", "https://github.com/a\r\n", "https://github.com?x=/a"};
    for (unsigned i = 0; i < sizeof urls/sizeof *urls; ++i) assert(!up_allowed(urls[i]));
    vector("", 1, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    vector("abc", 1, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    vector("a", 1000000, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    char hash[65];
#define LINE "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef  " UP_ASSET "\r\n"
    assert(up_checksum(LINE, strlen(LINE), hash) && !strncmp(hash, LINE, 64));
    assert(!up_checksum(LINE LINE, strlen(LINE LINE), hash));
    assert(!up_checksum(LINE, 69, hash));
    puts("PASS: versions, redirect allowlist, SHA-256 vectors, checksum manifest");
}

static int fetch(const Release *r, const char *dst) {
    (void)r;
    FILE *f = fopen(UP_ASSET, "rb"), *out = fopen(dst, "wb");
    assert(f && out);
    char buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f))) assert(fwrite(buf, 1, n, out) == n);
    assert(!fclose(f) && !fclose(out));
    return strcmp(mode, "offline") != 0;
}

static int release(void) { return released = strcmp(mode, "busy") != 0; }

static int move_file(const char *src, const char *dst) {
    assert(released);
    if (++moves == fail_at || (!strcmp(mode, "recover") && moves == fail_at+1)) return -1;
    return rename(src, dst);
}

static int flush(void) {
    if (++flushes == 2) {
        if (!strcmp(mode, "flush")) return 0;
        if (!strcmp(mode, "corrupt")) {
            FILE *f = fopen("app/ALICE1001/eboot.bin", "r+b");
            assert(f && fputc('!', f) != EOF && !fclose(f));
        }
    }
    return 1;
}

static void progress(int n) { assert(n >= percent && n <= 100); percent = n; }

int main(int argc, char **argv) {
    if (argc == 1) { units(); return 0; }
    assert(argc == 4);
    mode = argv[1];
    fail_at = atoi(argv[3]);
    char json[UP_MAX_FEED+1];
    FILE *feed = fopen("feed", "rb");
    assert(feed);
    size_t size = fread(json, 1, sizeof json, feed);
    fclose(feed);
    Release r;
    int expected = atoi(argv[2]);
    assert(up_select(json, size, 200, &r) == !!expected);
    assert(r.version == expected);
    if (!strcmp(mode, "feed")) {
        printf("%s", r.notes);
        return 0;
    }
    if (!*r.hash) {
        FILE *sums = fopen(UP_SUMS, "rb");
        assert(sums);
        size = fread(json, 1, sizeof json, sums);
        fclose(sums);
        assert(up_checksum(json, size, r.hash));
    }
    const Install fs = {"app/ALICE1001", "data/Alice1/updater_tmp", "data/Alice1/updater_bak",
                        fetch, release, move_file, flush, progress};
    int result = up_install(&fs, &r, 200);
    if (!strcmp(mode, "success")) assert(result == UP_OK && moves == 16 && percent == 100);
    else if (!strcmp(mode, "recover")) assert(result == UP_RECOVER);
    else {
        assert(result == UP_FAILED);
        if (!strcmp(mode, "hash")) assert(!percent);
        if (fail_at) assert(moves >= fail_at && released);
        else if (!strcmp(mode, "flush") || !strcmp(mode, "corrupt")) assert(moves == 32);
        else assert(!released && !moves);
    }
    return 0;
}
