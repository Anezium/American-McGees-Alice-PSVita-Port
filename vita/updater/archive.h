#pragma once
#include <stdint.h>
#include <stdio.h>

static inline uint32_t le16(const unsigned char *p) { return p[0] | p[1] << 8; }
static inline uint32_t le32(const unsigned char *p) { return le16(p) | le16(p+2) << 16; }

typedef struct {
    char name[128];
    unsigned offset, compressed, length, crc, method;
} Member;
int up_directory(FILE *file, Member *entries, unsigned capacity);
int up_extract(FILE *file, const Member *m, FILE *out, char hash[65]);
