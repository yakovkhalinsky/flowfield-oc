# Status

Last updated 2026-12-03. Update this file at the start and end of every job
(see `CLAUDE.md`).

## Where it stands

- **P0 is done** (brief: `docs/briefs/2026-12-02-p0.md`). The Flow
  Field engine runs behind the tessera-oc platform's seam; OVERVIEW
  is the field itself; the baseline passes; the device build is
  green. **Untested on hardware — only Yakov flashes.**
- **P0.1 + P0.2 are done, on branch `feat/p0-flowfield`** (briefs:
  `docs/briefs/2026-12-03-p0-1-single-voice.md` and
  `docs/briefs/2026-12-03-p0-2-optional-clock-in.md`), shipping
  together as **0.1.1**: one voice split across A (pitch, held) and
  B (gate), the bass computed and routed nowhere, three tracks on
  the panel, and TR1 an optional clock in behind the Clock setting.
  Host suite and device build green; the baseline is unchanged and
  still exact. **Untested on hardware.**
- **P0.3 is done, on the same branch** (brief:
  `docs/briefs/2026-12-03-p0-3-drum-gate-level.md`), still shipping
  as **0.1.1**: the kick and the hats write `FF_GATE_PITCH` (+6 V)
  instead of their notes' pitches, so C and D are real gates.
  Baseline unchanged and exact; host suite and device build green.
  **Untested on hardware.**
- **Push state.** P0 is on GitHub (`yakovkhalinsky/flowfield-oc`,
  public) with draft PR #1. The 0.1.1 commits are **local only** —
  this machine has no GitHub auth; they go up via pizzabox, per the
  usual route, and update PR #1.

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

## What P0.1 + P0.2 changed (3 Dec 2026)

