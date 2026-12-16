#include "archive.h"
#include "update.h"
#include <string.h>
#include <zlib.h>

// Restricted ZIP profile shared by vita-pack-vpk and pack_vita_ui.py.
// Require adjacent, concordant local/central records. No ZIP64, descriptors,
// comments, encryption, extra path fields, directory records or special files.
static int get(FILE *f, unsigned pos, void *p, size_t n) {
    return !fseek(f, pos, SEEK_SET) && fread(p, 1, n, f) == n;
}

int up_directory(FILE *file, Member *entries, unsigned capacity) {
    unsigned char end[22], row[46], local[30];
    if (fseek(file, 0, SEEK_END)) return 0;
    long length = ftell(file);
    if (length < 0 || (unsigned long)length > UP_MAX_TOTAL) return 0;
    unsigned size = (unsigned)length;
    if (size < 22 || !get(file, size-22, end, 22) ||
        le32(end) != 0x06054b50 || le32(end+4) || le16(end+20)) return 0;
    unsigned count = le16(end+10), start = le32(end+16), pos = start, offset = 0, total = 0;
    if (!count || count > capacity || le16(end+8) != count || start > size-22 ||
        le32(end+12) != size-22-start) return 0;
    for (unsigned i = 0; i < count; ++i) {
        Member *m = entries+i;
        if (!get(file, pos, row, 46) || le32(row) != 0x02014b50) return 0;
        unsigned n = le16(row+28), type = le16(row+40) & 0170000;
        m->method = le16(row+10);
        m->compressed = le32(row+20);
        m->length = le32(row+24);
        m->crc = le32(row+16);
        if (!n || n >= sizeof m->name || !m->length || m->length > UP_MAX_TOTAL-total ||
            (type && type != 0100000) || (row[38] & 0x10) || le32(row+30) || le16(row+34) ||
            (le16(row+8) & ~0x806u) || (m->method != 0 && m->method != 8) ||
            le32(row+42) != offset || fread(m->name, 1, n, file) != n) return 0;
        m->name[n] = 0;
        if (strlen(m->name) != n || m->name[0] == '/' || strpbrk(m->name, "\\:") ||
            strstr(m->name, "..") || strstr(m->name, "//") || m->name[n-1] == '/') return 0;
        for (unsigned k = 0; k < i; ++k)
            if (!strcmp(entries[k].name, m->name)) return 0;
        char name[sizeof m->name];
        if (!get(file, offset, local, 30) || le32(local) != 0x04034b50 ||
            memcmp(local+4, row+6, 26) || fread(name, 1, n, file) != n ||
            memcmp(name, m->name, n)) return 0;
        m->offset = offset+30+n;
        if (m->offset > start || m->compressed > start-m->offset) return 0;
        offset = m->offset+m->compressed;
        pos += 46+n;
        total += m->length;
    }
    return offset == start && pos == size-22 ? (int)count : 0;
}

int up_extract(FILE *file, const Member *m, FILE *out, char hash[65]) {
    unsigned char in[16384], buf[16384];
    unsigned left = m->compressed, written = 0;
    uLong crc = 0;
    Sha256 sha;
    up_sha_init(&sha);
    z_stream z = {0};
    if (fseek(file, m->offset, SEEK_SET) || (m->method && inflateInit2(&z, -15) != Z_OK)) return 0;
    int ok = 0;
    for (;;) {
        if (!z.avail_in && left) {
            unsigned n = left < sizeof in ? left : sizeof in;
            if (fread(in, 1, n, file) != n) break;
            left -= n;
            z.next_in = in;
            z.avail_in = n;
        }
        unsigned n;
        int done;
        if (m->method) {
            z.next_out = buf;
            z.avail_out = sizeof buf;
            int rc = inflate(&z, Z_NO_FLUSH);
            if (rc != Z_OK && rc != Z_STREAM_END) break;
            n = sizeof buf - z.avail_out;
            done = rc == Z_STREAM_END;
        } else {
            n = z.avail_in;
            memcpy(buf, in, n);
            z.avail_in = 0;
            done = !left;
        }
        if (n > m->length-written || (out && fwrite(buf, 1, n, out) != n)) break;
        written += n;
        crc = crc32(crc, buf, n);
        if (out) up_sha_add(&sha, buf, n);
        if (done) {
            ok = !left && !z.avail_in && written == m->length && crc == m->crc;
            break;
        }
    }
    if (m->method) inflateEnd(&z);
    if (out) up_sha_hex(&sha, hash);
    return ok;
}
