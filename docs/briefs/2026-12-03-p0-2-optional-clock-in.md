# Brief — P0.2: TR1 is an optional clock in, not a takeover

Date: 2026-12-03. Yakov: "lets make one of the inputs an
optional clock in" — following his "I want the clock to be
internal": the rig clock on TR1 must never seize the engine
unless he has chosen it.

## The change

A new song-global setting, **Clock: Int / TR1** (default
**Int**), in the P (global) parameter rows next to Tempo:

- **Int:** TR1 is ignored completely. Pulses patched into TR1
  have no effect on the engine, however long they run. Tempo
  is the Tempo parameter; TOP starts and stops.
- **TR1:** the engine follows the clock on TR1 (24 ppqn,
  6 pulses per step, tempo estimated from the pulse span, as
  the P0 external path already does). Steps advance only on
  pulses: with no clock present the transport can be armed
  with TOP but does not advance. If the clock stops, the
  engine stops advancing (it does not fall back to internal
  mid-song).

Today the platform auto-follows after 24 pulses
(`oc_clock_watch` in oc_platform.cpp calls
`oc_clock_source(2)` + `oc_clock_start()`). That automatic
takeover goes: the platform may keep watching and reporting,
but whether the engine follows is the engine's decision,
gated on this setting. Switching the setting to TR1 while a
clock is already running must engage the follow without
waiting for a power cycle; switching back to Int must
release it cleanly (gates fall, internal tempo resumes on
the next start). Mind the repo rule: the linker script and
boot code stay untouched; oc_platform.cpp's clock watch is
fair game if the change stays small and commented.

## Acceptance

- Host tests: with Clock=Int, feeding the engine the
  platform's clock notifications/pulses changes nothing
  (step log identical to the pure-internal run); with
  Clock=TR1, pulses drive the steps at the pulsed tempo and
  the note log matches the same music at that tempo.
- The music baseline is untouched and still passes exactly.
- Full host suite green; `pio run -e T40` builds;
  `tools/check_sections.py` passes.
- Version: if this lands in the same unreleased build as
  P0.1, it ships in **0.1.1**; otherwise **0.1.2**. CHANGELOG
  and STATUS.md updated either way. Committed on
  `feat/p0-flowfield`; do not push.

## Hardware test steps for Yakov (add to STATUS.md)

Clock=Int with a rig clock patched into TR1: the module
keeps its own tempo. Switch Clock to TR1: it locks to the
rig. Switch back: it lets go.
