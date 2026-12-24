"""The Super Stock's sound: loops cut from recordings of one engine.

Both supplied by the game's owner and not in the repository (see
app/godot/assets/sounds/README.md): a pull, which idles, is revved twice,
pulls up to 6000 rpm and lets off; and a folder of the engine held at steady
speeds (HELD), and its turbos blowing off. Under full power the game plays
loops cut from the pull; idling, revving up and letting off, the held speeds
(the pull passes those too quickly: a loop of a second's worth of pieces, each
a little brighter or louder than the last, throbs as it comes round).

- The firing's pitch is followed through the pull, by its harmonics; a held
  speed's is one pitch.
- The sound is resampled by the crank instead of by time, so that every
  firing is as long, whatever the engine did.
- Pieces from around the loop's speed are joined to CYCLES cycles: on through
  the recording for as long as it stays near that speed, then on where the
  waveform fits best; the end is blended into the start.
- The loops are turned to one crank angle, so the game can blend them.

The recordings' whistle is in the loops, its pitch going with the engine's.

Run: python tools/sounds/super_stock.py pull.wav held/  (16 bit at 48 kHz;
numpy and scipy, requirements.txt)
Writes app/godot/assets/sounds/super_stock/*.wav; app/godot/scripts/
engine_loops.gd plays them: keep the names and speeds there.
"""

import sys
from pathlib import Path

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

# From the pull, by the speed it is played at [rpm]: where in it [s], around
# what speed [rpm], within what share of it.
PULLING = {
    4000: (((14, 17), (28, 30.6)), 4100, 0.14),
    6000: (((20, 26.5),), 5950, 0.06),
}
PULLING_RMS = 0.27
# The held speeds [rpm], by their file.
HELD = {
    1200: "1_stationair_1200rpm.wav",
    2000: "2_laag_2000rpm.wav",
    3200: "3_midden_3200rpm.wav",
    4400: "4_hoog_4400rpm.wav",
}
HELD_RMS = 0.255
BLOW_OFF = "6_turbo_afblazen.wav"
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

    def __init__(self, sides, times, pitch):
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


def held_pitch(x, near_hz):
    """The one pitch of an engine held at a speed [Hz], by its harmonics."""
    size = np.abs(np.fft.rfft(x * np.hanning(len(x)), 4 * len(x)))
    pitches = np.linspace(0.97, 1.03, 3001) * near_hz
    bins = pitches * 4 * len(x) / RATE_HZ
    scores = sum(np.log(size[np.round(bins * k).astype(int)] + 1e-3 * size.max())
                 for k in (1, 2, 3, 4))
    return pitches[scores.argmax()]


def read(path):
    """A 16 bit recording's (left, right), a single channel as both."""
    rate_hz, x = wavfile.read(path)
    if rate_hz != RATE_HZ or x.dtype != np.int16:
        raise SystemExit(f"{path}: want 16 bit at {RATE_HZ} Hz")
    return (np.stack([x, x]) if x.ndim == 1 else x.T) / 32768


def write(name, y, rms):
    y = y * rms
    over = np.maximum(np.abs(y) - PEAK_KNEE, 0)
    y = np.sign(y) * (np.minimum(np.abs(y), PEAK_KNEE) + PEAK_ROOM * np.tanh(over / PEAK_ROOM))
    wavfile.write(FOLDER / f"{name}.wav", SAMPLES_PER_CYCLE * REFERENCE_RPM // 120,
                  np.round(y.T * 32767).astype(np.int16))
    print(f"{name}: rms {y.std():.3f}, peak {np.abs(y).max():.2f}")


def main(pull_path, held_path):
    random = np.random.default_rng(SEED)
    sides = read(pull_path)
    pull = ByCrank(sides, *firing_pitch(sides.mean(0)))
    for speed, where in PULLING.items():
        write(f"boost_{speed}", loop(pull, *where, random), PULLING_RMS)
    for speed, name in HELD.items():
        sides = read(held_path / name)
        pitch_hz = held_pitch(sides.mean(0), speed / RPM_PER_HZ)
        # Seamless loops themselves: round again for as long as is needed.
        rounds = int(np.ceil(1.2 * FIRINGS / pitch_hz * RATE_HZ / sides.shape[1])) + 1
        held = ByCrank(np.tile(sides, rounds), [0.0], [pitch_hz])
        everywhere = ((0, np.inf),)
        write(f"held_{speed}", loop(held, everywhere, speed, 0.02, random), HELD_RMS)
    wavfile.write(FOLDER / "blow_off.wav", RATE_HZ,
                  np.round(read(held_path / BLOW_OFF)[0] * 32767).astype(np.int16))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], Path(sys.argv[2]))
