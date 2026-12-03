/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* OVERVIEW's field view (parts/oc_ui_field.c): the mapping from the
 * sim's stage to the panel's body, and what the draw puts where.
 *
 *   build/host/oc_ui_field_test
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "oc_ui_field.h"

static int checks, failures;

static void check(const char *what, int ok)
{
    checks++;
    if (!ok)
        failures++;
    printf("oc_field: %-72s %s\n", what, ok ? "ok" : "FAIL");
}

static uint8_t fb[UI_FB_SIZE];

static int lit(int32_t x, int32_t y)
{
    return (fb[(y >> 3) * UI_FB_W + x] >> (y & 7)) & 1;
}

static int lit_count(void)
{
    int n = 0;
    for (uint32_t i = 0; i < UI_FB_SIZE; i++)
        for (int b = 0; b < 8; b++)
            if (fb[i] & (1u << b))
                n++;
    return n;
}

static void check_map(void)
{
    int16_t x, y;

    ui_field_map(0, 0, &x, &y);
    check("map: the stage's top-left is the body's top-left", x == 0 && y == UI_BODY_Y);
    ui_field_map(UI_FIELD_SIM_W - 1, UI_FIELD_SIM_H - 1, &x, &y);
    check("map: the stage's far corner is the body's last pixel",
          x == UI_FB_W - 1 && y == UI_FTR_Y - 1);
    ui_field_map(UI_FIELD_SIM_W / 2, UI_FIELD_SIM_H / 2, &x, &y);
    check("map: the middle lands in the middle", x >= 63 && x <= 64 && y >= 31 && y <= 33);
    ui_field_map(-50, 9999, &x, &y);
    check("map: off the stage clamps to the edge", x == 0 && y == UI_FTR_Y - 1);
}

static void check_draw(void)
{
    oc_gfx_t g;
    static const ui_field_pt_t pts[3] = {
        {0, 0, 0},                              /* a particle, top-left */
        {UI_FIELD_SIM_W - 1, UI_FIELD_SIM_H - 1, 0},   /* the far corner */
        {320, 360, 1}                           /* a soloist, mid-stage */
    };
    ui_field_t f;

    memset(&f, 0, sizeof f);
    f.playing = 1;
    f.tempo = 122;
    f.pts = pts;
    f.npts = 3;
    oc_gfx_init(&g, fb);
    ui_field_draw(&g, &f);

    check("draw: a particle is one pixel at the body's top-left", lit(0, UI_BODY_Y));
    check("draw: the far particle is the body's last pixel", lit(UI_FB_W - 1, UI_FTR_Y - 1));
    {
        int16_t x, y;
        ui_field_map(320, 360, &x, &y);
        check("draw: a soloist is a 2x2 block",
              lit(x, y) && lit(x + 1, y) && lit(x, y + 1) && lit(x + 1, y + 1));
    }
    check("draw: the header bar is lit", lit(0, 0) && lit(UI_FB_W - 1, UI_HDR_Y));
    check("draw: no footer without hints", lit_count() > 0 && !lit(2, UI_FTR_TEXT_Y + 4));
}

int main(void)
{
    check_map();
    check_draw();
    printf("oc_field: %d checks, %d failing\n", checks, failures);
    return failures ? 1 : 0;
}
