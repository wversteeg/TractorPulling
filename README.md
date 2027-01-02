# TractorPulling

A tractor pulling game with believable, deterministic semi-sim physics. Android first, other platforms later.

The simulation is a pure C++20 library (`core/`) with no engine or platform dependencies. The Godot 4 front end is in `app/godot/`.

## Status

**Milestone 1, a straight-line pull, is complete.** A light farm-stock tractor
(NTTO standard 3.5 t) pulls a transfer sled on a 100 m track. Each "done when"
criterion is covered by a test:

| Criterion | Test |
|---|---|
| A scripted pull gives plausible curves for RPM, slip and sled load | `Run.PullingGearEndsWithAStall`, `Pull.PullingGearStallsAfterThePushdown` (and `tp_pull run` CSV) |
| Dumping the clutch causes wheelspin or a wheelie | `Vehicle.DumpingTheClutchSpinsTheWheels`, `Vehicle.DumpingTheClutchInALowGearLiftsTheFront` |
| Too much load stalls the engine | `Vehicle.LightClassPullsOnTorqueInItsPullingGears`, `Run.PullingGearEndsWithAStall` |
| Identical inputs give an identical state hash on x86-64 and ARM | every `*RegressionHash` test and `Run.ReplayMatchesRegression`, run in CI on x86-64 and arm64 |

Milestones 2 to 4 are complete too: track conditions and competition (an
event by the NTTO rules and a season), steering and the lane, and phone
readiness (the Android build, the speed budget and `tp::session`, the
interface the Godot front end will use). They are described below.

Try a run:

```bash
cmake --preset release && cmake --build --preset release
./build/release/tools/tp_pull run data/tractors/farm_stock_light.toml \
    data/sleds/light_class.toml data/tracks/ideal_clay_sand.toml --gear 5 \
    --launch-hold 0.8 -o run.csv
# run: 95.04 m, wheels spun out (40.0 s, top 11.3 km/h)
```

### Steering

The tractor moves in the ground plane: it slides sideways and turns under
its tires' side grip and the chain. The front wheels steer, and a tractor on
its wheelie bar cannot steer. Hold the wheels at an angle (positive left) to
see it; the CSV gains the sideways position and heading:

```bash
./build/release/tools/tp_pull pull data/tractors/farm_stock_light.toml --gear 4 \
    --resistance-kn 8 --steer-deg 5 -o pull.csv
# ... ended 25.79 m to the left, heading 86.68°
```

Each rear side has its own brake. The differential drives the two
sides, so braking one side slows it, sends the drive to the other, and
turns the tractor towards the braked side, as farm tractors steer tight
turns. The pulling tractors' differentials are coupled (limited-slip,
`[tractor.differential] coupling_nm_s_per_rad`): they also pass torque
from a spinning side to the one that grips, so a weak spot under one side
turns the tractor a little towards it (`HardSpotRuns.AWeakSpotUnderOneSideTurnsTheTractor`);
a coupling of 0 is an open differential. A coupling may give way past a
torque (`coupling_limit_nm`, the Supersport's), so a steering brake pressed
hard still turns the tractor with the nose up
(`BrakeSteeringRuns.TheSupersportTurnsToTheBrakedSide`). Full pedal holds a side's wheels still where the brake can; in a
high gear it takes more torque than the engine gives and stalls it:

```bash
./build/release/tools/tp_pull pull data/tractors/farm_stock_light.toml --gear 4 \
    --resistance-kn 8 --brake-right 0.3 -o pull.csv
# ... ended -11.37 m to the left, heading -33.39°
```

### The lane

Each track has a lane, 12 m between the chalk lines by the NTTO's minimum.
A tractor tire touching a chalk line before the full-pull line disqualifies
the pull: out of bounds, 0 m. Past the line it may, and the sled may cross
the lines anywhere. The sled follows the tractor as a trailer does: its
wheels keep its tail in line, but its pan, sliding forward, resists sideways
only weakly, so when the driver corrects the tractor's line the sled swings
out wider than the tractor (the dog-tail). Steer a little and the tractor
wanders out of its lane:

```bash
./build/release/tools/tp_pull run data/tractors/farm_stock_light.toml \
    data/sleds/light_class.toml data/tracks/ideal_clay_sand.toml --gear 5 --launch-hold 0.8 \
    --steer-deg 0.5
# run: 0.00 m, out of bounds: a tire touched the chalk line (26.7 s, top 11.2 km/h)
```

A pull is measured down the track. In the run CSV, `sled_distance_m` is how
far down the track the sled is, and `sled_travel_m` its path along its own
heading, a little longer once it has turned. On a disqualified run the CSV
still shows where the sled got to; the result is 0 m.

### Easy and pro controls

The same physics under two control layouts (`tp::controls`). **Pro** has
every control on its own: throttle, clutch pedal, gear, steering and two
brake pedals. **Easy** has the throttle, the gear and one steering control:
its first stretch (60 %) turns the front wheels to full lock, the rest
brakes the rear wheels on the inside of the turn. There is no clutch pedal:
the clutch assist lets the clutch in while the engine holds its speed and
lets it slip when the load pulls the engine below a guard speed (near peak
torque at full throttle; at part throttle where the governor reaches full
fuel, so a touch of throttle creeps the tractor away), so the engine never
stalls; it presses the clutch when the driver
lifts off or changes gear. The layout is data (`data/controls/easy.toml`).
At full throttle the assist pulls about as far as a driver slipping the
clutch in by hand, but the sled stops with the engine running:

```bash
./build/release/tools/tp_pull run data/tractors/farm_stock_light.toml \
    data/sleds/light_class.toml data/tracks/ideal_clay_sand.toml --gear 5 \
    --easy data/controls/easy.toml
# run: 95.04 m, wheels spun out (37.1 s, top 11.2 km/h)
```

`--stick S` holds the steering control at S (-1 right to 1 left) from the
launch. The middle 3 % either side is a dead zone, so a thumb resting on a
touch slider steers straight, and the steering follows the control at a
rate, as a driver turns a wheel (both in `easy.toml`): 0.05 is 1.2° of
wheel angle, and leaves the lane about 12 s after the launch.

The pro layout's steering has the same dead zone and rate when the game
plays it, from `data/controls/pro.toml`; `--pro data/controls/pro.toml`
gives a scripted pro run the same, where without it the steering is taken
as it is. With `--pro`, `--steer-deg` is the angle the steering control asks
for, before the dead zone (1.2° on the reference tractor, so a smaller angle
steers straight, and the tool warns); `--stick S` holds the control itself.

### Track conditions

Every event's track is different. A track file gives its soil (clay
fraction, moisture, compaction), optionally how that changes along the
track, and the push-down the sled operator sets for the day. The soil sets
how strong the ground is and how well it grips. The tires (Brixius), the
sled's pan and its wheels all work on the ground where they are. Compare
the shipped tracks:

