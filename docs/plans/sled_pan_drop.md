# Plan: the sled's pan drop and push-down, and wheelspin on wet ground

## Why

A saved pull (4.5 t Promo, 14 t box, wet heavy clay) and the owner's feel:
the first 30–40 m are too heavy, and the engine seldom gets to its rated
speed before the sled bites.

- The Supersport sleds hold no part of the pan up (`pan_held_share` 0), so
  the pan carries weight, friction and knives from the first metre: about
  25–34 kN of drag at 5–15 m.
- The tires hold the engine down at 50–70 % slip. The puller tire's grip
  rises with slip speed up to its peak near 15 m/s, so more wheelspin
  never lets the engine flare.

Real sleds (JP Pulling, "Sled Basics 101") work like this: the pan's back
is held up hydraulically, so the sled rides on its rear wheels. When the box
passes a trip bolt that the operator sets, the pan drops and digs in. When
the box reaches the front, the push-down cylinders come on, up to lifting
the rear wheels.

## Steps (one PR, each a commit with tests)

1. **Pan held up until the trip point (core `sled`).** Replace
   `pan_held_share` with a trip point fixed on the sled, at a share of the
   box's travel from the back (`pan_trip_share`, about 0.6). The distance
   pulled when the pan drops follows from the box gear (the box reaches the
   trip point sooner in a faster gear). Before the trip the rear wheels carry the
   pan's back and only the pan's front rests on the track, with no knives
   in the soil. After the trip the pan's load ramps in over `pan_drop_m`
   (about 1 m, a short ramp so the step stays stable). Physics test: drag
   is continuous, and drag after the trip is greater than drag before it.
2. **Push-down at the box's end.** Instead of `pushdown_start_m`, the
   push-down starts when the box reaches the front of its travel (set by
   the box gear). It ramps up over `pushdown_ramp_m` to a share that can
   reach the whole sled, so the rear wheels lift and carry nothing (the
   wheel load is clamped at 0). Remove `pushdown_most_pan_share` or let it
   reach 1.
3. **The operator's settings in data:** box gear and box start position
   (the start stops); the trip point is part of the sled. The sled operator in events uses them in
   place of today's push-down distance.
4. **Wheelspin on wet ground (core `tire`).** Moist soil smears sooner:
   scale the puller tire's `fall_speed_m_s` down with moisture, so on wet
   clay the grip drops past a lower slip speed and the engine can flare.
   Physics test: the grip peak moves to a lower slip speed as moisture rises.
   Only if a rebalance after steps 1–3 still shows the engine held down.
5. **Rebalance every class.** All sled files (light, Sport 2.5/4.5 t,
   Supersport 3.6/4.5 t) and the rivals' bands and season sims, as was done
   for #168. Re-pin all hashes (tests, `tp_pull --hash`, Godot runs).
6. **Game and docs.** Data log: pan load and wheel load columns. The scene
   shows the pan's back in the air until it drops; the trip point itself
   is not shown. Requirements (sled entries), the sled class and
   sequence diagrams, `docs/future_improvements.md`.

## Decided

- The trip point is fixed on the sled, about 60 % of the box's travel from
  the back; where the pan drops on the track depends on the box gear.
- The player sees only the pan's back lifted, then down; not the trip
  point.
- The push-down comes on when the box reaches the front of its travel.
