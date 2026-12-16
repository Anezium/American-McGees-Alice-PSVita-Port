#pragma once
#include <stddef.h>
#include <stdint.h>

#define UP_REPO "Anezium/American-McGees-Alice-PSVita-Port"
#define UP_FEED "https://api.github.com/repos/" UP_REPO "/releases?per_page=10"
#define UP_ASSET "AmericanMcGeesAlice.vpk"
#define UP_SUMS "SHA256SUMS.txt"
#define UP_DOWNLOAD "https://github.com/" UP_REPO "/releases/download/"
#define UP_MAX_FEED (512u << 10)
#define UP_MAX_VPK (32u << 20)
#define UP_MAX_TOTAL (64u << 20)
#define UP_MAX_SUMS 16384

typedef struct {
    int version;
    size_t bytes;
    char tag[24], notes[193], url[192], sums[192], hash[65];
} Release;

int up_version(const char *tag);
int up_allowed(const char *url);
int up_select(char *json, size_t size, int current, Release *release);
int up_checksum(const char *text, size_t size, char hash[65]);

typedef struct {
    uint32_t h[8];
    uint64_t n;
    unsigned char block[64];
} Sha256;
void up_sha_init(Sha256 *s);
void up_sha_add(Sha256 *s, const void *bytes, size_t n);
void up_sha_hex(Sha256 *s, char out[65]);
int up_hash_file(const char *path, size_t size, char hash[65]);

typedef struct {
    const char *app, *tmp, *bak;
    int (*fetch)(const Release *, const char *);
    int (*release_mount)(void);
    int (*move)(const char *, const char *);
    int (*flush)(void);
    void (*progress)(int);
} Install;
enum { UP_FAILED, UP_OK, UP_RECOVER, UP_CLEANUP };
int up_install(const Install *fs, const Release *release, int current);
