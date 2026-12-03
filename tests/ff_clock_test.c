/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The clock test: the song's Clock setting (P0.2) at the engine's
 * side of the seam, where the follow is decided.
 *
 * (a) Int (the default): the platform's clock notifications - pulse
 *     calls, a start, even a latch offer - fed to the engine while
 *     it plays change nothing: the note log of a harassed 128-step
 *     run is the baseline's golden log (the pure-internal run, from
 *     the reference page) byte for byte.
 * (b) TR1: the latch is accepted; armed with no pulses the steps
 *     do not advance; pulses at a fixed span drive the steps (six
 *     a step) and set the tempo; the music they drive is the
 *     engine's own (the kick on its steps, four to the bar).
 * (c) The release: oc_clock_source(0) after a follow drops the
 *     gates and stops the transport, and the next start runs on
 *     the internal clock again.
 *
 * The settings are forced on the same deterministic path the
 * baseline uses, so the music under the clocks is reproducible. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define FF_NOTE_HOOK ff_clock_note_hook
void ff_clock_note_hook(uint32_t step, uint32_t part, int midi, int vel127);

#include "../firmware/oc_engine.c"

/* ------------------------------------------------ the platform --- */
static int gate_level[4];

void oc_cv_write(uint32_t ch, uint32_t pitch)
{
    (void)ch;
    (void)pitch;
}

void oc_gate_write(uint32_t ch, uint32_t on)
{
    if (ch < 4)
        gate_level[ch] = on ? 1 : 0;
}

/* -------------------------------------------------- the record --- */
typedef struct { uint32_t step, part; int midi, vel; } note_rec_t;
static note_rec_t notes[8192];
static unsigned n_notes;

/* the note log as text, in the baseline's own format, for (a) */
static char note_buf[1 << 16];
static size_t note_len;
static const char *const PART_NAME[FF_NTRK] = {"lead", "kick", "hat", "bass"};

void ff_clock_note_hook(uint32_t step, uint32_t part, int midi, int vel127)
{
    if (n_notes < sizeof notes / sizeof notes[0]) {
        notes[n_notes].step = step;
        notes[n_notes].part = part;
        notes[n_notes].midi = midi;
        notes[n_notes].vel = vel127;
        n_notes++;
    }
    note_len += (size_t)snprintf(note_buf + note_len, sizeof note_buf - note_len,
                                 "step %u part %s midi %d vel %d\n",
                                 step, part < FF_NTRK ? PART_NAME[part] : "?",
                                 midi, vel127);
}

static char *read_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *buf;
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(buf);
        return 0;
    }
    fclose(f);
    buf[n] = 0;
    return buf;
}

static int fails;
#define CHECK(cond, ...) do { \
        if (!(cond)) { \
            fprintf(stderr, "ff_clock: " __VA_ARGS__); \
            fputc('\n', stderr); \
            fails++; \
        } \
    } while (0)

static void force_settings(void)
{
    oc_tx_set(FF_TR_HATS, FF_TX_HAT_DEN, 100);
    oc_track_param_set(0, FF_P_BASS_VAR, 0);
    oc_track_param_set(0, FF_P_BASS_OCT, 0);
    oc_track_param_set(0, FF_P_BURST, 0);
    ff_set.snare_den = 1.0;   /* as the baseline forces it */
}

/* a fresh power-on on the forced path, the note record cleared */
static void power_on(void)
{
    n_notes = 0;
    note_len = 0;
    note_buf[0] = 0;
    memset(gate_level, 0, sizeof gate_level);
    oc_engine_init();
    force_settings();
    oc_power_on();
}

static void run_steps(uint32_t want)
{
    long guard = 0;
    while (ff_step_index < want && guard++ < 1000000) {
        oc_clock_advance(FF_SUBSTEP_SAMPLES);
        oc_out_tick();
    }
}

int main(void)
{
    uint32_t i;

    /* (a) Int: a 128-step run harassed with the platform's clock
     * notifications throughout; its log must be the golden one.
     * This run goes first, cold, as the baseline's runs do. */
    power_on();
    CHECK(oc_clock_wants_external() == 0, "the default Clock is not Int");
    {
        long guard = 0;
        while (ff_step_index < 128 && guard++ < 1000000) {
            oc_clock_pulse();          /* a pulse the song did not ask for */
            oc_clock_pulse();
            oc_clock_start();          /* a start from that clock */
            oc_clock_source(2);        /* the latch itself, offered */
            oc_clock_advance(FF_SUBSTEP_SAMPLES);
            oc_out_tick();
        }
    }
    CHECK(ff_step_index >= 128, "the harassed run stalled at step %u", ff_step_index);
    {
        char *want = read_file("tests/ff_baseline_notes.txt");
        CHECK(want != 0, "the golden note log is missing (run from the repo root)");
        if (want && strcmp(note_buf, want) != 0)
            CHECK(0, "Int: the harassed run's note log is not the golden log");
        free(want);
    }

    /* (b) TR1: armed without pulses, then driven by them */
    power_on();
    oc_track_param_set(0, FF_P_CLOCK, FF_CLOCK_TR1);
    CHECK(oc_clock_wants_external() == 1, "Clock=TR1 does not want the clock");
    oc_clock_advance(FF_FS * 2);
    oc_out_tick();
    CHECK(ff_step_index == 0, "TR1 armed: %u steps advanced with no clock", ff_step_index);
    oc_clock_source(2);                /* the platform's latch */
    oc_clock_start();
    n_notes = 0;
    {
        /* pulses at 788 samples: a 140 BPM 24 ppqn train */
        uint32_t pulse;
        for (pulse = 0; pulse < 6u * 32u; pulse++) {
            oc_clock_pulse();
            oc_clock_advance(788);
            oc_out_tick();
        }
    }
    CHECK(ff_step_index == 32, "TR1: %u steps from 32 steps of pulses", ff_step_index);
    CHECK(oc_tempo() == 140, "TR1: the tempo followed the pulses to %d, not 140",
          (int)oc_tempo());
    {
        unsigned kicks = 0;
        for (i = 0; i < n_notes; i++) {
            if (notes[i].part == FF_TR_KICK) {
                kicks++;
                CHECK(notes[i].step % 4u == 0, "TR1: a kick off its step (%u)",
                      notes[i].step);
            }
        }
        CHECK(kicks == 8, "TR1: %u kicks in 32 steps, not 8", kicks);
    }
    oc_clock_advance(FF_FS * 2);       /* the clock stops: no fall back */
    oc_out_tick();
    CHECK(ff_step_index == 32, "TR1: the steps crept to %u after the clock stopped",
          ff_step_index);

    /* (c) the release, and the internal clock on the next start */
    oc_clock_source(0);
    CHECK(oc_playing() == 0, "the release left the transport playing");
    CHECK(!gate_level[1] && !gate_level[2] && !gate_level[3],
          "the release left a gate up (B %d, C %d, D %d)",
          gate_level[1], gate_level[2], gate_level[3]);
    oc_track_param_set(0, FF_P_CLOCK, FF_CLOCK_INT);
    oc_transport(1);
    run_steps(40);
    CHECK(ff_step_index >= 40, "after the release the internal clock reached only step %u",
          ff_step_index);

    if (fails)
        return 1;
    printf("ff_clock: Int ignores TR1 outright; TR1 drives the steps at the "
           "pulsed tempo; the release hands the song back to its own clock\n");
    return 0;
}
