# Architecture

Diagrams of the simulation core and data loading. Sources are PlantUML files
in [`diagrams/`](diagrams/); the rendered SVGs in [`diagrams/svg/`](diagrams/svg/)
are committed so they can be reviewed directly on GitHub. Regenerate them with
`scripts/render_diagrams.sh` (CI fails if an SVG is stale).

## Class diagrams

### Simulation core (`tp::core`)

Pure C++20: no exceptions, no RTTI, no heap allocation in the step. All state
is plain data. Free functions operate on `Params`, `State` and `Input`.

![Core classes](diagrams/svg/core_classes.svg)

### Clutch (`tp::clutch`)

Couples two shafts through their `ShaftPrediction`s; see the coupling
sequence below.

![Clutch classes](diagrams/svg/clutch_classes.svg)

### Driveline (`tp::driveline`)

A rigid gear train: one degree of freedom in gear, two in neutral. Mesh
losses apply in the direction power flows, which is why `ShaftPrediction`
has a response for each torque direction.

![Driveline classes](diagrams/svg/driveline_classes.svg)

### Soil (`tp::soil`)

A track's soil, from clay fraction, moisture and compaction, gives the
surface the tires and the sled work on: cone index (strength), a grip factor
(dust on dry clay, a slick film on wet clay) and how fast grip falls off once
a tire spins (sand digs, wet clay smears).

![Soil classes](diagrams/svg/soil_classes.svg)

### Track (`tp::track`)

A track's soil and how its moisture and compaction change along it (a wet
patch, a worked stretch). Sampled into a fixed table at setup, so the step
only looks up and blends the surface under each contact. A few hard spots
(the sled drags harder) and weak spots (the tires grip less) lie somewhere
across the lane, laid from a seed at setup: the surface depends on where a
contact is across the lane too, so each rear side, the front pair and the
sled's pan each get their own.

![Track classes](diagrams/svg/track_classes.svg)

### Crew (`tp::crew`)

What a team's crew finds walking the lane before a pull: the spots, a little
off and some missed, sharper with every pull it has seen and in the
pull-off; and where it puts the sled across the lane because of it. The
field's rivals start where their crews say; the player sees their crew's
report on the pit board and sets the start themselves.

![Crew classes](diagrams/svg/crew_classes.svg)

### Tire (`tp::tire`)

Longitudinal force from slip on soil, after Brixius: the soil's cone index
and the tire's size and load give a mobility number that sets grip, load
sensitivity and motion resistance. The force is linearized over a step so
the stiff contact can be solved implicitly. Side grip follows the same
mobility number: the contact patch deflects sideways like a spring and
relaxes as the tire rolls (relaxation length), so it works from a standstill
up, and a driven tire's traction and wheelspin use up its side grip. Its
inflation pressure (`at_pressure`) sets its deflection, and with it the
footprint, and how much its lugs squirm.

![Tire classes](diagrams/svg/tire_classes.svg)

### Chassis (`tp::chassis`)

The body moving along the track and pitching about the rear axle, and in the
ground plane moving sideways and turning (yaw) under the front tires', rear
tires' and drawbar's side forces. The front tires and the wheelie bar are
one-sided spring-damper contacts; the rear tires carry the rest of the
weight. The ballast moves along the tractor before a pull
(`with_ballast_at`), shifting the centre of gravity and the inertias.

![Chassis classes](diagrams/svg/chassis_classes.svg)

### Vehicle (`tp::vehicle`)

The whole tractor: components, the validated `Model`, and the exact chain
solve that couples engine, clutch, driveline, tires and body each step. The
input steers the front wheels; a front axle in the air (a wheelie) steers
nothing. An open differential drives the left and right rear wheels, each
side with its own brake: the sides' common motion goes through the chain
solve, their difference is solved alongside it, and a brake that would carry
its side through rest holds it there instead (Coulomb friction, like the
clutch).

`vehicle::Tuning` is what the puller sets before a pull: the ballast's
position and the rear tires' pressure, applied to the parameters once
(`tuned`); as built they leave the tractor unchanged, bit for bit.

![Vehicle classes](diagrams/svg/vehicle_classes.svg)

### Sled (`tp::sled`)

