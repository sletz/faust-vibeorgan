// Four flue stops of a French Romantic organ, polyphonic, in their church: for the Faust IDE or any architecture with
// voices and an effect (MIDI keys 36 to 89).
declare name "flue_stop";
declare author "Grame, after VibeOrgan by Pemace Electro";
declare license "GPL-3.0-only";
declare options "[midi:on][nvoices:16]";

import("stdfaust.lib");
po = library("pipeorgan.lib");
st = library("stops.lib");

stop = nentry("Stop[style:menu{'Montre 8':0;'Bourdon 8':1;'Flute harmonique 8':2;'Viole de gambe 8':3}]", 0, 0, 3, 1);
freq = hslider("freq[unit:Hz]", 440, 60, 1500, 0.01);
gain = hslider("gain", 0.5, 0, 1, 0.01);
gate = button("gate") > 0;

process = po.stopPipe(po.fluePipe, st.flue(stop), freq, gate, 1) : *(gain);
effect = _ <: par(i, 2 * room.zones, *(i == 0)) : po.church_ui(room) with { room = library("rooms/05-french-romantic.lib"); };
