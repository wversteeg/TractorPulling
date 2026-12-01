#!/usr/bin/env python3
"""Summarise a pull saved from the game's data log ("Save", RunSave).

    scripts/run_summary.py pull_2026-12-01_20-15-03.json

Prints where and how it was pulled, the result, the tractor's setup and,
per section of the track, the speeds, wheelspin, engine and the power that
reached the sled, the weight on each axle and the nose's pitch.
"""

import json
import math
import sys

KMH_PER_M_S = 3.6
W_PER_METRIC_HP = 735.49875
PA_PER_BAR = 100000.0
RPM_PER_RAD_S = 60.0 / (2.0 * math.pi)
SECTIONS = [(0.0, 10.0), (10.0, 30.0), (30.0, 60.0), (60.0, 90.0), (90.0, 1000.0)]


def mean(values):
    return sum(values) / len(values) if values else 0.0


def main(path):
    with open(path, encoding="utf-8") as file:
        save = json.load(file)
    if save.get("format") != "tractor-pulling-run":
        sys.exit(f"{path}: not a saved pull")
    context = save.get("context", {})
    result = save.get("result", {})
    setup = save.get("setup", {})
    tractor = setup.get("tractor", {})
    engine = tractor.get("engine", {})
    chassis = tractor.get("chassis", {})
    tire = tractor.get("rear_tire", {})
    driveline = tractor.get("driveline", {})
    sled = setup.get("sled", {})
    print(f"{context.get('title', '')}: {context.get('class_name', '')} "
          f"{context.get('level_name', '')}, {'practice' if context.get('practice') else 'event'}, "
          f"layout {setup.get('layout', '')}; build {save.get('build', '')} on {save.get('platform', '')}")
    print(f"result: {result.get('distance_m', 0):.2f} m, {result.get('ending', '')}, "
          f"{result.get('time_s', 0):.1f} s; hash {save.get('state_hash', '')}")
    torque = engine.get("full_load_torque_nm_by_omega_rad_s", {})
    peak_w = max((t * w for w, t in zip(torque.get("x", []), torque.get("y", []))), default=0.0)
    print(f"engine: peak {peak_w / W_PER_METRIC_HP:.0f} hp on its curve at full boost, rated "
          f"{engine.get('rated_omega_rad_s', 0) * RPM_PER_RAD_S:.0f} rpm, cut "
          f"{engine.get('high_idle_omega_rad_s', 0) * RPM_PER_RAD_S:.0f} rpm, boost "
          f"{engine.get('full_boost_pressure_pa', 0) / PA_PER_BAR:.1f} bar")
    print(f"driveline: final {driveline.get('final_drive_ratio', 0)}, gears "
          f"{driveline.get('gear_ratios', [])}; rear tires: grip {tire.get('traction_limit', 0):.3f}, "
          f"radius {tire.get('radius_m', 0)} m")
    weights = chassis.get("ballast_mass_kg", 0)
    print(f"chassis: {chassis.get('mass_kg', 0):.0f} kg, {weights:.0f} kg free weights at "
          f"{chassis.get('ballast_position', 0):.2f} ({weights * chassis.get('ballast_position', 0):.0f} kg "
          f"in front), hitch {chassis.get('hitch_height_m', 0):.2f} m")
    print(f"sled: box {sled.get('box_mass_kg', 0):.0f} kg, push-down from "
          f"{sled.get('pushdown_start_m', 0):.0f} m, {sled.get('knives', 0)} knives")
    frames = save.get("frames", {})
    print(f"frames: {len(frames.get('elapsed_ns', []))}, restarts "
          f"{frames.get('kind', []).count('restart')}")
    log = save.get("log", {})
    n = len(log.get("time_s", []))
    if n == 0:
        print("no log")
        return
    weight_n = log.get("tractor_weight_n", 1.0)
    print(f"\n{'section':>10} {'ground':>7} {'wheels':>7} {'slip%':>6} {'rpm':>6} {'boost':>6} "
          f"{'eng hp':>7} {'sled hp':>7} {'front%':>7} {'rear%':>6} {'bar%':>5} {'pitch':>6} {'thr%':>5}")
    for low, high in SECTIONS:
        idx = [i for i in range(n) if low <= log["pulled_m"][i] < high]
        if not idx:
            continue

        def at(key, scale=1.0):
            return mean([log[key][i] * scale for i in idx])

        print(f"{low:>4.0f}-{min(high, 130):<4.0f}m {at('ground_speed_m_s', KMH_PER_M_S):>7.1f} "
              f"{at('wheel_speed_m_s', KMH_PER_M_S):>7.1f} {at('slip_ratio', 100):>6.0f} "
              f"{at('engine_omega_rad_s', RPM_PER_RAD_S):>6.0f} {at('boost_pa', 1 / PA_PER_BAR):>6.2f} "
              f"{at('engine_power_w', 1 / W_PER_METRIC_HP):>7.0f} "
              f"{at('drawbar_power_w', 1 / W_PER_METRIC_HP):>7.0f} "
              f"{at('front_axle_load_n', 100 / weight_n):>7.1f} {at('rear_axle_load_n', 100 / weight_n):>6.1f} "
              f"{at('wheelie_bar_load_n', 100 / weight_n):>5.1f} {math.degrees(at('pitch_rad')):>6.1f} "
              f"{at('throttle', 100):>5.0f}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
