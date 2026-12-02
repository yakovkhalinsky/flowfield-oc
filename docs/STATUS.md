# Status

Last updated 2026-12-02. Update this file at the start and end of every job
(see `CLAUDE.md`).

## Where it stands

- **P0 is in progress** on branch `feat/p0-flowfield` (brief:
  `docs/briefs/2026-12-02-p0.md`). The repo was seeded from tessera-oc's
  platform layer at its main (2 Dec 2026); the Tessera engine, its
  `vendor/` submodule and PORT-PLAN.md do not carry over and are being
  removed. Nothing has been built or tested yet.
- The platform layer (the module tick, the DAC outs on the module's own
  calibration, the OLED, the encoders, the read-only storage) is
  tessera-oc's, unchanged: it boots on Yakov's uO_C (tessera-oc v0.1.2
  confirmed on hardware; its v0.2.0 UI is released, untested).
- **Only Yakov flashes.** Nothing in this repo has been on the module.

## The plan for P0

1. The Flow Field engine (a port of `~/workspace/sumi/flow.html`'s
   engine) behind the platform's seam (`firmware/oc_port.h`), as the
   new `firmware/oc_engine.c` unity unit over `parts/ff_*.c`.
2. OVERVIEW becomes the field view: the sim live on the OLED.
3. The baseline test: the engine on the host, from a fixed seed under
   forced-deterministic settings, against a baseline generated from
   the web engine (`tests/gen_ff_baseline.js`).
4. README/STATUS/CLAUDE rewritten for this firmware; `pio run -e T40`
   and `tools/check_sections.py` green. No push (no GitHub auth on
   this machine); the remote and the draft PR happen later via
   pizzabox.
