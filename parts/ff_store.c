/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The project, packed: the seed, the tempo, the song's parameters
 * and each track's CV page and mute, under a magic and a CRC. The
 * platform's storage keeps the bytes in its slots (and refuses to
 * write them on this build - the drive is read-only - so a save is
 * the platform's refusal, not the engine's).
 *
 * An unpack that lands leaves the transport playing: the platform
 * calls oc_power_on only when nothing was saved, so a restored
 * project starts its field itself. */
#include <string.h>
#include "ff_engine.h"

static uint32_t ff_crc32(const uint8_t *p, uint32_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    uint32_t i;
    int k;
    for (i = 0; i < n; i++) {
        crc ^= p[i];
        for (k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1u));
    }
    return crc ^ 0xFFFFFFFFu;
}

typedef struct {
    uint8_t *out;
    uint32_t max, n;
} ff_wr_t;

static void ff_put(ff_wr_t *w, const void *src, uint32_t n)
{
    if (w->n + n <= w->max)
        memcpy(w->out + w->n, src, n);
    w->n += n;
}

static void ff_put32(ff_wr_t *w, int32_t v)
{
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    ff_put(w, b, 4);
}

static void ff_put16(ff_wr_t *w, int32_t v)
{
    uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    ff_put(w, b, 2);
}

typedef struct {
    const uint8_t *in;
    uint32_t len, n;
    int ok;
} ff_rd_t;

static int32_t ff_get32(ff_rd_t *r)
{
    int32_t v = 0;
    if (r->n + 4 <= r->len) {
        v = (int32_t)((uint32_t)r->in[r->n] | ((uint32_t)r->in[r->n + 1] << 8)
                    | ((uint32_t)r->in[r->n + 2] << 16) | ((uint32_t)r->in[r->n + 3] << 24));
        r->n += 4;
    } else {
        r->ok = 0;
    }
    return v;
}

static int32_t ff_get16(ff_rd_t *r)
{
    int32_t v = 0;
    if (r->n + 2 <= r->len) {
        v = (int32_t)((uint32_t)r->in[r->n] | ((uint32_t)r->in[r->n + 1] << 8));
        r->n += 2;
    } else {
        r->ok = 0;
    }
    return v;
}

static int32_t ff_get8(ff_rd_t *r)
{
    int32_t v = 0;
    if (r->n + 1 <= r->len) {
        v = r->in[r->n];
        r->n += 1;
    } else {
        r->ok = 0;
    }
    return v;
}

uint32_t oc_project_pack(uint8_t *out, uint32_t max)
{
    ff_wr_t w = {out, max, 0};
    uint32_t tr;
    int i;
    /* FFO2 (0.1.1): the parts renumbered and the bass's and clock's
     * rows are the song's, packed below with the globals; FFO1 bytes
     * are refused by the magic, and no FFO1 project was ever saved
     * (the drive is read only) */
    ff_put(&w, "FFO2", 4);
    ff_put32(&w, (int32_t)ff_set.seed);
    ff_put16(&w, ff_set.tempo);
    {
        uint8_t b = (uint8_t)ff_set.style;
        ff_put(&w, &b, 1);
    }
    for (i = 0; i < 8; i++)
        ff_put32(&w, oc_track_param_get(0, (uint32_t)i));
    ff_put32(&w, (int32_t)(ff_set.lead_density * 100.0 + 0.5));
    ff_put32(&w, ff_set.melody_mode);
    ff_put32(&w, (int32_t)(ff_set.oct_chance * 100.0 + 0.5));
    ff_put32(&w, ff_set.kick_pat);
    ff_put32(&w, (int32_t)(ff_set.kick_den * 100.0 + 0.5));
    ff_put32(&w, ff_set.snare_pat);
    ff_put32(&w, (int32_t)(ff_set.snare_den * 100.0 + 0.5));
    ff_put32(&w, ff_set.hat_pat);
    ff_put32(&w, (int32_t)(ff_set.hat_den * 100.0 + 0.5));
    ff_put32(&w, ff_set.lead_range_lo);
    ff_put32(&w, ff_set.lead_range_hi);
    ff_put32(&w, ff_set.lead_mask);
    ff_put32(&w, ff_set.bass_mask);
    for (i = FF_P_BASS_MODE; i <= FF_P_CLOCK; i++)
        ff_put32(&w, oc_track_param_get(0, (uint32_t)i));
    for (tr = 0; tr < FF_NTRK; tr++) {
        for (i = FF_E_OCT; i <= FF_E_OUTMODE; i++)
            ff_put32(&w, ff_track_p[tr][i]);
        {
            uint8_t b = ff_muted[tr];
            ff_put(&w, &b, 1);
        }
    }
    {
        uint8_t b = oc_selected_track();
        ff_put(&w, &b, 1);
    }
    if (w.n + 4 <= w.max)
        ff_put32(&w, (int32_t)ff_crc32(out, w.n));
    else
        return 0;
    return w.n;
}

int oc_project_unpack(const uint8_t *in, uint32_t len)
{
    ff_rd_t r = {in, len, 0, 1};
    uint32_t seed, tr;
    int32_t tempo, style, i;
    if (len < 8 || memcmp(in, "FFO2", 4) != 0)
        return 0;
    {
        uint32_t stored = (uint32_t)in[len - 4] | ((uint32_t)in[len - 3] << 8)
                        | ((uint32_t)in[len - 2] << 16) | ((uint32_t)in[len - 1] << 24);
        if (ff_crc32(in, len - 4) != stored)
            return 0;
    }
    r.n = 4;
    seed = (uint32_t)ff_get32(&r);
    tempo = ff_get16(&r);
    style = ff_get8(&r);
    ff_defaults();
    ff_set.tempo = tempo < 40 ? 40 : tempo > 300 ? 300 : tempo;
    ff_set.style = style & 3;
    for (i = 0; i < 8; i++)
        oc_track_param_set(0, (uint32_t)i, ff_get32(&r));
    ff_set.lead_density = ff_get32(&r) / 100.0;
    ff_set.melody_mode = ff_get32(&r);
    ff_set.oct_chance = ff_get32(&r) / 100.0;
    ff_set.kick_pat = ff_get32(&r);
    ff_set.kick_den = ff_get32(&r) / 100.0;
    ff_set.snare_pat = ff_get32(&r);
    ff_set.snare_den = ff_get32(&r) / 100.0;
    ff_set.hat_pat = ff_get32(&r);
    ff_set.hat_den = ff_get32(&r) / 100.0;
    ff_set.lead_range_lo = ff_get32(&r);
    ff_set.lead_range_hi = ff_get32(&r);
    ff_set.lead_mask = ff_get32(&r);
    ff_set.bass_mask = ff_get32(&r);
    for (i = FF_P_BASS_MODE; i <= FF_P_CLOCK; i++)
        oc_track_param_set(0, (uint32_t)i, ff_get32(&r));
    for (tr = 0; tr < FF_NTRK; tr++) {
        for (i = FF_E_OCT; i <= FF_E_OUTMODE; i++)
            ff_track_p[tr][i] = ff_get32(&r);
        ff_muted[tr] = (uint8_t)ff_get8(&r);
    }
    oc_select_track((uint8_t)ff_get8(&r));
    if (!r.ok)
        return 0;
    ff_reseed(seed);
    ff_playing = 1;
    return 1;
}
