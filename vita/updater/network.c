#include "native.h"
#include "roots.h"
#include <curl/curl.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void Sys_Print(const char *);

typedef struct {
    CURL *curl;
    FILE *file;
    char *text;
    size_t size, limit;
} Body;

static size_t receive(char *p, size_t width, size_t count, void *data) {
    Body *b = data;
    if (!width || count > SIZE_MAX/width) return 0;
    size_t n = count*width;
    long status;
    if (curl_easy_getinfo(b->curl, CURLINFO_RESPONSE_CODE, &status)) return 0;
    if (status != 200) return n;
    if (n > b->limit-b->size) return 0;
    if (b->file) {
        if (fwrite(p, 1, n, b->file) != n) return 0;
        up_progress((b->size+n)*70ull/b->limit);
    } else memcpy(b->text+b->size, p, n);
    b->size += n;
    return n;
}

static int request(const char *url, Body *b) {
    CURL *h = b->curl = curl_easy_init();
    if (!h) return 0;
    struct curl_blob ca = {(void *)roots, sizeof roots-1, CURL_BLOB_NOCOPY};
    int ok = 0;
#define SET(opt, value) do { if (curl_easy_setopt(h, opt, value) != CURLE_OK) goto out; } while (0)
    SET(CURLOPT_CAINFO_BLOB, &ca);
    SET(CURLOPT_SSL_VERIFYPEER, 1L);
    SET(CURLOPT_SSL_VERIFYHOST, 2L);
    SET(CURLOPT_SSLVERSION, (long)CURL_SSLVERSION_TLSv1_2);
    SET(CURLOPT_PROTOCOLS_STR, "https");
    SET(CURLOPT_FOLLOWLOCATION, 0L);
    SET(CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_1);
    SET(CURLOPT_USERAGENT, "American-McGees-Alice-Vita-Updater");
    SET(CURLOPT_NOSIGNAL, 1L);
    SET(CURLOPT_CONNECTTIMEOUT, b->file ? 12L : 5L);
    SET(CURLOPT_TIMEOUT, b->file ? 240L : 12L);
    SET(CURLOPT_LOW_SPEED_LIMIT, 128L);
    SET(CURLOPT_LOW_SPEED_TIME, 20L);
    SET(CURLOPT_MAXFILESIZE_LARGE, (curl_off_t)b->limit);
    SET(CURLOPT_WRITEFUNCTION, receive);
    SET(CURLOPT_WRITEDATA, b);
    for (int i = 0; i < 4 && up_allowed(url); ++i) {
        SET(CURLOPT_URL, url);
        long code = 0;
        if (curl_easy_perform(h) != CURLE_OK ||
            curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code)) break;
        if (code == 200) {
            ok = b->size && (!b->file || b->size == b->limit);
            break;
        }
        char *target = NULL;
        if (code < 300 || code >= 400 || b->size ||
            curl_easy_getinfo(h, CURLINFO_REDIRECT_URL, &target)) break;
        url = target; // CURLOPT_URL copies this before the next perform.
    }
#undef SET
out:
    curl_easy_cleanup(h);
    return ok;
}

// Scope HTTP, TLS and the network pool to a single worker operation.
// Only terminate facilities that this operation successfully initialized.
static int transfer(Release *r, FILE *file) {
    int module = 0, net = 0, ctl = 0, curl = 0, ok = 0, state = -1;
    SceNetInitParam params = {NULL, 1024*1024, 0};
    char *text = NULL;
    if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NET) != SCE_SYSMODULE_LOADED) {
        if (sceSysmoduleLoadModule(SCE_SYSMODULE_NET) < 0) goto done;
        module = 1;
    }
    params.memory = malloc(params.size);
    if (!params.memory) goto done;
    net = sceNetInit(&params) == 0;
    if (!net) goto done;
    ctl = sceNetCtlInit() == 0;
    if (!ctl) goto done;
    if (sceNetCtlInetGetState(&state) < 0 || state != SCE_NETCTL_STATE_CONNECTED) {
        Sys_Print("Updater: offline\n");
        goto done;
    }
    Sys_Print("Updater: connected, checking GitHub\n");
    curl = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    if (!curl) goto done;
    if (file) {
        Body body = {.file=file, .limit=r->bytes};
        ok = request(r->url, &body);
    } else {
        text = malloc(UP_MAX_FEED);
        Body body = {.text=text, .limit=UP_MAX_FEED};
        if (!text || !request(UP_FEED, &body) ||
            !up_select(text, body.size, up_version(ALICE_VITA_APP_VER), r)) goto done;
        if (!*r->hash) {
            Body sums = {.text=text, .limit=UP_MAX_SUMS};
            if (!request(r->sums, &sums) || !up_checksum(text, sums.size, r->hash)) goto done;
        }
        ok = 1;
    }
done:
    free(text);
    if (curl) curl_global_cleanup();
    if (ctl) sceNetCtlTerm();
    if (net) sceNetTerm();
    if (module) sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
    free(params.memory);
    Sys_Print("Updater: network cleanup complete\n");
    return ok;
}

int up_check(Release *r) { return transfer(r, NULL); }

int up_fetch(const Release *r, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    Release copy = *r;
    int ok = transfer(&copy, f);
    return !fclose(f) && ok;
}
