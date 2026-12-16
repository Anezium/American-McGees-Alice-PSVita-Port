#ifndef VITA_LEVELSELECT_H
#define VITA_LEVELSELECT_H

enum { LEVEL_ROWS = 10, LEVEL_COUNT = 36 };

typedef struct {
    int zone;
    const char *mapname;
    const char *fallback;
} LevelEntry;

// Canonical 36-map campaign order matching pak0.pk3 ui/maplist.scr and level_items[].
// Localized packs like base_ru.pk3 may prepend/interleave non-campaign demo entries
// (intro, d_intro, d_gvillage, etc.) or renumber zones; mapping onto this table
// keeps campaign indices, chapters and weapon progression exact while preserving
// localized map display names.
static const LevelEntry level_campaign[LEVEL_COUNT] = {
    {1, "gvillage", "Dementia"},
    {1, "pandemonium", "Pandemonium"},
    {2, "fortress1", "Fortress of Doors"},
    {2, "fortress2", "Beyond the Wall"},
    {2, "skool1", "Skool Daze"},
    {2, "skool2", "Skool's Out"},
    {3, "potears1", "Pool of Tears"},
    {3, "potears2", "Hollow Hideaway"},
    {3, "potears3", "Just Desserts"},
    {3, "utemple", "Wholly Morel Ground"},
    {4, "garden1", "Dry Landing"},
    {4, "garden2", "Herbaceous Border"},
    {4, "garden3", "Rolling Stones"},
    {4, "garden4", "Icy Reception"},
    {4, "centipede1", "Fungiferous Flora"},
    {4, "centipede2", "Centipede's Sanctum"},
    {4, "wforest", "Caterpillar's Plot"},
    {5, "wchess1", "Pale Realm"},
    {5, "wchess2", "Castling"},
    {5, "rchess1", "Checkmate in Red"},
    {5, "funhouse", "Mirror Image"},
    {6, "hatter1", "Crazed Clockwork"},
    {6, "hatter2", "About Face"},
    {7, "jlair1", "Burning Curiosity"},
    {7, "jlair2", "Jabberwock's Lair"},
    {8, "hedge1", "Majestic Maze"},
    {8, "tower1", "Airborne Terror"},
    {8, "hedge2", "Mystifying Madness"},
    {8, "tower2", "Water Logged"},
    {8, "hedge3", "Labyrinthine Revenge"},
    {8, "tower3", "Machinations"},
    {9, "grounds1", "Royal Rage"},
    {9, "grounds2", "Battle Royale"},
    {9, "facade", "Ascension"},
    {9, "keep", "Castle Keep"},
    {9, "qlair", "Heart of Darkness"}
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

// First acquisition, not first appearance of a model in a BSP.
static const struct {
    int acquired;
    const char *model;
} level_items[] = {
    {0, "w_knife.tik"}, {1, "w_cards.tik"}, {4, "w_mallet.tik"},
    {5, "w_demondice.tik"}, {8, "w_jackbomb.tik"}, {13, "w_icewand.tik"},
    {20, "w_jacks.tik"}, {22, "w_watch.tik"},
    // jlair2 pickup_eye, then wforest_start2 opens the secret door before hedge1.
    {24, "w_eyestaff.tik"}, {24, "w_blunderbuss.tik"}
};

static inline int level_inventory(int index) {
    int i = 0;
    while (i < (int)(sizeof(level_items) / sizeof(level_items[0])) &&
           level_items[i].acquired < index) ++i;
    return i;
}

static inline int level_dice(int index) {
    return (index > 5) + (index > 14) + (index > 19);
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
