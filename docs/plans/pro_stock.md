# Plan: Pro Stock, the first Grand National class

Status: approved; steps 1 (#191), 2 (#192) and 3 (#193) built, step 4 in progress. Remove this file once it is built
(or move what is left to `docs/future_improvements.md`).

What came out differently from the plan:

- Step 1: the drag that grows with speed is the knives' (the soil they cut
  out of their grooves thrown up to the sled's speed, ρ A v², A the
  grooves' cross-section), not the pan's front: the knives' grooves are
  in the data already, the depth of soil the pan's front moves is not, so
  no new sled parameter. The stock and Sport classes' sleds carry few
  knives and change by centimetres to half a metre; the Supersport sleds,
  with their push-down's knives, by a few metres.
- Step 2: more than the Supersport 4.5 t had parts carried by name: every
  garage's "Free weight", the Sport classes' powershift. Without them the
  career simulation's Sport 4.5 t, Supersport 3.6 t and 4.5 t finished
  less built; their prize money is raised (a fifth, 15 %, and about
  double at the 4.5 t's promo, 1.8 times at its top). The 4.5 t now ends
  its third top season fully built, 4th with three wins (it never won the
  ladder's simulation before either: 71 % built, 12th).

- Step 4: one engine and one tire, as the rules allow, so the garage's
  only choice is the final drive (the one it comes with, for the engine
  as bought, or a taller pulling one). The tractor floats its front over
  most of a top pull on a track that grips, more than a top Supersport
  4.5 t, and rides its wheelie bar for at most about a fifth of it
  (`ProStockRuns.*`). Its
  pulls are not faster than the Supersport 4.5 t's (about 40 km/h at
  the most): with 3500 kg on narrower tires it is held by its grip and
  spins, its wheels at 95 to 110 km/h; the sled is the Supersport 4.5
  t's, its operator setting it for the field.
  Grip is worth the most metres on 3500 kg, so the radials' grip stages
  are dear (€ 67,500 for six): cheap, the career's player won promo
  events on a stock engine. Dealer models and the class's own colours
  (green, silver trim, polished rims) come with it, drawn as the
  Supersport's until step 5.

## Why

Pro Stock is the career's seventh class (docs/career.md, "7. Pro Stock")
and the first Grand National one: a 3500 kg tractor on an 8.36 l
two-valve diesel of about 2500 to 3000 hp, against the Supersport 4.5 t's
4500 kg and 1300 to 2000 hp. Twice the power on less weight: the tractor
rears and spins more than any class so far, so the driver's throttle,
the weights and the wheelie bar decide more of the pull, and the sled
runs faster than any sled so far. The data log and the engine settings
work as in the Supersport 4.5 t; at top level the crew chief says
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
  Nothing carries over from the Supersport 4.5 t (step 2): every part
  is bought again; only the money comes along.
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
- **The look**: a pulling tractor, not a farm one: a long, low bonnet
  with the maker's grille, the driver low between the rear wheels in a
  cage, small front wheels, the cut radials (step 5).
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

### 2. Core and data: no parts carried between classes (`tp::garage`, career)

The owner's rule: a new class is a new tractor with its own parts, so
nothing carries over from one class to the next; only from a class's
promo level to its top (the same tractor and garage, as now). Today the
garage's upgrade levels carry by name into the next class (docs/career.md,
"Each class's tractor is bought from its dealer"; the puller tires, free
weight and hitch from the Supersport 3.6 t to the 4.5 t). Remove that:
the dealer's tractor comes as stock, money is all that carries. Every
class whose balance counted on carried parts gets its prize money set
again so a new tractor still climbs (the Supersport 4.5 t's promo pays
as the 3.6 t's because those parts came along), checked with the career
simulation (`tp_pull career`); docs/career.md, its requirements (K-16 and
the career's) and `career_names_test` change with it. No class limits on
the build are needed for this: each garage offers only its class's legal
parts.

### 3. Data: the cut radial tire (`data/tires/pro_stock_radial_rear.toml`)

A 650/75R32 cut radial: 650 mm wide (635 mm of tread), its lugs cut down
to the rules' 5334 mm round (unloaded at 0.7 bar: a 0.44 m section,
0.785 m rolling radius loaded), lighter than the puller tire. Its flat
footprint and low, sharp bars bite at little slip: turning slowly it
pulls harder than the puller tire, spun fast (15 m/s of slip and more)
less, the more so on a loose track; narrower, it floats less on a soft
one (`RadialTire.*`). Drawn with the cut tread for now (step 5 draws it
as the photos show).

### 4. Data and game: the class

**The tractor is built for pulling, not a farm tractor (owner).** Pro
Stock tractors come customised, the chassis no garage part: the driver
sits low between the rear wheels, the engine is set low, the bonnet is
longer and wider (not higher) and the frame longer, so the centre of
gravity sits low and the weights go as far forward as the rules let
them. In the tractor's data: the centre of gravity about 5 to 8 cm
lower than the Supersport 4.5 t's 1.08 m, the front weights at the
rules' 4.0 m ahead of the rear axle (the 4.5 t's 3.8 m), the bonnet's
mass forward and low (the centre of gravity forward, the pitch inertia
up: the nose rises and falls more slowly, so the front is easier to
hold floating between the ground and the wheelie bar), the wheelbase at
the rules' 2.9 m. Less weight moves off the front for the same pull
(hitch and centre of gravity height over the wheelbase), and each kilo
at the front holds more.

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

As the owner's photo of a Pro Stock (ETPC) shows: a long, low, wide
bonnet reaching well past the front axle, a weight block at its nose
and a light at its front; the driver low between the rear wheels in a
roll cage standing above the fenders (no cab, no upright seat); small,
wide front wheels on a low axle under the bonnet; the cut radials,
nearly smooth, on big polished rims; one tall stack just ahead of the
cage, and the smoke of a 3000 hp engine (U-33 already scales with
power). The maker's hood and grille stay (the rules keep the stock
look). Screenshots per camera.

The exhaust (owner): a much bigger stack than the Supersport's, the
smoke very dark, almost black, blown high into the air under the
boost, and flames out of the stack when the tractor pulls hard: a red
tongue about the size of a beer bottle (20 to 25 cm), as the
commentators say. The flame is driven by the simulation (full fuel at
high boost), flickering, and gets its own requirement. Dealer models of
their own replace the Supersport's that step 4 lends the class.

## Requirements to add

- **K-x** (step 1) The sled's drag grows with its speed as the soil it
  bulldozes is brought up to speed; at rest and at a crawl it is
  unchanged.
- **K-x** (step 2) Moving up to a new class carries only the money: the
  new tractor comes stock; promo to top keeps the tractor as it is.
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
- Class limits on the build (tire width, displacement, valves, turbo
  sizes): not needed while each garage sells only legal parts.
- Limited Super Stock and Super Stock.
