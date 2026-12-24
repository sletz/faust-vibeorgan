#!/usr/bin/env python3
"""The two diagrams of the documentation of pipeorgan.lib, docs/images/pipeorgan-{model,library}.svg, in the style of
those of faust-violin."""
import re
from html import escape
from pathlib import Path

DOCS = Path(__file__).resolve().parents[1] / 'docs/images'
STYLE = '''  <style>
    text { fill: #24292f; font-size: 13px }
    .bt { font-size: 16px; font-weight: bold }
    .t { font-size: 14.5px; font-weight: bold }
    .rate { fill: #57606a; font-style: italic }
    .l { fill: #57606a; font-size: 12px }
    .k, .f { font-family: Menlo, Consolas, monospace; font-size: 11.5px }
    .k { fill: #b0440a; font-weight: bold }
    .f { fill: #57606a }
    .b1 { fill: #fdf0e2 } .b2 { fill: #e6eff9 } .b3 { fill: #e9f4e6 } .b4 { fill: #f0ebf7 } .b5 { fill: #f3f1ea }
    .box { fill: #ffffff; stroke: #6e7781; stroke-width: 1.2 }
    .key { stroke: #24292f; stroke-width: 2.2 }
    .s { fill: none; stroke: #24292f; stroke-width: 1.8 }
    .c { fill: none; stroke: #b0440a; stroke-width: 1.6; stroke-dasharray: 5 4 }
  </style>
  <defs>
    <marker id="s" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="9" markerHeight="9" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0 L10 5 L0 10 z" fill="#24292f"/></marker>
    <marker id="c" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="9" markerHeight="9" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0 L10 5 L0 10 z" fill="#b0440a"/></marker>
  </defs>'''


class Drawing:
    def __init__(self, height, title, desc):
        self.out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 {height}" font-family="Helvetica, Arial, sans-serif" '
                    'role="img" aria-labelledby="title desc">', f'  <title id="title">{title}</title>', f'  <desc id="desc">{desc}</desc>', STYLE,
                    f'  <rect width="1000" height="{height}" fill="#ffffff"/>']
        self.head, self.bands = len(self.out), []   # the bands are drawn first, under the arrows

    def text(self, x, y, s, cls, anchor='middle'):
        self.out.append(f'  <text x="{x}" y="{y}" class="{cls}" text-anchor="{anchor}">{escape(s)}</text>')

    def band(self, y, h, n, title, rate=''):
        self.bands.append(f'  <rect x="10" y="{y}" width="980" height="{h}" rx="10" class="b{n}"/>')
        self.text(34, y + 24, title, 'bt', 'start')
        self.text(974, y + 24, rate, 'rate', 'end') if rate else None

    def box(self, x, y, w, h, title, *lines, key=False):
        """A line is plain text, k:parameters or f:names of the library."""
        self.out.append(f'  <rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" class="box{" key" if key else ""}"/>')
        at = y + h / 2 - (len(lines) * 17) / 2 + 5
        self.text(x + w / 2, at, title, 't')
        for i, line in enumerate(lines):
            m = re.match(r'([kf]):(.*)', line)
            self.text(x + w / 2, at + 18 + 17 * i, m[2] if m else line, m[1] if m else 'd')

    def arrow(self, *points, kind='s', head=True):
        d = 'M' + ' L'.join(f'{x} {y}' for x, y in points)
        self.out.append(f'  <path d="{d}" class="{kind}"' + (f' marker-end="url(#{kind})"' if head else '') + '/>')

    def dot(self, x, y, kind='s'):
        self.out.append(f'  <circle cx="{x}" cy="{y}" r="3.2" fill="{"#24292f" if kind == "s" else "#b0440a"}"/>')

    def sign(self, x, y, s):
        self.out.append(f'  <circle cx="{x}" cy="{y}" r="10" class="box"/>')
        self.text(x, y + 5, s, 't')

    def save(self, name):
        (DOCS / name).write_text('\n'.join(self.out[:self.head] + self.bands + self.out[self.head:]) + '\n</svg>\n')


