"""The Super Stock's sound: loops cut from a recording of an engine.

The recording (supplied by the game's owner, with leave to use it in the game;
not in the repository, see app/godot/assets/sounds/README.md) idles, is revved
twice, pulls up to 6000 rpm and lets off. From it, each loop the game blends:

- the firing's pitch is followed through the recording, by its harmonics;
- the sound is resampled by the crank instead of by time, so that every
  firing is as long, whatever the engine did;
- pieces from around the loop's speed are joined to CYCLES cycles: on through
  the recording for as long as it stays near that speed, then on where the
  waveform fits best; the end is blended into the start;
- the loops are turned to one crank angle, so the game can blend them.

The recording's whistle is in the loops, its pitch going with the engine's.

Run: python tools/sounds/super_stock.py recording.wav  (48 kHz stereo; numpy
and scipy, requirements.txt)
Writes app/godot/assets/sounds/super_stock/*.wav; app/godot/scripts/
engine_loops.gd plays them: keep the names and speeds there.
"""

import sys

import numpy as np
from scipy import signal
from scipy.io import wavfile

from engine_model import (CYCLES, CYLINDERS, RATE_HZ, REFERENCE_RPM, SAMPLES_PER_CYCLE, SOUNDS)

FOLDER = SOUNDS / "super_stock"
SEED = 4
FIRINGS = CYCLES * CYLINDERS
N = SAMPLES_PER_CYCLE // CYLINDERS  # samples a firing
RPM_PER_HZ = 120 / CYLINDERS  # of the firing's pitch

# Following the firing's pitch: the window and step [samples], the pitches
# tried [Hz], how many of them it may move a step, and what each costs.
WINDOW = 8192
HOP = 240
PITCHES_HZ = np.geomspace(50, 330, 400)
MOVE = 5
MOVE_COST = 0.3
# Where the recording holds a known speed: from, to [s], pitch, within [Hz].
KNOWN = ((0, 5.2, 60, 5), (20, 26, 298, 14), (34.5, 37, 60, 5))

# A piece, and how much of it is blended into the next [samples]: the
# cylinders' pattern repeats every three firings, so both are whole threes.
PIECE = 9 * N
BLEND = 3 * N

SHUT = ((0.3, 5.3), (6.4, 8.4), (9.7, 12.4), (31.2, 37))
RISING = ((5.6, 6.1), (8.7, 9.35), (13, 20))
# (state, speed it is played at [rpm]): where in the recording [s], around
# what speed [rpm], within what share of it, and its level (rms). Nothing in
# it lets off above 4500 rpm, and little pulls below 2000: the nearest is.
LOOPS = {
    ("shut", 1500): (SHUT, 1230, 0.12, 0.076),
    ("shut", 2400): (SHUT, 2400, 0.22, 0.10),
    ("shut", 3840): (SHUT, 3800, 0.2, 0.13),
    ("shut", 6000): (((9.4, 10.6), (31, 32)), 4400, 0.2, 0.15),
    ("open", 1500): (((5.6, 6.2), (8.7, 9.4), (12.6, 16)), 2100, 0.4, 0.21),
    ("open", 3000): (RISING, 3000, 0.22, 0.21),
    ("open", 6000): (((17, 20.5),), 5500, 0.1, 0.21),
    ("boost", 1920): (((13, 17),), 2100, 0.25, 0.255),
    ("boost", 3000): (((13, 17),), 3000, 0.2, 0.255),
    ("boost", 4000): (((14, 17), (28, 30.6)), 4100, 0.14, 0.27),
    ("boost", 6000): (((20, 26.5),), 5950, 0.06, 0.27),
}
# Peaks past this are rounded off, to at most PEAK_KNEE + PEAK_ROOM.
PEAK_KNEE = 0.8
PEAK_ROOM = 0.15


def firing_pitch(x):
    """The firing's pitch over the recording: (times [s], pitches [Hz])."""
    starts = np.arange(0, len(x) - WINDOW, HOP)
    times = (starts + WINDOW / 2) / RATE_HZ
    bin_hz = RATE_HZ / (4 * WINDOW)
    # How well each pitch's harmonics stand out, and not those between them.
    scores = []
    for start in starts:
        size = np.abs(np.fft.rfft(x[start:start + WINDOW] * np.hanning(WINDOW), 4 * WINDOW))
        size = np.log(size + 1e-2 * size.max())
        at = [size[np.round(PITCHES_HZ * k / bin_hz).astype(int)] for k in (1, 2, 3, 4, 1.5, 2.5)]
        score = sum(at[:4]) - 0.5 * (at[4] + at[5])
        scores.append(score - score.mean())
    # The best path through them (Viterbi): an engine's speed never jumps.
    count = len(PITCHES_HZ)
    best, came_from = scores[0], []
    for time, score in zip(times[1:], scores[1:]):
        moves = np.full((2 * MOVE + 1, count), -1e9)
        for i, d in enumerate(range(-MOVE, MOVE + 1)):
            moves[i, max(d, 0):count + min(d, 0)] = \
                best[max(-d, 0):count - max(d, 0)] - MOVE_COST * abs(d)
        came_from.append(moves.argmax(0) - MOVE)
        best = moves.max(0) + score
        for start_s, end_s, hz, within_hz in KNOWN:
            if start_s < time < end_s:
                best = best - 3 * (np.abs(PITCHES_HZ - hz) > within_hz)
    path = [int(best.argmax())]
    for step in reversed(came_from):
        path.append(path[-1] - step[path[-1]])
    return times, signal.savgol_filter(PITCHES_HZ[path[::-1]], 15, 2)


