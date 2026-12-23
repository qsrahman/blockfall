#!/usr/bin/env python3
"""Generate Blockfall's original looping background track.

Usage: python3 packaging/music/make_track.py [output.wav]

Pure standard-library chiptune renderer: 24 bars at 150 BPM (38.4 s), 44.1 kHz
mono 16-bit WAV. The composition and synthesis are original to Blockfall, so
the generated file is an original project asset (redistributable with the
project). Regenerate only when the music changes; the WAV is committed.
"""

import math
import struct
import sys
import wave
from array import array
from pathlib import Path

SAMPLE_RATE = 44100
BPM = 150
BEAT_SECONDS = 60.0 / BPM
STEP_SECONDS = BEAT_SECONDS / 4.0  # one 16th note
BARS = 24
STEPS_PER_BAR = 16
TOTAL_STEPS = BARS * STEPS_PER_BAR
TOTAL_SAMPLES = int(round(TOTAL_STEPS * STEP_SECONDS * SAMPLE_RATE))

# Chord progression: A (Am F C G x2), B (F G Am Am F G E E), A' (Am F C G Am F G Am).
CHORDS = {
    "Am": {"bass": 45, "arp": (57, 60, 64, 69)},
    "F": {"bass": 41, "arp": (53, 57, 60, 65)},
    "C": {"bass": 48, "arp": (55, 60, 64, 67)},
    "G": {"bass": 43, "arp": (55, 59, 62, 67)},
    "E": {"bass": 40, "arp": (52, 56, 59, 64)},
}
PROGRESSION = (
    "Am F C G Am F C G "
    "F G Am Am F G E E "
    "Am F C G Am F G Am"
).split()
assert len(PROGRESSION) == BARS

# Lead melody: per bar, (start beat, duration beats, MIDI note).
def n(beat, length, midi):
    return (beat, length, midi)

LEAD = [
    # A phrase
    [n(0, .5, 76), n(.5, .5, 81), n(1, .5, 79), n(1.5, .5, 76), n(2, .5, 72), n(2.5, .5, 74), n(3, 1, 76)],
    [n(0, .5, 77), n(.5, .5, 81), n(1, .5, 79), n(1.5, .5, 77), n(2, .5, 76), n(2.5, .5, 72), n(3, 1, 74)],
    [n(0, .5, 76), n(.5, .5, 79), n(1, .5, 84), n(1.5, .5, 83), n(2, .5, 79), n(2.5, .5, 76), n(3, 1, 79)],
    [n(0, .5, 74), n(.5, .5, 79), n(1, .5, 71), n(1.5, .5, 74), n(2, .5, 79), n(2.5, .5, 76), n(3, 1, 74)],
    [n(0, .5, 76), n(.5, .5, 81), n(1, .5, 79), n(1.5, .5, 76), n(2, .5, 72), n(2.5, .5, 74), n(3, 1, 76)],
    [n(0, .5, 77), n(.5, .5, 81), n(1, .5, 79), n(1.5, .5, 77), n(2, .5, 76), n(2.5, .5, 77), n(3, 1, 81)],
    [n(0, .5, 79), n(.5, .5, 74), n(1, .5, 71), n(1.5, .5, 74), n(2, .5, 79), n(2.5, .5, 83), n(3, 1, 81)],
    [n(0, .5, 79), n(.5, .5, 76), n(1, .5, 74), n(1.5, .5, 71), n(2, .5, 74), n(2.5, .5, 79), n(3, 1, 74)],
    # B phrase (contrasting, higher)
    [n(0, 1, 81), n(1, .5, 79), n(1.5, .5, 77), n(2, .5, 72), n(2.5, .5, 77), n(3, 1, 81)],
    [n(0, 1, 83), n(1, .5, 81), n(1.5, .5, 79), n(2, .5, 74), n(2.5, .5, 79), n(3, 1, 83)],
    [n(0, 1, 84), n(1, .5, 83), n(1.5, .5, 81), n(2, .5, 76), n(2.5, .5, 81), n(3, 1, 84)],
    [n(0, 1, 81), n(1, .5, 79), n(1.5, .5, 76), n(2, .5, 74), n(2.5, .5, 72), n(3, 1, 76)],
    [n(0, .5, 77), n(.5, .5, 81), n(1, 1, 84), n(2, .5, 83), n(2.5, .5, 81), n(3, .5, 79), n(3.5, .5, 77)],
    [n(0, .5, 79), n(.5, .5, 83), n(1, 1, 86), n(2, .5, 83), n(2.5, .5, 81), n(3, 1, 79)],
    [n(0, .5, 76), n(.5, .5, 80), n(1, 1, 83), n(2, .5, 88), n(2.5, .5, 86), n(3, 1, 83)],
    [n(0, .5, 80), n(.5, .5, 83), n(1, 1, 76), n(2, .5, 74), n(2.5, .5, 71), n(3, 1, 76)],
    # A' phrase
    [n(0, .5, 76), n(.5, .5, 81), n(1, .5, 79), n(1.5, .5, 76), n(2, .5, 72), n(2.5, .5, 74), n(3, 1, 76)],
    [n(0, .5, 77), n(.5, .5, 81), n(1, .5, 79), n(1.5, .5, 77), n(2, .5, 76), n(2.5, .5, 72), n(3, 1, 74)],
    [n(0, .5, 76), n(.5, .5, 79), n(1, .5, 84), n(1.5, .5, 83), n(2, .5, 79), n(2.5, .5, 76), n(3, 1, 79)],
    [n(0, .5, 74), n(.5, .5, 79), n(1, .5, 71), n(1.5, .5, 74), n(2, .5, 79), n(2.5, .5, 76), n(3, 1, 74)],
    [n(0, .5, 76), n(.5, .5, 81), n(1, .5, 79), n(1.5, .5, 76), n(2, .5, 72), n(2.5, .5, 74), n(3, 1, 76)],
    [n(0, .5, 77), n(.5, .5, 81), n(1, .5, 84), n(1.5, .5, 81), n(2, .5, 79), n(2.5, .5, 77), n(3, 1, 76)],
    [n(0, .5, 74), n(.5, .5, 79), n(1, 1, 83), n(2, .5, 81), n(2.5, .5, 79), n(3, 1, 74)],
    [n(0, 1, 69), n(1, .5, 72), n(1.5, .5, 71), n(2, 2, 69)],
]
assert len(LEAD) == BARS