```bash
./build/release/tools/tp_pull compare-tracks data/tractors/farm_stock_light.toml \
    data/sleds/light_class.toml data/tracks/*.toml --gear 5 --launch-hold 0.8
# track                         cone index   grip  fall-off  push-down  result
# covered_heavy_clay                875 kPa   1.45      0.21     90.0 m  94.72 m, engine stalled
# dry_hard_clay                    6000 kPa   1.20      0.19     80.0 m  86.71 m, engine stalled
# firm_loam                        1943 kPa   1.30      0.24     90.0 m  95.90 m, engine stalled
# ideal_clay_sand                  1485 kPa   1.00      0.22     90.0 m  95.04 m, wheels spun out
# sandy_clay                       2107 kPa   0.92      0.26     90.0 m  94.82 m, wheels spun out
# watered_start                     812 kPa   1.00      0.22     90.0 m  95.07 m, wheels spun out
```

Pulling tracks are clay mixes, prepared and covered when it rains, so they
differ by a metre or so for this light tractor: on the grippy loam and the
heavy clay its engine gives out first, elsewhere its tires; the sled
operator evens out the rest with the box, the knives and the box's gear
(which sets where the push-down comes on) on the day. For the
heavier, stronger classes the setup matters more: each track has its own
best place for a fully built Sport 4.5 t's weights (forward on the grippy
firm loam, dry clay and heavy clay, a quarter on the loose sandy clay, in
between on the clay-sand and the watered start), and the track decides
what the wrong setup costs (on the sandy clay all forward and all back
both cost; soft tires pay on the heavy clay and cost on the firm loam and
the dry clay; `TrackSetup.*`).

### The push-down puts part of the sled on the pan

