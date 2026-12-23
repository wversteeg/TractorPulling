"""The Super Stock's sound: loops of a modelled engine for the game to blend.

A six on methanol breathing through three turbos into two open stacks, made
from the physics of its sound rather than from a recording:

- each cylinder's firing sends a pulse of gas into the exhaust: the blowdown
  as the valve opens, then the piston's push; no two quite alike, and the
  cylinders a little unlike each other, most of all at idle;
- a loud pulse overtakes itself, so its front steepens towards a shock (the
  bark), and runs up and down the stack (its ring);
- the gas tears out of the stack's mouth, a roar that comes with each pulse;
- the turbos whistle, each on its own (a loop of its own, whistle.wav);
- the ground's echo, and a faint late one off the trailers and the stand.

The balance of low to high is then set to octave levels measured on two
on-board videos of a Pro Stock (PULL_DB, IDLE_DB); no sound of theirs is used.

Every engine loop holds the same CYCLES of the engine, firing for firing, and
plays them in the same time at the same pitch: the game runs them together at
one pitch, always at the same crank angle, so blending two never cancels the
firing's note. All is made periodic (events, noise and filters), so the
loops have no seam.

Run: python tools/sounds/super_stock.py  (numpy and scipy, requirements.txt)
Writes app/godot/assets/sounds/super_stock/*.wav, which
app/godot/scripts/engine_loops.gd plays; keep the names and speeds there.
"""

from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

OUT = Path(__file__).resolve().parents[2] / "app/godot/assets/sounds/super_stock"
SEED = 4
RATE_HZ = 48000
CYLINDERS = 6
# The engine cycles (two turns each) in a loop, and the speed it plays at when
# its pitch is 1 [rpm].
CYCLES = 96
REFERENCE_RPM = 3000
# Samples a cycle in every file: 44.1 kHz at REFERENCE_RPM. One rate for all:
# the mixer rounds each file's step by its rate and pitch, so files of other
# rates would slowly slide off the shared crank angle.
SAMPLES_PER_CYCLE = 1764

# name: throttle, pressure in the manifold [atmospheres], speeds [rpm].
STATES = {
    "shut": (0.0, 1.0, (1500, 2400, 3840, 6000)),
    "open": (1.0, 1.6, (1500, 3000, 6000)),
    "boost": (1.0, 8.5, (1920, 3000, 4000, 6000)),
}
FULL_CHARGE = 11.0
TOP_RPM = 6000.0

# The two stacks [m], the speed of sound in their hot gas [m/s], how much of a
# pulse the open end sends back, and above what pitch that is lost [Hz].
STACKS_M = (1.25, 1.36)
GAS_SOUND_M_S = 590.0
END_REFLECTION = 0.5
END_LOSS_HZ = 3000.0
# How far a pulse at full charge overtakes itself [s].
STEEPENING_S = 0.30e-3
JET = 0.55
RUSH = 0.128
WHISTLE = 0.026

# Octave levels [dB of the whole] on the videos: the pull, and idling.
OCTAVES_HZ = np.array([31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000])
PULL_DB = np.array([-24.5, -18, -9, -3, -11, -14.5, -11.3, -8.8, -16, -32])
IDLE_DB = np.array([-22, -5.5, -3, -12, -11.5, -13, -16, -22, -29, -45])
# The videos' balance is an on-board microphone's: at high revs it screams on a
# phone's speaker, loudest at 2 to 6 kHz. What is taken off each octave at
# SOFT_TO_RPM [dB], from nothing at SOFT_FROM_RPM.
SOFTER_DB = np.array([0, 0, 0, 0, 0, 0, -4, -5, -5, -5])
SOFT_FROM_RPM, SOFT_TO_RPM = 2400, 6000
# Loudness: the levels between quiet and loud drawn together by this power, as
# an ear or a camera does, then a soft saturation.
LEVELLING = 0.26
DRIVE = 0.30
PEAK = 0.82  # room for two loops blended and the whistles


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


def cycle(rpm, throttle, charge):
    """The engine's sound at a steady state, exactly periodic: (2, samples)."""
    period = round(CYCLES * 120 / rpm * RATE_HZ)
    n = 3 * period  # the filters settle over the first two; the last is kept
    firings = CYCLES * CYLINDERS
    # The firings' own randomness first, so every loop has the same.
    random = np.random.default_rng(SEED)
    timing, strength, misses = (random.normal(0, 0.02, firings), random.normal(0, 1, firings),
                                random.random(firings))
    hunting = np.zeros(firings)  # the crank never turns evenly
    for share, order in ((0.012, 5), (0.006, 23), (0.004, 71)):
        hunting += share * np.sin(2 * np.pi * (order * np.arange(firings) / firings
                                               + random.random()))
    white = np.tile(np.random.default_rng([SEED, rpm]).normal(0, 1, (4, period)), 3)

    cylinder = np.arange(firings) % CYLINDERS
    bias = np.array([0.10, -0.13, 0.05, 0.16, -0.10, -0.08])[cylinder]
    offset = np.array([0, 0.012, -0.008, 0.006, -0.012, 0.004])[cylinder] * 0.35
    amount = (0.16 + 0.84 * throttle) * (charge / FULL_CHARGE) ** 0.42
    amounts = amount * (1 + bias * (1.6 - 1.38 * throttle)) \
        * np.exp(strength * (0.36 * (1 - throttle) + 0.10))
    missed = misses < 0.05 * (1 - throttle)
    amounts[missed] *= 0.25
    amounts[np.roll(missed, 1)] *= 1.35  # the next burns what was left
    at = (np.arange(firings) + offset + timing + hunting * (0.6 + 0.6 * throttle) + 0.1) \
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

    flow = np.clip(gas, 0, 3) ** 1.6 * rpm / TOP_RPM
    sides = []
    for side in (0, 1):
        noise = 0.6 * white[2] + 0.8 * white[side]
        wave = pipes[side] - smooth(pipes[side], 0.02)  # a steady flow is silent
        steep = np.arange(n) + STEEPENING_S * RATE_HZ * np.clip(wave, -1.5, 1.5)
        wave = np.interp(steep, np.arange(n), wave)
        wave = wave + 0.35 * wave * low_pass(noise, 5000)
        wave = stack(wave, STACKS_M[side])
        # A pipe's mouth sends the high out better than the low.
        mouth = 0.8 * wave + 1.5 * high_pass(wave, 300)
        jet = JET * flow * (band(noise, 700, 5200) + 0.45 * band(noise, 3000, 11000))
        sides.append(mouth + jet)
    rush = RUSH * band(white[3], 1800, 7500) * ((charge - 1) / 10) ** 0.8
    ticks = 0.25 * high_pass(pipes[0], 3000)
    left = 0.8 * sides[0] + 0.45 * sides[1] + rush + ticks
    right = 0.8 * sides[1] + 0.45 * sides[0] + np.roll(rush, 37) + ticks
    return high_pass(np.stack([left, right]), 25, 2)[:, 2 * period:]


