// The wind of five divisions: tremulants and bellows, one output per division. See `windSupply_ui` in pipeorgan.lib.
declare name "wind";
declare author "Grame, after VibeOrgan by Pemace Electro";
declare license "GPL-3.0-only";

po = library("pipeorgan.lib");

process = po.windSupply_ui(5);
