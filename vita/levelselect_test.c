#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "levelselect.h"

int main(void) {
    const int starts[] = {0, 2, 8, 12, 19, 23, 25, 28, 34, 39};
    int zones[LEVEL_COUNT];
    char cmd[70];
    char title[128];
    assert(LEVEL_COUNT == 39);
    for (int z = 0; z < 9; ++z)
        for (int i = starts[z]; i < starts[z + 1]; ++i) {
            zones[i] = level_campaign[i].zone;
            assert(zones[i] == z + 1);
            assert(level_campaign[i].mapname && level_campaign[i].mapname[0]);
            assert(level_campaign[i].fallback && level_campaign[i].fallback[0]);
            assert(level_launch_command(i, cmd, sizeof(cmd)) == 1);
            assert(!strncmp(cmd, "spmap ", 6));
        }
    assert(!strcmp(level_campaign[0].mapname, "gvillage"));
    assert(!strcmp(level_campaign[2].mapname, "fortress1"));
    assert(!strcmp(level_campaign[4].mapname, "fortress1"));
    assert(!strcmp(level_campaign[5].mapname, "skool1"));
    assert(!strcmp(level_campaign[7].mapname, "skool1"));
    assert(!strcmp(level_campaign[18].mapname, "wforest"));
    assert(!strcmp(level_campaign[22].mapname, "funhouse"));
    assert(level_campaign[22].zone == 5);
    assert(!strcmp(level_campaign[27].mapname, "wforest"));
    assert(level_campaign[27].zone == 7);
    assert(!strcmp(level_campaign[38].mapname, "qlair"));

    // Verify exact launch commands for all 3 dual-visit BSPs and regular maps.
    assert(level_launch_command(0, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap gvillage"));
    assert(level_launch_command(2, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap fortress1$fortress1_start1"));
    assert(level_launch_command(3, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap fortress2"));
    assert(level_launch_command(4, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap fortress1$fortress1_start2"));
    assert(level_launch_command(5, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap skool1$skool1_start1"));
    assert(level_launch_command(6, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap skool2"));
    assert(level_launch_command(7, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap skool1$skool1_start2"));
    assert(level_launch_command(18, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap wforest$wforest_start1"));
    assert(level_launch_command(27, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap wforest$wforest_start2"));
    assert(level_launch_command(28, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap hedge1"));
    assert(level_launch_command(38, cmd, sizeof(cmd)) && !strcmp(cmd, "spmap qlair"));
    assert(level_launch_command(-1, cmd, sizeof(cmd)) == 0);
    assert(level_launch_command(39, cmd, sizeof(cmd)) == 0);
    assert(level_launch_command(4, cmd, 10) == 0);
    assert(level_launch_command(0, NULL, sizeof(cmd)) == 0);

    // Exactly 3 return visits are flagged.
    int revisits = 0;
    for (int i = 0; i < LEVEL_COUNT; ++i) {
        if (level_campaign[i].revisit) {
            assert(i == 4 || i == 7 || i == 27);
            ++revisits;
        }
    }
    assert(revisits == 3);

    // Simulate base_ru.pk3's maplist.scr containing non-campaign demo entries
    // before/between campaign maps; canonical indices & localized names must match.
    const char *ru_maps[] = {
        "intro", "gvillage", "pandemonium", "d_intro", "d_gvillage",
        "fortress1", "d_fortress1", "skool1", "wforest", "FUNHOUSE", "qlair"
    };
    const char *ru_names[] = {
        "Run After White Rabbit", "Delirium RU", "Pandemonium RU", "Demo 1", "Demo 2",
        "Fortress RU", "Demo 3", "Skool RU", "Forest RU", "Mirror RU", "Heart RU"
    };
    int ru_n = (int)(sizeof(ru_maps) / sizeof(ru_maps[0]));
    assert(!strcmp(level_display_name(0, ru_maps, ru_names, ru_n), "Delirium RU"));
    assert(!strcmp(level_display_name(1, ru_maps, ru_names, ru_n), "Pandemonium RU"));
    assert(!strcmp(level_display_name(2, ru_maps, ru_names, ru_n), "Fortress RU"));
    assert(!strcmp(level_display_name(3, ru_maps, ru_names, ru_n), "Beyond the Wall"));
    assert(!strcmp(level_display_name(4, ru_maps, ru_names, ru_n), "Fortress RU"));
    assert(!strcmp(level_display_name(22, ru_maps, ru_names, ru_n), "Mirror RU"));
    assert(!strcmp(level_display_name(38, ru_maps, ru_names, ru_n), "Heart RU"));
    assert(!strcmp(level_display_name(-1, ru_maps, ru_names, ru_n), ""));
    assert(!strcmp(level_display_name(39, ru_maps, ru_names, ru_n), ""));
    assert(!strcmp(level_display_name(0, NULL, NULL, 0), "Dementia"));

    // Formatted titles preserve localized names and distinguish the 3 return visits.
    assert(!strcmp(level_format_title(2, ru_maps, ru_names, ru_n, title, sizeof(title)), "Fortress RU"));
    assert(!strcmp(level_format_title(4, ru_maps, ru_names, ru_n, title, sizeof(title)), "Fortress RU (2)"));
    assert(!strcmp(level_format_title(5, ru_maps, ru_names, ru_n, title, sizeof(title)), "Skool RU"));
    assert(!strcmp(level_format_title(7, ru_maps, ru_names, ru_n, title, sizeof(title)), "Skool RU (2)"));
    assert(!strcmp(level_format_title(18, ru_maps, ru_names, ru_n, title, sizeof(title)), "Forest RU"));
    assert(!strcmp(level_format_title(27, ru_maps, ru_names, ru_n, title, sizeof(title)), "Forest RU (2)"));
    assert(!strcmp(level_format_title(4, NULL, NULL, 0, title, sizeof(title)), "Fortress of Doors (2)"));
    assert(!strcmp(level_format_title(7, NULL, NULL, 0, title, sizeof(title)), "Skool Daze (2)"));
    assert(!strcmp(level_format_title(27, NULL, NULL, 0, title, sizeof(title)), "Caterpillar's Plot (2)"));
    assert(!strcmp(level_format_title(-1, NULL, NULL, 0, title, sizeof(title)), ""));
    assert(!strcmp(level_format_title(39, NULL, NULL, 0, title, sizeof(title)), ""));

    for (int i = 0; i < LEVEL_COUNT; ++i) {
        assert(level_step(i, 1, LEVEL_COUNT) == (i == LEVEL_COUNT - 1 ? 0 : i + 1));
        assert(level_step(i, -1, LEVEL_COUNT) == (i ? i - 1 : LEVEL_COUNT - 1));
        assert(level_chapter(zones, LEVEL_COUNT, i, 1) == starts[zones[i] % 9]);
        assert(level_chapter(zones, LEVEL_COUNT, i, -1) == starts[(zones[i] + 7) % 9]);
        for (int top = 0; top < LEVEL_COUNT; ++top) {
            int t = level_top(top, i, LEVEL_COUNT);
            assert(t >= 0 && t <= LEVEL_COUNT - LEVEL_ROWS && t <= i && i < t + LEVEL_ROWS);
        }
    }
    assert(level_top(3, 3, 5) == 0);
    for (int i = 0; i < 4; ++i) {
        assert(level_step(i, 1, 4) == (i + 1) % 4);
        assert(level_step(i, -1, 4) == (i + 3) % 4);
    }
    const int counts[LEVEL_COUNT] = {
        /* Z1 */ 0, 1,
        /* Z2 */ 2, 2, 2, 2, 3, 4,
        /* Z3 */ 4, 4, 4, 5,
        /* Z4 */ 5, 5, 5, 5, 6, 6, 6,
        /* Z5 */ 6, 6, 6, 6,
        /* Z6 */ 7, 7,
        /* Z7 */ 8, 8, 9,
        /* Z8 */ 10, 10, 10, 10, 10, 10,
        /* Z9 */ 10, 10, 10, 10, 10
    };
    for (int i = 0; i < LEVEL_COUNT; ++i)
        assert(level_inventory(i) == counts[i]);
    assert(!strcmp(level_items[0].model, "w_knife.tik"));
    assert(!strcmp(level_items[2].model, "w_mallet.tik"));
    assert(!strcmp(level_items[3].model, "w_demondice.tik"));
    assert(!strcmp(level_items[7].model, "w_watch.tik"));
    assert(!strcmp(level_items[8].model, "w_eyestaff.tik"));
    assert(!strcmp(level_items[9].model, "w_blunderbuss.tik"));
    assert(level_dice(6) == 0 && level_dice(7) == 1 && level_dice(16) == 1 &&
           level_dice(17) == 2 && level_dice(21) == 2 && level_dice(22) == 3 &&
           level_dice(27) == 3);
    puts("level select: 39-visit navigation, spawns and inventory OK");
}
