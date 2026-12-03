/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The Flow Field engine: the field, the particles and the music.
 *
 * A port of the web sequencer's engine (~/workspace/sumi/flow.html),
 * function for function and constant for constant, counting in double
 * as the web's numbers do. Where the web draws on Math.random (the
 * density gates, the humanised velocities, the colour picks, the
 * octave pops), this draws on the one seeded stream, in the same
 * call order - the baseline test (tests/) is the judge of that.
 *
 * The voices are not voices here: the outs are CV and gates for the
 * rig (oc_cv_write / oc_gate_write, the platform's side of
 * oc_port.h), and the one voice is split across two of them - A
 * carries its pitch alone and holds it, B carries its gate. The
 * kick and the hats carry their pitch and gate on their own outs,
 * C and D. The bass and the snare are computed and routed nowhere. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ff_engine.h"

#define FF_PI 3.14159265358979323846   /* the web's Math.PI */

ff_rng_t ff_rng;
ff_settings_t ff_set;
int32_t ff_track_p[FF_NTRK][FF_P_COUNT_ALL];
uint8_t ff_muted[FF_NTRK];

ff_particle_t ff_particles[FF_MAX_PARTICLES];
uint32_t ff_particle_count;
double ff_field_time;
uint32_t ff_total_crossings;

ff_cross_t ff_pending[28];
uint32_t ff_pending_n;
ff_cross_t ff_pending_lead[12];
uint32_t ff_pending_lead_n;

/* ------------------------------------------------------------ PRNG --- */
#ifdef FF_RNG_COUNT
uint32_t ff_rng_draws;                 /* the baseline test's draw counter */
#endif
double ff_rng_next(ff_rng_t *g)
{
    uint32_t t;
#ifdef FF_RNG_COUNT
    ff_rng_draws++;
#endif
    g->a += 0x6D2B79F5u;
    t = g->a;
    t = (t ^ (t >> 15)) * (t | 1u);
    t = (t + ((t ^ (t >> 7)) * (t | 61u))) ^ t;
    return (double)(t ^ (t >> 14)) / 4294967296.0;
}

/* the music's chance: the web's Math.random, seeded (see the header) */
static double frand(void) { return ff_rng_next(&ff_rng); }
/* the humanised velocity: 0.85 .. 1.15, the web's hum() */
static double fhum(void) { return 0.85 + frand() * 0.3; }

/* ----------------------------------------------------------- scales --- */
static const int FF_SCALES[4][7] = {
    {0, 2, 3, 5, 7, 8, 10},        /* minor */
    {0, 2, 3, 5, 7, 9, 10},        /* dorian */
    {0, 3, 5, 7, 10, 0, 0},        /* minor pentatonic (5 notes) */
    {0, 2, 3, 5, 7, 8, 11}         /* harmonic minor */
};
static const int FF_SCALE_LEN[4] = {7, 7, 5, 7};

static int ff_row_to_midi(int row, int root_pc)
{
    int from_top = (FF_ROWS - 1) - row;
    int len = FF_SCALE_LEN[ff_set.scale & 3];
    return 45 + root_pc + FF_SCALES[ff_set.scale & 3][from_top % len]
         + (from_top / len) * 12;
}

/* ------------------------------------------------------------ field --- */
static double ff_phases[6];
static const double FF_STYLE_F[4] = {1.0, 1.7, 0.55, 1.25};
static const double FF_STYLE_T[4] = {1.0, 2.0, 0.4, 2.6};
static const double FF_STYLE_TB[4] = {1.0, 1.15, 0.8, 1.5};

void ff_seed_field(uint32_t seed)
{
    ff_rng_t r = {seed};
    int i;
    for (i = 0; i < 6; i++)
        ff_phases[i] = ff_rng_next(&r) * FF_PI * 2.0;   /* the web's order: (r()*PI)*2 */
}

