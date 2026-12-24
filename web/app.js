// The console of the page: it loads an instrument (banks/NN-*.json, wasm/church_NN.wasm), draws its stops and its
// keyboards, and plays the OrganEngine of organ-processor.js.
import { FaustWasmDsp } from "./faust-wasm-dsp.js";
import { SAMPLE_RATE } from "./organ-engine.js";
import { temperaments } from "./temperaments.js";

const ORGANS = [["01-central-german-baroque", "Central German Baroque, 1740"], ["02-french-symphonic", "French Symphonic, 1880"],
  ["03-french-classical", "French Classical, 1750"], ["04-north-german-baroque", "North German Baroque, 1690"], ["05-french-romantic", "French Romantic, 1850"],
  ["06-german-romantic", "German Romantic, 1890"], ["07-italian-renaissance", "Italian Renaissance, 1600"], ["08-iberian-baroque", "Iberian Baroque, 1750"],
  ["09-english-romantic", "English Romantic, 1900"], ["10-french-neoclassical", "French Neoclassical, 1960"]];
const $ = (id) => document.getElementById(id);
const el = (tag, props = {}, ...children) => { const e = Object.assign(document.createElement(tag), props); e.append(...children); return e; };
const title = (id) => id[0].toUpperCase() + id.slice(1);

let context, node, bank, capacity, loading = 0;
let stops = [], tremulants = [], couplers = [], manual = 0, keys = [], gauges = [], demo = false;
const compiled = {};
const send = (...messages) => node?.port.postMessage(messages);

// ---- Settings: [name, label, min, max, step, default, text]
const dB = (x) => `${x.toFixed(1)} dB`;
const KNOBS = [["volume", "Volume", -60, 12, 0.1, 0, dB], ["wet", "Church", -40, 24, 0.1, 0, dB], ["direct", "Direct", -60, 12, 0.1, 0, dB],
  ["early", "Early reflections", -60, 12, 0.1, 0, dB], ["late", "Late field", -60, 12, 0.1, 0, dB], ["width", "Width", 0, 100, 1, 75, (x) => `${x} %`],
  ["rate", "Tremulant rate", 1, 10, 0.01, 5.2, (x) => `${x.toFixed(2)} Hz`], ["depth", "Tremulant depth", 0, 20, 0.1, 4, (x) => `${x.toFixed(1)} %`],
  ["pitch", "Pitch", 392, 470, 0.1, 440, (x) => `${x.toFixed(1)} Hz`]];
const settings = { temperament: 0 }, sliders = {};
for (const [name, label, min, max, step, value, text] of KNOBS) {
  const output = el("output"), input = el("input", { type: "range", min, max, step });
  const show = (x) => { settings[name] = x; input.value = x; output.textContent = text(x); };
  input.addEventListener("input", () => { show(Number(input.value)); applySettings(); });
  input.addEventListener("dblclick", () => { show(name === "wet" ? bank.wetDb : name === "width" ? bank.stereoWidth : value); applySettings(); });
  show(value);
  sliders[name] = show;
  $("knobs").append(el("label", {}, label, output, input));
}
const temperament = el("select", {}, ...temperaments.map(([name], i) => el("option", { value: i, textContent: name })));
temperament.addEventListener("change", () => { settings.temperament = Number(temperament.value); applySettings(); });
$("knobs").append(el("label", {}, "Temperament", el("output"), temperament));

function applySettings() {
  const s = settings, off = (x, lowest) => (x <= lowest ? -80 : x);
  send(["setVolumeDb", off(s.volume, -60)], ["setWetDb", off(s.wet, -40)], ["setLevels", s.direct, s.early, s.late], ["setTuning", s.pitch, s.temperament],
    ...tremulants.map((t, d) => ["setTremulant", d, s.rate, t.on ? s.depth / 100 : 0]));
}

// ---- A button that stays down
function toggle(text, on, change) {
  const b = el("button", { textContent: text });
  const t = { on, set(x) { t.on = x; b.setAttribute("aria-pressed", x); }, button: b };
  t.set(on);
  b.addEventListener("click", () => { t.set(!t.on); change(t.on); });
  return t;
}