def model():
    d = Drawing(1070, 'The structure of the physical model of pipeorgan.lib',
                'Each division has its wind: a bellows, a trunk and a chest, shaken by a tremulant. The wind blows the pipes. In a flue pipe, the foot '
                'fills, a jet crosses the mouth, splits at the lip and drives the bore, whose flow at the mouth bends the jet. In a reed pipe, the tongue '
                'opens and closes the shallot, and its resonator acts back on it. Both go through a low-pass, the radiation of their bore and their '
                'voicing. The church adds the direct sound, the early reflections and the late field.')
    d.band(10, 150, 1, 'Wind of a division', 'audio rate · windSupply, tremulant')
    d.box(34, 46, 222, 100, 'Bellows', 'a loaded plate, a curtain valve', 'k:pa, capacity, droop', 'k:volume, plate, damping')
    d.box(300, 46, 170, 100, 'Trunk', 'the inertia of the air', 'k:trunkLength', 'k:trunkDiameter')
    d.box(514, 46, 180, 100, 'Chest', 'empties by the pallets', 'k:chestVolume', 'k:load')
    d.box(806, 46, 168, 100, 'Tremulant', 'uneven beats', 'k:rate, depth')
    d.arrow((256, 96), (300, 96), kind='c')
    d.arrow((470, 96), (514, 96), kind='c')
    d.arrow((694, 96), (739, 96), kind='c')
    d.arrow((806, 96), (761, 96), kind='c')
    d.sign(750, 96, '×')
    d.arrow((750, 106), (750, 180), (18, 180), (18, 544), (34, 544), kind='c')
    d.arrow((114, 180), (114, 240), kind='c')
    d.dot(114, 180, 'c')
    d.text(430, 174, 'wind: the pressure under the pipes, 1 when nominal', 'l')

    d.band(196, 240, 2, 'Flue pipe', '4 to 16 steps per sample (flueOversampling) · fluePipe')
    d.box(34, 240, 160, 108, 'Foot', 'fills, then sets', 'the speed of the jet', 'k:pressure', 'k:foot_pressure_rise')
    d.box(234, 240, 166, 108, 'Jet', 'crosses the mouth', 'in a time of its own', 'k:jetRatio, jet_height', 'k:cut_up, jet_growth', key=True)
    d.box(440, 240, 166, 108, 'Lip', 'the jet splits: fastTanh', 'chiff and turbulence', 'k:labium_offset', 'k:noiseAttack', key=True)
    d.box(646, 240, 140, 108, 'Mouth', 'mass of air,', 'losses, radiation', 'k:mouth_width', 'k:mouth_loss')
    d.box(836, 240, 138, 108, 'Bore', 'delay, wall losses', 'k:closed, node_hole', 'k:boreDiameter', 'k:boreTaper')
    d.arrow((194, 294), (234, 294), kind='c')
    d.arrow((400, 294), (440, 294))
    d.arrow((606, 294), (646, 294))
    d.arrow((786, 274), (836, 274))
    d.arrow((836, 314), (786, 314))
    d.arrow((690, 348), (690, 384), (317, 384), (317, 348))
    d.text(503, 402, 'the flow in the mouth bends the jet as it leaves the flue', 'l')
    d.arrow((740, 348), (740, 412), (982, 412), (982, 652), (184, 652), (184, 702))
    d.text(820, 405, 'sound', 'l')

    d.band(452, 184, 3, 'Reed pipe', '4 steps per sample · reedPipe')
    d.box(34, 490, 160, 108, 'Boot', 'the wind comes', 'and goes', 'k:pressure', 'k:windAttack')
    d.box(234, 490, 180, 108, 'Tongue', 'a mass on a hardening', 'spring, in sub-steps', 'k:reedRatio, reedOffset', 'k:reedDamping, aeroGain', key=True)
    d.box(454, 490, 152, 108, 'Shallot', 'puffs of wind through', 'the opening', 'k:reedGap, flowGain', 'k:contactStiffness')
    d.box(646, 490, 160, 108, 'Resonator', 'delay, low-pass', 'k:bore, reflection', 'k:lossRatio', 'k:directMix')
    d.arrow((194, 544), (234, 544), kind='c')
    d.arrow((414, 544), (454, 544))
    d.arrow((606, 544), (646, 544))
    d.arrow((806, 544), (982, 544), head=False)
    d.dot(982, 544)
    d.text(853, 537, 'sound', 'l')
    d.arrow((726, 598), (726, 620), (324, 620), (324, 598))
    d.text(530, 614, 'coupling: the pressure in the resonator pulls the tongue', 'l')

    d.band(666, 150, 4, 'Body and voicing', 'audio rate')
    d.box(34, 702, 160, 100, 'Low-pass', 'order 8, back to', 'the audio rate')
    d.box(234, 702, 190, 100, 'Radiation', 'six modes of the bore', 'k:boreDiameter', 'k:boreTaper')
    d.box(464, 702, 230, 100, 'Voicing', 'harmonics 2 to 8, formant', 'k:harmonic2Gain …', 'k:formant_hz, formant_gain_db')
    d.box(734, 702, 240, 100, 'End of the note', 'the pipe rings, then fades;', 'the second output says', 'whether it still sounds')
    for a, b in ((194, 234), (424, 464), (694, 734)):
        d.arrow((a, 752), (b, 752))
    d.arrow((854, 802), (854, 838), (114, 838), (114, 886), )
    d.arrow((365, 838), (365, 886))
    d.arrow((624, 838), (624, 886))
    d.dot(365, 838)
    d.dot(624, 838)
    d.text(480, 832, 'middle and side of the pipes of each windchest', 'l')

    d.band(850, 178, 5, 'Church', '48 kHz · church, churchParts')
    d.box(34, 886, 180, 104, 'Direct sound', 'from each windchest', 'to two microphones', 'f:r.zone, r.mic')
    d.box(254, 886, 222, 104, 'Early reflections', 'image sources, orders 1 and 2,', 'then scattered', 'f:earlyScatter')
    d.box(516, 886, 222, 104, 'Late field', 'feedback delay networks', 'of 32 lines, decay per octave', 'f:lateField', key=True)
    d.box(806, 886, 168, 104, 'Mix', 'k:wet', 'k:directTrim', 'k:earlyTrim, lateTrim')
    d.arrow((738, 938), (806, 938))
    d.arrow((124, 990), (124, 1012), (890, 1012), (890, 990))
    d.arrow((365, 990), (365, 1012), head=False)
    d.dot(365, 1012)

    y = 1052
    d.text(34, y, 'cut_up', 'k', 'start')
    d.text(84, y, 'parameter, or field of the voicing v', 'd', 'start')
    d.text(330, y, 'lateField', 'f', 'start')
    d.text(402, y, 'name in the library', 'd', 'start')
    d.arrow((560, y - 4), (596, y - 4))
    d.text(604, y, 'sound', 'd', 'start')
    d.arrow((680, y - 4), (716, y - 4), kind='c')
    d.text(724, y, 'wind', 'd', 'start')
    d.save('pipeorgan-model.svg')