double ff_field_angle(double x, double y)
{
    int st = ff_set.style & 3;
    double f = FF_STYLE_F[st];                    /* S = 1 */
    double s1, s2, s3, s4, s5, s6;
    x *= f;
    y *= f;
    s1 = sin(x * 0.021 + ff_phases[0]);
    s2 = cos(y * 0.017 + ff_phases[1]);
    s3 = sin((x + y) * 0.011 + ff_phases[2] + ff_field_time * 0.11);
    s4 = cos((x - y) * 0.024 + ff_phases[3] - ff_field_time * 0.07);
    s5 = sin(x * 0.049 - y * 0.033 + ff_phases[4] + ff_field_time * 0.05) * 0.6;
    s6 = cos(y * 0.043 + x * 0.019 + ff_phases[5]) * 0.6;
    return (s1 + s2 + s3 + s4 + s5 + s6) / 4.2 * FF_PI * ff_set.turb * FF_STYLE_TB[st];
}

/* -------------------------------------------------------- particles --- */
static void ff_spawn(ff_rng_t *r, int anywhere, ff_particle_t *p)
{
    double u = ff_rng_next(r);
    p->sp = u < 0.4 ? 0 : u < 0.66 ? 1 : u < 0.86 ? 2 : 3;
    p->x = ff_rng_next(r) * FF_W;
    p->y = anywhere ? ff_rng_next(r) * FF_H : ff_rng_next(r) * FF_H * 0.3;
    p->vx = 0;
    p->vy = 0;
    p->life = 400.0 + ff_rng_next(r) * 600.0;
    p->row = -1;
    p->size = 0.8 + ff_rng_next(r) * 0.7;
    p->solo = 0;
}

void ff_seed_particles(uint32_t seed)
{
    ff_rng_t r = {seed ^ 0x51abu};
    uint32_t i;
    ff_particle_count = 0;
    for (i = 0; i < (uint32_t)ff_set.target_count && i < FF_MAX_PARTICLES; i++) {
        ff_particle_t *p = &ff_particles[ff_particle_count++];
        ff_spawn(&r, 1, p);
        p->row = (int)floor(p->y / FF_BAND);
        if (p->row < 0) p->row = 0;
        if (p->row > FF_ROWS - 1) p->row = FF_ROWS - 1;
        p->solo = (int)i < ff_set.soloist_target ? 1 : 0;
    }
}

uint32_t oc_field_points(ff_pt_t *out, uint32_t max)
{
    uint32_t i, n = ff_particle_count < max ? ff_particle_count : max;
    for (i = 0; i < n; i++) {
        out[i].x = (int16_t)ff_particles[i].x;
        out[i].y = (int16_t)ff_particles[i].y;
        out[i].solo = ff_particles[i].solo;
    }
    return n;
}

static uint32_t ff_sim_frame;

