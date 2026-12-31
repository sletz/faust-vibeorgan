# Changes

## 0.6.1

The sound is that of 0.6.0.

- **Audio Unit**: it announces its version to the host. It said 1.0.0 whatever the version. If an older copy stays in another plug-in
  folder, delete it: it announces a higher number.

## 0.6.0

Follows VibeOrgan 0.7.8 (0.7.5 before): the flue pipes start differently, the held notes, the reeds and the churches are
the same or nearly.

- **A natural chiff.** The whistle of the jet wanders with its turbulence, differs from pipe to pipe and from one attack to
  the next; it swells, then fades into the note.
- **Low pipes speak sooner**: the new parameter `jet_growth_slope` makes the jet grow faster under C4.
- **A stronger chiff in the bass**, and the new voicing of the ten organs.
- **A high pipe played again at once**, after its wind had stopped and before its sound had died, started a little late:
  the jet found its place again over some samples, and now does in one, as in the original.
- `make parity` plays each flue pipe twice: all are within -110 dB of the original. A flue pipe takes 3 to 9 % less CPU
  time than before in the plugin.
- **For who writes a voicing** for `fluePipe`: `mouth_tone_periods` becomes `tone_periods`, the length of the whistle in
  periods of the note (1.4 times the former value for the same setting of VibeOrgan), and there are two new fields,
  `tone_phase` and `jet_growth_slope` (0: none).
- The plugin and the web page show their version next to the title.
- **Less CPU** besides. On an Apple M5, in cycles: a whole organ -14 to -17 %, a flue pipe -12 %, a church
  -12 to -22 %, a reed the same. On the web page, in time: a church -8 to -16 %, a flue pipe -3 to -9 %.
  The delay lines of a church had their samples of the moment in the same sets of the first cache of the processor.
- The README gave the Faust engine 0.9 to 1.2 times the CPU time of the original. Counted in cycles, with one thread
  each, it takes 1.3 to 1.5 times that time, and took 1.5 to 1.8 before the change above.

To know before installing: the macOS plugins are signed ad hoc and not notarized. Run
`xattr -dr com.apple.quarantine "Faust VibeOrgan"` on the unpacked folder. Nobody has played the Windows build yet.
The folders to copy the plugins into are under 0.5.0 in `CHANGELOG.md`.

## 0.5.2

The same sound as 0.5.1.

- **`pipeorgan.lib` calls the Faust libraries** where it had filters, delays and interpolations of its own: `fi.tf2`,
  `fi.tf21`, `fi.tf2s_df`, `fi.lowpass`, `fi.highpass`, `fi.allpass_comb`, `si.smooth`, `de.fdelay`,
  `it.lagrangeCoeffs`, `aa.clip`, `ba.if`, `ba.tau2pole`... What stays private has its reason next to it.
- CPU of the plugin: a high flue pipe -8 to -19 %, a reed -7 %, a low flue pipe +5 %, a church +1 %; a whole organ
  from the same to +5 %.
- The programs of the web page go through `wasm-opt`: a flue pipe -13 to -20 %, a reed +7 %, a church +9 to +14 %.

To know before installing: the macOS plugins are signed ad hoc and not notarized. Run
`xattr -dr com.apple.quarantine "Faust VibeOrgan"` on the unpacked folder. Nobody has played the Windows build yet.
The folders to copy the plugins into are under 0.5.0 in `CHANGELOG.md`.

## 0.5.1

- **Less CPU**, for the same sound. On an Apple M5, in cycles: a flue pipe -37 %, a reed pipe -12 %,
  a church -21 to -24 % in the plugin; a whole organ takes 19 to 31 % less time, about that of the original C++.
  On the web page, in time: a flue pipe -25 %, a reed pipe -9 %, the church measured (French Romantic) -22 %.
- The documentation of the library lists its public functions only.

To know before installing: the macOS plugins are signed ad hoc and not notarized. Run
`xattr -dr com.apple.quarantine "Faust VibeOrgan"` on the unpacked folder. Nobody has played the Windows build yet.
The folders to copy the plugins into are under 0.5.0 in `CHANGELOG.md`.

## 0.5.0

The first version: the Faust port of VibeOrgan 0.7.5.

- **`pipeorgan.lib`**, a documented Faust library: flue and reed pipes, bellows
  and tremulant, churches.
- **The ten organs** of VibeOrgan, in their churches.
- **A plugin** made with iPlug2: Audio Unit (macOS), VST3, CLAP and standalone
  application, for macOS (Apple silicon and Intel) and Windows (x86-64).
- **A web page** with the same organs, played with the mouse, the computer keyboard
  or a MIDI keyboard: <https://sletz.github.io/faust-vibeorgan/>

To know before installing:

- macOS: the plugins are signed ad hoc and not notarized. Run
  `xattr -dr com.apple.quarantine "Faust VibeOrgan"` on the unpacked folder, then
  copy the plugins you use into the folders of `~/Library/Audio/Plug-Ins`:
  `Components`, `VST3`, `CLAP`.
- Windows: the plugin is built by GitHub, but nobody has played it yet. Copy the VST3 into `C:\Program Files\Common Files\VST3` and the CLAP into
  `C:\Program Files\Common Files\CLAP`.
