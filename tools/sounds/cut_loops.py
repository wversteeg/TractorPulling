"""Loops cut from recordings of an engine, for the scripts that make a class's.

- The sound is resampled by the crank instead of by time, so that every
  firing is as long, whatever the engine did.
- Pieces from around the loop's speed are joined to CYCLES cycles: on through
  the recording for as long as it stays near that speed, then on where the
  waveform fits best; the end is blended into the start.
- The loops are turned to one crank angle, so the game can blend them.

A held set is a folder of recordings at 48 kHz, 16 bit: the engine held at
steady speeds, and its turbos blowing off (BLOW_OFF). Even held, an engine's
speed wanders a little, so its firing is followed, and its pieces are joined
whole cycles apart: every firing of such a loop then falls on the crank's grid,
and two loops blended never cancel in one place and add up in another.
"""

from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

SOUNDS = Path(__file__).resolve().parents[2] / "app/godot/assets/sounds"
RATE_HZ = 48000  # of the recordings
# The engine cycles (two turns each) in a loop, and the speed it plays at when
# its pitch is 1 [rpm].
CYCLES = 96
REFERENCE_RPM = 3000
# Samples a cycle in every file: 44.1 kHz at REFERENCE_RPM. One rate for all:
# the mixer rounds each file's step by its rate and pitch, so files of other
# rates would slowly slide off the shared crank angle.
SAMPLES_PER_CYCLE = 1764
CYLINDERS = 6

FIRINGS = CYCLES * CYLINDERS
N = SAMPLES_PER_CYCLE // CYLINDERS  # samples a firing
RPM_PER_HZ = 120 / CYLINDERS  # of the firing's pitch

# A piece, and how much of it is blended into the next [samples]: the
# cylinders' pattern repeats every three firings, so both are whole threes.
PIECE = 9 * N
BLEND = 3 * N
EARLY = 0.25

HELD_RMS = 0.255
# Following a held engine's firing: the window and step [s].
HELD_WINDOW_S = 0.3
HELD_STEP_S = 0.01
BLOW_OFF = "6_turbo_afblazen.wav"
# Peaks past this are rounded off, to at most PEAK_KNEE + PEAK_ROOM.
PEAK_KNEE = 0.8
PEAK_ROOM = 0.15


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


def loop(recording, spans_s, rpm, within, random, on_the_beat=False):
    """CYCLES cycles at about `rpm`, seamless: (2, samples), its rms 1.

    `on_the_beat` joins pieces only whole cycles apart, and goes back only to
    the recording's first EARLY share: a short stretch of it played over and
    over would buzz.
    """
    starts = recording.starts(spans_s, rpm, within)
    if len(starts) == 0:
        raise SystemExit(f"nothing in the recording at {rpm} rpm")
    early = starts[starts <= starts[0] + EARLY * (starts[-1] - starts[0])]
    allowed = np.zeros(recording.x.shape[1] + 1, bool)
    allowed[starts] = True
    fade = np.sin(np.linspace(0, np.pi / 2, BLEND)) ** 2
    total = FIRINGS * N
    out = np.zeros((2, total + BLEND))
    at = int(random.choice(early if on_the_beat else starts))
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
        if on_the_beat:
            back = early[(early - at) % SAMPLES_PER_CYCLE == 0]
            if len(back) == 0:
                raise SystemExit(f"the recording at {rpm} rpm is too short")
            at = recording.fit(back, tail)
            continue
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
    turns = [(phases[FIRINGS] / (2 * np.pi) + k) * N for k in range(3)]
    turn = max(turns, key=lambda t: np.cos(phases[pattern] - 2 * np.pi * pattern * t / total))
    y = np.roll(y, round(turn), 1)
    return y / y.std()


def held_pitch(x, near_hz):
    """The firing's pitch of an engine held at a speed: (times [s], pitches [Hz])."""
    size = np.abs(np.fft.rfft(x * np.hanning(len(x)), 4 * len(x)))
    pitches = np.linspace(0.97, 1.03, 3001) * near_hz
    bins = pitches * 4 * len(x) / RATE_HZ
    scores = sum(np.log(size[np.round(bins * k).astype(int)] + 1e-3 * size.max())
                 for k in (1, 2, 3, 4))
    middle_hz = pitches[scores.argmax()]
    # Its wandering: how far the firing runs ahead of or behind that pitch.
    clock = np.arange(len(x)) / RATE_HZ
    window = np.hanning(int(HELD_WINDOW_S * RATE_HZ))
    behind = signal.fftconvolve(x * np.exp(-2j * np.pi * middle_hz * clock), window, "same")
    step = int(HELD_STEP_S * RATE_HZ)
    ahead = np.unwrap(np.angle(behind[::step])) / (2 * np.pi)
    return clock[::step], middle_hz + np.gradient(ahead, step / RATE_HZ)


def read(path):
    """A 16 bit recording's (left, right), a single channel as both."""
    rate_hz, x = wavfile.read(path)
    if rate_hz != RATE_HZ or x.dtype != np.int16:
        raise SystemExit(f"{path}: want 16 bit at {RATE_HZ} Hz")
    return (np.stack([x, x]) if x.ndim == 1 else x.T) / 32768


def write(folder, name, y, rms):
    y = y * rms
    over = np.maximum(np.abs(y) - PEAK_KNEE, 0)
    y = np.sign(y) * (np.minimum(np.abs(y), PEAK_KNEE) + PEAK_ROOM * np.tanh(over / PEAK_ROOM))
    wavfile.write(folder / f"{name}.wav", SAMPLES_PER_CYCLE * REFERENCE_RPM // 120,
                  np.round(y.T * 32767).astype(np.int16))
    print(f"{name}: rms {y.std():.3f}, peak {np.abs(y).max():.2f}")


def cut_held(held_path, speeds, folder, random):
    """Writes the loops of a held set's `speeds` ({rpm: file}) and its blow-off."""
    for speed, name in speeds.items():
        sides = read(held_path / name)
        held = ByCrank(sides, *held_pitch(sides.mean(0), speed / RPM_PER_HZ))
        # Not its very ends, where the window that follows it is cut short.
        inside = ((HELD_WINDOW_S / 2, sides.shape[1] / RATE_HZ - HELD_WINDOW_S / 2),)
        write(folder, f"held_{speed}", loop(held, inside, speed, 0.1, random, on_the_beat=True),
              HELD_RMS)
    wavfile.write(folder / "blow_off.wav", RATE_HZ,
                  np.round(read(held_path / BLOW_OFF)[0] * 32767).astype(np.int16))
