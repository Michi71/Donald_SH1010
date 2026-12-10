#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
"""make_video_midi.py -- the score of the feature video, from one timeline.

Writes three files next to OUT.mid:
  OUT.mid              notes, the mod wheel and the sustain pedal
  OUT.automation.txt   patches, patterns, panel layers and control moves
                       ("seconds id value": the id "patch" takes a factory
                       patch's name, "pattern" a slot, "layer" a number,
                       "gain" the level in dB of what follows; every other
                       id is a parameter)
  OUT.cues.json        captions, the controls to mark, the end card

  make_video_midi.py video/score.mid
"""
from __future__ import annotations

import json
import struct
import sys
from pathlib import Path

FPS = 30
KEYBOARD, SEQUENCER, VOICE, DYNAMICS, MODULATION, FILTER, EFFECTS, VCO2_WAVE, MATRIX = range(9)  # layers of the panel's lower zone
TICKS = 960  # per second: 480 a quarter note at 120 bpm


# The level of each scene in dB, set so that they are about as loud as each other.
GAINS = [1.0, -9.0, -3.5, -9.0, -4.0, -1.0, -11.0]


class Score:
    def __init__(self) -> None:
        self.events: list[tuple[float, int, bytes]] = []  # seconds, order, message
        self.automation: list[tuple[float, str, str]] = []
        self.captions: list[dict] = []
        self.highlights: list[dict] = []

    # ---- MIDI
    def note(self, t: float, dur: float, pitch: int, vel: int = 90) -> None:
        self.events.append((t, 2, bytes([0x90, pitch, vel])))
        self.events.append((t + dur, 0, bytes([0x80, pitch, 0])))

    def chord(self, t: float, dur: float, pitches: list[int], vel: int = 84, strum: float = 0.0) -> None:
        for k, p in enumerate(pitches):
            self.note(t + k * strum, dur - k * strum, p, vel)

    def cc(self, t: float, number: int, value: int) -> None:
        self.events.append((t, 1, bytes([0xB0, number, max(0, min(127, value))])))

    def wheel(self, t0: float, t1: float, v0: int, v1: int) -> None:
        steps = max(1, round((t1 - t0) * 40))
        for k in range(steps + 1):
            self.cc(t0 + (t1 - t0) * k / steps, 1, round(v0 + (v1 - v0) * k / steps))

    # ---- the editor and the parameters
    def set(self, t: float, pid: str, value) -> None:
        self.automation.append((t, pid, value if isinstance(value, str) else f"{value:.4f}"))

    def patch(self, t: float, name: str, layer: int, gain: float = 0.0) -> None:
        self.cc(t, 1, 0)
        self.set(t, "gain", gain)
        self.set(t, "patch", name)
        self.set(t, "layer", layer)

    def ramp(self, t0: float, t1: float, pid: str, v0: float, v1: float) -> None:
        steps = max(1, round((t1 - t0) * FPS))
        for k in range(steps + 1):
            self.set(t0 + (t1 - t0) * k / steps, pid, v0 + (v1 - v0) * k / steps)
        self.highlight(pid, t0 - 0.3, t1 + 0.6)

    def caption(self, t0: float, t1: float, title: str, text: str) -> None:
        self.captions.append({"start": t0 + 0.15, "end": t1 - 0.15, "title": title, "text": text})

    def highlight(self, pid: str, t0: float, t1: float) -> None:
        self.highlights.append({"id": pid, "start": t0, "end": t1})

    def write_smf(self, path: Path) -> None:
        track = bytearray()
        now = 0
        for t, _, msg in sorted(self.events, key=lambda e: (e[0], e[1])):
            tick = round(t * TICKS)
            delta, now = tick - now, tick
            var = [delta & 0x7F]
            while delta > 0x7F:
                delta >>= 7
                var.insert(0, (delta & 0x7F) | 0x80)
            track += bytes(var) + msg
        track += b"\x00\xFF\x2F\x00"
        tempo = b"\x00\xFF\x51\x03" + (500000).to_bytes(3, "big")  # 120 bpm
        body = tempo + bytes(track)
        path.write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, 480) + b"MTrk" + struct.pack(">I", len(body)) + body)


