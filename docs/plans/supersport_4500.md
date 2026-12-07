# Plan: Supersport 4.5 t, the tuning class

Status: approved; open questions answered as assumed. Steps 1 to 3
built (2 and 3 waiting for the owner's test); step 4 built in two, 4a
(core, `tp_pull`, the rivals) and 4b (the garage's parts, the pit
board's Engine card, the save); step 5 built (the crew chief's
reading). Steps 2 to 5 wait for the owner's test.
Remove this file once it is built (or move what is left to
`docs/future_improvements.md`).

What came out differently from the plan:

- Step 1's pull-offs reach about 65 to 95 m at top, not the real 105 to
  122 m: the first pull-off's sled is set by the shared operator rule
  (R-5) so the strongest stops at the main round's line, as in every
  class (docs/future_improvements.md, "Pull distances run short"). The
  full pull's time matches the video instead (about 12 s).
- The class's drivers ease the throttle at 75 % slip, not 60 %: at 60 %
  the engine's power was throttled away and the turbo, the dearest
  part, was worth only 1 to 4 m.
- Parts that fit any Supersport tractor carry over from the 3.6 t by
  name: the puller tires' grip, the free weight and the hitch. The
  engines, their builds, the final drives and the turbo (matched to the
  bigger engine) are the class's own: with the 3.6 t's turbo carried
  over, the career simulation won promo at once and was fully built in
  its second season.

- Step 4: the water is a flow (kg/s) as planned, which step 3 had left
  as a share of the right water: a pump whose valve opens with the boost,
  against the air the engine breathes (its swept volume at the boost's
  pressure), so a flow is right at one engine speed. The fuel curve tilts
  across the band the engine works in, its torque peak to its rated
  speed, not idle to rated: across that, the top end gained everywhere.
  The wastegate's range is a share of the turbo's boost, so it goes with
  whichever turbo is fitted.
- K-17 holds for the fuel curve only: low end on the heavy clay, top end
  on the fast tracks (clearest at promo; a top tractor has more power than
  grip and gains little from the top end). A cap on the boost never pulls
  further: its use is the engine's wear (the reliability plan's risk per
  setting). The right water follows the turbo and governor more than the
  track. So the rivals leave the wastegate open and try 7 steps, not 10:
  a top event's setup takes about two thirds longer (2.4 to 3.9 s on a
  desktop).
- Step 5: the crew chief reads three marks, not five: an rpm sag (the
  low end, or a lower gear once at it), a drowned burn (less water) and
  the governor most of the pull (the top end). Every clay-sand pull
  spins about 75 % at its launch, whatever the setting, so a launch
  spike says nothing; heat fade went with the water's floor (the
  engine's own flow); and a cap on the boost never pulls further, so
  "less boost" is never the advice. A driver working the clutch breaks
  a bog into pieces, so the sag counts the metres in all, beyond the
  launch, not the longest unbroken stretch. Whether the crew chief says
  what to try is the season's (`crew_advice`, true in every shipped
  season, the 4.5 t's top too; meant to be false for a pro stock class).
  The last log per track is kept in the game's own folder, a file per
  class and track, not in the season's save: a log is far larger than
  the save, and the save stays the same for every front end.

## Why

Each class teaches one new thing (`docs/plans/garage_choices.md`):

| Class | What it teaches |
|---|---|
| Standard 3.5 t | The controls. |
| Sport 2.5 t | A careful clutch, weight distribution, wheelies. |
| Sport 4.5 t | Setup for the track: weights, tire pressure, hitch. |
| Supersport 3.6 t | The big swaps: engine, tires and final drive. |
| **Supersport 4.5 t** | **Tuning the engine during an event, by reading the pull's data log.** |

Until this class every decision is made between events, in the garage,
or before a pull from the crew chief's tip. At 4.5 t the engine has
settings the player turns per pull, and after each pull a **data log**
shows what the tractor did: rpm, boost, slip, speed and the charge air's
temperature over the distance. The player reads where the pull was lost
and changes a setting before the next one. Real teams do the same with a
logger and a laptop at the trailer.

A few knobs alone would be a smaller step than the 3.6 t's swaps. The log
is what makes them a skill: each knob leaves its own mark in the trace,
and the right setting differs per track and per sled.