- **The routing** (`parts/ff_engine.c`): a lead note is a pitch
  write on A at its onset plus a gate rise/fall pair on B, B parked
  at `FF_GATE_PITCH` (+6 V, the platform's own gate octave, so B's
  high is the module's gate level). A is held up from the first
  note on — the platform only shows a channel's pitch while its
  gate is up, so the hold *is* the pitch output, and it survives
  stops and mutes. The bass's `ff_note_on` call is gone (its
  computation and draws are untouched, like the snare's); the parts
  renumbered — voice 0, kick 1, hats 2, bass 3 — and the baseline
  test's name table reordered with them, so the golden log's text
  is byte-identical.
- **The panel** (`parts/ff_view.c`, `firmware/oc_ui.cpp`): three
  tracks (VOICE / KICK / HATS on PERFORM and OVERVIEW). The bass's
  four knobs and the Clock setting are song-global P rows on the
  MOD page (Swing, Burst, Bass, Colour, Oct pops, Gate, Clock).
  The voice's CV page drops the Out mode row; `oc_cv_rows` now
  takes the track. `oc_cv_scale` / `oc_out_mode` answer the
  platform **by channel** now (A the voice's page, B neither scale
  nor clock, C/D the drums' pages), since a channel is no longer a
  part. The project format is **FFO2**.
- **The clock** (`parts/ff_clock.c`, `firmware/oc_platform.cpp`):
  the engine owns the follow. `oc_clock_wants_external()` reports
  the Clock setting; the platform's watch counts pulses only when
  it is set, releases with `oc_clock_source(0)` when it clears,
  and the engine refuses a latch, a start and pulses while the
  setting is Int — so the old 24-pulse auto-takeover is gone at
  both ends. In TR1 with no clock the transport arms but the steps
  do not advance (the field still flows); a stopped clock leaves
  the steps stopped. The release drops the gates and stops the
  transport, so the internal tempo resumes on the next TOP, not
  mid-song.
- Two things worth knowing: the sim's frame counter
  (`ff_sim_frame`, the soloist re-pick phase) is **not** reset by a
  reseed — a ROLL's field evolves from its seed but not on a cold
  boot's frame phase (P0 behaviour, left as it is; the baseline's
  contract is the cold start, and it holds). And a code-reading
  finding from the same review, **fixed by P0.3** (brief:
  `docs/briefs/2026-12-03-p0-3-drum-gate-level.md`): the kick's
  note pitch (36) is the 0 V reference itself, so on the platform's
  model (a channel shows its pitch while its gate is up, 0 V at
  rest) channel C sat at 0 V high and low — no pulse at all — and
  the hats' notes sat at +0.5 V (closed) and +0.83 V (open). The
  drums now write `FF_GATE_PITCH` like B, so C and D stand at
  +6 V while their gates are up; closed and open hats are told
  apart by gate length alone. The note log, the patterns and the
  timing are untouched, and the baseline's output checks now hold
  every C/D write at the gate pitch.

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

## Results (3 Dec 2026, P0.1 + P0.2)

- **Baseline: PASS, unchanged.** The same goldens, generated for
  P0 and not regenerated: crossings and the 318-note log exact
  (lead 63, bass 128, kick 32, hat 95). The output layer is now
  checked on the new routing: one pitch write on A and one gate
  rise on B per lead note, A raised exactly once (the hold), B
  parked at the gate pitch, kick/hats one write and rise per note
  on C/D, the bass's 128 notes silent on every channel, and on
  stop the gates fall while A keeps the last lead pitch.
- **Clock test: PASS** (`tests/ff_clock_test.c`, new): on Int a
  128-step run harassed with pulses, a clock start and latch
  offers produces the golden log byte for byte; on TR1 the armed
  transport advances nothing without pulses, 192 pulses at a
  140 BPM span drive exactly 32 steps and set the tempo to 140,
  the kicks land on their steps, a stopped clock stops the steps,
  and the release drops the gates and stops, with the internal
  clock stepping again on the next start.
- **Host tests: all green** via `tools/build_host.sh` — the
  baseline, the clock test, **231 unit checks** (port 41, UI input
  53, nav 47, overview helpers 12, field view 9, gfx 69), the
  render check (docs/img and goldens current; PERFORM now reads
  T1 VOICE / T2 KICK / T3 HATS), and the CI read-only guards.
- **Device build: PASS.** `pio run -e T40`: FLASH code 60,664,
  RAM1 variables 53,088, `firmware.hex` built (230,507 bytes).
  `tools/check_sections.py`: **the map is sound** — no orphan RAM,
  stack headroom 405,664 bytes.

## Results (3 Dec 2026, P0.3)

- **Baseline: PASS, unchanged.** The same goldens, not
  regenerated: crossings and the 318-note log exact (lead 63,
  bass 128, kick 32, hat 95). The output checks now also hold
  every write on C and D at `FF_GATE_PITCH` — one gate-pitch
  write and one gate rise per drum note, no write off the level.
- **Host tests: all green** via `tools/build_host.sh` — the
  baseline, the clock test, **231 unit checks** (port 41, UI
  input 53, nav 47, overview helpers 12, field view 9, gfx 69),
  the render check (docs/img and tests/golden current), and the
  CI read-only guards.
- **Device build: PASS.** `pio run -e T40`: FLASH code 60,664,
  RAM1 variables 53,088, `firmware.hex` built (230,507 bytes).
  `tools/check_sections.py`: **the map is sound** — no orphan
  RAM, stack headroom 405,664 bytes.

## Hardware test (Yakov's, from the briefs)

1. Flash `.pio/build/T40/firmware.hex` (Teensy Loader; the
   calibration survives, the o_C settings do not — export first).
2. Boot: the splash says FLOW FIELD 0.1.1_T40; OVERVIEW shows the
   field alive, particles streaming, soloists as blocks.
3. TOP starts/stops the transport; BOTTOM restarts.
4. Patch: **A → VCO 1V/oct, B → envelope gate in, C → kick
   trigger, D → hats trigger.** Play: pitch and gate arrive
   separately; between notes the pitch holds while the gate
   rests. (Nothing comes out of B but the gate, and nothing but
   pitch out of A.) C and D stand at +6 V while their gates are
   up (P0.3) — real pulses, the open hat's gate longer than the
   closed one's.
5. Clock: leave the setting on **Int** (TRACK → MOD → Clock) and
   patch a running rig clock into TR1 — the module keeps its own
   tempo. Switch Clock to **TR1**: within a beat it locks to the
   rig (header shows EXT). Switch back to Int: it lets go (gates
   fall, transport stops); TOP starts it on its own tempo again.
6. TRACK pages edit the three tracks (GEN/SCL/CV/MOD — the bass's
   knobs and Clock are on MOD); PERFORM mutes; a ROLL reseeds at
   the next bar.

## What's next (P1)

- Push the 0.1.1 commits (via pizzabox) so draft PR #1 carries
  them, with this file's results and the hardware steps.
- Parameter-page polish (the pages work; the GEN row sets and the
  SCL/MOD layout want a musician's pass).
- `docs/GUIDE.md`: its pictures are current, its text still
  describes the old lanes in places.
- The project save path stays refused by the platform's read-only
  storage; making saves real is a separate, reviewed storage change.
- CV-input modulation is P2 in the scope; USB MIDI in likewise.
- The drum gate pitch is fixed (P0.3, above): the hardware test
  now listens for real +6 V pulses on C and D.
