# Faust VibeOrgan

Ten physically modelled pipe organs, each in its church, as a Faust library, a plugin and a web page.
No sample is played: every pipe that sounds is computed, from the wind in its foot to its place in the nave.

This is the Faust port of [VibeOrgan](https://github.com/pemaceelectro-cmd/vibeorgan) 0.7.8 by Pemace
Electro (C++ and Python, GPL-3.0). The synthesis and the churches are Faust; the original's equations are
followed sample for sample.

**[Play it in the browser](https://sletz.github.io/faust-vibeorgan/)** ·
**[Download the plugin](https://github.com/sletz/faust-vibeorgan/releases/latest)** ·
**[Documentation of the library, with its diagrams](docs/pipeorgan.md)**

![The console of the plugin: the French Romantic organ playing its demo](docs/images/plugin.jpg)

*The plugin (iPlug2), playing the diminished seventh of the Toccata in D minor on the French Romantic organ.*

![The web page: the North German Baroque organ, with four divisions](docs/images/web.jpg)

*The web page: the same programs compiled to WebAssembly.*

## What is in it

| | |
| --- | --- |
| [`dsp/pipeorgan.lib`](dsp/pipeorgan.lib) | the library, prefix `po`: flue pipe, reed pipe, bellows and wind trunk, tremulant, church |
| [`dsp/stops.lib`](dsp/stops.lib) | seven stops of the French Romantic organ, key by key, to play without a host |
| `dsp/flue_stop.dsp`, `dsp/reed_stop.dsp` | two polyphonic instruments made of the two libraries |
| `dsp/flue.dsp`, `reed.dsp`, `wind.dsp`, `church_01.dsp` … `church_10.dsp` | the programs that the plugin and the page host |
| `dsp/rooms/` | the ten churches: geometry, microphones, windchests, tables of the late field |
| `banks/` | the ten organs: stops, ranks, and the voicing of every pipe |
| [`plugin/`](plugin) | the iPlug2 plugin: standalone, VST3, CLAP, Audio Unit |
| [`web/`](web) | the page and its AudioWorklet |

A flue pipe is a foot that fills with wind, a jet that crosses the mouth in a time set by its speed and splits
at the lip, and a bore that bends the jet in return; the loop runs 4 to 16 times per sample. A reed pipe is a
tongue that beats against its shallot and feeds a resonator. The bellows of each division sag and swing with
the area of the pallets held open. A church is the direct sound of each windchest at two microphones, the image
sources up to the second order, and feedback delay networks of 32 lines.

## The library

```faust
import("stdfaust.lib");
po = library("pipeorgan.lib");
st = library("stops.lib");

freq = hslider("freq[unit:Hz]", 440, 60, 1500, 0.01);
gate = button("gate") > 0;

// the Montre 8 of the French Romantic organ
process = po.stopPipe(po.fluePipe, st.flue(0), freq, gate, 1) * hslider("gain", 0.5, 0, 1, 0.01);
```

The pipes need [faust-rs](https://github.com/grame-cncm/faust-rs): their loops run in `ondemand`, at a multiple of
the sample rate. The wind and the churches also compile with the C++ `faust`. Every function is documented in
[docs/pipeorgan.md](docs/pipeorgan.md); `make check-lib` compiles and runs what the documentation shows.

## The plugin

Install it from the [releases](https://github.com/sletz/faust-vibeorgan/releases), for macOS (Apple silicon and
Intel) and Windows. The binaries are **not notarized** by Apple: on macOS, run this on the unpacked folder first.

```sh
xattr -dr com.apple.quarantine "Faust VibeOrgan"
```

Then copy the plugins you use into the folders of `~/Library/Audio/Plug-Ins` (`Components`, `VST3`, `CLAP`), or
open the application.

- **MIDI**: channel 1 plays the first division, channel 2 the second, and so on; other channels play the first.
  Controller 11 is the swell box of the division.
- **Console**: click the drawstops, the couplers, the tremulants and the keys; *Default*, *8' + 4'*, *Tutti* and
  *Cancel* are ready registrations; *Demo* plays the opening of BWV 565 on the stops drawn.
- **Knobs**: volume, wet/dry ratio of the church, trims of its three parts, stereo width, tremulant, pitch, and
  eleven temperaments. The stops and the couplers are saved with the session.

To build it, with `faust-rs`, the headers of `faust`, CMake and a C++20 compiler:

```sh
make iplug2     # iPlug2 and the VST3 and CLAP SDKs, at pinned versions, in build/iPlug2
make plugin     # build/plugin/out/FaustVibeOrgan.{app,vst3,clap,component}; installs nothing
```

[The workflow](.github/workflows/plugins.yml) builds the same on GitHub, runs Steinberg's validator and `auval` on
the macOS plugins, and publishes a release for each tag `vX.Y.Z`.

## The web page

`make web-serve` serves it on <http://127.0.0.1:8090/web/>; the compiled programs are in the repository. It plays
from the mouse, a touch screen, the computer keyboard, or a MIDI keyboard once *MIDI* is clicked (Chrome, Edge,
Firefox): channel 1 plays the manual marked by the dot, the next ones their division, controller 11 the swell box.

When it starts, it measures how many pipes the machine can sound (110, the most it takes, on an Apple M5 at rest) and keeps
to it: beyond, the pipes released first are cut, and if none is, a new pipe stays silent. A tutti on a large chord needs the plugin, which has 512 voices and
spreads them over several cores.

## Checked against the original

`make parity` compiles VibeOrgan from its own sources, gives both engines the same instrument, the same notes and
the same random seeds, and subtracts the two sounds.

| Organ | Worst pipe | Church | Whole organ | Page against plugin |
| --- | ---: | ---: | ---: | ---: |
| Central German Baroque, 1740 | -111 dB | -73 dB | -58 dB | -76 dB |
| French Symphonic, 1880 | -65 dB | -72 dB | -54 dB | -73 dB |
| French Classical, 1750 | -126 dB | -72 dB | -59 dB | -74 dB |
| North German Baroque, 1690 | -122 dB | -70 dB | -50 dB | -74 dB |
| French Romantic, 1850 | -118 dB | -73 dB | -57 dB | -74 dB |
| German Romantic, 1890 | -115 dB | -72 dB | -59 dB | -72 dB |
| Italian Renaissance, 1600 | -122 dB | -72 dB | -51 dB | -73 dB |
| Iberian Baroque, 1750 | -125 dB | -73 dB | -46 dB | -73 dB |
| English Romantic, 1900 | -112 dB | -72 dB | -53 dB | -75 dB |
| French Neoclassical, 1960 | -117 dB | -72 dB | -52 dB | -71 dB |

Each figure is the level of the difference, against that of the original. The pipes are compared one by one, on every
rank and one note per octave, in double precision; the wind differs by less than 2e-12 of its pressure. One pipe
stands out, a reed of the French Symphonic Clairon 4 at −65 dB; all the others are at −110 dB or below. The whole organ plays a chord on every division with a tremulant, through its bellows and its church, whose
networks run in single precision and move slowly.

The Faust engine takes more CPU time than the original: on an Apple M5, with the flags of the plugin and one thread each,
1.3 to 1.5 times the cycles of the C++ on the ten organs (chords of 11 to 26 pipes). In detail, 1.6 times for a low flue
pipe, 1.3 for a high one, 1.2 for a reed and 1.1 for a church, on average. `make parity` prints other ratios: it compiles
for equal sounds, not for speed.

`make check-robust` runs [faustcheck](https://github.com/grame-cncm/faustcheck) on the pipes and the wind: controls
at their bounds and jumping between them, second `init`, two minutes at 192 kHz, other sample rates, single against
double precision. The deviations accepted are in `tests/*-baseline.json`, each with its reason.

## Known differences with the original

- **Tuning** (pitch, temperament) is applied to the pipe itself when a note starts, by its length. VibeOrgan
  resamples the sound of its pipes, and also only for those that have fallen silent.
- **A note repeated at once** on a high pipe, after its wind has stopped and before its sound has died: the jet finds its
  place again over some samples, at most 15 per step of the loop, and in one step in the original. The new note then
  starts a little later, with another phase.
- **The churches** run in single precision, as the original's, but add the reflections in another order: hence the
  figures above.
- **Notes** start on blocks of 64 samples (128 on the page), at 48 kHz; the hosts convert to the rate of the session.
- **Not ported**: the editors of VibeOrgan (Studio, VPO), its document format, which `tools/gen_banks.cpp` converts,
  and the older pipe model it keeps for old documents.
- The console is new.

## License

GPL-3.0-only, as the original: see [LICENSE](LICENSE), and [NOTICE](NOTICE) for who wrote what. The organs, their
voicing and their churches are the work of Pemace Electro.
