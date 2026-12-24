// The web engine against that of the plugin: the chords of tests/compare_organ.cpp, whose raw output (its sixth
// argument) is given here.
//   node tests/web_parity.mjs church raw.f32 [worst accepted, dB] [seconds]
import fs from "node:fs";
import { OrganEngine } from "../web/organ-engine.js";

const [church, raw, worst = "-60", seconds = "1.5"] = process.argv.slice(2);
const root = new URL("..", import.meta.url), nn = church.padStart(2, "0");
const load = (name) => ({ module: new WebAssembly.Module(fs.readFileSync(new URL(`web/wasm/${name}.wasm`, root))),
  json: JSON.parse(fs.readFileSync(new URL(`web/wasm/${name}.json`, root))) });
const file = fs.readdirSync(new URL("banks/", root)).find((f) => f.startsWith(nn));
const bank = JSON.parse(fs.readFileSync(new URL(`banks/${file}`, root)));
const organ = new OrganEngine({ flue: load("flue"), reed: load("reed"), wind: load("wind"), church: load(`church_${nn}`) }, bank, { capacity: 200, block: 64 });
bank.stops.forEach((s, i) => organ.setStop(i, s.enabled));
organ.divisions.forEach((_, d) => organ.setTremulant(d, 5.2 + 0.1 * d, d === 1 ? 0.04 : 0));
const bytes = fs.readFileSync(raw), theirs = new Float32Array(bytes.buffer, bytes.byteOffset, bytes.length / 4);
const l = new Float32Array(64), r = new Float32Array(64), blocks = Math.floor((Number(seconds) * 48000) / 64);
let e = 0, s = 0, most = 0;
const t0 = performance.now();
for (let b = 0; b < blocks; b += 1) {
  if (b % 8 === 0) organ.divisions.forEach((division, d) => {
    for (const k of [0, 4, 7, 12]) {
      const note = (division.id === "pedal" ? 36 : 55) + k;
      if (b / 8 === 8 * d) organ.noteOn(d, note);
      if (b / 8 === 220 + 8 * d) organ.noteOff(d, note);
    }
  });
  organ.render(l, r, 64);
  most = Math.max(most, organ.active.length);
  for (let i = 0; i < 64; i += 1) {
    const a = theirs[2 * (64 * b + i)], c = theirs[2 * (64 * b + i) + 1];
    e += (a - l[i]) ** 2 + (c - r[i]) ** 2; s += a * a + c * c;
  }
}
const db = 10 * Math.log10(e / s), load100 = ((performance.now() - t0) / (blocks * 64 / 48)) * 100;
console.log(`${bank.name}: web against plugin ${db.toFixed(1)} dB, ${most} pipes, ${load100.toFixed(0)} % of real time`);
process.exit(db <= Number(worst) ? 0 : 1);