void ff_step_once(double dt)
{
    uint32_t i, w;
    int st = ff_set.style & 3;

    ff_field_time += dt * 0.016 * FF_STYLE_T[st];   /* the field is never frozen here */

    w = 0;
    for (i = 0; i < ff_particle_count; i++) {
        ff_particle_t *p = &ff_particles[i];
        double a = ff_field_angle(p->x, p->y);
        double sp, max, depth;
        int row;
        p->vx += cos(a) * 0.055 * ff_set.flow * dt;
        p->vy += sin(a) * 0.055 * ff_set.flow * dt;
        p->vx *= 0.965;
        p->vy *= 0.965;
        sp = hypot(p->vx, p->vy);
        max = 2.6 * ff_set.flow + 0.4;
        if (sp > max) {
            p->vx *= max / sp;
            p->vy *= max / sp;
        }
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        if (p->x < 0) p->x += FF_W;
        if (p->x >= FF_W) p->x -= FF_W;
        if (p->y < 0) p->y += FF_H;
        if (p->y >= FF_H) p->y -= FF_H;
        row = (int)floor(p->y / FF_BAND);
        if (row < 0) row = 0;
        if (row > FF_ROWS - 1) row = FF_ROWS - 1;
        if (p->row >= 0 && row != p->row) {
            /* the hysteresis: 9 px inside the new band, or it is jitter */
            depth = row > p->row ? (p->y - row * FF_BAND)
                                 : ((row + 1) * FF_BAND - p->y);
            if (depth > 9.0) {
                if (ff_pending_n < 28) {
                    ff_pending[ff_pending_n].row = row;
                    ff_pending[ff_pending_n].speed = sp;
                    ff_pending[ff_pending_n].particle = (int)i;
                    ff_pending_n++;
                } else {
                    memmove(&ff_pending[0], &ff_pending[1], 27 * sizeof ff_pending[0]);
                    ff_pending[27].row = row;
                    ff_pending[27].speed = sp;
                    ff_pending[27].particle = (int)i;
                }
                if (p->solo) {
                    if (ff_pending_lead_n < 12) {
                        ff_pending_lead[ff_pending_lead_n].row = row;
                        ff_pending_lead[ff_pending_lead_n].speed = sp;
                        ff_pending_lead[ff_pending_lead_n].particle = (int)i;
                        ff_pending_lead_n++;
                    } else {
                        memmove(&ff_pending_lead[0], &ff_pending_lead[1], 11 * sizeof ff_pending_lead[0]);
                        ff_pending_lead[11].row = row;
                        ff_pending_lead[11].speed = sp;
                        ff_pending_lead[11].particle = (int)i;
                    }
                }
                ff_total_crossings++;
                p->row = row;
            }
        } else {
            p->row = row;
        }
        p->life -= dt;
        if (p->life > 0) {
            if (w != i)
                ff_particles[w] = *p;
            w++;
        }
    }
    ff_particle_count = w;

    /* the count glides: at most 3 in or out a frame, soloists first
     * kept, as the web has it */
    if (ff_particle_count < (uint32_t)ff_set.target_count) {
        uint32_t add = (uint32_t)ff_set.target_count - ff_particle_count;
        if (add > 3) add = 3;
        for (i = 0; i < add && ff_particle_count < FF_MAX_PARTICLES; i++) {
            ff_particle_t *p = &ff_particles[ff_particle_count++];
            ff_spawn(&ff_rng, 1, p);
            p->row = (int)floor(p->y / FF_BAND);
            if (p->row < 0) p->row = 0;
            if (p->row > FF_ROWS - 1) p->row = FF_ROWS - 1;
            p->solo = 0;
        }
    } else if (ff_particle_count > (uint32_t)ff_set.target_count) {
        uint32_t n = ff_particle_count - (uint32_t)ff_set.target_count;
        if (n > 3) n = 3;
        for (i = ff_particle_count; i-- > 0 && n > 0;) {
            if (!ff_particles[i].solo) {
                memmove(&ff_particles[i], &ff_particles[i + 1],
                        (ff_particle_count - i - 1) * sizeof ff_particles[0]);
                ff_particle_count--;
                n--;
            }
        }
        if (n > 0) {
            memmove(&ff_particles[0], &ff_particles[n],
                    (ff_particle_count - n) * sizeof ff_particles[0]);
            ff_particle_count -= n;
        }
    }

    ff_sim_frame++;
    if (ff_sim_frame % 12 == 0) {
        uint32_t solos = 0, cand[FF_MAX_PARTICLES], ncand = 0;
        for (i = 0; i < ff_particle_count; i++)
            if (ff_particles[i].solo)
                solos++;
        if ((int)solos < ff_set.soloist_target) {
            for (i = 0; i < ff_particle_count; i++)
                if (!ff_particles[i].solo)
                    cand[ncand++] = i;
            if (ncand)
                ff_particles[cand[(uint32_t)floor(frand() * (double)ncand)]].solo = 1;
        } else if ((int)solos > ff_set.soloist_target) {
            for (i = 0; i < ff_particle_count; i++)
                if (ff_particles[i].solo)
                    cand[ncand++] = i;
            if (ncand)
                ff_particles[cand[(uint32_t)floor(frand() * (double)ncand)]].solo = 0;
        }
    }
}

/* --------------------------------------------------------- the outs --- */
/* a note's place on its part: the pitch written, the gate up, and
 * the sample the gate falls at. A note still waiting for its swung
 * start sits in the same place, with its pitch unwritten. */
static double ff_on_at[FF_NTRK], ff_off_at[FF_NTRK];
static int32_t ff_on_pitch[FF_NTRK];
static uint8_t ff_gate_is_on[FF_NTRK], ff_on_pending[FF_NTRK];
int16_t ff_last_note[FF_NTRK];
uint8_t ff_gate_seen_flag[FF_NTRK];

