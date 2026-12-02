# CLAUDE.md: start here

This file and the docs it points to are enough to keep building
flowfield-oc standalone in Claude Code, with no outside agents. Read
them in this order:

1. `docs/STATUS.md`: where the work is right now, what's next, and what's open.
2. `docs/briefs/`: the brief for each job that has been run, newest last.
3. `README.md`: what the firmware is, the output map, the build.
4. `docs/GUIDE.md`: the panel and controls guide (its text lags the field
   view; the pictures are current).
5. `docs/UI-PLAN.md`, `CHANGELOG.md`: the platform layer's plan and history
   (the platform is seeded from tessera-oc).

The design of record for the engine is the scope in the working
notes (`~/workspace/flowfield-uoc/scope.md`, outside the repo).

## The rule: write it down first

Before you start any job, save its brief as `docs/briefs/YYYY-MM-DD-<phase>.md`
and update `docs/STATUS.md` (what you're about to do, and on which branch). When
the job finishes, update `docs/STATUS.md` again with the result, the PR, the
commit and the next step. If a session dies halfway, the next one picks up from
these files.

## Hardware (Yakov's module)

- An original **mxmxmx uO_C rev A**. The PCB reads "origin uo_c by mxmxmx". It
  has a Teensy 4.0 and no VOR jack or switch. The panel reads µO_C.
- The panel, top to bottom:
  - the OLED (SH1106, 128x64)
  - two buttons side by side
  - two encoders, L and R
  - trigger inputs 1–4
  - CV inputs 1–4
  - CV outputs A–D
- The **left button** is play/stop; the code calls it `TOP`. The **right
  button** is restart and shift; the code calls it `BOTTOM`.
- The left encoder's shaft (pins 21/22) reads reversed. The build corrects it
  with `-DOC_ENC_REV_PINS_21_22=1`. The right encoder is fine.
- Pin 9 is the DAC reset on this board, which is safe.
- The button pins 4/5 need about 11 ms to settle after their pull-ups switch on.
  Boot waits 25 ms, then reads 3 samples, because a shorter wait gave false safe
  modes.
- The known-good fallback firmware is Phazerville T40. Calibration survives a
  reflash.

## Build, test, flash

```sh
tools/build_host.sh                        # host tests (incl. the baseline)
pio run -e T40                             # device build -> .pio/build/T40/firmware.hex
pio run -e T40 -t size
python3 tools/check_sections.py .pio/build/T40/firmware.elf
```

There is no submodule and nothing to generate: the tree builds as it
stands. `[env:T40]` already sets `-DOC_HW_UOC_A`. Flash the hex with
the Teensy Loader. Only Yakov flashes, on his own computer: never
with a Teensy attached to a build host.

## Working rules

- Work on a fresh branch from `main` and open a **draft** PR with CI green. The
  PR body has a summary, screenshots, test counts, hardware test steps for Yakov
  (what to press, what to see) and the risks.
- Merge only after Yakov OKs it, and use **merge commits** (no squash, no
  rebase-merge). Never force-push. `main` is protected.
- Commit as `Yakov <646086+yakovkhalinsky@users.noreply.github.com>`.
- Storage stays read-only: nothing saves to the module until a separate,
  reviewed storage PR.
- **The engine must match the web**: the baseline
  (`tests/ff_baseline_test.c`) holds the port to the reference page's
  crossings and note log (`tests/ff_baseline_*.txt`). Regenerate the
  goldens only from the reference `flow.html`, with
  `tests/gen_ff_baseline.js`, and say so in the commit. If a change
  alters the music, it alters the goldens deliberately — never edit
  them by hand, and never weaken the test to make it pass.
- Every chance choice in the engine draws from the one seeded
  mulberry32 stream, in the web's call order — including the choices
  whose results the module cannot use (the snare's velocity, the
  hats' humanisation). That is what keeps the two engines in step.
- The engine runs in the 60 µs ISR's advance. UI writes go only
  through the seam's accessors (`oc_tx_set`, `oc_track_param_set`) or
  single stores.
- A display redraw holds SPI for about 1–1.5 ms, which delays the DAC. Keep
  flushes sliced.
- Do not touch `firmware/oc_imxrt1062.ld` or the platform boot code
  without a brief that says so: the memory map is the platform's,
  and its checks (`tools/check_sections.py`, the CI read-only
  greps) are the module's safety net.
