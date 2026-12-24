#!/usr/bin/env python3
"""The opening of the Toccata in D minor BWV 565 (J. S. Bach, public domain) for the Demo button of the plugin and of
the page: music/toccata.json, a list of [start (s), duration (s), division, MIDI key]."""
import json
import pathlib

events = []


def note(t, d, key, division="great"):
    events.append([round(t, 3), round(d, 3), division, key])


def phrase(t, a, run):
    """Mordent on the dominant, held; then the run down to the tonic. `a`: key of the upper A, doubled an octave lower."""
    names = {"A": 0, "G": -2, "F": -4, "E": -5, "D": -7, "C#": -8}
    for low in (0, -12):
        note(t, .09, a + low); note(t + .09, .09, a - 2 + low); note(t + .18, 1.15, a + low)
        x = t + 1.75
        for i, (name, d) in enumerate(run):
            note(x, d * .97, a + names[name] + low)
            x += d
    return x


fast = [("G", .11), ("F", .11), ("E", .11), ("D", .13), ("C#", .42), ("D", 1.1)]
slow = [("E", .3), ("F", .3), ("C#", .42), ("D", 1.1)]
t = phrase(.2, 81, fast) + .55
t = phrase(t, 69, slow) + .55
t = phrase(t, 57, fast) + .5
# The diminished seventh piled up over the pedal D, resolved on D major
end = t + 5.4
note(t, end + 3.4 - t, 38, "pedal")
for i, key in enumerate((49, 52, 55, 58, 61, 64)):
    start = t + .45 + .33 * i
    note(start, end - start, key)
for key in (50, 57, 62):
    note(end, 3.4, key)
note(end, .7, 67); note(end + .7, 2.7, 66)
events.sort()
path = pathlib.Path(__file__).resolve().parent.parent / "music/toccata.json"
path.write_text("[\n" + ",\n".join(map(json.dumps, events)) + "\n]\n")
