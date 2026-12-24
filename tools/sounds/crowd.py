"""The crowd at a pull: its murmur, its roar, its applause, and an air horn.

Ours, no recordings: every voice is made here. A voice is a buzz at its own
pitch (a man's or a woman's, a child's now and then) shaped by the formants
of the vowel it says, spoken in syllables with pauses between words; many
of them at once, at different distances, are a crowd's murmur. Raised and
held ("hey!", "go!") they are its roar, with whistles over them. Applause is
many hands each clapping at its own pace, each clap a short burst of noise
coloured by the hands' cup. The air horn is three trumpets in a chord, as
on a horn kit, with the attack and the slight sag of a horn blown from a
can. All of it heard from the track: the far voices darker, and a short
reflection off the stands.

Run: python tools/sounds/crowd.py  (numpy and scipy, requirements.txt)
Writes app/godot/assets/sounds/crowd/{murmur,roar,applause,horn}.wav:
murmur and roar seamless loops, applause and horn played once.
"""

from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

RATE_HZ = 22050
OUT = Path(__file__).resolve().parents[2] / "app/godot/assets/sounds/crowd"
SEED = 20261224

# The loops' lengths, and the crossfade that joins each one's end to its
# start [s].
MURMUR_S = 8.0
ROAR_S = 4.0
LOOP_FADE_S = 0.5
APPLAUSE_S = 4.5
HORN_S = 1.6

# Vowels by their first three formants [Hz] (a man's; women's and
# children's are higher by FORMANT_SCALE).
VOWELS = np.array([
    [730, 1090, 2440],  # a
    [530, 1840, 2480],  # e
    [270, 2290, 3010],  # i
    [570, 840, 2410],  # o
    [300, 870, 2240],  # u
    [660, 1720, 2410],  # ae
])
FORMANT_SCALE = {"man": 1.0, "woman": 1.17, "child": 1.3}
PITCH_HZ = {"man": (85, 125), "woman": (165, 220), "child": (240, 300)}
# A talking crowd: how many voices, how fast they speak [syllables/s], how
# much of the time a voice is quiet between words, and a roaring one.
MURMUR_VOICES = 70
ROAR_VOICES = 90
SYLLABLES_HZ = (3.5, 6.0)
PAUSE_SHARE = 0.45
ROAR_PITCH_UP = 1.5
# Whistles over the roar: how many, their pitch and warble [Hz].
WHISTLES = 3
WHISTLE_HZ = (1300, 2000)
WHISTLE_WARBLE_HZ = 6.0
# Applause: hands, their pace [claps/s], a clap's decay [s] and colour [Hz].
HANDS = 120
CLAP_HZ = (3.0, 6.0)
CLAP_DECAY_S = 0.009
CLAP_BAND_HZ = (450, 1600)
# Heard across the track the claps lose their crack above this [Hz].
CLAP_TOP_HZ = 2000.0
# The horn's chord [Hz], its attack and release [s], and how far it sags.
HORN_CHORD_HZ = (233.0, 294.0, 349.0)
HORN_ATTACK_S = 0.04
HORN_RELEASE_S = 0.12
HORN_SAG = 0.015
# Heard from the track: voices from this far to this far, darker with
# distance (a low-pass from FAR_LOWPASS_HZ at the farthest), and the stands'
# reflection after this long and this loud [m, Hz, s].
DISTANCE_M = (8.0, 60.0)
FAR_LOWPASS_HZ = 900.0
NEAR_LOWPASS_HZ = 2600.0
ECHO_S = 0.045
ECHO_SHARE = 0.25
# The crowd's body: the low of many voices together, felt more than
# heard, as a share of the voices' level, and its band [Hz].
BODY_SHARE = 0.35
BODY_HZ = (60.0, 400.0)
# The formants' sharpness (Q): broad, so no voice rings.
FORMANT_Q = 3.5
# Each file's peak, as a share of full scale.
PEAK = 0.8

rng = np.random.default_rng(SEED)


def lowpass(x: np.ndarray, hz: float, order: int = 2) -> np.ndarray:
    return signal.sosfilt(signal.butter(order, hz, "low", fs=RATE_HZ, output="sos"), x)


