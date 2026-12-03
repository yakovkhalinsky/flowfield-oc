# Brief — P0.1: one voice, split pitch and gate

Date: 2026-12-03. Yakov's direction after the P0 hardware
conversation: "lets make it a single voice, A for voice pitch,
B for voice gate, C and D gates for drums."

## The change

The output map becomes:

- **A — voice pitch:** the lead's pitch CV only. It changes at
  note onset and **holds the last note's pitch** while the
  gate is down (standard mono-synth behaviour with a separate
  gate). No gate shape on A.
- **B — voice gate:** the lead's gate as a clean gate on its
  own output, at the same level the drum pulses use. High
  exactly while a lead note sounds — the same gate timing the
  lead's CV carried in P0 — low otherwise, and low on stop.
- **C — kick gate** (unchanged), **D — hats gate** (unchanged).

The **bass is no longer an output**. Like the snare, it stays
fully computed — pattern, movement modes, colour variation,
every seeded draw spent in the web's order — and is routed
nowhere, so the music the engine generates (and the baseline
parity) is untouched. Its settings move from the track page
to the song-global (P) parameter rows alongside the other
part panels, the way the web version's Bass panel works.

UI consequences: four tracks become — track 1 = voice
(pitch+gate pair; its page holds the lead's params and the
out-mode question is settled: A is always pitch, B is always
gate), track 2 = kick, track 3 = hats; one fewer track page
than P0. Keep the navigation coherent with the existing
idiom; OVERVIEW/field view unchanged. Splash/version bump to
**0.1.1**; CHANGELOG entry; STATUS.md updated.

## Acceptance

- The **music baseline is unchanged**: same goldens, crossings
  and the 318-note log still pass exactly (the bass notes are
  in the log — the log is the music, not the outputs).
- Output-level host tests updated to the new routing and
  green: each lead note = one pitch change on A at onset +
  one gate raise/fall pair on B; no CV or gate events from
  the bass on any output; kick/hats pulses unchanged on C/D;
  all gates fall on stop. Full host suite green.
- `pio run -e T40` builds; `tools/check_sections.py` passes.
- Committed on `feat/p0-flowfield`. Do not push (the push goes
  via pizzabox afterwards).

## Hardware test steps for Yakov (add to STATUS.md)

Patch A → VCO 1V/oct, B → envelope gate in, C → kick trigger,
D → hats trigger. Play: pitch and gate arrive separately;
between notes the pitch holds while the gate rests.
