# Plan: Super Stock, the career's last class

Status: steps 1 to 4 and step 5's look are built; its sound is left.
The class's centre of gravity is 30 cm further forward than the Pro
Stock's, on the same 400 kg of weights (owner, step 4). Remove this file once it
is built (or move what is left to `docs/future_improvements.md`).

## Why

Super Stock is the top of the tractor path (docs/career.md, "9. Super
Stock"). It weighs what a Pro Stock does, so more power alone would only
spin the tires more. Two things make it a class of its own:

- **Boost in stages.** Up to three pressure stages, one feeding the next:
  little at the launch, then a surge as each stage comes in. The driver has
  to keep the engine up through the launch and be ready for the surge.
- **Methanol.** No black smoke, only a pale haze, another sound, and an engine cooled by its own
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

No dyno figures were found, so the numbers are estimates.

## What the class should do (owner)

The targets for steps 3 and 4, on a European clay track:

| | Target |
|---|---|
| Power | 3500 to 4500 hp, the very top 4500 to 5000 hp |
| Boost | 8 to 12 bar in three stages, no intercooler |
| Engine speed in a pull | 5000 to 6000 rpm and a little over |
| Slip | 0.55 to 0.75, over 0.80 breaking loose or on a loose top layer |
| ... on dry hard clay, the middle of the track | 0.50 to 0.65 |
| ... on heavy or wet clay and clay-sand | 0.65 to 0.80 |
| Wheel speed | 90 to 120 km/h, the tractor at 35 to 55 km/h |
| Wrong | hanging at 0.85 to 0.90 without getting on; under about 0.45 on a normal clay track |

## How it is built

Each step is one PR with its tests, diagrams and requirements.

### 1. Core: a turbo in stages (`tp::engine`)

Today the boost is one share (0 to 1) following the exhaust with one lag.
An engine file may list one to three stages, each with its pressure ratio,
the speed it spools over and its lag. A stage only gets going on the boost
of the one before it; the total pressure is the product of the ratios.
`State::boost` stays the total's share, so the torque, wastegate, wear,
gauge and log keep working from it. `engine::with_turbo_stages` takes stages
off again, for the garage to sell them one at a time (step 4).

- One turbo gives today's results to the bit. The stages' state is hashed only
  where there is any, so no hash changes.
- Tests: stages come in in order; more stages, more and later boost;
  lifting off costs a staged engine more time than a single turbo.
- No shipped engine has stages until step 4: until then P-46 is checked on
  test engines only.
- Benchmark: the engine step, within the budget on CI's ARM runner.

### 2. Core: methanol (`tp::engine::ChargeAir`)

- The fuel evaporates in the charge air and cools it, by the model the
  water has now, but its flow follows the air, not a fixed pump. At 1.1
  MJ/kg and several times the fuel per kilo of air it cools far more than
  the water does, so the engine needs no intercooler.
- A new setting, the **mixture**: rich is cool and safe but drowns the burn;
  leaner gives more power until the hotter, thinner air and the wear cost
  more than the burn gains.
- `[engine.charge_air.methanol]` in the engine file makes it a methanol engine,
  which also tells the game which smoke and sound to use. Diesels do not change.
- The core takes the setting (`vehicle::Tuning::mixture`); the garage, pit
  board, save, log and `tp_pull` get it in step 4, with the first engine on it.

### 3. Data: the tire (`data/tires/super_stock_rear.toml`)

A cut 30.5L-32 within 5400 mm round. The Supersport's puller tire cannot be
reused: at 0.88 m rolling radius it is over that limit. Wider than Pro
Stock's radial, so it should hold more, most on a soft track. Its grades
follow P-44.

### 4. Data: the class

- **Engine:** 10.6 l methanol six, up to 5000 hp fully built on three stages
  and 12 bar; the rivals at top 3500 to 4500 hp; well under that as it comes.
  It wears and may break in the pull as Pro Stock's does (P-38, P-39).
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
  (`rival_difficulty_test`, `career_sim_test`). A test checks the slip, wheel
  speed, revs and boost of a top pull against the targets above. The rivals spread wider than
  Pro Stock's, as the real results do.
- **First check, before any balancing:** Pro Stock is already short of grip
  at 3500 kg. If a Super Stock on its own tires does not clearly outpull a
  top Pro Stock on the same sled, I stop and come back to you.

### 5. Game: the look and the sound

Two PRs: the look (built) and then the sound.

After the owner's five photos of European Super Stocks. The frame, cage and
fenders are Pro Stock's; what differs:

- **A wider bonnet** (owner), for the 10.6 l engine and three big turbos,
  closed all round: the turbos do not show. Tall and blunt at the nose, the
  cowl level with the driver's chest, a few louvres or a mesh panel high on
  the sides, lamps in the nose.
- **Two short, wide, polished stacks** side by side through the hood, well
  forward, cut off at a slant or flat, where Pro Stock has one huge one.
- **The rear tires** clearly wider than Pro Stock's and nearly smooth, almost
  as tall as the bonnet, on polished deep-dish rims.
- **A weight box as wide as the bonnet or wider**, rounded at its ends, in the
  paint, black or steel, close to the nose.
- **The cage** in black or the paint; a stainless firewall ahead of the driver.
- Three models from the Blender scripts: a modern rounded one with a dark
  nose, a modern angular one, and a square one from the nineties. Our own
  names and shapes, no maker's badges or team names.
- In a pull the front wheels hang clear of the ground for long stretches: a
  check on step 4's balance too.
- Methanol: no black smoke, a haze of heat and a pale flame at full boost.
- Sound: no diesel knock, a harder bark, and a whistle per stage that joins
  as the stage comes in. Screenshots per camera for your review.

## Requirements to add

- **P-x** Boost in stages, each fed by the one before (step 1).
- **P-x** Methanol cools its own charge air; the mixture trades power for
  heat and wear (step 2).
- **K-x** The mixture on the pit board; turbo stages in the garage (step 4).
- **C-x** Super Stock as the career's last class, promo and top (step 4).
- **U-x** A methanol engine's sound (step 5); its smoke and flame are in U-33 and U-37.

## Decided (owner)

1. Super Stock only; Limited Super Stock stays out for now.
2. Methanol only, no diesel for now.
3. Up to 5000 hp.
4. Engines break during the pull, as Pro Stock's already do.

## Out of scope

- Two-stroke diesels, turbos that fail on their own, exhaust temperature.
- Checking displacement, stages or tire size in the class rules: the garage
  sells only legal parts.