The transfer sled: rear wheels and a pan share the frame and the weight box
by their levers. The box moves forward with the sled's travel and the
push-down lifts the wheels, so the pan drags harder along the track. On
soft ground the pan ploughs and the wheels sink in. Knives under the pan
cut grooves, and soil the tractor's tires throw back piles up in front of
the pan as a berm it has to push. Sideways it is a trailer on the chain: its
rear wheels keep its tail in line, while the pan, sliding forward, resists
sideways only weakly, so the sled swings behind a tractor that corrects its
line (the dog-tail).

![Sled classes](diagrams/svg/sled_classes.svg)

### Pull (`tp::pull`)

A pull: the tractor and the sled joined by the chain, which pulls along its
own line between the hitch and the hook, on a track whose ground each
contact reads where it is. The chain can be off the hitch, when it pulls
neither end, and the sled can be held still (before the flag) or drive
itself back to the start line after the pull.

![Pull classes](diagrams/svg/pull_classes.svg)

### Collision (`tp::collision`)

What is solid is a rectangle on the ground: the tractor, the sled, and what
the front end places round the track (the fences, the crowd's banks and
stand, the parked tractors). At the end of each pull step the tractor stops
against what it has run into, as a rigid body: no bounce, no friction, so it
slides along a fence it hits at a slant.

![Collision classes](diagrams/svg/collision_classes.svg)

### Terrain (`tp::terrain`)

The ground is flat but for heaps of soil: the berm the sled's pan leaves
where it stopped, and the pile of dirt past the track's end. The tractor
drives over them: each axle's tires stand on the ground's height there, so
it rises, pitches and has to climb. A berm lies until the next pull starts.

![Terrain classes](diagrams/svg/terrain_classes.svg)

### Run (`tp::run`)

A run from the start line to its result: it ends at the sled's first stop, or
with a full pull at the end of the track, which calls for a pull-off on a
heavier sled. A tractor tire touching a chalk line before the full-pull line
disqualifies the pull (out of bounds, 0 m); the sled may cross the lines.

![Run classes](diagrams/svg/run_classes.svg)

### Turn (`tp::turn`)

One puller's turn at an event, as the game plays it: from the parking beside
the track to the sled, backing up to it in reverse; the chain hooked on by
itself once the tractor stands in reach; the slack taken up on the held
sled; the tractor standing ready in its pulling gear until the official
waves the green flag; the pull (the run); the chain
released once the tractor has backed off; and back to the parking while the
sled drives itself back. The chalk lines count only in the pull, and the
pull's clock runs from the flag. At the start line the turn is the pull
alone, as the tools and the rivals pull.

Where the class is towed back (`towed_back` in its class file: from the
Supersport 3.6 t up) the tractor, its chain off, drives about 5 m clear of
the sled and stands idling; the pickup takes it to its bay from there. A
tractor with a broken engine is fetched where it stands, in any class.

![Turn classes](diagrams/svg/turn_classes.svg)

### Pickup (`tp::tow`)

The tractor that fetches a puller: it waits at the end of the track beside
the pile of dirt, facing up the track, comes along beside the lane as the
pull slows down, backs round in front of the puller, the pole on its
three-point linkage to the hook on the puller's nose
(`vehicle::pickup_hook_ahead_m()`), raises it and tows the puller round into
the return lane, along it and through its bay. It keeps off the pile:
`room_m()` says whether it can turn in and out before it, and `tp::turn` has
the driver back off until it can. It follows
a route of straights and arcs planned when it sets off, at a set pace; the
puller trails on its rear wheels as a trailer does.

![Pickup classes](diagrams/svg/tow_classes.svg)

### Driver and field (`tp::driver`, `tp::field`)

The competitors: a scripted driver's plan (gear and clutch technique) and a
seeded field of pullers, each the reference tractor and driver varied within
ranges and kept within the class's rules.

`field::LiveSeason` is a season as the game plays it: the player is puller
0, on the class's reference tractor, among a field drawn for the season;
each event is a `LiveEvent` with the draws the tools' season gives it
(`event_seed`), scored in the championship once finished.

`field::LiveEvent` is the event as the game plays it: `play_event` with one
puller the player. It makes the same draws, so with the player pulling as a
scripted puller would it is `play_event`, line for line (a test checks it).
The rivals' gear trials and pulls run in slices of a given number of steps,
so a game spreads them over its frames, and wait when the player is due. It
does not allocate.

