#include "update.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Decode strings in the bounded HTTP buffer. Each node spans its children
// so large, irrelevant GitHub objects can be skipped without string searches.
typedef struct {
    char type;
    char *key, *text;
    int next;
    size_t number;
} Node;
enum { MAX_NODES = 16384 };
typedef struct { char *p, *end; Node *nodes; int count; } Parser;

static void spaces(Parser *j) {
    while (j->p < j->end && strchr(" \r\n\t", *j->p)) ++j->p;
}

static int take(Parser *j, char c) {
    if (j->p == j->end || *j->p != c) return 0;
    ++j->p;
    return 1;
}

static int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int unit(Parser *j) {
    int value = 0;
    for (int i = 0; i < 4; ++i) {
        if (j->p == j->end || hex(*j->p) < 0) return -1;
        value = value * 16 + hex(*j->p++);
    }
    return value;
}

static char *string(Parser *j) {
    if (!take(j, '"')) return NULL;
    char *start = j->p, *out = start;
    while (j->p < j->end) {
        unsigned char c = *j->p++;
        if (c == '"') { *out = 0; return start; }
        if (c < 32) return NULL;
        if (c == '\\') {
            if (j->p == j->end) return NULL;
            c = *j->p++;
            if (c != 'u') {
                const char *escapes = "\"\\/bfnrt", *at = strchr(escapes, c);
                if (!at) return NULL;
                *out++ = "\"\\/\b\f\n\r\t"[at - escapes];
                continue;
            }
            int u = unit(j);
            if (u <= 0) return NULL;
            if (u >= 0xd800 && u <= 0xdfff) {
                if (u >= 0xdc00 || !take(j, '\\') || !take(j, 'u')) return NULL;
                int low = unit(j);
                if (low < 0xdc00 || low > 0xdfff) return NULL;
                u = 0x10000 + (u - 0xd800) * 1024 + low - 0xdc00;
            }
            if (u < 128) { *out++ = u; continue; }
            if (u >= 65536) *out++ = 0xf0 | (u >> 18);
            if (u >= 2048) *out++ = (u < 65536 ? 0xe0 : 0x80) | ((u >> 12) & 63);
            *out++ = (u < 2048 ? 0xc0 : 0x80) | ((u >> 6) & 63);
            *out++ = 0x80 | (u & 63);
        } else {
            *out++ = c;
            if (c < 128) continue;
            if (c < 0xc2 || c > 0xf4 || j->p == j->end) return NULL;
            unsigned char b = *j->p;
            if ((c == 0xe0 && b < 0xa0) || (c == 0xed && b > 0x9f) ||
                (c == 0xf0 && b < 0x90) || (c == 0xf4 && b > 0x8f)) return NULL;
            for (int n = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3; n; --n) {
                if (j->p == j->end || (*j->p & 0xc0) != 0x80) return NULL;
                *out++ = *j->p++;
            }
        }
    }
    return NULL;
}

static int digit(Parser *j) { return j->p < j->end && *j->p >= '0' && *j->p <= '9'; }

static int parse(Parser *j, char *key, unsigned depth) {
    spaces(j);
    if (j->p == j->end || depth > 24 || j->count == MAX_NODES) return 0;
    Node *node = &j->nodes[j->count++];
    node->key = key;
    char c = node->type = *j->p;
    if (c == '[' || c == '{') {
        ++j->p;
        spaces(j);
        char close = c == '[' ? ']' : '}';
        if (!take(j, close)) {
            do {
                char *name = NULL;
                if (c == '{') {
                    spaces(j);
                    if (!(name = string(j))) return 0;
                    spaces(j);
                    if (!take(j, ':')) return 0;
                }
                if (!parse(j, name, depth+1)) return 0;
                spaces(j);
            } while (take(j, ','));
            if (!take(j, close)) return 0;
        }
    } else if (c == '"') {
        if (!(node->text = string(j))) return 0;
    } else if (c == 't' || c == 'f' || c == 'n') {
        const char *word = c == 't' ? "true" : c == 'f' ? "false" : "null";
        while (*word) if (!take(j, *word++)) return 0;
    } else {
        int positive = !take(j, '-');
        if (!digit(j)) return 0;
        if (!take(j, '0')) while (digit(j)) {
            if (node->number <= UP_MAX_VPK)
                node->number = node->number * 10 + (*j->p - '0');
            ++j->p;
        }
        if (take(j, '.')) {
            positive = 0;
            if (!digit(j)) return 0;
            while (digit(j)) ++j->p;
        }
        if (take(j, 'e') || take(j, 'E')) {
            positive = 0;
            if (!take(j, '-')) take(j, '+');
            if (!digit(j)) return 0;
            while (digit(j)) ++j->p;
        }
        if (!positive) node->number = 0;
    }
    node->next = j->count;
    return 1;
}

