// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef int fileHandle_t;
#define Q_stricmp strcasecmp
#define qfalse 0
#define qtrue 1
static int opens, closes, reads, loose, size = 16, short_read;
static int FS_FOpenFileRead(const char *path, int *file, int unique, int quiet) {
    assert(path && !unique && quiet);
    *file = ++opens;
    return size;
}
static int FS_VitaPacked(int file) { return file != loose; }
static void FS_FCloseFile(int file) { assert(file == ++closes); }
static int FS_Read(void *data, int len, int file) {
    ++reads;
    memset(data, file, len);
    return len - short_read;
}
#include "fs_vita_late.h"

int main(void) {
    int len = 0;
    vita_late_load("maps/skool1.bsp");
    vita_late_load("maps/potears1.bsp");
    assert(!opens);
    vita_late_load("maps/FORTRESS1.bsp");
    assert(opens == 1 && !vita_late_take("models/null.cik", &len));
    unsigned char *data = vita_late_take("models/altar_flash.cik", &len);
    assert(data && len == 16 && data[15] == 1);
    free(data);
    assert(!vita_late_take("models/altar_flash.cik", &len));
    vita_late_load("maps/fortress2.bsp");
    assert(opens == 8 && reads == 8);
    data = vita_late_take("cams/path_jdm1.cam", &len);
    assert(data && len == 16);
    free(data);
    vita_late_load(NULL);
    assert(!vita_late_take("models/null.cik", &len));
    loose = opens + 1;
    vita_late_load("maps/fortress1.bsp");
    assert(reads == 8 && !vita_late_take("models/altar_flash.cik", &len));
    short_read = 1;
    vita_late_load("maps/fortress1.bsp");
    assert(!vita_late_take("models/altar_flash.cik", &len));
    short_read = 0;
    size = 100 * 1024;
    vita_late_load("maps/potears3.bsp");
    assert(reads == 10 && opens == closes);
    assert(!vita_late_take("models/w_me_super.cik", &len));
    vita_late_load(NULL);
    puts("Late files: map selection, ownership, loose overrides, short reads and budget OK");
}