![Field classes](diagrams/svg/field_classes.svg)

### Controls (`tp::controls`)

How a front end's controls become the vehicle's input. The pro layout has
every control on its own. The easy layout has one steering control that
brakes the inner rear wheels past full lock, and a clutch assist that works
the clutch: it slips it to keep the engine near peak torque instead of
stalling. Off the gas it takes the clutch out and puts both rear brakes on
(`brake_off_the_gas`), so lifting off stops the tractor and holds it.
Both layouts' steering has a dead zone in the middle and a rate
(a touch slider can jump), from their parameters; the pro layout's default
parameters steer as the control is, for scripted drivers. The assist's
state, the steering's too, is plain data, like the simulation's.

![Controls classes](diagrams/svg/controls_classes.svg)

### Session (`tp::session`)

One run as the game plays it, and the interface the Godot binding will use:
a setup given once, the player's controls and the frame's real time in,
snapshots to draw out. The frame time decides only how many 1 ms steps run,
never their length, so the same controls on the same steps give the same run
however the time is split into frames. It wraps the turn (the whole turn
from a parking, or the pull alone at the line), the controls and the
fixed-step clock; `tp_pull run` plays through it too. Tools and tests
look at the whole simulation inside it through `session::Inspector`
(`inspect.hpp`), which the binding does not use.

![Session classes](diagrams/svg/session_classes.svg)

### Event (`tp::event`)

One class at an event, pull by pull: a seeded running order, the test pull
and the sled operator's changes, test pullers keeping or re-pulling, the
full-pull line (100 m, or further out: 110, 115 or 120 m), qualifying for the pull-off and the
pull-offs. Plain rules logic: the caller runs each pull and records where
the sled stopped.

![Event classes](diagrams/svg/event_classes.svg)

![Event sequence](diagrams/svg/event_sequence.svg)

The same event with a player (`field::LiveEvent`): the rivals in slices of
steps, the player's pulls and decisions from the game.

![Live event](diagrams/svg/live_event_sequence.svg)

### Season (`tp::season`)

A season's championship: the same field at every event, each on its own
track; each event's places score points (20, 17, 15, then one less per place
for the club season), the most points win and more event wins break a tie.

![Season classes](diagrams/svg/season_classes.svg)

### Garage (`tp::garage`)

The player's career: the garage's upgrades, each a part of the tractor
(engine torque, rear tires' traction, ballast, drawbar height, the
powershift step, the governor's rated speed) with levels that set its
value outright, and the money events pay by place. A career starts on
every part's first level, an older tractor; `equipped` builds the tractor
from the reference one, and `validate` checks every level against the
class's rules.

![Garage classes](diagrams/svg/garage_classes.svg)

### Career (`tp::career`)

The ladder of classes a career climbs (`data/careers/`): each class pulls
its own season, and a season finished at the ladder's promotion place (1:
the championship won) opens the class above. The player is then asked
whether to move up or stay and defend the title; a class opened stays
open. From promo to top the tractor goes as it is; a new class is a new
tractor, and only the money carries over. The core only
counts classes and places; which class is which is the data's. The
classes planned for the tractor path, with their NTTO and ETPC rules, are
in [career.md](career.md).

![Career classes](diagrams/svg/career_classes.svg)

![Career promotion](diagrams/svg/career_promotion_sequence.svg)

### Class rules (`tp::rules`)

A pulling class's technical limits and the check whether a tractor may
compete. Competition rules, not physics: they are data, checked at setup.

![Class rules](diagrams/svg/rules_classes.svg)

### Godot binding (`app/godot/extension`)

The C++ GDExtension that hands GDScript a `TractorPullRun`: `tp::session`
behind Godot types, and a `TractorPullEvent`: `field::LiveSeason` (the
player and the named rivals, each event's board and standings, the
championship), with the data read through Godot's `FileAccess` (so
`res://` works). It is the only code that includes Godot headers, and holds
no game rules of its own.

![Godot binding classes](diagrams/svg/godot_classes.svg)

### The pull scene (`app/godot/scenes`, `app/godot/scripts`)