def midi_to_hz(midi):
    return 440.0 * (2.0 ** ((midi - 69) / 12.0))


def add_note(buf, start_step, length_beats, midi, amp, wave_kind, duty=0.5,
             attack=0.004, decay=0.10, sustain=0.65, release=0.025, gate=0.92):
    freq = midi_to_hz(midi)
    start = int(round(start_step * STEP_SECONDS * SAMPLE_RATE))
    duration = length_beats * BEAT_SECONDS
    gate_samples = max(1, int(round(duration * gate * SAMPLE_RATE)))
    total = min(len(buf) - start, int(round((duration * gate + release) * SAMPLE_RATE)))
    if total <= 0:
        return
    attack_samples = max(1, int(attack * SAMPLE_RATE))
    decay_samples = max(1.0, decay * SAMPLE_RATE)
    release_samples = max(1, int(release * SAMPLE_RATE))
    phase = 0.0
    step = freq / SAMPLE_RATE
    for i in range(total):
        if i < attack_samples:
            env = i / attack_samples
        else:
            env = sustain + (1.0 - sustain) * math.exp(-(i - attack_samples) / decay_samples)
        if i >= gate_samples:
            remaining = total - i
            env *= remaining / max(1, release_samples) if remaining < release_samples else 1.0
        phase += step
        p = phase - math.floor(phase)
        if wave_kind == "pulse":
            sample = (1.0 - duty) if p < duty else -duty
        else:  # triangle
            sample = 4.0 * abs(p - 0.5) - 1.0
        buf[start + i] += sample * env * amp


def add_kick(buf, step, amp=0.30):
    start = int(round(step * STEP_SECONDS * SAMPLE_RATE))
    duration = 0.20
    total = min(len(buf) - start, int(duration * SAMPLE_RATE))
    phase = 0.0
    for i in range(total):
        t = i / SAMPLE_RATE
        freq = 44.0 + 110.0 * math.exp(-t / 0.032)
        phase += freq / SAMPLE_RATE
        env = math.exp(-t / 0.075)
        if i < 20:
            env *= i / 20.0
        buf[start + i] += math.sin(2.0 * math.pi * phase) * env * amp


def add_snare(buf, step, seed, amp=0.115):
    start = int(round(step * STEP_SECONDS * SAMPLE_RATE))
    duration = 0.16
    total = min(len(buf) - start, int(duration * SAMPLE_RATE))
    rng = (0x9E3779B9 ^ (seed * 2654435761)) & 0xFFFFFFFF
    for i in range(total):
        rng = (rng * 1664525 + 1013904223) & 0xFFFFFFFF
        noise = (rng / 2147483648.0) - 1.0
        t = i / SAMPLE_RATE
        env = math.exp(-t / 0.050)
        tone = math.sin(2.0 * math.pi * 185.0 * t) * math.exp(-t / 0.028)
        buf[start + i] += (noise * 0.72 + tone * 0.40) * env * amp