// ---- The console of an instrument
function draw() {
  $("divisions").replaceChildren(); $("couplers").replaceChildren(); $("keyboards").replaceChildren();
  gauges = []; keys = []; manual = 0;
  stops = bank.stops.map((s, i) => toggle(s.name, s.enabled, (on) => send(["setStop", i, on])));
  tremulants = bank.divisions.map(() => toggle("Tremulant", false, applySettings));
  bank.divisions.forEach((d, k) => {
    const bar = el("i"), box = el("div", { className: "stops" }, ...stops.filter((_, i) => bank.stops[i].division === k).map((s) => s.button));
    gauges.push(bar);
    $("divisions").append(el("div", { className: "division" },
      el("h2", {}, title(d.id), el("span", { className: "wind", textContent: "wind" }), el("span", { className: "gauge" }, bar)), box, tremulants[k].button));
  });
  couplers = [];
  bank.divisions.forEach((a, from) => bank.divisions.forEach((b, to) => {
    if (from === to || a.id === "pedal" || (b.id !== "pedal" && from < to)) return; // the usual ones: up to a lower manual, or to the pedals
    const t = toggle(`${title(a.id)} to ${title(b.id)}`, bank.couplers.some(([x, y]) => x === to && y === from), (on) => send(["setCoupler", to, from, on]));
    couplers.push([to, from, t]);
    $("couplers").append(t.button);
  }));
  const order = bank.divisions.map((_, d) => d).filter((d) => bank.divisions[d].id !== "pedal").reverse();
  order.push(...bank.divisions.map((_, d) => d).filter((d) => bank.divisions[d].id === "pedal"));
  const low = Math.min(...bank.divisions.map((d) => d.low)), high = Math.max(...bank.divisions.map((d) => d.high));
  const names = [];
  for (const d of order) {
    const { id } = bank.divisions[d], name = el("button", { textContent: title(id), title: "Play it from the computer keyboard" });
    names[d] = name;
    name.addEventListener("click", () => { manual = d; names.forEach((n, i) => n.setAttribute("aria-pressed", i === d)); });
    $("keyboards").append(el("div", { className: `manual ${id}` }, name, keyboard(d, low, high)));
  }
  names[0].click();
}

const isBlack = (n) => [1, 3, 6, 8, 10].includes(n % 12);
const whites = (n) => Math.floor(n / 12) * 7 + [0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6][n % 12]; // white keys below
function keyboard(d, low, high) {
  const box = el("div", { className: "keys" }), first = whites(low), count = whites(high) - first + 1, range = bank.divisions[d];
  keys[d] = [];
  for (let n = range.low; n <= range.high; n += 1) {
    const k = el("i"), w = 100 / count, x = (whites(n) - first) * w;
    k.dataset.note = n;
    k.style.left = `${isBlack(n) ? x - 0.3 * w : x}%`;
    k.style.width = `${isBlack(n) ? 0.6 * w : w}%`;
    if (isBlack(n)) k.className = "black";
    keys[d][n] = k;
    box.append(k);
  }
  const pointers = new Map();
  const move = (e) => {
    const hit = document.elementFromPoint(e.clientX, e.clientY), n = hit?.parentElement === box ? Number(hit.dataset.note) : null, was = pointers.get(e.pointerId);
    if (n === was) return;
    if (was !== null && was !== undefined) send(["noteOff", d, was]);
    if (n !== null) send(["noteOn", d, n]);
    pointers.set(e.pointerId, n);
  };
  const up = (e) => { const n = pointers.get(e.pointerId); if (n !== null && n !== undefined) send(["noteOff", d, n]); pointers.delete(e.pointerId); };
  box.addEventListener("pointerdown", async (e) => { e.preventDefault(); if (!node) { await start(); return; } box.setPointerCapture(e.pointerId); pointers.set(e.pointerId, null); move(e); });
  box.addEventListener("pointermove", (e) => { if (pointers.has(e.pointerId)) move(e); });
  box.addEventListener("pointerup", up);
  box.addEventListener("pointercancel", up);
  return box;
}

