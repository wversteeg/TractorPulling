"""A pulling engine's sound: loops of a modelled engine for the game to blend.

A six breathing through its turbos into open pipes, made from the physics of
its sound rather than from a recording; what makes a class's engine its own is
an Engine (super_stock.py, pro_stock.py):

- each cylinder's firing sends a pulse of gas into the exhaust: the blowdown
  as the valve opens, then the piston's push; no two quite alike, and the
  cylinders a little unlike each other, most of all at idle;
- a loud pulse overtakes itself, so its front steepens towards a shock (the
  bark), and runs up and down the stack (its ring);
- the gas tears out of the stack's mouth, a roar that comes with each pulse;
- a diesel's fuel lights all at once: a hard knock of the block, each firing;
- the turbos whistle, each on its own (a loop of its own, whistle.wav);
- the ground's echo, and a faint late one off the trailers and the stand.

The balance of low to high is then set to octave levels measured on videos, a
little warmer at high revs for a phone's speaker; no sound of theirs is used.

Every engine loop holds the same CYCLES of the engine, firing for firing, and
plays them in the same time at the same pitch: the game runs them together at
one pitch, always at the same crank angle, so blending two never cancels the
firing's note. All is made periodic (events, noise and filters), so the
loops have no seam.

app/godot/scripts/engine_loops.gd plays them; keep the names and speeds there.
"""

from dataclasses import dataclass
from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

SOUNDS = Path(__file__).resolve().parents[2] / "app/godot/assets/sounds"
SEED = 4
RATE_HZ = 48000
# The engine cycles (two turns each) in a loop, and the speed it plays at when
# its pitch is 1 [rpm].
CYCLES = 96
REFERENCE_RPM = 3000
# Samples a cycle in every file: 44.1 kHz at REFERENCE_RPM. One rate for all:
# the mixer rounds each file's step by its rate and pitch, so files of other
# rates would slowly slide off the shared crank angle.
SAMPLES_PER_CYCLE = 1764
CYLINDERS = 6

# The speed of sound in the stacks' hot gas [m/s], how much of a pulse the
# open end sends back, and above what pitch that is lost [Hz].
GAS_SOUND_M_S = 590.0
END_REFLECTION = 0.5
END_LOSS_HZ = 3000.0
RUSH = 0.128  # the air the turbos draw
# How much each firing's strength varies at idle.
IDLE_STRENGTH_SPREAD = 0.46
# The octaves the balance is set in [Hz].
OCTAVES_HZ = np.array([31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000])
# Loudness: the levels between quiet and loud drawn together by this power, as
# an ear or a camera does.
LEVELLING = 0.26
PEAK = 0.82  # room for two loops blended and the whistles
# A diesel's knock: the block and head ring at these pitches [Hz], this long
# (time constants) [s], this strongly; each hit finds them a little elsewhere
# (a share of the pitch), and takes this long to come up [s].
KNOCK_HZ = np.array([850.0, 1250.0, 1800.0, 2500.0, 3400.0])
KNOCK_S = (0.0016, 0.0014, 0.0011, 0.0009, 0.0007)
KNOCK_SHARES = (0.8, 1.0, 0.9, 0.7, 0.5)
KNOCK_PITCH_SPREAD = 0.16
KNOCK_RISE_S = 0.0001


@dataclass(frozen=True)
class Engine:
    """What makes one class's engine sound unlike another's."""

    folder: str
    # name: throttle, pressure in the manifold [atmospheres], speeds [rpm].
    states: dict
    full_charge: float  # the most pressure in the manifold [atmospheres]
    top_rpm: float
    stacks_m: tuple  # two pipes, or one twice [m]
    # How far a pulse at full charge overtakes itself [s].
    steepening_s: float
    jet: float  # how loud the gas tears out of the stack
    # Under full load: how unlike the cylinders are, how much each firing's
    # strength and timing (a share of the gap) vary, how even the flow into
    # the stacks is, how far down it roars, and how much of the sound comes
    # back off everything around the track.
    load_bias: float
    load_strength_spread: float
    load_timing_spread: float
    steady_flow: float
    low_roar: float
    late_echo: float
    # Octave levels (OCTAVES_HZ) of a pull and of idling [dB of the whole].
    pull_db: np.ndarray
    idle_db: np.ndarray
    # What each octave is given or loses at the second speed [dB], from
    # nothing at the first [rpm]: a video's balance is sharp on a phone's
    # speaker at high revs, loudest at 2 to 6 kHz.
    softer_db: np.ndarray
    soft_rpm: tuple
    drive: float  # into the soft saturation
    idle_level_db: float  # idling against the pull at full boost [dB]
    whistle_db: float  # the whistle against the whole pull, at full boost [dB]
    # The knock shut and at full throttle (0: none, as on methanol).
    knock: tuple = (0.0, 0.0)


