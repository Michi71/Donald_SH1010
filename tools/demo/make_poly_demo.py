#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
"""A piece of about three minutes played by the sequencer in poly mode.

Every part but the wind is a sequence of 64 steps (four bars of sixteenths)
running in its own instance of the plugin, in time with the "host": held
chords that slide into each other, plucked chords, single notes and pairs
that ring out under the next, and a bass line. The MIDI file only starts and
stops the sequencers (a learned controller on the PLAY switch) and plays a
melody on the keys over the running bell sequence.

Writes the score and the list of tracks into clips/work/poly, has the hidden
test `Builds/Tests "[.song]"` render one stem per track, then sets levels,
sums and encodes: clips/Donald_SH1010_Poly_Sequencer_Demo.mp3. Run from the
repository's root:

    python3 tools/demo/make_poly_demo.py

Needs numpy, scipy and ffmpeg. `clips/` is ignored by git.
"""
import os
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / "clips" / "work" / "poly"
OUT = ROOT / "clips" / "Donald_SH1010_Poly_Sequencer_Demo.mp3"
BPM, PPQ = 100.0, 480
BAR = 4 * PPQ
BLOCKS = 18  # of four bars each
RATE = 48000
EARLY = 30  # ticks before the bar line a sequencer is started or stopped at: the clock's next step is the bar's first
PLAY = 20  # the controller the PLAY switch learns

# Two rounds of four bars. A chord is its lowest note and the three that sound with it.
ROUND_A = [(50, 53, 60, 64), (46, 53, 57, 62), (53, 57, 60, 64), (48, 55, 62, 64)]  # Dm9, Bbmaj7, Fmaj7, Cadd9
ROUND_B = [(55, 58, 62, 65), (50, 57, 60, 65), (46, 53, 57, 62), (45, 52, 55, 62)]  # Gm7, Dm7, Bbmaj7, A7sus4 ...
A7 = (45, 52, 55, 61)  # ... which resolves in the second half of its bar
BASS = {"a": [62, 58, 65, 60], "b": [67, 62, 58, 57]}  # the bass patch sounds an octave under its key, its sub oscillator two


def step(note=60, chord=(), velocity=100, rest=False, tie=False, slide=False, gate=0, ratchet=1, chance=100):
    """One step as the state holds it: flags, note, velocity, gate, ratchet, chance and the chord, two hex digits each."""
    more = list(chord) + [0] * (3 - len(chord))
    return "".join(f"{v:02x}" for v in [rest | tie << 1 | slide << 2, note, velocity, gate, ratchet, chance] + more)


REST = step(rest=True)


def chords_of(which, bar, half):
    return A7 if which == "b" and bar == 3 and half == 1 else (ROUND_A if which == "a" else ROUND_B)[bar]


