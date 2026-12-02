/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* OVERVIEW's field view (oc_ui_field.h). */
#include <stdio.h>

#include "oc_ui_field.h"

void ui_field_map(int32_t sim_x, int32_t sim_y, int16_t *px, int16_t *py)
{
    if (sim_x < 0) sim_x = 0;
    if (sim_x > UI_FIELD_SIM_W - 1) sim_x = UI_FIELD_SIM_W - 1;
    if (sim_y < 0) sim_y = 0;
    if (sim_y > UI_FIELD_SIM_H - 1) sim_y = UI_FIELD_SIM_H - 1;
    *px = (int16_t)(sim_x * (UI_FB_W - 1) / (UI_FIELD_SIM_W - 1));
    *py = (int16_t)(UI_BODY_Y + sim_y * (UI_BODY_H - 1) / (UI_FIELD_SIM_H - 1));
}

/* the header: the transport, the tempo or "---", the clock, the
 * track, and OVERVIEW, knocked out of the lit bar (the lanes'
 * header idiom, kept) */
static void ui_field_header(oc_gfx_t *g, const ui_field_t *f)
{
    char title[32];
    unsigned tr = (unsigned)(f->sel + 1u);
    if (f->ext)
        snprintf(title, sizeof title, "%c --- EXT T%u OVERVIEW", f->playing ? '>' : ' ', tr);
    else
        snprintf(title, sizeof title, "%c %3d INT T%u OVERVIEW", f->playing ? '>' : ' ',
                 (int)f->tempo, tr);
    oc_gfx_text5x7(g, 2, UI_HDR_TEXT_Y, title);
    oc_gfx_invert_rect(g, 0, UI_HDR_Y, UI_FB_W, UI_HDR_H);
}

void ui_field_draw(oc_gfx_t *g, const ui_field_t *f)
{
    uint32_t i;
    oc_gfx_clear(g);
    if (!f)
        return;
    for (i = 0; i < f->npts; i++) {
        int16_t px, py;
        ui_field_map(f->pts[i].x, f->pts[i].y, &px, &py);
        if (f->pts[i].solo)
            oc_gfx_fill_rect(g, px, py, 2, 2, 1);
        else
            oc_gfx_px(g, px, py, 1);
    }
    ui_field_header(g, f);
    if (f->footer)
        oc_gfx_text3x5(g, 2, UI_FTR_TEXT_Y, f->footer);
}
