#ifndef VITA_LEVELSELECT_H
#define VITA_LEVELSELECT_H

#include <stddef.h>

enum { LEVEL_ROWS = 10, LEVEL_COUNT = 39 };

typedef struct {
    int zone;
    const char *mapname;
    const char *spawn;
    const char *fallback;
    int revisit;
} LevelEntry;

// Canonical 39-visit campaign order (36 unique BSPs + 3 return visits),
// matching pak0.pk3 ui/maplist.scr, BSP spawn selectors, and level_items[].
// Localized packs like base_ru.pk3 may prepend/interleave non-campaign demo entries
// (intro, d_intro, d_gvillage, etc.) or renumber zones; mapping onto this table
// keeps campaign indices, chapters and weapon progression exact while preserving
// localized map display names.
// The return visit to wforest$wforest_start2 stays in chapter 7, matching sv_init.c's
// sv_worldmapName = "jlair2" override and keeping chapters 1..9 contiguous for L/R.
static const LevelEntry level_campaign[LEVEL_COUNT] = {
    {1, "gvillage",    NULL,               "Dementia",             0},
    {1, "pandemonium", NULL,               "Pandemonium",          0},
    {2, "fortress1",   "fortress1_start1", "Fortress of Doors",    0},
    {2, "fortress2",   NULL,               "Beyond the Wall",      0},
    {2, "fortress1",   "fortress1_start2", "Fortress of Doors",    1},
    {2, "skool1",      "skool1_start1",    "Skool Daze",           0},
    {2, "skool2",      NULL,               "Skool's Out",          0},
    {2, "skool1",      "skool1_start2",    "Skool Daze",           1},
    {3, "potears1",    NULL,               "Pool of Tears",        0},
    {3, "potears2",    NULL,               "Hollow Hideaway",      0},
    {3, "potears3",    NULL,               "Just Desserts",        0},
    {3, "utemple",     NULL,               "Wholly Morel Ground",  0},
    {4, "garden1",     NULL,               "Dry Landing",          0},
    {4, "garden2",     NULL,               "Herbaceous Border",    0},
    {4, "garden3",     NULL,               "Rolling Stones",       0},
    {4, "garden4",     NULL,               "Icy Reception",        0},
    {4, "centipede1",  NULL,               "Fungiferous Flora",    0},
    {4, "centipede2",  NULL,               "Centipede's Sanctum",  0},
    {4, "wforest",     "wforest_start1",   "Caterpillar's Plot",   0},
    {5, "wchess1",     NULL,               "Pale Realm",           0},
    {5, "wchess2",     NULL,               "Castling",             0},
    {5, "rchess1",     NULL,               "Checkmate in Red",     0},
    {5, "funhouse",    NULL,               "Mirror Image",         0},
    {6, "hatter1",     NULL,               "Crazed Clockwork",     0},
    {6, "hatter2",     NULL,               "About Face",           0},
    {7, "jlair1",      NULL,               "Burning Curiosity",    0},
    {7, "jlair2",      NULL,               "Jabberwock's Lair",    0},
    {7, "wforest",     "wforest_start2",   "Caterpillar's Plot",   1},
    {8, "hedge1",      NULL,               "Majestic Maze",        0},
    {8, "tower1",      NULL,               "Airborne Terror",      0},
    {8, "hedge2",      NULL,               "Mystifying Madness",   0},
    {8, "tower2",      NULL,               "Water Logged",         0},
    {8, "hedge3",      NULL,               "Labyrinthine Revenge", 0},
    {8, "tower3",      NULL,               "Machinations",         0},
    {9, "grounds1",    NULL,               "Royal Rage",           0},
    {9, "grounds2",    NULL,               "Battle Royale",        0},
    {9, "facade",      NULL,               "Ascension",            0},
    {9, "keep",        NULL,               "Castle Keep",          0},
    {9, "qlair",       NULL,               "Heart of Darkness",    0}
};

static inline int level_ci_eq(const char *a, const char *b) {
    while (*a && *b) {
        unsigned char ca = (unsigned char)*a++;
        unsigned char cb = (unsigned char)*b++;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + ('a' - 'A'));
        if (ca != cb) return 0;
    }
    return *a == '\0' && *b == '\0';
}

