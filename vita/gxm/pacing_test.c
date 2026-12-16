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

    // --- TOCTOU guard tests (pace_vblank_guard_delay) ---
    {
        // Absent or stale reference must fall back to hardware wait (0).
        assert(pace_vblank_guard_delay(0, 100, 1000000, 100, 1016678) == 0);
        assert(pace_vblank_guard_delay(1, 100, 1000000, 100 + PACE_VBLANK_STALE + 1,
                                       1000000 + (PACE_VBLANK_STALE + 2) * PACE_REFRESH - 5) == 0);

        // Exact serial=268 hwpasslf01 case: arriving 5 us before vblank V+1.
        uint32_t t0 = 0xfffef000u; // spans 32-bit us rollover
        uint32_t v0 = 0xfffffffeu; // spans 32-bit vcount rollover
        uint32_t edge = t0 + PACE_REFRESH;
        assert(pace_vblank_guard_delay(1, v0, t0, v0, edge - 5u) == 5u + PACE_VBLANK_MARGIN);
        assert(pace_vblank_guard_delay(1, v0, t0, v0, edge) == PACE_VBLANK_MARGIN);
        assert(pace_vblank_guard_delay(1, v0, t0, v0, edge - PACE_VBLANK_GUARD) ==
               PACE_VBLANK_GUARD + PACE_VBLANK_MARGIN);
        assert(pace_vblank_guard_delay(1, v0, t0, v0, edge - PACE_VBLANK_GUARD - 1u) == 0);

        // Full sweep across one refresh plus small positive drift past predicted edge.
        for (unsigned e = 0; e <= PACE_REFRESH + 5000u; ++e) {
            uint32_t sample = t0 + e;
            unsigned d = pace_vblank_guard_delay(1, v0, t0, v0, sample);
            if (e < PACE_REFRESH - PACE_VBLANK_GUARD) {
                assert(d == 0);
            } else if (e <= PACE_REFRESH) {
                assert(d == (PACE_REFRESH - e) + PACE_VBLANK_MARGIN);
            } else if (e <= PACE_REFRESH + PACE_VBLANK_PAST_MAX) {
                assert(d == PACE_VBLANK_MARGIN);
            } else {
                // Absurdly stale clock jump (>4 ms past predicted edge) falls back.
                assert(d == 0);
            }
        }

        // Across vcount rollover (age = 3 refreshes) with 5 us before next vblank.
        uint32_t v3 = v0 + 3u;
        uint32_t edge4 = t0 + 4u * PACE_REFRESH;
        assert(pace_vblank_guard_delay(1, v0, t0, v3, edge4 - 5u) == 5u + PACE_VBLANK_MARGIN);

        // Simulate gxm_pace TOCTOU race for both 60 Hz (refreshes=1) and 30 Hz (refreshes=2):
        // hardware vblank ticks if sceDisplayWaitVblankStartMulti is entered within 50 us of edge.
        for (unsigned refreshes = 1; refreshes <= 2; ++refreshes) {
            for (unsigned before_edge = 0; before_edge <= 2000; before_edge += 5) {
                uint32_t ref_v = 1000u;
                uint32_t ref_t = 5000000u;
                uint32_t hw_t = ref_t + PACE_REFRESH - before_edge;
                uint32_t cur_v = ref_v;
                uint32_t target_v = ref_v + refreshes;
                int retries = 0;
                uint32_t waited = 0;
                while ((int32_t)(target_v - cur_v) > 0) {
                    unsigned rem = target_v - cur_v;
                    unsigned g = retries < 8 ?
                        pace_vblank_guard_delay(1, ref_v, ref_t, cur_v, hw_t) : 0;
                    if (g) {
                        hw_t += g;
                        waited += g;
                        cur_v = ref_v + (hw_t - ref_t) / PACE_REFRESH;
                        ++retries;
                    } else {
                        // Hardware WaitVblankStartMulti(rem): must NEVER be called within 50 us of edge!
                        uint32_t next_edge = ref_t + (cur_v - ref_v + 1u) * PACE_REFRESH;
                        assert(next_edge - hw_t > 50u);
                        uint32_t dest_edge = ref_t + (cur_v - ref_v + rem) * PACE_REFRESH;
                        waited += dest_edge - hw_t;
                        hw_t = dest_edge;
                        cur_v += rem;
                        break;
                    }
                }
                assert(cur_v == target_v);
                assert(waited <= (refreshes - 1u) * PACE_REFRESH + before_edge + PACE_VBLANK_MARGIN + 5u);
            }
        }
    }

    // --- 60 Hz adaptive lead & pipeline transition tests ---
    {
        // Light scenes (slack >= PACE60_HEADROOM): zero lead, zero added latency.
        assert(pace60_lead(0, 0, PACE60_HEADROOM, 1) == 0);
        assert(pace60_lead(0, 0, 12000, 1) == 0);

        // Pipeline-delay anti-windup: 3 in-flight frames all started with frame_lead=0
        // and slack=1300 us must NOT double- or triple-integrate.
        unsigned l60 = 0;
        for (int i = 0; i < 3; ++i) {
            l60 = pace60_lead(l60, 0, 1300, 1);
            assert(l60 == PACE60_HEADROOM - 1300);
        }
        // Once a frame with frame_lead=l60 completes with full headroom, lead decays gently.
        unsigned after_good = pace60_lead(l60, l60, PACE60_HEADROOM, 1);
        assert(after_good == l60 - PACE60_DECAY);
        // A vb=2 miss never inflates lead further; it decays.
        assert(pace60_lead(l60, l60, 500, 2) == l60 - PACE60_DECAY);

        // End-to-end closed-loop 60 Hz display pipeline simulator covering:
        //   1) hwtour01 L395..415 (light -> 1->2 refresh cliff at 19.31 ms)
        //   2) hwpasslf01 serial=385..400 (2->3 refresh cliff at 33.75..35.8 ms)
        //   3) hwpassbk01 serial=34..48 (2->3 refresh cliff at 35.29..38.8 ms)
        //   4) Return to light scene (smooth decay back to lead=0 with vb=1)
        const unsigned hwtour_ready[] = {
            12722, 12777, 12839, 12545, 15993, 15780, 14761, 19306,
            16784, 16691, 17954, 16738, 16740, 17967, 16735, 16790
        };
        // Unblocked work latencies (sv + cl_work + scene + gpu) for 20 Hz SIM ticks
        // interleaved with non-SIM frames on skool1 Lift and potears1 Bank.
        const unsigned lift_ready[] = {
            21305, 21340, 31408, 23873, 24400, 33745, 24800, 25700,
            34600, 25500, 25800, 34800, 25600, 26000, 36200, 26000, 26100, 38500
        };
        const unsigned bank_ready[] = {
            25301, 25004, 32001, 27918, 25272, 35292, 26100, 26700,
            33700, 26600, 26900, 34200, 26500, 26800, 36800, 26700, 26800, 39200
        };
        const struct { const unsigned *ready; unsigned count; unsigned init_depth; } scenarios[] = {
            { hwtour_ready, (unsigned)(sizeof(hwtour_ready) / sizeof(hwtour_ready[0])), 1 },
            { lift_ready, (unsigned)(sizeof(lift_ready) / sizeof(lift_ready[0])), 2 },
            { bank_ready, (unsigned)(sizeof(bank_ready) / sizeof(bank_ready[0])), 2 }
        };
        for (unsigned s = 0; s < 3; ++s) {
            uint32_t v = 100u;
            uint32_t prev_flip_v = v + scenarios[s].init_depth;
            unsigned cur_lead = 0;
            // Ring of in-flight frames with realistic multi-frame display feedback delay.
            typedef struct { uint32_t start_us; unsigned actual_lead; unsigned ready_us; } PipeItem;
            PipeItem pipe[32];
            unsigned head = 0, tail = 0;
            // Simulate ramp + 350 light frames to verify decay back to 0.
            unsigned total = scenarios[s].count + 350u;
            for (unsigned f = 0; f < total; ++f) {
                uint32_t target_v = v + 1u;
                while (head < tail) {
                    PipeItem item = pipe[head & 31u];
                    uint32_t gpu_done = item.start_us + item.ready_us;
                    uint32_t earliest_enter = prev_flip_v * PACE_REFRESH + 20u;
                    uint32_t enter = gpu_done > earliest_enter ? gpu_done : earliest_enter;
                    uint32_t flip_v = enter / PACE_REFRESH + 1u;
                    uint32_t flip_us = flip_v * PACE_REFRESH;
                    if (flip_us <= target_v * PACE_REFRESH - cur_lead) {
                        unsigned vb = flip_v - prev_flip_v;
                        assert(vb == 1); // ZERO dropped refreshes across all ramps and decay!
                        cur_lead = pace60_lead(cur_lead, item.actual_lead, flip_us - enter, vb);
                        prev_flip_v = flip_v;
                        ++head;
                    } else {
                        break;
                    }
                }
                // Light prefix on hwtour (first 4 frames <= 12.84 ms) must keep lead == 0.
                if (s == 0 && f < 4) assert(cur_lead == 0);
                uint32_t ref_v = prev_flip_v;
                uint32_t ref_us = ref_v * PACE_REFRESH;
                uint32_t start_us;
                unsigned actual_lead = 0;
                if (cur_lead) {
                    uint32_t slot = 0;
                    uint32_t arrived = target_v * PACE_REFRESH - PACE_REFRESH + 4000u;
                    int wait = pace60_schedule(1, ref_v, ref_us, target_v, cur_lead, arrived, &slot);
                    assert(wait >= 0 && slot == target_v);
                    start_us = arrived + (unsigned)wait;
                    actual_lead = pace60_actual_lead(1, ref_v, ref_us, slot, start_us);
                } else {
                    start_us = target_v * PACE_REFRESH;
                }
                v = target_v;
                unsigned ready = f < scenarios[s].count ? scenarios[s].ready[f] : 11000u;
                pipe[tail++ & 31u] = (PipeItem){ start_us, actual_lead, ready };
            }
            while (head < tail) {
                PipeItem item = pipe[head++ & 31u];
                uint32_t gpu_done = item.start_us + item.ready_us;
                uint32_t earliest_enter = prev_flip_v * PACE_REFRESH + 20u;
                uint32_t enter = gpu_done > earliest_enter ? gpu_done : earliest_enter;
                uint32_t flip_v = enter / PACE_REFRESH + 1u;
                uint32_t flip_us = flip_v * PACE_REFRESH;
                unsigned vb = flip_v - prev_flip_v;
                assert(vb == 1);
                cur_lead = pace60_lead(cur_lead, item.actual_lead, flip_us - enter, vb);
                prev_flip_v = flip_v;
            }
            assert(cur_lead == 0); // Fully decayed back to zero lead on light scenes.
        }

        // Schedule overrun / late arrival clamps slot forward without bursting, and stale returns -1.
        uint32_t slot = 0;
        uint32_t ref_v = 0xfffffffeu, ref_us = 0xfffff000u;
        // Arriving 2.5 refreshes late past (ref_v+1)*P - 3000 advances slot by 2.
        uint32_t late_now = ref_us + PACE_REFRESH - 3000u + 2u * PACE_REFRESH + 5000u;
        assert(pace60_schedule(1, ref_v, ref_us, ref_v + 1u, 3000u, late_now, &slot) == 0);
        assert(slot == ref_v + 3u);
        assert(pace60_schedule(0, ref_v, ref_us, ref_v + 1u, 3000u, late_now, &slot) == -1);
        assert(pace60_schedule(1, ref_v, ref_us, ref_v + 50u, 3000u, late_now, &slot) == -1);
    }
    puts("TOCTOU guard and 60 Hz adaptive pacing passed all edge, ramp, rollover and decay tests");
    return 0;
}
