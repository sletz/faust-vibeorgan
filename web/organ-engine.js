// The organ around the Faust programs, for the AudioWorklet and for Node: plugin/OrganHost.h in JavaScript. It reads an
// instrument (banks/*.json), gives each speaking pipe a voice (wasm/flue or wasm/reed), blows them with wasm/wind and
// lets them sound in wasm/church_NN. All of it runs at 48 kHz.
import { FaustWasmDsp } from "./faust-wasm-dsp.js";
import { temperaments } from "./temperaments.js";

export const SAMPLE_RATE = 48000;
export const REED_COST = 2.6; // of a reed voice, in flue voices
const MAX_DIVISIONS = 5;
const at = (x, i) => (Array.isArray(x) ? x[i] : x);
const fraction = (db) => (2 / Math.PI) * Math.atan(10 ** (db / 20));

/** A Faust program, or several voices of it, whose controls are found by the end of their address. */
export class Program extends FaustWasmDsp {
  constructor(compiled, block, voices) {
    super(compiled, SAMPLE_RATE, block, voices);
    this.names = new Map();
    for (const [key, index] of this.controls) {
      const parts = key.split("/");
      this.names.set(parts.at(-1), index);
      this.names.set(parts.slice(-2).join("/"), index);
    }
  }
  index(name) {
    const index = this.names.get(name);
    if (index === undefined) throw new Error(`no control ${name}`);
    return index;
  }
  write(index, value, voice = 0) { this.exports.setParamValue(voice * this.stride, index, value); }
  read(index, voice = 0) { return this.exports.getParamValue(voice * this.stride, index); }
}

export class OrganEngine {
  /**
   * @param {{flue, reed, wind, church}} compiled {module, json} of each program
   * @param {Object} bank an instrument
   * @param {{capacity?: number, block?: number, make?: Function}} options capacity: the pipes that may sound together,
   *   in flue voices; make: gives the Program of a compiled program, freshly initialized
   */
  constructor(compiled, bank, { capacity = 64, block = 128, make = (...args) => new Program(...args) } = {}) {
    this.block = block;
    this.capacity = capacity;
    this.divisions = bank.divisions;
    this.zones = bank.zones;
    this.master = bank.master;
    this.stereoWidth = bank.stereoWidth;
    this.ratio = new Float64Array(12).fill(1);
    const count = [Math.max(1, Math.floor(capacity)), Math.max(1, Math.floor(capacity / REED_COST))];
    this.pools = [compiled.flue, compiled.reed].map((c, k) => {
      const program = make(c, block, count[k]), common = {};
      for (const name of ["freq", "gain", "gate", "seed", "pan", "alive", "bore"]) common[name] = program.index(name);
      return { program, free: Array.from({ length: count[k] }, (_, i) => count[k] - 1 - i), common };
    });
    this.load = 0; // of the voices in use, in flue voices
    this.active = [];
    this.pipes = [];
    this.byNote = Array.from({ length: 128 }, () => []);
    this.stops = bank.stops.map((s) => ({ name: s.name, division: s.division, drawn: false }));
    bank.stops.forEach((s, stop) => this.addStop(bank, s, stop));
    this.held = this.divisions.map(() => new Uint16Array(128));
    this.couplers = this.divisions.map((_, a) => this.divisions.map((_, b) => a === b));
    for (const [a, b] of bank.couplers) this.couplers[a][b] = true;

    this.wind = make(compiled.wind, block, 1);
    this.aperture = new Float64Array(MAX_DIVISIONS);
    this.pressure = new Float64Array(MAX_DIVISIONS).fill(1);
    this.reservoirOf = [];
    this.windControl = [];
    for (let d = 0; d < MAX_DIVISIONS; d += 1) {
      const box = `Division_${d}/`, blown = Boolean(bank.wind?.reservoirs.length) && d < this.divisions.length;
      this.windControl.push(["rate", "depth", "load"].map((n) => this.wind.index(box + n)));
      this.wind.write(this.wind.index(box + "bellows"), blown ? 1 : 0);
      this.reservoirOf.push(blown ? bank.wind.divisions[d] : 0);
      if (!blown) continue;
      const r = bank.wind.reservoirs[this.reservoirOf[d]];
      for (const n of ["nominal_pa", "capacity_cm2", "droop"]) this.wind.write(this.wind.index(box + n), r[n]);
      for (const [n, value] of Object.entries(r.bellows)) this.wind.write(this.wind.index(box + n), value);
    }

    this.church = make(compiled.church, block, 1);
    if (this.church.inputs !== 2 * this.zones.length) throw new Error("the church is not that of the instrument");
    this.room = ["Wet", "Direct", "Early", "Late", "Volume"].map((n) => this.church.index(n));
    this.expression = this.zones.map(() => ({ gain: 1, target: 1 }));
    this.smooth = 1 - Math.exp(-1 / (0.025 * SAMPLE_RATE));
    this.setWetDb(bank.wetDb);
    this.setVolumeDb(0);
  }

