# Status

Last updated 2026-12-03. Update this file at the start and end of every job
(see `CLAUDE.md`).

## In progress

- **P0.1 + P0.2, on `feat/p0-flowfield`** (briefs:
  `docs/briefs/2026-12-03-p0-1-single-voice.md` and
  `docs/briefs/2026-12-03-p0-2-optional-clock-in.md`, shipping
  together as **0.1.1**). P0.1: one voice — A is the lead's pitch
  only (it holds the last pitch), B is the lead's gate, C kick,
  D hats; the bass is computed and routed nowhere, its settings
  move to the song-global rows, and the panel has three tracks
  (voice / kick / hats). P0.2: a song-global Clock setting
  (Int / TR1, default Int) — TR1 only takes the engine when it
  is chosen, and lets go when it is not.

## Where it stands

- **P0 is done, on branch `feat/p0-flowfield`** (brief:
  `docs/briefs/2026-12-02-p0.md`). The Flow Field engine runs behind
  the tessera-oc platform's seam; OVERVIEW is the field itself; the
  baseline passes; the device build is green. **Untested on
  hardware — only Yakov flashes.**
- **Not pushed.** This machine has no GitHub auth. The remote repo
  (`yakovkhalinsky/flowfield-oc`) and the draft PR are still to be
  created — via pizzabox, per the usual route — and `main` here is
  still the seeded tessera-oc tree; the P0 work is the six commits on
  `feat/p0-flowfield`.

## What P0 built

- **The engine** (`parts/ff_engine.c`, behind `firmware/oc_engine.c`
  and `firmware/ff_engine.h`): the web engine ported function for
  function — mulberry32 in the web's call order, the seeded field,
  the particle sim on the web's reference stage (640×720, S=1) at
  the web's frame cadence, playStep's lead/bass/kick/hats. Output
  map: **A lead, B bass, C kick pulses, D hats pulses**, pitch CV
  with the gate riding on it. The **snare is computed** (its pattern
  and density spend the same chance, in the same order) **and routed
  nowhere**.
- **Around it**: `ff_clock.c` (transport; internal steps on substep
  boundaries; external 24 ppqn on TR1 — six pulses a step, tempo
  estimated from the pulse span), `ff_view.c` (the descriptors, the
  song-global and per-track values, the pages' rows, mutes, ROLL
  reseeds the field at the next bar line), `ff_store.c` (the project
  packed as FFO1 + CRC; a successful unpack leaves the transport
  playing). USB MIDI in is a stub in P0.
- **The field view** (`parts/oc_ui_field.c`): OVERVIEW maps the
  stage onto the panel body — particles as pixels, soloists as 2×2
  blocks — under the header the lanes wore. The lanes part stays,
  tested, for its helpers. Splash says FLOW FIELD; version 0.1.0.
- **Substitutions worth knowing**: `parts/mono_font.h` is the
  project's own 5×7 face — the vendored Tessera face went with the
  submodule, which was never fetched into the seed. The platform's
  Serial banner still prints "Tessera-OC " (platform file, left
  alone in P0).

## Results (2 Dec 2026)

- **Baseline: PASS, both halves.** `tests/ff_baseline_test.c` drives
  the C engine through its real clock on the forced-deterministic
  path; the goldens come from the reference page itself
  (`tests/gen_ff_baseline.js`). (a) crossings and (b) the note log
  match the web engine exactly over 128 steps — **318 notes (lead
  63, bass 128, kick 32, hat 95)** — and every note raises its gate
  exactly once. No golden-log fallback was needed.
- **Host tests: all green** via `tools/build_host.sh` — the baseline
  plus **231 unit checks** (port 41, UI input 53, nav 47, overview
  helpers 12, field view 9, gfx 69), the render check (docs/img and
  tests/golden current), and the CI read-only guards.
- **Device build: PASS.** `pio run -e T40` (PlatformIO 6.2.0,
  teensy@6.0.0 / framework 1.162.0): FLASH code 60,904, RAM1
  variables 52,960, `firmware.hex` built.
  `python3 tools/check_sections.py .pio/build/T40/firmware.elf`:
  **the map is sound** — no orphan RAM, stack headroom 405,792
  bytes.
- Two findings the baseline forced out, both recorded in the code:
  the sim's substep is the web's frame (60 Hz × dt 1.0), because the
  acceleration/damping balance is per call (at 100 Hz × 0.6 the
  stream's terminal speed falls under the lead's speed gate); and
  the snare's density default is the page's 1.0.

## Hardware test (Yakov's, from the brief)

1. Flash `.pio/build/T40/firmware.hex` (Teensy Loader; the
   calibration survives, the o_C settings do not — export first).
2. Boot: the splash says FLOW FIELD 0.1.0_T40; OVERVIEW shows the
   field alive, particles streaming, soloists as blocks.
3. TOP starts/stops the transport; BOTTOM restarts.
4. Patch: lead pitch+gate on **A**, bass on **B**, kick pulses on
   **C**, hats on **D** (closed = short trigger, open = longer).
5. A 24 ppqn clock into TR1: after 24 pulses the header shows EXT
   and the rig's clock drives the steps.
6. TRACK pages edit the parts (GEN/SCL/CV/MOD); PERFORM mutes;
   a ROLL reseeds at the next bar.

## What's next (P1)

- Parameter-page polish (the pages work; the GEN row sets and the
  SCL/MOD layout want a musician's pass).
- `docs/GUIDE.md`: its pictures are current, its text still
  describes the old lanes in places.
- The project save path stays refused by the platform's read-only
  storage; making saves real is a separate, reviewed storage change.
- CV-input modulation is P2 in the scope; USB MIDI in likewise.
- Create the GitHub remote and the draft PR (via pizzabox), with
  this file's results and the hardware steps in the PR body.
