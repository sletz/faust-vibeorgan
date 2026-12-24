// One reed pipe, ready for a host: its controls are the fields of banks/*.json. See `reedPipe_ui` in pipeorgan.lib.
declare name "reed";
declare author "Grame, after VibeOrgan by Pemace Electro";
declare license "GPL-3.0-only";

po = library("pipeorgan.lib");

// input: the wind of its chest (1: nominal); outputs: middle and side
process = po.reedPipe_ui;
