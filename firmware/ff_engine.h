/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The Flow Field engine: the shared state of its parts (parts/ff_*.c,
 * one unity unit under firmware/oc_engine.c).
 *
 * The engine is a port of the Flow Field web sequencer
 * (~/workspace/sumi/flow.html): particles stream through a seeded
 * flow field on a 640 x 720 stage (the web's reference size, S = 1),
 * divided into 18 pitch bands. Soloist particles crossing into a new
 * band sing the lead; the low half of the stream's centroid drives
 * the bass; a kick / snare / hats backbone runs under it. The bass
 * and the snare are computed (their patterns and densities draw from
 * the same stream of chance as the web's, in the same order) but
 * routed nowhere: the outs are the one voice (A its pitch, B its
 * gate), the kick (C) and the hats (D).
 *
 * Everything musical counts in double, as the web's numbers do, and
 * every chance choice draws from the one seeded mulberry32 stream,
 * in the web's call order: the host baseline (tests/) holds the port
 * to the web engine's own note log on the same seed. */
#ifndef FF_ENGINE_H_
#define FF_ENGINE_H_

#include <stdint.h>
#include "oc_port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the stage: the web's reference canvas, so the field's constants
 * (the wavelengths, the 9 px hysteresis, the speeds) are the web's */
#define FF_W 640.0
#define FF_H 720.0
#define FF_ROWS 18
#define FF_BAND (FF_H / FF_ROWS)          /* 40 */
#define FF_MAX_PARTICLES 256

/* the parts. Three of them are the panel's tracks - the voice, the
 * kick and the hats; the bass is a part but not a track: computed in
 * full and routed nowhere, like the snare. The note hook (and so the
 * baseline's log) names the parts by these ids. */
enum { FF_TR_LEAD = 0, FF_TR_KICK, FF_TR_HATS, FF_TR_BASS, FF_NTRK };
/* the tracks the panel selects among (the parts 0..2) */
#define FF_UI_TRACKS 3

/* the sample rate the engine counts at, and the sim's substep: the
 * sim runs at the web's own frame cadence, 60 Hz, one stepOnce of
 * one web frame a substep. The cadence is part of the physics - the
 * acceleration and the damping are per call, so a finer substep
 * would lower every particle's terminal speed (at 100 Hz x 0.6 the
 * stream tops out under the lead's speed gate and never sings). */
#define FF_FS 44100u
#define FF_SUBSTEP_SAMPLES (FF_FS / 60u)  /* 735 */
#define FF_SUBSTEP_DT 1.0                 /* web frames per substep */

/* the engine's time: the samples since power-on (oc_engine.c) */
uint32_t ff_ticks(void);

/* ------------------------------------------------------------ PRNG --- */
/* mulberry32, the web's own: the state and the draw, bit for bit */
typedef struct { uint32_t a; } ff_rng_t;
double ff_rng_next(ff_rng_t *g);

/* the one stream the music draws from (the web's `rng`) */
extern ff_rng_t ff_rng;

/* ------------------------------------------------------- parameters --- */
/* the global (song) parameters, P ids 0..7 and 14..18; the per-track
 * ones are P_MUTE (8) and the CV page's five (9..13, the E ids). The
 * bass's knobs are the song's, not a track's (14..17): the bass is
 * not a track any more, so they sit with the other song rows, the
 * way the web's Bass panel sits with its panels. FF_P_CLOCK (18) is
 * the clock's source: Int, or TR1 when the rig's clock is wanted. */
enum {
    FF_P_ROOT = 0, FF_P_SCALE, FF_P_FLOW, FF_P_TURB, FF_P_SOLO,
    FF_P_COUNT, FF_P_SWING, FF_P_BURST, FF_P_MUTE,
    FF_E_OCT = 9, FF_E_CENTS, FF_E_ACCENT, FF_E_SCALE, FF_E_OUTMODE,
    FF_P_BASS_MODE = 14, FF_P_BASS_VAR, FF_P_BASS_OCT, FF_P_BASS_GATE,
    FF_P_CLOCK, FF_P_COUNT_ALL
};
/* is a P id the song's (its value lives in the globals, not a track's)? */
#define FF_P_IS_GLOBAL(id) ((id) < FF_P_MUTE || (id) > FF_E_OUTMODE)
/* the per-track generator parameters (the TX ids) */
enum {
    FF_TX_MODE = 0, FF_TX_LEAD_DEN, FF_TX_MELODY, FF_TX_OCT,
    FF_TX_KICK_PAT, FF_TX_KICK_DEN, FF_TX_HAT_PAT, FF_TX_HAT_DEN,
    FF_TX_COUNT
};
/* the values the names describe */
enum { FF_SCALE_MINOR = 0, FF_SCALE_DORIAN, FF_SCALE_PENT, FF_SCALE_HARM };
enum { FF_MELODY_FREE = 0, FF_MELODY_HIGH, FF_MELODY_LOW, FF_MELODY_SMOOTH, FF_MELODY_LEAPS };
enum { FF_BASS_DRIVE = 0, FF_BASS_OCTAVE, FF_BASS_OFFBEAT, FF_BASS_PULSE };
enum { FF_KICK_FOUR = 0, FF_KICK_HALF, FF_KICK_OFFBEAT, FF_KICK_OFF };
enum { FF_HAT_OFFBEAT = 0, FF_HAT_16THS, FF_HAT_8THS, FF_HAT_OFF };
enum { FF_SNARE_BACK = 0, FF_SNARE_BEATS, FF_SNARE_OFF };   /* computed, not output */
enum { FF_STYLE_RIVER = 0, FF_STYLE_EDDIES, FF_STYLE_DRIFT, FF_STYLE_STORM };
enum { FF_OUT_GATE = 0, FF_OUT_TRIG, FF_OUT_CLOCK };
enum { FF_CLOCK_INT = 0, FF_CLOCK_TR1 };

/* the settings, live (the web eases its sliders toward targets; the
 * module's encoders write these directly, so there is nothing to ease) */
typedef struct {
    int32_t tempo;          /* BPM, 70..180 */
    uint32_t seed;
    int root_pc;            /* 0..11, A = 0 (the web's rootPc) */
    int scale;              /* an FF_SCALE_* */
    double flow;            /* the web's flowSpeed, 0.2..3.0 */
    double turb;            /* 0..3.0 */
    int soloist_target;     /* 1..12 */
    int target_count;       /* particles, 40..240 */
    double swing;           /* 0..0.9 of a step, on the odd 16ths */
    double burst;           /* 0..1 */
    int style;              /* an FF_STYLE_* */
    /* the lead */
    double lead_density;    /* 0..1 */
    int melody_mode;        /* an FF_MELODY_* */
    int lead_range_lo, lead_range_hi;   /* the range fence, rows */
    int lead_mask;          /* 1 = 16ths, 2 = 8ths, 4 = beats */
    double oct_chance;      /* 0..1 */
    /* the bass */
    int bass_mode;          /* an FF_BASS_* */
    int bass_mask;          /* as the lead's */
    double bass_var;        /* the colour-note variation, 0..1 */
    double bass_oct;        /* the octave pops, 0..1 */
    double bass_gate;       /* the gate length, 0.3..1.8 */
    /* the drums */
    int kick_pat, snare_pat, hat_pat;
    double kick_den, snare_den, hat_den;
    /* the clock's source, an FF_CLOCK_*: 0 = the module's own tempo
     * (TR1 is ignored), 1 = follow TR1 when the platform latches it */
    int clock_ext;
} ff_settings_t;

extern ff_settings_t ff_set;

/* per-track state the screen and the outs share */
extern int32_t ff_track_p[FF_NTRK][FF_P_COUNT_ALL];  /* the P and E values */
extern uint8_t ff_muted[FF_NTRK];

/* -------------------------------------------------------- the sim --- */
typedef struct {
    double x, y, vx, vy, life, size;
    int row;                /* the band it is in, -1 until placed */
    int sp;                 /* the species (visual on the web; drawn
                             * nowhere here, but its draw is spent) */
    uint8_t solo;
} ff_particle_t;

extern ff_particle_t ff_particles[FF_MAX_PARTICLES];
extern uint32_t ff_particle_count;
extern double ff_field_time;
extern uint32_t ff_total_crossings;

/* the field, for the screen: the particles' places in sim
 * coordinates, up to max of them, and how many were written */
typedef struct { int16_t x, y; uint8_t solo; } ff_pt_t;
uint32_t oc_field_points(ff_pt_t *out, uint32_t max);

void ff_seed_field(uint32_t seed);
void ff_seed_particles(uint32_t seed);
double ff_field_angle(double x, double y);
void ff_step_once(double dt);          /* one sim step of dt web frames */

/* the crossing queues the last sim steps left (drained by ff_play_step) */
typedef struct { int row; double speed; int particle; } ff_cross_t;
extern ff_cross_t ff_pending[28];
extern uint32_t ff_pending_n;
extern ff_cross_t ff_pending_lead[12];
extern uint32_t ff_pending_lead_n;

/* ------------------------------------------------------- the music --- */
/* one 16th step of the music (s is the step in the bar) */
void ff_play_step(int s);

/* the outs: A (channel 0) is the voice's pitch alone - it changes at
 * a note's onset and holds that pitch while the gate is down; B
 * (channel 1) is the voice's gate, parked at FF_GATE_PITCH so its
 * high level is the platform's own gate level; C (2) and D (3) are
 * the kick's and the hats' gates, written at FF_GATE_PITCH too -
 * their notes' pitches (36, 42, 46) sit at and under a volt, and
 * the kick's is the 0 V reference itself. The bass calls no output
 * at all. */
#define FF_GATE_PITCH (72 * 128)   /* six volts over the 0 V reference */

/* the outputs: a note on a part, at a sample time, for a length in
 * seconds. The pitch goes to the platform in its own unit (a 128th
 * of a semitone, 0 the note at 0 V) by way of oc_cv_write, and the
 * gate by way of oc_gate_write; ff_out_tick ends them. */
void ff_note_on(uint32_t tr, int midi, double vel, double at_samples, double dur_s);
void ff_all_notes_off(void);
void ff_gate_off(uint32_t tr);
uint8_t ff_gate_now(uint32_t tr);
void ff_out_tick(void);

/* the settings' defaults, the reseed, and the ROLL at its bar line
 * (ff_view.c owns the values; ff_engine.c owns the sim they drive) */
void ff_defaults(void);
void ff_reseed(uint32_t seed);
void ff_roll_check(int s);

/* the transport and the clocks (ff_clock.c) */
extern uint8_t ff_playing;
extern uint32_t ff_step_index;        /* the absolute step */
void ff_transport_set(uint8_t request);
void ff_clock_advance_steps(uint32_t samples);  /* the internal clock's share */
void ff_reset_music(void);                      /* the bar-zero state (ff_engine.c) */

/* the test hooks (the host baseline): the engine calls these when
 * they are defined, the way the FM-1's port called its note hook */
#ifdef FF_NOTE_HOOK
void FF_NOTE_HOOK(uint32_t step, uint32_t part, int midi, int vel127);
#endif
#ifdef FF_CROSS_HOOK
void FF_CROSS_HOOK(uint32_t step, const int *rows, uint32_t n,
                   const int *lead_rows, uint32_t nlead);
#endif

#ifdef __cplusplus
}
#endif

#endif