def library():
    d = Drawing(690, 'The functions and the files of pipeorgan.lib',
                'flue_stop.dsp and reed_stop.dsp call stopPipe, which tunes a voicing of stops.lib and calls fluePipe or reedPipe. The programs of the plugin '
                'and of the page call fluePipe_ui, reedPipe_ui, windSupply_ui and church_ui, which add controls to fluePipe, reedPipe, windSupply, tremulant '
                'and church. church mixes churchParts, made of earlyScatter and lateField, for a room of dsp/rooms.')
    d.band(10, 98, 1, 'Programs')
    d.box(34, 42, 222, 54, 'Stops to play', 'f:flue_stop.dsp, reed_stop.dsp')
    d.box(296, 42, 678, 54, 'Plugin and web page', 'f:flue.dsp, reed.dsp, wind.dsp, church_01.dsp … church_10.dsp')
    d.band(134, 98, 2, 'Entry points')
    d.box(34, 166, 222, 54, 'stopPipe', 'a key plays a stop')
    d.box(296, 166, 184, 54, 'fluePipe_ui, reedPipe_ui', 'a control per parameter')
    d.box(522, 166, 192, 54, 'windSupply_ui', 'several divisions')
    d.box(748, 166, 218, 54, 'church_ui', 'its controls')
    d.arrow((145, 96), (145, 166))
    for x in (388, 618, 857):
        d.arrow((x, 96), (x, 166))
    d.band(258, 270, 3, 'Model')
    d.box(34, 296, 200, 62, 'fluePipe', 'f:v, f, seed, gate, wind', key=True)
    d.box(274, 296, 200, 62, 'reedPipe', 'f:v, f, seed, gate, wind', key=True)
    d.box(522, 296, 88, 62, 'tremulant', 'f:rate, depth')
    d.box(622, 296, 92, 62, 'windSupply', 'f:…, load')
    d.box(748, 296, 218, 62, 'church', 'f:r, wet, trims', key=True)
    d.box(748, 384, 218, 54, 'churchParts', 'direct, early, late')
    d.box(748, 462, 102, 54, 'earlyScatter')
    d.box(864, 462, 102, 54, 'lateField')
    d.box(34, 462, 200, 54, 'flueOversampling', 'steps per sample')
    d.box(274, 462, 200, 54, 'fastTanh', 'saturation')
    d.arrow((120, 220), (120, 296))
    d.arrow((180, 220), (180, 246), (330, 246), (330, 296))
    d.arrow((420, 220), (420, 296))
    d.arrow((360, 220), (360, 270), (205, 270), (205, 296))
    d.arrow((566, 220), (566, 296))
    d.arrow((668, 220), (668, 296))
    d.arrow((857, 220), (857, 296))
    d.arrow((857, 358), (857, 384))
    d.arrow((799, 438), (799, 462))
    d.arrow((915, 438), (915, 462))
    d.arrow((110, 358), (110, 462))
    d.arrow((180, 358), (180, 410), (340, 410), (340, 462))
    d.arrow((400, 358), (400, 462))
    d.band(554, 98, 4, 'Data')
    d.box(34, 586, 222, 54, 'Seven stops', 'f:stops.lib')
    d.box(296, 586, 184, 54, 'Ten organs', 'f:banks/*.json')
    d.box(748, 586, 218, 54, 'Ten churches', 'f:rooms/*.lib')
    d.arrow((34, 613), (18, 613), (18, 193), (34, 193), kind='c')
    d.arrow((480, 613), (498, 613), (498, 96), kind='c')
    d.arrow((966, 613), (980, 613), (980, 193), (966, 193), kind='c')
    d.arrow((34, 672), (70, 672))
    d.text(78, 676, 'calls', 'd', 'start')
    d.arrow((150, 672), (186, 672), kind='c')
    d.text(194, 676, 'data, given as a parameter or set by the host', 'd', 'start')
    d.save('pipeorgan-library.svg')


model()
library()
