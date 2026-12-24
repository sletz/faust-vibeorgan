# Agent instructions for faust-vibeorgan

The Faust port of [VibeOrgan](https://github.com/pemaceelectro-cmd/vibeorgan), at the commit of
`reference/UPSTREAM_COMMIT`. `README.md` describes the port, its validation and its known differences.

- `dsp/pipeorgan.lib` is the DSP, a documented library; `dsp/flue.dsp`, `reed.dsp`, `wind.dsp` and
  `church_NN.dsp` are the programs of the two hosts, `dsp/flue_stop.dsp` and `reed_stop.dsp` play alone.
- `plugin/OrganHost.h` and `web/organ-engine.js` are the same host in two languages: change them
  together, then run `make parity`.
- `make help` lists the commands. `banks/`, `dsp/rooms/` and `dsp/stops.lib` are generated from the
  original's instruments (`make banks`, `make stops`) and committed; so is `web/wasm/` (`make web`),
  which GitHub Pages serves from `main`. `generated/`, `build/` and `plugin/resources/` never are.

## Rules

1. **The C++ of VibeOrgan is the reference.** A change of `dsp/` runs `make check`, `make check-robust`,
   `make web` and `make parity`. Bounds are not loosened to pass; a deliberate departure goes into the
   *Known differences* of the README.
2. **48 kHz.** The engine always runs at this rate; the hosts convert. The tables of the churches are in samples.
3. **Voices in double, churches in single** precision. Voices must also hold in single, for the other architectures.
4. **`tests/*-baseline.json`** accept a deviation of faustcheck only with its reason, written by hand.
5. **Speed is measured**, in cycles and against the version before. `make web` passes the wasm through `wasm-opt`,
   which the pipes need. Before adding a state or a
   product to a pipe, read the generated loop: faust-rs shares neither a tick inside two loops nor a sum it flattens.
6. **The Faust libraries first.** A block that exists in them is called, not written again. One written here has its
   reason next to it: a result the libraries do not give, or a cost, measured.
7. The version is that of `scripts/version.py`; `CHANGELOG.md` has a section for it. A tag `vX.Y.Z` makes
   GitHub build and publish the release (`.github/workflows/plugins.yml`).
