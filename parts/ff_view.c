/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The engine's face to the screen: the parameter descriptors, the
 * values behind them, the rows each page shows, and the small state
 * the UI samples (the selection, the last notes, the mutes, a ROLL
 * waiting for its bar line).
 *
 * The settings are the web's one settings object: the root, the
 * scale, the flow and the rest are the song's, not a track's, so the
 * global parameters read the same from every track. The bass's
 * knobs and the clock's source are the song's too (the bass is a
 * part, not a track). The per-track parameters are the mute and the
 * CV page's five (the octave, the cents, the accent, the CV scale
 * and the out mode). A track's generator is its role - VOICE, KICK,
 * HATS - and does not change. */
#include <string.h>
#include "ff_engine.h"

/* ------------------------------------------------------ the names --- */
static const char *const FF_ROOT_NAMES[12] = {
    "A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#"
};
static const char *const FF_SCALE_NAMES[4] = {"Minor", "Dorian", "Pent", "Harm"};
static const char *const FF_ROLE_NAMES[4] = {"VOICE", "KICK", "HATS", "BASS"};
static const char *const FF_MELODY_NAMES[5] = {"Free", "High", "Low", "Smooth", "Leaps"};
static const char *const FF_BASS_NAMES[4] = {"Drive", "Octave", "Offbeat", "Pulse"};
static const char *const FF_KICK_NAMES[4] = {"Four", "Half", "Offbeat", "Off"};
static const char *const FF_HAT_NAMES[4] = {"Offbeat", "16ths", "8ths", "Off"};
static const char *const FF_OFF_ON[2] = {"Off", "On"};
static const char *const FF_OUT_NAMES[3] = {"Gate", "Trig", "Clock"};
static const char *const FF_CLOCK_NAMES[2] = {"Int", "TR1"};

/* ------------------------------------------- the track parameters --- */
/* the TX ids (ff_engine.h): a track's generator knobs */
static const param_desc_t FF_TXD[FF_TX_COUNT] = {
    {"Part",     0, 3, 0, FF_ROLE_NAMES, FF_FMT_NAMES, ""},
    {"Density",  0, 100, 100, 0, FF_FMT_PCT, ""},
    {"Melody",   0, 4, 0, FF_MELODY_NAMES, FF_FMT_NAMES, ""},
    {"Oct jump", 0, 100, 0, 0, FF_FMT_PCT, ""},
    {"Kick",     0, 3, 0, FF_KICK_NAMES, FF_FMT_NAMES, ""},
    {"Density",  0, 100, 100, 0, FF_FMT_PCT, ""},
    {"Hats",     0, 3, 0, FF_HAT_NAMES, FF_FMT_NAMES, ""},
    {"Density",  0, 100, 100, 0, FF_FMT_PCT, ""},
};

/* the P ids (ff_engine.h): 0..7 and 14..18 the song's, 8 the
 * track's mute, 9..13 the track's CV page */
static const param_desc_t FF_TP[FF_P_COUNT_ALL] = {
    {"Root",     0, 11, 0, FF_ROOT_NAMES, FF_FMT_NAMES, ""},
    {"Scale",    0, 3, 0, FF_SCALE_NAMES, FF_FMT_NAMES, ""},
    {"Flow",     20, 300, 100, 0, FF_FMT_X100, ""},
    {"Turbul.",  0, 300, 110, 0, FF_FMT_X100, ""},
    {"Soloists", 1, 12, 6, 0, FF_FMT_PLAIN, ""},
    {"Particles", 40, 240, 200, 0, FF_FMT_PLAIN, ""},
    {"Swing",    0, 90, 0, 0, FF_FMT_PCT, ""},
    {"Burst",    0, 100, 60, 0, FF_FMT_PCT, ""},
    {"Mute",     0, 1, 0, FF_OFF_ON, FF_FMT_NAMES, ""},
    {"Octave",   -3, 3, 0, 0, FF_FMT_PLAIN, ""},
    {"Cents",    -100, 100, 0, 0, FF_FMT_PLAIN, "c"},
    {"Accent",   0, 100, 50, 0, FF_FMT_PCT, ""},
    {"CV scale", 0, 1, 0, FF_OFF_ON, FF_FMT_NAMES, ""},
    {"Out mode", 0, 2, 0, FF_OUT_NAMES, FF_FMT_NAMES, ""},
    {"Bass",     0, 3, 0, FF_BASS_NAMES, FF_FMT_NAMES, ""},
    {"Colour",   0, 100, 35, 0, FF_FMT_PCT, ""},
    {"Oct pops", 0, 100, 25, 0, FF_FMT_PCT, ""},
    {"Gate",     30, 180, 100, 0, FF_FMT_X100, ""},
    {"Clock",    0, 1, 0, FF_CLOCK_NAMES, FF_FMT_NAMES, ""},
};

