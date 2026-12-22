# Plan: Super Stock, the career's last class

Status: proposed, waiting for the owner's approval. Remove this file once it
is built (or move what is left to `docs/future_improvements.md`).

## Why

Super Stock is the top of the tractor path (docs/career.md, "9. Super
Stock"). It weighs what a Pro Stock does, so more power alone would only
spin the tires more. Two things make it a class of its own:

- **Boost in stages.** Up to three pressure stages, one feeding the next:
  little at the launch, then a surge as each stage comes in. The driver has
  to keep the engine up through the launch and be ready for the surge.
- **Methanol.** No smoke, another sound, and an engine cooled by its own
  fuel: the mixture takes the place of the water pump on the pit board.

## The class (rules, ETPC 2026 ch. 3 and 12)

| | Pro Stock | Super Stock |
|---|---|---|
| Mass, hitch, wheelbase, length | 3500 kg, 0.5 m, 2.9 m, 4.0 m | the same |
| Engine | 8364 cm³, 2 valves | 10650 cm³, 2 valves (4 where the model had them) |
| Turbos | one | up to four, in at most three stages |
| Fuel | diesel | methanol or diesel (a diesel may be a two-stroke) |
| Rear tires | 650/75R32, 635 mm of tread, 5334 mm round | 30.5" or 800/65, 788 mm of tread, 5400 mm round |
| Look | stock hood and grille | the same; a stainless firewall on methanol |

## What real pulls say (ntto.nl, 2026)

- The winners' last pulls are mostly 96 to 110 m, as Pro Stock's: the sled is set
  for the class, so the power shows in the sled, not in the distance.
- The field is far less even. At the nine competition events with distances,
  18 of 86 first pulls (21 %) ended short of 80 m or on the hook, against 7 of 87
  (8 %) in Pro Stock. The results do not say why (engine, grip or line).
- Eleven tractors in the NTTO's standings, in one group.

No dyno figures were found. Published power runs from 2500 hp (Wikipedia's
minimum) to about 3500 hp; one figure for American alcohol tractors is 130
to 150 psi of boost (9 to 10 bar). The numbers below are game estimates.

## How it is built

Each step is one PR with its tests, diagrams and requirements.

### 1. Core: a turbo in stages (`tp::engine`)

Today the boost is one share (0 to 1) following the exhaust with one lag.
An engine file may list one to three stages, each with its pressure ratio,
the speed it spools over and its lag. A stage only gets going on the boost
of the one before it; the total pressure is the product of the ratios.
`State::boost` stays the total's share, so the torque, wastegate, wear,
gauge and log keep working from it. Which stages are fitted is a numbered
set in the engine file, as the tires' grades are, for the garage to sell.

- One stage must give today's results to the bit. The new state joins the
  hash, so the hashes are re-pinned once, with the runs unchanged.
- Tests: stages come in in order; more stages, more and later boost;
  lifting off costs a staged engine more time than a single turbo.
- Benchmark: the engine step, within the budget on CI's ARM runner.

### 2. Core: methanol (`tp::engine::ChargeAir`)

- The fuel evaporates in the charge air and cools it, by the model the
  water has now, but its flow follows the air, not a fixed pump. At 1.1
  MJ/kg and several times the fuel per kilo of air it cools far more than
  the water does, so the engine needs no intercooler.
- A new setting, the **mixture**: rich is cool and safe but drowns the burn,
  lean gives more power until the charge air gets hot and the wear climbs.
- `fuel = "methanol"` in the engine file, diesel by default, also tells the
  game which smoke and sound to use. Diesel engines do not change.

### 3. Data: the tire (`data/tires/super_stock_rear.toml`)

A cut 30.5L-32 within 5400 mm round. The Supersport's puller tire cannot be
reused: at 0.88 m rolling radius it is over that limit. Wider than Pro
Stock's radial, so it should hold more, most on a soft track. Its grades
follow P-44.

### 4. Data: the class

- **Engine:** 10.6 l methanol six, about 3500 hp fully built on three stages
  and 9 to 10 bar; about 1700 hp as it comes, on one stage.
- **Garage:** engine build, turbo stages (one, two, three, then bigger),
  fuel pump, wastegate, mixture, tire grades, free weight, hitch, final
  drive, custom map; wear and maintenance at the class's own rates. No
  intercooler and no water pump.
- **The rest:** class rules, clutch, drivelines, tractors, sleds, dealer
  with three models, events and seasons at promo and top, the career's
  last rung. At top the crew chief gives no advice, as in Pro Stock.
- **Pit board and log:** the mixture where the water was, the boost per stage
  in the data log, the crew chief reading "too lean" and "too rich".
- **Balance**, as every class: a new tractor around last at promo, promoted
  about half built, champion in the third top season
  (`rival_difficulty_test`, `career_sim_test`). The rivals spread wider than
  Pro Stock's, as the real results do.
- **First check, before any balancing:** Pro Stock is already short of grip
  at 3500 kg. If a Super Stock on its own tires does not clearly outpull a
  top Pro Stock on the same sled, I stop and come back to you.

### 5. Game: the look and the sound

- Three bonnets from the Blender scripts on Pro Stock's frame and cage, the
  turbos showing behind an opened grille, a stainless firewall.
- Methanol: no black smoke, a haze of heat and a pale flame at full boost.
- Sound: no diesel knock, a harder bark, and a whistle per stage that joins
  as the stage comes in. Screenshots per camera for your review.

## Requirements to add

- **P-x** Boost in stages, each fed by the one before (step 1).
- **P-x** Methanol cools its own charge air; the mixture trades power for
  heat and wear (step 2).
- **K-x** The mixture on the pit board; turbo stages in the garage (step 4).
- **C-x** Super Stock as the career's last class, promo and top (step 4).
- **U-x** A methanol engine's smoke, flame and sound (step 5).

## Open questions (with what this plan assumes)

1. **Super Stock only, or Limited Super Stock first?** Assumed Super Stock
   only, as Limited is left out for now. It could follow cheaply: one stage
   on methanol, a 100 mm restrictor, Pro Stock's tires.
2. **Methanol only, or a diesel too?** Assumed methanol only. A diesel as a
   second engine is a second engine to balance.
3. **Power:** about 3500 hp fully built? Assumed so.
4. **Engines that fail during a pull?** Assumed not: they break after a pull,
   as now. It would suit this class, and would be a step of its own for every
   class whose engine wears.

## Out of scope

- Two-stroke diesels, turbos that fail on their own, exhaust temperature.
- Checking displacement, stages or tire size in the class rules: the garage
  sells only legal parts.
