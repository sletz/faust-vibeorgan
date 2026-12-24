# Changes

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