Every class pulls the same sled (`data/sleds/pulling_sled.toml`), as in
the Netherlands: 12.5 m long and 12 t empty, on eight wide tires (dual
tandems), its weight box holding up to 14 t. Each class's sled file names
it as its base and sets the box's weight, where the push-down starts and
how much of the sled it puts on the pan (the light class 5.6 t in the box,
Sport 2.5 t 6 t, Sport 4.5 t 14 t, Supersport 3.6 t 3 t and Supersport
4.5 t 5 t, for about
15 t in all). Its own rolling is most of what a tractor pulls at the start; the
box starts behind the wheels (4 m on the light class's sled, at the
frame's tail), which takes weight off the pan, so a new tractor on its
farm drawbar and worn tires gets it going. The weight box rides forward
to over the pan along the first 88 m, so the drag grows steadily. The
push-down (set per track and by the operator) comes on over 30 m and
presses the pan down until it carries its set share of the sled, then
holds (`Sled.APushdownSetToAShareLeavesTheRestOnTheWheels`): the drag
rises gradually and levels out where the strongest tractors can still
pull on, so each tractor stops where its own power and grip give out and
a field spreads over metres, not within one (`FieldSpread.*`; with the
whole sled on the pan it rose like a wall and ten of fifteen stopped
within a metre). Between qualifying and the pull-off the operator adds
weight to the box (500 kg a step) as well as knives, and sets the sled
lighter after the test pulls when the field would stop short. In the game the HUD marks the push-down's stretch on the
track bar and shows "PUSH-DOWN" while it comes on; on the sled the rear
wheels lift and its lamp turns from green to red.

### Tuning before a pull

The puller sets two things on the tractor before a pull
(`vehicle::Tuning`; parameters only, the simulation is the same):

- **The ballast.** 400 kg of weights moved between the rear wheels and the
  front weight bracket (`[tractor.chassis.ballast]`), so the rear axle
  carries 68 % to 52 % of the weight at rest. More on the rear grips harder
  and pulls further, but in the pull the nose goes light (the HUD's
  "front" bar): with all of it at the rear a dumped clutch lifts the front
  tires for a moment, and the tractor cannot steer then.
- **The rear tires' pressure.** 0.5 to 1.6 bar (`[tire.pressure]`): lower
  deflects the tire more, for a bigger footprint that sinks less and pulls
  better on soft ground, but lets the lugs squirm, which costs grip, most
  on firm ground; harder than 1.0 bar only shrinks the footprint. This
  light tractor runs out of engine before grip, so a pressure changes its
  pull by tenths of a metre. A softer tire also lets the tractor sit lower,
  its hitch with it; a Sport 4.5 t's soft tires cost it least on the heavy
  clay, less than on the firm tracks
  (`TrackSetup.SoftTiresCostLeastOnTheHeavyClay`):

```bash
for bar in 0.7 1.0 1.6; do
  ./build/release/tools/tp_pull compare-tracks data/tractors/farm_stock_light.toml \
      data/sleds/light_class.toml data/tracks/covered_heavy_clay.toml \
      data/tracks/dry_hard_clay.toml --gear 5 --launch-hold 0.8 --pressure $bar
done
# 0.7 bar: covered heavy clay 94.84 m, dry hard clay 86.68 m
# 1.0 bar: covered heavy clay 94.72 m, dry hard clay 86.71 m
# 1.6 bar: covered heavy clay 94.53 m, dry hard clay 86.70 m
```

`--ballast B` (0 rearmost, 1 foremost) and `--pressure BAR` tune the
tractor in `pull`, `run` and `compare-tracks`. As built (the ballast
halfway, 1.0 bar) the tractor is unchanged, and the scripted rivals pull
it that way.

### Why the front stays down in this class

A steady pull takes weight off the front axle by pull × hitch height /
wheelbase. The NTTO's 0.5 m limit on the hitch is there to keep it small:
the reference tractor, weights fully back (10.9 kN on the front axle, 2.4 m
wheelbase), would need about 52 kN of pull to lift its front, twice what
its tires give on the best track (some 24 kN at the end of a pull, when
the front still carries about 6 kN). So in the 3.5 t class the front only
goes light; it lifts for a moment when the clutch is dumped, as the axle's
torque spins the heavy rear wheels up (weights fully back, 8 kN behind:
1° to 5° of pitch, most in 5th, the front tires off the ground for 10 to
80 ms; `tp_pull pull --dump --ballast 0`).
Wheelies are the physics, not scripted: the same tractor with its drawbar
at 1.0 m pulls one onto its wheelie bar (7.6°), which a test checks
(`Vehicle.AHighHitchPullsAWheelieOntoTheBar`). Classes with higher hitches
will show them.

### Shifting down under load

Some tractors shift a gear or two down under load, the clutch in: a
powershift step, clutch packs inside the gearbox (`driveline.powershift`,
`load_downshift_gears`; without it the gears change with the clutch pressed
only, and under way only up). The shipped tractor shifts one gear down. In
the game, "-" (or the gamepad's left shoulder) then works with the clutch
in; in the easy layout the clutch assist keeps the clutch in for it. The
gear goes in at once: the wheels keep their speed, the input shaft turns
faster than the engine, and the clutch slips (at most its capacity, for a
fraction of a second) and pulls the engine up to the lower gear's speed,
while the tractor slows through its tires. The pulling gears 5th and 6th
are about 10 % apart, so a step between them is a small one; from 5th to
4th it is 58 %, a big one: the tractor slows while the sled rolls on, so
the chain goes slack for a moment and then snatches. Up still takes the
clutch. Down, once the tractor moves off, goes only by the
powershift, as far and as often as it allows (`load_downshift_gears`, and
`shifts_per_pull`, 1 if left out): not two gears at once with a one-gear
step, not again after the last, and not with the clutch pressed either
(`driveline::floor_gear`). Standing, any gear may be chosen. A tractor
without a powershift pulls in the gear it moves off in, or higher.

It is for the end of a pull, when the sled has the engine pulled down
towards the stall. It pays for an engine-limited tractor: on the 15 t
sled the light class's farm tractor in 5th stalls at 91 m on the
reference track, and shifted to 4th as the engine is pulled down it pulls
the full 100 m (`TpPull.RunShiftsDownUnderLoad`). A fully built Sport 4.5 t
in 8th on the top level's sled, whose drag past the push-down lies
between what 8th holds before the engine stalls and what 7th's grip
holds: one shift to 7th once the engine falls below 90 % of its rated
speed takes it from 97.47 m, stalled, to 100.92 m, at least what 7th gets
without a shift; in 5th the tires end the pull before the engine is
pulled down, and the driver never shifts (`LoadDownshiftRuns`).

The scripted rivals shift the same way. Once the clutch is fully in, a
driver waits for the engine to come back from the launch's dip and then
watches the rev counter: when the sled pulls it clearly below their
`downshift_share` of the rated speed, they shift one gear down under load
(`driver::Plan`). Each rival draws their own share
(`event.field.downshift_share`, 82 to 95 %; the shift comes once the engine
is 2 % of its rated speed under that, `driver::kPulledDown_share`, so not on
a wobble of the revs), so some shift at the right
moment and some a little early. `tp_pull run --downshift S` shifts as they
do, and `--launch-hold S --feather 0.05` lets the clutch in as they do:
held back while the engine is below S of its rated speed, which a tall gear
needs to get the 15 t sled going, and worked smoothly by where the revs are
going. Without `--feather` the clutch only goes in or out at its full rate,
which pumps the engine up and down: no rival drives so.

### From the parking to the sled and back

At an event a puller waits in the parking beside the track, behind the start
line, until it is their turn (`tp::turn`). They drive out, past the sled and
into the lane, and back up to it in reverse (`driveline.gearbox.reverse`:
the shipped tractor's reverse crawls at about 2.5 km/h at rated speed;
reverse goes in only with the tractor standing). Once the tractor stands with
its hitch in front of the sled's hook, within the chain's length and close
to the sled's line, the chain is hooked on. The tractor then creeps forward
to put some force on the chain while the sled is held where it stands
(simplified: it does not move however hard the chain pulls). Once the chain
holds 1 kN the slack is taken up: the driver stops, picks the pulling gear
(the pull has not begun, so any gear goes in) and stands ready, the chain
tight but not pulled on (the clutch pressed, or neutral). The official raises the flag while
the tractor stands so, lowers it again if it moves or pulls, and waves
green after 2 s; the pull is on from a standstill, in the gear picked, its
clock starting at the flag. After the pull the tractor backs off
to slacken the chain, which comes off once it is slack, and drives back to
the parking along the track; the sled drives itself back to the start line
on its own engine. The turn is over when the tractor stands in the parking.
The chalk lines count only in the pull, so driving to the sled and away from
it cannot disqualify the pull, and off the pull any gear may be chosen (the
gearbox's floor is cleared). An engine stalled at the end of the pull, or on
the way, starts again once the clutch is pressed.

A session plays the whole turn when its setup names a parking
(`session::Setup::parking`); without one it is the pull alone, hooked at the
start line, as `tp_pull` and the rivals pull. A test drives a whole turn with
a scripted driver, every stage in order (`Turn.AWholeTurnFromTheParkingAndBack`).

### A class at an event

An event file names the class, the sled and the track, and how a field of
pullers varies around the reference tractor and driver. The first puller
tests the sled; the sled operator makes it lighter or heavier (knives and
push-down), and the next puller tests it again. Where the field's average,
as the operator reads a test pull, would get well past the target, the
full-pull line moves out instead (110, 115 or 120 m, as the class lists),
to where the best few reach it. A test puller may keep
their pull unless the sled got heavier, deciding after the 3rd pull and
re-pulling after the 6th. Every full pull, filled up to four with the best
runs from 90 m, goes to the pull-off on a heavier sled. Each driver picks a
gear for the day's track, the best one as often as they read the track
right, and no two pulls are quite the same. A disqualified pull (a tire on
the chalk) counts 0 m and ranks behind every pull that counts; a
disqualified test pull does not count: it leaves the sled as it is, the
next puller tests it, and the test puller pulls again where a re-pull goes.

```bash
./build/release/tools/tp_pull event data/events/club_pull.toml [--seed N]
```

### A season

A season file names the class's event, the points per place and the events,
each on its own track. The same pullers pull every event; each event draws a
new running order, and every driver guesses a gear for the day's track. A
disqualified pull scores no points.

```bash
./build/release/tools/tp_pull season data/seasons/club_season.toml [--seed N]
```

### The garage

The club season starts on an older tractor, with what the NTTO standard class lets
a puller improve on a stock farm tractor still to buy (`data/garages/`,
`tp::garage`). Every event pays by place (`prize_money_eur` in the season
file, € 1,500 for a win down to € 320 for 10th; a disqualified pull
earns nothing), and the garage spends it, between events:

| part | starts at | up to (the class's limit) |
|---|---|---|
| injection pump | 80 % of the torque, worn: 65 hp | the maker's figures: 84 hp at the PTO (85 hp) |
| rear tires | worn: the tire's grade 2, traction limit 0.72 | wider deep-tread rubber, grade 6: 0.81 (rubber only, uncut) |
| weights | 100 kg, 3200 kg in all | 400 kg, 3500 kg (3500 kg) |
| drawbar | 0.40 m | 0.50 m in three steps, the last the dearest (0.5 m, below the rear axle) |
| powershift | none | two gears down under load, once a pull (one make) |
| governor | 2200 rpm rated, 2400 unloaded | 2500 rpm rated, 2700 unloaded (2700 rpm) |

Each level sets its part outright, so the parts never interact; the season
loader checks every level against the class (`garage::validate`). Fully
upgraded, the tractor is at the class's limits like the reference tractor
the field is drawn around, and beyond it: wider tires (the tire's best grade, a traction limit of 0.81 against
the reference's 0.79), a two-gear powershift step against one, and the governor at the
class's engine speed. Prizes are paid as an
event is scored, once; upgrades are bought between events or before your
first pull of one (`field::LiveSeason::player_may_change_tractor`). The
money and the levels carry from season to season. The whole garage costs
€ 20,500; a season of ten events pays € 3,200 at the back of the field and
€ 15,000 to a winner of every event.

The pump decides which gear the tractor can get the sled moving in. The
pulling gears 5th and 6th are close together (`data/drivelines`; 7th and
8th are road gears), and as
the clutch comes in the engine has to hold its speed against the sled: a
gear too high pulls it down below its turbo's boost, and it stalls within
a few metres. A new career's worn pump starts the class's sled in 5th,
a better one in 6th (on the first event's track; a firmer one lets a
tractor start a gear higher). The
governor (`engine::with_rated_speed`) moves the rated and unloaded speeds
up together: the engine gives full fuel to 2500 rpm instead of 2200, so it
runs faster in the same gear, close to the class's 2700 rpm, with about
the same power, which the class limits.

In the game the garage is a workshop: the tractor drawn from the side with
a pin on each part, its ring filling as the part is built up and a €
badge when its next level is affordable. A part's screen lines up all its
levels (bought ones checked, the next with its price and Buy; the tires
drawn as their tread), the engine's with a dyno chart of what the next
level adds; a choice (Sport 4.5 t's turbo; Supersport 3.6 t's engine,
rear tires and final drive) puts its alternatives side by side, and the
crew chief says which final drive the fitted tires want.

### The rivals

The rivals' tractors span what the garage offers, a step above it
(`event.field` in the event file): their engines and tires from a little
better than a new career's to the class's limit, from 3200 kg to the
class's weight, drawbars from 0.38 to 0.50 m, governors from 2200 to
2500 rpm rated, and a powershift step of one gear or none
(`hitch_height_m`, `rated_rpm`, `load_downshift_gears`). Each picks a gear
from 4th to 5th for the day's track. The sled operator sets the sled for the field,
counting a step as worth about 8 m (`step_m`: with the drag flat after the
push-down, a small change goes a long way, so a wide field still gets one
full pull or none in the first round). Where the player ends depends on
how they rank in the field. Driving as the reference driver does, in the
best gear:

| the player's tractor | place among ten (the first event, eight fields) | the test's range |
|---|---|---|
| new | 7th to 10th | 7th to 10th |
| every part one level up (€ 6,700) | 6th to 8th | 5th to 8th |
| halfway: two levels up (€ 13,800) | 3rd to 6th | 3rd to 6th |
| fully upgraded (€ 20,500) | 1st | on the podium |

So a career starts at the back, climbs with every level and is on the
podium once fully upgraded; halfway, it still has to beat a few strong
rivals. The drawbar's last 7 cm matter most (the weight it puts on the
rear tires), so they cost the most. The first powershift step (€ 3,000,
one gear down under load) is dearer than the second (€ 1,500): it is the
one that saves a pull. So one level of every part costs € 6,700, and a new
career, earning € 320 to € 420 an event at the back, takes the best part
of two seasons to buy it all, sooner as the first levels win places. A
test (`RivalDifficulty`) checks every row on three of the eight fields. A
player drives less evenly than the script, and picks the gear themselves.

### The career

A career is a ladder (`data/careers/tractor_path.toml`, `tp::career`,
[docs/career.md](docs/career.md)): classes, each pulled at two levels,
promo and top, each level a season with its own field
of rivals and the class's one tractor and garage. The career starts at the
Sport 2.5 t. The standard 3.5 t
class, a warming-up at one level, is left out for now, as it made a slow
start; its files are kept (`data/seasons/standard_3500.toml`,
`data/garages/standard_3500.toml`: the club garage's parts in three
stages each, about € 28,000 in all): a new tractor finishes near the back and
about two thirds of the garage wins (`RivalDifficulty`). Sport 2.5 t is
pulled at promo and top, as every class in the career. Finishing a level's championship first or
second opens the next level at once, and at a class's last level the
next class (`promotion_place = 2`, a shared place counts;
`min_seasons = 1`); the season's board then asks whether to move up or stay
and defend the title, and what is opened stays open, so the start screen
offers "Move up" before the next season's first pull too. Within a class
the tractor goes from promo to top as it is; a new class is a new tractor
from its dealer, and only the money carries over. For testing a class, the
settings' "Start" picks the rung a new career starts on.

The tractor path holds Sport 2.5 t, Sport 4.5 t,
Supersport 3.6 t, Supersport 4.5 t, Pro Stock and Super Stock.
A class is a tractor of its own: Sport's (`data/tractors/sport_2500.toml`) is smaller, pulls
under a roll bar instead of a cab, in tall close gears with a powershift
(see docs/career.md, "How the Sport classes pull"), and its engine
builds from a stock 145 hp to about 350 hp (`data/garages/sport_2500.toml`,
€ 51,050, its parts named apart from the standard class's so only the
money carries over). A new Sport tractor starts at the back of promo and
wins it with about half its garage; only a fully built one wins at top.
Sport 4.5 t's tractor (`data/tractors/sport_4500.toml`) is a big
six-cylinder of about 780 hp fully built
(`data/garages/sport_4500.toml`, € 73,000). Supersport 3.6 t's
(`data/tractors/supersport_3600.toml`) is the class of choices: a 7.0 l
engine at 2700 rpm or a 6.06 l one at 3200 rpm, modified farm tires or
puller tires, and a short, middle or tall final drive to suit them and
the engine's build (either engine about 1000 hp fully built), pulled after building boost on
the launch ("optoeren"; `data/garages/supersport_3600.toml`, € 98,200).
Supersport 4.5 t's (`data/tractors/supersport_4500.toml`) is the 3.6 t's
made bigger: a 9.0 l engine at 2700 rpm or an 8.36 l one at 3200 rpm
(fully built about 1070 and 1310 hp on the stock turbo, 1260 and 1620 hp
on the top one), puller tires from the start and a stock or pulling final
drive, its own turbo (`data/garages/supersport_4500.toml`). Fully
built it full-pulls its sled in about 12 s from the sled moving, as the
class's best do. Its tractors carry a data logger: after
each pull the result offers "Log", the pull's speeds, slip, engine and
sled power, the weight on each axle, the nose's pitch and the controls
every 50 ms, against the distance or the time, the pull before it dashed
under it (`session::PullLog`; `tp_pull run --log log.csv` writes the same;
the settings' debug line offers it in every class). "Save" writes the
whole pull to one JSON file for diagnosis: the setup as the run had it,
every frame's controls, the result and its hash, and the log
(`scripts/run_summary.py` summarises one). In the classes without a
logger the result's floppy disk saves the same file. The envelope beside
either opens a message to the maker in the player's own mail app, as
"Report a problem" in the settings does (`problem_report.gd`): on Android
with that file attached, elsewhere asking the player to attach it. Its
engine is tuned on the pit board's Engine screen. Pro Stock's
(`data/tractors/pro_stock.toml`), the first Grand National class, comes
built for pulling: 3500 kg, the driver and engine set low, the weights at
4.0 m on a long frame, one 8.36 l two-valve engine without a governor, revving to 5400 rpm,
of about 2500 hp fully built on its stock turbo and 3000 hp on the top one, cut radials drawn nearly smooth, and a flame out of its huge stack when
it pulls hard (`data/garages/pro_stock.toml`); at its top level the crew chief reads
the log without saying what to try. Super Stock's
(`data/tractors/super_stock.toml`), the last class, is a Pro Stock with
its weight 30 cm further forward for a 10.6 l engine on methanol and up
to three turbo stages: about 1350 hp new, up to 4900 hp fully built
(`data/garages/super_stock.toml`). The mixture, rich to lean, is set on
the Engine screen in the water's place. Supersport 3.4 t and Limited
Super Stock are left out for now.

### Playing a run from a game

A game drives a run through `tp::session`: it creates a session once from a
`Setup` (the tractor, the sled as pulled today, the ground, the rules and the
control layout), then each frame calls `advance(controls, elapsed_ns)` with
the player's controls and the frame's real time, and draws
`blend(previous(), current(), alpha())`. The frame time decides only how many
1 ms steps run, so a run is the same at any frame rate; nothing allocates
after setup. `tp_pull run` plays its runs this way.

The loaders read their files through a function the game supplies
(`tp::data::ReadFile`), so the data can live wherever the game keeps it,
such as Godot's `res://`:

```cpp
const auto tractor = tp::data::load_tractor("res://data/tractors/farm_stock_light.toml",
                                            read_with_godot);
```

### The Godot front end

`app/godot/` is the game: a Godot 4.7 project whose scenes and UI are
GDScript, and a small C++ extension (`app/godot/extension/`) that hands
GDScript a `TractorPullRun`, the session above with the data read from
`res://data`:

```gdscript
var run := TractorPullRun.new()
var error := run.setup("res://data/tractors/farm_stock_light.toml",
        "res://data/sleds/light_class.toml", "res://data/tracks/ideal_clay_sand.toml",
        "res://data/controls/easy.toml")  # or pro.toml; "" pro, steering as given
run.set_controls(throttle, clutch_pedal, gear, steering, brake_left, brake_right)
run.advance(int(delta * 1e9))             # each frame, _process's delta
var snapshot := run.get_snapshot()        # what to draw, SI units, on the track
```

The scene passes `_process`'s `delta`, the frame's time (slowed or stopped
with `Engine.time_scale` for slow motion or a pause); the session alone turns
it into 1 ms steps. Controls held out of range, or not finite, read as held to
their range or at rest.

Build the extension with `cmake --preset godot && cmake --build --preset godot`
(it fetches godot-cpp and copies `data/` into the project), then open
`app/godot` in Godot 4.7 and play it.

The game plays a career (`data/careers/tractor_path.toml`, see "The
career") of seasons; the first is `data/seasons/sport_2500_promo.toml`,
the Sport 2.5 t at promo on ten tracks, against eleven scripted
rivals, named in the event file's
`[event.game]`. The season is saved as you play it, with your tuning
and your career, its class too (`user://season.toml`, `tp::data::SeasonSave`): at the
next launch the start screen asks whether to continue it, at the next
event, to start a new season (your career carries over) or a new career
(the garage's start money, nothing bought; on a second tap, here or in
the settings). An event is saved too, after each of your pulls and
decisions: continued, it goes on where you left it, the rivals' pulls as they
were (`field::LiveEvent::restore`: the draws come from the season's seed,
the distances from the save, so nothing is simulated again). A pull you did
not finish is yours to pull again.
A save the game cannot read (from a newer version, or damaged) is never
written over: a screen says so and offers the online career or a new one,
and the file is set aside as `season_unread_<time>.toml`.
In a browser the game keeps a second copy of these files in localStorage
(`BrowserCopy`), as Safari sometimes cannot open the database Godot keeps
them in.
A finished season is kept for its career, which the next season starts
with. You pull the class's reference tractor as your garage has it (see
"The garage"). The start screen shows the next event and its track.
"Practice" is a free pull on the track; "Garage" spends your prize money;
"Event" goes to the event's board, where the rivals' pulls and the
sled operator's verdicts fill in as they are simulated (the rivals try
their gears from the start screen on). When you are due, you pull: a test
pull, a pull, a re-pull or a pull-off, each on the sled as the operator has
set it, counted by the NTTO rules as for everyone. Before every pull the
pit board sets the tractor (see "Tuning before a pull": the weights,
the rear tires' pressure and an adjustable hitch, kept for the season),
with the day's track on a card (its grip, how firm it is, and a crew
chief's tip) and the tractor drawn as set; it names the controls the
settings picked. The gear in the
start screen's top right corner opens the settings: the layout, easy or
pro, and the steering, the slider or tilting the phone, kept on the device
between launches. After a test pull on a
changed sled you keep it or pull again. Then the event's top ten and the
season's (points per place), and the next event. During a pull the HUD
shows a boost gauge in the top left (the turbo's pressure in bar, full
boost marked: `engine.turbo.full_boost_bar` in the engine's file), the
rev counter (stall and rated speeds marked), gear, speed,
distance and a bar down the track to the full-pull line, with the
push-down's stretch in orange ("PUSH-DOWN" beside it once it comes on).

Every pull is your whole turn (see "From the parking to the sled and
back"). You start in your bay in the parking, behind the start line on the
right, with the rivals' tractors in the bays behind yours. Drive out along
the return lane on the right, into the lane past the sled, and back up to
it in reverse ("-" from N puts R in): a white mark on the track shows where
the hitch should stop, the cameras frame the hitch and the hook as you come
close, and the HUD says how far to go and which way to steer. Stand still
there and the chain goes on. Creep forward to take up the slack; once the
chain is tight, press the clutch, stand still and put the pulling gear in.
While you stand ready the official on the left past the start line raises
the red flag; after 2 s it turns green and the pull is on (moving or
letting the clutch in before that lowers the flag again). In the easy
layout, let go of the gas: the clutch assist presses the clutch and the
brakes hold the tractor for
you. A second official, down the track from 80 m,
walks ahead of the tractor towards the full-pull line, the green flag up
while the pull is good. The moment the pull is over (a full pull, the sled
stopped, a disqualification) both wave red: stop, close the throttle. A
light on top of the full-pull gantry and a lamp on the HUD
show the same, green GO and red STOP. Then back off in R to release the
chain, and drive back down the return lane to your bay while the sled
drives itself back to the start line. The result comes once you stand in
your bay. The chalk lines count only in the pull.

The pull scene (`scenes/pull.tscn`) draws the run at a club venue, built
from the run's sizes (`get_dimensions()`), in a bright style that stays
cheap on a phone:

- the tractor: hood, grille, cab with the driver, fenders in glossy paint,
  rear tires with tall chevron bars and rounded shoulders on dished rims,
  the wheelie bar and the drawbar at their real places, the front weights
  and the rear ones (behind the axle, then under the belly, then just
  ahead of the rear wheels) as the ballast is set, soft exhaust smoke that
  turns black under load, dirt thrown by a spinning tire and dust behind;
- the sled: frame and gooseneck, the pan and the berm of loose soil it
  pushes (`Snapshot::berm_m3`, from the simulation), the weight box
  riding forward, the operator under a canopy and the lamp that turns
  from green to red; the chain as links, darker as it pulls;
- the track: ruts with the lugs' prints behind the rear tires, and behind
  the sled the wide band its pan smooths over them (`TrackMarks`), on clay
  whose clods catch the low sun;
- the venue: fences and straw bales, distance boards every 10 m, a
  grandstand and a bank full of people who sway and cheer louder as the
  sled nears the full-pull line, waving flags, the full-pull gantry, a
  scoreboard showing the sled's distance, tents and a barn, farmland, a
  tree line and hills all round, under a deep summer sky with soft
  shadows and a little glow. The cameras shake a little with the work.

The trees, tents, barn and clouds are CC0 models from Kenney's starter kits
(`app/godot/assets/kenney`, credited in its README). Everything else is built
in code: the people (`People`, one low-poly figure, standing or seated) and
the rest from primitives (`Art`). Repeated things (lugs, bolts, the crowd,
the tree line) are MultiMeshes, so a thousand people cost one draw call.

You drive on the touch screen, in the easy or the pro layout. Both have a
steering slider under the left thumb, which springs back to straight ahead
when let go; a hand throttle under the right, moved by sliding it like a
lever (a touch alone does not move it) and staying where it is left, as a
tractor's does; and beside it gear buttons, "+" and "-" ("-" steps down
to N and then R standing; under way only to the lowest gear the gearbox
allows, so a thumb cannot knock it out of gear mid-pull), with the gear
in shown between them: "5 › 7" on blue while a change waits for the
clutch. Both thumbs work at once. In the easy layout the clutch assist
works the clutch, and closing the throttle also puts both brakes on once
the clutch is out (`brake_off_the_gas` in `data/controls/easy.toml`): let
go of the gas and the tractor stops and stands; a brief lift in the pull
barely brakes. The pro layout
adds, on the left above the steering, a clutch slider, pressed at the top
and in at the bottom, which starts pressed and stays where it is left, so
you slip it in and leave it (a gear goes in only with the clutch pressed,
but one: see "Shifting down under load"),
and the left brake beside it; the right brake is on the right beside the
throttle, so each side's brake is under its own thumb. The brakes are off
again when let go. Every control has its own colour and label: GAS green,
CLUTCH blue, BRAKE L and R red, STEER white. The clutch slider marks the
stretch of its travel where the clutch slips, lighter, with a line where
it bites (where the plates first touch); below the stretch it grips fully.
Both come from the tractor's clutch (`clutch::engagement_range`).

With tilt steering (in the settings) the steering slider goes: you steer by
rolling the phone like a steering wheel, its left side down to steer left;
35° either way is the steering control's end. It steers gently at first,
so small corrections stay small, and the first 3.4° or so steer nothing
(the steering's 3 % dead zone). In the easy layout the wheels reach full
lock at about 25°, and rolling on to 35° adds the steering brake. However
you hold the phone when you tap Pull is straight ahead, so it works
sitting or lying down. Lying flat, the
steering holds. Without a gravity sensor the accelerometer
does; a device with neither keeps the slider. Godot
reads the phone's sensors only when the project asks for them
(`input_devices/sensors/enable_gravity` and `enable_accelerometer` in
`project.godot`, off by default since Godot 4.3).
"cam" switches between the cameras: the chase camera, a close one just
behind the tractor that turns with it (the tractor about two thirds of
the screen's height), the cab (at the driver's eyes, looking over the
hood) and beside the tractor; in a practice
pull "again" (on lifting the finger on it) starts the same pull again, and
"menu" goes back to the start screen (an event's pull counts: neither is
there). On a desktop the mouse works the same controls, and for
development the keyboard (W throttle, A and D steer, digits for a gear,
minus for reverse, Space clutch, Q and E brakes, C camera, R again, M
menu) and a gamepad
(right trigger, left trigger for the clutch, left stick, shoulder buttons
for the gear, X neutral, Y camera, Back again) do too.

`scripts/godot_test.sh <godot binary>` plays the scene with a scripted
driver and checks the views follow the run, drives it with simulated
fingers on the touch controls (and tilt steering with a simulated motion
sensor), plays an event's flow (start, the settings, practice, the
event with three rivals, its top ten and the season's, the next event) on a
practice season, drives a whole turn headless with a scripted driver (out
of the bay, backing up to the sled, the flag, the pull, back to the bay),
then plays two scripted runs
and checks they end in the same state as `tp_pull`'s. The tests run
headless; two snapshots are drawn by the renderer (under Xvfb if there is no
display). To look at the scene without a display, take the snapshots in a
shot list (`app/godot/tests/shots/*.cfg`: per shot the tractor, sled,
track, class look, dealer model, time of day, layout, distance down the
track and camera, or a free camera; see `tests/snapshots.gd`):

```bash
xvfb-run -a -s "-screen 0 1280x720x24" /path/to/godot --fixed-fps 60 \
    --rendering-method gl_compatibility --resolution 1280x720 --path app/godot \
    --script res://tests/snapshots.gd -- res://tests/shots/pro_stock.cfg /tmp/shots [cab ...]
```

### Playing it on a phone, on Windows or in a browser

The latest game on `develop` plays in any browser at
**https://wversteeg.github.io/TractorPulling/**, on an iPhone too. On a
phone, "Add to Home Screen" (Safari's share menu) installs it as an app
that opens full screen. CI's `pages` job publishes it after every push to
`develop` whose builds, tests and games all passed; it needs the
repository's Settings → Pages → Source set to "GitHub Actions" (once).
It is a release export: about 65 MB, 26 MB compressed.

Every CI run exports the game (the `export` job) and keeps it for 30 days:
open the run on GitHub's Actions tab and download, under Artifacts,
`tractor-pulling-android` (a debug APK for phones and the emulator),
`tractor-pulling-android-release` (the same as a release build, for phones
only: use this one to judge the speed and the heat),
`tractor-pulling-windows` (unzip it and run `TractorPulling.exe`) or
`tractor-pulling-web` (unzip it and serve the directory over HTTP, e.g.
`python3 -m http.server` in it, then open `http://localhost:8000`). On a
phone, allow your browser or file manager to install unknown apps, then
open the APK; on the emulator, drag the APK onto its window. Every APK is
signed with the same debug key, so a new one installs over the last.

To export locally (Linux), build the extension for each platform, install
Godot's export templates for its version (with `android_source.zip`: the APKs
are Gradle builds), Android platform 36 and build-tools 36.1.0, and run the
export script:

```bash
for preset in godot godot-android-arm64 godot-android-x86_64 \
    godot-android-release-arm64 godot-windows godot-web; do
    cmake --preset "$preset" && cmake --build --preset "$preset"   # godot-web: source emsdk_env.sh first
done
ANDROID_HOME=~/Android/Sdk JAVA_HOME=/usr/lib/jvm/java-17-openjdk-amd64 \
    scripts/godot_export.sh /path/to/godot   # build/export: the APKs, windows/ and web/
scripts/web_game_test.sh build/export/web   # the web game starts in headless Chrome
```

#### Keeping the career online

In the web game and on Android a player can sign in with Google to keep their
career online (`CloudCareer`, `GoogleSignIn`, `AppSignIn`; the settings' "Keep
online"). Every build with it talks to the real project: a fork names its own,
or empties the names. It needs a
Firebase project, whose three names go into `[cloud]` in
`app/godot/project.godot`; while they are empty, nothing of it shows. They are
no secrets (every web page that uses Firebase shows them): the rules in
`firebase/firestore.rules` guard the careers. Once:

1. On console.firebase.google.com make a project, on the free Spark plan,
   without Analytics.
2. Authentication → Sign-in method: turn on Google.
3. Firestore Database: create it in production mode, in a European region
   (it cannot be changed later); under "Rules" put the contents of
   `firebase/firestore.rules` and publish.
4. Project settings → General: "Project ID" is `firebase_project_id`. Add a
   web app there (without hosting); the `apiKey` it shows is
   `firebase_api_key`.
5. On console.cloud.google.com, in the same project, under Google Auth
   Platform → Clients, open "Web client (auto created by Google Service)":
   add `https://wversteeg.github.io/TractorPulling/` to the authorised
   redirect URIs, with the slash at the end. Its client ID is
   `google_client_id`. Never put its secret in the repository.
6. Under Google Auth Platform → Branding fill in the game's name, the
   e-mail address and the privacy policy's page, and under Audience publish
   the app: before that only the test users listed there can sign in.

The browser keeps the key that keeps a player signed in (Firebase's refresh
token, in `account.cfg` and its copy in `localStorage`) until they sign out,
as Firebase's own SDK does in IndexedDB.

`scripts/firebase_test.sh /path/to/godot` plays signing in, saving and
deleting against Firebase's own emulator on this machine, with those rules
(Node, and Java 11 or later). Run it after a change to the rules or to
`CloudCareer`.

On Android the phone's browser signs in with the same "Web client": Google
answers to the web game's address, whose page passes the answer on to
`web/signed_in.html`, published beside the game: its button opens the app, by a
link that `tools/godot/app_link` puts in every Android build's manifest. So the app's sign-in needs
the web game online with that page, and no Android app or SHA-1 in Firebase.
Do not limit the API key to websites in Google Cloud: the app uses it too.

On Windows it goes the same way; the game puts its link in the player's own
part of the registry while it waits for the answer, and takes it out after
(at its next launch, if it was closed while waiting).
Only an exported game can sign in, not one played from Godot's editor.

#### Google Play

`scripts/godot_export.sh --play` makes the release build for Google Play: an
app bundle (`.aab`) for phones (arm64), with the extension's release library
and the build's number as its version code, which Play wants higher at every
upload. Godot builds it with Gradle, which downloads its tools on the first
run. `scripts/check_play_bundle.py` then checks it: the target API,
the libraries' 16 KB alignment, the data files, the licences and the signature.

```bash
cmake --preset godot && cmake --build --preset godot
cmake --preset godot-android-release-arm64 && cmake --build --preset godot-android-release-arm64
ANDROID_HOME=~/Android/Sdk JAVA_HOME=/usr/lib/jvm/java-17-openjdk-amd64 \
GODOT_ANDROID_KEYSTORE_RELEASE_PATH=~/keys/upload.jks \
GODOT_ANDROID_KEYSTORE_RELEASE_USER=upload \
GODOT_ANDROID_KEYSTORE_RELEASE_PASSWORD=... \
    scripts/godot_export.sh --play /path/to/godot   # build/export/play/tractor_pulling.aab
```

It is signed with your upload key; Google signs what players install with a key
it keeps (Play App Signing). Make the upload key once, on your own machine, keep a
backup, and never commit it:

```bash
keytool -genkeypair -keystore upload.jks -alias upload -keyalg RSA -keysize 4096 -validity 10000
base64 -w0 upload.jks   # for the first secret below
```

For CI to sign `develop`'s builds, set three repository secrets (Settings →
Secrets and variables → Actions): `ANDROID_UPLOAD_KEYSTORE_BASE64`,
`ANDROID_UPLOAD_KEY_ALIAS` (`upload`) and `ANDROID_UPLOAD_KEY_PASSWORD`. The
bundle is then in the run's `tractor-pulling-play` artifact. Without a key, as
on every pull request, it is `tractor_pulling-debug-key.aab`, signed with the
debug key: a check that it builds, which Play refuses. A phone with one of the
APKs must uninstall it (its save goes too) before it can install the game from Play:
the keys differ.

The bundle carries the shop's plugin, [Godot Google Play
Billing](https://github.com/godot-sdk-integrations/godot-google-play-billing),
fetched by the script at a pinned version; the APKs have none, so nothing
can be bought in them. Every Android build has the internet permission, to
keep the career online (what to fill in for that in Play's forms:
[`store/`](store/README.md)). For now every
build includes the game without ads (`shop/ad_free_included` in
`project.godot`) and sells nothing. To sell it:

1. In the Play Console make a one-time product `ad_free` at € 15, with one
   "Buy" option, and activate it. It needs a payments profile and a bundle with
   the billing plugin uploaded.
2. Set `ad_free_included=false`, and upload that build: the public one, so
   without the settings' buttons for testing (money, a class to start in).
   The web game loses them with it. Add the testers as
   licence testers in the Play Console: they buy without paying.
3. Vouchers are the product's promo codes, for one use each: one code a
   player, at most 500 a quarter, each valid until the date you set, a year at
   most.

With `ad_free_included=false` the bundle also carries the ads (U-66):
[Poing Studios' AdMob library](https://github.com/poingstudios/godot-admob-plugin),
fetched and checked by the script, and put in by `tools/godot/ads_export`.
Until our own numbers are in `project.godot` they are Google's test ads,
which pay nothing.
Never tap a real ad of your own; Google closes accounts for it. To earn from them:

1. At AdMob add the app, and an ad unit of the kind "Interstitial". Put the
   app's number (with a `~`) in `ads/app_id` and the unit's (with a `/`) in
   `ads/after_event_unit`. They are no secrets: every copy of the game holds
   them.
2. Under Privacy & messaging make and publish the message for European
   regulations. Without it players in Europe get no ads at all.
3. In the Play Console say that the app contains ads and uses the
   advertising ID, for 13 and up, and fill in the data safety form with what
   Google lists for its Mobile Ads SDK. The privacy policy is at
   https://wversteeg.github.io/TractorPulling/privacy.html (U-67); keep its
   text true when the game changes what it does with data.

The store page's texts, banner and screenshots, in English and Dutch, are in
[`store/`](store/README.md).

Our own sponsors (U-71) need none of this: a logo and a few lines in
`app/godot/assets/sponsors` put a company along the track and on the sled for
every player; see the [README there](app/godot/assets/sponsors/README.md).
With one listed, say in the Play Console that the app contains ads.

Each export carries its build: "Build N · commit" at the bottom of the
settings and first in the game's log. N counts the commits along the
first parents, so every merge commit on `develop` adds one; the script
needs the whole history for it (`git fetch --unshallow` in a shallow
clone). A pull request's build in CI says "Build N + PR P · commit": the
`develop` it builds on and the PR's own commit. A game
run from the project itself says "Development build".

The Windows extension is cross-compiled with MinGW-w64
(`g++-mingw-w64-x86-64-posix` on Debian and Ubuntu), as Godot builds its
own Windows releases; the preset builds `tp_pull.exe` too. CI runs it on
Windows and checks it gives Linux's results (`scripts/platform_runs.sh`:
the scripted runs' state hashes and a whole event), and starts the
exported game there.

### The web build

The simulation, the data loaders and `tp_pull` build to WebAssembly with
Emscripten, at the version Godot 4.7.2's web export templates were built
with (4.0.20: they print it at start-up).
The tests run under Node, and CI checks `tp_pull` gives Linux's results
there too. The `godot-web` preset builds the extension as a side module for
Godot's web export (the "nothreads" templates with extensions support):

```bash
git clone --branch 4.0.20 https://github.com/emscripten-core/emsdk.git
emsdk/emsdk install 4.0.20 && emsdk/emsdk activate 4.0.20
source emsdk/emsdk_env.sh
cmake --preset web && cmake --build --preset web && ctest --preset web
scripts/platform_runs.sh node build/web/tools/tp_pull.js
cmake --preset godot-web && cmake --build --preset godot-web
```

The web game (the `Web` export preset) uses Godot's templates with
extensions support and without threads, so it needs no cross-origin
isolation headers and runs from any static file host. It draws with
Godot's Compatibility renderer (WebGL 2), the only one Godot has on the
web, and is an installable web app: "Add to Home Screen" on an iPhone opens
it full screen. Godot's web build reads no motion sensors, so it steers
with the slider, not by tilting. CI starts it in headless Chrome
(`scripts/web_game_test.sh`: the season loaded through the extension, no
errors in the console).

## Requirements

- CMake 3.25+ and Ninja
- GCC 12+ or Clang 16+
- clang-format and clang-tidy (for development)

GoogleTest, Google Benchmark and toml++ are fetched automatically on first
configure; godot-cpp too with the `godot` presets. The game needs Godot 4.7.

## Build and test

```bash
cmake --preset debug && cmake --build --preset debug
ctest --preset debug --output-on-failure
```

Other presets: `release` (also builds `build/release/bench/core_bench`) and `asan-ubsan`.
The `debug`, `asan-ubsan` and `web` test presets and `scripts/android_test.sh`
leave out the balance tests (label `balance`: whole events and seasons, minutes
each without optimisation, under Node or on an emulator); the `release` preset
runs every test.

### Android

The Android presets cross-compile everything (core, data loading, tests,
benchmarks and the tool) with the Android NDK, for Android 7 (API 24) and
newer, the oldest the current Godot supports. Set `ANDROID_NDK_HOME` to an
NDK, ideally the version CI pins (29.0.14206865, the one Godot uses):

```bash
export ANDROID_NDK_HOME=~/Android/Sdk/ndk/29.0.14206865
cmake --preset android-arm64 && cmake --build --preset android-arm64    # phones
cmake --preset android-x86_64 && cmake --build --preset android-x86_64  # emulator

# Run the tests (and a whole event) on a phone or emulator connected over adb;
# with the event's output from another platform, check it matches line for line
scripts/android_test.sh build/android-arm64 [expected_event.txt]

# Run the benchmarks on a phone and check them against the speed budget
scripts/android_bench.sh build/android-arm64
```

CI builds both and runs the x86_64 tests on an API 24 emulator, so the
regression hashes are checked on Android's own C and C++ libraries too, and
the club event must print exactly what it prints on Linux.

See [CLAUDE.md](CLAUDE.md) for architecture, conventions and the roadmap, [docs/architecture.md](docs/architecture.md) for class and sequence diagrams, [docs/conventions.md](docs/conventions.md) for units and sign conventions, [docs/performance.md](docs/performance.md) for the speed budget, and [docs/future_improvements.md](docs/future_improvements.md) for what is deliberately left for later.

## License

MIT, see [LICENSE](LICENSE).
