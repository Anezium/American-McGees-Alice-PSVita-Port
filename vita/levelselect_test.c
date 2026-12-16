#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "levelselect.h"

int main(void) {
    const int starts[] = {0, 2, 6, 10, 17, 21, 23, 25, 31, 36};
    int zones[LEVEL_COUNT];
    assert(LEVEL_COUNT == 36);
    for (int z = 0; z < 9; ++z)
        for (int i = starts[z]; i < starts[z + 1]; ++i) {
            zones[i] = level_campaign[i].zone;
            assert(zones[i] == z + 1);
            assert(level_campaign[i].mapname && level_campaign[i].mapname[0]);
            assert(level_campaign[i].fallback && level_campaign[i].fallback[0]);
        }
    assert(!strcmp(level_campaign[0].mapname, "gvillage"));
    assert(!strcmp(level_campaign[20].mapname, "funhouse"));
    assert(level_campaign[20].zone == 5);
    assert(!strcmp(level_campaign[35].mapname, "qlair"));

    // Simulate base_ru.pk3's maplist.scr containing non-campaign demo entries
    // before/between campaign maps; canonical indices & localized names must match.
    const char *ru_maps[] = {
        "intro", "gvillage", "pandemonium", "d_intro", "d_gvillage",
        "fortress1", "d_fortress1", "FUNHOUSE", "qlair"
    };
    const char *ru_names[] = {
        "Run After White Rabbit", "Delirium RU", "Pandemonium RU", "Demo 1", "Demo 2",
        "Fortress RU", "Demo 3", "Mirror RU", "Heart RU"
    };
    int ru_n = (int)(sizeof(ru_maps) / sizeof(ru_maps[0]));
    assert(!strcmp(level_display_name(0, ru_maps, ru_names, ru_n), "Delirium RU"));
    assert(!strcmp(level_display_name(1, ru_maps, ru_names, ru_n), "Pandemonium RU"));
    assert(!strcmp(level_display_name(2, ru_maps, ru_names, ru_n), "Fortress RU"));
    assert(!strcmp(level_display_name(3, ru_maps, ru_names, ru_n), "Beyond the Wall"));
    assert(!strcmp(level_display_name(20, ru_maps, ru_names, ru_n), "Mirror RU"));
    assert(!strcmp(level_display_name(35, ru_maps, ru_names, ru_n), "Heart RU"));
    assert(!strcmp(level_display_name(-1, ru_maps, ru_names, ru_n), ""));
    assert(!strcmp(level_display_name(36, ru_maps, ru_names, ru_n), ""));
    assert(!strcmp(level_display_name(0, NULL, NULL, 0), "Dementia"));
    for (int i = 0; i < 36; ++i) {
        assert(level_step(i, 1, 36) == (i == 35 ? 0 : i + 1));
        assert(level_step(i, -1, 36) == (i ? i - 1 : 35));
        assert(level_chapter(zones, 36, i, 1) == starts[zones[i] % 9]);
        assert(level_chapter(zones, 36, i, -1) == starts[(zones[i] + 7) % 9]);
        for (int top = 0; top < 36; ++top) {
            int t = level_top(top, i, 36);
            assert(t >= 0 && t <= 26 && t <= i && i < t + 10);
        }
    }
    assert(level_top(3, 3, 5) == 0);
    for (int i = 0; i < 4; ++i) {
        assert(level_step(i, 1, 4) == (i + 1) % 4);
        assert(level_step(i, -1, 4) == (i + 3) % 4);
    }
    const int counts[] = {
        0,1, 2,2,2,3, 4,4,4,5, 5,5,5,5,6,6,6, 6,6,6,6, 7,7, 8,8,
        10,10,10,10,10,10, 10,10,10,10,10
    };
    for (int i = 0; i < 36; ++i)
        assert(level_inventory(i) == counts[i]);
    assert(!strcmp(level_items[0].model, "w_knife.tik"));
    assert(!strcmp(level_items[3].model, "w_demondice.tik"));
    assert(!strcmp(level_items[7].model, "w_watch.tik"));
    assert(!strcmp(level_items[8].model, "w_eyestaff.tik"));
    assert(!strcmp(level_items[9].model, "w_blunderbuss.tik"));
    assert(level_dice(6) == 1 && level_dice(15) == 2 && level_dice(20) == 3);
    puts("level select: navigation and inventory OK");
}
