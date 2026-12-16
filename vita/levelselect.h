#ifndef VITA_LEVELSELECT_H
#define VITA_LEVELSELECT_H

enum { LEVEL_ROWS = 10 };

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