// ---- Sound
async function program(name) {
  compiled[name] ??= Promise.all([fetch(`wasm/${name}.wasm`).then((r) => r.arrayBuffer()).then((b) => WebAssembly.compile(b)), fetch(`wasm/${name}.json`).then((r) => r.json())])
    .then(([module, json]) => ({ module, json }));
  return compiled[name];
}

// How many flue pipes this machine can sound next to a church: time of one pipe, once compiled, over some 60 ms.
function measure(flue) {
  const dsp = new FaustWasmDsp(flue, SAMPLE_RATE, 128);
  for (const [key] of dsp.controls) if (key.endsWith("gate")) dsp.set(key, 1);
  dsp.input(0).fill(1);
  const run = (ms) => { let n = 0; const t = performance.now(); do { for (let i = 0; i < 20; i += 1) dsp.compute(128); n += 20; } while (performance.now() - t < ms); return (performance.now() - t) / n; };
  run(40);
  const share = Math.min(run(12), run(12), run(12)) / ((128 / SAMPLE_RATE) * 1000);
  return Math.round(Math.min(110, Math.max(12, 0.5 / share))); // half of the audio thread
}

async function start() {
  if (!context) {
    context = new AudioContext({ sampleRate: SAMPLE_RATE, latencyHint: "interactive" });
    context.onstatechange = status;
    await context.audioWorklet.addModule("organ-processor.js");
  }
  await context.resume();
  if (!node) await connect();
  status();
}

async function connect() {
  const turn = (loading += 1), index = Number($("organ").value), instrument = bank;
  $("status").textContent = "Loading the instrument…";
  const [flue, reed, wind, church] = await Promise.all(["flue", "reed", "wind", `church_${String(index + 1).padStart(2, "0")}`].map(program));
  if (turn !== loading || instrument !== bank) return;
  capacity ??= measure(flue);
  const next = new AudioWorkletNode(context, "vibeorgan", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { compiled: { flue, reed, wind, church }, bank, capacity } });
  next.onprocessorerror = () => { $("status").textContent = "The audio engine stopped: reload the page"; };
  next.port.onmessage = ({ data }) => { if (next === node) telemetry(data); };
  node = next;
  send(...stops.map((s, i) => ["setStop", i, s.on]), ...couplers.map(([keysOf, from, t]) => ["setCoupler", keysOf, from, t.on]));
  applySettings();
  next.connect(context.destination);
}

let pipes = 0;
function status() {
  const on = context?.state === "running" && node;
  $("audio").textContent = on ? "Audio on" : "Start audio";
  $("audio").classList.toggle("lit", !on);
  $("status").textContent = on ? `${pipes} pipes (up to ${capacity} on this machine)` : "Audio is off";
}
function telemetry(t) {
  if (t.pipes !== pipes) { pipes = t.pipes; status(); }
  if (demo !== t.demo) { demo = t.demo; $("demo").setAttribute("aria-pressed", demo); }
  t.pressure.forEach((p, d) => { if (gauges[d]) gauges[d].style.transform = `scaleX(${Math.min(1, p / 1.5)})`; });
  t.down.forEach((down, d) => keys[d].forEach((k, n) => k.classList.toggle("down", down.includes(n))));
}

async function choose(index) {
  const turn = (loading += 1);
  const next = await fetch(`../banks/${ORGANS[index][0]}.json`).then((r) => r.json());
  if (turn !== loading) return;
  if (node) { send(["stop"]); node.disconnect(); node = null; }
  bank = next;
  midiKeys.clear();
  sliders.wet(Math.round(bank.wetDb * 10) / 10);
  sliders.width(bank.stereoWidth);
  draw();
  if (context) { await connect(); status(); }
}

