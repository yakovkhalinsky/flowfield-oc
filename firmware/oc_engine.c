/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The o_C port's engine: Flow Field - particles streaming through a
 * seeded flow field, singing. No audio path: the module's tick
 * advances the engine in samples, the sim runs at the web's frame
 * cadence inside that, and the notes that come out go to the rig as
 * CV and gates: the voice's pitch on A and its gate on B, the kick
 * on C, the hats on D (see parts/ff_engine.c). */
 *
 * This file is the unity unit the device build and the host tests
 * include; the platform below it provides the CV and the gates. */
#include <stdint.h>
#include <string.h>
#include "oc_port.h"
#include "ff_engine.h"

/* ------------------------------------------------------------ clock --- */
static uint32_t oc_samples;               /* the samples since power-on */
uint32_t ff_ticks(void) { return oc_samples; }

/* ------------------------------------------------------------- boot --- */
void oc_engine_init(void)
{
    ff_defaults();
}

/* the power-on: the field composed and the transport running (the
 * platform calls this when no saved project was loaded) */
void oc_power_on(void)
{
    ff_reseed(ff_set.seed);
    ff_playing = 1;
}

uint32_t oc_sample_rate(void) { return FF_FS; }

void oc_clock_advance(uint32_t samples)
{
    oc_samples += samples;
    ff_clock_advance_steps(samples);
}

/* the outputs' tick: a gate's end (the platform calls it beside the
 * clock advance, as it did for the port before this engine) */
void oc_out_tick(void)
{
    ff_out_tick();
}

/* the module's USB MIDI in: the engine takes none of it in P0 */
void oc_midi_in(uint32_t pkt)
{
    (void)pkt;
}

#include "../parts/ff_engine.c"   /* the field, the particles, the music */
#include "../parts/ff_clock.c"    /* the transport and the clocks */
#include "../parts/ff_view.c"     /* what the screen shows */
#include "../parts/ff_store.c"    /* the project's format */
