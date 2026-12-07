# Plan: engine wear, breakage and maintenance (Supersport 4.5 t first)

Status: approved; the open questions answered (below).
Remove this file once it is built (or move what is left to
`docs/future_improvements.md`).

## Why

The Supersport 4.5 t is now a 3.6 t with more power. Its lesson is tuning
during an event (`supersport_4500.md`); reliability puts a price on that
tuning: an aggressive pit-board setting pulls further but wears the
engine, and a worn engine can break. Between events the player decides
how much maintenance to pay for. Pro Stock (open rpm) and Super Stock
(turbo stages, water) build on the same model later.

## The model (core, `tp::engine::Wear`, plain data)

- **Stress per pull**, from what the run did, not from the knobs
  directly, so the data log shows where it came from:
  - revs above the rated speed (time above, how far above);
  - cylinder pressure, from torque at boost above the engine's design
    boost (the turbo and fuel settings);
  - exhaust temperature, from charge air temperature and fuel (the
    charge-air model already gives the charge temperature; a simple
    exhaust-temperature estimate on top);
  - water: too little at high boost costs, more costs power instead.
- **Wear** 0 (fresh) to 1 (worn out), summed over pulls (stress ×
  a per-engine durability, from the engine's data). Each run's stress is
  deterministic.
- **Breakage** at the end of each pull: a chance from wear and that
  pull's stress, drawn from the event's seeded random stream (replays and
  hashes stay exact). A break ends the pull where the tractor stands
  (as in a real pull; the distance counts). Before the tractor's next
  pull the engine is rebuilt (the rebuild's cost, wear back to 0), at the
  track if need be. The part that
  broke is named (head gasket, piston, turbo, rod) by which stress was
  highest.
- **Mid-pull failure** (the engine dies on the track): later, if wanted;
  first only after the pull.

## Maintenance (garage, between events)

One maintenance, done in stages: the player picks how far to go, and
each stage further costs more and takes off more wear, never all of it.
Stages combine: the deepest picked includes the ones before it.

| Up to stage | Takes off (of the wear) | Cost (4.5 t, game euros) |
|---|---|---|
| Oil and filters | 15 % | low |
| Valves and injectors | 35 % | medium |
| Head off: gaskets, liners | 60 % | high |
| Overhaul: bearings, rings, pistons | 85 % | very high |

As often as the player pays, between events. A **full reset** comes only from
repairing a breakage (a rebuild of the broken engine, costly) or buying
a **new engine** (dearest). Costs and shares in `data/garages/`.

## What the player sees

- Garage: an engine-health bar (wear, coloured green to red, no number), the maintenance stages with their
  cost and effect, and after a breakage the rebuild or a new engine.
- Pit board: next to each setting, its risk (low / medium / high) for the
  next pull, from the stress that setting would add.
- Data log: the stress per section (revs, boost, charge and exhaust
  temperature), so the player sees what wore it.
- Result screen: wear before and after the pull; on a breakage, what
  broke.

## Rivals

Rivals wear and break by the same model (shared physics, R-rules): a
rival's driver style sets how aggressive its settings are. A few
breakages per season at the top level, fewer at promo. The field's
spread and the RivalDifficulty expectations are rechecked.

## Steps (one PR each)

1. Core: `Wear`, stress from a run, breakage draw; engine data
   (durability, rated stress limits); unit tests (monotonic in revs,
   boost, temperature; deterministic draw).
   Built simpler than the model above: the heat stress is the charge
   air's temperature over a limit (no exhaust-temperature estimate yet,
   and only engines with a charge air model have it), the water's cost
   stays in the charge air model (drowned torque) and wears nothing, and
   the parts are bearings, rod, head gasket and piston (no turbo yet).
   Exhaust temperature, water wear and a turbo failure are deferred to
   the Super Stock's turbo stages. The stress is not hashed in step 1;
   step 2 hashes the wear and breakages it decides.
2. Event and season: wear carried across pulls and events, a breakage
   ends the pull and the engine is rebuilt before the next (answer 1);
   rivals' wear; the wear and breakages hashed in the event's log. The
   rev limit became a fixed speed per engine (a governor set higher
   wears more), and the season tool prints the breakages and the mean
   wear per pull.
3. Garage: maintenance stages, rebuild and new engine; career save.
   Each engine keeps its own wear in the career; the season takes the
   player's at each event's start and hands it back with the rebuilds
   paid. The rivals do not maintain yet (step 5 balances them); the game's
   garage screen for it is step 4.
4. Game: health bar, risk on the pit board, stress in the data log,
   breakage on the result screen; `flow_test.gd`.
   Built: the health bar in the workshop, on the pit board and on the
   result (before and after, or what broke); the garage's maintenance
   view (stages, a new engine; between events only, and a new engine only
   for a worn one); the data log's Wear page (the pull's wear so far, a
   new log channel). The risk per setting waits for the pit board's engine
   settings (Supersport plan, step 4), which do not exist yet
   (`docs/future_improvements.md`).
5. Balance: a season's breakages and money; requirements and docs.

## Answers (owner)

1. A breakage ends the pull (its distance counts); the engine is
   rebuilt before the tractor's next pull.
2. One maintenance, in stages that combine; as often as paid for.
3. Wear as a coloured bar.
4. Pro Stock and Super Stock reuse this model.