GDScript that plays a season's events against the rivals: the start
screen, the event's board (`BoardScreen`, filled in by `EventTexts`), the
player's pulls and the result screen, then the event's results and the
season's. The root script owns the `TractorPullEvent`, advancing the
rivals' work a few milliseconds each frame, and the `TractorPullRun`,
which it sets up for each of the player's pulls (`setup_event_pull()`) or
a practice pull; it builds a view of the track, tractor, sled and chain
from the run's dimensions, and each frame hands it the controls, advances
it by the frame's time and places the views from the blended snapshot; the
cameras follow the tractor and the `Hud` shows the engine and the
distance. Each pull is the player's whole turn (`set_parking()`): from the
bay in the parking (`VenueView`'s, beside the return lane on the right) to
the sled and back, the rivals' tractors parked in the bays behind, two
officials (`Flagman`, at the start and walking ahead of the tractor down
the track, with a flag, or a light wand in the evening) and the gantry's and the `Hud`'s lights showing the run's
signal (green while the pull is good, red to wait or to stop), and the
`Hud` saying what to do next; the result screen comes once the run says the turn is over.
In a class whose tractors are towed back (and with a broken engine) it
comes as soon as the pickup fetches the tractor: the run goes on behind the
result, its log and the standings, `PickupView` drawing the pickup tractor
from the snapshot and a camera beside it following the way back, until the
tractor is in its bay or the player continues; the replay holds it.
Who pulls next, and the standings, are the event's answer.
`DriveControls` is the easy layout on a touch screen: a steering slider, a
hand throttle and gear buttons, each following its own finger so both
thumbs drive at once; the keyboard and a gamepad work it in development.
`TractorLook` paints each class's tractors its own way (the class comes
from the career, or from the tractor's cab or roll bar on a scripted run):
the player's in the class's scheme, the rivals in the class's trim and their
own paints; `TractorView` builds the tractor again when the look or the
sizes change, as after a move up.
`TrackSpace` turns the track's coordinates into Godot's. No physics or rules
live here.
`Guide` takes a new player through their first event: its steps each say on
which screen and under which conditions they belong, and the scene asks it
every frame, with the screen and what holds there, which one shows now;
`GuideCard` draws it beside the control it is about, and a card over the
pull makes the run wait. After the first event it goes on in the garage
(a part's screen is a screen of its own to it), offers tilt steering in the
second, shows the workshop's parts after that, and offers the pro layout in
the third, with its clutch and brakes explained. The scene tells it of
every part bought (`bought()`), and the part's lesson comes before the next
pull; a career from before the guide gets only those.
`Texts` is the game's language: the scripts and the data files say
everything in English, which is the key in `translations/<language>.po`. A
`Label` and a `TouchButton` translate what they show themselves, so their
`text` stays English; only a sentence put together from parts goes through
`Texts` first. `scripts/check_translations.py` finds a text without its
translation.

![Pull scene classes](diagrams/svg/godot_scene_classes.svg)

### Data loading (`tp::data`)

Parses TOML from `data/`, converts to SI units and reuses the core's
validation rules. Never used inside the simulation step. Files are read
through a `ReadFile` function the front end supplies (Godot's `res://` lives
inside the app package, out of `std::filesystem`'s reach); the loaders that
take a `std::filesystem::path` read from the disk.

![Data loading classes](diagrams/svg/data_io_classes.svg)

## Sequence diagrams

### A full run

The driver's inputs step the run until it has a result; after a full pull the
tractor reruns on a heavier sled.

![Full run](diagrams/svg/full_run_sequence.svg)

### A puller's turn

Each step of a turn from the parking: the stage decides what the controls
drive, and moves on when its condition holds.

![Turn](diagrams/svg/turn_sequence.svg)

### One pull step (1 kHz)

The chain's force from where the hitch and hook are, then the tractor and the
sled advance under it, equal and opposite.

![Pull step](diagrams/svg/pull_step_sequence.svg)

### One vehicle step (1 kHz)

The main flow: predict every body, solve the chain of couplings exactly,
advance every body.

![Vehicle step](diagrams/svg/vehicle_step_sequence.svg)

### Weight on the axles and pitch

Where the axle loads come from at the start of a step, and how the body
pitches at its end under the reaction of the axle torque. Wheelies are not
scripted: they appear when that reaction outweighs the tractor.

![Pitch step](diagrams/svg/pitch_step_sequence.svg)

### One engine step (1 kHz)

![Engine step](diagrams/svg/engine_step_sequence.svg)

### Engine, clutch and driveline coupled

The clutch solves for the torque that makes both shafts' speeds match at the
end of the step, limited by its capacity. This keeps the stiff friction
contact stable and free of chatter at 1 kHz.

![Clutch coupling](diagrams/svg/clutch_coupling_sequence.svg)

### Easy controls

One step with the easy layout: the assist reads the engine speed and the
gear in, moves the clutch's engagement, and turns it into a pedal through
the clutch's own curve; the steering follows the control past its dead zone
at the steering rate.

![Easy controls](diagrams/svg/easy_controls_sequence.svg)

### Changing gear

One shift under load a pull goes in with the clutch in. Standing, any other
change needs the clutch pressed; once under way the gearbox never goes below
its lowest gear so far (the gear it moved off in, or the one the powershift
took it to), with the clutch or without. Off the pull (driving to the sled
and away from it) any gear may be chosen. Reverse, and a forward gear out of
it, goes in only with the axle at rest: it has no synchronizer.

![Gear shift](diagrams/svg/gear_shift_sequence.svg)

### A scripted rival's input

The rival lets the clutch in by the clock, then watches the rev counter and
shifts one gear down under load when the sled pulls the engine down.

![Driver input](diagrams/svg/driver_input_sequence.svg)

### Loading a component definition

![Load component](diagrams/svg/load_component_sequence.svg)

### Frame loop

How a front end drives the fixed-step simulation from a variable frame rate,
through the session.

![Frame loop](diagrams/svg/frame_loop_sequence.svg)

### A run in Godot

Setup loads the data through `res://` and the scene builds itself from the
run's dimensions; then every rendered frame the scene sets the controls,
advances the run by the frame's time and draws the blended snapshot.

![Godot frame](diagrams/svg/godot_frame_sequence.svg)

### The game's flow

An event of the season, from the start screen: the board filling in with
the rivals' pulls, the player's pulls and decisions when they are due, the
event's results, the season's standings, and on to the next event and its track.

![Game flow](diagrams/svg/godot_run_flow_sequence.svg)

### Leaving a pull

The exit button opens a menu over the pull, which stands still: the
settings, cancel, or exit. At an event exit first says what leaving makes
of the player (a DNS before they ever hooked on, else a DNF, or last in the
pull-off); leaving drops their pulls, and the rivals pull the event to its end.
The exit button on the start screen and the boards ends the game itself,
saved first.

![Leaving a pull](diagrams/svg/godot_exit_sequence.svg)

### The shop

The game without ads, on Android: `Purchases` asks the Google Play Billing
plugin, which only the build for Google Play carries, what the player owns,
at launch and on every return to the game. So a voucher redeemed in Google
Play is found by the same question as a purchase. The last answer is kept on
the device for a launch without internet.

![The shop](diagrams/svg/godot_shop_sequence.svg)

### The career kept online

`CloudCareer` keeps the save, as the game writes it, in Firestore for who signs
in with Google; the device's own save stays the one the game plays from.
Every write names the version it replaces, so a career played on elsewhere is
found, never written over; so is the one this device sent last when its own
save cannot be read. No SDK: plain HTTPS, the same on every platform;
only the sign-in differs. In a browser (`GoogleSignIn`) the page itself goes to
Google and back. On Android (`AppSignIn`) the phone's browser does, and brings
the answer: by the web game's address, the one Google knows, to a page
(`web/signed_in.html`) whose button opens the game by a link of its own
(`tools/godot/app_link` puts that in the manifest). On Windows
(`WindowsSignIn`) it goes the same way, by a link that is in the player's
registry while the game waits; Windows starts the program anew for it, whose
first scene there (`LinkLauncher`) leaves the link for the game and ends.

![The career kept online](diagrams/svg/godot_cloud_sequence.svg)

### An ad after an event

`Ads` counts the player's events and talks to AdMob's Android library, which
only a Google Play build that sells the game without ads carries. The ad is
fetched before the event it may follow, consent first, and shown over the
screen that comes after the season's board: if there is none, nothing waits
for it.

![An ad after an event](diagrams/svg/godot_ads_sequence.svg)