/* the song's global values, at their P ids (0..7 and 14..18) */
static int32_t ff_p_global[FF_P_COUNT_ALL];
static uint8_t ff_sel;
static uint16_t ff_roll[FF_NTRK];

static int32_t ff_clamp(const param_desc_t *d, int32_t v)
{
    return v < d->min ? d->min : v > d->max ? d->max : v;
}

/* ------------------------------------------- values <-> settings --- */
static void ff_apply_globals(void)
{
    ff_set.root_pc = ff_p_global[FF_P_ROOT];
    ff_set.scale = ff_p_global[FF_P_SCALE];
    ff_set.flow = ff_p_global[FF_P_FLOW] / 100.0;
    ff_set.turb = ff_p_global[FF_P_TURB] / 100.0;
    ff_set.soloist_target = ff_p_global[FF_P_SOLO];
    ff_set.target_count = ff_p_global[FF_P_COUNT];
    ff_set.swing = ff_p_global[FF_P_SWING] / 100.0;
    ff_set.burst = ff_p_global[FF_P_BURST] / 100.0;
    ff_set.bass_mode = ff_p_global[FF_P_BASS_MODE];
    ff_set.bass_var = ff_p_global[FF_P_BASS_VAR] / 100.0;
    ff_set.bass_oct = ff_p_global[FF_P_BASS_OCT] / 100.0;
    ff_set.bass_gate = ff_p_global[FF_P_BASS_GATE] / 100.0;
    ff_set.clock_ext = ff_p_global[FF_P_CLOCK];
}

void ff_defaults(void)
{
    uint32_t tr;
    int i;
    for (i = 0; i < FF_P_COUNT_ALL; i++)
        if (FF_P_IS_GLOBAL(i))
            ff_p_global[i] = FF_TP[i].def;
    for (tr = 0; tr < FF_NTRK; tr++) {
        for (i = FF_E_OCT; i <= FF_E_OUTMODE; i++)
            ff_track_p[tr][i] = FF_TP[i].def;
        ff_track_p[tr][FF_E_OUTMODE] = (tr == FF_TR_KICK || tr == FF_TR_HATS)
                                     ? FF_OUT_TRIG : FF_OUT_GATE;
        ff_muted[tr] = 0;
        ff_roll[tr] = 0;
        ff_last_note[tr] = -1;
    }
    ff_set.tempo = 122;
    ff_set.style = FF_STYLE_RIVER;
    ff_set.lead_density = FF_TXD[FF_TX_LEAD_DEN].def / 100.0;
    ff_set.melody_mode = FF_TXD[FF_TX_MELODY].def;
    ff_set.lead_range_lo = 0;
    ff_set.lead_range_hi = FF_ROWS - 1;
    ff_set.lead_mask = 1;
    ff_set.oct_chance = FF_TXD[FF_TX_OCT].def / 100.0;
    ff_set.bass_mask = 1;
    ff_set.kick_pat = FF_TXD[FF_TX_KICK_PAT].def;
    ff_set.kick_den = FF_TXD[FF_TX_KICK_DEN].def / 100.0;
    ff_set.snare_pat = FF_SNARE_BACK;
    ff_set.snare_den = 1.0;             /* the page's own default */
    ff_set.hat_pat = FF_TXD[FF_TX_HAT_PAT].def;
    ff_set.hat_den = FF_TXD[FF_TX_HAT_DEN].def / 100.0;
    ff_apply_globals();
    ff_reseed(31415u);
}