def band(x, low_hz, high_hz):
    sos = signal.butter(1, [low_hz, high_hz], "band", fs=RATE_HZ, output="sos")
    return signal.sosfilt(sos, x)


def low_pass(x, hz):
    return signal.sosfilt(signal.butter(1, hz, "low", fs=RATE_HZ, output="sos"), x)


def high_pass(x, hz, order=1):
    return signal.sosfilt(signal.butter(order, hz, "high", fs=RATE_HZ, output="sos"), x)


def smooth(x, seconds):
    a = 1 - np.exp(-1 / (seconds * RATE_HZ))
    return signal.lfilter([a], [1, a - 1], x)


def stack(x, length_m):
    """Waves up and down an open pipe: each trip inverted, duller, weaker."""
    delay = round(2 * length_m / GAS_SOUND_M_S * RATE_HZ)
    a = 1 - np.exp(-2 * np.pi * END_LOSS_HZ / RATE_HZ)
    feedback = np.zeros(delay + 2)
    feedback[0], feedback[1] = 1, a - 1
    feedback[delay] += END_REFLECTION * a
    return signal.lfilter([1, a - 1], feedback, x)


def cycle(engine, rpm, throttle, charge):
    """The engine's sound at a steady state, exactly periodic: (2, samples)."""
    period = round(CYCLES * 120 / rpm * RATE_HZ)
    n = 3 * period  # the filters settle over the first two; the last is kept
    firings = CYCLES * CYLINDERS
    # The firings' own randomness first, so every loop has the same.
    random = np.random.default_rng(SEED)
    timing, strength, misses = (random.normal(0, 1, firings), random.normal(0, 1, firings),
                                random.random(firings))
    hunting = np.zeros(firings)  # the crank never turns evenly
    for share, order in ((0.012, 5), (0.006, 23), (0.004, 71)):
        hunting += share * np.sin(2 * np.pi * (order * np.arange(firings) / firings
                                               + random.random()))
    white = np.tile(np.random.default_rng([SEED, rpm]).normal(0, 1, (4, period)), 3)

    cylinder = np.arange(firings) % CYLINDERS
    bias = np.array([0.10, -0.13, 0.05, 0.16, -0.10, -0.08])[cylinder]
    offset = np.array([0, 0.012, -0.008, 0.006, -0.012, 0.004])[cylinder] * 0.35
    amount = (0.16 + 0.84 * throttle) * (charge / engine.full_charge) ** 0.42
    amounts = amount * (1 + bias * (1.6 - (1.6 - engine.load_bias) * throttle)) \
        * np.exp(strength * (IDLE_STRENGTH_SPREAD
                             + (engine.load_strength_spread - IDLE_STRENGTH_SPREAD) * throttle))
    missed = misses < 0.05 * (1 - throttle)
    amounts[missed] *= 0.25
    amounts[np.roll(missed, 1)] *= 1.35  # the next burns what was left
    # A little late, so that no early firing falls before the loop's start.
    at = (np.arange(firings) + offset + hunting * (0.6 + 0.6 * throttle) + 0.2
          + timing * (0.02 + (engine.load_timing_spread - 0.02) * throttle)) \
        / firings * period

    degree = RATE_HZ * 60 / rpm / 360  # samples a degree of the crank
    rise = max(3.0, (0.00016 + 0.0005 * (1 - throttle)) * RATE_HZ)
    length = int(200 * degree)
    gas = np.zeros(period)
    pipes = np.zeros((2, period))
    for i in range(firings):
        start = int(np.floor(at[i]))
        t = np.maximum(np.arange(length) - (at[i] - start), 0)
        pulse = amounts[i] * ((1 - np.exp(-t / rise)) * np.exp(-t / (26 * degree))
                              + 0.22 * np.sin(np.pi * np.clip(t / (190 * degree), 0, 1)))
        np.add.at(gas, (start + np.arange(length)) % period, pulse)
        for side, share in enumerate((0.8, 1.0)):  # each through its own runner
            runner = int(cylinder[i] * 0.0875e-3 * RATE_HZ * share)
            np.add.at(pipes[side], (start + runner + np.arange(length)) % period, pulse)
    gas, pipes = np.tile(gas, 3), np.tile(pipes, 3)

    flow = np.clip(gas, 0, 3) ** 1.6 * rpm / engine.top_rpm
    # Three turbos and the pipes even the flow out under load.
    steady = engine.steady_flow * throttle
    flow = (1 - steady) * flow + steady * flow.mean()
    sides = []
    for side in (0, 1):
        noise = 0.6 * white[2] + 0.8 * white[side]
        wave = pipes[side] - smooth(pipes[side], 0.02)  # a steady flow is silent
        steep = np.arange(n) + engine.steepening_s * RATE_HZ * np.clip(wave, -1.5, 1.5)
        wave = np.interp(steep, np.arange(n), wave)
        wave = wave + 0.35 * wave * low_pass(noise, 5000)
        wave = stack(wave, engine.stacks_m[side])
        # A pipe's mouth sends the high out better than the low.
        mouth = 0.8 * wave + 1.5 * high_pass(wave, 300)
        jet = engine.jet * flow * (band(noise, 700, 5200) + 0.45 * band(noise, 3000, 11000)
                            + engine.low_roar * throttle * band(noise, 150, 1200))
        sides.append(mouth + jet)
    rush = RUSH * band(white[3], 1800, 7500) * ((charge - 1) / 10) ** 0.8
    ticks = 0.25 * high_pass(pipes[0], 3000)
    left = 0.8 * sides[0] + 0.45 * sides[1] + rush + ticks
    right = 0.8 * sides[1] + 0.45 * sides[0] + np.roll(rush, 37) + ticks
    if max(engine.knock) > 0:
        clatter = np.tile(knock(engine, at, strength, misses, throttle, period), 3)
        left, right = left + clatter, right + np.roll(clatter, 11)
    return high_pass(np.stack([left, right]), 25, 2)[:, 2 * period:]


