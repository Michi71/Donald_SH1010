#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
"""An ambient piece of about three minutes, every sound of it the plugin.

Writes the score (a MIDI file) and the list of tracks into clips/work, has the
hidden test `Builds/Tests "[.song]"` play each track through its own instance
of the plugin, then sets levels, sums the stems, limits the sum and encodes
it: clips/Donald_SH1010_Ambient_Demo.mp3. Run from the repository's root:

    python3 tools/demo/make_demo.py

Needs numpy, scipy and ffmpeg. `clips/` is ignored by git.
"""
import os
import random
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / "clips" / "work"
OUT = ROOT / "clips" / "Donald_SH1010_Ambient_Demo.mp3"
BPM, PPQ, BARS = 72.0, 480, 54
BAR = 4 * PPQ
RATE = 48000

# D minor, two bars a chord: Dm9, Bbmaj7, Fmaj7, Cadd9. Pad voicing, bass note, the strings' two notes.
# The bass patch sounds two octaves under the key (16' and the sub oscillator): its D4 is the D of 73 Hz.
CHORDS = [
    ((50, 57, 60, 64, 65), 62, (77, 81)),
    ((46, 53, 57, 62, 65), 58, (74, 81)),
    ((53, 57, 60, 64, 67), 65, (72, 79)),
    ((48, 55, 62, 64, 67), 60, (76, 79)),
]


def chord(bar):  # bars count from 1; the progression starts with the pad in bar 3, the last bars stay on the first chord
    return CHORDS[0] if bar >= 51 else CHORDS[((bar - 3) // 2) % 4]


class Score:
    def __init__(self):
        self.events = []  # (tick, order, bytes)

    def note(self, channel, key, start, length, velocity):
        self.events.append((int(start), 1, bytes([0x90 | (channel - 1), key, velocity])))
        self.events.append((int(start + length), 0, bytes([0x80 | (channel - 1), key, 0])))

    def controller(self, channel, number, tick, value):
        self.events.append((int(tick), 2, bytes([0xB0 | (channel - 1), number, max(0, min(127, int(value)))])))

    def write(self, path):
        def varlen(n):
            out = [n & 0x7F]
            while n > 0x7F:
                n >>= 7
                out.append((n & 0x7F) | 0x80)
            return bytes(reversed(out))

        tempo = int(60_000_000 / BPM)
        body = b"\x00\xff\x51\x03" + tempo.to_bytes(3, "big")
        last = 0
        for tick, _, data in sorted(self.events, key=lambda e: (e[0], e[1])):
            body += varlen(tick - last) + data
            last = tick
        body += b"\x00\xff\x2f\x00"
        path.write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, PPQ) + b"MTrk" + struct.pack(">I", len(body)) + body)


def at(bar, beat=0.0):  # the tick of a beat (from 0) in a bar (from 1)
    return (bar - 1) * BAR + beat * PPQ


# (channel, stem, patch, level in dB against the pad, balance -1..1, parameters, learned controllers)
TRACKS = [
    (1, "pad", "Wave Sweep Pad", 0.0, 0.0, {"envA": 0.6, "envR": 0.7, "reverbDecay": 0.75, "reverbMix": 0.4}, {}),
    (2, "strings", "High Pass Strings", -7.0, 0.0, {"envA": 0.6, "envR": 0.7, "reverbDecay": 0.8, "reverbMix": 0.45}, {}),
    (3, "bass", "Sine Sub Bass", -3.0, 0.0, {"envA": 0.3, "envS": 0.8, "envR": 0.5, "vcfFreq": 0.3, "vcfEnv": 0.1}, {}),
    (4, "bells", "Digital Bells", -8.0, 0.3, {"delaySync": 2, "delayFeedback": 0.45, "delayMix": 0.3, "reverbDecay": 0.8, "reverbMix": 0.45}, {}),
    (5, "arp", "Wave Sequence", -10.0, -0.3, {"reverbMix": 0.3, "delayMix": 0.35, "envR": 0.25}, {74: "vcfFreq"}),
    (6, "lead", "Formant Voice", -6.0, 0.1, {"portaTime": 0.35, "envR": 0.5, "delaySync": 1, "delayMix": 0.25, "reverbDecay": 0.7, "reverbMix": 0.4}, {}),
    (7, "wind", "Wind", -14.0, 0.0, {"envA": 0.7, "envR": 0.8, "reverbMix": 0.5}, {}),
    (8, "drone", "Ring Drone", -9.0, 0.0, {"reverbMix": 0.5, "envR": 0.8}, {}),
]