void ff_reseed(uint32_t seed)
{
    ff_set.seed = seed;
    ff_rng.a = seed ^ 0x9e3779b9u;
    ff_field_time = 0;
    ff_total_crossings = 0;
    ff_pending_n = 0;
    ff_pending_lead_n = 0;
    ff_seed_field(seed);
    ff_seed_particles(seed);
    ff_reset_music();
}

/* a ROLL lands at the next bar line: the field is reseeded there */
void ff_roll_check(int s)
{
    uint32_t tr;
    if (s != 0)
        return;
    for (tr = 0; tr < FF_NTRK; tr++) {
        if (ff_roll[tr]) {
            uint16_t seed = ff_roll[tr];
            for (tr = 0; tr < FF_NTRK; tr++)
                ff_roll[tr] = 0;
            ff_all_notes_off();
            ff_reseed(seed);
            return;
        }
    }
}

/* ------------------------------------------------------ the seam --- */
uint8_t oc_selected_track(void) { return ff_sel; }

void oc_select_track(uint8_t track)
{
    if (track < FF_UI_TRACKS)
        ff_sel = track;
}

uint8_t oc_track_generator(uint32_t track)
{
    return (uint8_t)(track < FF_NTRK ? track : 0);
}

void oc_set_generator(uint32_t tr, int32_t mode)
{
    (void)tr;
    (void)mode;                 /* a track's part is its role: fixed */
}

int32_t oc_track_octave(uint32_t track)
{
    return track < FF_NTRK ? ff_track_p[track][FF_E_OCT] : 0;
}

int16_t oc_tempo(void) { return (int16_t)ff_set.tempo; }

void oc_set_tempo(int16_t bpm)
{
    if (bpm < 70) bpm = 70;
    if (bpm > 180) bpm = 180;
    ff_set.tempo = bpm;
}

const param_desc_t *oc_tx_desc(uint32_t tx)
{
    return tx < FF_TX_COUNT ? &FF_TXD[tx] : 0;
}

const param_desc_t *oc_track_desc(uint32_t id)
{
    return id < FF_P_COUNT_ALL ? &FF_TP[id] : 0;
}

const param_desc_t *oc_engine_desc(uint32_t id)
{
    return id < FF_P_COUNT_ALL ? &FF_TP[id] : 0;
}

const char *oc_param_name(uint32_t pid)
{
    if (pid < FF_TX_COUNT)
        return FF_TXD[pid].label;
    if (pid - FF_TX_COUNT < FF_P_COUNT_ALL)
        return FF_TP[pid - FF_TX_COUNT].label;
    return "";
}

void oc_param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    if (!d) {
        val[0] = '-';
        val[1] = 0;
        *unit = "";
        return;
    }
    *unit = d->unit;
    if (d->fmt == FF_FMT_NAMES && d->names) {
        const char *s = (v >= d->min && v <= d->max) ? d->names[v - d->min] : "?";
        uint32_t i = 0;
        while (s[i] && i < 15) {
            val[i] = s[i];
            i++;
        }
        val[i] = 0;
        return;
    }
    if (d->fmt == FF_FMT_X100) {
        /* "1.10": whole, point, two digits */
        int32_t w = v / 100, f = v % 100;
        char tmp[16];
        int n = 0, i = 0;
        if (f < 0) f = -f;
        if (w == 0 && v < 0)
            tmp[n++] = '-';
        if (w < 0) {
            tmp[n++] = '-';
            w = -w;
        }
        if (w >= 10) tmp[n++] = (char)('0' + w / 10);
        tmp[n++] = (char)('0' + w % 10);
        tmp[n++] = '.';
        tmp[n++] = (char)('0' + f / 10);
        tmp[n++] = (char)('0' + f % 10);
        tmp[n] = 0;
        while (tmp[i] && i < 15) {
            val[i] = tmp[i];
            i++;
        }
        val[i] = 0;
        return;
    }
    {
        /* a plain signed number, with a % for FF_FMT_PCT */
        char tmp[16];
        int n = 0, i = 0;
        uint32_t u;
        if (v < 0) {
            tmp[n++] = '-';
            u = (uint32_t)(-v);
        } else {
            u = (uint32_t)v;
        }
        if (u >= 1000) tmp[n++] = (char)('0' + (u / 1000) % 10);
        if (u >= 100) tmp[n++] = (char)('0' + (u / 100) % 10);
        if (u >= 10) tmp[n++] = (char)('0' + (u / 10) % 10);
        tmp[n++] = (char)('0' + u % 10);
        if (d->fmt == FF_FMT_PCT)
            tmp[n++] = '%';
        tmp[n] = 0;
        while (tmp[i] && i < 15) {
            val[i] = tmp[i];
            i++;
        }
        val[i] = 0;
    }
}