def bandpass(x: np.ndarray, low_hz: float, high_hz: float, order: int = 2) -> np.ndarray:
    sos = signal.butter(order, [low_hz, high_hz], "band", fs=RATE_HZ, output="sos")
    return signal.sosfilt(sos, x)


def resonator(x: np.ndarray, hz: float, q: float) -> np.ndarray:
    b, a = signal.iirpeak(hz, q, fs=RATE_HZ)
    return signal.lfilter(b, a, x)


def kind_of_voice() -> str:
    return rng.choice(["man", "woman", "child"], p=[0.62, 0.33, 0.05])


def glottal(n: int, pitch_hz: np.ndarray) -> np.ndarray:
    """A voice's buzz: a sawtooth at the pitch, softened, with breath in it."""
    phase = np.cumsum(pitch_hz / RATE_HZ) % 1.0
    buzz = lowpass(1.0 - 2.0 * phase, 700.0, 2)
    return buzz + 0.08 * lowpass(rng.standard_normal(n), 1500.0)


def syllables(n: int, rate_hz: float, pause_share: float) -> tuple[np.ndarray, np.ndarray]:
    """When a voice speaks (an envelope) and which vowel each syllable is."""
    envelope = np.zeros(n)
    vowel = np.zeros(n, dtype=int)
    at = int(rng.uniform(0.0, 1.0) * RATE_HZ)
    while at < n:
        if rng.uniform() < pause_share / 4.0:  # between words
            at += int(rng.uniform(0.2, 0.8) * RATE_HZ)
            continue
        length = int(RATE_HZ / rate_hz * rng.uniform(0.7, 1.3))
        end = min(at + length, n)
        shape = np.sin(np.linspace(0.0, np.pi, end - at)) ** 0.7
        envelope[at:end] = shape * rng.uniform(0.6, 1.0)
        vowel[at:end] = rng.integers(len(VOWELS))
        at = end
    return envelope, vowel


def voice(n: int, raised: bool) -> np.ndarray:
    """One person: speaking, or (raised) shouting and holding it."""
    kind = kind_of_voice()
    pitch = rng.uniform(*PITCH_HZ[kind]) * (ROAR_PITCH_UP if raised else 1.0)
    # Speech rises and falls; a shout swells and holds.
    drift = 1.0 + 0.08 * np.sin(2 * np.pi * rng.uniform(0.2, 0.6) * np.arange(n) / RATE_HZ
                                + rng.uniform(0, 2 * np.pi))
    buzz = glottal(n, pitch * drift)
    if raised:
        envelope, vowel = syllables(n, rng.uniform(0.8, 1.6), 0.15)
        vowel[:] = rng.choice([0, 1, 3])  # "aah", "hey", "go"
    else:
        envelope, vowel = syllables(n, rng.uniform(*SYLLABLES_HZ), PAUSE_SHARE)
    scale = FORMANT_SCALE[kind]
    out = np.zeros(n)
    for v in np.unique(vowel):
        part = np.where(vowel == v, buzz, 0.0)
        for k, formant in enumerate(VOWELS[v] * scale):
            out += resonator(part, formant, FORMANT_Q) / (k + 1) ** 1.5
    return out * envelope


def heard_from_track(x: np.ndarray, distance_m: float) -> np.ndarray:
    """A voice this far off: quieter, darker."""
    far = (distance_m - DISTANCE_M[0]) / (DISTANCE_M[1] - DISTANCE_M[0])
    cutoff = NEAR_LOWPASS_HZ * (FAR_LOWPASS_HZ / NEAR_LOWPASS_HZ) ** far
    return lowpass(x, cutoff) * DISTANCE_M[0] / distance_m


def with_echo(x: np.ndarray) -> np.ndarray:
    delay = int(ECHO_S * RATE_HZ)
    out = x.copy()
    out[delay:] += ECHO_SHARE * lowpass(x, 1500.0)[:-delay]
    return out


def crowd(seconds: float, voices: int, raised: bool) -> np.ndarray:
    n = int((seconds + LOOP_FADE_S) * RATE_HZ)
    out = np.zeros(n)
    for _ in range(voices):
        out += heard_from_track(voice(n, raised), rng.uniform(*DISTANCE_M))
    # The crowd's bed: the voices too many and far to tell apart.
    bed = bandpass(rng.standard_normal(n), 120.0, 900.0)
    out += 0.08 * np.std(out) / np.std(bed) * bed
    body = bandpass(rng.standard_normal(n), *BODY_HZ)
    out += BODY_SHARE * np.std(out) / np.std(body) * body
    return with_echo(out)