/* the channels: A the voice's pitch, B the voice's gate, C the kick,
 * D the hats. The platform shows a channel's pitch only while its
 * gate is up, so A is held up from the first note on - its pitch is
 * the output, and B's fall is what rests. The drums stand at
 * FF_GATE_PITCH while their gates are up, not at their notes'
 * pitches (see ff_out_tick). */
enum { FF_CH_A = 0, FF_CH_B, FF_CH_C, FF_CH_D };
static const uint8_t FF_PART_CH[FF_NTRK] = {FF_CH_A, FF_CH_C, FF_CH_D, FF_CH_A};
static uint8_t ff_pitch_hold;          /* A is held up, holding the pitch */

static uint32_t ff_gate_ch(uint32_t tr)
{
    return tr == FF_TR_LEAD ? FF_CH_B : FF_PART_CH[tr];
}

static int32_t ff_cv_pitch(uint32_t tr, int midi)
{
    int32_t p = (int32_t)(midi - 36) * 128;
    p += ff_track_p[tr][FF_E_OCT] * 12 * 128;
    p += ff_track_p[tr][FF_E_CENTS] * 128 / 100;
    return p;
}

void ff_note_on(uint32_t tr, int midi, double vel, double at_samples, double dur_s)
{
    (void)vel;                       /* the CV has no level to give it */
    if (tr >= FF_NTRK)
        return;
    if (ff_track_p[tr][FF_E_OUTMODE] == FF_OUT_TRIG && dur_s > 0.005)
        dur_s = 0.005;               /* a trigger's pulse, not a gate */
    ff_on_pitch[tr] = ff_cv_pitch(tr, midi);
    ff_on_at[tr] = at_samples;
    ff_off_at[tr] = at_samples + dur_s * (double)FF_FS;
    ff_on_pending[tr] = 1;
    ff_last_note[tr] = (int16_t)midi;
}

void ff_out_tick(void)
{
    double now = (double)ff_ticks();
    uint32_t tr;
    for (tr = 0; tr < FF_NTRK; tr++) {
        if (ff_on_pending[tr] && now >= ff_on_at[tr]) {
            ff_on_pending[tr] = 0;
            if (tr == FF_TR_LEAD) {
                /* the voice, split: the pitch onto A (written before
                 * the hold rises, so A never shows the old pitch),
                 * then the gate onto B, parked at the gate's level */
                oc_cv_write(FF_CH_A, (uint32_t)ff_on_pitch[tr]);
                if (!ff_pitch_hold) {
                    oc_gate_write(FF_CH_A, 1);
                    ff_pitch_hold = 1;
                }
                oc_cv_write(FF_CH_B, FF_GATE_PITCH);
                oc_gate_write(FF_CH_B, 1);
            } else {
                /* the drums write the gate pitch, like B: the kick's
                 * note (36) is the 0 V reference itself, so its own
                 * pitch would hold C at 0 V high and low - no pulse
                 * at all - and the hats' notes (42/46) sit under a
                 * volt. A drum's identity is its gate; closed and
                 * open hats differ by the gate's length alone */
                oc_cv_write(FF_PART_CH[tr], FF_GATE_PITCH);
                oc_gate_write(FF_PART_CH[tr], 1);
            }
            ff_gate_is_on[tr] = 1;
            ff_gate_seen_flag[tr] = 1;
        }
        if (ff_gate_is_on[tr] && now >= ff_off_at[tr]) {
            oc_gate_write(ff_gate_ch(tr), 0);
            ff_gate_is_on[tr] = 0;
        }
    }
}

void ff_all_notes_off(void)
{
    uint32_t tr;
    for (tr = 0; tr < FF_NTRK; tr++)
        ff_gate_off(tr);
}

void ff_gate_off(uint32_t tr)
{
    if (tr >= FF_NTRK)
        return;
    ff_on_pending[tr] = 0;
    if (ff_gate_is_on[tr]) {
        oc_gate_write(ff_gate_ch(tr), 0);   /* the voice's gate is B: A holds */
        ff_gate_is_on[tr] = 0;
    }
}

