#!/usr/bin/env node
/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* The baseline generator: run the reference web engine (the script
 * inside flow.html) headlessly, on the forced-deterministic settings
 * path, and write the two golden logs the C baseline test
 * (tests/ff_baseline_test.c) holds the port to:
 *
 *   tests/ff_baseline_crossings.txt  the crossings each step drained
 *   tests/ff_baseline_notes.txt      the note log (lead/bass/kick/hat)
 *
 * The page's own mulberry32 serves every chance call in playStep
 * (Math.random is replaced by the page's rng), so the run is the
 * web engine's music on seed 31415, exactly - not a re-implementation
 * of it. The five voice functions are replaced by loggers: they are
 * the engine's outputs, the seam the C engine's note hook mirrors.
 * (Their visual side effects - hat sparkles, the noise buffer - are
 * page decoration, not engine; the loggers deliberately skip them.)
 *
 * The driver mirrors the module's clock (parts/ff_clock.c): the sim
 * advances in 735-sample substeps (60 Hz, stepOnce(1.0) each - the web's frame cadence, which its physics is tuned to), the
 * step accumulator counts the same samples, and a step fires when
 * the accumulator reaches 44100*60/(122*4) - sim first, step after.
 *
 * Usage: node tests/gen_ff_baseline.js [path-to-flow.html]
 * (default: ../../sumi/flow.html, the reference page). Regenerate
 * only from the reference page, and say so in the commit. */
'use strict';
const fs = require('fs');
const path = require('path');

const pagePath = process.argv[2] || path.join(__dirname, '..', '..', 'sumi', 'flow.html');
const html = fs.readFileSync(pagePath, 'utf8');
const m = html.match(/<script>([\s\S]*?)<\/script>/);
if (!m) {
    console.error('gen_ff_baseline: no <script> block in ' + pagePath);
    process.exit(1);
}

/* ---- the smallest DOM the script can load and run playStep in ---- */
const gradStub = { addColorStop() {} };
const ctxStub = new Proxy({}, {
    get(t, p) {
        if (p in t) return t[p];
        return () => gradStub;
    },
    set(t, p, v) { t[p] = v; return true; }
});
function makeEl() {
    const el = {
        children: [], style: {}, dataset: {}, checked: false, value: '0',
        textContent: '', innerHTML: '', width: 0, height: 0,
        onclick: null, oninput: null,
        classList: { add() {}, remove() {}, toggle() {}, contains: () => false },
        addEventListener() {}, removeEventListener() {}, dispatchEvent() {},
        click() {},
        appendChild(c) { el.children.push(c); return c; },
        querySelector: () => makeEl(),
        querySelectorAll: () => [],
        getContext: () => ctxStub,
        getBoundingClientRect: () => ({ left: 0, top: 0, width: 640, height: 720 }),
        setPointerCapture() {}, releasePointerCapture() {}
    };
    return el;
}
const els = {};
global.document = {
    getElementById: id => els[id] || (els[id] = makeEl()),
    createElement: () => makeEl(),
    addEventListener() {},
    querySelector: () => makeEl(),
    querySelectorAll: () => [],
    hidden: false,
    body: makeEl()
};
global.window = global;
global.innerWidth = 640;
global.innerHeight = 720;
global.devicePixelRatio = 1;
global.location = { search: '?seed=31415', hash: '' };
global.history = { replaceState() {} };
global.localStorage = { getItem: () => null, setItem() {}, removeItem() {} };
/* Node's own navigator stands: the page reads it only in its MIDI
 * button's handler, which the driver never clicks */
global.addEventListener = () => {};
global.requestAnimationFrame = () => {};   /* the frame loop never runs: the driver below is the clock */

const driver = `
;(function () {
    /* the page's seeded stream serves every chance call */
    Math.random = rng;
    /* the forced-deterministic settings path: densities full, no
     * swing, no burst, no variation, no octave pops */
    leadDensity = 1; kickDen = 1; clapDen = 1; hatDen = 1;
    swingAmt = 0; burstAmt = 0; bassVar = 0; bassOct = 0; octChance = 0;
    /* the voices, as loggers (part: 0 lead, 1 bass, 2 kick, 3 hats) */
    const notes = [], cross = [];
    let absStep = 0;
    lead = (midi, t, vel) => notes.push([absStep, 0, midi, Math.max(0, Math.min(127, Math.round(vel * 127)))]);
    bass16 = (midi, t, vel, gate) => notes.push([absStep, 1, midi, Math.max(0, Math.min(127, Math.round(vel * 127)))]);
    kick = (t, vel) => notes.push([absStep, 2, 36, Math.max(0, Math.min(127, Math.round(vel * 127)))]);
    snare = (t, vel) => {};   /* computed by the engine, routed nowhere */
    hat = (t, open, vel) => notes.push([absStep, 3, open ? 46 : 42, Math.max(0, Math.min(127, Math.round(vel * 127)))]);
    /* the module's clock, mirrored: 735-sample substeps, the step
     * accumulator in samples, sim first and the step after */
    const stepSamples = 44100 * 60 / (122 * 4);
    let stepAcc = 0;
    while (absStep < 128) {
        stepOnce(1.0);
        stepAcc += 735;
        while (stepAcc >= stepSamples && absStep < 128) {
            stepAcc -= stepSamples;
            cross.push([absStep,
                        pending.map(e => e.row).join(','),
                        pendingLead.map(e => e.row).join(',')]);
            playStep(absStep % 16, 0);
            absStep++;
        }
    }
    global.__ff_notes = notes;
    global.__ff_cross = cross;
})();`;

eval(m[1] + driver);

const PART = ['lead', 'bass', 'kick', 'hat'];
const crossLines = global.__ff_cross.map(([s, all, lead]) =>
    `step ${s} all ${all === '' ? '-' : all} lead ${lead === '' ? '-' : lead}`);
const noteLines = global.__ff_notes.map(([s, p, midi, vel]) =>
    `step ${s} part ${PART[p]} midi ${midi} vel ${vel}`);

const crossPath = path.join(__dirname, 'ff_baseline_crossings.txt');
const notesPath = path.join(__dirname, 'ff_baseline_notes.txt');
fs.writeFileSync(crossPath, crossLines.join('\n') + '\n');
fs.writeFileSync(notesPath, noteLines.join('\n') + '\n');
console.log(`gen_ff_baseline: ${crossLines.length} steps, ${noteLines.length} notes ` +
            `(${PART.map((p, i) => p + ' ' + global.__ff_notes.filter(n => n[1] === i).length).join(', ')})`);
process.exit(0);