def add_hat(buf, step, seed, amp=0.038):
    start = int(round(step * STEP_SECONDS * SAMPLE_RATE))
    duration = 0.055
    total = min(len(buf) - start, int(duration * SAMPLE_RATE))
    rng = (0x85EBCA6B ^ (seed * 2246822519)) & 0xFFFFFFFF
    prev = 0.0
    for i in range(total):
        rng = (rng * 1664525 + 1013904223) & 0xFFFFFFFF
        white = (rng / 2147483648.0) - 1.0
        high = white - prev  # crude high-pass for a brighter hat
        prev = white
        t = i / SAMPLE_RATE
        env = math.exp(-t / 0.013)
        buf[start + i] += high * env * amp


def render():
    lead = array("f", [0.0]) * TOTAL_SAMPLES
    arp = array("f", [0.0]) * TOTAL_SAMPLES
    bass = array("f", [0.0]) * TOTAL_SAMPLES
    drums = array("f", [0.0]) * TOTAL_SAMPLES

    for bar, chord_name in enumerate(PROGRESSION):
        chord = CHORDS[chord_name]
        bar_step = bar * STEPS_PER_BAR

        # Bass: driving 8th-note root/octave/fifth pattern.
        bass_offsets = (0, 0, 12, 0, 7, 0, 12, 0)
        for i, offset in enumerate(bass_offsets):
            add_note(bass, bar_step + i * 2, 0.5, chord["bass"] + offset, 0.23,
                     "triangle", attack=0.003, decay=0.09, sustain=0.72,
                     release=0.018, gate=0.82)

        # Arpeggio: soft 16th-note pulse outline of each chord.
        tones = chord["arp"]
        pattern = (0, 1, 2, 3, 2, 1, 2, 3, 0, 1, 2, 3, 2, 1, 2, 1)
        for i, idx in enumerate(pattern):
            add_note(arp, bar_step + i, 0.25, tones[idx], 0.048, "pulse", duty=0.125,
                     attack=0.002, decay=0.045, sustain=0.28, release=0.012, gate=0.72)

        # Lead melody.
        for beat, length, midi in LEAD[bar]:
            add_note(lead, bar_step + beat * 4.0, length, midi, 0.125, "pulse", duty=0.25,
                     attack=0.004, decay=0.12, sustain=0.64, release=0.028, gate=0.90)

        # Drums.
        add_kick(drums, bar_step + 0)
        add_kick(drums, bar_step + 8)
        if bar % 2 == 1:
            add_kick(drums, bar_step + 10, amp=0.22)
        add_snare(drums, bar_step + 4, bar * 2 + 0)
        add_snare(drums, bar_step + 12, bar * 2 + 1)
        for i in range(0, 16, 2):
            accent = 0.030 if i % 4 == 2 else 0.036
            add_hat(drums, bar_step + i, bar * 8 + i, amp=accent)

    mix = array("f", [0.0]) * TOTAL_SAMPLES
    for i in range(TOTAL_SAMPLES):
        mix[i] = lead[i] + arp[i] + bass[i] + drums[i]

    # Circular echoes keep the loop seam seamless.
    for delay_beats, gain in ((0.25, 0.23), (0.5, 0.09)):
        delay = int(round(delay_beats * BEAT_SECONDS * SAMPLE_RATE))
        for i in range(TOTAL_SAMPLES):
            value = lead[i]
            if value != 0.0:
                mix[(i + delay) % TOTAL_SAMPLES] += value * gain

    peak = max(abs(v) for v in mix)
    scale = 0.64 / peak if peak > 0.0 else 1.0
    samples = array("h", [0]) * TOTAL_SAMPLES
    for i in range(TOTAL_SAMPLES):
        value = mix[i] * scale
        value = max(-1.0, min(1.0, value))
        samples[i] = int(round(value * 32767.0))
    return samples


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / "assets" / "music" / "blockfall-theme.wav"
    out.parent.mkdir(parents=True, exist_ok=True)
    samples = render()
    with wave.open(str(out), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(SAMPLE_RATE)
        wav.writeframes(samples.tobytes())

    peak = max(abs(v) for v in samples) / 32767.0
    rms = math.sqrt(sum((v / 32767.0) ** 2 for v in samples) / len(samples))
    seam = abs(samples[0] - samples[-1]) / 32767.0
    print(f"wrote {out} ({len(samples) / SAMPLE_RATE:.2f}s, peak {peak:.3f}, RMS {rms:.3f}, seam delta {seam:.4f})")


if __name__ == "__main__":
    main()
