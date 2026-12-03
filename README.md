# FlowField-OC

**Flow Field, as firmware for the Ornament & Crime module.**

Flow Field is a web sequencer (live at
[yakov.khalinsky.com/sequencers/flow-field](https://yakov.khalinsky.com/sequencers/flow-field/)):
two hundred particles stream through a seeded flow field drawn on a
canvas of pitch bands, and the stream sings — soloist particles
crossing into a new band are the lead, the low half's centroid is the
bass, and a kick / snare / hats backbone runs under it.

An o_C module has no audio and no need of it: four CV outputs, four
trigger *inputs*, a display and two encoders. It is a sequencer for
the rig. So this is Flow Field's *engine* on that hardware — the
field, the particles and the music, with the voices left to the rig.

The port is held to the web's own music: a host baseline
(`tests/ff_baseline_test.c`) runs the C engine against the reference
page's crossings and note log on the same seed, generated from the
page itself by `tests/gen_ff_baseline.js`. On the
forced-deterministic settings path the two match exactly — 128
steps, 318 notes. See [Status](#status).

---

## The outputs

The module has four CV outs (a DAC8565, then an OPA2172 buffer) and
**no digital outs**: its trigger jacks are inputs. There is no MIDI
out. The one voice is split across two outs, pitch on one and gate
on the other, the way a mono synth wants them; the drums get an out
each.

| Out | What it carries |
|---|---|
| **A** | **Voice pitch**: the soloists' crossings as pitch CV alone — it changes at a note's onset and **holds the last note's pitch** while the gate is down |
| **B** | **Voice gate**: the lead's gate on its own, at the module's gate level (+6 V) — high exactly while a note sounds |
| **C** | **Kick**: pulses on the pattern (four / half / offbeat) |
| **D** | **Hats**: pulses, offbeat opens and 16ths/8ths; closed is a trigger, open a longer gate |

The **bass and the snare are computed but routed nowhere**: the
engine plays them in full (their patterns, movement modes, colour
variation and densities spend the same chance, in the same order,
as the web's — that is what keeps the baseline exact) and the outs
above are the whole of what the module plays. The bass's knobs are
the song's, on the MOD page, the way the web's Bass panel is a
panel of the song.

The pitches are **1 V an octave** through the module's own EEPROM
calibration, 0 V = MIDI 36 (C2). Velocity has no CV to go to; it
shapes nothing on the outs (the web's humanisation still spends its
chance, so the two engines stay in step).

| In | |
|---|---|
| **TR1** | the rig's clock, 24 ppqn — **only when the song's Clock setting says TR1** (MOD page; the default is Int, and on Int TR1 is ignored however long it runs). On TR1 the engine follows after 24 pulses and the tempo follows the pulses; switching the setting while a clock runs picks it up, and switching back lets go |
| **TR2..TR4, CV1..CV4** | read by the platform, unused by the engine (CV modulation is P2 in the scope) |

## Controls

The panel idiom is the port's (see [docs/GUIDE.md](docs/GUIDE.md) —
its text still describes the old lanes in places; the pictures are
current):

- **TOP** (left button): play / stop. **BOTTOM** (right): restart;
  also shift.
- **OVERVIEW** is the field itself: every particle a pixel, the
  soloists 2×2 blocks, under a header with the transport, the tempo
  (or EXT) and the selected track.
- **TRACK** pages carry the parameters, for the three tracks
  (voice, kick, hats): GEN (the part's own knobs), SCL (root, scale,
  flow, turbulence, soloists, particles), CV (the track's octave,
  cents, accent, CV scale — and the out mode, for the drum tracks;
  the voice's outs are settled: A is always the pitch, B always the
  gate), MOD (swing, burst, the bass's knobs, and the Clock
  setting). **PERFORM** mutes and ROLLs (a ROLL reseeds the field
  at the next bar line). **PROJECT** is the slots — the storage is
  read only on this build, so a save is refused by the platform,
  politely.

## Status

**P0 + P0.1 + P0.2 are built and host-verified (version 0.1.1);
untested on hardware.** Yakov's hardware test (from the briefs):
flash the hex → the field is alive on OVERVIEW; TOP starts/stops;
patch A → VCO 1V/oct, B → envelope gate in, C → kick trigger,
D → hats trigger: pitch and gate arrive separately, and between
notes the pitch holds while the gate rests. With Clock=Int a rig
clock in TR1 changes nothing; switch Clock to TR1 and it locks;
switch back and it lets go.

| | State |
|---|---|
| The engine (field, particles, playStep) behind the port's seam | done — `parts/ff_*.c` |
| The baseline against the web engine | **passing**: crossings and note log, 128 steps / 318 notes — unchanged by P0.1/P0.2 |
| Host tests | the baseline + the clock test + 231 checks (port 41, UI input 53, nav 47, overview helpers 12, field 9, gfx 69) |
| OVERVIEW field view, splash, version 0.1.1 | done |
| Device build (`pio run -e T40`) | see `docs/STATUS.md` for the latest |
| P1 | parameter-page polish, the GUIDE refresh, the project save path (a separate reviewed storage change) |

The design of record is the scope in the working notes
(`~/workspace/flowfield-uoc/scope.md`); the job briefs are
`docs/briefs/2026-12-02-p0.md` (P0) and the two of 2026-12-03
(P0.1, P0.2), and `docs/STATUS.md` is where the work is written
down as it goes.

## Layout

```
firmware/            the firmware
  oc_engine.c          the engine as one unity unit (the ff parts below)
  ff_engine.h          the engine's shared state and its face to the screen
  param_desc.h         the parameter descriptor the screen reads
  oc_platform.cpp      the module: the pins, the CV out, the calibration, the tick
  oc_display.cpp       the OLED (the SH1106, over the DAC's SPI bus)
  oc_ui.cpp            the UI's shell: the 1 kHz controls sampler, the screens
  oc_ui_parts.c        the UI's parts (parts/) as one unit of the firmware
  oc_storage.cpp       the module's own flash (the projects; read only)
  oc_port.h            the engine's and the platform's interface
  oc_version.h         the release the firmware carries (0.1.1)
  oc_imxrt1062.ld      the memory map (the platform's; untouched by the engine swap)
parts/               the engine's and the UI's pure-C parts
  ff_engine.c          the field, the particles, playStep, the note outs
  ff_clock.c           the transport and the clocks (internal steps, external pulses)
  ff_view.c            the descriptors, the values, the rows, mutes, ROLL
  ff_store.c           the project, packed (FFO2, CRC)
  oc_ui_*.c            the UI's parts (input, nav, gfx, screen, overview helpers, field)
  mono_font.h          the 5 x 7 face (the project's own; the vendored one went with the submodule)
tests/
  ff_baseline_test.c   the engine against the web's logs
  ff_clock_test.c      the Clock setting: Int against TR1, at the seam
  gen_ff_baseline.js   the logs, generated from the reference page
  ff_baseline_*.txt    the golden logs (never edited by hand)
  oc_*_test.c          the port's and the UI's unit tests
tools/
  build_host.sh        the host build and tests
  render_screens.sh    the guide's screens, drawn by the firmware's own code
  check_sections.py    the memory map's check
docs/
  STATUS.md            where the work is
  briefs/              the brief for each job
  GUIDE.md             the panel guide (text lags the pictures; P1)
```

The platform layer (the module code, the screen's shell, the
storage) is seeded from **tessera-oc**, Yakov's earlier o_C port,
whose platform conventions come from O_C-Phazerville and the
original Ornament & Crime (mxmxmx). See [NOTICE](NOTICE).

## Build and test

```sh
tools/build_host.sh          # build and run the host tests
tools/build_host.sh build    # build only
pio run -e T40               # the device build -> .pio/build/T40/firmware.hex
python3 tools/check_sections.py .pio/build/T40/firmware.elf
```

The baseline's goldens regenerate only from the reference page:

```sh
node tests/gen_ff_baseline.js /path/to/flow.html
```

### Flashing

> **⚠️ A flash erases the module's settings and its presets.**
>
> A Teensy Loader upload erases the program flash outside the EEPROM
> emulation, where the o_C's own firmware keeps its settings. Export
> them over USB first. The **calibration survives**: it lives in the
> EEPROM, which a flash does not touch. This firmware never writes
> the flash itself (the storage is read only), so flashing is the
> only thing that changes it.
>
> Only Yakov flashes, on his own computer.

## Licence

GPL-3.0-only. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