static const Node *field(const Node *nodes, int index, const char *key) {
    static const Node absent = {0}, duplicate = {.type = '!'};
    const Node *result = &absent;
    if (nodes[index].type == '{')
        for (int i = index+1; i < nodes[index].next; i = nodes[i].next)
            if (!strcmp(nodes[i].key, key)) {
                if (result != &absent) return &duplicate;
                result = nodes+i;
            }
    return result;
}

static void highlights(const char *body, char *out, size_t cap) {
    size_t n = 0;
    while (body && *body && n+4 < cap) {
        body += strspn(body, " \t\r\n");
        const char *end = body + strcspn(body, "\r\n");
        if (*body != '#' && *body != '|' && strncmp(body, "http", 4)) {
            body += strspn(body, "-*+ \t");
            if (body < end && n) out[n++] = '\n';
            while (body < end) {
                const char *p = body++;
                while (body < end && (*body & 0xc0) == 0x80) ++body;
                size_t len = body-p;
                if (n+len >= cap) return;
                if ((unsigned char)*p < 32 || *p == '*') continue;
                memcpy(out+n, p, len);
                n += len;
            }
        }
        body = end;
    }
}

static int digest(const char *p, char hash[65]) {
    for (int i = 0; i < 64; ++i) {
        int v = hex(p[i]);
        if (v < 0) return 0;
        hash[i] = "0123456789abcdef"[v];
    }
    hash[64] = 0;
    return 1;
}

int up_checksum(const char *text, size_t size, char hash[65]) {
    if (!size || size > UP_MAX_SUMS || memchr(text, 0, size)) return 0;
    const char *end = text + size;
    int found = 0;
    while (text < end) {
        const char *next = memchr(text, '\n', end-text);
        if (!next) next = end;
        size_t n = next - text;
        if (n && text[n-1] == '\r') --n;
        if (n == 66 + strlen(UP_ASSET) && text[64] == ' ' &&
            (text[65] == '*' || text[65] == ' ') && !memcmp(text+66, UP_ASSET, n-66)) {
            if (found || !digest(text, hash)) return 0;
            found = 1;
        }
        text = next == end ? end : next+1;
    }
    return found;
}

static int candidate(const Node *nodes, int row, Release *r) {
    const char *tag = field(nodes, row, "tag_name")->text;
    const Node *assets = field(nodes, row, "assets");
    if (field(nodes, row, "draft")->type != 'f' || !tag || strlen(tag) >= sizeof r->tag ||
        !(r->version = up_version(tag)) || assets->type != '[') return 0;
    strcpy(r->tag, tag);
    for (int i = (int)(assets-nodes)+1; i < assets->next; i = nodes[i].next) {
        const char *name = field(nodes, i, "name")->text;
        if (!name || (strcmp(name, UP_ASSET) && strcmp(name, UP_SUMS))) continue;
        int vpk = !strcmp(name, UP_ASSET);
        char *url = vpk ? r->url : r->sums;
        const char *actual = field(nodes, i, "browser_download_url")->text;
        const Node *state = field(nodes, i, "state");
        if (*url || !actual || (state->type && (!state->text || strcmp(state->text, "uploaded"))))
            return 0;
        snprintf(url, sizeof r->url, UP_DOWNLOAD "%s/%s", tag, name);
        if (strcmp(url, actual) || !up_allowed(url)) return 0;
        if (!vpk) continue;
        r->bytes = field(nodes, i, "size")->number;
        if (!r->bytes || r->bytes > UP_MAX_VPK) return 0;
        const Node *d = field(nodes, i, "digest");
        if (d->type && d->type != 'n' && (!d->text || strlen(d->text) != 71 ||
            strncmp(d->text, "sha256:", 7) || !digest(d->text+7, r->hash))) return 0;
    }
    highlights(field(nodes, row, "body")->text, r->notes, sizeof r->notes);
    return r->bytes && (*r->hash || *r->sums);
}

int up_select(char *json, size_t size, int current, Release *release) {
    *release = (Release){0};
    if (!size || size > UP_MAX_FEED || memchr(json, 0, size)) return 0;
    Node *nodes = calloc(MAX_NODES, sizeof *nodes);
    if (!nodes) return 0;
    Parser j = {json, json+size, nodes, 0};
    if (parse(&j, NULL, 0) && nodes[0].type == '[') {
        spaces(&j);
        if (j.p == j.end) {
            for (int i = 1; i < j.count; i = nodes[i].next) {
                Release r = {0};
                if (candidate(nodes, i, &r) && r.version > current && r.version > release->version)
                    *release = r;
            }
        }
    }
    free(nodes);
    return release->version > current;
}