uint8_t ff_gate_now(uint32_t tr)
{
    return tr < FF_NTRK ? ff_gate_is_on[tr] : 0;
}

/* --------------------------------------------------------- the music --- */
static int ff_last_bass_midi = 45;
static int ff_bass_colour_pc = -1;
static uint32_t ff_step_count;
static int ff_row_cooldown[FF_ROWS];
static int ff_last_lead_row = -1;      /* the web's null */
uint32_t ff_step_index;                  /* the step the next play is for */

#ifdef FF_NOTE_HOOK
static int ff_vel127(double vel)
{
    int v = (int)(vel * 127.0 + 0.5);
    return v < 0 ? 0 : v > 127 ? 127 : v;
}
#endif

void ff_play_step(int s)
{
    ff_cross_t evts[28], lead_evts[12];
    ff_roll_check(s);
    uint32_t nevts = ff_pending_n, nlead = ff_pending_lead_n, i;
    double at = (double)ff_ticks();
    double step_s = 60.0 / (double)ff_set.tempo / 4.0;
    int drums_on = !(ff_muted[FF_TR_KICK] && ff_muted[FF_TR_HATS]);

    memcpy(evts, ff_pending, nevts * sizeof evts[0]);
    memcpy(lead_evts, ff_pending_lead, nlead * sizeof lead_evts[0]);
    ff_pending_n = 0;
    ff_pending_lead_n = 0;

#ifdef FF_CROSS_HOOK
    {
        int rows[28], lrows[12];
        for (i = 0; i < nevts; i++) rows[i] = evts[i].row;
        for (i = 0; i < nlead; i++) lrows[i] = lead_evts[i].row;
        FF_CROSS_HOOK(ff_step_index, rows, nevts, lrows, nlead);
    }
#endif

    if (drums_on) {
        double t_s = (s % 2 == 1) ? at + ff_set.swing * step_s * (double)FF_FS : at;
        int kick_hit = ff_set.kick_pat == FF_KICK_FOUR ? (s % 4 == 0)
                     : ff_set.kick_pat == FF_KICK_HALF ? (s == 0 || s == 8)
                     : ff_set.kick_pat == FF_KICK_OFFBEAT ? (s == 4 || s == 12) : 0;
        if (kick_hit && frand() < ff_set.kick_den) {
            double vel = fhum();
            if (!ff_muted[FF_TR_KICK]) {
                ff_note_on(FF_TR_KICK, 36, vel, at, 0.24);
#ifdef FF_NOTE_HOOK
                FF_NOTE_HOOK(ff_step_index, FF_TR_KICK, 36, ff_vel127(vel));
#endif
            }
        }
        {
            int snare_hit = ff_set.snare_pat == FF_SNARE_BACK ? (s == 4 || s == 12)
                          : ff_set.snare_pat == FF_SNARE_BEATS ? (s % 4 == 0) : 0;
            if (snare_hit && frand() < ff_set.snare_den) {
                /* computed, and its chance spent, but routed nowhere */
                double vel = (nevts >= 6 ? 1.0 : 0.75) * fhum();
                (void)vel;
            }
        }
        {
            int hat_hit = 0, hat_open = 0;
            double hat_vel = 0.6;
            if (ff_set.hat_pat == FF_HAT_OFFBEAT) {
                if (s % 4 == 2) { hat_hit = 1; hat_open = 1; hat_vel = 0.9; }
                else if (s % 2 == 1 && nevts >= 2) { hat_hit = 1; hat_vel = 0.55; }
            } else if (ff_set.hat_pat == FF_HAT_16THS) {
                hat_hit = 1;
                hat_open = (s % 4 == 2);
                hat_vel = (s % 4 == 2) ? 0.9 : (s % 2 == 0 ? 0.5 : 0.38);
            } else if (ff_set.hat_pat == FF_HAT_8THS) {
                if (s % 2 == 0) {
                    hat_hit = 1;
                    hat_open = (s % 4 == 2);
                    hat_vel = (s % 4 == 2) ? 0.9 : 0.55;
                }
            }
            if (hat_hit && frand() < ff_set.hat_den) {
                double vel = hat_vel * fhum();
                if (!ff_muted[FF_TR_HATS]) {
                    ff_note_on(FF_TR_HATS, hat_open ? 46 : 42, vel, t_s,
                               hat_open ? 0.28 : 0.05);
#ifdef FF_NOTE_HOOK
                    FF_NOTE_HOOK(ff_step_index, FF_TR_HATS, hat_open ? 46 : 42, ff_vel127(vel));
#endif
                }
            }
            /* the burst: a rush of crossings throws in an extra open hat */
            if (ff_set.hat_pat != FF_HAT_OFF && ff_set.burst > 0 && nevts >= 4
                && s % 2 == 0 && s % 4 != 0
                && frand() < ff_set.burst * (nevts / 10.0 < 1.0 ? nevts / 10.0 : 1.0)
                && frand() < ff_set.hat_den) {
                double vel = 0.6 * fhum();
                if (!ff_muted[FF_TR_HATS]) {
                    ff_note_on(FF_TR_HATS, 46, vel, t_s, 0.28);
#ifdef FF_NOTE_HOOK
                    FF_NOTE_HOOK(ff_step_index, FF_TR_HATS, 46, ff_vel127(vel));
#endif
                }
            }
        }
    }

    /* the bass: the low half's centroid, on a short techno leash.
     * Its gate length (ff_set.bass_gate) shaped a note's duration
     * while the bass had an out; the part is computed in full and
     * routed nowhere now, so only the firing and the pitch remain -
     * every draw below is the web's, in the web's order */
    if (!ff_muted[FF_TR_BASS]) {
        int fire = 0;
        double vel = 0.8;
        if (s == 0) {
            if (frand() < ff_set.bass_var) {
                static const int COLOUR[5] = {10, 10, 3, 3, 5};
                ff_bass_colour_pc = COLOUR[(int)floor(frand() * 5.0)];
            } else {
                ff_bass_colour_pc = -1;
            }
        }
        if (ff_set.bass_mode == FF_BASS_DRIVE || ff_set.bass_mode == FF_BASS_OCTAVE) {
            fire = (s % ff_set.bass_mask) == 0;
            vel = (s % 4 == 0) ? 1.0 : 0.8;
        } else if (ff_set.bass_mode == FF_BASS_OFFBEAT) {
            fire = (s % 4 == 2) || s == 0;
            vel = (s % 4 == 2) ? 0.95 : 1.0;
        } else if (ff_set.bass_mode == FF_BASS_PULSE) {
            if (s % 4 == 0) { fire = 1; vel = 1.0; }
            else if (s % 2 == 1 && frand() < 0.3) { fire = 1; vel = 0.35; }
        }
        if (fire) {
            double sum = 0;
            uint32_t n = 0;
            int m;
            for (i = 0; i < ff_particle_count; i++) {
                if (ff_particles[i].y > FF_H * 0.45) {
                    sum += ff_particles[i].y;
                    n++;
                }
            }
            if (n > 4) {
                int row = (int)floor((sum / (double)n) / FF_BAND);
                int pc;
                if (row < 0) row = 0;
                if (row > FF_ROWS - 1) row = FF_ROWS - 1;
                m = ff_row_to_midi(row, ff_set.root_pc);
                while (m > 45) m -= 12;
                while (m < 33) m += 12;
                pc = ((m - 45 - ff_set.root_pc) % 12 + 12) % 12;
                if (pc != 0 && pc != 7)
                    m += (pc < 4 ? -pc : 7 - pc);
                if (ff_bass_colour_pc >= 0 && s >= 8 && frand() < 0.65) {
                    int cur = ((m - 45 - ff_set.root_pc) % 12 + 12) % 12;
                    int d = ((ff_bass_colour_pc - cur) % 12 + 12) % 12;
                    if (d > 6) d -= 12;
                    m += d;
                    while (m > 45) m -= 12;
                    while (m < 33) m += 12;
                }
                ff_last_bass_midi = m;
            } else {
                m = ff_last_bass_midi;
                vel *= 0.55;
            }
            {
                double oct_p = ff_set.bass_mode == FF_BASS_OCTAVE
                             ? (ff_set.bass_oct > 0.55 ? ff_set.bass_oct : 0.55)
                             : ff_set.bass_oct;
                if (frand() < oct_p && (ff_set.bass_mode == FF_BASS_OCTAVE || s % 2 == 1))
                    m += 12;
            }
            /* computed in full - and, like the snare, routed nowhere:
             * the outs are the voice, the kick and the hats */
#ifdef FF_NOTE_HOOK
            FF_NOTE_HOOK(ff_step_index, FF_TR_BASS, m, ff_vel127(vel));
#endif
        }
    }

    /* the lead: one crossing a step, picked by the melody mode */
    ff_step_count++;
    if (!ff_muted[FF_TR_LEAD] && nlead && (s % ff_set.lead_mask) == 0) {
        ff_cross_t cands[FF_ROWS];
        uint32_t ncand = 0;
        for (i = 0; i < nlead; i++) {
            const ff_cross_t *e = &lead_evts[i];
            uint32_t k;
            if (e->speed < 1.0)
                continue;
            if (e->row < ff_set.lead_range_lo || e->row > ff_set.lead_range_hi)
                continue;
            if ((int)ff_step_count - ff_row_cooldown[e->row] < 3)
                continue;
            for (k = 0; k < ncand; k++)
                if (cands[k].row == e->row)
                    break;
            if (k == ncand) {
                cands[ncand++] = *e;
            } else if (e->speed > cands[k].speed) {
                cands[k] = *e;
            }
        }
        if (ncand && frand() < ff_set.lead_density) {
            ff_cross_t pick = cands[0];
            uint32_t k;
            /* the web's pick order: the mode first, the no-last-note
             * fallback (the fastest) only for smooth and leaps */
            if (ff_set.melody_mode == FF_MELODY_FREE) {
                for (k = 1; k < ncand; k++)
                    if (cands[k].speed > pick.speed) pick = cands[k];
            } else if (ff_set.melody_mode == FF_MELODY_HIGH) {
                for (k = 1; k < ncand; k++)
                    if (cands[k].row < pick.row) pick = cands[k];
            } else if (ff_set.melody_mode == FF_MELODY_LOW) {
                for (k = 1; k < ncand; k++)
                    if (cands[k].row > pick.row) pick = cands[k];
            } else if (ff_last_lead_row < 0) {
                for (k = 1; k < ncand; k++)
                    if (cands[k].speed > pick.speed) pick = cands[k];
            } else if (ff_set.melody_mode == FF_MELODY_SMOOTH) {
                for (k = 1; k < ncand; k++)
                    if (abs(cands[k].row - ff_last_lead_row) < abs(pick.row - ff_last_lead_row)) pick = cands[k];
            } else if (ff_set.melody_mode == FF_MELODY_LEAPS) {
                for (k = 1; k < ncand; k++)
                    if (abs(cands[k].row - ff_last_lead_row) > abs(pick.row - ff_last_lead_row)) pick = cands[k];
            }
            {
                int midi;
                double vel;
                ff_row_cooldown[pick.row] = (int)ff_step_count;
                ff_last_lead_row = pick.row;
                midi = ff_row_to_midi(pick.row, ff_set.root_pc);
                if (ff_set.oct_chance > 0 && frand() < ff_set.oct_chance) {
                    midi += frand() < 0.5 ? 12 : -12;
                    if (midi < 33 || midi > 88)
                        midi = ff_row_to_midi(pick.row, ff_set.root_pc);
                }
                vel = pick.speed / 2.6;
                if (vel < 0.35) vel = 0.35;
                if (vel > 1.0) vel = 1.0;
                ff_note_on(FF_TR_LEAD, midi, vel, at, 0.26);
#ifdef FF_NOTE_HOOK
                FF_NOTE_HOOK(ff_step_index, FF_TR_LEAD, midi, ff_vel127(vel));
#endif
            }
        }
    }
    ff_step_index++;
}

/* the step counter the transport's restart resets (ff_clock.c) */
void ff_reset_music(void)
{
    int i;
    ff_step_index = 0;
    ff_step_count = 0;
    ff_last_lead_row = -1;
    ff_last_bass_midi = 45;
    ff_bass_colour_pc = -1;
    for (i = 0; i < FF_ROWS; i++)
        ff_row_cooldown[i] = -9;
}