int32_t oc_tx_get(uint32_t tr, uint32_t tx)
{
    switch (tx) {
    case FF_TX_MODE: return tr < FF_NTRK ? (int32_t)tr : 0;
    case FF_TX_LEAD_DEN: return (int32_t)(ff_set.lead_density * 100.0 + 0.5);
    case FF_TX_MELODY: return ff_set.melody_mode;
    case FF_TX_OCT: return (int32_t)(ff_set.oct_chance * 100.0 + 0.5);
    case FF_TX_KICK_PAT: return ff_set.kick_pat;
    case FF_TX_KICK_DEN: return (int32_t)(ff_set.kick_den * 100.0 + 0.5);
    case FF_TX_HAT_PAT: return ff_set.hat_pat;
    case FF_TX_HAT_DEN: return (int32_t)(ff_set.hat_den * 100.0 + 0.5);
    default: return 0;
    }
}

void oc_tx_set(uint32_t tr, uint32_t tx, int32_t v)
{
    (void)tr;
    if (tx >= FF_TX_COUNT)
        return;
    v = ff_clamp(&FF_TXD[tx], v);
    switch (tx) {
    case FF_TX_MODE: break;             /* the role is fixed */
    case FF_TX_LEAD_DEN: ff_set.lead_density = v / 100.0; break;
    case FF_TX_MELODY: ff_set.melody_mode = v; break;
    case FF_TX_OCT: ff_set.oct_chance = v / 100.0; break;
    case FF_TX_KICK_PAT: ff_set.kick_pat = v; break;
    case FF_TX_KICK_DEN: ff_set.kick_den = v / 100.0; break;
    case FF_TX_HAT_PAT: ff_set.hat_pat = v; break;
    case FF_TX_HAT_DEN: ff_set.hat_den = v / 100.0; break;
    default: break;
    }
}

int32_t oc_track_param_get(uint32_t tr, uint32_t id)
{
    if (id >= FF_P_COUNT_ALL)
        return 0;
    if (FF_P_IS_GLOBAL(id))
        return ff_p_global[id];
    if (id == FF_P_MUTE)
        return tr < FF_NTRK ? ff_muted[tr] : 0;
    return tr < FF_NTRK ? ff_track_p[tr][id] : 0;
}

void oc_track_param_set(uint32_t tr, uint32_t id, int32_t v)
{
    if (id >= FF_P_COUNT_ALL)
        return;
    v = ff_clamp(&FF_TP[id], v);
    if (FF_P_IS_GLOBAL(id)) {
        ff_p_global[id] = v;
        ff_apply_globals();
    } else if (id == FF_P_MUTE) {
        if (tr < FF_NTRK)
            oc_track_set_mute(tr, v != 0);
    } else if (tr < FF_NTRK) {
        ff_track_p[tr][id] = v;
    }
}

/* --------------------------------------------------------- the rows --- */
static const uint8_t FF_GEN_LEAD[] = {FF_TX_MODE, FF_TX_LEAD_DEN, FF_TX_MELODY, FF_TX_OCT};
static const uint8_t FF_GEN_KICK[] = {FF_TX_MODE, FF_TX_KICK_PAT, FF_TX_KICK_DEN};
static const uint8_t FF_GEN_HATS[] = {FF_TX_MODE, FF_TX_HAT_PAT, FF_TX_HAT_DEN};
static const uint8_t FF_SCL[] = {FF_P_ROOT, FF_P_SCALE, FF_P_FLOW, FF_P_TURB, FF_P_SOLO, FF_P_COUNT};
/* the MOD page is the song's rhythm section: the groove, the bass's
 * knobs (the bass is not a track, so its panel lives here, as the
 * web's Bass panel lives with its panels) and the clock's source */