  addStop(bank, s, stop) {
    for (let note = 0; note < 128; note += 1) {
      for (const r of s.ranks) {
        if (note < r.low || note > r.high) continue;
        const v = bank.voices[r.voice], i = note - r.low, reed = v.type === "reed" ? 1 : 0;
        const gain = at(r.gain, i);
        if (gain === 0) continue;
        const program = this.pools[reed].program, settings = [];
        for (const [key, value] of Object.entries(v)) if (key !== "type" && key !== "low") settings.push([program.index(key), at(value, note - v.low)]);
        if (!reed) for (const key of ["tone_gain", "tone_limit", "tone_periods", "tone_phase", "chiff_db"]) settings.push([program.index(key), at(r[key], i)]);
        const area = Math.PI * at(v.boreDiameter, note - v.low) ** 2 * 2.5e-3;
        this.byNote[note].push(this.pipes.length);
        this.pipes.push({
          stop, note, reed, settings, gain, division: s.division, zone: 2 * s.division + (note & 1), rank: r.rank & 7,
          freq: 440 * 2 ** ((note - 69) / 12) * r.multiplier, bore: at(r.bore, i),
          aperture: area * (reed ? 0.025 * at(v.reedGap, note - v.low) : 0.035),
          seed: (12345 + Math.imul(this.pipes.length, 2654435761 | 0)) | 0, voice: -1, gate: false,
        });
      }
    }
  }

  valid(d, n) { return d >= 0 && d < this.divisions.length && n >= 0 && n < 128; }
  noteOn(d, n) { if (this.valid(d, n) && (this.held[d][n] += 1) === 1) this.update(n); }
  noteOff(d, n) { if (this.valid(d, n) && this.held[d][n] > 0 && (this.held[d][n] -= 1) === 0) this.update(n); }
  allOff() { for (const h of this.held) h.fill(0); this.updateAll(); }
  setStop(stop, drawn) { if (this.stops[stop].drawn !== drawn) { this.stops[stop].drawn = drawn; this.updateAll(); } }
  setCoupler(keys, sounding, on) {
    if (keys !== sounding && this.couplers[keys][sounding] !== on) { this.couplers[keys][sounding] = on; this.updateAll(); }
  }
  setTremulant(d, rate, depth) { this.wind.write(this.windControl[d][0], rate); this.wind.write(this.windControl[d][1], depth); }
  /** Swell box of a division: 0 closed (-24 dB) to 1 open. */
  setExpression(d, open) { this.expression[2 * d].target = this.expression[2 * d + 1].target = 10 ** (-1.2 * (1 - Math.min(1, Math.max(0, open)))); }
  /** Applies to the notes played from now on. */
  setTuning(a4, temperament) { temperaments[temperament][1].forEach((cents, k) => { this.ratio[k] = (a4 / 440) * 2 ** (cents / 1200); }); }
  /** Wet / dry ratio, dB; -80 and below: dry. */
  setWetDb(db) {
    db = Math.min(db, 24);
    const t = Math.max(0, (db - 12) / 12);
    this.church.write(this.room[0], db <= -80 ? 0 : Math.min(1, fraction(db) + (1 - fraction(24)) * t * t));
  }
  setLevels(...trims) { trims.forEach((db, i) => this.church.write(this.room[1 + i], Math.max(-60, db))); }
  setVolumeDb(db) { this.church.write(this.room[4], this.master * (db <= -80 ? 0 : 10 ** (db / 20))); }

