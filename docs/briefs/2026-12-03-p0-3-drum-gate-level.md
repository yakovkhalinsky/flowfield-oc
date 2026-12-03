# Brief — P0.3: the drum gates sit at gate level

Date: 2026-12-03. Found in the P0.1/P0.2 build review
(recorded in docs/STATUS.md): on the platform's model a
channel shows its written pitch only while its gate is up,
and rests at 0 V otherwise. The kick writes pitch 36 — which
*is* 0 V — so channel C would sit at 0 V high and low: no
pulse at all. The hats write 42/46, +0.5 V / +0.83 V: a blip
most trigger inputs won't reliably see. B already does it
right (parked at FF_GATE_PITCH, +6 V).

## The change

Kick and hats write **FF_GATE_PITCH** like the voice gate:
their gates are real +6 V gates. Closed vs open hats stay
distinguished by gate **length** (5 ms trigger vs longer
gate), as now. Nothing else changes: the note log, the
patterns, the timing are untouched.

## Acceptance

- Output tests updated: drum note = one gate-pitch write +
  one gate rise/fall on C/D at FF_GATE_PITCH; music baseline
  still exact against the untouched goldens; full host suite
  green.
- `pio run -e T40` builds; `tools/check_sections.py` passes.
- Ships in the same unreleased **0.1.1**. CHANGELOG/STATUS
  updated (the STATUS note about drum levels becomes the
  fix record). Committed on `feat/p0-flowfield`; do not push.