def main(argv: list[str]) -> int:
    out = Path(argv[0] if argv else "score.mid")
    out.parent.mkdir(parents=True, exist_ok=True)
    s = Score()

    # 1. The core: one voice, a resonant filter opened by hand (the editor flies in).
    t = 0.3
    s.patch(t, "Acid Line", KEYBOARD, GAINS[0])
    line = [38, 38, 50, 38, 41, 38, 48, 45, 38, 38, 50, 53, 41, 38, 36, 45]
    for i in range(40):
        p = line[i % 16]
        slide = i % 16 in (2, 6, 10, 11)  # held into the next note: the portamento's AUTO glides
        s.note(t + 0.2 + i * 0.24, 0.3 if slide else 0.16, p, 110 if i % 4 == 0 else 88)
    s.ramp(t + 3.4, t + 7.2, "vcfFreq", 0.25, 0.72)
    s.ramp(t + 7.2, t + 9.6, "vcfFreq", 0.72, 0.3)
    s.caption(3.3, 10.6, "A monosynth of the early eighties, continued",
              "One VCO with sub oscillator and noise, a four-pole filter, one envelope, one LFO")

    # 2. Several voices.
    t = 11.0
    s.patch(t, "Soft Pad", VOICE, GAINS[1])
    for k, notes in enumerate([[38, 50, 57, 60, 65, 69], [34, 46, 53, 58, 62, 65], [41, 53, 57, 60, 65, 69], [36, 48, 55, 60, 64, 67]]):
        s.chord(t + 0.25 + k * 2.4, 2.3, notes, 82)
    s.highlight("assignMode", t + 1.0, t + 5.0)
    s.highlight("polyVoices", t + 5.0, t + 9.0)
    s.caption(t + 0.3, t + 10.0, "Up to eight voices", "Poly, unison with stereo width, chord memory and MPE")

    # 3. The second oscillator, hard synced: its interval is swept.
    t = 21.5
    s.patch(t, "Sync Lead", VCO2_WAVE, GAINS[2])
    line = [62, 65, 69, 67, 65, 62, 60, 62, 69, 72, 74, 72, 69, 67, 65, 62]
    for i, p in enumerate(line):
        s.note(t + 0.25 + i * 0.56, 0.6 if i % 8 != 7 else 0.9, p, 96)
    s.ramp(t + 1.5, t + 5.5, "vco2Interval", 7, 22)
    s.ramp(t + 5.5, t + 9.0, "vco2Interval", 22, 5)
    s.caption(t + 0.3, t + 10.0, "A second oscillator", "Hard sync and a ring modulator, with a waveform and an interval of its own")

    # 4. The wave oscillator: the position in its set is scanned.
    t = 32.0
    s.patch(t, "Wave Sweep Pad", VCO2_WAVE, GAINS[3])
    s.chord(t + 0.25, 4.6, [48, 55, 60, 64, 67], 84)
    s.chord(t + 4.9, 4.6, [45, 52, 57, 60, 64], 84)
    s.ramp(t + 1.5, t + 8.5, "wavePosition", 0.05, 0.95)
    s.caption(t + 0.3, t + 10.0, "A wave oscillator", "Four sets of computed waveforms, scanned by hand or from the modulation matrix")

    # 5. The filter types: a band pass is swept.
    t = 42.5
    s.patch(t, "Band Pass Sweep", FILTER, GAINS[4])
    for k, p in enumerate([38, 41, 36, 43]):
        s.note(t + 0.25 + k * 2.4, 2.3, p, 96)
        s.note(t + 0.25 + k * 2.4 + 1.2, 1.1, p + 12, 80)
    s.ramp(t + 1.5, t + 6.0, "vcfFreq", 0.3, 0.85)
    s.ramp(t + 6.0, t + 9.2, "vcfFreq", 0.85, 0.4)
    s.highlight("filterType", t + 0.8, t + 4.0)
    s.caption(t + 0.3, t + 10.0, "Four filter types", "Band pass, high pass and notch besides the low pass, 12 or 24 dB, filter FM")

    # 6. The sequencer in poly mode: a factory pattern of chords, and keys over it.
    t = 53.0
    s.patch(t, "Chord Stream", SEQUENCER, GAINS[5])
    s.set(t, "pattern", "56")
    s.set(t + 0.3, "seqMode", 2)
    for k, p in enumerate([74, 77, 81, 79, 77, 74]):
        s.note(t + 2.3 + k * 1.0, 0.8, p, 100)
    s.set(t + 9.4, "seqMode", 0)
    s.highlight("graph:steps", t + 1.0, t + 9.4)
    s.caption(t + 0.3, t + 10.0, "The sequencer in poly mode",
              "Up to four notes to a step, each ringing out under the next – and the keys play along")

    # 7. The effects: the reverb comes in.
    t = 63.5
    s.patch(t, "Cathedral", EFFECTS, GAINS[6])
    s.set(t + 0.05, "reverbMix", 0.05)
    for k, notes in enumerate([[38, 50, 57, 62, 65], [34, 46, 53, 58, 62], [41, 53, 57, 60, 65], [36, 48, 55, 60, 64]]):
        s.chord(t + 0.25 + k * 2.3, 2.0, notes, 88)
    s.chord(t + 0.25 + 4 * 2.3, 1.6, [38, 50, 57, 62, 65, 69], 96)
    s.ramp(t + 1.5, t + 7.0, "reverbMix", 0.05, 0.7)
    s.caption(t + 0.3, t + 10.8, "Effects", "Drive, doubling, phaser or flanger, chorus and ensemble, delay and reverb")

    end = t + 11.2
    s.cc(end, 1, 0)
    s.write_smf(out)
    stem = out.with_suffix("")
    with open(f"{stem}.automation.txt", "w") as f:
        f.write("# seconds id value (written by tools/video/make_video_midi.py)\n")
        for sec, pid, value in sorted(s.automation, key=lambda a: a[0]):
            f.write(f"{sec:.4f} {pid} {value}\n")
    cues = {"fps": FPS, "length": end + 3.0, "end_card": end - 0.6,
            "captions": s.captions, "highlights": s.highlights}
    Path(f"{stem}.cues.json").write_text(json.dumps(cues, indent=1) + "\n")
    print(f"wrote {out}, {stem}.automation.txt, {stem}.cues.json: {end + 3.0:.1f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
