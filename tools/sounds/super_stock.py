"""The Super Stock's sound: loops cut from recordings of one engine.

Both supplied by the game's owner and not in the repository (see
app/godot/assets/sounds/README.md): a pull, which idles, is revved twice,
pulls up to 6000 rpm and lets off; and a folder of the engine held at steady
speeds (HELD), and its turbos blowing off. Under full power the game plays
loops cut from the pull; idling, revving up and letting off, the held speeds
(the pull passes those too quickly: a loop of a second's worth of pieces, each
a little brighter or louder than the last, throbs as it comes round).

The firing's pitch is followed through the pull, by its harmonics; the
cutting itself is cut_loops.py's.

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

from cut_loops import ByCrank, cut_held, loop, read, write
from engine_model import RATE_HZ, SOUNDS

FOLDER = SOUNDS / "super_stock"
SEED = 4
# Following the firing's pitch: the window and step [samples], the pitches
# tried [Hz], how many of them it may move a step, and what each costs.
WINDOW = 8192
HOP = 240
PITCHES_HZ = np.geomspace(50, 330, 400)
MOVE = 5
MOVE_COST = 0.3
# Where the recording holds a known speed: from, to [s], pitch, within [Hz].
KNOWN = ((0, 5.2, 60, 5), (20, 26, 298, 14), (34.5, 37, 60, 5))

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


def main(pull_path, held_path):
    random = np.random.default_rng(SEED)
    sides = read(pull_path)
    pull = ByCrank(sides, *firing_pitch(sides.mean(0)))
    for speed, where in PULLING.items():
        write(FOLDER, f"boost_{speed}", loop(pull, *where, random), PULLING_RMS)
    cut_held(held_path, HELD, FOLDER, random)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], Path(sys.argv[2]))
