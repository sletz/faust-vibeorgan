// The church of the instrument "04 North German Baroque - 1690 - Three manuals": see `church` in pipeorgan.lib.
declare name "church_04";
declare author "Grame, after VibeOrgan by Pemace Electro";
declare license "GPL-3.0-only";

po = library("pipeorgan.lib");

// inputs: middle and side of the pipes of each windchest (C side, C-sharp side of each division), at 48 kHz
process = po.church_ui(library("rooms/04-north-german-baroque.lib"));
