// SPDX-License-Identifier: GPL-2.0-only
#include "pacing.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    assert(pace_game_rate(30, 0) == 60);
    assert(pace_game_rate(60, 0) == 60);
    assert(pace_game_rate(30, 1) == 30);
    assert(pace_game_rate(60, 1) == 30);
    assert(pace_game_rate(0, 0) == 0);
    assert(pace_game_rate(24, 1) == 24);
    uint32_t now = 0xfff00000, serial = 0xffff0000;
    unsigned lead = 0;
    assert(!pace_delay(0, 0, 0));
    for (unsigned elapsed = 0; elapsed <= PACE_PERIOD * 2; ++elapsed) {
        uint32_t flip = 0xffffe100u;
        unsigned delay = pace_midpoint(flip, flip + elapsed);
        assert(elapsed + delay >= PACE_PERIOD / 2);
        if (delay) assert(elapsed + delay == PACE_PERIOD / 2 + 300);
        if (elapsed >= PACE_PERIOD / 2 + 300) assert(!delay);
    }
    assert(!pace_midpoint(now, now - 1));
    assert(!pace_lead(0, 27500));
    assert(pace_lead(0, 31000) >= 3000);
    assert(pace_lead(0, 42000) >= 12300);
    for (unsigned i = 0; i < 390; ++i) {
        if (i && !(i % 39)) assert(lead + PACE_PERIOD > 34000 + 1100);
        lead = pace_lead(lead, i % 39 ? 24400 : 34000);
    }
    lead = 0;
    for (unsigned i = 0; i < 500000; ++i) {
        // Include sparse missed refreshes, the two possible callback
        // positions relative to sampling, and clock and serial rollover.
        now += PACE_PERIOD + (i % 211 ? 0u : 16683u);
        serial++;
        unsigned ready = i % 211 ? 22532 : (i % 5 ? 36222 : 67000);
        unsigned previous = lead;
        lead = pace_lead(lead, ready);
        assert(lead <= PACE_MAX_LEAD);
        assert(lead + PACE_DECAY >= previous);
        if (i % 211 == 210) assert(!lead);
        uint32_t anchor = pace_anchor(now, serial, lead);
        assert(anchor);
        // Already displayed. No more than 1 us due to the sentinel bit.
        assert(pace_delay(anchor, serial, now) <= 1);
        assert(!pace_delay(anchor, serial, now + 1900000));
        assert(!pace_delay(anchor, serial, now - 100000));
        unsigned work = i % 40000;
        unsigned wait = pace_delay(anchor, serial + 1, now + work);
        unsigned budget = PACE_PERIOD - lead;
        if (work <= budget) {
            assert(work + wait >= budget && work + wait <= budget + 1);
        } else {
            assert(!wait);
        }
    }
    assert(pace_lead(0, 0xffffffffu) == PACE_MAX_LEAD);
    puts("Pacing matched 500000 scheduling decisions, including wrap and overruns");
    return 0;
}
