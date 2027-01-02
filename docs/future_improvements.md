# Future improvements

Ideas, known simplifications and things put out of scope along the way, so
they are not lost. Each entry says what it is and why it was deferred. When
something is consciously left out of a step, add it here; when it gets built,
move it out (the PR and the code are its record).

The roadmap in [CLAUDE.md](../CLAUDE.md) ("Later") stays the source of truth
for the big features; they are repeated at the end for completeness.

## Track and soil

- **Prepared top layer over a base.** Tracks are built as a base with a
  worked top layer. One soil layer is modelled for now; a top layer would
  improve the feel (grip that changes once the tires dig through it).
- **Wear during an event.** Each pull leaves ruts and loosens the surface,
  and the track dries out or is watered between classes. Needs a track state
  that persists between runs.
- **Lane-to-lane differences.** Lanes are prepared and worn differently;
  one lane per track for now.
- **Left and right differences.** The two halves of a lane can grip
  differently (a wetter side, a softer edge), which makes a tractor drift
  on its own. The hard and weak spots now lie somewhere across the lane
  (one under one rear side spins that side), but the soil itself is one
  surface across the width. Equal sides stay the default. Deferred to be
  built together with more track changes.
- **The lane wears.** Every pull leaves its tracks: ruts, a groove from the
  knives, firmer and looser lines. A crew sees more with every pull (the
  crew's report sharpens), but the spots themselves stay as laid; the lane
  could change with the pulls on it, and a line others have pulled could
  grip differently.
- **Weak spots only bite near the grip limit.** In most pulls the engine
  against the sled's drag limits the tractor, not the tires' grip, so a
  weak spot costs the farm tractors little and turns them hardly at all;
  it matters in a launch with wheelspin and in the heavier classes, whose
  tires work near their limit (a Sport 4.5 t goes tenths of a metre off
  line).
- **The pan's width.** Where the sled meets the spots its pan is taken as
  2 m wide for every sled (sled::kPanHalfWidth_m): the sleds' data give the
  pan's area, not its width. The game draws it as wide as the sled, 2.55 m.
- **Scripted pullers do not steer.** The rivals' crews choose where their
  sled starts, and the drivers then pull straight; one that drifts off its
  line does not correct.
- **Automatic test pull.** The sled operator sets the push-down from a test
  pull on the day's track. A reference tractor could run that test pull and
  choose the push-down for a target distance.
- **Tires digging in.** A tire spinning on the spot digs a hole that holds
  the tractor back (`tire::Digging`), but its grip in the hole is the
  ground's as before, and the hole's depth does not depend on the soil
  (one rate per tire on every track). The farm tire's grip past its peak
  falls with the track's fall-off and its own smear at speed; a steeper,
  tire-own fall-off (Gemini: about half the peak at 75 % slip) made every
  farm-tire launch spin out without a driver who plays the throttle (only
  the Supersport's scripted drivers do, `driver::Plan::spin_ease_slip`), which
  the scripted pullers do not.
- **Shear by tread, not by tire.** A tire's bars shear the track's
  cohesion by its tread alone (`tire::tread_shear_bite`: farm, cut, puller,
  radial), the same for every class. The front tires (ribbed) and the
  sled's wheels (smooth) shear none, so on the clays they hold less sideways
  than a rear tire: turning slowly on a cohesive track the tractor now
  steers about as much as its wheels point, or a little more (the rear
  holds better than the front), where it understeered a little before
  (`VehicleSteering.TurnsAtTheGeometricRateWhenSlow`, within 5 %). A farm
  tire's blunt lugs ride on a hard, dry clay (`lug_bearing_mpa`), so the
  stock farm tire grips less there than on the softer clays and the
  clay-sand; a cut tire grips about as much there as on the firm loam, a
  puller tire far more.
- **Tire deflection that follows the load.** Brixius' mobility number uses
  the tire's working deflection as a fixed size; a deflection that follows
  the load (and tire pressure as a tuning setting) would make light and
  heavy setups differ more.

## Sled

- **The operator's gear choice.** The weight box's gear (75 to 90 m) is
  set per class and per track in the data; the scripted sled operator
  does not change it from the test pull, nor between pull-offs, as a real
  operator may (an earlier gear makes the sled harder sooner).
- **The pan's front lifting.** The pan lies flat: with these classes'
  tractors a real sled's pan stays down. Stronger classes (and trucks, their
  hitch at 1 m) lift its front at the start; a model of it (a rigid plate
  on soil, the chain's upward pull ahead of the pivot against the pan's
  load, ploughing less while up) was tried and left out until they come.
- **Tire load sensitivity everywhere.** Only the Sport classes' puller
  tires grip less per unit of load above their reference load (the chain,
  hooked low, pressing them down); the light class's tire, whose tractor
  stalls before it spins on most tracks, keeps the plain Brixius curve.
  The reference load is a fixed number per tire, not the tractor's own
  share at rest after its tuning.
- **Free weight's name.** The garage part that frees the weights is still
  `garage::Part::kBallastMass`, its key `ballast_kg`: renaming it
  (`kFreeWeight`, `free_weight_kg`) touches every garage file, the setup
  screen and the career saves, which keep parts by name.
- **The pan held up, simply.** Until the push-down engages, the cylinders
  hold a fixed share of the pan's load on the wheels (`pan_held_share`)
  and drop it as the push-down ramps in, or when the box passes its trip
  point (`pan_trip_share`, so far on the Supersport 4.5 t sleds only): the
  pan's back does not rise or fall as a body, and its drag is not tied to
  how high it is held. The game does not yet show the pan's back lifted (docs/plans/sled_pan_drop.md).
- **Knife penetration.** Knives cut at their set depth up to a soil
  strength of 2 MPa and shallower beyond it; how deep a knife actually
  reaches could follow from the load on the pan and the blade's shape.
- **Where thrown soil lands.** The rear tires' thrown soil lands in front
  of the pan at once, a fixed share of it. Where it falls (it lies on the
  track until the pan reaches it, or flies straight at the sled when the
  tires spin hard) and how much the pan's width catches could follow from
  the tractor's track width and wheel speed.
- **Drag after the push-down.** Once the push-down is fully engaged the
  drag grows only with the berm and ploughing; on hard tracks the sled
  stays touchier than on soft ones.
- **The box's travel and the push-down are set apart.** The weight box
  reaches its stop after a fixed 88 m of the sled's travel, the push-down
  wherever the track and the operator put it. Set later than 78 m, the box
  is at its stop before the push-down is fully on; set earlier, the box
  still moves after it. A real sled operator sets both, and a sled whose
  box gearing follows the push-down setting would keep the drag's top
  where the push-down ends.
- **Tracks matter less now that the drag tops out.** With the drag flat
  from 88 m, the six shipped tracks end within about 2 m of each other for
  the reference tractor (firm loam and ideal clay-sand give the same
  distance). Heavier classes and more along-track variation (see "Later")
  should spread them again; worth checking when milestone 6 adds classes.
- **The pan is drawn longer than it drags.** The sled shows its pan
  from under the front back to the middle of the sled,
  as real ones are, and the track's smoothed band starts at its back edge;
  the simulation has the pan's contact at one point, 5.5 m ahead of the
  wheels, where it feels the hard spots. A pan whose load spreads over its
  length would feel a spot as it slides over it, and the spots would line
  up with the smoothed band.
- **The push-down is drawn larger than it is.** The game lifts the sled's
  rear wheels 15 cm with the push-down fully set, so that it shows from
  the tractor; a real sled lifts them a few centimetres.
- **Only the knives' drag grows with speed.** The knives throw the soil
  they cut up to the sled's speed (P-41); the pan's own ploughing and the
  berm do not depend on speed. The pan's front bulldozing the track's
  loose top layer would add a little more, as the square of the speed; it
  needs the depth of soil it moves, which the pan model does not have.
- **Sled pitch.** The sled shares its weight between wheels and pan
  quasi-statically; it does not pitch or bounce.

## Tractor

- **A breakage leaves no trace.** A broken tractor is fetched by the
  pickup, but there is no smoke, noise or oil on the track.
- **The pickup drives a set route.** It has no engine or tires of its own,
  nothing stops it, and the puller's tires do not drag it (`tp::tow`).
- **Only the player backs off for the pickup.** Near the pile the turn
  waits without a time limit until the driver has made room (`tp::turn`); a
  scripted puller that is to drive its own turn there must reverse too.
- **The rear tires as one linear spring.** The rear axle rides on the
  rear tires as one spring-damper (chassis::Params::rear_tires): their
  stiffness from the working deflection at the set pressure, linear in
  the load, a fixed 10 % of critical damping. A real tire stiffens as it
  squashes (its carcass carries some load without air), and each side
  rides on its own tires (no roll). The body points are measured on the
  tires at their reference pressure, so a softer tire lets the hitch sit
  lower; a puller who lowers the pressure might raise the hitch a hole,
  which the game leaves to them.
- **A Pro Stock's spinning radials.** The cut radials' grip spun fast
  (the traction curve past its peak, its squirm) is tuned from the class's
  videos, not measured; worth checking against more pulls now that the
  ride height and the lighter weights changed how the class pulls.
- **A tire that bites too hard does not bog the engine.** Pullers keep
  some wheelspin on a grippy track: a spinning tire works as a slip
  clutch, taking the sled's sudden jumps in drag (the knives biting, the
  push-down coming on, a soft spot) while the engine stays in its power
  and boost band; a tire that bites hands each jump to the engine, which
  drops out of boost and stalls. On most tracks the drag rises smoothly, so
  more grip never costs: a too-soft tire loses only by its lugs squirming.
  The dry, hard tracks now have a few mild hard spots where the drag jumps
  (track::HardSpots), and there a tire that slips a little more lets the
  engine dip less at each spot; but the spots are short and the tractor's
  momentum carries it through, so it does not yet decide the best
  pressure. Longer or stronger spots, or soft patches where the pan digs
  in, could make it count. The nose does not come up from the
  grip itself: the pull at the hitch is what the sled asks, so more grip
  only lets the tractor hold a heavier drag before it spins.