static const uint8_t FF_MOD[] = {FF_P_SWING, FF_P_BURST, FF_P_BASS_MODE, FF_P_BASS_VAR,
                                 FF_P_BASS_OCT, FF_P_BASS_GATE, FF_P_CLOCK};
static const uint8_t FF_CV[] = {FF_E_OCT, FF_E_CENTS, FF_E_ACCENT, FF_E_SCALE, FF_E_OUTMODE};
/* the voice's CV page has no out mode: A is always the pitch and B
 * is always the gate, so there is nothing to choose */
static const uint8_t FF_CV_VOICE[] = {FF_E_OCT, FF_E_CENTS, FF_E_ACCENT, FF_E_SCALE};

const uint8_t *oc_gen_rows(uint32_t gen, uint8_t *count)
{
    switch (gen) {
    case FF_TR_KICK: *count = 3; return FF_GEN_KICK;
    case FF_TR_HATS: *count = 3; return FF_GEN_HATS;
    default: *count = 4; return FF_GEN_LEAD;
    }
}

const uint8_t *oc_scl_rows(uint8_t *count) { *count = 6; return FF_SCL; }
const uint8_t *oc_mod_rows(uint8_t *count) { *count = 7; return FF_MOD; }

const uint8_t *oc_cv_rows(uint32_t track, uint8_t *count)
{
    if (track == FF_TR_LEAD) {
        *count = 4;
        return FF_CV_VOICE;
    }
    *count = 5;
    return FF_CV;
}

/* the platform asks these by channel, not by part: A is the voice's
 * pitch (the voice track's CV page), B is the voice's gate (no scale
 * of its own, and never a clock - the platform's clock out must not
 * pulse it), C and D are the drum tracks' own pages */
uint32_t oc_cv_scale(uint32_t ch)
{
    switch (ch) {
    case 0: return (uint32_t)ff_track_p[FF_TR_LEAD][FF_E_SCALE];
    case 2: return (uint32_t)ff_track_p[FF_TR_KICK][FF_E_SCALE];
    case 3: return (uint32_t)ff_track_p[FF_TR_HATS][FF_E_SCALE];
    default: return 0u;
    }
}

uint32_t oc_out_mode(uint32_t ch)
{
    switch (ch) {
    case 2: return (uint32_t)ff_track_p[FF_TR_KICK][FF_E_OUTMODE];
    case 3: return (uint32_t)ff_track_p[FF_TR_HATS][FF_E_OUTMODE];
    default: return 0u;   /* A: always the pitch; B: a gate, at its parked pitch */
    }
}

/* -------------------------------------------------- the UI's sample --- */
void oc_gen_label(uint32_t gen, char *buf, uint32_t n)
{
    const char *s = FF_ROLE_NAMES[gen < FF_NTRK ? gen : 0];
    uint32_t i = 0;
    if (!n)
        return;
    while (s[i] && i + 1 < n) {
        buf[i] = s[i];
        i++;
    }
    buf[i] = 0;
}

int16_t oc_track_last_note(uint32_t tr)
{
    return tr < FF_NTRK ? ff_last_note[tr] : -1;
}

uint8_t oc_track_gate_seen(uint32_t tr)
{
    uint8_t v;
    if (tr >= FF_NTRK)
        return 0;
    v = (uint8_t)(ff_gate_seen_flag[tr] || ff_gate_now(tr));
    ff_gate_seen_flag[tr] = 0;
    return v;
}

int oc_track_muted(uint32_t tr)
{
    return tr < FF_NTRK ? ff_muted[tr] : 0;
}

void oc_track_set_mute(uint32_t tr, int on)
{
    if (tr >= FF_NTRK)
        return;
    ff_muted[tr] = on ? 1 : 0;
    if (on)
        ff_gate_off(tr);
}

int oc_track_roll_pending(uint32_t tr)
{
    return tr < FF_NTRK ? ff_roll[tr] != 0 : 0;
}

void oc_track_set_roll(uint32_t tr, uint16_t v)
{
    if (tr < FF_NTRK)
        ff_roll[tr] = v;
}