// ---- Controls
$("organ").append(...ORGANS.map(([, name], i) => el("option", { value: i, textContent: `${String(i + 1).padStart(2, "0")}  ${name}` })));
$("organ").addEventListener("change", () => choose(Number($("organ").value)));
$("audio").addEventListener("click", () => (context?.state === "running" ? context.suspend() : start()));
const registrations = {
  default: (s) => s.enabled, tutti: () => true, cancel: () => false,
  principals: (s) => /(^| )(16|8|4)$/.test(s.name),
};
for (const b of document.querySelectorAll("[data-registration]")) b.addEventListener("click", () => {
  bank.stops.forEach((s, i) => stops[i].set(registrations[b.dataset.registration](s)));
  send(...stops.map((s, i) => ["setStop", i, s.on]));
});
$("demo").addEventListener("click", async () => {
  if (demo) { send(["demo", null]); return; }
  const score = await fetch("../music/toccata.json").then((r) => r.json());
  await start();
  const pedal = Math.max(0, bank.divisions.findIndex((d) => d.id === "pedal"));
  send(["demo", score.map(([t, d, division, key]) => [t, d, division === "pedal" ? pedal : 0, key])]);
});
const panic = () => { held.clear(); midiKeys.clear(); send(["demo", null], ["allOff"]); };
$("panic").addEventListener("click", panic);

// By position, so that AZERTY and QWERTY play the same keys
const CODES = ["KeyA", "KeyW", "KeyS", "KeyE", "KeyD", "KeyF", "KeyT", "KeyG", "KeyY", "KeyH", "KeyU", "KeyJ", "KeyK", "KeyO", "KeyL", "KeyP", "Semicolon"];
const held = new Map();
let octave = 5;
addEventListener("keydown", (e) => {
  if (e.metaKey || e.ctrlKey || e.altKey || e.repeat || e.target.matches?.("select, input")) return;
  if (e.code === "Escape") panic();
  if (e.code === "Digit1" || e.code === "Digit2") octave = Math.min(7, Math.max(3, octave + (e.code === "Digit2" ? 1 : -1)));
  const k = CODES.indexOf(e.code);
  if (k < 0 || held.has(e.code)) return;
  const note = 12 * octave + k - (bank.divisions[manual].id === "pedal" ? 24 : 0);
  held.set(e.code, [manual, note]);
  send(["noteOn", manual, note]);
});
addEventListener("keyup", (e) => { const n = held.get(e.code); if (n) { held.delete(e.code); send(["noteOff", ...n]); } });
addEventListener("blur", () => { held.forEach((n) => send(["noteOff", ...n])); held.clear(); });

// MIDI: channel 1 plays the manual marked by the dot, as the computer keyboard does; the others their division.
const midiKeys = new Map(); // the division that each key pressed plays, for its release
let access = null;
$("midi").addEventListener("click", async () => {
  if (!navigator.requestMIDIAccess) { $("status").textContent = "This browser has no MIDI input: use Chrome, Edge or Firefox"; return; }
  try {
    access ??= await navigator.requestMIDIAccess();
  } catch (e) { $("status").textContent = `MIDI refused by the browser: ${e.message}`; return; }
  await start();
  access.onstatechange = listen;
  listen();
});
function listen() {
  const inputs = [...access.inputs.values()].filter((input) => input.state === "connected");
  for (const input of inputs) input.onmidimessage = midi;
  $("midi").textContent = `MIDI: ${inputs.length || "no"} input${inputs.length > 1 ? "s" : ""}`;
  $("midi").title = inputs.map((input) => input.name).join(", ") || "Plug in a MIDI keyboard: it will be found";
  $("midi").setAttribute("aria-pressed", inputs.length > 0);
  if (midiKeys.size) { midiKeys.clear(); send(["allOff"]); } // a keyboard unplugged releases nothing
}
function midi({ data: [state, a, b] }) {
  const channel = state & 15, kind = state & 0xf0, key = channel * 128 + a;
  const d = channel > 0 && channel < bank.divisions.length ? channel : manual;
  const release = () => { if (midiKeys.has(key)) send(["noteOff", midiKeys.get(key), a]); midiKeys.delete(key); };
  if (kind === 0x90 && b) { release(); midiKeys.set(key, d); send(["noteOn", d, a]); }
  else if (kind === 0x80 || kind === 0x90) release();
  else if (kind === 0xb0 && a === 11) send(["setExpression", d, b / 127]);
  else if (kind === 0xb0 && (a === 120 || a === 123)) { midiKeys.clear(); send(["allOff"]); }
}

$("organ").value = 4;
await choose(4);