- **No roll, so no sideways load transfer.** Side forces do not shift load
  between the left and right rear tires; both sides carry half the rear load.
- **The differential's coupling is viscous.** The pulling tractors'
  differentials pass torque in proportion to the sides' speed difference
  (a viscous limited-slip one), up to a cap where the tractor sets one
  (`coupling_limit_nm`, the Supersport's: it gives way to a hard brake).
  A lock that holds the sides together until a set torque and then slips
  (a clutch-type limited-slip, or a dog lock the driver engages), static
  below the cap rather than viscous, is not built; the scripted rivals do
  not steer back (see "Later" in CLAUDE.md), so their drift stays within
  the lane.
- **Brakes hold by Newton steps.** A brake that would carry its side
  through rest holds it with the torque found by up to eight steps: Newton
  steps (one more solve per held side), then, once a single held side is
  bracketed, Illinois false position, which a kink in the step's response
  (the axle coming to rest) cannot throw off. Both sides held at once only
  get Newton steps. In gear a held step costs about 550 ns against 355 ns
  for a plain one (x86-64 release). Brakes have no fade or pedal feel.
- **Combined slip, simply.** A rear tire's side grip is cut by its traction
  (a friction ellipse against full bite) and by its slip (1 - |s|), and the
  side force does not take grip from traction in turn. A proper combined-slip
  model would let both trade off along the sliding direction.
- **Front tires' rolling drag along the body.** Their rolling resistance acts
  along the body, not along the steered wheels (a few degrees off).
- **The sled sideways, simply.** The pan's drag (friction and knives) acts
  against its sliding direction for the sideways part, while the forward
  resistance keeps its full value; the knives, sitting in their grooves,
  probably hold the sled harder sideways than plain friction does; the berm
  only drags along the track. The weight box is a point mass for the yaw
  inertia.
- **Tires on the chalk, simply.** A tire is out when its outer edge, taken
  at the axle and as wide as its section, reaches the line; the contact
  patch's own length and the tire's bulge are left out.
- **Steering is instant.** The front wheels take the asked angle at once; a
  steering rate (the driver turning the wheel) belongs in the input mapping.
- **Rear tire compliance and sinkage.** The rear axle stays at the tire
  radius; a springy rear tire would soften launches and let the tractor
  squat, and a tire digging its own hole, which tilts a real tractor back
  and helps the front up at the end of a pull, does not pitch the body.
- **Centre of gravity moving with pitch.** When the body pitches, the centre
  of gravity's shift along the track does not feed back into the longitudinal
  motion (second order).
- **Driver mass and ballast.** Class weight includes the driver, and tractors
  are ballasted to the class limit; neither is modelled separately yet.
- **Class rules not checked.** Engine layout (cylinders, turbo), rubber tires
  only and the wheelie bar's strength are rules the simulation does not
  model, so the class check skips them.
- **Heavier classes.** Each class needs its own tractor, tire and sled data;
  in stronger classes wheelspin matters more than engine torque.

- **The other classes' sound.** Only the Super Stock, the Supersports and the Pro Stock have
  loops made ahead (`tools/sounds`, `engine_loops.gd`), cut from
  recordings; the other diesels still have the sound made as it runs
  (`engine_sound.gd`), to be replaced the same way, class by class.
- **A turbo's size.** The engine's sound takes a turbo's size from its
  full boost: a small, high-boost turbo sounds as a big one. A turbo's own
  size (its compressor's inlet, as the class rules limit it) in the
  engine file would tell them apart.

## Gearbox

- **The powershift step's clutch packs.** A gear shifted down under load
  goes in at once: the axle and the wheels keep their speed, the input
  shaft stands in for the packs' side and takes the new gear's speed, the
  engine giving that momentum, and the main clutch's slip stands in for
  the packs'. Since the input shaft really stays with the engine, that
  bookkeeping adds a little energy (some 0.2 kJ for 6th to 5th: the input
  shaft gains about 0.95 kJ, the engine gives up about 0.8 kJ), against the
  clutch's several kJ of slip. A real step slips its own packs over a
  set time, with the torque handed from one to the other, at their own
  capacity rather than the main clutch's.
- **What a big step does.** The pulling gears 5th to 7th are about 10 %
  apart, but 5th to 4th asks the engine to turn 58 % faster; that energy
  comes from the tractor's motion, through the slipping clutch and the
  tires, which brake. The tractor slows while the sled rolls on: the chain
  goes slack for a moment and then snatches. That is the physics of such a
  big step, not of the model; the shipped gearbox has eight gears, a real
  pulling tractor's powershift more and finer ones, which would be worth
  data of their own.
- **Which gear starts the sled is a cliff.** As the clutch comes in, a
  gear too high pulls the engine below its turbo's boost and it stalls
  within metres; one gear lower pulls nearly as far as any. The scripted
  driver lets the clutch in over a fixed time, and a longer slip does not
  move the cliff. Real drivers start a gear higher with a slipping clutch
  and more revs; a clutch or launch model with more to it (a slipping
  clutch held at a set engine speed) would let technique move it.
- **The governor gives speed, not metres.** With the governor at 2650 rpm
  the tractor pulls faster in the same gear, but in the scripted pulls the
  tires' grip, not the engine, ends the pull, so it barely changes the
  place. Its worth to a player is the higher gear and the speed; a sled
  whose drag grows with speed, or a scoring that counts time, would give
  it more.
- **The rivals' parts are drawn one by one.** Each rival draws each part
  of its tractor on its own, so few have every part at the top: the field
  is tuned by its ranges to sit a step above the garage, not by drawing
  whole careers. Drawing a rival's career level and its parts around it
  would make the field's spread easier to read.
- **Up under load.** Only shifts down, a gear or two
  (`load_downshift_gears`, the garage's powershift), once a pull
  (`shifts_per_pull`); a powershift that also shifts up under load, or a
  second shift a pull as an upgrade, are left out.
- **When a pull is under way.** Past `vehicle::kUnderWay_m_s` (0.3 m/s) the
  gearbox goes no lower than its floor, the same for every class. If classes
  ever set it differently, it belongs in the class rules in `data/`.
- **The rivals shift by the rev counter alone.** A scripted driver shifts
  once the engine falls below their share of its rated speed; one who also
  reads the sled's distance, the wheelspin or the chain would shift later on
  a track where the tires spin first (dry hard clay).

## The turn

- **The held sled never moves.** Before the flag the sled stands still
  however hard the chain pulls; a real one is held by its operator and its
  pan, and a tractor pulling too hard could drag it.
- **The chain eases a braked tractor back.** With the drive out a
  stretched chain pulls the tractor back physically, but one held on its
  brakes (the easy layout holds it so) only creeps, so the jolt that ends
  the creep could stay in the chain. Waiting for the flag with the drive
  out, the turn moves the standing tractor back to the chain's length at
  5 cm/s (`turn::kChainEasesBack_m_s`), its brakes on or not; the flag waits
  until it has.
- **In the pull the drawbar never pulls back.** There the drawbar is taken
  as the sled's drag, which holds the tractor but never rolls it back
  (`vehicle::travel_direction`); only off the pull does the chain alone
  pull a tractor with the drive out back. A tractor standing on a
  stretched chain in the pull, the clutch pressed, stays put until the
  pull ends.
- **Collisions are plain.** The tractor stops against the sled, the fences,
  the crowd's banks and stand and the parked tractors as a rigid rectangle
  (out to its tires, not its front weights), without a bounce, friction or
  damage; what it hits never gives way, but for a sled on its chain, and
  that only along its own line. A stop does not pitch the tractor.
  It is put out of one thing after the other: pinned between two, it may
  end a step overlapping the first. The rivals' parked tractors are drawn,
  and solid, at the size of the player's own tractor. People
  on the track, light masts, boards and what stands past the track's end
  are not solid, and the sled itself hits only the tractor.
- **Heaps keep their shape.** The berm left on the track and the pile past
  its end lift the tractor (`terrain::Mound`), but driving over them does
  not flatten them, their soil grips and rolls as the track's does, and a
  slope across the tractor neither leans it nor pushes it sideways. The
  wheelie bar digs through a foot instead of hanging the tractor up on it,
  and the sled stays flat on the ground. Nobody levels the berm in sight:
  it is gone when the next pull starts.
- **The ground beside the track.** Off the lane, in the parking and on the
  way back, the tractor rolls on the track's own soil; grass or a gravel
  lane would grip and roll differently.
- **The sled drives back by the clock.** It goes straight back at a steady
  2 m/s (`sled::kDriveBack_m_s`), without an engine or physics of its own,
  and waits only for the player's tractor in its way.
- **The official's flag.** Green after the tractor has stood ready for 2 s,
  the chain tight; there is no false start (moving before the flag only
  lowers it again) and no time limit on the way to the sled or for the
  flag.
- **The evening's light wand lights nothing.** It glows and has a halo,
  but casts no light of its own: a renderer lights each mesh with only its
  nearest few lights (8 on a phone), and a lamp in the official's hand
  would take one from the floodlights on the track around it.
- **The red flag is a signal only.** After the pull the officials wave red
  and the driver should close the throttle, but nothing counts against one
  who does not; the result is the sled's, at its stop.
- **One reverse gear, and an instant restart.** A real gearbox may have
  several reverse gears or a shuttle; a stalled engine starts again the
  moment the clutch is pressed.

## Tuning

- **Tire pressure and the rolling radius.** A softer or more loaded tire
  rolls on a slightly smaller radius, which lowers the gearing; the axle
  sinks with the deflection (the ride height), but the tire's torque arm
  stays its unloaded radius, and the pressure otherwise only changes the
  deflection and the traction limit
  (tire::Pressure). Only the rear tires' pressure is set; the front tires
  and the pressure's effect on side grip stay as built.
- **The ballast as a point.** The weights move only along the tractor, at
  the centre of gravity's height and on its centre line; real front
  weights sit higher and further out, which changes the centre of
  gravity's height and the pitch inertia more. The rear weights are
  drawn behind the axle, under the belly and ahead of the rear wheels, but
  the simulation has them all just behind the axle.
- **The setup screen.** The weights and the pressure are kept for the
  season, not per track, and the screen shows the rear axle's share at
  rest, not what it becomes in the pull. The controls are picked in the
  settings only.
- **Rivals don't tune.** The scripted pullers pull as built; a driver who
  reads the track could set the pressure and the weights for it, as they
  pick a gear.
- **Saved parts follow their labels.** A save keeps the garage's choices
  by label, and an alternative has no `formerly` as an upgrade does: when
  the Supersport 3.6 t's final drives changed (the 10.5:1 tall one gone,
  a 22.5:1 middle one added), a saved middle drive became the 22.5:1 one
  (a built tractor that pulled on the former 14.5:1 middle drive buys the
  tall one to keep its gearing) and a saved tall drive the 14.5:1 one.
  Former labels for alternatives would carry a part over by what it was.
- **Rivals keep one set of tires.** The Supersport 3.6 t rivals at promo
  and top all pull the 7 l engine on puller tires and the tall final
  drive, at belofte on farm tires and the short drive; only the player
  chooses. Real teams mostly own one set too, but crews fitting what suits
  the day's track would show the choice among the rivals as well.
- **A low gear still pulls a little further.** Teams gear the Supersport
  for wheel speed (85 to 100 km/h at the wheel), and the rivals pull in
  5th and 6th on the tall drive to match; but in the simulation a lower
  gear, which multiplies the engine's torque more, often pulls a few
  metres further on a heavy sled, with the wheels at 55 to 60 km/h. A
  puller tire that bites weakly turning slowly favours the tall gears but
  slows the launch. The heavier classes still to come (the 4.5 t
  Supersport at 1500 hp and more, Pro Stock at 2500 to 3000 hp, Super
  Stock at 4000 hp and more) should show more plainly where the balance
  of power, grip, gearing and the sled's mass lies.
- **Pull distances run short of real ones.** The NTTO's pull-offs reach
  about 105 to 122 m (Supersport 4.5 t; the Supersport 3.6 t videos
  about 115 m), the game's about 10 to 20 m less in every class from
  Sport up, and more in the Supersport 4.5 t (its top pull-offs about 65
  to 95 m): the sled operator sets the sled for the field's average, and
  the first pull-off's sled is made heavier by the main round's line and
  its full pulls, so that seldom two reach the pull-off line. Tuning the sleds,
  the operator's target and the pull-off step against real results would
  bring them closer; it is a change to the shared operator rule (R-5), so
  for every class at once.

- **The charge air's water is first-order.** The charge air model
  (engine::ChargeAir) takes the water's heat of evaporation off the
  compressed air, up to a fixed most (the air saturated); it leaves out
  that water evaporating inside the compressor also takes work off it, and
  that how much the air takes depends on its temperature and pressure. The
  water is a share of the air (a pump matched to the airflow), not a fixed
  flow that would be too much at low revs and too little at high.
- **The tank as a point at the centre of gravity's height.** The
  intercooler's tank (`chassis::with_tank`, `with_mass_moved`) moves mass
  along the tractor only: its pitch inertia leaves out the tank sitting
  higher or lower than the centre of gravity (a few kg·m² at most).
- **The ice-water tank lasts for ever.** A water-cooled intercooler
  (garage coolant_c) starts every pull at its water's temperature: the
  tank does not warm over an event, nor is ice used up or bought again.
  Its 60 kg take the place of a 60 kg fixed front weight (how much weight
  a real Supersport 4.5 t carries is not known; the class's 500 kg is an
  estimate); the tank itself and its pump are not modelled apart.
- **Every pull starts with a cool intercooler.** The core's temperature
  is a pull's state: each pull, a pull-off too, starts with it at the
  ambient temperature, where a team pulling again soon after would start
  with it still warm.
- **The teams set their weights coarsely.** A team's trial (K-14) tries
  the weights a quarter of their range apart (125 kg of the Supersport
  4.5 t's 500), but the furthest pull lies where the front just floats,
  often between two of those, and 30 kg either side of it is worth 0.2 to
  1 m (a Supersport 4.5 t bench). A finer search near the best (15 kg, as
  the player moves them) would let the rivals set up as well as a
  careful player. Next, for every class.
- **The wheels spin slower than real pullers'.** Teams gear the
  Supersport 4.5 t for 85 to 100 km/h at the wheel; in the simulation
  the best gear keeps them at 50 to 73 km/h through the middle of a heavy
  pull (the governor caps them), and a taller final drive gains only 1
  to 2 m. To be judged in the game with the data log.
- **Rivals don't upgrade.** The field is drawn once a season and stays as
  it is; the player climbs through it by upgrading. Rivals buying parts
  over a career, or a field that follows the player's progress, would keep
  a fully upgraded career challenging.
- **The difficulty is measured with a scripted player.** `RivalDifficulty`
  places a player who drives as the reference driver does, always in the
  best gear. How a person places, with touch controls, is not measured.
- **A tall gear on the edge of bogging.** A Super Stock 75 % built, on firm
  loam and one sled weight, loses about 3 m to the same one at full
  throttle: eased from 0.9 slip it bogs in 5th and is geared down. A sled
  step or two lighter it pulls further than at full throttle.

## Competition

- **Weights changed between pulls.** The rules (ETPC) let a puller change
  at most 100 kg of the weights after the weighing, so between pulls; in
  the game the setup screen moves them freely before every pull.

- **Pull-off modes.** A pull-off is run on a heavier sled, again among
  those who make a full pull again. Some events use a floating finish
  instead (pull until you stop, at most 130 m, on a sled heavy enough that
  pullers stop around 100 to 110 m), or keep going until the strongest is
  found. Could become an event option.
- **How drivers read the track.** A driver who reads the track right picks
  the gear that really pulls furthest (found by simulating each gear); one
  who misreads it is one gear off. Real drivers learn from the test pulls
  and the pullers before them, and may change gear between pulls.
- **Changing the sled between pulls.** The operator changes the sled only
  after a test pull. When the test pullers happen to stay short of the
  target, the strong pullers after them can make many full pulls (11 at one
  dry-clay event in the club season); a real operator might step in sooner.
- **Smarter sled operator and pullers.** The operator learns what a step is
  worth from each change, but treats every test puller as equal (a strong
  puller after a change looks like a big effect) and only changes knives
  and push-down. Scripted pullers keep a test pull only when no one has
  beaten it.

- **Scripted pullers that keep the lane.** Event and season pullers drive
  straight: on a track the same across its width nothing pushes them off
  line, so no one is disqualified. Pullers that steer and brake to stay in
  the lane come with the left and right track differences.
- **Disqualification in a pull-off.** A pull-off pull out of bounds counts
  0 m in that round, with no mark of its own in the standings.
- **The rules on a disqualified test pull.** A test pull out of bounds
  does not count: the sled stays, the next puller tests it, and the test
  puller pulls again where a re-pull goes (the owner's ruling); a
  disqualified pull scores no season points. Not checked against the NTTO
  rule book. When no one is left to test after it (the round's last pull),
  the re-pull runs on the untested sled as a counting pull.
- **Seeds of consecutive seasons.** An event's seed is SplitMix64 of the
  season's seed plus the event's number (`field::event_seed`, as in
  `tp_pull season`), so season seed s + 1's first event draws as season
  s's second. Harmless while each launch picks a random seed; a career
  that numbers its seasons should mix the season's seed first.
- **The rivals' gear trials.** The rivals choose their gear by trying
  each one (three gears of about 35 s each): a few seconds of simulation
  for nine rivals on a phone, spread over the frames of the start screen
  and the board before the first pull.
- **Pull-offs between several tractors.** A pull-off is run per tractor; the
  ranking of several full pullers on the pull-off sled is not modelled.
- **The operator's expectations.** Each tractor's expected distance comes
  from its gear trials on the class's sled, which stop at the event's
  maximum distance: several tractors reaching it tie, and a tractor that
  far outpulls the class counts in the average only that far. The operator
  takes the gap to the average as the same on every sled, where on a sled
  far too heavy the field's distances bunch up.

## Controls

- **Clutch heat.** The easy-mode assist may slip the clutch for seconds at
  full engine torque to keep the engine from stalling. A real clutch
  would overheat and fade; the clutch model has no temperature.
- **A smarter assist.** The assist's full-throttle guard speed is one share
  of the rated speed for every engine, and it does not know the gear or the
  sled. It could take the guard from the engine's torque curve (its peak),
  or ease the clutch in more gently in low gears to keep the front down. At
  a touch of throttle in a high gear against a heavy sled it hunts slowly
  around the guard (about 4 reversals a second); a little hysteresis would
  settle it if that shows on screen.
- **A launch that never gets going.** In top gear with a touch of throttle
  the engine cannot move the sled: the assist slips, the sled creeps a
  centimetre and stops, and that first stop ends the run at 0.01 m. Right
  physically, but a beginner may read it as the game failing them. The
  easy front end could not count a stop before the sled has really moved,
  or hint at a lower gear.
- **Speed-sensitive steering's model.** The limit takes the forward speed
  and a kinematic steady turn; it ignores sideways sliding, and scales the
  easy layout's inner brake as the wheels rather than against the same
  sideways limit.
- **Steering back to centre.** The steering returns to straight ahead at
  the same rate it turns. A real tractor's wheels self-centre faster under
  way (caster); a separate return rate could follow.

## Platforms

- **Android ARM tests on a device.** CI builds for arm64-v8a but runs the
  tests on an x86_64 emulator: GitHub's runners cannot emulate an ARM phone
  quickly. Determinism on ARM is covered by the Linux arm64 jobs and
  Android's runtime by the emulator; `scripts/android_test.sh` runs the arm64
  build on a real phone by hand. That split holds because `core/` takes
  nothing from libm but `std::sqrt`, which is correctly rounded everywhere
  (its sine, cosine and exponential are its own, in `tp::math`). Calling
  libm's transcendental functions from `core/` would reopen it: Android's
  libm on ARM could then differ from glibc's.
- **The speed budget on a real phone.** The phone budget (50 µs per step,
  `docs/performance.md`) is checked by hand with `scripts/android_bench.sh`;
  CI's ARM runner is a server core, so its limits catch regressions rather
  than prove the phone budget. A device farm could check it in CI.
- **The evening's frame time on a phone.** An evening event lights the
  venue with about 24 unshadowed spotlights (`VenueView.FLOODLIGHTS`), each
  a per-pixel cost in the Mobile renderer's forward pass. Not yet measured
  on a mid-range phone; if it is too slow, fewer masts or a shorter range
  are the knobs. The long grass plane and crowd MultiMeshes get at most 8
  lights each (the renderer's limit per mesh); split into 20 m pieces they
  looked no different in the Forward Mobile screenshots, so they stay whole
  and save the draw calls (the clay is split, where it showed).
- **The C++ runtime for the Godot extension.** The Android presets link
  libc++ statically, which suits standalone test binaries. A GDExtension
  shares a process with Godot, which may want `c++_shared`; decide with the
  binding layer.
- **The extension on a phone.** CI builds the Godot extension for Android
  (arm64 and x86_64) but loads it only in the desktop Godot (under Xvfb in CI). It
  runs on Android once the game is exported (milestone 5, step 5); its
  libc++ is static, see "The C++ runtime for the Godot extension".
- **Godot's crash on discovering the extension.** Godot 4.7.2 crashes as it
  quits when its editor found a GDExtension while scanning the project
  (any registered class). The build therefore lists the extension in
  `.godot/extension_list.cfg` so it loads at startup, before
  `scripts/godot_test.sh` runs the import. Drop the workaround once Godot fixes it.
- **GDScript checks.** The GDScript runs in CI (the scene and run tests)
  but has no linter or formatter there; gdtoolkit's `gdlint` and `gdformat`
  would add a Python dependency, worth it as the scene and UI grow.
- **A stylized look, not a realistic one.** Much of the tractors and the
  people are built in code from primitives; there are no textures beyond
  procedural noise, rows and lug prints, and no sound. The people do not
  turn their heads to follow the tractor, and the berm is a smooth mound.
  The sled and part of the tractors are modelled in Blender since (see
  "Models made in Blender"); the rest would replace the views' meshes the
  same way, their interfaces (`build`, `show_snapshot`) staying.
- **Marks are cleared, not raked.** Between pulls the ruts and the band
  are gone at once; the track crew's tractor raking the lane is not shown.
- **The visuals are not measured on a phone.** The venue is a few thousand
  instances in MultiMeshes, one shadowed sun (60 m of shadow distance),
  glow, and a few soft-particle emitters; the frame time on a mid-range
  phone is not measured yet, nor is a lower-detail setting there to fall
  back on (fewer people, no glow, no dust).
- **The chain is straight.** `ChainView` draws its links on a straight
  line from hitch to hook, darker as the tension rises, even when the
  chain is slack and should sag.
- **The game's season.** An event under way is saved between pulls, not in
  one: closing the game in the middle of a pull lets the player pull it
  again, which the Exit menu does not. A practice pull is never kept. One season is saved at a time;
  a save of another season, or one the shipped data no longer
  fits, gives way to a new season of the same career with only a warning on
  the console (a line on the start screen would be kinder), and so does a
  save that cannot be written (a full storage): the player is not told the
  game is not kept. A save set aside as unreadable (U-77) stays on the
  device with no way in the game to bring it back; in a browser it is in the
  database only, without a second copy (U-74). Signed in without internet,
  the screen does not say that an online career may still come. The settings, the guide,
  the account, the purchases and the ads' state are written in place, not
  beside the old file as the save is. The
  player pulls the class's reference tractor as the garage has it, with no
  other tractor to choose; before a pull they tune the weights and the tire
  pressure only. An event's pull
  counts as it is: no pulling again outside the rules; practice pulls are
  free, on the event's sled as it is. The board shows the last ten lines; the rivals have names
  but no tractors or faces of their own. The gamepad has no brakes yet.
- **Saves in a browser.** Without signing in (U-75) the career lives in that
  one browser: Safari's tab and the game added to the home screen each have
  their own, and Safari clears a site's data after seven days of use without
  a visit. Two tabs of the game write over each other's career on the
  device, the last save counting. Saving to a file and loading it again
  would help who does not want an account.
- **Signing in on the web, played by CI.** The web game's check starts the
  game but signs nobody in; `cloud_test.gd` runs outside a browser, so it
  missed that Godot unpacked Google's answers a second time there (#330).
- **Signing in with Google's account picker, and on Linux.** The Linux game
  cannot sign in (its links need a `.desktop` file). On Android Google's own
  account picker (Credential Manager) would save the trip to the browser, for
  a plugin and the APKs' and Play's SHA-1s in Firebase; the accounts stay the
  same. An iPhone app would need Sign in with Apple beside it. Only the career
  goes online, not the settings or the pulls' logs. The button has no Google
  logo, which Google's branding rules ask for.
- **The pedals' feel.** The clutch slider moves the pedal, not the clutch's
  engagement; its slipping range is marked, but nothing on screen shows
  how much it is slipping now (the HUD shows the pedal). The brakes act at
  once.
- **Tilt steering.** Its range (35° either way) and response curve are
  fixed, with no sensitivity setting; the centre is taken at Pull only,
  not mid-pull; and
  the gravity sensor's readings are not filtered beyond Android's own
  filter and the core's steering rate.
  Which way Android reports the roll is taken from its sensor convention
  and checked with a simulated sensor only: a real phone may steer the
  wrong way round, to fix with one sign. The gamepad's stick is not read
  while tilting.
- **Control layout options.** The touch controls sit at fixed places and
  sizes in the 1280×720 base layout, stretched to the screen: no
  left-handed mirror, resizing or haptics. A gamepad is
  read from the first device only.
- **Snapshots not compared.** `tests/snapshots.gd` saves the shots of a
  shot list for reviewing the look by hand; CI draws two to see the
  renderer runs, but compares no images, since software rendering differs
  between Mesa versions. A shot is taken a moment after its distance (the
  cameras settling, the pull going on), not frozen at it.
- **Cameras.** Fixed offsets (chase, side) follow the tractor with
  exponential smoothing, the close camera held behind it; no free
  camera, zoom, sled camera or replay cuts. The close camera's offsets
  are the same for every tractor (the light class to the Pro Stock fill
  about two thirds of the screen's height); a much taller or longer
  tractor would want them scaled by its size.
- **The snapshot as a Dictionary.** `TractorPullRun.get_snapshot()` builds a
  Dictionary every frame: an allocation on Godot's heap, outside the
  simulation step and well under a frame's budget. If it shows in a frame
  profile, typed properties or a packed array instead.
- **What the session shows.** A snapshot (`tp::session`) holds what a
  first 3D scene needs: the tractor's and sled's place, heading and pitch,
  the rear wheels' speeds, the engine and the chain. The front wheels' speed,
  the tires' sinkage, the berm and the thrown soil are left out until the
  scene draws them. Headings blend as plain numbers, which is wrong only
  across ±π, far outside a lane.
- **Windows paths in `tp::data::resolve`.** Only `/` and `scheme://` count
  as roots: on a Windows desktop `C:/data` is taken as relative (`..` could
  climb past the drive, and an absolute `C:/x.toml` in a data file would be
  joined to the base), and a UNC `//server/share` loses its leading `//`.
  Android and Godot's `res://` are unaffected; teach it drive letters and
  UNC roots with a Windows build.
- **One run per session.** The session plays one run; each of the
  player's pulls at an event is a new session on the sled as it is then.

- **No release export for Windows.** The Windows game is a debug export
  with the extension's debug library. Publishing on Windows needs its
  release library and template and a signed game. No icon of its own yet
  (`application/modify_resources` is off: it needs rcedit).
- **The Google Play bundle is checked, not started.** CI builds it and
  reads its contents (`scripts/check_play_bundle.py`); nothing runs the
  release library before a phone does.
- **Saving a pull from the Google Play build.** Play refuses a game all
  files access, so from Android 11 "Save" writes to Downloads as any app
  may, which is not tried on a phone (it failed before the APK asked for
  that access). If it fails, Android's share sheet or file picker is the
  way; the envelope beside "Save" (U-69) mails the same file without that
  access.
- **A problem report's mail app on Android is tried by hand.** The Intent
  with the file (`problem_report.gd`) runs only on a phone; the tests stand
  in for it.
- **The web game is only started in CI, in Chrome.** The export job
  serves it and starts it in headless Chrome (scripts/web_game_test.sh:
  its season loaded through the extension, no console errors); no
  scripted run is played through it, and Safari, which iPhones use, is not
  tried. It is about 65 MB (26 MB compressed), most of it Godot's own
  engine, as big in the release templates as in the debug ones; only
  templates of our own, without the parts the game does not use, would
  make it smaller.
- **No tilt steering on the web.** Godot's web build reads no motion
  sensors (Input.get_gravity() is zero), so the web game offers slider
  steering only. Tilt there needs the browser's DeviceMotionEvent passed
  in through JavaScriptBridge, and on iPhones a permission prompt from a
  tap (DeviceMotionEvent.requestPermission).
- **The Windows game is only started in CI.** The windows-game job starts
  the export headless (its season loaded, no errors) and checks that the
  Windows tp_pull gives Linux's results (scripts/platform_runs.sh: the
  scripted runs' hashes and a whole event); no scripted run is played
  through the extension in the Windows game itself. Wine 9 cannot run
  Godot 4.7 (it runs tp_pull.exe, with Linux's results).

## Performance

- **Derived chassis constants at setup.** The pitch step recomputes a few
  derived values (front tire preload, pitch inertia about the axle) every
  step. Moving them into a model built at setup would save some of its
  ~60 ns.
- **A lighter rear step.** Steering, the differential and the brakes took a
  vehicle step from about 210 to 400 ns (x86-64 release, still about 0.05 %
  of a core at 1 kHz): each side's traction, rolling resistance, thrown
  soil and side grip are worked out separately, and the solve advances a
  copy of the driveline to read the end speeds. Sides on the same ground
  share their footing already; the rest could share more, or skip the
  difference motion while it and both brakes are at rest.

- **The sled's sideways step.** The sled's sideways motion added about
  100 ns to a pull step (about 580 ns against 490 ns, x86-64 release): its
  wheels' side grip, the pan's sliding speed and the headings' sine and
  cosine. The hook's position and the sled's heading could share one
  sine and cosine per step.

- **The big screen's second view.** The LED screen at a club or big event
  draws the scene a second time from its TV camera, at 384 × 216, at most 12
  times a second (6 on low graphics), at most every fifth frame and only
  while it is in view. If that still costs too much on a phone it could show
  a still picture. It also draws the sun's shadows again.
- **Fewer draw calls.** A pull is about 900 draw calls in the browser on
  medium, shadows included. The rivals are joined to a mesh a material
  (`Art.join`); the player's tractor (about 90 parts), the venue's 200 and
  the sled could be too, but for what moves on them.
- **The sled's wheels.** Eight of them make about 17,000 triangles in the
  chase view and 62,000 of medium's shadows (four slices), mostly behind
  their covers: a plainer wheel, a cylinder for its shadow.
- **A heavy smoker's smoke.** Up to about 530 soft puffs over each other (265
  on low): about a fifth of a Pro Stock's frame in the chase view on a
  software renderer. Fewer, bigger puffs would cost less.
- **Glow and colour adjustment on low graphics.** Full-screen passes, about
  5 % each on a software renderer, likely more on a phone; off changes the
  look a little.

## Models made in Blender

- **More parts from the Blender scripts.** The Pro Stock's and Super
  Stock's parts, the Standard, Sport and Supersport classes' tractors,
  every closed cab and tire, the people, what the driver sits at, the
  weights and the sled are models; still built in code are a few plain
  shapes: the cab's floor, the gearbox, the block between a Pro Stock's dash
  and bonnet, the plates on its weight box, and the dials with their needles.
- **The people hold still.** The driver's hands stay where they hold the
  steering wheel while it turns under them, nobody leans or looks round,
  and the crowd sways and hops but does not wave or cheer with its arms.
- **The farm tractors drawn without photos.** Their shapes follow the makes
  that pull in the class from memory, not from photos as the Pro Stock's
  do; a look at real ones may change the details. Not measured on a phone
  either: about 24,000 triangles without the tires, the four rims 10,000.
- **The Sport and Supersport tractors are not measured on a phone.** Up to about 31,000
  triangles without the tires; the Sport's modern hood is the heaviest
  of theirs (12,000), a Supersport's bonnet 12,000 to 15,000.
- **The sled's knives are drawn as fixed.** The eight bars under the pan
  are the same whatever the class's or the operator's knives
  (`sled.knives` count and depth); they only show while the pan is lifted.
- **The sled's look is one for every event.** One sled in the game's
  orange; real ones each have their own colours and lettering, which the
  body's and the rear's light panels have room for.
- **The sled is not measured on a phone.** Its models are about 55,000 triangles
  in all, joined to one mesh each with a surface per material. If they
  weigh, the wheels (eight, about 4,500 triangles each) come first.
- **Heat over a Super Stock's stacks.** Methanol's haze is drawn as thin
  pale puffs; the air shimmering over the stacks would need a shader that
  bends the picture behind it, dear on a phone.
- **Tires that give sideways and squirm (U-38).** The tires are drawn
  squashed by their load and pressure, flat under the axle; they do not
  lean over under side force when steering, nor do their lugs squirm in
  the patch. The side deflection (`tire::SideGrip`'s patch) could bend
  them in the same shader. The physics keeps the rolling radius: a softer
  or heavier-loaded tire does not lower the axle or change the gearing.
  The patch is flattened onto a level ground at the tractor's origin (every
  track is flat so far): a sloped track needs the ground's height and slope
  under each tire, and the patch's normals are left as they were.
- **Fewer triangles for the tires.** A rear tire model is several
  thousand triangles (Godot's import already makes lower-detail versions
  for far away). Measure the frame time on a phone first; if the tires
  weigh, cut the base mesh in `tools/models/tires.py` (fewer segments or
  lug stations).
- **A check that the models match their scripts.** CI does not run the
  scripts (Blender is large). A cheap check without Blender: each script
  writes a hash of its inputs (its own source and the pinned `bpy`) next
  to its `.glb`, and CI compares it with the script as committed, so a
  script changed without regenerating its model fails.

## The venue

- **Sponsors in more places** (U-71): the big screen between pulls, a line
  "sponsored by" on an event's board, an event of a sponsor's own, and the
  dates a sponsor runs from and to, so one ends without a new version.
- **A replay on the big screen.** After a run the screen shows the day's
  standings; a real event often replays the run first. That needs the
  run's snapshots kept and played back through a second tractor and sled
  view, or the screen's frames kept as video: left for later.

## Garage and career

- **The dealer's models only look different.** Each class's five models
  pull the same: a model could bring its own engine, weight distribution or
  wheelbase within the class's rules (a low model's lower centre of
  gravity, a tall one's bigger tires), so the choice matters on the track.
  Selling a class's tractor back, or trading it in for another model, is
  not in the game either.

- **The parts are values, not parts.** An upgrade sets one value (a torque
  scale, a traction limit, a ballast mass, a drawbar height, a downshift
  step); a new tire does not change the tire's size, rolling radius or
  inflation range, and a wider tire not its section width or the lane it
  needs. A heavier engine part, a wheelie bar, a clutch, final drive ratios
  and gear ratios are not offered as upgrades; a choice (garage::Choice)
  can swap a whole engine, rear tire or driveline, but a rear tire must
  keep the tractor's radius (the rear axle's height is the tire's).
- **Ballast at the centre of gravity's height.** Weights bought sit where
  the tractor's weights sit, at the height of its centre of gravity, so the
  centre of gravity moves along the tractor only.
- **Six classes on the ladder.** The tractor path's career has
  Sport 2.5 t, Sport 4.5 t, Supersport 3.6 t, Supersport 4.5 t, Pro Stock
  and Super Stock (promo and top each). Supersport 3.4 t and Limited Super
  Stock are left out for now, and so is the Standard 3.5 t, which made a
  slow start: it needs something of its own to come back as the first class
  (its data, tests and look are kept).
- **Pro Stock pulls no faster than the Supersport 4.5 t.** Its top
  tractors reach about 40 km/h, held by the grip of 3500 kg on the
  narrower radials, their wheels spinning at 95 to 110 km/h; a real Pro
  Stock's pace is not measured here. Its sled is the Supersport 4.5 t's,
  set by its operator for the field.
- **Sport's engine rules are not checked.** Sport and up limit the
  engine's build (cylinders, displacement, valves, the turbo's inlet, no
  intercooler at 2500 kg), not its power; the class rules have no PTO
  limit for them, and the core checks only mass, engine speed and hitch.
  The Sport engines' 350 and 780 hp are set from videos of top tractors
  (their pace and wheelies), not measured on a dyno.
- **Cut-tire grip is an estimate.** The Sport classes' cut farm tires'
  grip (1.5 times an uncut farm tire's, building at a third of its rate
  with slip, none lost spun fast) is set with the engines from the
  videos and so that a too tall gear bogs and a too low one spins out,
  not from measurements; so is how much grip a tire gains or loses with
  how fast its tread spins (`tire::TractionCurve`), from pullers'
  experience rather than an engineering study.
  Every stage of the Sport garages' tires, the worn farm tires too, uses
  the hand cut tire's curve; only the limit changes.
- **The operator's box step is one share for every class.** A lighter
  step that takes weight out of the box (once the knives are out and the
  push-down is past the end) takes a tenth of it, a constant in the core
  (event.cpp); heavier classes may want their own, from the sled's data.
- **The operator expects the player's tuning at the start of the event.**
  His gear trials see the player's tractor as tuned when the event starts;
  a ballast or pressure change later in the event is not in them.
- **The scripted drivers never shift down in the launch.** A rival in too
  tall a gear eases the clutch back while the revs are low, but shifts
  down only once the clutch is fully in and the engine has come back; a
  player can shift down at once.
- **The roll bar is drawn only.** A tractor's protection (cab or roll
  bar) changes the picture, not its mass, centre of gravity or the
  driver's view (the cab camera is the same).
- **No relegation.** A level or class, once reached, is kept; the NTTO's
  Pro Stocks relegate group I's twelfth to group II.
- **The first powershift step can cost a little.** In 5th, one gear down
  under load ends a standard-class pull about 0.5 m shorter than none
  (93.0 against 93.5 m in the levels' tuning): 5th to 4th is a big step
  (see "What a big step does"). A player who buys it gains nothing in 5th
  until the tractor pulls 6th.
- **No resale.** An upgrade cannot be sold or taken back. Prize money is paid by place only: no start money for
  everyone, no costs per event (fuel, entry fees, repairs), no sponsors.
- **The rivals do not upgrade.** Their tractors are drawn once for the
  season around the reference tractor.
- **The rivals do not set up for the track.** A rival keeps the reference
  tractor's parts and the weights, tire pressure and hitch the field
  draws for it, on every track; a good puller would move the weights back
  on the loose sand and forward on the heavy clay.
- **A high hitch costs the scripted pullers only through the wheelie
  bar.** They drive straight, so the steering lost with the front up
  costs them nothing; the lane is the player's worry.
- **No cost or time to swap a part.** An owned alternative is fitted for
  nothing between events; a real swap of a turbo or an engine takes a
  day's work.
- **The player's pull does not vary from spot to spot.** The rivals'
  pulls each draw the grip, the clutch timing and the sled pan's drag
  (field::PullToPull); the player's run uses the event's sled as it is.

## Engine wear and breakage (P-38 to P-40, U-36)

Left out when the engine's wear, breakage and maintenance were built (the
Supersport 4.5 t first; Pro Stock and Super Stock are to reuse the model):

- **The engine's risk per setting on the pit board:** each engine
  setting's risk (low, medium, high) next to it, from the wear each step
  would add on the same pull. The settings are in the core (K-17); the pit
  board gets them with the Supersport plan's step 4b, the risk with them.
- **Exhaust temperature, water and the turbo:** the heat stress is the
  charge air over its limit; an exhaust-temperature estimate, wear from
  too little water at high boost and a turbo that fails are deferred to
  the Super Stock's turbo stages.
- **The rivals' money:** their teams maintain at the garage's
  `rivals_stage` once `maintain_from` worn, and fit a new engine once
  `new_engine_from` of its wear lasts, and pay nothing; a team's
  budget (or a driver style that runs its engine harder) could set how far
  it goes.

## Turbo stages (P-46)

- **Heat stage by stage:** the compressors' heat is worked out from the
  whole pressure ratio at once; in series each compresses the hotter air of
  the one before, which at 10 bar heats it a few per cent more.
- **What drives a stage:** each turbine takes its exhaust by the engine's
  speed and the stage before; the exhaust one turbine takes from another is
  not modelled.

## Methanol (P-47)

- **All of it at the end:** the fuel cools the air after the last compressor;
  sprayed in between the stages too, as real teams may, it would also spare
  the later compressors work.
- **Never below the outside air:** the cooling stops at the ambient
  temperature, though real methanol can take the charge below it. So at
  moderate boost rich and lean differ in the burn only.
- **No room taken:** the methanol's vapour displaces no air.
- **A burn alike to both sides:** the torque falls off the best mixture as
  much rich as lean; really it is flat on the rich side and steep on the lean.
- **No knock:** a lean mixture only runs hot and wears the engine; it does not
  detonate.
- **Water with it:** the rules allow water injection on methanol; not offered.

## Engine settings (K-17 to K-19)

Left out when the engine's settings were built (the Supersport 4.5 t
plan, closed):

- **Tuning in the Supersport 3.6 t:** the engine settings come with the
  4.5 t's garage only (the owner's choice: later).
- **The data log in the lower classes:** only the Supersport classes'
  tractors have a logger (the debug line offers it anywhere); the log
  screen works without the engine's pages, so a lower class could show it
  as a learning aid.
- **Rivals' engine data:** the log is the player's pull only; a rival's
  log (to compare a setting) is left out.
- **Logs from before the settings were kept:** a pull logged or saved
  before the log kept the settings as set (the fuel curve and water as
  shares) carries 1 or 0 instead; shown as the pull before, or in
  `scripts/run_summary.py`, it reads as the top end.

- **The rivals and the wastegate:** the rivals set their fuel curve and
  water for distance and leave the wastegate open; a team that caps the
  boost on an easy day to spare its engine (K-17's real use) needs the
  rivals' wear to weigh against distance.
- **Sharing the rivals' trials:** each rival tries its engine's steps on
  its own tractor, about two thirds more setup at a top event; the trials
  of teams on nearly the same tractor could be shared, or the fuel curve's
  even step taken from the weights' trial, if a phone's wait shows it.
- **Water and the track:** a fixed flow is right at one engine speed, so
  the right water follows the turbo and the governor more than the track;
  a track's day (the air's temperature, its humidity) could move it.
- **Water at low boost:** water the air cannot evaporate below
  `water_cooling_max_k`'s worth (at low boost, where the compressor heats
  the air less) stays liquid uncounted; only water past saturation drowns
  the burn. The pump's flow falls with the boost, so it is little there.
- **A fuel curve's shape:** a straight tilt across the working band; a
  map with more points (a torque rise, a flat top) is left out.
- **The crew chief's other marks:** the log reading (`crew::read_log`)
  leaves out a slip spike at the launch (every clay-sand pull spins
  there), heat fade (the water never goes below the engine's own flow)
  and "less boost" (a cap only takes power). They come back if the
  physics gives them a cause the player can set: a launch that spins
  more with the low end, a pump that can be set too lean.
- **The good buy's cost:** once a tractor has a setting, the crew chief
  weighs each buy with the engine set as well as it goes, a trial pull
  per step (seven more per weighing); the steps could be weighed once per
  advice and reused for every buy.

## Roadmap features (from CLAUDE.md "Later")

- Track changes: left and right differences, a lane that wears; pullers that
  keep the lane.

## The sled

- **The operator only makes the sled lighter.** The class's sled is set
  heavy enough for the field, and the test pulls only take steps off; a
  test pull by a strong tractor that full-pulls leaves the sled, so on
  some days half the field full-pulls and the pull-off decides. An operator
  who also adds a step after a full pull too easy would even those days
  out.
- **The spots barely show on the heavy sled.** A hard spot bites the pan,
  which carries a small share of the sled until the box comes forward,
  and a weak spot costs grip the push-down then takes anyway: the crew's
  line gains tenths of a metre. A weak spot under one side now turns the
  heavier tractors a little (the coupled differential).
- **The sled's own rolling dominates the start.** Its eight tires roll
  with about 6 % of its weight on a prepared track (1/Bn and their own
  losses), some 13 kN, most of what a farm tractor pulls at the start, so
  the farm classes pull in 4th and 5th only and slowly (about 7 to 11
  km/h). Real standard-class pulls may be quicker; the farm engines are
  not yet set from videos.
- **The crew's hitch tip is one rule.** The crew chief says to raise a
  hitch in its lowest hole, which pulls clearly further on every track
  but the moist heavy clay, where a low hitch may gain about a metre. The crew
  could try the player's tractor at the top and lowest holes in its gear
  trials (two more pulls, spread over the frames as the rivals' work is)
  and advise per track, or re-try the gears when the player changes the
  setup on the pit board.

## Replay (U-29)

- The replay shows no full pull's flames or fireworks, and after it the track keeps only the pull's own marks (not those of backing off and driving back).
- It keeps one snapshot per drawn frame; if that weighs on a phone, record at 30 Hz and blend between frames on playback.

## Supersport 3.6 t: the first track and the garage

On the season's first track (the watered start) grip decides more than
power, so between half and three quarters of the Supersport garage a
build gains little there and the places depend much on the draw. Ideas:
upgrades that pay on a soft start (tire grip, the launch), or a first
track that suits the class's progression.

## The sled's breakaway

The breakaway (`sled::Params::breakaway_ratio`) is a fixed ratio of the
sled's drag moving; real static friction differs between the pan, the
knives and the sunk wheels. It drops to the rolling resistance in one step
once the sled moves (stick-slip).

- **Planetary hub reduction.** A component tractor (the Supersport 4.5 t's
  8.36 l on puller tires) has its final reduction in the wheel hubs: the
  axle shafts carry less torque and spin faster. The driveline lumps the
  final drive's ratio and inertia at the wheel (`final_drive_ratio`,
  `output_inertia_kg_m2`), which is the same for the pull; shaft loads and
  a broken axle are not modelled.

## Graphics levels

- **Graphics on a phone.** Phones start on the low graphics level (as before
  there were three). Medium (shadows to 40 m, 2x anti-aliasing, squashed
  tires) may suit a mid-range phone; measure its frame time on one before
  making it a phone's default.

## Languages (U-58)

- **More languages.** Another one is a `.po` file, its line in
  `project.godot` and its name in `Texts.LANGUAGES`; the names of the
  events, which are English, stay as they are in each.

## The guide (U-55)

- A part's lesson comes once in a career, at its first stage: a bigger
  stage, or the same part in another class, has none of its own.

## The shop (U-65)

- **Purchases are not checked by a server.** The game takes Google Play's
  answer on the phone; a player who changes the game or its file could have
  it without ads for free. A server of our own could check Google's
  signature, at the cost of running one.

## The ads (U-66)

- **The player's age is not asked.** The game is for 13 and up; every
  player gets the same consent form, and no ad above teens. Asking the age
  would let players under their country's age of consent get ads that use
  nothing about them, at the cost of a question at the start.