def outdoors(x):
    """The ground's echo and a late, faint one; round the loop."""
    random = np.random.default_rng(9)
    t = np.arange(int(0.55 * RATE_HZ)) / RATE_HZ
    out = []
    for side in x:
        echo = low_pass(random.normal(0, 1, len(t)) * np.exp(-t / 0.11) * (t > 0.028), 2600)
        echo *= 0.16 / np.sqrt((echo ** 2).sum())
        echo[0] = 1
        echo[int(0.0031 * RATE_HZ)] -= 0.30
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


def softening_db(rpm):
    share = np.log(rpm / SOFT_FROM_RPM) / np.log(SOFT_TO_RPM / SOFT_FROM_RPM)
    return SOFTER_DB * np.clip(share, 0, 1)


def whistle(gains_db, level):
    """A turbo's whistle at 1 kHz: its blades, and its shaft under them."""
    n = 4 * RATE_HZ
    random = np.random.default_rng(SEED)
    pitch = np.fft.rfftfreq(n, 1 / RATE_HZ)

    def wander(corner_hz):  # periodic noise below a pitch, its deviation 1
        x = np.fft.irfft(np.fft.rfft(random.normal(0, 1, n)) / (1 + (pitch / corner_hz) ** 2), n)
        return (x - x.mean()) / x.std()

    # Whole turns in the loop: 7 blades, so a whole number of sevens.
    turns = 1000 * n // RATE_HZ // 7
    bend = np.cumsum(0.012 * wander(40) + 0.004 * wander(0.7))
    bend -= np.linspace(0, bend[-1], n)
    shaft = 2 * np.pi * (turns * np.arange(n) / n + 1000 / 7 * bend / RATE_HZ)
    tone = np.sin(7 * shaft) + 0.25 * np.sin(shaft) + 0.18 * np.sin(2 * shaft + 1)
    # As loud as the pull's balance has it at a stage's usual pitch.
    gain = 10 ** (np.interp(np.log2(4000), np.log2(OCTAVES_HZ), gains_db) / 20)
    return tone * (1 + 0.3 * wander(16)) * WHISTLE * gain * level


def write(name, x, rate_hz):
    OUT.mkdir(parents=True, exist_ok=True)
    wavfile.write(OUT / f"{name}.wav", rate_hz, np.round(x.T * 32767).astype(np.int16))


def main():
    made = {(state, rpm): outdoors(cycle(rpm, throttle, charge))
            for state, (throttle, charge, speeds) in STATES.items() for rpm in speeds}
    pull_db = gains_to(made["boost", 6000].mean(0), PULL_DB)
    idle_db = gains_to(made["shut", 1500].mean(0), IDLE_DB)
    made = {key: equalised(x, (idle_db if key[0] == "shut" else pull_db) + softening_db(key[1]))
            for key, x in made.items()}
    loudest = (made["boost", 6000] ** 2).mean()
    level = 1 / np.sqrt(loudest)
    for key, x in made.items():
        power = (x ** 2).mean() / loudest
        made[key] = np.tanh(DRIVE * x * level / (power + 3e-3) ** LEVELLING)
    peak = max(np.abs(x).max() for x in made.values())
    for (state, rpm), x in made.items():
        # A Fourier resampling: exact for a periodic sound, seam and all.
        x = signal.resample(x, CYCLES * SAMPLES_PER_CYCLE, axis=1)
        x = np.clip(x * PEAK / peak, -1, 1)
        write(f"{state}_{rpm}", x, SAMPLES_PER_CYCLE * REFERENCE_RPM // 120)
        print(f"{state}_{rpm}: rms {np.sqrt((x ** 2).mean()):.3f}, peak {np.abs(x).max():.2f}, "
              f"octaves {np.round(octave_levels_db(made[state, rpm].mean(0))).astype(int)}")
    tone = whistle(pull_db, DRIVE * level * PEAK / peak)
    write("whistle", signal.resample(tone, len(tone) // 4)[None], RATE_HZ // 4)
    print(f"whistle: rms {tone.std():.3f}, peak {np.abs(tone).max():.2f}")


if __name__ == "__main__":
    main()