  updateAll() { for (let n = 0; n < 128; n += 1) this.update(n); }
  update(note) {
    const sounding = this.divisions.map((_, d) => this.held.some((h, k) => h[note] > 0 && this.couplers[k][d]));
    for (const id of this.byNote[note]) {
      const p = this.pipes[id], want = this.stops[p.stop].drawn && sounding[p.division];
      if (want === p.gate || (want && !this.start(id))) continue;
      p.gate = want;
      this.set(p, "gate", want ? 1 : 0);
      const r = this.reservoirOf[p.division];
      this.aperture[r] = Math.max(0, this.aperture[r] + (want ? p.aperture : -p.aperture));
    }
  }
  set(p, name, value) { const pool = this.pools[p.reed]; pool.program.write(pool.common[name], value, p.voice); }
  cost(p) { return p.reed ? REED_COST : 1; }
  release(p) {
    this.pools[p.reed].free.push(p.voice);
    p.voice = -1;
    this.load -= this.cost(p);
  }
  // A pipe that still rings takes its voice back; another takes a free voice, once the pipes released first have given
  // way to it if the machine is at its limit.
  start(id) {
    const p = this.pipes[id], pool = this.pools[p.reed];
    if (p.voice >= 0) return true;
    while (!pool.free.length || this.load + this.cost(p) > this.capacity) {
      const full = !pool.free.length;
      const oldest = this.active.findIndex((i) => !this.pipes[i].gate && (!full || this.pipes[i].reed === p.reed));
      if (oldest < 0) return false;
      this.release(this.pipes[this.active[oldest]]);
      this.active.splice(oldest, 1);
    }
    p.voice = pool.free.pop();
    this.load += this.cost(p);
    const r = this.ratio[p.note % 12];
    for (const [index, value] of p.settings) pool.program.write(index, value, p.voice);
    this.set(p, "bore", p.bore / r);
    this.set(p, "freq", p.freq * r);
    this.set(p, "gain", p.gain);
    this.set(p, "seed", p.seed);
    this.set(p, "pan", this.angle(p));
    pool.program.clear(p.voice);
    p.seed = (Math.imul(p.seed, 747796405) + (2891336453 | 0)) | 0; // another noise next time
    this.active.push(id);
    return true;
  }
  angle(p) {
    const z = this.zones[p.zone], d = this.divisions[p.division];
    if (z.layout === 0) return 0;
    const t = (p.note - d.low) / Math.max(1, d.high - d.low), sign = p.note & 1 ? 1 : -1;
    const place = z.layout === 1 ? 2 * t - 1 : z.layout === 2 ? 1 - 2 * t : sign * (0.15 + 0.65 * (z.layout === 3 ? 1 - t : t));
    return ((Math.min(1, Math.max(-1, place + z.rankOffsets[p.rank])) * Math.PI) / 4) * z.width * (this.stereoWidth / 10000);
  }

  /** Renders n samples (at most `block`) into two arrays. */
  render(left, right, n) {
    for (let d = 0; d < MAX_DIVISIONS; d += 1) this.wind.write(this.windControl[d][2], this.aperture[this.reservoirOf[d]]);
    this.wind.compute(n);
    for (let d = 0; d < MAX_DIVISIONS; d += 1) this.pressure[d] = this.wind.output(d)[n - 1];
    const { church } = this;
    for (let c = 0; c < church.inputs; c += 1) church.input(c).fill(0, 0, n);
    for (const id of this.active) {
      const p = this.pipes[id], voice = this.pools[p.reed].program, blow = this.wind.output(p.division), to = voice.input(0);
      for (let i = 0; i < n; i += 1) to[i] = blow[i];
      voice.compute(n, p.voice);
      const mid = voice.output(0), side = voice.output(1), a = church.input(2 * p.zone), b = church.input(2 * p.zone + 1);
      for (let i = 0; i < n; i += 1) { a[i] += mid[i]; b[i] += side[i]; }
    }
    this.expression.forEach((e, z) => {
      if (e.gain === e.target) return;
      const a = church.input(2 * z), b = church.input(2 * z + 1);
      for (let i = 0; i < n; i += 1) { e.gain += this.smooth * (e.target - e.gain); a[i] *= e.gain; b[i] *= e.gain; }
    });
    // Silent pipes give their voice back.
    this.active = this.active.filter((id) => {
      const p = this.pipes[id], pool = this.pools[p.reed];
      if (p.gate || pool.program.read(pool.common.alive, p.voice) !== 0) return true;
      this.release(p);
      return false;
    });
    church.compute(n);
    const l = church.output(0), r = church.output(1);
    for (let i = 0; i < n; i += 1) { left[i] = l[i]; right[i] = r[i]; }
  }
}