def compose():
    score = Score()
    rng = random.Random(1010)

    # pad: from bar 3 to the end, every chord held for its two bars and a little into the next
    for bar in range(3, 53, 2):
        for key in chord(bar)[0]:
            score.note(1, key, at(bar), 2 * BAR + 120, 80)
    # strings: bars 19 to 48
    for bar in range(19, 49, 2):
        for key in chord(bar)[2]:
            score.note(2, key, at(bar), 2 * BAR - 60, 70)
    # bass: bars 11 to 52, the root for two bars
    for bar in range(11, 53, 2):
        score.note(3, chord(bar)[1], at(bar), 2 * BAR - 240, 90)
    # bells: from bar 17, a few notes of the chord and of D minor pentatonic, high up
    scale = [62, 65, 67, 69, 72]
    for bar in range(17, 54):
        thin = bar >= 45
        for beat in (0, 1, 1.5, 2, 3, 3.5):
            if rng.random() < (0.22 if thin else 0.42):
                tones = [k + 12 for k in chord(bar)[0][2:]] + [k + 12 for k in scale]
                key = rng.choice(tones) + (12 if rng.random() < 0.3 else 0)
                score.note(4, key, at(bar, beat), PPQ // 2, rng.randint(55, 95))
    # arpeggio: bars 27 to 42 in eighths, up and down the chord; controller 74 opens and closes its filter
    for bar in range(27, 43):
        tones = sorted(k + 12 for k in chord(bar)[0])
        line = tones + tones[-2:0:-1]
        for step in range(8):
            score.note(5, line[step % len(line)], at(bar, step * 0.5), PPQ // 4, 62 + 18 * (step % 2 == 0))
    for tick in range(int(at(27)), int(at(43)), 60):
        phase = (tick - at(27)) / (at(43) - at(27))
        score.controller(5, 74, tick, 127 * (0.3 + 0.4 * np.sin(np.pi * phase) ** 2 + 0.05 * np.sin(2 * np.pi * 6 * phase)))
    # lead: two phrases of eight bars from bar 27; (bar offset, beat, key, beats)
    phrase = [(0, 0, 69, 4), (1, 0, 72, 2), (1, 2, 69, 2), (2, 0, 65, 5), (3, 2, 67, 1), (3, 3, 69, 1),
              (4, 0, 69, 4), (5, 0, 67, 2), (5, 2, 64, 2), (6, 0, 62, 7)]
    answer = [(0, 0, 72, 4), (1, 0, 74, 2), (1, 2, 72, 2), (2, 0, 69, 5), (3, 2, 67, 1), (3, 3, 65, 1),
              (4, 0, 67, 4), (5, 0, 64, 2), (5, 2, 67, 2), (6, 0, 67, 7)]
    for first, notes in ((27, phrase), (35, answer)):
        for bar, beat, key, beats in notes:
            score.note(6, key, at(first + bar, beat), beats * PPQ - 30, 84)
    # wind: swells into the sections
    for bar, bars in ((9, 2), (25, 2), (41, 2), (49, 2)):
        score.note(7, 60, at(bar), bars * BAR, 80)
    # drone: under the beginning and the end
    score.note(8, 38, at(1), 8 * BAR, 80)
    score.note(8, 38, at(47), 7 * BAR, 80)
    # the last chord rings to the end of bar 54
    for key in chord(53)[0]:
        score.note(1, key, at(53), 2 * BAR, 72)
    return score


def render():
    WORK.mkdir(parents=True, exist_ok=True)
    compose().write(WORK / "score.mid")
    lines = [f"tempo {BPM}"]
    for channel, stem, patch, _, _, sets, learns in TRACKS:
        lines.append(f"track {channel} {stem} patch {patch}")
        lines += [f"set {stem} {name} {value}" for name, value in sets.items()]
        lines += [f"learn {stem} {controller} {name}" for controller, name in learns.items()]
    (WORK / "tracks.txt").write_text("\n".join(lines) + "\n")
    env = dict(os.environ, SH1010_SONG_MIDI="clips/work/score.mid", SH1010_SONG_TRACKS="clips/work/tracks.txt", SH1010_SONG_DIR="clips/work")
    subprocess.run([str(ROOT / "Builds" / "Tests"), "[.song]"], cwd=ROOT, env=env, check=True)


def mix():
    total = None
    for _, stem, _, level, balance, _, _ in TRACKS:
        rate, audio = wavfile.read(WORK / f"{stem}.wav")
        assert rate == RATE
        audio = audio.astype(np.float64)
        # the level of the stem where it sounds: the mean square of its louder half-seconds
        frames = audio[: len(audio) // (RATE // 2) * (RATE // 2)].reshape(-1, RATE // 2, 2)
        power = np.sort((frames ** 2).mean(axis=(1, 2)))
        loud = np.sqrt(power[len(power) * 3 // 4:].mean())
        gain = 0.1 / loud * 10 ** (level / 20)
        left, right = min(1.0, 1.0 - balance), min(1.0, 1.0 + balance)
        audio = audio * gain * np.array([left, right])
        print(f"{stem:8s} peak {np.abs(audio).max():.3f}  rms where it sounds {loud:.4f}  gain {20 * np.log10(gain):+.1f} dB")
        total = audio if total is None else total + audio
    seconds = BARS * 240.0 / BPM
    total = total[: int((seconds + 8.0) * RATE)]
    fade_in, fade_out = int(3.0 * RATE), int(9.0 * RATE)
    total[:fade_in] *= np.linspace(0.0, 1.0, fade_in)[:, None] ** 2
    total[-fade_out:] *= np.linspace(1.0, 0.0, fade_out)[:, None] ** 2
    total = signal.sosfilt(signal.butter(2, 25.0, "highpass", fs=RATE, output="sos"), total, axis=0)  # nothing under what is heard
    total *= 0.108 / np.sqrt((total ** 2).mean())  # the level the peaks are rounded off at
    total = np.tanh(total * 1.2) / 1.2  # the peaks rounded off
    total *= 0.89 / np.abs(total).max()
    print(f"sum: {len(total) / RATE:.1f} s, peak {np.abs(total).max():.2f}, rms {20 * np.log10(np.sqrt((total ** 2).mean())):.1f} dB")
    wavfile.write(WORK / "mix.wav", RATE, total.astype(np.float32))
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", str(WORK / "mix.wav"), "-codec:a", "libmp3lame", "-b:a", "256k",
                    "-metadata", "title=Donald SH1010 Ambient Demo", str(OUT)], check=True)
    print(OUT)


if __name__ == "__main__":
    if "--mix-only" not in sys.argv:
        render()
    mix()