class ByCrank:
    """The recording resampled by the crank: N samples a firing."""

    def __init__(self, sides):
        times, pitch = firing_pitch(sides.mean(0))
        clock = np.arange(sides.shape[1]) / RATE_HZ
        firings = np.cumsum(np.interp(clock, times, pitch)) / RATE_HZ
        crank = np.arange(0, firings[-1], 1 / N)
        band = signal.butter(4, 16000, fs=RATE_HZ, output="sos")
        self.x = np.stack([np.interp(crank, firings, signal.sosfiltfilt(band, side))
                           for side in sides])
        self.time_s = np.interp(crank, firings, clock)
        self.rpm = np.interp(self.time_s, times, pitch) * RPM_PER_HZ
        # What pieces are matched by: the firing and its neighbours alone.
        low = signal.butter(3, [0.4 / (N / 2), 5 / (N / 2)], "band", output="sos")
        self.low = signal.sosfiltfilt(low, self.x.mean(0))
        around = 12 * N
        self.level = np.sqrt(signal.fftconvolve((self.x ** 2).mean(0), np.ones(around) / around,
                                                "same"))

    def starts(self, spans_s, rpm, within):
        """Where a piece may start: all of it in the spans, near the speed."""
        fits = np.zeros(len(self.rpm), bool)
        for start_s, end_s in spans_s:
            fits |= (self.time_s > start_s) & (self.time_s < end_s)
        fits &= np.abs(self.rpm / rpm - 1) < within
        length = PIECE + 2 * BLEND
        whole = np.convolve(fits, np.ones(length))[:len(fits)] > length - 0.5
        return np.nonzero(whole)[0] - length + 1

    def fit(self, starts, tail):
        """Of `starts`, where the waveform is most like `tail`."""
        return max(starts, key=lambda s: self.low[s:s + BLEND] @ tail
                   / np.linalg.norm(self.low[s:s + BLEND]))


def loop(recording, spans_s, rpm, within, random):
    """CYCLES cycles at about `rpm`, seamless: (2, samples), its rms 1."""
    starts = recording.starts(spans_s, rpm, within)
    if len(starts) == 0:
        raise SystemExit(f"nothing in the recording at {rpm} rpm")
    allowed = np.zeros(recording.x.shape[1] + 1, bool)
    allowed[starts] = True
    fade = np.sin(np.linspace(0, np.pi / 2, BLEND)) ** 2
    total = FIRINGS * N
    out = np.zeros((2, total + BLEND))
    at = int(random.choice(starts))
    for done in range(0, total, PIECE):
        window = np.ones(PIECE + BLEND)
        window[-BLEND:] = fade[::-1]
        if done > 0:
            window[:BLEND] = fade
        piece = slice(at, at + PIECE + BLEND)
        out[:, done:done + PIECE + BLEND] += recording.x[:, piece] * window \
            / recording.level[piece]
        at += PIECE
        if at < len(allowed) and allowed[at]:
            continue  # on through the recording
        tail = recording.low[at:at + BLEND]
        some = random.choice(starts, min(400, len(starts)), replace=False)
        near = recording.fit(some[np.abs(some - at) > N], tail)
        at = recording.fit([s for s in range(max(0, near - 40), near + 41, 2) if allowed[s]], tail)
    # The end, already fading out, into the start.
    y = out[:, :total]
    y[:, :BLEND] = y[:, :BLEND] * fade + out[:, total:]
    # The firing's phase to 0; of the three ways, the one that brings the
    # cylinders' pattern (two thirds of the firing's pitch) nearest it too.
    phases = np.angle(np.fft.rfft(y.mean(0)))
    pattern = 2 * FIRINGS // 3
    turns = [(-phases[FIRINGS] / (2 * np.pi) + k) * N for k in range(3)]
    turn = max(turns, key=lambda t: np.cos(phases[pattern] + 2 * np.pi * pattern * t / total))
    y = np.roll(y, round(turn), 1)
    return y / y.std()


def main(path):
    rate_hz, x = wavfile.read(path)
    if rate_hz != RATE_HZ or x.ndim != 2 or x.dtype != np.int16:
        raise SystemExit(f"{path}: want 16 bit stereo at {RATE_HZ} Hz")
    recording = ByCrank(x.T / 32768)
    random = np.random.default_rng(SEED)
    for (state, speed), (spans_s, rpm, within, rms) in LOOPS.items():
        y = loop(recording, spans_s, rpm, within, random) * rms
        over = np.maximum(np.abs(y) - PEAK_KNEE, 0)
        y = np.sign(y) * (np.minimum(np.abs(y), PEAK_KNEE) + PEAK_ROOM * np.tanh(over / PEAK_ROOM))
        wavfile.write(FOLDER / f"{state}_{speed}.wav", SAMPLES_PER_CYCLE * REFERENCE_RPM // 120,
                      np.round(y.T * 32767).astype(np.int16))
        print(f"{state}_{speed}: rms {y.std():.3f}, peak {np.abs(y).max():.2f}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    main(sys.argv[1])