def knock(engine, at, strength, luck, throttle, period):
    """The fuel lit all at once, a hammer on the block: one clatter a firing."""
    shut, full = engine.knock
    random = np.random.default_rng([SEED, 1])
    length = int(0.02 * RATE_HZ)
    out = np.zeros(period)
    # The firing itself, some 130 degrees of the crank before its gas is out.
    before = 130 / 120
    for i, start in enumerate(at - before * period / len(at)):
        first = int(np.floor(start))
        t = np.maximum(np.arange(length) - (start - first), 0) / RATE_HZ
        pitches = KNOCK_HZ * np.exp(KNOCK_PITCH_SPREAD * random.normal(0, 1, len(KNOCK_HZ)))
        turn = random.random(len(KNOCK_HZ))
        ring = sum(share * np.sin(2 * np.pi * (pitch * t + phase)) * np.exp(-t / lasts)
                   for pitch, phase, lasts, share in zip(pitches, turn, KNOCK_S, KNOCK_SHARES))
        ring *= 1 - np.exp(-t / KNOCK_RISE_S)
        hit = np.exp(0.35 * strength[i] + 0.5 * (luck[i] - 0.5))
        np.add.at(out, (first + np.arange(length)) % period, hit * ring)
    return (shut + (full - shut) * throttle) * out


def outdoors(engine, x):
    """The ground's echo and a late, faint one; round the loop."""
    random = np.random.default_rng(9)
    t = np.arange(int(0.55 * RATE_HZ)) / RATE_HZ
    out = []
    for side in x:
        echo = low_pass(random.normal(0, 1, len(t)) * np.exp(-t / 0.11) * (t > 0.028), 2600)
        echo *= engine.late_echo / np.sqrt((echo ** 2).sum())
        echo[0] = 1
        echo[int(0.0031 * RATE_HZ)] -= 0.12
        echo[int(0.047 * RATE_HZ)] += 0.10
        ring = np.zeros(len(side))
        np.add.at(ring, np.arange(len(echo)) % len(side), echo)
        out.append(np.fft.irfft(np.fft.rfft(side) * np.fft.rfft(ring), len(side)))
    return np.stack(out)


def octave_levels_db(x):
    pitch = np.fft.rfftfreq(len(x), 1 / RATE_HZ)
    power = np.abs(np.fft.rfft(x)) ** 2
    levels = np.array([power[(pitch > c / 2 ** 0.5) & (pitch <= c * 2 ** 0.5)].sum()
                       for c in OCTAVES_HZ]) + 1e-12
    return 10 * np.log10(levels / levels.sum())


def equalised(x, gains_db):
    pitch = np.maximum(np.fft.rfftfreq(x.shape[-1], 1 / RATE_HZ), 1)
    gains = np.interp(np.log2(pitch), np.log2(OCTAVES_HZ), gains_db)
    return np.fft.irfft(np.fft.rfft(x) * 10 ** (gains / 20), x.shape[-1])


