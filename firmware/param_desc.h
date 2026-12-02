/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The parameter descriptor: what the screen needs to show one of the
 * engine's parameters - its label, its range, its default, the names of
 * its values (for an enum), and how its value is written.
 *
 * The shape is the one the port's seam (oc_port.h) and screen have
 * always used (the label, the range, the default, the names); the
 * format kinds are this engine's own. The UI reads only label, min,
 * max, def and names; the engine's oc_param_format reads the rest. */
#ifndef PARAM_DESC_H_
#define PARAM_DESC_H_

#include <stdint.h>

enum {
    FF_FMT_PLAIN = 0,   /* the number itself */
    FF_FMT_PCT,         /* the number, with a % after it */
    FF_FMT_X100,        /* hundredths: 110 is "1.10" */
    FF_FMT_NAMES        /* names[v], an enum */
};

typedef struct {
    const char *label;          /* the row's label, as the screen shows it */
    int32_t min, max, def;      /* the range and the power-on value */
    const char *const *names;   /* FF_FMT_NAMES: the values' names, else 0 */
    uint8_t fmt;                /* an FF_FMT_* */
    const char *unit;           /* a unit after the value, or "" */
} param_desc_t;

#endif