def whistles(n: int) -> np.ndarray:
    out = np.zeros(n)
    t = np.arange(n) / RATE_HZ
    for _ in range(WHISTLES):
        start = rng.uniform(0.0, n / RATE_HZ - 1.0)
        length = rng.uniform(0.5, 1.4)
        pitch = rng.uniform(*WHISTLE_HZ) * (1.0 + 0.02 * np.sin(2 * np.pi * WHISTLE_WARBLE_HZ * t))
        envelope = np.clip(np.minimum(t - start, start + length - t) / 0.08, 0.0, 1.0)
        out += np.sin(2 * np.pi * np.cumsum(pitch) / RATE_HZ) * envelope
    return heard_from_track(out, rng.uniform(15.0, 40.0))


def seamless(x: np.ndarray, seconds: float) -> np.ndarray:
    """Loop `seconds` of x: what plays on past the end fades over the start."""
    n = int(seconds * RATE_HZ)
    fade = len(x) - n
    ramp = np.linspace(0.0, 1.0, fade)
    out = x[:n].copy()
    out[:fade] = out[:fade] * ramp + x[n:] * (1.0 - ramp)
    return out


def applause(seconds: float) -> np.ndarray:
    n = int(seconds * RATE_HZ)
    out = np.zeros(n)
    clap_n = int(8 * CLAP_DECAY_S * RATE_HZ)
    decay = np.exp(-np.arange(clap_n) / (CLAP_DECAY_S * RATE_HZ))
    # Everyone starts within a moment and claps on, slowing and stopping
    # one by one.
    for _ in range(HANDS):
        pace = rng.uniform(*CLAP_HZ)
        stops = rng.uniform(0.5, 1.0) * seconds
        colour_hz = rng.uniform(*CLAP_BAND_HZ)
        clap = bandpass(rng.standard_normal(clap_n) * decay, colour_hz * 0.6, colour_hz * 1.4, 1)
        level = DISTANCE_M[0] / rng.uniform(*DISTANCE_M)
        at = rng.uniform(0.0, 0.35)
        while at < stops:
            i = int(at * RATE_HZ)
            out[i:i + clap_n] += clap[: n - i] * level * rng.uniform(0.7, 1.0)
            at += 1.0 / pace * rng.uniform(0.9, 1.1) * (1.0 + 0.4 * at / seconds)
    fade = np.clip((seconds - np.arange(n) / RATE_HZ) / 1.0, 0.0, 1.0)
    return with_echo(lowpass(out * fade, CLAP_TOP_HZ))


def horn(seconds: float) -> np.ndarray:
    n = int(seconds * RATE_HZ)
    t = np.arange(n) / RATE_HZ
    # A can's pressure falls as it blows: the pitch sags a little.
    sag = 1.0 - HORN_SAG * t / seconds
    out = np.zeros(n)
    for hz in HORN_CHORD_HZ:
        phase = np.cumsum(hz * sag) / RATE_HZ % 1.0
        out += 1.0 - 2.0 * phase
    out = lowpass(out, 1600.0)
    envelope = np.clip(np.minimum(t / HORN_ATTACK_S, (seconds - t) / HORN_RELEASE_S), 0.0, 1.0)
    return with_echo(heard_from_track(out * envelope, 25.0))


def write(name: str, x: np.ndarray) -> None:
    x = x / np.max(np.abs(x)) * PEAK
    OUT.mkdir(parents=True, exist_ok=True)
    wavfile.write(OUT / f"{name}.wav", RATE_HZ, (x * 32767).astype(np.int16))
    print(f"{name}.wav: {len(x) / RATE_HZ:.1f} s")


def main() -> None:
    write("murmur", seamless(crowd(MURMUR_S, MURMUR_VOICES, False), MURMUR_S))
    roar = crowd(ROAR_S, ROAR_VOICES, True)
    roar += 0.12 * np.std(roar) * whistles(len(roar)) / 0.5
    write("roar", seamless(roar, ROAR_S))
    write("applause", applause(APPLAUSE_S))
    write("horn", horn(HORN_S))


if __name__ == "__main__":
    main()
