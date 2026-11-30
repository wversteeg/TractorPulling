# Plan: Supersport 4.5 t, the tuning class

Status: approved; open questions answered as assumed. Remove this file once
it is built (or move what is left to `docs/future_improvements.md`).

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
- **Data logger:** the log itself. Cheap; bought in the first season,
  or fitted as the tractor comes (open question 3).

### The pit board: engine settings

Next to the weights, tire pressure and hitch, an **Engine** card with
three settings, each a few named steps (open question 1):

| Setting | Steps | Gain | Cost |
|---|---|---|---|
| **Fuel curve** | Low end / Even / Top end | More torque low down pulls through a heavy end; more at the top keeps the tires spinning on a firm track | Low end spins the tires at the launch; top end bogs when the revs sag |
| **Boost** | Low / Mid / High (the wastegate's range) | More power once spooled | Boost comes later and slower; more heat in the charge air |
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
| Rpm sags at 60 to 70 m and the boost falls with it | The engine bogs as the sled loads | Fuel curve towards the low end, less boost (it spools sooner) |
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
is playable after step 1; the tuning comes after.

### 1. The class without tuning (data and look)

- `data/classes/supersport_4500.toml` with the engine build limits
  (cylinders, displacement against rpm, the turbo's size) as the 3.6 t's.
- Two engines (`data/engines/supersport_4500_8l.toml`,
  `supersport_4500_9l.toml`), about 1500 hp fully built, estimated;
  tractor, drivelines, sleds, garage, dealer and the promo and top
  seasons; the career's 6th rung.
- Sled drag that grows with speed, if the 1500 hp tractors need it to
  stop believably (`docs/career.md` lists it for the faster classes).
- Rivals and sleds tuned against the real distances: pull-offs to about
  105 to 122 m at top.
- The look: its colours (U-24) and the dealer's five models (U-27).
- Tests: `RivalDifficulty.*` and `CareerLoader.*` for the new rung,
  the class rules refusing an out-of-class engine.

### 2. Core: charge air temperature and water injection (`tp::engine`)

A first-order model of the charge air behind the intercooler:

- The compressor heats the air with the boost (its pressure ratio and an
  efficiency); the intercooler takes out a share of it, and it **soaks
  up heat over the pull**: its core warms with a time constant of a few
  seconds, so it cools less towards the end of a 10 to 15 s pull.
- Water in front of the compressor cools the air by its evaporation (a
  flow in kg/s against the air's), down to a floor; water past what
  evaporates displaces air and slows the burn: a torque loss growing
  with the excess.
- Hotter charge air is thinner: the engine's torque at full boost scales
  with the air's density at the intake (a share per kelvin above the
  reference, from the engine's data).
- The state (the intercooler's temperature) is plain data in the engine
  state; set at the start of a pull; integrated in the step, no
  allocation.
- Data-driven and shared: an engine without the new section keeps its
  torque as now, bit for bit, so no other class's hashes change. Whether
  the Sport and Supersport 3.6 t engines get it too is decided once it
  works (it would make their pulls fade a little; re-pin then).
- Tests (physical properties): the temperature rises with boost and over
  time and settles; more water cools to the floor and no further; the
  torque falls with temperature and with excess water; an engine without
  the section is unchanged; a benchmark for the step's cost.

### 3. Core and data: the engine settings (`vehicle::Tuning`, `tp::garage`)

- `vehicle::Tuning` gains `fuel_curve` (-1 low end to 1 top end),
  `boost_bar` (the wastegate) and `water_kg_s`; `as_built()` gives
  today's engine, bit for bit.
- The fuel curve tilts the torque curve about a pivot speed by up to the
  pump's range (from the garage); the boost and water are held to the
  wastegate's and water kit's ranges, the boost to the fitted turbo's.
- Garage upgrades that set those ranges (`engine.fuel_curve_range`,
  `turbo.wastegate_max_bar`, `water.max_kg_s`); the save keeps the
  settings (a new save version; older saves read as built).
- The rivals tune as they set their weights (K-14): a trial of each
  setting's steps on the day's sled a few steps heavier, a team reading
  the track right taking the best, otherwise one step off.
- `tp_pull run` gains `--fuel-curve`, `--boost`, `--water`.
- Tests: no setting is best on every track (K-17 below), each setting
  held to its range, the rivals' choice.

### 4. Core: the pull log and the crew chief's reading

- `pull::Log`: samples every 0.5 m of the sled's travel (up to 130 m:
  261 samples, a fixed array sized at setup), each the rpm, boost, slip,
  ground speed, charge air temperature and throttle. Recorded by
  `tp::session` as the pull runs; no allocation in the step
  (`tp_alloc_tests`).
- `crew::read_log`: finds the marks of the table above (a slip spike at
  the launch, an rpm sag with its boost, heat fade, a flat drowned pull,
  the governor with slip) with where they start, and names the setting
  to try. Thresholds in data (`data/crew/log_reading.toml`).
- `tp_pull run --log log.csv` writes it.
- Tests: scripted pulls with each wrong setting give the mark the table
  says, at about the right distance; a well-set pull gives none.

### 5. The game: the engine card and the log screen

- The extension gives the log and the crew chief's reading
  (`get_pull_log()`, `get_log_reading()`); the settings through the
  tuning as the weights.
- Pit board: the Engine card, shown when the garage has bought any of
  its parts.
- Result screen: **Log**, the chart (drawn in GDScript from the samples),
  the traces swiped, the overlay of the previous pull, the crew chief's
  marks; the last log per track kept in the save.
- Tests: `flow_test.gd` (log after a pull, the overlay, the settings
  kept between pulls and in the save), screenshots.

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
- **U-34** After each pull the player can open its data log: rpm, boost,
  slip, speed, charge air temperature and throttle over the distance,
  the previous pull laid over it.
- **U-35** The crew chief marks the log where the pull was lost and, at
  promo level, says which setting to try.

## Open questions (with what this plan assumes)

1. **Steps or sliders for the settings?** Assumed: a few named steps
   each. Easier on a phone, easier for the crew chief to name, and the
   rivals' trial stays small.
2. **Can a bad setting break the engine?** Assumed: no, it only costs
   power (heat fade, a drowned engine). Breakage and repair costs fit
   Super Stock better, as its own lesson.
3. **The data logger: a part to buy or there from the start?** Assumed:
   a cheap part, so the class's first season introduces it.
4. **Should the log come to the lower classes too** (without the engine
   card), as a learning aid? Assumed: not now; the screen is built so it
   could.

## Out of scope

- Tuning in the Supersport 3.6 t (owner's choice: later).
- Supersport 3.4 t and Limited Super Stock (left out, as before).
- Engine wear, breakage and running costs (Super Stock's, later).
- Rivals' engine data in the log.