static inline int level_ident_ok(const char *s) {
    if (!s || !s[0]) return 0;
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return 0;
    }
    return 1;
}

static inline const char *level_display_name(
    int index, const char *const *mapnames, const char *const *textnames, int count) {
    if (index < 0 || index >= LEVEL_COUNT) return "";
    const char *want = level_campaign[index].mapname;
    for (int i = 0; i < count; ++i) {
        if (mapnames[i] && level_ci_eq(mapnames[i], want) && textnames[i] && textnames[i][0])
            return textnames[i];
    }
    return level_campaign[index].fallback;
}

static inline const char *level_format_title(
    int index, const char *const *mapnames, const char *const *textnames, int count,
    char *out, size_t out_size) {
    if (!out || out_size == 0) return "";
    const char *base = level_display_name(index, mapnames, textnames, count);
    size_t n = 0;
    while (base[n] && n + 1 < out_size) {
        out[n] = base[n];
        ++n;
    }
    if (index >= 0 && index < LEVEL_COUNT && level_campaign[index].revisit) {
        const char *suffix = " (2)";
        for (size_t i = 0; suffix[i] && n + 1 < out_size; ++i)
            out[n++] = suffix[i];
    }
    out[n] = '\0';
    return out;
}

// Format the exact "spmap <map>" or "spmap <map>$<spawn>" console command.
// Returns 1 on success, 0 on out-of-range index, invalid identifiers, or truncation.
static inline int level_launch_command(int index, char *out, size_t out_size) {
    if (index < 0 || index >= LEVEL_COUNT || !out || out_size == 0) return 0;
    const char *map = level_campaign[index].mapname;
    const char *spawn = level_campaign[index].spawn;
    if (!level_ident_ok(map)) return 0;
    if (spawn && !level_ident_ok(spawn)) return 0;
    size_t pos = 0;
    const char *prefix = "spmap ";
    for (size_t i = 0; prefix[i]; ++i) {
        if (pos + 1 >= out_size) return 0;
        out[pos++] = prefix[i];
    }
    for (size_t i = 0; map[i]; ++i) {
        if (pos + 1 >= out_size) return 0;
        out[pos++] = map[i];
    }
    if (spawn) {
        if (pos + 1 >= out_size) return 0;
        out[pos++] = '$';
        for (size_t i = 0; spawn[i]; ++i) {
            if (pos + 1 >= out_size) return 0;
            out[pos++] = spawn[i];
        }
    }
    out[pos] = '\0';
    return 1;
}

// First acquisition, not first appearance of a model in a BSP.
static const struct {
    int acquired;
    const char *model;
} level_items[] = {
    {0, "w_knife.tik"}, {1, "w_cards.tik"}, {5, "w_mallet.tik"},
    {6, "w_demondice.tik"}, {10, "w_jackbomb.tik"}, {15, "w_icewand.tik"},
    {22, "w_jacks.tik"}, {24, "w_watch.tik"},
    // jlair2 pickup_eye, then wforest$wforest_start2 opens the secret door before hedge1.
    {26, "w_eyestaff.tik"}, {27, "w_blunderbuss.tik"}
};

static inline int level_inventory(int index) {
    int i = 0;
    while (i < (int)(sizeof(level_items) / sizeof(level_items[0])) &&
           level_items[i].acquired < index) ++i;
    return i;
}

static inline int level_dice(int index) {
    return (index > 6) + (index > 16) + (index > 21);
}

static inline int level_step(int i, int direction, int count) {
    return count ? (i + direction + count) % count : 0;
}

static inline int level_top(int top, int i, int count) {
    if (top > count - LEVEL_ROWS) top = count - LEVEL_ROWS;
    if (i < top) top = i;
    if (i >= top + LEVEL_ROWS) top = i - LEVEL_ROWS + 1;
    return top < 0 ? 0 : top;
}

static inline int level_chapter(const int *zones, int count, int i, int direction) {
    int next = i;
    do {
        next = level_step(next, direction, count);
    } while (next != i && zones[next] == zones[i]);
    while (next && zones[next - 1] == zones[next]) --next;
    return next;
}

#endif