The Supersport 3.6 t gets no tuning for now (owner's choice); it can be
added later on the same model.

## The class (rules)

ETPC FS 2026, Level 3, and NTTO 2018 ch. 16 (`docs/career.md`, class 6):
4500 kg; at most 8 cylinders with 4 valves, **8364 cm³ at 3200 rpm** or
**9000 cm³ at 2700 rpm**; one turbo, one stage (inducer at most
121.9 mm, turbine wheel at most 127 mm); intercooler; water injection in
front of the compressor, **free in this class only**; diesel; no 4WD;
wheelbase at most 2900 mm; roll cage; tires as Sport.

Real distances: at top level full pulls in the first run, pull-offs to
about 105 to 122 m (ntto.nl, 2026).

## What the player sees

### The garage

As the 3.6 t: an engine choice (the 9.0 l at 2700 rpm, torque low down,
or the 8.36 l at 3200 rpm, power higher up), each with its own build,
puller tires and final drives. New parts that **unlock settings**, each
bought in stages that widen its range:

- **Adjustable injection pump:** the fuel curve setting.
- **Wastegate:** the boost setting, up to what the fitted turbo allows.
- **Water injection kit:** the water setting (the kit's stages: pump and
  nozzles, more flow).
- **Data logger:** fitted as the tractor comes (the review's advice on
  open question 3): the class's lesson starts at its first pull.

### The pit board: engine settings

Next to the weights, tire pressure and hitch, an **Engine** card with
three settings, each a few named steps (open question 1):

| Setting | Steps | Gain | Cost |
|---|---|---|---|
| **Fuel curve** | Low end / Even / Top end | More torque low down pulls through a heavy end; more at the top keeps the tires spinning on a firm track | Low end spins the tires at the launch; top end bogs when the revs sag |
| **Boost** | Low / Mid / High (the wastegate's cap on the fitted turbo) | More power at the top of the band | A higher cap is reached at higher revs (the turbo the same, its onset and lag unchanged); more heat in the charge air; more torque to spin the tires |
| **Water** | Off / Low / Mid / High | Cooler charge air: the engine keeps its power to the end of the pull | Water displaces air and slows combustion: too much costs power all the way |

The settings stay as set between pulls and events, as the weights do.

### The data log

After every pull of the player (practice, test, counting or pull-off),
the result screen offers **Log**: a chart over the distance (0 to the
end of the pull) with 2 or 3 traces at a time, swiped between:

- engine rpm and boost;
- wheel slip and ground speed;
- charge air temperature, and the throttle as a thin trace.

The previous pull can be laid over it (the last one at this event, or
the last one on this track). The traces are marked where the crew chief
sees something, in words: "rpm sagging from 64 m, boost falling with
it". At promo level the crew chief says what to try ("more low end");
at top only what it sees.

What each knob leaves in the log, and what the crew chief reads from it:

| In the log | Cause | Try |
|---|---|---|
| Slip shoots up at the launch, then the speed drops | Too much torque low down for the track | Fuel curve towards the top end |
| Rpm sags at 60 to 70 m and the boost falls with it | The engine bogs as the sled loads | Fuel curve towards the low end, or a shorter gear |
| Charge air hot and the power fading at the end | Too little water | More water |
| Flat, low power all the way, charge air cool | Too much water | Less water |
| Rpm at the governor with high slip | Spinning out at the top | Less boost, or a shorter final drive |

### When the log can be used

Not a sandbox: the information is scarce, as at a real event.

- **Practice:** the event's own track is offered once (U-30); other
  tracks may be practised on as often as wanted, but they are not this
  track.
- **At the event:** the qualifying pull's log, read before a pull-off,
  and before a re-pull where the rules give one (keep-or-re-pull R-3,
  restart R-9).
- **The season:** the last log on this track (tracks come back in a
  season).
- **The rivals:** pullers before the player show their distance and
  speed on the board, not their engine data.

## How it is built

Each step is one PR with its tests, diagrams and requirements. The class
is playable after step 1; the tuning comes after. The data log comes
first (the owner's choice): the owner tests the class's wheelspin with
it before the tuning is built. Steps 2 to 5 are merged only once the
owner has tested each.

### 1. The class without tuning (data and look)

- `data/classes/supersport_4500.toml` with the engine build limits
  (cylinders, displacement against rpm, the turbo's size) as the 3.6 t's.
- Two engines (`data/engines/supersport_4500_8l.toml`,
  `supersport_4500_9l.toml`), about 1260 and 1620 hp fully built,
  estimated;
  tractor, drivelines, sleds, garage, dealer and the promo and top
  seasons; the career's 6th rung.
- Sled drag that grows with speed, if the 1600 hp tractors need it to
  stop believably (`docs/career.md` lists it for the faster classes).
- Rivals and sleds tuned against the real distances: pull-offs to about
  105 to 122 m at top.
- The look: its colours (U-24) and the dealer's five models (U-27).
- Tests: `RivalDifficulty.*` and `CareerLoader.*` for the new rung,
  the class rules refusing an out-of-class engine.

### 2. The data log (core, `tp_pull`, game), first: the owner tests the wheelspin with it

- `session::PullLog`: samples in time, every 50 ms up to 60 s (1200
  samples, a fixed array in the session), each the time, the sled's
  distance, the ground and wheel speeds, slip, engine speed and power,
  boost, chain pull and the power to the sled, the front, rear and
  wheelie bar loads, pitch, throttle, clutch and gear, so the launch's
  slip spike and the end's bog, while the sled barely moves, keep their
  samples. Recorded by `tp::session` as the pull runs; output only:
  nothing in it feeds back into the state, and it is not hashed. No
  allocation in the step (`tp_alloc_tests`).
- `tp_pull run --log log.csv` writes it, in the screen's units.
- The extension gives it (`get_pull_log()`); the garage says whether the
  class's tractors have a logger (`[garage] data_logger`, the
  Supersport 4.5 t's), and the settings' debug line offers it in every
  class, for testing.
- Result screen: **Log**, the chart (drawn in GDScript from the
  samples): pages for speed, power, weight and the driver, against the
  distance or the time, the previous pull dashed under it, a finger
  dragged along it reading every trace.
- Tests: `PullLog.*` (the samples' times, as the snapshot shows the pull,
  the same however the time is split into frames, a restart afresh),
  `GarageLoader.ReadsWhetherTheTractorsHaveADataLogger`, `flow_test.gd`.
- With step 5: the last log per track kept between games.

### 3. Core: charge air temperature and water injection (`tp::engine`)

A first-order model of the charge air behind the intercooler:

- The compressor heats the air with its real pressure ratio (ambient plus
  the boost, over ambient) and an isentropic efficiency; so the engine's
  `full_boost_pressure_pa`, today only for the gauge and allowed to be 0,
  becomes required whenever the intercooler section is present, with the
  ambient and reference temperatures (validated in `engine::validate`).
- The intercooler takes out a share of that heat, and it **soaks up heat
  over the pull**: its core warms with a time constant of a few seconds,
  so it cools less towards the end of a 10 to 15 s pull. The decay uses
  `tp::math`'s exp, not `std::exp`, for determinism across platforms.
- Water in front of the compressor cools the air by its evaporation (a
  flow in kg/s against the air's), down to a floor; water past what
  evaporates displaces air and slows the burn: a torque loss growing
  with the excess. (Water before the compressor also lowers the
  compressor's work and outlet temperature; the first-order floor leaves
  that out, noted in `docs/future_improvements.md`.)
- Hotter charge air is thinner: by the ideal gas law the air's density,
  and with it the torque at full boost, scales with T_ref / T (no
  separate per-kelvin tuning value).
- The state (the intercooler core's temperature) is plain data in the
  engine state; set at the start of a pull; integrated in the step, no
  allocation.
- Hashes: `engine::hash_append` hashes the new state only for an engine
  that has the model, so every other class's hashes stay as they are;
  for an engine that has it, the state is hashed. Whether the Sport and
  Supersport 3.6 t engines get the model too is decided once it works
  (their pulls would fade a little; re-pin then).
- Tests (physical properties): the temperature rises with boost and over
  time and settles; more water cools to the floor and no further; the
  torque falls with temperature and with excess water; an engine without
  the section is unchanged; a benchmark for the step's cost.

### 4. Core, data and game: the engine settings (`vehicle::Tuning`, `tp::garage`)

4a (built): `vehicle::Tuning`'s settings, the engine model, the rivals'
search, `tp_pull`'s flags, K-17 and K-18. 4b (built): the garage's parts
that set the ranges, the pit board's Engine card, the save, and the
crew chief's good buy weighing the parts (K-19); the career simulation's
player already set its engine as the rivals do (`play_event`).


- `vehicle::Tuning` gains `fuel_curve` (-1 low end to 1 top end),
  `wastegate_pa` (a cap on the boost) and `water_kg_s`; `as_built()`
  gives today's engine, bit for bit. SI throughout (Pa, as
  `boost_pressure_pa`); the screens show bar.
- The fuel curve moves torque between the low and the top end of the
  governed band without adding any: the tilt about a pivot speed is
  scaled so the mean torque over the band (idle to the rated speed)
  stays the same, so neither end is free power, and the tilted curve
  must still pass `engine::validate`. Its range comes from the garage.
- The wastegate caps the boost of the fitted turbo: the boost rises with
  the revs as now and stops at the cap, so a lower cap flattens the top,
  not the onset or the lag (those stay the turbo's size, the garage's
  existing `with_boost_pressure`). The water is held to the kit's range.
- Garage upgrades that set those ranges (`engine.fuel_curve_range`,
  `turbo.wastegate_max_pa`, `water.max_kg_s`); the save keeps the
  settings (a new save version; older saves read as built).
- The rivals tune as they set their weights (K-14), by a coordinate
  search: one setting at a time in a fixed order (fuel curve, wastegate,
  water), each setting's steps tried on the day's sled a few steps
  heavier with the others as they are, a team reading the track right
  taking the best, otherwise one step off. That is 3 + 3 + 4 = 10 trials
  a team on top of the gear and weights trials; the step's PR measures
  what it adds to an event and to `tp_pull career`, and shares the
  trials between teams on the same tractor if it is too slow.
- `tp_pull run` gains `--fuel-curve`, `--boost`, `--water`.
- Pit board: the Engine card, shown when the garage has bought any of
  its parts; the settings through the tuning as the weights.
- Tests: no setting is best on every track (K-17 below), each setting
  held to its range, the rivals' choice; `flow_test.gd` (the settings
  kept between pulls and in the save).

### 5. Core and game: the crew chief's reading of the log

- `crew::read_log`: finds the marks of the table above (a slip spike at
  the launch, an rpm sag with its boost, heat fade, a flat drowned pull,
  the governor with slip) with where they start, and names the setting
  to try. Thresholds in data (`data/crew/log_reading.toml`).
- The extension gives it (`get_log_reading()`); the log screen marks the
  traces where the crew chief sees something, in words.
- The last log per track kept in the save, laid under the next pull's.
- Tests: scripted pulls with each wrong setting give the mark the table
  says, at about the right distance; a well-set pull gives none.

## Requirements to add

- **K-16** Supersport 4.5 t is the career's 6th class: two engines
  (8.36 l at 3200 rpm, 9.0 l at 2700 rpm) each with its own build, at
  promo and top, its top-level pull-offs about 105 to 122 m.
- **K-17** No engine setting is best everywhere: on a fully built
  tractor each setting's best step differs between the shipped tracks,
  and the worst step of each costs over 1 m against its best on at least
  one.
- **K-18** The rivals set their engine as their weights (K-14).
- **P-34** An engine with an intercooler model heats its charge air with
  the boost and over the pull; water injection cools it to a floor, too
  much costs power; hotter charge air gives less torque. An engine
  without it is unchanged.
- **U-34** (step 2) After each pull the player can open its data log
  where the class's tractors have a logger: speeds, slip, engine,
  power, weight and the driver over the distance or the time, the
  previous pull laid under it.
- **U-35** The crew chief marks the log where the pull was lost and, at
  promo level, says which setting to try.

## Open questions (with what this plan assumes)

1. **Steps or sliders for the settings?** Assumed: a few named steps
   each. Easier on a phone, easier for the crew chief to name, and the
   rivals' trial stays small.
2. **Can a bad setting break the engine?** Assumed: no, it only costs
   power (heat fade, a drowned engine). Breakage and repair costs fit
   Super Stock better, as its own lesson.
3. **The data logger: a part to buy or there from the start?** Fitted as
   the tractor comes (the review: a logger to buy would hide the class's
   point at its start).
4. **Should the log come to the lower classes too** (without the engine
   card), as a learning aid? Assumed: not now; the screen is built so it
   could.

## Out of scope

- Tuning in the Supersport 3.6 t (owner's choice: later).
- Supersport 3.4 t and Limited Super Stock (left out, as before).
- Engine wear, breakage and running costs (Super Stock's, later).
- Rivals' engine data in the log.