def pad(which):
    """Every chord held for its bar; the next one is slid into, so its voices glide."""
    steps = []
    for bar in range(4):
        for i in range(16):
            low, *rest = chords_of(which, bar, i // 8)
            steps.append(step(low, rest, 96, slide=bar > 0 or i > 0))
    return "Y" + "".join(steps)


def plucks(which):
    """The chords an octave up, three and three and two and a pickup."""
    steps = []
    hits = {0: 104, 3: 84, 6: 96, 10: 88, 13: 78}
    for bar in range(4):
        for i in range(16):
            low, *rest = chords_of(which, bar, i // 8)
            steps.append(step(low + 12, [n + 12 for n in rest], hits[i]) if i in hits else REST)
    return "Y" + "".join(steps)


def bells(which):
    """Eighth notes up and down the chord, a pair on the seventh; a few left to chance. The patch sounds an octave over its keys."""
    steps = []
    for bar in range(4):
        for i in range(16):
            t = list(chords_of(which, bar, i // 8))
            line = [(t[0] + 12, ()), (t[2], ()), (t[3], ()), (t[1] + 12, ()), (t[3], ()), (t[2], ()), (t[1] + 12, (t[3] + 12,)), (t[2], ())]
            note, pair = line[i // 2]
            if i % 2 == 1:
                steps.append(REST)
            else:
                steps.append(step(note, pair, 92 if i % 4 == 0 else 74, chance=75 if i in (6, 14) else 100))
    return "Y" + "".join(steps)


def bass(which):
    """One voice: the root, its octave slid into, the fifth as a pickup."""
    steps = []
    for bar in range(4):
        root = BASS[which][bar]
        line = {0: step(root, velocity=110, gate=80), 3: step(root, velocity=88), 6: step(root, velocity=96), 7: step(root + 12, velocity=96, slide=True),
                10: step(root, velocity=100), 13: step(root + 7, velocity=84), 14: step(root, velocity=90)}
        steps += [line.get(i, REST) for i in range(16)]
    return "X" + "".join(steps)


HOST = {"clockSource": 1, "clockDivision": 3}  # in time with the host, sixteenths
# (stem, patch, level in dB against the pad, balance, parameters, steps, the blocks of four bars it plays in)
PARTS = [
    ("pad_a", "Slide Brass", 0.0, 0.0, {"reverbDecay": 0.7, "reverbMix": 0.3}, pad("a"), [0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 14, 15, 16, 17]),
    ("pad_b", "Slide Brass", 0.0, 0.0, {"reverbDecay": 0.7, "reverbMix": 0.3}, pad("b"), [6, 7, 12, 13]),
    ("plucks_a", "Chord Stream", -4.0, -0.25, {}, plucks("a"), [2, 3, 4, 5, 10, 11, 14, 15, 16]),
    ("plucks_b", "Chord Stream", -4.0, -0.25, {}, plucks("b"), [6, 7, 12, 13]),
    ("bells_a", "Broken Glass", -5.0, 0.25, {}, bells("a"), [1, 2, 3, 4, 5, 8, 9, 10, 11, 14, 15, 16]),
    ("bells_b", "Broken Glass", -5.0, 0.25, {}, bells("b"), [6, 7, 12, 13]),
    ("bass_a", "Round Bass", -2.0, 0.0, {}, bass("a"), [2, 3, 4, 5, 9, 10, 11, 14, 15]),
    ("bass_b", "Round Bass", -2.0, 0.0, {}, bass("b"), [6, 7, 12, 13]),
]
WIND = ("wind", "Wind", -15.0, 0.0, {"envA": 0.7, "envR": 0.8, "reverbMix": 0.5})

# The melody on the keys of the bell instances, over their running sequence: (bar of the round, beat, pitch, beats).
# The pitch is what sounds; the key is an octave under it.
MELODY_A = [(0, 0, 81, 2), (0, 2, 84, 1), (0, 3, 81, 1), (1, 0, 77, 3), (1, 3, 79, 1), (2, 0, 81, 2), (2, 2, 79, 1), (2, 3, 76, 1), (3, 0, 74, 2), (3, 2, 76, 2)]
MELODY_A2 = [(0, 0, 86, 2), (0, 2, 84, 1), (0, 3, 81, 1), (1, 0, 81, 3), (1, 3, 77, 1), (2, 0, 84, 2), (2, 2, 81, 1), (2, 3, 79, 1), (3, 0, 76, 4)]
MELODY_B = [(0, 0, 82, 2), (0, 2, 86, 2), (1, 0, 81, 3), (1, 3, 77, 1), (2, 0, 74, 2), (2, 2, 77, 2), (3, 0, 76, 2), (3, 2, 85, 2)]
MELODIES = {4: MELODY_A, 5: MELODY_A2, 6: MELODY_B, 7: MELODY_B, 10: MELODY_A2, 11: MELODY_A, 12: MELODY_B, 13: MELODY_B, 14: MELODY_A}


class Score:
    def __init__(self):
        self.events = []  # (tick, order, bytes)

    def note(self, channel, key, start, length, velocity):
        self.events.append((int(start), 1, bytes([0x90 | (channel - 1), key, velocity])))
        self.events.append((int(start + length), 0, bytes([0x80 | (channel - 1), key, 0])))

    def controller(self, channel, number, tick, value):
        self.events.append((int(tick), 2, bytes([0xB0 | (channel - 1), number, value])))

    def write(self, path):
        def varlen(n):
            out = [n & 0x7F]
            while n > 0x7F:
                n >>= 7
                out.append((n & 0x7F) | 0x80)
            return bytes(reversed(out))

        body = b"\x00\xff\x51\x03" + int(60_000_000 / BPM).to_bytes(3, "big")
        last = 0
        for tick, _, data in sorted(self.events, key=lambda e: (e[0], e[1])):
            body += varlen(tick - last) + data
            last = tick
        body += b"\x00\xff\x2f\x00"
        path.write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, PPQ) + b"MTrk" + struct.pack(">I", len(body)) + body)


def at(block, bar=0, beat=0.0):
    """The tick of a beat in a bar of a block. The piece begins a bar after the file, so that the first start has its lead."""
    return (1 + 4 * block + bar) * BAR + beat * PPQ


def compose():
    score = Score()
    for channel, (_, _, _, _, _, _, blocks) in enumerate(PARTS, start=1):
        for block in range(BLOCKS + 1):
            now, before = block in blocks, block - 1 in blocks
            if now != before:
                score.controller(channel, PLAY, at(block) - EARLY, 127 if now else 0)
    for block, melody in MELODIES.items():
        which = "bells_b" if block in PARTS[5][6] else "bells_a"
        channel = 1 + [p[0] for p in PARTS].index(which)
        for bar, beat, key, beats in melody:
            score.note(channel, key - 12, at(block, bar, beat), beats * PPQ - 40, 100)
    for block in (1, 3, 5, 8, 9, 11, 13):  # a swell of wind into the block that follows
        score.note(len(PARTS) + 1, 60, at(block, 2), 2 * BAR, 80)
    return score


def render():
    WORK.mkdir(parents=True, exist_ok=True)
    compose().write(WORK / "score.mid")
    lines = [f"tempo {BPM}"]
    for channel, (stem, patch, _, _, sets, steps, _) in enumerate(PARTS, start=1):
        lines.append(f"track {channel} {stem} patch {patch}")
        lines += [f"set {stem} {name} {value}" for name, value in {**HOST, **sets}.items()]
        lines += [f"steps {stem} {steps}", f"learn {stem} {PLAY} seqMode"]
    lines.append(f"track {len(PARTS) + 1} {WIND[0]} patch {WIND[1]}")
    lines += [f"set {WIND[0]} {name} {value}" for name, value in WIND[4].items()]
    (WORK / "tracks.txt").write_text("\n".join(lines) + "\n")
    env = dict(os.environ, SH1010_SONG_MIDI="clips/work/poly/score.mid", SH1010_SONG_TRACKS="clips/work/poly/tracks.txt", SH1010_SONG_DIR="clips/work/poly")
    subprocess.run([str(ROOT / "Builds" / "Tests"), "[.song]"], cwd=ROOT, env=env, check=True)


def mix():
    parts = {}  # the two rounds of a part are one voice of the mix: one level for both
    for stem, _, level, balance, *_ in PARTS + [WIND + (None, None)]:
        rate, audio = wavfile.read(WORK / f"{stem}.wav")
        assert rate == RATE
        name = stem.rsplit("_", 1)[0]
        entry = parts.setdefault(name, [np.zeros_like(audio, dtype=np.float64), level, balance])
        entry[0] += audio
    total = None
    for name, (audio, level, balance) in parts.items():
        # the level of the part where it sounds: the mean square of its louder half-seconds
        frames = audio[: len(audio) // (RATE // 2) * (RATE // 2)].reshape(-1, RATE // 2, 2)
        power = np.sort((frames ** 2).mean(axis=(1, 2)))
        loud = np.sqrt(power[len(power) * 3 // 4:].mean())
        gain = 0.1 / loud * 10 ** (level / 20)
        audio = audio * gain * np.array([min(1.0, 1.0 - balance), min(1.0, 1.0 + balance)])
        print(f"{name:8s} peak {np.abs(audio).max():.3f}  rms where it sounds {loud:.4f}  gain {20 * np.log10(gain):+.1f} dB")
        total = audio if total is None else total + audio
    bar = 240.0 / BPM
    first = int((bar - 0.05) * RATE)  # the lead bar is not part of the piece
    total = total[first: first + int((4 * BLOCKS * bar + 7.0) * RATE)]
    total = signal.sosfilt(signal.butter(2, 25.0, "highpass", fs=RATE, output="sos"), total, axis=0)  # nothing under what is heard
    fade_in, fade_out = int(1.5 * RATE), int(7.0 * RATE)
    total[:fade_in] *= np.linspace(0.0, 1.0, fade_in)[:, None] ** 2
    total[-fade_out:] *= np.linspace(1.0, 0.0, fade_out)[:, None] ** 2
    total *= 0.108 / np.sqrt((total ** 2).mean())  # the level the peaks are rounded off at
    total = np.tanh(total * 1.2) / 1.2
    total *= 0.89 / np.abs(total).max()
    print(f"sum: {len(total) / RATE:.1f} s, peak {np.abs(total).max():.2f}, rms {20 * np.log10(np.sqrt((total ** 2).mean())):.1f} dB")
    wavfile.write(WORK / "mix.wav", RATE, total.astype(np.float32))
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", str(WORK / "mix.wav"), "-codec:a", "libmp3lame", "-b:a", "256k",
                    "-metadata", "title=Donald SH1010 Poly Sequencer Demo", str(OUT)], check=True)
    print(OUT)


if __name__ == "__main__":
    if "--mix-only" not in sys.argv:
        render()
    mix()
