# Plan: the track decides how grip holds up at high wheelspin

## Why

A top Supersport 4.5 t runs its wheels at 80 to 95 km/h on most tracks
(towards 100 km/h on "snelle klei", a fast, hard-dried clay) with 50 to
60 % slip. In the game the puller tire's grip keeps rising with slip speed
up to about 15 m/s on every track, so it holds the engine down near
60 km/h at the wheels everywhere.

What the owner's sources say: past the peak (20 to 35 % slip) more
wheelspin adds less and less pull, and how much less depends on the
track more than on the tire:

- A tough, heavy clay holds together: the grip holds up at high slip, the
  sled pulls hard, and teams gear a little shorter to stay on torque.
- A loose track (sand, a loose top layer) lets the wheels spin up easily,
  and the grip falls away faster as the bars mill through the loose layer
  and throw it out.

## Steps (one PR, each a commit with tests)

1. **Soil: how grip holds up at slip speed (core `tire`/`soil`).** The
   fall of grip past the tire's peak slip speed scales with the soil's
   cohesion (clay share, compaction, moisture): on a cohesive track it
   falls slowly, on a loose one quickly. The tire keeps its own curve
   (spin-up, peak); the track sets how fast it falls. Physics tests: on a
   loose track the grip at 25 m/s of slip is clearly below the peak, on a
   tough clay close to it; grip never rises past the peak.
2. **Final drives for the higher wheel speeds.** Every class's pulling
   drive reworked so a top tractor's wheels reach the class's real speeds
   (Supersport 4.5 t: 80 to 95 km/h, up to 100 on fast clay) at rated
   speed in its pulling gears.
3. **Planetary hub reduction**, only where it matters: a component
   tractor's final reduction sits in the wheel hubs, so the axle shafts
   carry less torque and spin faster; for the simulation that changes the
   driveline's inertia as seen at the wheels. Modelled only if it changes
   the pull noticeably; otherwise noted in `docs/future_improvements.md`.
4. **Rebalance every class** (rivals, sleds, season sims) and re-pin the
   hashes, after the sled changes on this branch.

## Open points for the owner

- Which classes are component tractors (with hub reduction)?
- Is "snelle klei" our dry hard clay track (`dry_hard_clay.toml`)?
