// AudioWorklet of the page: OrganEngine in the audio thread, one node per instrument.
import { OrganEngine, Program, SAMPLE_RATE } from "./organ-engine.js";

// The next instrument takes the WebAssembly memories of the last: a browser gives some hundred of them, and is slow to
// take them back. So one node plays at a time.
const programs = new Map();
let playing = null;
function make(compiled, block, voices) {
  const key = `${compiled.json.filename} ${voices}`, program = programs.get(key);
  if (program) program.init(SAMPLE_RATE);
  else programs.set(key, new Program(compiled, block, voices));
  return programs.get(key);
}

registerProcessor("vibeorgan", class extends AudioWorkletProcessor {
  constructor({ processorOptions: o }) {
    super();
    this.organ = new OrganEngine(o.compiled, o.bank, { capacity: o.capacity, make });
    playing = this;
    this.wait = 0;
    this.score = null;
    this.port.onmessage = ({ data }) => {
      for (const [name, ...args] of data) {
        if (playing !== this) return;
        if (name === "stop") playing = null;
        else if (name === "demo") this.demo(args[0]);
        else this.organ[name](...args);
      }
    };
  }
  /** Plays [start, duration, division, key] notes, sorted; null stops. */
  demo(notes) {
    this.organ.allOff();
    if (!notes) { this.score = null; return; }
    const events = [];
    for (const [t, d, division, key] of notes) events.push([t, 1, division, key], [t + d, 0, division, key]);
    events.sort((a, b) => a[0] - b[0] || a[1] - b[1]); // offs first: a repeated key speaks again
    this.score = { events, next: 0, time: 0 };
  }
  process(_, [out]) {
    if (playing !== this) return false;
    const n = out[0].length, s = this.score;
    if (s) {
      while (s.next < s.events.length && s.events[s.next][0] <= s.time) {
        const [, on, division, key] = s.events[s.next];
        if (on) this.organ.noteOn(division, key); else this.organ.noteOff(division, key);
        s.next += 1;
      }
      s.time += n / sampleRate;
      if (s.next === s.events.length) this.score = null;
    }
    this.organ.render(out[0], out[1], n);
    if ((this.wait -= n) <= 0) {
      this.wait += sampleRate / 30;
      const { active, pressure, held } = this.organ;
      this.port.postMessage({ pipes: active.length, pressure: Array.from(pressure), demo: this.score !== null,
        down: held.map((h) => { const keys = []; h.forEach((k, i) => { if (k) keys.push(i); }); return keys; }) });
    }
    return true;
  }
});
