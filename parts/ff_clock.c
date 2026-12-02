/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The transport and the clocks.
 *
 * The platform advances the engine in samples (oc_clock_advance, in
 * the unity unit). The sim runs in 441-sample substeps (100 Hz, one
 * stepOnce of 0.6 web frames each) whenever the transport plays; the
 * music's steps fall on substep boundaries, the sim first and the
 * step after, as the web's frame loop has it. The internal clock
 * counts steps from the tempo; an external clock (24 ppqn on TR1,
 * latched by the platform) counts six pulses a step instead, the
 * first pulse after a start playing step 0. */
#include "ff_engine.h"

uint8_t ff_playing;
static int ff_clock_src;               /* 0 internal, 2 external */
static uint32_t ff_sub_acc;            /* samples toward the next substep */
static double ff_step_acc;             /* samples toward the next step */
static uint32_t ff_ext_pulses;         /* the pulses since the last start */
static uint32_t ff_last_pulse, ff_pulse_span;   /* the tempo estimate */

static double ff_step_samples(void)
{
    return (double)FF_FS * 60.0 / ((double)ff_set.tempo * 4.0);
}

void ff_clock_advance_steps(uint32_t samples)
{
    if (ff_playing) {
        uint32_t left = samples;
        while (left) {
            uint32_t bite = FF_SUBSTEP_SAMPLES - ff_sub_acc;
            if (bite > left)
                bite = left;
            ff_sub_acc += bite;
            left -= bite;
            if (ff_clock_src == 0)
                ff_step_acc += (double)bite;
            if (ff_sub_acc >= FF_SUBSTEP_SAMPLES) {
                ff_sub_acc = 0;
                ff_step_once(FF_SUBSTEP_DT);
                if (ff_clock_src == 0) {
                    double step_samples = ff_step_samples();
                    while (ff_step_acc >= step_samples) {
                        ff_step_acc -= step_samples;
                        ff_play_step((int)(ff_step_index % 16u));
                    }
                }
            }
        }
    }
}

void ff_transport_set(uint8_t request)
{
    if (request == 1) {                        /* start */
        ff_playing = 1;
    } else if (request == 2) {                 /* stop */
        ff_playing = 0;
        ff_all_notes_off();
    } else if (request == 3) {                 /* restart */
        ff_reset_music();
        ff_step_acc = 0;
        ff_sub_acc = 0;
        ff_ext_pulses = 0;
        ff_playing = 1;
    }
}

/* ------------------------------------------------------ the seam --- */
void oc_transport(uint8_t request)
{
    if (request)
        ff_transport_set(request);
}

uint8_t oc_playing(void) { return ff_playing; }

void oc_clock_source(uint8_t source)
{
    if (source == 0 || source == 2)
        ff_clock_src = source;
}

void oc_clock_pulse(void)
{
    if (ff_clock_src != 2)
        return;
    {
        uint32_t now = ff_ticks();
        if (ff_last_pulse) {
            ff_pulse_span = now - ff_last_pulse;
            if (ff_pulse_span) {
                /* a step is six pulses; the tempo follows the span */
                int t = (int)((double)FF_FS * 60.0 / ((double)ff_pulse_span * 24.0) + 0.5);
                if (t >= 30 && t <= 300)
                    ff_set.tempo = t;
            }
        }
        ff_last_pulse = now;
    }
    if (!ff_playing)
        return;
    if (ff_ext_pulses % 6u == 0u)
        ff_play_step((int)(ff_step_index % 16u));
    ff_ext_pulses++;
}

void oc_clock_start(void)
{
    ff_ext_pulses = 0;
    ff_last_pulse = 0;
    ff_reset_music();
    ff_playing = 1;
}
