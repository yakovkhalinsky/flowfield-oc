/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The baseline test: the C engine, driven through its real clock
 * (oc_clock_advance, 735 samples at a time, oc_out_tick beside it as
 * the platform calls it), on the forced-deterministic settings path,
 * must reproduce the reference web engine's own logs on seed 31415:
 *
 *   (a) the crossings each step drains   ff_baseline_crossings.txt
 *   (b) the note log, lead/bass/kick/hat  ff_baseline_notes.txt
 *
 * The goldens are generated from the page itself by
 * tests/gen_ff_baseline.js - never edited by hand, and regenerated
 * only from the reference flow.html. The settings are forced through
 * the seam (densities full, swing and burst zero, no bass variation
 * or octave pops, no lead octave jumps), so every chance call in the
 * run draws from the one seeded stream in the web's order.
 *
 * The output layer is checked against the note log too, on the
 * P0.1 routing: each lead note is one pitch write on A and one gate
 * rise on B (A itself is raised once, to hold the pitch); the kick
 * and the hats raise on C and D, every write there at the gate
 * pitch (P0.3: their notes' pitches sit at and under a volt); the bass's
 * notes - 128 of the 318 - must produce no CV or gate event on any
 * channel; and on stop the gates fall while A holds the last lead
 * pitch. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define FF_NOTE_HOOK ff_test_note_hook
#define FF_CROSS_HOOK ff_test_cross_hook
void ff_test_note_hook(uint32_t step, uint32_t part, int midi, int vel127);
void ff_test_cross_hook(uint32_t step, const int *rows, uint32_t n,
                        const int *lrows, uint32_t nl);

#include "../firmware/oc_engine.c"

/* ------------------------------------------------ the platform --- */
/* the outs, recorded by channel: A 0, B 1, C 2, D 3 */
static int gate_level[4];
static unsigned gate_on_calls[4];
static unsigned cv_calls[4];
static uint32_t last_cv[4];
static unsigned drum_cv_bad;   /* C/D writes off the gate pitch */

void oc_cv_write(uint32_t ch, uint32_t pitch)
{
    if (ch < 4) {
        cv_calls[ch]++;
        last_cv[ch] = pitch;
        if ((ch == 2 || ch == 3) && pitch != (uint32_t)FF_GATE_PITCH)
            drum_cv_bad++;
    }
}

void oc_gate_write(uint32_t ch, uint32_t on)
{
    if (ch < 4) {
        if (on)
            gate_on_calls[ch]++;
        gate_level[ch] = on ? 1 : 0;
    }
}

/* -------------------------------------------------- the record --- */
static char cross_buf[1 << 16];
static size_t cross_len;
static char note_buf[1 << 16];
static size_t note_len;
static unsigned note_count[FF_NTRK];
/* at the parts' ids (lead, kick, hat, bass): the log's words, so the
 * golden text is the web's part names whatever the ids are */
static const char *const PART_NAME[FF_NTRK] = {"lead", "kick", "hat", "bass"};

void ff_test_cross_hook(uint32_t step, const int *rows, uint32_t n,
                        const int *lrows, uint32_t nl)
{
    uint32_t i;
    cross_len += (size_t)snprintf(cross_buf + cross_len, sizeof cross_buf - cross_len,
                                  "step %u all ", step);
    if (!n)
        cross_len += (size_t)snprintf(cross_buf + cross_len, sizeof cross_buf - cross_len, "-");
    for (i = 0; i < n; i++)
        cross_len += (size_t)snprintf(cross_buf + cross_len, sizeof cross_buf - cross_len,
                                      "%s%d", i ? "," : "", rows[i]);
    cross_len += (size_t)snprintf(cross_buf + cross_len, sizeof cross_buf - cross_len, " lead ");
    if (!nl)
        cross_len += (size_t)snprintf(cross_buf + cross_len, sizeof cross_buf - cross_len, "-");
    for (i = 0; i < nl; i++)
        cross_len += (size_t)snprintf(cross_buf + cross_len, sizeof cross_buf - cross_len,
                                      "%s%d", i ? "," : "", lrows[i]);
    cross_len += (size_t)snprintf(cross_buf + cross_len, sizeof cross_buf - cross_len, "\n");
}

void ff_test_note_hook(uint32_t step, uint32_t part, int midi, int vel127)
{
    if (part < FF_NTRK)
        note_count[part]++;
    note_len += (size_t)snprintf(note_buf + note_len, sizeof note_buf - note_len,
                                 "step %u part %s midi %d vel %d\n",
                                 step, part < FF_NTRK ? PART_NAME[part] : "?", midi, vel127);
}

/* ---------------------------------------------------- the check --- */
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

static int compare(const char *what, const char *got, const char *want, const char *path)
{
    const char *g = got, *w = want;
    unsigned line = 1;
    if (!strcmp(got, want))
        return 0;
    while (*g && *w && *g == *w) {
        if (*g == '\n')
            line++;
        g++;
        w++;
    }
    fprintf(stderr, "ff_baseline: %s differs from %s at line %u\n", what, path, line);
    {
        char gl[256], wl[256];
        const char *s;
        size_t i;
        s = g;
        while (s > got && s[-1] != '\n') s--;
        for (i = 0; s[i] && s[i] != '\n' && i < 250; i++) gl[i] = s[i];
        gl[i] = 0;
        s = w;
        while (s > want && s[-1] != '\n') s--;
        for (i = 0; s[i] && s[i] != '\n' && i < 250; i++) wl[i] = s[i];
        wl[i] = 0;
        fprintf(stderr, "  got:  %s\n  want: %s\n", gl, wl);
    }
    return 1;
}

int main(void)
{
    char *want_cross, *want_notes;
    long guard = 0;
    int fails = 0;
    uint32_t tr;

    oc_engine_init();
    /* the forced-deterministic path, set through the seam */
    oc_tx_set(FF_TR_HATS, FF_TX_HAT_DEN, 100);
    oc_track_param_set(0, FF_P_BASS_VAR, 0);
    oc_track_param_set(0, FF_P_BASS_OCT, 0);
    oc_track_param_set(0, FF_P_BURST, 0);
    ff_set.snare_den = 1.0;   /* the snare has no seam knob in P0: force it here */
    oc_power_on();

    while (ff_step_index < 128 && guard++ < 100000) {
        oc_clock_advance(FF_SUBSTEP_SAMPLES);
        oc_out_tick();
    }
    if (ff_step_index < 128) {
        fprintf(stderr, "ff_baseline: the clock stalled at step %u\n", ff_step_index);
        return 1;
    }

    want_cross = read_file("tests/ff_baseline_crossings.txt");
    want_notes = read_file("tests/ff_baseline_notes.txt");
    if (!want_cross || !want_notes) {
        fprintf(stderr, "ff_baseline: the golden logs are missing "
                        "(run from the repo root; regenerate with tests/gen_ff_baseline.js)\n");
        return 1;
    }
    fails += compare("crossings", cross_buf, want_cross, "tests/ff_baseline_crossings.txt");
    fails += compare("note log", note_buf, want_notes, "tests/ff_baseline_notes.txt");

    /* the output layer, on the P0.1 routing (channels A 0, B 1, C 2, D 3) */
    {
        unsigned lead = note_count[FF_TR_LEAD], kick = note_count[FF_TR_KICK],
                 hat = note_count[FF_TR_HATS], bass = note_count[FF_TR_BASS];
        /* B rises once per lead note, C and D once per drum note, and
         * A rises once in the whole run: the pitch hold */
        if (gate_on_calls[1] != lead || gate_on_calls[2] != kick ||
            gate_on_calls[3] != hat || gate_on_calls[0] != 1) {
            fprintf(stderr, "ff_baseline: gate rises A %u B %u C %u D %u for "
                            "lead %u, kick %u, hat %u notes\n",
                    gate_on_calls[0], gate_on_calls[1], gate_on_calls[2],
                    gate_on_calls[3], lead, kick, hat);
            fails++;
        }
        /* one CV write per note on its channel, and one on B (the
         * gate's parked pitch) per lead note; the bass's notes write
         * nothing on any channel */
        if (cv_calls[0] != lead || cv_calls[1] != lead ||
            cv_calls[2] != kick || cv_calls[3] != hat) {
            fprintf(stderr, "ff_baseline: CV writes A %u B %u C %u D %u for "
                            "lead %u, kick %u, hat %u notes (the bass's %u are silent)\n",
                    cv_calls[0], cv_calls[1], cv_calls[2], cv_calls[3],
                    lead, kick, hat, bass);
            fails++;
        }
        if (last_cv[1] != (uint32_t)FF_GATE_PITCH) {
            fprintf(stderr, "ff_baseline: B is parked at %u, not the gate pitch %d\n",
                    last_cv[1], FF_GATE_PITCH);
            fails++;
        }
        /* the drums' gates stand at the gate pitch too (P0.3): every
         * write on C and D, not just the last */
        if (drum_cv_bad || last_cv[2] != (uint32_t)FF_GATE_PITCH ||
            last_cv[3] != (uint32_t)FF_GATE_PITCH) {
            fprintf(stderr, "ff_baseline: the drums wrote off the gate pitch "
                            "(%u bad writes; C last %u, D last %u, gate pitch %d)\n",
                    drum_cv_bad, last_cv[2], last_cv[3], FF_GATE_PITCH);
            fails++;
        }
        /* A holds the last lead note's pitch */
        {
            const char *p = note_buf;
            int last_lead = -1;
            while ((p = strstr(p, " part lead midi ")) != 0) {
                last_lead = atoi(p + 16);
                p += 16;
            }
            if (last_lead < 0 || last_cv[0] != (uint32_t)((last_lead - 36) * 128)) {
                fprintf(stderr, "ff_baseline: A holds %u, not the last lead pitch (midi %d)\n",
                        last_cv[0], last_lead);
                fails++;
            }
        }
    }
    if (getenv("FF_BASELINE_DUMP")) {
        FILE *f = fopen("tests/ff_baseline_crossings.c.txt", "wb");
        if (f) { fwrite(cross_buf, 1, cross_len, f); fclose(f); }
        f = fopen("tests/ff_baseline_notes.c.txt", "wb");
        if (f) { fwrite(note_buf, 1, note_len, f); fclose(f); }
    }
    oc_transport(2);                    /* the stop: the gates fall, A holds */
    oc_clock_advance(FF_FS);
    oc_out_tick();
    for (tr = 1; tr < 4; tr++) {
        if (gate_level[tr]) {
            fprintf(stderr, "ff_baseline: channel %u's gate never fell\n", tr);
            fails++;
        }
    }
    if (!gate_level[0]) {
        fprintf(stderr, "ff_baseline: A let go of the pitch at the stop\n");
        fails++;
    }

    if (fails)
        return 1;
    printf("ff_baseline: 128 steps, %u notes (lead %u, bass %u, kick %u, hat %u) - "
           "crossings and note log match the web engine\n",
           note_count[FF_TR_LEAD] + note_count[FF_TR_BASS] +
           note_count[FF_TR_KICK] + note_count[FF_TR_HATS],
           note_count[FF_TR_LEAD], note_count[FF_TR_BASS],
           note_count[FF_TR_KICK], note_count[FF_TR_HATS]);
    return 0;
}