def gains_to(x, target_db):
    """What makes `x`'s octaves those of `target_db`, its middle kept [dB]."""
    target_db = target_db - 10 * np.log10((10 ** (target_db / 10)).sum())
    gains = np.zeros(len(OCTAVES_HZ))
    for _ in range(5):
        gains += np.clip(target_db - octave_levels_db(equalised(x, gains)), -12, 12)
    return np.clip(gains - gains[2:5].mean(), -24, 24)


def softening_db(engine, rpm):
    soft_from, soft_to = engine.soft_rpm
    share = np.log(rpm / soft_from) / np.log(soft_to / soft_from)
    return engine.softer_db * np.clip(share, 0, 1)


def whistle(rms):
    """A turbo's whistle at 1 kHz: its blades, and its shaft under them."""
    n = 4 * RATE_HZ
    random = np.random.default_rng(SEED)
    pitch = np.fft.rfftfreq(n, 1 / RATE_HZ)

    def wander(corner_hz):  # periodic noise below a pitch, its deviation 1
        x = np.fft.irfft(np.fft.rfft(random.normal(0, 1, n)) / (1 + (pitch / corner_hz) ** 2), n)
        return (x - x.mean()) / x.std()

    # Whole turns in the loop: 7 blades, so a whole number of sevens.
    turns = 1000 * n // RATE_HZ // 7
    bend = np.cumsum(0.003 * wander(40) + 0.003 * wander(0.7))
    bend -= np.linspace(0, bend[-1], n)
    shaft = 2 * np.pi * (turns * np.arange(n) / n + 1000 / 7 * bend / RATE_HZ)
    tone = np.sin(7 * shaft) + 0.08 * np.sin(shaft) + 0.05 * np.sin(2 * shaft + 1)
    tone *= 1 + 0.3 * wander(16)
    return tone * rms / tone.std()


def write(engine, name, x, rate_hz):
    out = SOUNDS / engine.folder
    out.mkdir(parents=True, exist_ok=True)
    wavfile.write(out / f"{name}.wav", rate_hz, np.round(x.T * 32767).astype(np.int16))


def make(engine):
    """Writes the engine's loops and its turbo's whistle."""
    top = engine.states["boost"][2][-1]
    slowest = engine.states["shut"][2][0]
    made = {(state, rpm): outdoors(engine, cycle(engine, rpm, throttle, charge))
            for state, (throttle, charge, speeds) in engine.states.items() for rpm in speeds}
    pull_db = gains_to(made["boost", top].mean(0), engine.pull_db)
    idle_db = gains_to(made["shut", slowest].mean(0), engine.idle_db)
    made = {key: equalised(x, (idle_db if key[0] == "shut" else pull_db) + softening_db(engine, key[1]))
            for key, x in made.items()}
    loudest = (made["boost", top] ** 2).mean()
    level = 1 / np.sqrt(loudest)
    for key, x in made.items():
        power = (x ** 2).mean() / loudest
        made[key] = np.tanh(engine.drive * x * level / (power + 3e-3) ** LEVELLING)
    # Past the soft saturation, idle's gain may be above 1: its loops' peaks
    # stay far below the pull's, so PEAK is still the pull's.
    rms = {key: np.sqrt((x ** 2).mean()) for key, x in made.items()}
    shut = rms["boost", top] / rms["shut", slowest] * 10 ** (engine.idle_level_db / 20)
    for key in made:
        made[key] *= shut if key[0] == "shut" else 1
    peak = max(np.abs(x).max() for x in made.values())
    for (state, rpm), x in made.items():
        # A Fourier resampling: exact for a periodic sound, seam and all.
        x = signal.resample(x, CYCLES * SAMPLES_PER_CYCLE, axis=1)
        x = np.clip(x * PEAK / peak, -1, 1)
        write(engine, f"{state}_{rpm}", x, SAMPLES_PER_CYCLE * REFERENCE_RPM // 120)
        print(f"{state}_{rpm}: rms {np.sqrt((x ** 2).mean()):.3f}, peak {np.abs(x).max():.2f}, "
              f"octaves {np.round(octave_levels_db(made[state, rpm].mean(0))).astype(int)}")
    pull_rms = np.sqrt((made["boost", top] ** 2).mean()) * PEAK / peak
    tone = whistle(pull_rms * 10 ** (engine.whistle_db / 20))
    write(engine, "whistle", signal.resample(tone, len(tone) // 4)[None], RATE_HZ // 4)
    print(f"whistle: rms {tone.std():.3f}, peak {np.abs(tone).max():.2f}")

