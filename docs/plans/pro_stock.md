# Plan: Pro Stock, the first Grand National class

Status: proposed, waiting for the owner's approval. Remove this file once
it is built (or move what is left to `docs/future_improvements.md`).

## Why

Pro Stock is the career's seventh class (docs/career.md, "7. Pro Stock")
and the first Grand National one: a 3500 kg tractor on an 8.36 l
two-valve diesel of about 2500 to 3000 hp, against the Supersport 4.5 t's
4500 kg and 1300 to 2000 hp. Twice the power on less weight: the tractor
rears and spins more than any class so far, so the driver's throttle,
the weights and the wheelie bar decide more of the pull, and the sled
runs faster than any sled so far. The data log and the engine settings
carry over from the Supersport 4.5 t; at top level the crew chief says
only what they see (`crew_advice = false`).

## The class (rules)

ETPC 2026 ch. 4 and ch. 12 (docs/career.md, "7. Pro Stock"). What the
game uses, against the Supersport 4.5 t:

| | Supersport 4.5 t | Pro Stock |
|---|---|---|
| Mass | 4500 kg | 3500 kg |
| Engine | 8364 cm³ at 3200 rpm or 9000 cm³ at 2700 rpm, 4 valves | 8364 cm³ (down to 2 % less), OEM head, 2 valves |
| Turbo | one, 4.8" inducer | one, 5.1" compressor wheel |
| Fuel pump | free, 2 elements a cylinder | one, 1 element a cylinder |
| Rear tires | 30.5L-32 puller tires (775 mm) | radials, at most 650/75R32, 620/75R34 or 580/70R38, 635 mm of tread |
| Look | farm tractor | the maker's hood and grille where they put them |
| Levels (game) | promo, top | promo, top (the NTTO's groups II and I; no relegation) |

## What the player sees

- **A new tractor from the class's dealer**, as every class: its own
  engine (the 8.36 l two-valve), radial tires, final drives and turbo.
  Free weight and the hitch carry over by name (as from 3.6 t to 4.5 t);
  the Supersport puller tires do not: too wide for the class (step 2
  checks it).
- **The radial tire**: a cut 650/75R32, narrower and lighter than the
  puller tire, grip building more quickly with slip but less of it at
  full spin; the farm tire's tread drawn, cut.
- **Garage**: the Supersport 4.5 t's kinds of parts at Pro Stock's
  ranges (engine build, turbo, intercooler, fuel pump, wastegate, water
  pump, governor, tire grip, free weight, hitch, final drive), with the
  engine's wear and maintenance. The engine settings on the pit board and
  the data log as in the 4.5 t.
- **The crew chief** advises at promo; at top they say only what they
  see (open question 2).
- **The look**: the tractor keeps a stock hood and grille (a Kenney model
  or the existing tractor's body, CC0 only), the cut radials drawn
  narrower.
- Pulls of about 80 to 100 m, full pulls at some events (ntto.nl 2026).

## How it is built

Each step is one PR with its tests, diagrams and requirements.

### 1. Core: sled drag that grows with speed (`tp::sled`), shared

The pan's drag does not depend on speed today
(docs/future_improvements.md, "Speed-dependent pan resistance"). A
Supersport 4.5 t full pull already averages about 30 km/h; a Pro Stock
runs faster, and without a speed term the sled cannot tell a fast tractor
from a slow one with the same grip. The model: the soil the pan and its
knives bulldoze into the berm must be brought up to the sled's speed, a
momentum flux, F = c · ρ_soil · w_pan · d · v² (ρ_soil the soil's bulk
density, w_pan the pan's width, d the depth of soil it moves, c a shape
factor in `data/sleds/`). With a 2.5 m pan moving 5 cm of 1600 kg/m³
soil: about 0.8 kN at 2 m/s (a farm stock tractor, unchanged), 20 kN at
10 m/s. It adds to the pan's drag, which stays stiff and stable as now
(the linearised step). It applies to every sled, so every class is
rebalanced and the hashes re-pinned in this PR.

- Tests: drag rises with speed (monotone), vanishes at rest, the
  breakaway unchanged; a stock class pull moves by less than 0.5 m.
- Benchmark: the sled step's cost (one multiply-add's worth).
- The governor's worth (future_improvements, "The governor gives speed,
  not metres") may change with it: noted, not tuned.

### 2. Core and data: class limits on the build (`rules::ClassRules`)

The class rules check mass, PTO power, engine speed and hitch height
only; everything else is legal because the garage only offers legal
parts. Moving up by name now carries a part that breaks the next class
(the 780 mm puller tires into Pro Stock). Add, as optional limits in the
class file, what the simulation knows about the part: the rear tire's
section width and rim, and the engine's displacement (already in
`engine::Params::displacement_m3`). `rules::check` reports each; a part
carried into a class where it is illegal is dropped (the dealer's stock
part fitted instead) and the garage says so. Valves, pump elements and
the turbo's wheel sizes are not modelled; they stay in the data's
comments.

### 3. Data: the cut radial tire (`data/tires/pro_stock_radial_rear.toml`)

A 650/75R32 cut radial (635 mm tread, about 0.86 m rolling radius), from
the farm tire's parameters (`supersport_farm_rear.toml`) narrower and
cut: grip quicker with slip, less at full spin than the puller tire. A
test that it is legal in Pro Stock and the puller tire is not. The game
draws it with the farm tread, cut.

### 4. Data and game: the class

The class rules file, the 8.36 l two-valve engine (a game estimate:
about 2500 hp fully built on the stock turbo, 3000 hp on the top one;
breathing less per revolution than the four-valve, more boost), its
clutch, drivelines, tractors (player's stock, rivals'), sleds, tracks
reused, garage and dealer, events and seasons at promo and top, the
career's seventh rung. The engine's wear reuses the 4.5 t's model at
Pro Stock's rates. Top's season sets `crew_advice = false`. Balanced
as every class: a new tractor around last at promo, a fully built one
winning top (`rival_difficulty_test`), the career simulation's
seasons, pulls of about 80 to 100 m.

### 5. Game: the look

The stock hood and grille, the cut radials, the stack and smoke of a
3000 hp engine (U-33 already scales with power). Screenshots per camera.

## Requirements to add

- **K-x** (step 1) The sled's drag grows with its speed as the soil it
  bulldozes is brought up to speed; at rest and at a crawl it is
  unchanged.
- **R-x** (step 2) A class may limit the rear tires' width and rim and
  the engine's displacement; a tractor over them may not compete, and a
  part carried into a class where it is illegal is replaced by the
  dealer's.
- **C-x** (step 4) Pro Stock as the career's seventh class, promo and
  top, the crew chief silent on advice at top.

## Open questions (with what this plan assumes)

1. **Power**: about 2500 hp fully built on the stock turbo, 3000 hp on
   the top one? Assumed so (docs/career.md's range).
2. **The crew chief's silence**: at top only, or at both levels?
   Assumed top only, so promo still teaches the settings.
3. **Speed drag shape**: v² from the soil's momentum, as above, rather
   than a tuned table? Assumed v².
4. **Rebalancing all classes** in step 1 is a sizeable PR on its own;
   acceptable before Pro Stock's data? Assumed yes.

## Out of scope

- Relegation (groups II and I); the NTTO's twelve-in-group-I rule.
- Checking valves, pump elements and turbo wheel sizes.
- Limited Super Stock and Super Stock.
