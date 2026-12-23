# The tractor, built in code from the run's sizes so it matches the
# simulation: a farm-stock 2WD tractor with its hood and grille, a cab
# frame with the driver, fenders over the big rear wheels and their lugs,
# the exhaust stack, the drawbar at the hitch and the wheelie bar behind.
# A pulling tractor (one with a roll bar, the Sport classes) is drawn as
# today's are: a rounded two-tone bonnet sloping to its nose, a black frame
# out to the front weights, discs over the rear rims, its model's fenders
# (big rounded ones, or short ones over the tires' tops), a high-backed
# seat and a silver roll bar.
# The weights show where the puller set them: suitcase weights on the
# front bracket, and at the rear a stack behind the axle between the
# wheels, then slabs under the belly, then plates just ahead of the rear
# wheels, in proportion; never on the wheels.
#
# The body pitches about the rear axle; the rear wheels turn at their
# sides' speeds and the front wheels steer. Smoke rises with the fuel,
# blacker the less completely it burns (more fuel than the turbo has
# air for, and the engine pulled down), and more of it the more powerful
# the engine; the rear tires throw dirt as they slip. Placed from the
# snapshot each frame; the wheels' angles are only for drawing.
class_name TractorView
extends Node3D

const TIRE := Color(0.08, 0.08, 0.08)
const IRON := Color(0.22, 0.22, 0.24)
const FRAME := Color(0.06, 0.06, 0.06)
const CHROME := Color(0.8, 0.8, 0.82)
const TAIL_LAMP := Color(0.9, 0.06, 0.03)
const WEIGHT := Color(0.9, 0.72, 0.1)
# Nearly clear and colourless: the cab and the driver show through it.
const GLASS := Color(0.92, 0.94, 0.94, 0.15)
const LAMP := Color(1.0, 0.95, 0.75)
const DIRT := Color(0.45, 0.31, 0.19)
const DUST := Color(0.66, 0.54, 0.42)
# The dark of a pulling tractor's frame and grille, and the usual width of
# its weight box or rack [m].
const PULLER_DARK := Color(0.08, 0.08, 0.09)
const NOSE_WIDTH_M := 0.72
# Its front frame: two black rails under the bonnet out past the front
# axle to a bumper, where the weights hang [m].
const FRAME_RAIL_M := Vector2(0.1, 0.16)
const FRAME_RAILS_APART_M := 0.5
# The pulling tractor's front frame: past the bonnet's nose to the bumper,
# at this height above the front axle, and the bumper's depth [m].
const FRAME_PAST_HOOD_M := 0.15
const FRAME_ABOVE_FRONT_AXLE_M := 0.3
const BUMPER_DEPTH_M := 0.14
# A Pro Stock's frame rails start this far ahead of the rear axle, in the
# gearbox [m].
const FRAME_FROM_GEARBOX_M := 0.45
# A pulling tractor's bonnet, frame and stack are drawn for one of this
# wheelbase (the Sport 2.5 t's) and grow with a longer one: a heavier class
# pulls a bigger tractor, its bonnet wider and taller [m]. No smaller than
# drawn, and at most this much bigger.
const BODY_WHEELBASE_M := 2.2
const BODY_MOST_SCALE := 1.4
# A weight rack (a model's "rack" nose) reaches this far past the hood's
# nose, instead of the bumper's FRAME_PAST_HOOD_M [m].
const RACK_PAST_HOOD_M := 0.5
# A pulling turbo's big stack (a model's "fat" one): this much thicker and
# longer than the usual one.
const FAT_STACK_RADIUS := 1.5
const FAT_STACK_LENGTH := 1.15
# The front weights hang this far ahead of the pulling tractor's bumper [m].
const WEIGHTS_AHEAD_OF_BUMPER_M := 0.03
# The pulling seat's back: this tall over the seat [m].
const RACING_SEAT_BACK_M := 0.7

# Shapes the simulation does not size [m].
const HOOD_WIDTH_M := 0.62
const HOOD_TOP_M := 0.65          # above the rear axle
# The rebuilt tractor's hood body's depth below the usual top: its bottom
# over the engine, where a Pro Stock's frame rails reach up to [m].
const HOOD_DEPTH_M := 0.5
const HOOD_PAST_FRONT_AXLE_M := 0.3
# A model's low seat (its "seat": "low", a Pro Stock's): the floor, the
# seat, the driver, the controls and the cage this much lower, the driver
# down between the rear wheels [m].
const LOW_SEAT_DROP_M := 0.32
# A model's "huge" stack (a Pro Stock's): this much thicker, and shorter
# than the usual one, out of the hood ahead of the cage, this far ahead of
# the rear axle unless the model says (its stack_ahead) [m].
const HUGE_STACK_RADIUS := 2.2
const HUGE_STACK_LENGTH := 0.78
const HUGE_STACK_AHEAD_M := 1.4
# A farm hood's top rounds over this share of its half width.
const HOOD_TOP_ROUND := 0.35
# A farm hood starts this far ahead of the rear axle, at the dashboard [m].
const HOOD_BACK_M := 0.75
const CAB_ROOF_M := 1.75          # above the rear axle
const CAB_HALF_DEPTH_M := 0.55
# The cab-side exhaust ends this far over the cab's roof [m].
const SIDE_STACK_OVER_ROOF_M := 0.2
const CAB_FLOOR_M := 0.35         # above the rear axle
# A cab's or cage's roof: its thickness and how far it overhangs [m].
const CAB_ROOF_THICK_M := 0.12
const CAB_ROOF_OVERHANG_M := 0.08
const BEACON := Color(1.0, 0.55, 0.05)
const BEACON_RADIUS_M := 0.07
const WORK_LAMP_M := Vector3(0.12, 0.08, 0.06)
# A pulling tractor's roll bar: a hoop behind the seat, clear of the
# driver's helmet, above the rear axle and behind it [m].
const SPORT_ROLL_BAR_TOP_M := 1.86
const ROLL_BAR_BEHIND_M := 0.36
const ROLL_BAR_TUBE_M := 0.035
# A Supersport driver's cell: its half width (just wider than the seat),
# the top of its arches over the helmet, above the rear axle, its hoops
# along the tractor (behind the seat to before the face), the segments of
# each arch, and the ladder's rungs up each side, as shares of the posts'
# height [m]. A Pro Stock's cage is wider, out to its fenders' inner decks
# (_cell_half_width_m).
const CELL_HALF_WIDTH_M := 0.34
const CELL_TOP_M := 1.86
const CELL_HOOPS_M: Array[float] = [-0.42, -0.12, 0.2]
const CELL_ARCH_SEGMENTS := 8         # a multiple of 4: the bars meet its quarters
const CELL_RUNGS: Array[float] = [0.35, 0.65]
# The cab camera: at the seated driver's eyes, a little in front of the
# face so the head does not fill the view, above the rear axle [m]; and
# its near plane, close enough for the steering wheel [m].
const EYES_AHEAD_M := 0.12
const EYES_UP_M := 1.38
const CAB_NEAR_M := 0.05
# The eyes look a little down, at the road ahead over the dashboard, so the
# wheel and the gauges sit in the bottom of the view [rad].
const EYES_DOWN_RAD := 0.2
# A flat fender's inner wall reaches down to this share of its height over
# the axle: the axle housing's top.
const FLAT_FENDER_WALL_FROM := 0.25
# A flat fender: this far over its tire [m]; its flat top this long and
# its middle this far ahead of the axle (negative: behind), each a share
# of its height over the axle; an end slope this long, falling this steeply
# [rad] (or less: _flat_slope_rad); its panels this thick, and the lamp
# this far back from its top's front [m].
const FLAT_FENDER_GAP_M := 0.05
const FLAT_FENDER_LENGTH := 0.95
const FLAT_FENDER_MIDDLE := -0.15
const FLAT_FENDER_SLOPE := 0.4
const FLAT_FENDER_SLOPE_RAD := 0.75
const FLAT_FENDER_THICKNESS_M := 0.04
const FLAT_FENDER_LAMP_BACK_M := 0.1
# A short fender: an arc over the top of the tire, from this angle ahead
# of the axle to this one behind it (0 straight ahead, π/2 straight up)
# [rad], this close over the tire and this much wider than it [m]; the
# round and wide fenders' arc runs from the cab to the front of the wheel.
const SHORT_FENDER_FROM_RAD := 0.85
const SHORT_FENDER_TO_RAD := 2.15
const SHORT_FENDER_GAP_M := 0.07
const SHORT_FENDER_WIDER_M := 0.04
# The molded fender's model and the tire it was built for (radius and
# width, tools/models/rear_fender.py) [m]: it is scaled to this tractor's.
const MOLDED_FENDER := "res://assets/models/rear_fender.glb"
# How far a Pro Stock's stack reaches further down into a model bonnet
# [m]: the curved and modern ones' tops fall below the flat hood's where
# the stack stands; on the classic's flat top the extra length is hidden
# inside the bonnet, so one value serves all three.
const MODEL_BONNET_STACK_SINK_M := 0.2
# A model bonnet's file, by its name (tools/models/bonnets.py).
const MODEL_BONNET := "res://assets/models/bonnet_%s.glb"
# A tire model by its tread, or "front" (tools/models/tires.py).
const MODEL_TIRE := "res://assets/models/tire_%s.glb"
# The tires squashed on the ground (shaders/tire.gdshader).
const TIRE_SHADER := preload("res://shaders/tire.gdshader")
const HEAT_SHIMMER := preload("res://shaders/heat_shimmer.gdshader")
# A Pro Stock's front weight block (tools/models/weight_block.py).
const WEIGHT_BLOCK := "res://assets/models/weight_block.glb"
# A Super Stock's parts (tools/models/super_stock_parts.py): its stacks by
# their cut ("slant" or "flat"), its wide weight box and the box's rounded
# end (the left one; the right one mirrored).
const MODEL_STACK := "res://assets/models/stack_%s.glb"
const WIDE_BOX := "res://assets/models/weight_box.glb"
const WIDE_BOX_END := "res://assets/models/weight_box_end.glb"
const WIDE_BOX_END_WIDTH_M := 0.17
# The pair of stacks: a pipe's width, and each one's middle this far off
# the tractor's [m].
const PAIR_STACK_WIDTH_M := 0.2
const PAIR_STACK_ASIDE_M := 0.14
# How far a slant-cut pipe's flame starts below its top [m].
const PAIR_SLANT_SINK_M := 0.09
# The plate behind a Pro Stock's seat (tools/models/rear_plate.py).
const REAR_PLATE := "res://assets/models/rear_plate.glb"
const MOLDED_FENDER_TIRE_RADIUS_M := 0.8
const MOLDED_FENDER_TIRE_WIDTH_M := 0.75
# The plate behind a Pro Stock's seat (_add_rear_shield()), in the paint
# or black (the model's "shield"; tools/models/rear_plate.py): behind the
# cage's back hoop, covering it, its top under the molded fenders, which
# reach back over it; its clearance from the tires, and its bottom below the
# axle (above the drawbar and the wheelie bar's rails, which pass under
# it), a share of the rear tire's radius [m].
const SHIELD_BEHIND_CAGE_M := 0.06
# Its depth (the model's flanges, bent forward) and how far its top reaches
# up into the fender's back end, hidden by it [m].
const SHIELD_DEPTH_M := 0.07
const SHIELD_INTO_FENDER_M := 0.01
const SHIELD_CLEAR_OF_TIRE_M := 0.02
const SHIELD_BELOW_AXLE := 0.2
# The molded fender's arc, as tools/models/rear_fender.py builds it over
# the tire it was made for (MOLDED_FENDER_TIRE_RADIUS_M): its underside
# GAP_BACK_M over the tire at its back end, from ARC_FROM_DEG behind the
# axle, kicked up KICK_M over its last KICK_DEG [m, deg]. Copied from the
# script: keep them in step.
const MOLDED_FENDER_GAP_BACK_M := 0.06
const MOLDED_FENDER_FROM_DEG := 52.0
const MOLDED_FENDER_KICK_M := 0.05
const MOLDED_FENDER_KICK_DEG := 10.0
# How far its deck's inner wall stands inside the tire's inner side, over
# that tire (INNER_PAST_M + INNER_DECK_M), and the cage's clearance from it [m].
const MOLDED_FENDER_INSIDE_TIRE_M := 0.15
const CELL_CLEAR_OF_FENDER_M := 0.02
# A Pro Stock's wheelie bar and hitch (tools/models/rear_end.py), fitted
# from under the axle housing back to the data's wheelie bar tip and
# hitch: where they start ahead and above, their width; the hitch tower's
# foot below the hitch, and the wheelie bar's wheel radius [m].
# A Pro Stock ("layout" "pro_stock"), after the owner's photos: the
# cockpit moved ahead of the rear axle, between the bonnet's back and the
# fenders; the bonnet from just ahead of the dash out past the front axle,
# its bottom on a low frame in the paint (from just ahead of the rear
# tires); a long weight box low at the nose; a tall cage, its main hoop's
# feet where the cell's back hoop stands; polished rims [m, above the
# ground or ahead of the rear axle].
const PRO_COCKPIT_AHEAD_M := 0.25
const PRO_BONNET_BACK_M := 1.4
# Low, so that the bonnet's top stands about as high as the rear tires and
# the driver sees the track over it.
const PRO_BONNET_BOTTOM_M := 0.76
const PRO_BONNET_SINK_M := 0.008
# The frame runs back between the rear tires, as narrow as their gap
# leaves it.
const PRO_FRAME_BACK_M := 0.15
const PRO_FRAME_CLEAR_OF_TIRES_M := 0.03
const PRO_FRAME_BOTTOM_M := 0.4
const PRO_FRAME_WIDER_M := 0.02
const PRO_BOX_LENGTH_M := 0.485
const PRO_BOX_WIDER_M := 0.04
const PRO_BOX_BOTTOM_M := 0.35
const PRO_BOX_HEIGHT_M := 0.4
# The cage model's size (tools/models/roll_cage.py): a pod from behind the
# seat to just ahead of the wheel, its middle this far ahead of the back
# hoop's feet; its tube.
const PRO_CAGE_LENGTH_M := 0.776
const PRO_CAGE_HEIGHT_M := 1.45
const PRO_CAGE_MIDDLE_AHEAD_M := 0.38
const PRO_CAGE_TUBE_M := 0.028
# The seat dropped less than a Supersport's, the driver a grown man of
# about 1.84 m (People stand 1.78 m).
const PRO_SEAT_DROP_M := 0.12
const PRO_DRIVER_SCALE := 1.03
# The housing the steering column comes out of, a big upright block between the dash
# and the bonnet's back, in the paint: its back face (ahead of the rear
# axle), width and top below the bonnet's [m]; the wheel more upright than
# a farm tractor's, on a column straight into it.
const PRO_HOUSING_BACK_M := 0.92
const PRO_HOUSING_WIDTH_M := 0.74
const PRO_HOUSING_BELOW_TOP_M := 0.08
const PRO_WHEEL_AT := Vector3(0.42, 0.0, 0.85)
const PRO_WHEEL_TILT_RAD := 1.15
# The dash low enough that the driver looks over it and the bonnet down
# the track, the wheel low enough that its rim leaves the dials in sight.
const PRO_DASH_UP_M := 1.03
const PRO_DASH_TILT_RAD := 0.12
const PRO_FRAME := "res://assets/models/frame.glb"
const PRO_CAGE := "res://assets/models/roll_cage.glb"
const REAR_RIM := "res://assets/models/rim_deep.glb"
const FRONT_RIM := "res://assets/models/rim_mag.glb"
# The farm tractors' parts made in Blender (tools/models/farm_hoods.py and
# farm_parts.py). The engine fills the box from behind the gearbox to the
# front axle's support [m, ahead of the rear axle, above it]; the cab fits
# the glass's box, its roof on top.
const FARM_HOOD := "res://assets/models/farm_hood_%s.glb"
const FARM_ENGINE := "res://assets/models/farm_engine.glb"
const FARM_ENGINE_BACK_M := 0.5
const FARM_ENGINE_PAST_AXLE_M := 0.1
const FARM_ENGINE_HEIGHT_M := 0.55
const FARM_ENGINE_UP_M := 0.05
const FARM_CAB := "res://assets/models/farm_cab_%s.glb"
const FARM_FENDER := "res://assets/models/farm_fender_%s.glb"
const FARM_REAR_RIM := "res://assets/models/farm_rim_rear.glb"
const FARM_FRONT_RIM := "res://assets/models/farm_rim_front.glb"
# The farm rims' radius, a share of their tire's.
const FARM_REAR_RIM_SHARE := 0.62
const FARM_FRONT_RIM_SHARE := 0.6
# A rounded cab roof's crown stands this far over its lid, where the
# beacon and lamps go [m].
const CAB_CROWN_M := 0.06
# A fender this much wider than its tire: a full one, and a wide one [m].
const FENDER_WIDER_M := 0.1
const WIDE_FENDER_WIDER_M := 0.24
const FARM_EXHAUST := "res://assets/models/farm_exhaust.glb"
# The tire the farm fenders are made over, and their width [m].
const FARM_FENDER_TIRE_RADIUS_M := 0.8
const FARM_FENDER_WIDTH_M := 0.57
# A farm tractor's suitcase weights hang below its grille: this high over
# the front axle, plates this high [m].
const FARM_WEIGHTS_UP_M := 0.16
const FARM_PLATE_HEIGHT_M := 0.4
# The Sport tractors' parts made in Blender (tools/models/sport_hoods.py and
# sport_parts.py). The frame: from in the gearbox [m, ahead of the rear axle],
# its rails this high, the bumper this wide and high (on a 2.2 m wheelbase;
# they grow with the tractor) [m].
const SPORT_HOOD := "res://assets/models/sport_hood_%s.glb"
const SPORT_PART := "res://assets/models/sport_%s.glb"
const SPORT_FRAME_BACK_M := 0.55
const SPORT_RAIL_M := 0.16
const SPORT_BUMPER_M := Vector2(0.82, 0.18)
const RAIL_GREY := Color(0.42, 0.43, 0.45)
# The engine: ahead of the hood's back [m], its share of the hood's length
# (the rest is the nose), its width, its sump below the rails [m], and how
# far up the hood it reaches.
const SPORT_ENGINE_AHEAD_M := 0.09
const SPORT_ENGINE_SHARE := 0.72
const SPORT_ENGINE_WIDTH_M := 0.46
# The hoods open at the sides, and the engine's width under a closed one,
# its turbo and headers inside it [m].
const SPORT_OPEN_HOODS: Array[String] = ["sixties", "seventies"]
const SPORT_CLOSED_ENGINE_WIDTH_M := 0.33
const SPORT_SUMP_BELOW_M := 0.05
const SPORT_ENGINE_UP_SHARE := 0.6
# The roll bar over its braces, and the cage: long and wide [m]. The cage
# stands centred over the rear axle, round the seat.
const SPORT_ROLL_BAR_M := Vector2(0.44, 0.9)
const SPORT_CAGE_M := Vector2(0.72, 0.72)
const SPORT_REAR_RIM_SHARE := 0.64
const SPORT_FRONT_RIM_SHARE := 0.6
# The width of the tire the low fenders are made over [m].
const SPORT_FENDER_TIRE_WIDTH_M := 0.62
# How far the stack's foot stands down in the hood [m].
const SPORT_STACK_SINK_M := 0.15
const ENGINE_METAL := Color(0.13, 0.13, 0.14)
const STACK_METAL := Color(0.58, 0.58, 0.61)
const STACK_ROUGHNESS := 0.24
const WHEELIE_BAR := "res://assets/models/wheelie_bar.glb"
const MODEL_HITCH := "res://assets/models/hitch.glb"
const REAR_END_FRONT_M := -0.28
const REAR_END_TOP_M := -0.17
const WHEELIE_BAR_WIDTH_M := 0.62
const WHEELIE_BAR_WHEEL_M := 0.08
const HITCH_FRONT_M := -0.19
const HITCH_WIDTH_M := 0.17
const HITCH_BELOW_M := 0.075
# How far the hook reaches back past the hitch point [m].
const HITCH_HOOK_PAST_M := 0.02
const ARC_FENDER_FROM_RAD := 0.25
const ARC_FENDER_TO_RAD := PI - 0.55
# The steering wheel: its hub ahead of and above the rear axle, tilted back
# towards the driver [m, rad]; turned this many times the front wheels'
# angle (the steering box's ratio).
const WHEEL_AT := Vector3(0.43, 0.0, 1.03)
# The seated driver's feet, where People's origin goes [m, in the cockpit].
const DRIVER_FEET_AT := Vector3(0.37, 0.0, 0.3)
const WHEEL_TILT_RAD := 0.85
const WHEEL_RADIUS_M := 0.18
const STEERING_RATIO := 12.0
# The dashboard behind the wheel: a panel leaning back towards the driver
# with a rev counter and a boost gauge [m, rad]. The needles sweep this far
# from rest to the top of their dial [rad].
const DASH_AT := Vector3(0.7, 0.0, 0.92)
const DASH_SIZE := Vector3(0.5, 0.2, 0.06)
const DASH_TILT_RAD := 0.6
# Under a farm tractor's dashboard, a column this wide and deep [m].
const DASH_COLUMN_M := Vector2(0.34, 0.14)
const GAUGE_RADIUS_M := 0.06
const NEEDLE_SWEEP_RAD := 4.2
# The rev counter's top, a share past the rated speed; its dial's ticks.
const REV_COUNTER_HEADROOM := 1.25
const DIAL_TICKS := 9
const DIAL := Color(0.93, 0.93, 0.9)
const NEEDLE := Color(0.9, 0.2, 0.1)
# The rear tires' tread, as fitted (the run's rear_tire_tread): lugs per
# side of the chevron, how tall, how thick along the tread, how long (a
# share of the tire's width), turned how far off square, and how far
# from the tread's middle they start (a share of the width) [m, rad]. A
# farm tire's few tall lugs, an open centre between the halves; one cut for
# pulling, lower; a puller tire's many low, sharp bars meeting in the
# middle as a V; a radial cut down until it is nearly smooth, its bars
# barely standing off the carcass.
const TREADS: Array[String] = ["farm", "cut", "puller", "radial"]
# A big painted weight box on the front (a model's "box" nose): its size
# beside the bonnet's width, its height and depth [m].
const BOX_WIDER_M := 0.16
const BOX_HEIGHT_M := 0.42
const BOX_DEPTH_M := 0.38
# How far the box's middle sits above the frame's end, a share of its height.
const BOX_RISE := 0.3
# A front weight's thickness and the step from one to the next [m].
const PLATE_THICK_M := 0.045
const PLATE_PITCH_M := 0.05
# A weight block's side plates: their height and length, shares of the
# block's.
const SIDE_PLATE_HEIGHT := 0.86
const SIDE_PLATE_LENGTH := 0.82
# The gearbox behind the engine: width, height and length, its middle ahead
# of the rear axle; the engine's width. The same on every tractor, whatever
# its hood, so the rear weights bolt to them [m].
const GEARBOX_SIZE_M := Vector3(0.75, 0.62, 0.9)
const GEARBOX_AHEAD_M := 0.2
const ENGINE_WIDTH_M := 0.5
# The weights as they come, so any class's ballast draws right [kg]; and
# as many as the front bracket takes.
const PLATE_KG := 45.0
const MAX_PLATES := 12
# The rear weights: as many behind the axle, then under the belly, then
# ahead of the rear wheels (each there a pair of half plates, one a side).
const MAX_BEHIND := 4
const MAX_BELLY := 4
const MAX_AHEAD := 4
# Behind the axle, above the drawbar: a plate's width and height, the
# stack's front face and bottom against the axle [m].
const BEHIND_SIZE_M := Vector2(0.6, 0.42)
const BEHIND_FROM_M := GEARBOX_AHEAD_M - GEARBOX_SIZE_M.z / 2.0 - 0.02
const BEHIND_BOTTOM_M := -0.2
# Behind a Pro Stock's plate instead, above its hitch tower.
const PRO_BEHIND_BOTTOM_M := -0.15
# Under the belly, one behind the other from here ahead of the axle: a
# slab's width, height and length, the step, and their top (under the
# gearbox; a Pro Stock's under its frame) [m].
const BELLY_SIZE_M := Vector3(0.6, 0.1, 0.14)
const BELLY_FROM_M := 0.3
const BELLY_PITCH_M := 0.15
const BELLY_TOP_M := -GEARBOX_SIZE_M.y / 2.0
# Ahead of the rear wheels, on the tractor's sides: a half plate's height
# and length, clear of the tire, against the engine's side [m].
const AHEAD_SIZE_M := Vector2(0.38, 0.3)
const AHEAD_CLEAR_OF_TIRE_M := 0.12
const AHEAD_HALF_WIDTH_M := ENGINE_WIDTH_M / 2.0
const AHEAD_MIDDLE_M := -0.05
# Taken off before rounding up, so a share that is a whole number of weights
# in doubles a hair over does not draw one more.
const WEIGHT_COUNT_TOLERANCE := 1e-6
# Slip above which the rear tires throw dirt, and where they throw most.
const DIRT_FROM_SLIP := 0.08
const DIRT_FULL_SLIP := 0.5
# The smoke: an engine of SMOKE_REFERENCE_POWER_W (the farm stock
# class's) makes SMOKE_PUFFS puffs over their lifetime; a more powerful
# one burns more fuel, so more and bigger puffs, as the square root of
# its power, up to SMOKE_SIZE_MAX times as much [W, puffs].
const SMOKE_REFERENCE_POWER_W := 68000.0
const SMOKE_PUFFS := 60
const SMOKE_SIZE_MAX := 5.5
# The puffs stop growing in number from this size on (the phone's budget);
# bigger engines' puffs are only bigger and blown out faster.
const SMOKE_PUFFS_MOST_SIZE := 3.5
# How black the smoke burns (soot, 0 to 1) at full fuel: a pulling
# engine's full fuel is rich, so mostly black already; blacker still
# while the turbo lags behind the fuel (too little air) and as the load
# pulls the engine down to where it burns worst. The two share what is
# left above the base (SOOT_RICH + SOOT_LUGGING = 1), so each still
# darkens it, together up to all black.
const SOOT_BASE := 0.7
const SOOT_RICH := 0.6
const SOOT_LUGGING := 0.4
# How black a class burns goes with its smoke (TractorLook.smoke): the
# club's farm tractors (little smoke) only this share of the soot, so
# their smoke stays grey; the Pro Stock's (1) all of it, jet black; each
# class between them by its smoke.
const SOOT_SMALL_ENGINE := 0.25
# A class's smoke (TractorLook.smoke) also sets how many puffs: the least
# smoking class's this share of the engine's, the Pro Stock's all; each
# puff smaller by SMOKE_SMALLEST_PUFF at the least; both as the square of
# the smoke, so the Pro Stock's column stands out from the classes below
# it [share].
const SMOKE_FEWEST_PUFFS := 0.3
const SMOKE_SMALLEST_PUFF := 0.5
# A puff's size out of the stack, before it grows (SMOKE_SMALLEST_PUFF,
# the engine's size): big enough that the puffs run together [m].
const SMOKE_PUFF_M := 1.0
# The Pro Stock's column (TractorLook.smoke 1) has this many times the
# puffs of the engine's size; the classes below it fewer, as the square of
# their smoke (SMOKE_FEWEST_PUFFS the least).
const SMOKE_MOST_PUFFS := 1.8
# A light smoker's puffs spread and drift and are gone soon; a heavy one's
# leave the stack fast in a narrow column that the air slows (damping) so
# the puffs pile up, opaque, and hang longer; between them as the square of
# the class's smoke [s, deg, m/s²].
const SMOKE_LIFETIME_S := 2.2
const SMOKE_COLUMN_LIFETIME_S := 3.2
const SMOKE_SPREAD_DEG := 12.0
const SMOKE_COLUMN_SPREAD_DEG := 4.0
const SMOKE_DAMPING := 0.6
const SMOKE_COLUMN_DAMPING := 18.0
# A heavy smoker blows its smoke out this many times harder: shot straight
# up, the air brakes it hard (SMOKE_COLUMN_DAMPING), so it stops rising a
# few metres up and hangs where it was while the tractor drives on: up
# first, then back [share].
const SMOKE_COLUMN_PUSH := 2.2
# A heavy smoker's puff out of the stack, as a share of its size, so the
# column's foot is as narrow as the pipe; how far it spreads by the end of
# its life; and how thick it still is halfway [share].
const SMOKE_COLUMN_FOOT := 0.3
const SMOKE_COLUMN_SPREADS := 6.5
const SMOKE_COLUMN_THICK := 1.0
# The smoke rises warm out of the stack (SMOKE_RISE) and drifts with a
# light wind across the track, standing in for the air's drag towards
# it (SMOKE_WIND, the same breeze as the dust's) [m/s²].
const SMOKE_RISE := 0.6
const SMOKE_WIND := Vector3(0.35, 0.0, 0.25)
# The heat over the stack: the air shimmers (the scene behind it bent a
# little, at the high graphics level only: it reads the screen back), in
# a column this wide and tall, the more with more fuel; out of every
# engine, the methanol one too, which shows nothing else [m, share].
const SHIMMER_WIDTH_M := 0.45
const SHIMMER_HEIGHT_M := 1.2
const SHIMMER_IDLE := 0.25
# A bigger engine blows its smoke out harder, so higher: the puffs leave
# the stack this much faster per unit of the smoke's size (as a power of
# it), a pulling engine's column standing high over the track.
const SMOKE_PRESSURE_POWER := 0.6
# The smoke's colour from clean (light grey, little fuel) to sooty (jet
# black, as a pulling engine on full fuel blows); and below this fuel the
# stack shows nothing. Each puff thins out (to clear) as it rises, its
# colour kept: it does not turn grey.
const SMOKE_CLEAN := Color(0.42, 0.42, 0.43)
const SMOKE_SOOTY := Color(0.015, 0.015, 0.015)
const SMOKE_FROM_FUEL := 0.05
# The flame out of the stack: an engine of more than FLAME_FROM_POWER_W
# (about 2200 hp: a built Pro Stock's, never a Supersport's, whose
# strongest makes about 2000 hp; ProStockRuns.OnlyAProStockFlames) pulling hard, on nearly full fuel at
# nearly full boost, blows burning fuel out of its stack, a red tongue
# about the size of a beer bottle (FLAME_LENGTH_M, flickering down to
# FLAME_SHORTEST of it; seeded, FLAME_FLICKER_SEED, so pictures repeat)
# [W, share, m].
const FLAME_FROM_POWER_W := 1.62e6
const FLAME_FROM_FUEL := 0.9
const FLAME_FROM_BOOST := 0.8
const FLAME_FLICKER_SEED := 7
const FLAME_LENGTH_M := 0.25
const FLAME_SHORTEST := 0.6
const FLAME_OUTER := Color(1.0, 0.28, 0.05, 0.85)
const FLAME_INNER := Color(1.0, 0.78, 0.25, 0.95)
const FLAME_OUTER_WIDTH := 0.75
const FLAME_INNER_WIDTH := 0.4
# Methanol burns without soot, so its stacks blow no smoke at all (only
# the heat's shimmer), and its flame is pale and bluish.
const METHANOL_FLAME_OUTER := Color(0.42, 0.6, 1.0, 0.4)
const METHANOL_FLAME_INNER := Color(1.0, 0.86, 0.66, 0.6)
# Speed from which the rolling tires raise dust [m/s].
const DUST_FROM_SPEED_M_S := 0.3

# The tractor's colours and number (its class's, or a rival's); set
# before build(). A new look builds the tractor again.
var look := TractorLook.new()
var _body := Node3D.new()        # pivots about the rear axle
var _cab_camera: Camera3D = null
var _hitch := Marker3D.new()
var _rear_left := Node3D.new()
var _rear_right := Node3D.new()
var _front_left_steer := Node3D.new()
# Each tire's squashing material, its wheel and whether it is a rear one.
var _squashed: Array[Dictionary] = []
# The tires' deflection at rest (drawn that much larger than their rolling
# radius), the axle's height and the wheelbase, for the body's sag [m].
var _rear_rest_deflection_m := 0.0
var _front_rest_deflection_m := 0.0
var _axle_height_m := 0.0
# Where the rear axle stands at rest as tuned [m]: lower than as measured
# with the weights further back or the tires softer.
var _rest_axle_height_m := 0.0
var _wheelbase_m := 0.0
# The tires' deflection now [m].
var _rear_deflection_m := 0.0
var _front_deflection_m := 0.0
var _front_right_steer := Node3D.new()
var _front_left := Node3D.new()
var _front_right := Node3D.new()
var _front_weights := Node3D.new()
var _rear_weights := Node3D.new()
var _smoke := CPUParticles3D.new()
# The heat's shimmer over the stack (SHIMMER_*), and its material.
var _shimmer := MeshInstance3D.new()
var _shimmer_material: ShaderMaterial
# The flame at the stack's top, shown while the engine pulls hard enough
# (_show_flame()); and whether this engine can make one.
var _flame := Node3D.new()
var _flame_outer := StandardMaterial3D.new()
var _flame_inner := StandardMaterial3D.new()
var _flaming_engine := false
var _flicker := RandomNumberGenerator.new()
# What the driver sits in (the floor, the seat, the cage, the controls,
# the cab camera): the body, or a node set lower for a low seat.
var _cockpit: Node3D = _body
# How far the hood reaches past the front axle, and how much wider it is
# than the usual (the model's hood_reach, hood_width) [m, share].
var _hood_reach_m := HOOD_PAST_FRONT_AXLE_M
var _hood_width := 1.0
var _dirt: Array[CPUParticles3D] = []
var _dust: Array[CPUParticles3D] = []
# What the tractor was built for (its look and sizes): built again when
# that changes, as after a move up to the next class.
var _built_for := ""
# Drawn as a pulling tractor (a roll bar, the Sport classes) or a farm one.
var _pulling_look := false
# The model drawn (TractorModels.style()), and the sizes it sets: the farm
# hood's top and the cab's roof above the rear axle, the bonnet's height
# as a share [m, m, share].
var _style: Dictionary = TractorModels.STYLES["farm_classic"]
var _hood_top_m := HOOD_TOP_M
# How much a "sloped" hood falls to its nose [rad].
var _hood_fall_rad := 0.0
# A farm tractor (the Standard class's): its parts the farm models.
var _farm := false
# A Sport tractor: a farm hood on a pulling frame, models made in Blender.
var _sport := false
var _cab_roof_m := CAB_ROOF_M
# Half the cab's width, from the rear track [m].
var _cab_half_width_m := 0.5
# How much bigger than drawn the pulling tractor's body is (BODY_WHEELBASE_M).
var _body_scale := 1.0
# A rebuilt tractor's farm hood, as much wider and taller (1 on a farm or a
# bonnet tractor); how far its frame reaches past the nose [m].
var _hood_scale := 1.0
var _frame_past_hood_m := FRAME_PAST_HOOD_M
# The front of the frame: its depth (a bumper, or a weight box) [m].
var _bumper_depth_m := BUMPER_DEPTH_M
# A weight box on the front (a model's "box" nose), its plates the weights.
var _weight_box := false
# A Pro Stock's weight block (nose "block"), the model, its weights on its sides.
var _weight_block := false
# The cage's half width: a Pro Stock's (molded fenders) as wide as its
# fenders' decks leave between the rear tires, as on the owner's photo [m].
var _cell_half_width_m := CELL_HALF_WIDTH_M
# A Pro Stock's layout ("layout" "pro_stock"): its own front, cockpit and cage.
var _pro_stock := false
# Half the width of its frame, between the rear tires [m].
var _pro_frame_half_width_m := 0.4
# A Super Stock's weight box ("nose" "wide_box"): its rounded ends, left and
# right, outside the ballast's plates (_show_weights()).
var _box_ends: Array[Node3D] = []
# Whether the engine burns methanol: a haze for smoke, a pale flame.
var _methanol := false
# The rear tires' tread drawn (TREADS).
var _tread := "cut"
var _rear_radius_m := 1.0
var _front_radius_m := 0.5
var _rated_rad_s := 230.0
# How much more smoke than the reference engine's this one makes
# (smoke_size_of()).
var smoke_size := 1.0
# How much this tractor smokes, 0 (none) to 1 (TractorLook.smoke; none on
# methanol), as its class's look has it.
var smoke_level := TractorLook.DEFAULT_SMOKE
# How hard the stack blows its puffs out, times the reference engine's.
var _smoke_push := 1.0
# Whether the engine has a turbo (a full boost): only then can it lag
# behind the fuel.
var _turbo := true
# The steering wheel, turned about its own axis, and the gauges' needles.
var _steering_wheel := Node3D.new()
var _rev_needle := Node3D.new()
var _boost_needle := Node3D.new()
var _stall_rad_s := 70.0
# The governor's limit: the rev counter's red zone starts there.
var _high_idle_rad_s := 250.0
# How many of the rev counter's ticks are red (for the tests).
var rev_red_ticks := 0
var _rear_left_angle := 0.0
var _rear_right_angle := 0.0
var _front_angle := 0.0


# The parts join the tree in build(), for the first pull; the game can quit
# before one (on the start screen), so the parts never added are freed here.
func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE:
		_free_loose_parts()


func _free_loose_parts() -> void:
	for part: Node in [_body, _hitch, _rear_left, _rear_right, _front_left_steer,
			_front_right_steer, _front_left, _front_right, _front_weights, _rear_weights,
			_smoke, _shimmer, _flame, _steering_wheel, _rev_needle, _boost_needle]:
		if part.get_parent() == null:
			part.free()


# The tractor from the run's sizes and its look, once; every pull after
# that only moves the weights to where the puller set them, until another
# tractor or look comes.
func build(d: Dictionary) -> void:
	# The engine's speeds first: the dashboard's rev counter is drawn from them.
	_rated_rad_s = d["rated_omega_rad_s"]
	_high_idle_rad_s = d.get("high_idle_omega_rad_s", _rated_rad_s)
	_stall_rad_s = d["stall_omega_rad_s"]
	var built_for := _shape_of(d)
	if built_for != _built_for:
		if not _built_for.is_empty():
			_take_down()
		_built_for = built_for
		_build_body(d)
	_show_weights(d)
	_methanol = bool(d.get("methanol", false))
	_colour_flame()
	_size_smoke(TractorView.smoke_size_of(float(d.get("max_net_power_w", 0.0))))
	_flaming_engine = TractorView.can_flame(float(d.get("max_net_power_w", 0.0)))
	_flicker.seed = FLAME_FLICKER_SEED
	_turbo = float(d.get("full_boost_bar", 1.0)) > 0.0


# The look and the sizes the tractor is drawn from; the weights are not.
func _shape_of(d: Dictionary) -> String:
	var sizes: Array = [look.name, look.paint, look.paint_dark, look.trim, look.rim, look.disc,
			look.ring, look.number, look.driver_shirt, look.style_id]
	for key: String in ["protection", "wheelbase_m", "rear_axle_height_m", "rear_track_m",
			"front_track_m", "rear_tire_radius_m", "rear_tire_width_m", "rear_tire_tread",
			"front_tire_radius_m",
			"front_tire_width_m", "hitch_behind_rear_axle_m", "hitch_height_m",
			"wheelie_bar_behind_rear_axle_m", "wheelie_bar_tip_height_m"]:
		sizes.append(d.get(key))
	sizes.append_array([_rated_rad_s, _high_idle_rad_s])
	return var_to_str(sizes)


# Everything built goes, for a new build: fresh parts in its place.
func _take_down() -> void:
	_free_loose_parts()
	remove_child(_body)
	_body.queue_free()
	_body = Node3D.new()
	_cab_camera = null
	_hood_fall_rad = 0.0
	_hitch = Marker3D.new()
	_rear_left = Node3D.new()
	_rear_right = Node3D.new()
	_front_left_steer = Node3D.new()
	_front_right_steer = Node3D.new()
	_front_left = Node3D.new()
	_front_right = Node3D.new()
	_front_weights = Node3D.new()
	_rear_weights = Node3D.new()
	_smoke = CPUParticles3D.new()
	_shimmer = MeshInstance3D.new()
	_flame = Node3D.new()
	_cockpit = _body
	_dirt.clear()
	_dust.clear()
	_steering_wheel = Node3D.new()
	_rev_needle = Node3D.new()
	_boost_needle = Node3D.new()
	rev_red_ticks = 0


func _build_body(d: Dictionary) -> void:
	var wheelbase_m: float = d["wheelbase_m"]
	var axle_height_m: float = d["rear_axle_height_m"]
	var rear_track_m: float = d["rear_track_m"]
	var front_track_m: float = d["front_track_m"]
	_rear_radius_m = d["rear_tire_radius_m"]
	_front_radius_m = d["front_tire_radius_m"]
	_rear_rest_deflection_m = float(d.get("rear_tire_rest_deflection_m", 0.0))
	_front_rest_deflection_m = float(d.get("front_tire_rest_deflection_m", 0.0))
	_axle_height_m = axle_height_m
	_rest_axle_height_m = float(d.get("rear_axle_rest_height_m", axle_height_m))
	_wheelbase_m = wheelbase_m
	_squashed.clear()
	_rear_deflection_m = _rear_rest_deflection_m
	_front_deflection_m = _front_rest_deflection_m
	var rear_width_m: float = d["rear_tire_width_m"]
	_tread = String(d.get("rear_tire_tread", "cut"))
	if not _tread in TREADS:
		_tread = "cut"
	var front_width_m: float = d["front_tire_width_m"]

	# The model: without one, a tractor behind a roll bar is a pulling
	# tractor, drawn as one, and one with a cab a farm tractor.
	_style = TractorModels.style(look.style_id, d.get("protection", "cab"))
	# A pulling or a rebuilt tractor: on a pulling frame, its parts drawn.
	var pulling := TractorModels.on_pulling_frame(_style)
	_pulling_look = pulling
	_farm = _style["body"] == TractorModels.FARM
	_sport = _style["body"] == TractorModels.SPORT
	_pro_stock = _style.get("layout", "") == "pro_stock"
	_body_scale = clampf(wheelbase_m / BODY_WHEELBASE_M, 1.0, BODY_MOST_SCALE) \
			if pulling else 1.0
	# The hood grows with the tractor.
	_hood_scale = _body_scale
	_hood_top_m = HOOD_TOP_M * float(_style["hood_height"])
	_frame_past_hood_m = RACK_PAST_HOOD_M if _style.get("nose", "bumper") == "rack" \
			else FRAME_PAST_HOOD_M
	_box_ends.clear()
	_weight_box = _style.get("nose", "bumper") in ["box", "block", "wide_box"]
	_weight_block = _style.get("nose", "bumper") == "block"
	_cell_half_width_m = CELL_HALF_WIDTH_M
	if _style.get("fenders", "") == "molded":
		_cell_half_width_m = maxf(CELL_HALF_WIDTH_M, rear_track_m / 2.0 - rear_width_m / 2.0
				- MOLDED_FENDER_INSIDE_TIRE_M * rear_width_m / MOLDED_FENDER_TIRE_WIDTH_M
				- CELL_CLEAR_OF_FENDER_M)
	_bumper_depth_m = BOX_DEPTH_M if _weight_box else BUMPER_DEPTH_M
	_hood_reach_m = float(_style.get("hood_reach", HOOD_PAST_FRONT_AXLE_M))
	_hood_width = float(_style.get("hood_width", 1.0))
	_cab_roof_m = CAB_FLOOR_M + (CAB_ROOF_M - CAB_FLOOR_M) * float(_style["cab_height"])
	# On round tires (the low graphics level) the rear axle stands its rest
	# deflection higher; a snapshot sets it again (_show_squash).
	_body.position = TrackSpace.point(0.0, 0.0, _rest_axle_height_m + _rear_rest_deflection_m
			- _drawn_deflection_m(_rear_rest_deflection_m))
	add_child(_body)
	_cockpit = _body
	if _style.get("seat", "") == "low":
		_cockpit = Node3D.new()
		_cockpit.name = "LowCockpit"
		_cockpit.position = TrackSpace.point(PRO_COCKPIT_AHEAD_M if _pro_stock else 0.0, 0.0,
				-(PRO_SEAT_DROP_M if _pro_stock else LOW_SEAT_DROP_M))
		_body.add_child(_cockpit)
	_add_driveline(wheelbase_m, rear_track_m, front_track_m, axle_height_m)
	if _pro_stock:
		_add_pro_stock_front(wheelbase_m, rear_track_m - rear_width_m)
	else:
		_add_hood(wheelbase_m)
	if _sport:
		_add_sport_frame(wheelbase_m)
	elif pulling and not _pro_stock:
		_add_front_frame(wheelbase_m, axle_height_m)
	_add_cab(rear_track_m)
	_add_fenders(rear_track_m, rear_width_m, 12 if pulling else 7)
	_add_hitch_and_bar(d, axle_height_m, rear_track_m)

	_add_rear_wheel(_rear_left, rear_track_m / 2.0, rear_width_m, pulling)
	_add_rear_wheel(_rear_right, -rear_track_m / 2.0, rear_width_m, pulling)
	# The front axle sits at the front tires' radius above the ground.
	var front_axle := TrackSpace.point(wheelbase_m, 0.0, _front_radius_m - axle_height_m)
	for pair: Array in [[_front_left_steer, _front_left, 1.0],
			[_front_right_steer, _front_right, -1.0]]:
		var steer: Node3D = pair[0]
		steer.position = front_axle + TrackSpace.point(0.0, float(pair[2]) * front_track_m / 2.0,
				0.0)
		_body.add_child(steer)
		_add_front_wheel(steer, pair[1], front_width_m, float(pair[2]))

	# On the farm hood's front; on a pulling tractor, from its bumper; on a
	# Pro Stock, in the weight box's middle, hung on its sides.
	if _pro_stock:
		_front_weights.position = TrackSpace.point(wheelbase_m + _hood_reach_m
				+ PRO_BOX_LENGTH_M / 2.0, 0.0,
				PRO_BOX_BOTTOM_M + PRO_BOX_HEIGHT_M / 2.0 - axle_height_m)
	elif pulling:
		_front_weights.position = TrackSpace.point(wheelbase_m + _hood_reach_m
				+ _frame_past_hood_m + _bumper_depth_m / 2.0 + WEIGHTS_AHEAD_OF_BUMPER_M, 0.0,
				_front_radius_m - axle_height_m + FRAME_ABOVE_FRONT_AXLE_M)
	else:
		_front_weights.position = TrackSpace.point(wheelbase_m + _hood_reach_m + 0.05,
				0.0, _front_radius_m - axle_height_m + (FARM_WEIGHTS_UP_M if _farm else 0.35))
	_body.add_child(_front_weights)
	_body.add_child(_rear_weights)
	_add_smoke(wheelbase_m)
	for side: float in [-1.0, 1.0]:
		_add_dirt(side * rear_track_m / 2.0, axle_height_m)


# The rear axle housing and gearbox, the engine under the hood, the front
# axle beam.
func _add_driveline(wheelbase_m: float, rear_track_m: float, front_track_m: float,
		axle_height_m: float) -> void:
	var gearbox := Art.box(GEARBOX_SIZE_M, IRON, 0.5, 0.3)
	gearbox.name = "Gearbox"
	gearbox.position = TrackSpace.point(GEARBOX_AHEAD_M, 0.0, 0.0)
	_body.add_child(gearbox)
	var trumpets := Art.axle_cylinder(0.09, rear_track_m - 0.2, IRON, 12, 0.5, 0.3)
	_body.add_child(trumpets)
	if _farm:
		var front_m := wheelbase_m + FARM_ENGINE_PAST_AXLE_M
		var model := _fitted_model(FARM_ENGINE, front_m - FARM_ENGINE_BACK_M, ENGINE_WIDTH_M,
				FARM_ENGINE_HEIGHT_M)
		model.name = "FarmEngine"
		model.position = TrackSpace.point((front_m + FARM_ENGINE_BACK_M) / 2.0, 0.0,
				FARM_ENGINE_UP_M)
		_body.add_child(model)
	elif _sport:
		# On the frame, up to under the hood's sheet: open to see on the
		# older ones.
		var bottom_m := _sport_frame_top_m() - (SPORT_RAIL_M + SPORT_SUMP_BELOW_M) * _body_scale
		var top_m := _sport_frame_top_m() + SPORT_ENGINE_UP_SHARE \
				* (_hood_top_m * _hood_scale - _sport_frame_top_m())
		var length_m := SPORT_ENGINE_SHARE * (wheelbase_m + _hood_reach_m - HOOD_BACK_M)
		var model := _fitted_model(SPORT_PART % "engine", length_m,
				(SPORT_ENGINE_WIDTH_M if String(_style["hood"]) in SPORT_OPEN_HOODS
				else SPORT_CLOSED_ENGINE_WIDTH_M) * _body_scale, top_m - bottom_m)
		model.name = "SportEngine"
		model.position = TrackSpace.point(HOOD_BACK_M + SPORT_ENGINE_AHEAD_M + length_m / 2.0, 0.0,
				(top_m + bottom_m) / 2.0)
		_body.add_child(model)
	else:
		var engine := Art.box(Vector3(ENGINE_WIDTH_M, 0.55, wheelbase_m - 0.4), IRON, 0.5, 0.3)
		engine.name = "EngineBlock"
		engine.position = TrackSpace.point(0.5 + (wheelbase_m - 0.4) / 2.0, 0.0, 0.05)
		_body.add_child(engine)
	var front_z_m := _front_radius_m - axle_height_m
	var beam := Art.box(Vector3(front_track_m - 0.25, 0.14, 0.18), IRON, 0.5, 0.3)
	beam.position = TrackSpace.point(wheelbase_m, 0.0, front_z_m)
	_body.add_child(beam)
	var pivot := Art.box(Vector3(0.3, 0.3, 0.4), IRON)
	pivot.position = TrackSpace.point(wheelbase_m, 0.0, front_z_m + 0.2)
	_body.add_child(pivot)


# A Pro Stock's front, the models made in Blender: its bonnet from the
# dash out past the front axle, its top as high as the model has it; the
# frame under it, low, from just ahead of the rear tires to the nose; the
# weight box ahead of it ("Bumper"), low.
func _add_pro_stock_front(wheelbase_m: float, between_tires_m: float) -> void:
	var front_m := wheelbase_m + _hood_reach_m
	var bottom_m := PRO_BONNET_BOTTOM_M - _axle_height_m
	var top_m := float(_style["bonnet_top_m"]) - _axle_height_m
	var width_m := float(_style["bonnet_width_m"])
	# Sunk a little into the frame, so their faces do not lie in one plane.
	var bonnet_bottom_m := bottom_m - PRO_BONNET_SINK_M
	var bonnet := _fitted_model(MODEL_BONNET % _style["bonnet_model"],
			front_m - PRO_BONNET_BACK_M, width_m, top_m - bonnet_bottom_m)
	bonnet.name = "ModelBonnet"
	bonnet.position = TrackSpace.point((PRO_BONNET_BACK_M + front_m) / 2.0, 0.0,
			(top_m + bonnet_bottom_m) / 2.0)
	_body.add_child(bonnet)
	var frame_bottom_m := PRO_FRAME_BOTTOM_M - _axle_height_m
	_pro_frame_half_width_m = minf(width_m + PRO_FRAME_WIDER_M,
			between_tires_m - 2.0 * PRO_FRAME_CLEAR_OF_TIRES_M) / 2.0
	var frame := _fitted_model(PRO_FRAME, front_m - PRO_FRAME_BACK_M,
			2.0 * _pro_frame_half_width_m, bottom_m - frame_bottom_m)
	frame.name = "ProFrame"
	frame.position = TrackSpace.point((PRO_FRAME_BACK_M + front_m) / 2.0, 0.0,
			(bottom_m + frame_bottom_m) / 2.0)
	_body.add_child(frame)
	var wide: bool = _style["nose"] == "wide_box"
	var box := _fitted_model(WIDE_BOX if wide else WEIGHT_BLOCK, PRO_BOX_LENGTH_M,
			width_m + PRO_BOX_WIDER_M, PRO_BOX_HEIGHT_M)
	if wide:
		for side: float in [1.0, -1.0]:
			var end := _fitted_model(WIDE_BOX_END, PRO_BOX_LENGTH_M, WIDE_BOX_END_WIDTH_M,
					PRO_BOX_HEIGHT_M)
			end.name = "BoxEndLeft" if side > 0.0 else "BoxEndRight"
			end.scale.x = side
			box.add_child(end)
			_box_ends.append(end)
	box.name = "Bumper"
	box.position = TrackSpace.point(front_m + PRO_BOX_LENGTH_M / 2.0, 0.0,
			PRO_BOX_BOTTOM_M + PRO_BOX_HEIGHT_M / 2.0 - _axle_height_m)
	_body.add_child(box)
	# The housing behind the bonnet the steering column comes out of.
	var housing_top_m := top_m - PRO_HOUSING_BELOW_TOP_M
	var housing := Art.instance(Art.rounded_box(Vector3(PRO_HOUSING_WIDTH_M,
			housing_top_m - bottom_m, PRO_BONNET_BACK_M - PRO_HOUSING_BACK_M + 0.02), 0.09,
			Vector3.AXIS_Z), Art.stainless() if _style.get("firewall", "") == "stainless"
			else Art.metal_paint(look.paint))
	housing.name = "DashHousing"
	housing.position = TrackSpace.point((PRO_HOUSING_BACK_M + PRO_BONNET_BACK_M) / 2.0, 0.0,
			(housing_top_m + bottom_m) / 2.0)
	_body.add_child(housing)


# A Pro Stock's cage, the model made in Blender ("Cell"): its main hoop's
# feet where the cell's back hoop stands, out to the cell's width, tall
# over the helmet, its front hoop over the dash; black, chrome or the
# paint, as the model has it (_model_material(), slot "cage").
func _add_model_cage() -> void:
	var cage := _fitted_model(PRO_CAGE, PRO_CAGE_LENGTH_M,
			2.0 * (_cell_half_width_m + PRO_CAGE_TUBE_M), PRO_CAGE_HEIGHT_M)
	cage.name = "Cell"
	cage.position = TrackSpace.point(CELL_HOOPS_M[0] + PRO_CAGE_MIDDLE_AHEAD_M, 0.0,
			CAB_FLOOR_M + PRO_CAGE_HEIGHT_M / 2.0)
	_cockpit.add_child(cage)


# A tractor's hood over the engine, in the model's shape: a farm tractor's
# made in Blender; a rebuilt one's square (a
# box with a rounded top), round (an older hood, rounded all over and a
# little narrower at the front) or sloped (a modern one, falling to its
# nose, lamp strips in the grille); its stripe, louvres and number on each
# side, a grille with bars, and lamps.
func _add_hood(wheelbase_m: float) -> void:
	var front_m := wheelbase_m + _hood_reach_m
	var back_m := HOOD_BACK_M
	var length_m := front_m - back_m
	var top_m := _hood_top_m
	var shape: String = _style["hood"]
	# The hood's body: down to 0.25 m below the usual top, whatever its height.
	var depth_m := HOOD_DEPTH_M + (top_m - HOOD_TOP_M)
	var hood := Node3D.new()
	hood.name = "Hood"
	_body.add_child(hood)
	var fall_rad := 0.0
	if shape == "sloped" and not _farm:
		# Falling to the nose from the windscreen.
		fall_rad = atan2(0.18 * float(_style["hood_height"]), length_m)
	_hood_fall_rad = fall_rad
	hood.position = TrackSpace.point(back_m, 0.0, 0.0)
	hood.rotation.x = -fall_rad
	# Wider and taller on a bigger rebuilt tractor (sideways and up only).
	hood.scale = Vector3(_hood_scale * _hood_width, _hood_scale, 1.0)
	if _farm:
		# A model of its own for each shape, its fall and its lamps in it.
		_add_model_bonnet(hood, FARM_HOOD % shape, length_m, top_m, depth_m)
		return
	if _sport:
		# Down onto the frame's rails.
		_add_model_bonnet(hood, SPORT_HOOD % shape, length_m, top_m,
				top_m - _sport_frame_top_m() / _hood_scale)
		return
	var block_height_m := depth_m if shape != "round" else depth_m * 0.55
	var body_m := length_m
	var block := Art.box(Vector3(HOOD_WIDTH_M, block_height_m, body_m), look.paint, 0.35)
	block.material_override = Art.metal_paint(look.paint)
	# Its bottom where the usual hood's is, over the engine.
	block.position = TrackSpace.point(body_m / 2.0, 0.0,
			HOOD_TOP_M - HOOD_DEPTH_M + block_height_m / 2.0)
	hood.add_child(block)
	var top := Art.instance(Art.cylinder_mesh(HOOD_WIDTH_M / 2.0, HOOD_WIDTH_M / 2.0, body_m, 18),
			Art.metal_paint(look.paint))
	top.rotation.x = PI / 2.0
	# Square: a gently rounded top; round: a full half round down the sides.
	top.scale = Vector3(1.0, 1.0, HOOD_TOP_ROUND if shape != "round" else 1.25)
	top.position = TrackSpace.point(body_m / 2.0, 0.0,
			top_m - (0.0 if shape != "round" else HOOD_WIDTH_M * 0.62))
	hood.add_child(top)
	for side: float in [-1.0, 1.0]:
		var stripe := Art.box(Vector3(0.02, 0.06, length_m * 0.8), look.trim)
		stripe.position = TrackSpace.point(length_m * 0.55, side * (HOOD_WIDTH_M / 2.0 + 0.005),
				top_m - 0.12)
		hood.add_child(stripe)
		for i in 6:
			var louvre := Art.box(Vector3(0.02, 0.03, 0.18), look.paint_dark)
			louvre.position = TrackSpace.point(length_m - 0.35, side * (HOOD_WIDTH_M / 2.0 + 0.005),
					top_m - 0.22 - i * 0.05)
			hood.add_child(louvre)
	# The grille, its bars (chrome on a model that has them) and the lamps.
	var grille_top_m := top_m - 0.05
	var grille_height_m := depth_m * 1.1
	var grille := Art.box(Vector3(HOOD_WIDTH_M - 0.06, grille_height_m, 0.04), FRAME, 0.6)
	grille.position = TrackSpace.point(length_m + 0.01, 0.0, grille_top_m - grille_height_m / 2.0)
	hood.add_child(grille)
	var bars := int(grille_height_m / 0.1)
	var modern := shape == "sloped"
	var bar_colour := CHROME if _style["chrome"] or not modern else IRON
	for i in bars:
		var bar := Art.box(Vector3(HOOD_WIDTH_M - 0.1, 0.025, 0.03), bar_colour, 0.25, 0.8)
		if bar_colour == CHROME:
			bar.material_override = Art.chrome()
		bar.position = TrackSpace.point(length_m + 0.03, 0.0, grille_top_m - 0.03 - i * 0.1)
		hood.add_child(bar)
	if _style["grille_lamps"] and shape == "sloped":
		# Lamp strips across the nose, a modern tractor's.
		for side: float in [-1.0, 1.0]:
			var strip := Art.instance(_box_mesh(Vector3(0.2, 0.04, 0.02)), _lamp(LAMP, 1.5))
			strip.position = TrackSpace.point(length_m + 0.05, side * 0.16, top_m - 0.12)
			hood.add_child(strip)
	else:
		for side: float in [-1.0, 1.0]:
			var lamp := Art.axle_cylinder(0.07, 0.05, LAMP, 12, 0.1)
			lamp.rotation = Vector3(PI / 2.0, 0.0, 0.0)
			var at_m := 0.22 if shape != "round" else 0.27
			lamp.position = TrackSpace.point(length_m + 0.04, side * at_m, top_m - 0.02)
			hood.add_child(lamp)
	if shape == "round":
		# An older tractor's: a round badge on the nose.
		var badge := Art.axle_cylinder(0.06, 0.02, look.trim, 16, 0.3)
		badge.rotation = Vector3(PI / 2.0, 0.0, 0.0)
		badge.position = TrackSpace.point(length_m + 0.04, 0.0, top_m - 0.18)
		hood.add_child(badge)


# A hood made in Blender (`path`), fitted to the
# hood's box: from the hood's back to its nose, from the usual hood's
# bottom up to its top, as wide as the hood (the hood node widens it on a
# bigger tractor). The model's material slots get the tractor's: its
# paint, the dark grille, chrome and the lamps. No race number on
# its sides, as on no tractor.
func _add_model_bonnet(hood: Node3D, path: String, length_m: float, top_m: float,
		depth_m: float) -> void:
	var model := _fitted_model(path, length_m, HOOD_WIDTH_M, depth_m)
	model.name = "ModelBonnet"
	model.position = TrackSpace.point(length_m / 2.0, 0.0, top_m - depth_m / 2.0)
	hood.add_child(model)


# A model made in Blender (tools/models), fitted to a box `along_m` long,
# `across_m` wide and `up_m` high and centred on its holder's origin; its
# material slots given the tractor's (_model_material()). The model is x
# forward, y up, z across (glTF's axes): turned a quarter to run along the
# track (TrackSpace's x is Godot's -z). Empty if the model has no size.
func _fitted_model(path: String, along_m: float, across_m: float, up_m: float) -> Node3D:
	return Art.fitted_model(path, Vector3(along_m, across_m, up_m), _model_material)


# The tractor's material for a model's slot, by the slot's name.
func _model_material(slot: String) -> Material:
	match slot:
		"grille":
			return Art.material(FRAME, 0.6)
		"chrome":
			return Art.chrome()
		"lamp":
			return _lamp(LAMP, 1.5)
		"trim":
			return Art.metal_paint(look.trim)
		"rim":
			return Art.paint(look.rim, 0.35)
		"iron":
			return Art.material(IRON, 0.5, 0.3)
		"amber":
			return _lamp(BEACON, 0.6)
		"glass":
			return _glass()
		"rubber":
			return Art.material(TIRE, 0.9)
		"frame":
			return Art.material(FRAME, 0.5, 0.3)
		"gloss":
			return Art.paint(PULLER_DARK, 0.25)
		"stack":
			return Art.material(STACK_METAL, STACK_ROUGHNESS, 1.0)
		"box":
			match String(_style.get("box_finish", "black")):
				"stainless":
					return Art.stainless()
				"paint":
					return Art.metal_paint(look.paint)
			return Art.paint(PULLER_DARK, 0.35)
		"tail_lamp":
			return _lamp(TAIL_LAMP, 1.2)
		"shield":
			return Art.metal_paint(look.paint) if _style.get("shield", "black") == "paint" \
					else Art.material(FRAME, 0.45, 0.3)
		"aluminium":
			return Art.aluminium()
		"stainless":
			return Art.stainless()
		"engine":
			return Art.material(ENGINE_METAL, 0.45, 0.6)
		"rail":
			match String(_style.get("rail", "black")):
				"grey":
					return Art.material(RAIL_GREY, 0.45, 0.4)
				"paint":
					return Art.metal_paint(look.paint)
				"trim":
					return Art.metal_paint(look.trim)
			return Art.material(PULLER_DARK, 0.5, 0.3)
		"cage":
			match String(_style.get("cell", "black")):
				"chrome":
					return Art.chrome()
				"paint":
					return Art.metal_paint(look.paint)
			return Art.material(FRAME, 0.4, 0.4)
	return Art.metal_paint(look.paint)


# The hood's top [m, above the rear axle], `x_m` ahead of the rear axle:
# lower towards the nose on a sloped hood.
func _hood_top_at(x_m: float) -> float:
	return _hood_top_m * _hood_scale - tan(_hood_fall_rad) * maxf(x_m - HOOD_BACK_M, 0.0)


# The top of a Sport tractor's frame rails, above the rear axle [m].
func _sport_frame_top_m() -> float:
	return _front_radius_m - _axle_height_m + FRAME_ABOVE_FRONT_AXLE_M \
			+ SPORT_RAIL_M * _body_scale / 2.0


# A Sport tractor's frame, made in Blender (tools/models/sport_parts.py): two
# rails from the gearbox out under the hood, and the heavy bumper across
# their end, in the paint.
func _add_sport_frame(wheelbase_m: float) -> void:
	var to_m := wheelbase_m + _hood_reach_m + _frame_past_hood_m
	var middle_z_m := _sport_frame_top_m() - SPORT_RAIL_M * _body_scale / 2.0
	var frame := _fitted_model(SPORT_PART % "frame", to_m - SPORT_FRAME_BACK_M,
			2.0 * _sport_frame_half_width_m(), SPORT_RAIL_M * _body_scale)
	frame.name = "SportFrame"
	frame.position = TrackSpace.point((SPORT_FRAME_BACK_M + to_m) / 2.0, 0.0, middle_z_m)
	_body.add_child(frame)
	var bumper := _fitted_model(SPORT_PART % "bumper", BUMPER_DEPTH_M,
			SPORT_BUMPER_M.x * _body_scale, SPORT_BUMPER_M.y * _body_scale)
	bumper.name = "Bumper"
	bumper.position = TrackSpace.point(to_m, 0.0, middle_z_m)
	_body.add_child(bumper)


# Half a Sport tractor's frame's width over its rails [m]: the side weights
# bolt to them.
func _sport_frame_half_width_m() -> float:
	return ENGINE_WIDTH_M * _body_scale / 2.0


# The black frame of a pulling tractor out to its front weights: two rails
# under the bonnet and a bumper ahead of the nose.
func _add_front_frame(wheelbase_m: float, axle_height_m: float) -> void:
	var from_m := wheelbase_m - 0.6
	var to_m := wheelbase_m + _hood_reach_m + _frame_past_hood_m
	var z_m := _front_radius_m - axle_height_m + FRAME_ABOVE_FRONT_AXLE_M
	var rail_size := Vector3(FRAME_RAIL_M.x * _body_scale, FRAME_RAIL_M.y * _body_scale,
			to_m - from_m)
	var rails_apart_m := FRAME_RAILS_APART_M * _body_scale
	var rail_z_m := z_m
	if _weight_block:
		# A Pro Stock's frame: deep rails along the bonnet's sides from the
		# gearbox to the weight block, the bonnet sitting on them, so the
		# bonnet, the frame and the block are one.
		from_m = FRAME_FROM_GEARBOX_M
		var bottom_m := z_m - rail_size.y / 2.0
		var top_m := (HOOD_TOP_M - HOOD_DEPTH_M) * _hood_scale
		rail_size = Vector3(rail_size.x, top_m - bottom_m, to_m - from_m)
		rail_z_m = (top_m + bottom_m) / 2.0
		rails_apart_m = HOOD_WIDTH_M * _hood_scale * _hood_width - rail_size.x
	for side: float in [-1.0, 1.0]:
		var rail := Art.instance(Art.rounded_box(rail_size, 0.03, Vector3.AXIS_Z),
				Art.material(PULLER_DARK, 0.5, 0.3))
		rail.name = "FrameRailLeft" if side > 0.0 else "FrameRailRight"
		rail.position = TrackSpace.point((from_m + to_m) / 2.0, side * rails_apart_m / 2.0,
				rail_z_m)
		_body.add_child(rail)
	var bumper: Node3D
	if _weight_box:
		# A big weight box in the trim, its front a grid of slots, sitting
		# on the frame's end.
		# A Pro Stock's weight block ("block"): the Blender model (a box in
		# the body's paint, a stainless front plate with its handle) fitted
		# to the box's size, no lamp (as on the owner's photos); its weights
		# hang on its sides (_show_weights()).
		var block := _weight_block
		var size := Vector3(NOSE_WIDTH_M * _body_scale + BOX_WIDER_M,
				BOX_HEIGHT_M * _body_scale, BOX_DEPTH_M)
		if block:
			bumper = _fitted_model(WEIGHT_BLOCK, BOX_DEPTH_M, size.x, size.y)
		else:
			bumper = Art.instance(Art.rounded_box(size, 0.04, Vector3.AXIS_Z),
					Art.metal_paint(look.trim))
		bumper.position = TrackSpace.point(to_m, 0.0, z_m + BOX_HEIGHT_M * _body_scale * BOX_RISE)
		for row in (0 if block else 2):
			var slot := Art.box(Vector3(NOSE_WIDTH_M * _body_scale * 0.7, 0.04, 0.02),
					PULLER_DARK, 0.6)
			slot.position = TrackSpace.point(to_m + BOX_DEPTH_M / 2.0 + 0.005, 0.0,
					z_m + BOX_HEIGHT_M * _body_scale * (0.42 - 0.22 * row))
			_body.add_child(slot)
	else:
		bumper = Art.instance(Art.rounded_box(Vector3(NOSE_WIDTH_M * _body_scale + 0.1,
				0.18 * _body_scale, BUMPER_DEPTH_M), 0.05,
				Vector3.AXIS_Z), Art.material(PULLER_DARK, 0.5, 0.3))
		bumper.position = TrackSpace.point(to_m, 0.0, z_m)
	bumper.name = "Bumper"
	_body.add_child(bumper)


# The floor, the seat, the steering wheel and the driver, in a cab frame
# (four posts, a roof and a screen) or, for a pulling tractor, open behind
# a roll bar.
func _add_cab(rear_track_m: float) -> void:
	var half_width_m := rear_track_m / 2.0 - 0.35
	_cab_half_width_m = half_width_m
	var floor := Art.box(Vector3(2.0 * half_width_m, 0.06, 2.0 * CAB_HALF_DEPTH_M), IRON)
	floor.position = TrackSpace.point(0.15, 0.0, 0.35)
	_cockpit.add_child(floor)
	var cab: String = _style["cab"]
	match cab:
		"cab":
			_add_cab_frame(half_width_m)
		"canopy", "open":
			_add_frame_posts(half_width_m, cab == "canopy")
		"cage", "roll_bar":
			_add_sport_cage(cab == "roll_bar")
		"cell":
			if _pro_stock:
				_add_model_cage()
			else:
				_add_cell()
		_:
			push_error("no cab, cage or roll bar called %s" % cab)
			_add_sport_cage(true)
	# A pulling tractor's high-backed seat, but in a closed cab.
	_add_seat_and_driver(cab != "cab" and (_pulling_look or cab == "roll_bar"))


# A farm tractor's safety frame: two square posts behind the seat joined
# at the top, in black; with a canopy, a flat roof over the seat in the
# trim.
func _add_frame_posts(half_width_m: float, canopy: bool) -> void:
	var x_m := -0.42
	var height_m := _cab_roof_m - CAB_FLOOR_M
	for side: float in [-1.0, 1.0]:
		var post := Art.box(Vector3(0.08, height_m, 0.08), FRAME, 0.4)
		post.position = TrackSpace.point(x_m, side * (half_width_m - 0.05),
				CAB_FLOOR_M + height_m / 2.0)
		_cockpit.add_child(post)
	var beam := Art.box(Vector3(2.0 * half_width_m, 0.08, 0.08), FRAME, 0.4)
	beam.position = TrackSpace.point(x_m, 0.0, _cab_roof_m)
	_cockpit.add_child(beam)
	if canopy:
		var roof := Art.instance(Art.rounded_box(Vector3(2.0 * half_width_m + 0.1, 0.06, 1.2), 0.03,
				Vector3.AXIS_Z), Art.metal_paint(look.trim))
		roof.name = "CabRoof"
		roof.position = TrackSpace.point(x_m + 0.5, 0.0, _cab_roof_m + 0.05)
		_cockpit.add_child(roof)
		_add_roof_extras(x_m + 0.5, half_width_m, _cab_roof_m + 0.08)


# A Supersport driver's roll cage, as the class's real ones are: a narrow
# cell round the seat, three hoops one behind the other, each two posts up
# from the floor and an arch over the helmet, joined front to back by bars
# over the top and up the sides like a ladder; in black, chrome or the
# paint, as the model has it.
func _add_cell() -> void:
	var half_width_m := _cell_half_width_m
	var top_m := CAB_FLOOR_M + (CELL_TOP_M - CAB_FLOOR_M) * float(_style["cab_height"])
	var spring_m := top_m - half_width_m
	var finish: String = _style.get("cell", "black")
	var tube := Art.chrome() if finish == "chrome" \
			else (Art.metal_paint(look.paint) if finish == "paint" else Art.material(FRAME, 0.4, 0.4))
	var cell := Node3D.new()
	cell.name = "Cell"
	_cockpit.add_child(cell)
	# Each hoop's points, from one foot over the arch to the other.
	var hoops: Array[PackedVector3Array] = []
	for x_m: float in CELL_HOOPS_M:
		var points := PackedVector3Array()
		points.append(Vector3(x_m, half_width_m, CAB_FLOOR_M))
		for i in CELL_ARCH_SEGMENTS + 1:
			var angle := PI * float(i) / CELL_ARCH_SEGMENTS
			points.append(Vector3(x_m, half_width_m * cos(angle),
					spring_m + half_width_m * sin(angle)))
		points.append(Vector3(x_m, -half_width_m, CAB_FLOOR_M))
		hoops.append(points)
		for i in points.size() - 1:
			_add_tube(cell, points[i], points[i + 1], ROLL_BAR_TUBE_M, tube)
	# Front to back: over the top and the arch's shoulders, and the ladder
	# rungs up each side.
	var quarter := floori(CELL_ARCH_SEGMENTS / 4.0)
	var joins: Array[int] = [1 + 2 * quarter, 1 + quarter, 1 + 3 * quarter, 1,
			1 + CELL_ARCH_SEGMENTS]
	for h in hoops.size() - 1:
		for k: int in joins:
			_add_tube(cell, hoops[h][k], hoops[h + 1][k], ROLL_BAR_TUBE_M * 0.8, tube)
		for side: float in [-1.0, 1.0]:
			for share: float in CELL_RUNGS:
				var z_m := CAB_FLOOR_M + (spring_m - CAB_FLOOR_M) * share
				_add_tube(cell, Vector3(CELL_HOOPS_M[h], side * half_width_m, z_m),
						Vector3(CELL_HOOPS_M[h + 1], side * half_width_m, z_m),
						ROLL_BAR_TUBE_M * 0.8, tube)


# A tube from `from` to `to` (the tractor's x along, y left, z up) [m].
func _add_tube(parent: Node3D, from: Vector3, to: Vector3, radius_m: float,
		material: Material) -> void:
	var a := TrackSpace.point(from.x, from.y, from.z)
	var b := TrackSpace.point(to.x, to.y, to.z)
	var length_m := a.distance_to(b)
	if length_m <= 0.0:
		return
	var tube := Art.instance(Art.cylinder_mesh(radius_m, radius_m, length_m, 8), material)
	tube.position = (a + b) / 2.0
	tube.basis = Basis(Quaternion(Vector3.UP, (b - a) / length_m))
	parent.add_child(tube)


# A Sport driver's roll cage or roll bar, made in Blender (tools/models/
# sport_parts.py), from the floor up, its tubes in the style's finish.
func _add_sport_cage(bar: bool) -> void:
	var top_m := CAB_FLOOR_M + ((SPORT_ROLL_BAR_TOP_M if bar else CAB_ROOF_M) - CAB_FLOOR_M) \
			* float(_style["cab_height"])
	var size := SPORT_ROLL_BAR_M if bar else SPORT_CAGE_M
	var model := _fitted_model(SPORT_PART % ("roll_bar" if bar else "cage"), size.x, size.y,
			top_m - CAB_FLOOR_M)
	model.name = "RollBar" if bar else "SportCage"
	# The roll bar's posts stand at its front, its braces behind them.
	var middle_m := -(ROLL_BAR_BEHIND_M + size.x / 2.0) if bar else 0.0
	model.position = TrackSpace.point(middle_m, 0.0, (top_m + CAB_FLOOR_M) / 2.0)
	_cockpit.add_child(model)


# The roof over a cab or a cage: flat or rounded, as the model has it, in
# the trim, a little wider than the posts.
func _add_roof(half_width_m: float, middle_m: float) -> void:
	var size := Vector3(2.0 * (half_width_m + CAB_ROOF_OVERHANG_M), CAB_ROOF_THICK_M,
			2.0 * (CAB_HALF_DEPTH_M + CAB_ROOF_OVERHANG_M))
	var rounded: bool = _style["roof"] == "rounded"
	var roof := Art.instance(Art.rounded_box(size, 0.05 if not rounded else 0.1,
			Vector3.AXIS_Z), Art.metal_paint(look.trim))
	roof.name = "CabRoof"
	roof.position = TrackSpace.point(middle_m, 0.0, _cab_roof_m + CAB_ROOF_THICK_M / 2.0)
	_cockpit.add_child(roof)
	if rounded:
		# A domed top over the flat one.
		var dome := Art.instance(Art.rounded_box(Vector3(size.x - 0.12, 0.1, size.z - 0.16), 0.05,
				Vector3.AXIS_Z), Art.metal_paint(look.trim))
		dome.position = TrackSpace.point(middle_m, 0.0, _cab_roof_m + CAB_ROOF_THICK_M + 0.03)
		_cockpit.add_child(dome)
	_add_roof_extras(middle_m, half_width_m, _cab_roof_m + CAB_ROOF_THICK_M
			+ (0.08 if rounded else 0.0))


# On a roof whose middle is `middle_m` along and whose top is `top_m` up:
# the amber beacon and the work lamps at its front, as the model has them.
func _add_roof_extras(middle_m: float, half_width_m: float, top_m: float) -> void:
	if _style["beacon"]:
		var beacon := Art.cylinder(BEACON_RADIUS_M, 0.1, BEACON, 12, 0.3)
		beacon.name = "Beacon"
		beacon.material_override = _lamp(BEACON, 1.2)
		beacon.position = TrackSpace.point(middle_m - CAB_HALF_DEPTH_M + 0.15,
				half_width_m - 0.12, top_m + 0.05)
		_cockpit.add_child(beacon)
	if _style["roof_lamps"]:
		for side: float in [-1.0, 1.0]:
			var lamp := Art.instance(_box_mesh(WORK_LAMP_M), _lamp(LAMP, 1.0))
			lamp.position = TrackSpace.point(middle_m + CAB_HALF_DEPTH_M + CAB_ROOF_OVERHANG_M,
					side * (half_width_m - 0.12), top_m - CAB_ROOF_THICK_M / 2.0)
			_cockpit.add_child(lamp)


# A closed farm cab, made in Blender (tools/models/farm_parts.py): posts and
# doors, glass all round, mirrors, a roof in the look's trim, flat or
# rounded as the model has it; the beacon and the work lamps on the roof.
func _add_cab_frame(half_width_m: float) -> void:
	var middle_m := 0.15
	var height_m := _cab_roof_m - CAB_FLOOR_M
	var rounded: bool = _style["roof"] == "rounded"
	var cab := _fitted_model(FARM_CAB % ("round" if rounded else "flat"), 2.0 * CAB_HALF_DEPTH_M,
			2.0 * half_width_m, height_m)
	cab.name = "FarmCab"
	cab.position = TrackSpace.point(middle_m, 0.0, CAB_FLOOR_M + height_m / 2.0)
	for pane: Node in cab.find_children("CabGlass*", "GeometryInstance3D", true, false):
		(pane as GeometryInstance3D).cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_cockpit.add_child(cab)
	_add_roof_extras(middle_m, half_width_m, _cab_roof_m
			+ CAB_ROOF_THICK_M * height_m / (CAB_ROOF_M - CAB_FLOOR_M) + (CAB_CROWN_M if rounded else 0.0))


# Clear glass that casts no shadow of its own.
static func _glass() -> StandardMaterial3D:
	var glass := StandardMaterial3D.new()
	glass.albedo_color = GLASS
	glass.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	glass.roughness = 0.05
	return glass


# A lamp that glows in its colour.
static func _lamp(colour: Color, energy: float) -> StandardMaterial3D:
	var lit := StandardMaterial3D.new()
	lit.albedo_color = colour
	lit.emission_enabled = true
	lit.emission = colour
	lit.emission_energy_multiplier = energy
	return lit


func _add_seat_and_driver(racing: bool) -> void:
	# A Pro Stock's driver drawn bigger, about his feet; the seat under him.
	var grow := PRO_DRIVER_SCALE if _pro_stock else 1.0
	var seat_z_m := DRIVER_FEET_AT.z + (0.62 - DRIVER_FEET_AT.z) * grow
	var seat := Art.box(Vector3(0.45, 0.1, 0.45), FRAME, 0.7)
	seat.position = TrackSpace.point(-0.05, 0.0, seat_z_m)
	_cockpit.add_child(seat)
	# A pulling tractor's seat: a high back with side wings.
	var back_m := RACING_SEAT_BACK_M if racing else 0.45
	var back := Art.instance(Art.rounded_box(Vector3(0.45, back_m, 0.08), 0.06 if racing else 0.0,
			Vector3.AXIS_Z), Art.material(FRAME, 0.7))
	back.position = TrackSpace.point(-0.27, 0.0, seat_z_m + back_m / 2.0)
	_cockpit.add_child(back)
	if racing:
		for side: float in [-1.0, 1.0]:
			var wing := Art.box(Vector3(0.06, back_m * 0.6, 0.18), FRAME, 0.7)
			wing.position = TrackSpace.point(-0.21, side * 0.22, seat_z_m + back_m * 0.4)
			_cockpit.add_child(wing)
	_add_dashboard()
	_add_steering_wheel()
	# The driver in blue overalls, seated: People face +z, the tractor -z
	# (TrackSpace's x); their hips 0.42 m behind their feet, on the seat.
	var driver := People.one(true, look.driver_shirt)
	driver.name = "Driver"
	driver.rotation.y = PI
	driver.position = TrackSpace.point(DRIVER_FEET_AT.x, DRIVER_FEET_AT.y, DRIVER_FEET_AT.z)
	driver.scale = Vector3.ONE * grow
	_cockpit.add_child(driver)
	if _pulling_look:
		# A puller on a pulling frame wears a helmet, as the rules ask.
		driver.add_child(People.helmet(look.trim))


# The steering wheel on its column, tilted back towards the driver: a rim,
# three spokes and a hub, turned with the front wheels (show_snapshot).
func _add_steering_wheel() -> void:
	var mount := Node3D.new()
	var at := PRO_WHEEL_AT if _pro_stock else WHEEL_AT
	mount.position = TrackSpace.point(at.x, at.y, at.z)
	mount.rotation.x = PRO_WHEEL_TILT_RAD if _pro_stock else WHEEL_TILT_RAD
	_cockpit.add_child(mount)
	var column_m := 0.5
	if _pro_stock:
		# Straight along the wheel's axis into the housing's face.
		var face_m := PRO_HOUSING_BACK_M - PRO_COCKPIT_AHEAD_M
		column_m = (face_m - at.x) / sin(PRO_WHEEL_TILT_RAD) + 0.05
	var column := Art.cylinder(0.03, column_m, FRAME, 8)
	column.name = "SteeringColumn"
	column.position = Vector3(0.0, -(column_m / 2.0 + 0.02), 0.0)
	mount.add_child(column)
	mount.add_child(_steering_wheel)
	var rim := Art.instance(_torus(WHEEL_RADIUS_M, 0.02), Art.material(FRAME, 0.45))
	_steering_wheel.add_child(rim)
	var hub := Art.cylinder(0.045, 0.04, FRAME, 12, 0.4)
	_steering_wheel.add_child(hub)
	# A T: two spokes across and one down towards the driver.
	for angle: float in [0.0, PI / 2.0, -PI / 2.0]:
		var spoke := Art.box(Vector3(0.025, 0.012, WHEEL_RADIUS_M), IRON, 0.4, 0.5)
		spoke.position = Vector3(sin(angle), 0.0, cos(angle)) * WHEEL_RADIUS_M / 2.0
		spoke.rotation.y = angle
		_steering_wheel.add_child(spoke)


# The dashboard: a panel leaning back towards the driver, its rev counter
# and boost gauge with needles (show_snapshot), a warning lamp each side.
func _add_dashboard() -> void:
	var panel := Node3D.new()
	panel.name = "Dashboard"
	panel.position = TrackSpace.point(DASH_AT.x, DASH_AT.y, DASH_AT.z)
	panel.rotation.x = -DASH_TILT_RAD
	if _pro_stock:
		# On the housing's face, just above the wheel, nearly upright.
		panel.position = TrackSpace.point(PRO_HOUSING_BACK_M - PRO_COCKPIT_AHEAD_M
				- DASH_SIZE.z / 2.0, 0.0, PRO_DASH_UP_M)
		panel.rotation.x = -PRO_DASH_TILT_RAD
	_cockpit.add_child(panel)
	if _farm or _sport:
		# A farm tractor's stands on a column up from the floor.
		var foot_m := DASH_AT.z - CAB_FLOOR_M
		var column := Art.box(Vector3(DASH_COLUMN_M.x, foot_m, DASH_COLUMN_M.y), FRAME, 0.6)
		column.name = "DashColumn"
		column.position = TrackSpace.point(DASH_AT.x + DASH_COLUMN_M.y / 2.0, 0.0,
				CAB_FLOOR_M + foot_m / 2.0)
		_cockpit.add_child(column)
	var board := Art.box(DASH_SIZE, FRAME, 0.7)
	panel.add_child(board)
	var cowl := Art.box(Vector3(DASH_SIZE.x, 0.03, 0.12), FRAME, 0.7)
	cowl.position = Vector3(0.0, DASH_SIZE.y / 2.0, -0.03)
	panel.add_child(cowl)
	# Red on the rev counter from the governor's limit up; the boost gauge
	# has none.
	var red_from := _high_idle_rad_s / (_rated_rad_s * REV_COUNTER_HEADROOM)
	for gauge: Array in [[-0.1, _rev_needle, red_from], [0.1, _boost_needle, 2.0]]:
		var x_m: float = gauge[0]
		var red_share: float = gauge[2]
		var bezel := Art.cylinder(GAUGE_RADIUS_M + 0.012, 0.012, CHROME, 24)
		bezel.material_override = Art.chrome()
		bezel.rotation.x = PI / 2.0
		bezel.position = Vector3(x_m, 0.0, DASH_SIZE.z / 2.0)
		panel.add_child(bezel)
		# The dials lit from behind, so they read in the cab's shade.
		var face := Art.cylinder(GAUGE_RADIUS_M, 0.014, DIAL, 24, 0.6)
		face.name = "RevDial" if x_m < 0.0 else "BoostDial"
		face.material_override = _backlit(DIAL)
		face.rotation.x = PI / 2.0
		face.position = Vector3(x_m, 0.0, DASH_SIZE.z / 2.0 + 0.002)
		panel.add_child(face)
		# Ticks round the dial, red from `red_share` of its sweep up.
		for t in DIAL_TICKS:
			var share := t / float(DIAL_TICKS - 1)
			var a := NEEDLE_SWEEP_RAD * (share - 0.5)
			var colour := NEEDLE if share >= red_share - 1e-6 else FRAME
			if colour == NEEDLE and gauge[1] == _rev_needle:
				rev_red_ticks += 1
			var tick := Art.box(Vector3(0.006, 0.016, 0.004), colour)
			tick.material_override = _backlit(colour)
			tick.position = Vector3(x_m + sin(a) * GAUGE_RADIUS_M * 0.8,
					cos(a) * GAUGE_RADIUS_M * 0.8, DASH_SIZE.z / 2.0 + 0.011)
			tick.rotation.z = -a
			panel.add_child(tick)
		var needle: Node3D = gauge[1]
		needle.position = Vector3(x_m, 0.0, DASH_SIZE.z / 2.0 + 0.014)
		panel.add_child(needle)
		var pointer := Art.box(Vector3(0.008, GAUGE_RADIUS_M * 0.85, 0.004), NEEDLE, 0.5)
		pointer.material_override = _backlit(NEEDLE)
		pointer.position = Vector3(0.0, GAUGE_RADIUS_M * 0.4, 0.0)
		needle.add_child(pointer)
		needle.rotation.z = NEEDLE_SWEEP_RAD / 2.0
	for x_m: float in [-0.21, 0.21]:
		var lamp := Art.cylinder(0.014, 0.01, Color(0.95, 0.6, 0.1), 10, 0.3)
		lamp.rotation.x = PI / 2.0
		lamp.position = Vector3(x_m, 0.05, DASH_SIZE.z / 2.0 + 0.003)
		panel.add_child(lamp)


# A colour that shows as it is, unshaded: a backlit dial.
static func _backlit(colour: Color) -> StandardMaterial3D:
	var lit := StandardMaterial3D.new()
	lit.albedo_color = colour
	lit.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	return lit


# How steeply a flat fender's end slope falls from its top's end `end_m`
# ahead of the axle (`end`: 1 the front, -1 the back), on a top `flat_m`
# over the axle [rad]: FLAT_FENDER_SLOPE_RAD, or no steeper than the tire
# falls away under it there (its tangent), so that the slope only moves
# away from the tire and never cuts into it.
func _flat_slope_rad(flat_m: float, end_m: float, end: float) -> float:
	var clear_m := flat_m - FLAT_FENDER_THICKNESS_M / 2.0
	return minf(FLAT_FENDER_SLOPE_RAD, atan2(maxf(end * end_m, 0.0), clear_m))


# Fenders over the rear wheels, as the model has them: round (an arc of
# panels from the cab to the front of the wheel), wide (that arc past the
# tire's sides, with a lamp at its front), short (a small arc over the
# tire's top, barely wider than it, as on a pulling tractor) or flat (a
# modern tractor's: a flat top over the wheel and a short slope down at
# each end).
func _add_fenders(rear_track_m: float, rear_width_m: float, panels: int) -> void:
	var kind: String = _style["fenders"]
	if kind == "molded":
		_add_molded_fenders(rear_track_m, rear_width_m)
		_add_rear_shield(rear_track_m, rear_width_m)
		return
	if _farm or kind == "low":
		_add_model_fenders(rear_track_m, rear_width_m)
		return
	var short := kind == "short"
	var radius_m := _rear_radius_m + (SHORT_FENDER_GAP_M if short else 0.12)
	var width_m := rear_width_m + (FENDER_WIDER_M if kind == "round" or kind == "flat"
			else WIDE_FENDER_WIDER_M if kind == "wide" else SHORT_FENDER_WIDER_M)
	var from_rad := SHORT_FENDER_FROM_RAD if short else ARC_FENDER_FROM_RAD
	var to_rad := SHORT_FENDER_TO_RAD if short else ARC_FENDER_TO_RAD
	# As many panels for the arc's length: as close together on a short one.
	if short:
		panels = maxi(3, roundi(panels * (to_rad - from_rad)
				/ (ARC_FENDER_TO_RAD - ARC_FENDER_FROM_RAD)))
	for side: float in [-1.0, 1.0]:
		var y_m := side * (rear_track_m / 2.0 + (0.0 if kind != "wide" else 0.04))
		if kind == "flat":
			# Close over the tire, and from behind the axle to a third of the
			# way ahead of it, as a modern fender is: from the seat it lies
			# over the wheel, not up by the dashboard.
			var flat_m := _rear_radius_m + FLAT_FENDER_GAP_M
			var top_m := flat_m * FLAT_FENDER_LENGTH
			var middle_m := flat_m * FLAT_FENDER_MIDDLE
			var top := Art.box(Vector3(width_m, FLAT_FENDER_THICKNESS_M, top_m), look.paint, 0.35)
			top.material_override = Art.metal_paint(look.paint)
			top.position = TrackSpace.point(middle_m, y_m, flat_m)
			_body.add_child(top)
			var slope_m := flat_m * FLAT_FENDER_SLOPE
			for end: float in [-1.0, 1.0]:
				var fall_rad := _flat_slope_rad(flat_m, middle_m + end * top_m / 2.0, end)
				var slope := Art.box(Vector3(width_m, FLAT_FENDER_THICKNESS_M, slope_m),
						look.paint, 0.35)
				slope.material_override = Art.metal_paint(look.paint)
				slope.position = TrackSpace.point(
						middle_m + end * (top_m + slope_m * cos(fall_rad)) / 2.0,
						y_m, flat_m - slope_m * sin(fall_rad) / 2.0)
				# Falling away from the flat top at each end.
				slope.rotation.x = -end * fall_rad
				_body.add_child(slope)
			# The inner wall down from the top's inner edge to the axle
			# housing: the fender stands on the tractor, not in the air (from
			# the seat its top would float).
			var wall_m := flat_m * (1.0 - FLAT_FENDER_WALL_FROM)
			var wall := Art.box(Vector3(0.03, wall_m, top_m), look.paint, 0.35)
			wall.material_override = Art.metal_paint(look.paint)
			wall.position = TrackSpace.point(middle_m, y_m - side * width_m / 2.0,
					flat_m - wall_m / 2.0)
			_body.add_child(wall)
			var lamp := Art.instance(_box_mesh(WORK_LAMP_M), _lamp(LAMP, 1.0))
			lamp.position = TrackSpace.point(middle_m + top_m / 2.0 - FLAT_FENDER_LAMP_BACK_M, y_m,
					flat_m + 0.06)
			_body.add_child(lamp)
			continue
		for i in panels:
			var angle := lerpf(from_rad, to_rad, (float(i) + 0.5) / panels)
			var panel := Art.box(Vector3(width_m, 0.03, radius_m * PI / panels * 0.75
					* (to_rad - from_rad) / (ARC_FENDER_TO_RAD - ARC_FENDER_FROM_RAD)),
					look.paint, 0.35)
			panel.material_override = Art.metal_paint(look.paint)
			panel.position = TrackSpace.point(radius_m * cos(angle), y_m, radius_m * sin(angle))
			# Tangent to the arc: turned about the axle's line.
			panel.rotation.x = angle - PI / 2.0
			_body.add_child(panel)
		if kind == "wide":
			# A lamp at the fender's front edge, a wider tractor's.
			var lamp := Art.axle_cylinder(0.06, 0.06, LAMP, 12, 0.1)
			lamp.material_override = _lamp(LAMP, 0.8)
			lamp.rotation = Vector3(PI / 2.0, 0.0, 0.0)
			lamp.position = TrackSpace.point(radius_m * 0.55, y_m, radius_m * 0.86 + 0.06)
			_body.add_child(lamp)


# A Sport tractor's fenders, low over the tires (tools/models/
# sport_parts.py), or a farm tractor's full ones, made in Blender (tools/models/
# farm_parts.py): round or flat-topped, their inner walls down to the axle
# housing, over tires as wide as fitted ("wide": well past them).
func _add_model_fenders(rear_track_m: float, rear_width_m: float) -> void:
	var kind: String = _style["fenders"]
	var path := SPORT_PART % "fender" if kind == "low" \
			else FARM_FENDER % ("flat" if kind == "flat" else "round")
	var packed := load(path) as PackedScene
	# Both made over a tire of the same radius.
	var radius := _rear_radius_m / FARM_FENDER_TIRE_RADIUS_M
	var wider_m := WIDE_FENDER_WIDER_M if kind == "wide" else FENDER_WIDER_M
	var across := (rear_width_m + wider_m) / FARM_FENDER_WIDTH_M
	if kind == "low":
		across = rear_width_m / SPORT_FENDER_TIRE_WIDTH_M
	# A wide one reaches further out only: the cab stands inside it.
	var out_m := (wider_m - FENDER_WIDER_M) / 2.0
	for side: float in [-1.0, 1.0]:
		var fender := packed.instantiate() as Node3D
		fender.name = "ModelFenderLeft" if side > 0.0 else "ModelFenderRight"
		fender.rotation.y = PI / 2.0
		fender.scale = Vector3(radius, radius, -side * across)
		fender.position = TrackSpace.point(0.0, side * (rear_track_m / 2.0 + out_m), 0.0)
		Art.surface_model(fender, _model_material)
		_body.add_child(fender)


# The molded fenders: the model over each rear tire, its axle socket on the
# axle, scaled to the tire and painted the body's colour. The model is
# built x forward, y up, z across (glTF's axes): turned a quarter about the
# vertical it runs along the track (TrackSpace's x is Godot's -z). It is
# the right-hand fender, its inner wall to the left: mirrored on the left.
func _add_molded_fenders(rear_track_m: float, rear_width_m: float) -> void:
	var packed := load(MOLDED_FENDER) as PackedScene
	var radius := _rear_radius_m / MOLDED_FENDER_TIRE_RADIUS_M
	var across := rear_width_m / MOLDED_FENDER_TIRE_WIDTH_M
	for side: float in [-1.0, 1.0]:
		var fender := packed.instantiate() as Node3D
		fender.name = "MoldedFenderLeft" if side > 0.0 else "MoldedFenderRight"
		fender.rotation.y = PI / 2.0
		fender.scale = Vector3(radius, radius, -side * across)
		fender.position = TrackSpace.point(0.0, side * rear_track_m / 2.0, 0.0)
		for mesh: Node in fender.find_children("*", "MeshInstance3D", true, false):
			(mesh as MeshInstance3D).material_override = Art.metal_paint(look.paint)
		_body.add_child(fender)


# The plate behind a Pro Stock's seat: across between the rear tires, from
# below the axle up under the molded fenders, which overlap it, covering
# the cage's back hoop, shielding the driver from the driveline and tires.
func _add_rear_shield(rear_track_m: float, rear_width_m: float) -> void:
	var width_m := rear_track_m - rear_width_m - 2.0 * SHIELD_CLEAR_OF_TIRE_M
	var back_m := _shield_back_m()
	var bottom_m := -_rear_radius_m * SHIELD_BELOW_AXLE
	var top_m := molded_fender_underside_m(back_m) + SHIELD_INTO_FENDER_M
	var shield := _fitted_model(REAR_PLATE, SHIELD_DEPTH_M, width_m, top_m - bottom_m)
	shield.name = "RearShield"
	shield.position = TrackSpace.point(back_m + SHIELD_DEPTH_M / 2.0, 0.0, (top_m + bottom_m) / 2.0)
	_body.add_child(shield)


# Where the plate behind the seat has its back [m, ahead of the axle].
func _shield_back_m() -> float:
	return CELL_HOOPS_M[0] - ROLL_BAR_TUBE_M - SHIELD_BEHIND_CAGE_M


# The molded fender's underside above `x_m` behind the rear axle (x_m < 0),
# over this tractor's rear tire [m, above the axle]: its back end's kick
# included (near the back end the arc's gap barely grows).
func molded_fender_underside_m(x_m: float) -> float:
	var scale := _rear_radius_m / MOLDED_FENDER_TIRE_RADIUS_M
	var deg := MOLDED_FENDER_FROM_DEG
	var radius_m := 0.0
	# Where the arc stands above x_m: a few steps settle the angle, the
	# radius changing with it in the kick.
	for i in 4:
		var t := clampf((deg - MOLDED_FENDER_FROM_DEG) / MOLDED_FENDER_KICK_DEG, 0.0, 1.0)
		radius_m = scale * (MOLDED_FENDER_TIRE_RADIUS_M + MOLDED_FENDER_GAP_BACK_M
				+ MOLDED_FENDER_KICK_M * (1.0 - t * t * (3.0 - 2.0 * t)))
		deg = rad_to_deg(acos(clampf(-x_m / radius_m, -1.0, 1.0)))
	return radius_m * sin(deg_to_rad(deg))


# The drawbar out to the hitch, and the wheelie bar behind the tractor.
func _add_hitch_and_bar(d: Dictionary, axle_height_m: float, rear_track_m: float) -> void:
	var behind_m: float = d["hitch_behind_rear_axle_m"]
	var hitch_z_m := float(d["hitch_height_m"]) - axle_height_m
	_hitch.position = TrackSpace.point(-behind_m, 0.0, hitch_z_m)
	_body.add_child(_hitch)
	if _style.get("rear_end", "") == "model":
		_add_model_rear_end(d, behind_m, hitch_z_m, axle_height_m)
		return
	var drawbar := Art.box(Vector3(0.12, 0.06, behind_m + 0.2), IRON, 0.4, 0.5)
	drawbar.position = TrackSpace.point(-(behind_m - 0.2) / 2.0, 0.0, hitch_z_m)
	_body.add_child(drawbar)
	var clevis := Art.box(Vector3(0.16, 0.14, 0.1), FRAME, 0.4, 0.5)
	clevis.position = TrackSpace.point(-behind_m, 0.0, hitch_z_m)
	_body.add_child(clevis)
	var bar_m: float = d["wheelie_bar_behind_rear_axle_m"]
	var tip_z_m := float(d["wheelie_bar_tip_height_m"]) - axle_height_m
	var start := Vector3(-0.3, 0.0, -0.25)
	var tip := Vector3(-bar_m, 0.0, tip_z_m + 0.12)
	for side: float in [-1.0, 1.0]:
		var y_m := side * minf(0.35, rear_track_m / 4.0)
		var from := TrackSpace.point(start.x, y_m, start.z)
		var to := TrackSpace.point(tip.x, y_m, tip.z)
		var rail := Art.box(Vector3(0.07, 0.07, from.distance_to(to)), Color(0.9, 0.75, 0.1), 0.4,
				0.4)
		rail.position = (from + to) / 2.0
		rail.basis = Basis.looking_at(to - from, Vector3.UP)
		_body.add_child(rail)
		var skid := Art.axle_cylinder(0.12, 0.08, FRAME, 12)
		skid.position = TrackSpace.point(-bar_m, y_m, tip_z_m + 0.12)
		_body.add_child(skid)
	var cross := Art.box(Vector3(2.0 * minf(0.35, rear_track_m / 4.0), 0.06, 0.06),
			Color(0.9, 0.75, 0.1))
	cross.position = TrackSpace.point(-bar_m, 0.0, tip_z_m + 0.12)
	_body.add_child(cross)


# A Pro Stock's hitch tower and wheelie bar, the models, each fitted from
# under the axle housing back and down to the data's hitch and the wheelie
# bar's tip (its wheels' bottom at the tip's height).
func _add_model_rear_end(d: Dictionary, behind_m: float, hitch_z_m: float,
		axle_height_m: float) -> void:
	var back_m := -float(d["wheelie_bar_behind_rear_axle_m"]) - WHEELIE_BAR_WHEEL_M
	var bottom_m := float(d["wheelie_bar_tip_height_m"]) - axle_height_m
	var bar := _fitted_model(WHEELIE_BAR, REAR_END_FRONT_M - back_m, WHEELIE_BAR_WIDTH_M,
			REAR_END_TOP_M - bottom_m)
	bar.name = "WheelieBar"
	bar.position = TrackSpace.point((REAR_END_FRONT_M + back_m) / 2.0, 0.0,
			(REAR_END_TOP_M + bottom_m) / 2.0)
	_body.add_child(bar)
	var hook_back_m := -behind_m - HITCH_HOOK_PAST_M
	var foot_m := hitch_z_m - HITCH_BELOW_M
	var hitch := _fitted_model(MODEL_HITCH, HITCH_FRONT_M - hook_back_m, HITCH_WIDTH_M,
			REAR_END_TOP_M - foot_m)
	hitch.name = "HitchTower"
	hitch.position = TrackSpace.point((HITCH_FRONT_M + hook_back_m) / 2.0, 0.0,
			(REAR_END_TOP_M + foot_m) / 2.0)
	_body.add_child(hitch)


func _add_rear_wheel(spin: Node3D, side_m: float, width_m: float, disc: bool) -> void:
	spin.position = TrackSpace.point(0.0, side_m, 0.0)
	_body.add_child(spin)
	# The tire, a model made in Blender (tools/models/tires.py) with the
	# tread as fitted (TREADS), fitted to its size.
	# The rear axle rides on the tires as the physics has it: drawn at their
	# own radius, squashed as much as they carry.
	var free_m := 2.0 * _rear_radius_m
	var tire := _fitted_model(MODEL_TIRE % _tread, free_m, width_m, free_m)
	tire.name = "Tire"
	spin.add_child(tire)
	_squash(tire, spin, width_m, true)
	var outward := signf(side_m)
	if _style.get("rims", "") == "polished":
		_add_model_rim(spin, REAR_RIM, _rear_radius_m * 0.62, width_m, outward)
	elif _farm:
		_add_model_rim(spin, FARM_REAR_RIM, _rear_radius_m * FARM_REAR_RIM_SHARE, width_m, outward)
	elif _sport:
		_add_model_rim(spin, SPORT_PART % "rim_rear", _rear_radius_m * SPORT_REAR_RIM_SHARE, width_m,
				outward)
	else:
		Art.rim(spin, _rear_radius_m * 0.62, width_m, outward, 10, look.rim)
	if disc and not _sport and _style.get("rims", "") != "polished":
		# A pulling tractor's rim under a flat disc, a white ring round it.
		var cover := Art.axle_cylinder(_rear_radius_m * 0.6, 0.015, look.disc, 32, 0.5)
		cover.name = "RimDisc"
		cover.position = TrackSpace.point(0.0, outward * (width_m * 0.5 + Art.RIM_PROUD_M + 0.01),
				0.0)
		spin.add_child(cover)
		var ring := Art.instance(Art.torus_across(_rear_radius_m * 0.6, 0.025),
				Art.material(look.ring, 0.5))
		ring.position = cover.position
		spin.add_child(ring)


# The tire drawn squashed on the ground: its rubber the squashing shader,
# its own material, set each frame (_process); round at the low graphics
# level (Graphics.tires_squash), the shader then given no deflection.
func _squash(tire: Node3D, wheel: Node3D, width_m: float, rear: bool) -> void:
	var squashing := ShaderMaterial.new()
	squashing.shader = TIRE_SHADER
	squashing.set_shader_parameter("colour", TIRE)
	squashing.set_shader_parameter("half_width_m", width_m / 2.0)
	var rubber := _model_material("rubber")
	for node: Node in tire.find_children("*", "MeshInstance3D", true, false):
		var mesh := node as MeshInstance3D
		for i in mesh.get_surface_override_material_count():
			if mesh.get_surface_override_material(i) == rubber:
				mesh.set_surface_override_material(i, squashing)
	_squashed.append({"material": squashing, "wheel": wheel, "rear": rear})


# The deflection drawn: all of it squashed, none round.
static func _drawn_deflection_m(deflection_m: float) -> float:
	return deflection_m if Graphics.tires_squash() else 0.0


# The tires squashed as much as they carry now, the body sagging onto them:
# it rides on the rear tires as the physics has it (its axle's sink below
# its rest height, which rises past the tires' radius once they leave the
# ground) and pitches as the front ones give beyond theirs.
func _show_squash(s: Dictionary) -> void:
	var rear_m := float(s.get("rear_tire_deflection_m", _rear_rest_deflection_m))
	var front_m := float(s.get("front_tire_deflection_m", _front_rest_deflection_m))
	var rear_sag_m := float(s.get("rear_sink_m", rear_m - _rear_rest_deflection_m))
	var front_sag_m := front_m - _front_rest_deflection_m
	# Round tires (the low graphics level) stand on their whole radius:
	# each axle raised by the deflection the shader would have drawn.
	var rear_lift_m := rear_m - _drawn_deflection_m(rear_m)
	var front_lift_m := front_m - _drawn_deflection_m(front_m)
	_body.position.y = _rest_axle_height_m - rear_sag_m + rear_lift_m
	if _wheelbase_m > 0.0:
		_body.rotation.x -= (front_sag_m - front_lift_m + rear_lift_m) / _wheelbase_m
	_rear_deflection_m = rear_m
	_front_deflection_m = front_m


# Each frame, after the tractor has moved however it was moved (a pull, the
# dealer's turntable, standing at rest): its tires' axles and the ground.
func _process(_delta: float) -> void:
	for tire: Dictionary in _squashed:
		var wheel := tire["wheel"] as Node3D
		var squashing := tire["material"] as ShaderMaterial
		squashing.set_shader_parameter("axle_centre", wheel.global_position)
		squashing.set_shader_parameter("axle_direction", wheel.global_basis.x.normalized())
		squashing.set_shader_parameter("ground_y", global_position.y)
		squashing.set_shader_parameter("deflection_m", _drawn_deflection_m(
				_rear_deflection_m if tire["rear"] else _front_deflection_m))


# `side` is 1 on the left, -1 on the right (TrackSpace's y).
func _add_front_wheel(steer: Node3D, spin: Node3D, width_m: float, side: float) -> void:
	steer.add_child(spin)
	var free_m := 2.0 * (_front_radius_m + _front_rest_deflection_m)
	var tire := _fitted_model(MODEL_TIRE % "front", free_m, width_m, free_m)
	tire.name = "Tire"
	spin.add_child(tire)
	_squash(tire, spin, width_m, false)
	if _style.get("rims", "") == "polished":
		_add_model_rim(spin, FRONT_RIM, _front_radius_m * 0.62, width_m, side)
	elif _farm:
		_add_model_rim(spin, FARM_FRONT_RIM, _front_radius_m * FARM_FRONT_RIM_SHARE, width_m, side)
	elif _sport:
		_add_model_rim(spin, SPORT_PART % "rim_front", _front_radius_m * SPORT_FRONT_RIM_SHARE,
				width_m, side)
	else:
		Art.rim(spin, _front_radius_m * 0.58, width_m, side, 6, look.rim)


# A rim made in Blender (tools/models/rims.py, farm_parts.py) `radius_m` round,
# filling the tire's width, its face outward (`outward` 1 on the left):
# the model's face is on its left, mirrored for the right side.
func _add_model_rim(spin: Node3D, path: String, radius_m: float, width_m: float,
		outward: float) -> void:
	var rim := _fitted_model(path, 2.0 * radius_m, width_m + 2.0 * Art.RIM_PROUD_M, 2.0 * radius_m)
	rim.name = "Rim"
	if outward < 0.0:
		rim.scale.x = -1.0
	spin.add_child(rim)


# Suitcase weights on the front bracket and the rear weights between and
# just ahead of the rear wheels, each in proportion to the mass of the
# ballast at that end.
func _show_weights(d: Dictionary) -> void:
	# The last pull's weights come off first, at both ends.
	for parent: Node3D in [_front_weights, _rear_weights]:
		for child in parent.get_children():
			child.queue_free()
	var mass_kg: float = d["ballast_mass_kg"]
	var position_share: float = d["ballast_position"]
	# Each end gets its share of the mass, in plates of their size.
	# Rounded up, so a little weight at an end still shows.
	var plates := clampi(ceili(position_share * mass_kg / PLATE_KG - WEIGHT_COUNT_TOLERANCE), 0,
			MAX_PLATES)
	# A wide weight box's rounded ends close it outside its plates.
	for i in _box_ends.size():
		var side := 1.0 if i == 0 else -1.0
		var on_side := floori((plates + 1 - i) / 2.0)
		_box_ends[i].position = TrackSpace.point(0.0, side * ((float(_style["bonnet_width_m"])
				+ PRO_BOX_WIDER_M + WIDE_BOX_END_WIDTH_M) / 2.0 + PLATE_PITCH_M * on_side), 0.0)
	if mass_kg <= 0.0:
		return
	if _pro_stock:
		# A Pro Stock's weight box: dark plates hung on its sides, one side
		# then the other, its front left clear.
		var half_width_m := (float(_style["bonnet_width_m"]) + PRO_BOX_WIDER_M) / 2.0
		var size := Vector3(PLATE_THICK_M, PRO_BOX_HEIGHT_M * SIDE_PLATE_HEIGHT,
				PRO_BOX_LENGTH_M * SIDE_PLATE_LENGTH)
		for i in plates:
			var side := 1.0 if i % 2 == 0 else -1.0
			var k := floori(i / 2.0)
			var plate := Art.box(size, PULLER_DARK.lightened(0.06 * (k % 2)), 0.5, 0.3)
			plate.position = TrackSpace.point(0.0, side * (half_width_m + PLATE_PITCH_M * (k + 0.5)),
					0.0)
			_front_weights.add_child(plate)
	elif _weight_block:
		# A Pro Stock's weight block: dark plates hung on its sides, as on
		# the owner's photos, one side then the other; its front stays
		# clear. The block's middle lies behind this node, at its rise.
		var height_m := BOX_HEIGHT_M * _body_scale
		var half_width_m := (NOSE_WIDTH_M * _body_scale + BOX_WIDER_M) / 2.0
		for i in plates:
			var side := 1.0 if i % 2 == 0 else -1.0
			var k := floori(i / 2.0)
			var plate := Art.box(Vector3(PLATE_THICK_M, height_m * SIDE_PLATE_HEIGHT,
					BOX_DEPTH_M * SIDE_PLATE_LENGTH), PULLER_DARK.lightened(0.06 * (k % 2)), 0.5)
			plate.position = TrackSpace.point(-(BOX_DEPTH_M / 2.0 + WEIGHTS_AHEAD_OF_BUMPER_M),
					side * (half_width_m + PLATE_PITCH_M * (k + 0.5)),
					height_m * (BOX_RISE - 0.03))
			_front_weights.add_child(plate)
	elif _weight_box:
		# A weight box: its plates are the box's own, its shape and paint,
		# stacked onto its front; no suitcase weights, no bracket.
		var size := Vector3(NOSE_WIDTH_M * _body_scale + BOX_WIDER_M,
				BOX_HEIGHT_M * _body_scale, PLATE_THICK_M)
		for i in plates:
			var slab := Art.instance(_box_mesh(size), Art.paint(look.trim if i % 2 == 0
					else look.trim.darkened(0.15)))
			slab.position = TrackSpace.point(i * PLATE_PITCH_M, 0.0,
					BOX_HEIGHT_M * _body_scale * BOX_RISE)
			_front_weights.add_child(slab)
	else:
		# A Sport tractor's hang on its bumper, no bracket under them.
		if not _sport:
			var bracket := Art.box(Vector3(0.7, 0.08, 0.12), IRON)
			bracket.set_meta("bracket", true)
			bracket.position = TrackSpace.point(0.0, 0.0, -0.32)
			_front_weights.add_child(bracket)
		for i in plates:
			var plate := Art.box(Vector3(0.68, FARM_PLATE_HEIGHT_M if _farm or _sport else 0.5, PLATE_THICK_M),
					_weight_colour(i), 0.6)
			plate.position = TrackSpace.point(0.03 + i * PLATE_PITCH_M, 0.0, 0.0)
			_front_weights.add_child(plate)
	_show_rear_weights(clampi(ceili((1.0 - position_share) * mass_kg / PLATE_KG
			- WEIGHT_COUNT_TOLERANCE), 0, MAX_BEHIND + MAX_BELLY + MAX_AHEAD))


# `count` weights at the rear, where pullers bolt them: stacked behind the
# axle first, then under the belly, then on the sides just ahead of the
# rear wheels. The simulation has them all as one point just behind the axle.
func _show_rear_weights(count: int) -> void:
	if count <= 0:
		return
	# On the tractor's own iron: behind a Pro Stock's plate, under its frame
	# and on the frame's sides.
	var behind_m := BEHIND_FROM_M
	var bottom_m := BEHIND_BOTTOM_M
	var belly_m := BELLY_TOP_M
	var half_width_m := AHEAD_HALF_WIDTH_M
	if _pro_stock:
		behind_m = _shield_back_m()
		bottom_m = PRO_BEHIND_BOTTOM_M
		belly_m = PRO_FRAME_BOTTOM_M - _axle_height_m
		half_width_m = _pro_frame_half_width_m
	elif _sport:
		half_width_m = _sport_frame_half_width_m()
	var behind := mini(count, MAX_BEHIND)
	# The shelf the stack stands on, back from the axle housing.
	var shelf := Art.box(Vector3(BEHIND_SIZE_M.x * 0.8, 0.03, behind * PLATE_PITCH_M), IRON)
	shelf.set_meta("bracket", true)
	shelf.position = TrackSpace.point(behind_m - behind * PLATE_PITCH_M / 2.0, 0.0,
			bottom_m - 0.015)
	_rear_weights.add_child(shelf)
	for i in behind:
		_add_rear_weight(i, Vector3(BEHIND_SIZE_M.x, BEHIND_SIZE_M.y, PLATE_THICK_M),
				[Vector3(behind_m - (i + 0.5) * PLATE_PITCH_M, 0.0,
				bottom_m + BEHIND_SIZE_M.y / 2.0)])
	for i in clampi(count - MAX_BEHIND, 0, MAX_BELLY):
		_add_rear_weight(i, BELLY_SIZE_M, [Vector3(BELLY_FROM_M + (i + 0.5) * BELLY_PITCH_M, 0.0,
				belly_m - BELLY_SIZE_M.y / 2.0)])
	var ahead_m := _rear_radius_m + AHEAD_CLEAR_OF_TIRE_M + AHEAD_SIZE_M.y / 2.0
	for i in clampi(count - MAX_BEHIND - MAX_BELLY, 0, MAX_AHEAD):
		var y_m := half_width_m + (i + 0.5) * PLATE_PITCH_M
		_add_rear_weight(i, Vector3(PLATE_THICK_M, AHEAD_SIZE_M.x, AHEAD_SIZE_M.y),
				[Vector3(ahead_m, y_m, AHEAD_MIDDLE_M), Vector3(ahead_m, -y_m, AHEAD_MIDDLE_M)])


# A suitcase weight's colour, every other one a shade off so they can be
# counted: yellow; a Sport tractor's in its paint, as the owner's photos show.
func _weight_colour(index: int) -> Color:
	if _sport:
		return look.paint if index % 2 == 0 else look.paint_dark
	return WEIGHT if index % 2 == 0 else WEIGHT.darkened(0.2)


# One rear weight, in one piece or two (`at_m`: x ahead of the axle, y left,
# z up): dark on a tractor with a weight box, as its front ones, else as
# _weight_colour() has it.
func _add_rear_weight(index: int, size: Vector3, at_m: Array[Vector3]) -> void:
	var weight := Node3D.new()
	var colour := PULLER_DARK.lightened(0.06 * (index % 2)) if _weight_box or _pro_stock \
			else _weight_colour(index)
	for at in at_m:
		var plate := Art.box(size, colour, 0.5, 0.3)
		plate.position = TrackSpace.point(at.x, at.y, at.z)
		weight.add_child(plate)
	_rear_weights.add_child(weight)


# The exhaust as the model has it, and the smoke from it: one stack up
# through the hood (single, or tall), one each side (twin), or one up the
# cab's front corner (side). Twin stacks smoke from the left one.
func _add_smoke(wheelbase_m: float) -> void:
	var kind: String = _style["stack"]
	if kind == "pair":
		_add_stack_pair()
		_add_puffs()
		return
	var x_m := wheelbase_m - 0.55
	# Out of the hood's top.
	var base_m := _hood_top_m * _hood_scale
	if kind == "huge" and _pro_stock:
		# A Pro Stock's: up out of the engine under the bonnet, its top as
		# high as the model has it.
		x_m = float(_style["stack_ahead"])
		base_m = PRO_BONNET_BOTTOM_M - _axle_height_m
	elif kind == "huge":
		# A Pro Stock's: one big pipe straight up out of the hood ahead of
		# the cage, where the model has it.
		x_m = float(_style.get("stack_ahead", HUGE_STACK_AHEAD_M))
		base_m = _hood_top_at(x_m)
		if _style.has("bonnet_model"):
			# A model bonnet's top falls towards the nose: the pipe reaches
			# down into it, its top where it would be.
			base_m -= MODEL_BONNET_STACK_SINK_M
	var length_m := 1.0 if kind != "tall" else 1.35
	if kind == "fat":
		length_m *= FAT_STACK_LENGTH
	elif kind == "huge" and _pro_stock:
		length_m = float(_style["stack_top_m"]) - PRO_BONNET_BOTTOM_M
	elif kind == "huge":
		length_m *= HUGE_STACK_LENGTH
		if _style.has("bonnet_model"):
			length_m += MODEL_BONNET_STACK_SINK_M
	var at := Vector3(x_m, 0.18 if kind != "huge" else 0.0, base_m + length_m / 2.0 - 0.05)
	var places: Array[Vector3] = [at]
	if kind == "twin":
		places = [Vector3(x_m - 0.3, 0.22, at.z), Vector3(x_m - 0.3, -0.22, at.z)]
	elif kind == "side":
		# Up outside the cab's right front post, from the hood's side, to
		# just over the roof; bright, so it stands out from the black post.
		length_m = _cab_roof_m - 0.2 + SIDE_STACK_OVER_ROOF_M
		places = [Vector3(0.15 + CAB_HALF_DEPTH_M + 0.04, -(_cab_half_width_m + 0.12),
				0.2 + length_m / 2.0)]
	var radius_m := 0.055 * _body_scale * (0.85 if kind == "twin" else 1.0) \
			* (FAT_STACK_RADIUS if kind == "fat" else 1.0) \
			* (HUGE_STACK_RADIUS if kind == "huge" else 1.0)
	var finish := CHROME
	for place: Vector3 in places:
		if _farm:
			var exhaust := _fitted_model(FARM_EXHAUST, 2.0 * radius_m, 2.0 * radius_m, length_m)
			exhaust.name = "FarmExhaust"
			exhaust.position = TrackSpace.point(place.x, place.y, place.z)
			_body.add_child(exhaust)
			continue
		if _sport:
			# Straight and open, its foot down in the hood.
			var foot_m := length_m + SPORT_STACK_SINK_M
			var pipe := _fitted_model(SPORT_PART % "stack", 2.0 * radius_m, 2.0 * radius_m, foot_m)
			pipe.name = "SportStack"
			pipe.position = TrackSpace.point(place.x, place.y,
					place.z + (length_m - foot_m) / 2.0)
			_body.add_child(pipe)
			continue
		var stack := Art.cylinder(radius_m, length_m, finish, 16)
		# Polished, but darker and a little blurred: a mirror of the sky
		# alone would read as the sky itself.
		stack.material_override = Art.material(STACK_METAL, STACK_ROUGHNESS, 1.0)
		stack.position = TrackSpace.point(place.x, place.y, place.z)
		_body.add_child(stack)
		# A rain cap's black rim on top; a Pro Stock's big pipe ends bare.
		if kind != "huge":
			var cap := Art.cylinder(radius_m * 1.36, 0.05, FRAME, 12)
			cap.position = TrackSpace.point(place.x, place.y, place.z + length_m / 2.0 - 0.03)
			_body.add_child(cap)
	var out: Vector3 = places[0]
	_smoke.position = TrackSpace.point(out.x, out.y, out.z + length_m / 2.0)
	_add_flame(TrackSpace.point(out.x, out.y, out.z + length_m / 2.0), radius_m)
	_add_puffs()


# A Super Stock's exhaust: two short, wide, polished pipes side by side up
# out of the bonnet, their tops cut as the model has them ("stack_cut");
# smoke and flames out of both.
func _add_stack_pair() -> void:
	var x_m := float(_style["stack_ahead"])
	var top_m := float(_style["stack_top_m"]) - _axle_height_m
	var bottom_m := PRO_BONNET_BOTTOM_M - _axle_height_m
	var outlets := PackedVector3Array()
	for side: float in [1.0, -1.0]:
		var stack := _fitted_model(MODEL_STACK % _style["stack_cut"], PAIR_STACK_WIDTH_M,
				PAIR_STACK_WIDTH_M, top_m - bottom_m)
		stack.name = "StackLeft" if side > 0.0 else "StackRight"
		stack.position = TrackSpace.point(x_m, side * PAIR_STACK_ASIDE_M,
				(top_m + bottom_m) / 2.0)
		_body.add_child(stack)
		outlets.append(TrackSpace.point(0.0, side * PAIR_STACK_ASIDE_M, 0.0))
	_smoke.position = TrackSpace.point(x_m, 0.0, top_m)
	_smoke.emission_shape = CPUParticles3D.EMISSION_SHAPE_POINTS
	_smoke.emission_points = outlets
	# From inside a slanted pipe, its back edge lower.
	var sunk_m := PAIR_SLANT_SINK_M if _style["stack_cut"] == "slant" else 0.0
	_add_flame(TrackSpace.point(x_m, 0.0, top_m - sunk_m), PAIR_STACK_WIDTH_M / 2.0, outlets)


# The smoke's puffs, wherever the stack has put them.
func _add_puffs() -> void:
	_smoke.amount = Graphics.particles(SMOKE_PUFFS)
	_smoke.lifetime = SMOKE_LIFETIME_S
	_smoke.emitting = false
	_smoke.local_coords = false
	_smoke.direction = Vector3.UP
	_smoke.spread = SMOKE_SPREAD_DEG
	_smoke.initial_velocity_min = 1.5
	_smoke.initial_velocity_max = 2.5
	_smoke.gravity = SMOKE_WIND + Vector3(0.0, SMOKE_RISE, 0.0)
	_smoke.scale_amount_min = 0.7
	_smoke.scale_amount_max = 1.1
	# Each puff turns a little as it rises, so the column does not repeat.
	_smoke.angle_min = 0.0
	_smoke.angle_max = 360.0
	_smoke.angular_velocity_min = -40.0
	_smoke.angular_velocity_max = 40.0
	_smoke.damping_min = SMOKE_DAMPING
	_smoke.damping_max = 2.0 * SMOKE_DAMPING
	_shape_puffs(0.0)
	_smoke.mesh = Art.puff_mesh(SMOKE_PUFF_M)
	_body.add_child(_smoke)
	_add_shimmer()


# The heat's shimmer: a column of air over the stack's top (where the smoke
# leaves it) that bends the scene behind it.
func _add_shimmer() -> void:
	var quad := QuadMesh.new()
	# Over both of a pair of stacks.
	var wide_m := 2.0 * absf(_smoke.emission_points[0].x) if not _smoke.emission_points.is_empty() \
			else 0.0
	quad.size = Vector2(SHIMMER_WIDTH_M + wide_m, SHIMMER_HEIGHT_M)
	_shimmer.mesh = quad
	_shimmer.name = "Shimmer"
	_shimmer.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_shimmer_material = ShaderMaterial.new()
	_shimmer_material.shader = HEAT_SHIMMER
	_shimmer.material_override = _shimmer_material
	_shimmer.position = _smoke.position + Vector3(0.0, SHIMMER_HEIGHT_M / 2.0, 0.0)
	_shimmer.visible = false
	_body.add_child(_shimmer)


# The smoke for an engine `size` times the reference's (smoke_size_of()):
# as many more puffs, each bigger and blown out faster as its square root.
# Set again with the engine (upgrades change it), the body built or not.
func _size_smoke(size: float) -> void:
	var level := 0.0 if _methanol else clampf(look.smoke, 0.0, 1.0)
	var dense := level * level
	# CPUParticles3D needs at least one puff; none smokes by not emitting.
	var puffs := maxi(Graphics.particles(roundi(SMOKE_PUFFS * minf(size, SMOKE_PUFFS_MOST_SIZE)
			* lerpf(SMOKE_FEWEST_PUFFS, SMOKE_MOST_PUFFS, dense))), 1)
	if is_equal_approx(size, smoke_size) and is_equal_approx(level, smoke_level) \
			and _smoke.amount == puffs:
		return
	smoke_size = size
	smoke_level = level
	_smoke.amount = puffs
	var grow := sqrt(size) * lerpf(SMOKE_SMALLEST_PUFF, 1.0, dense)
	_smoke.scale_amount_min = 0.7 * grow
	_smoke.scale_amount_max = 1.1 * grow
	_smoke_push = pow(size, SMOKE_PRESSURE_POWER) * lerpf(1.0, SMOKE_COLUMN_PUSH, dense)
	_smoke.initial_velocity_min = 1.5 * _smoke_push
	# A heavy smoker's column: straight up out of the stack, the air slowing
	# its puffs so they pile up into one opaque column that hangs longer.
	_smoke.lifetime = lerpf(SMOKE_LIFETIME_S, SMOKE_COLUMN_LIFETIME_S, dense)
	_smoke.spread = lerpf(SMOKE_SPREAD_DEG, SMOKE_COLUMN_SPREAD_DEG, dense)
	_smoke.damping_min = lerpf(SMOKE_DAMPING, SMOKE_COLUMN_DAMPING, dense)
	_smoke.damping_max = 2.0 * _smoke.damping_min
	_shape_puffs(dense)


# How each puff grows and thins out over its life, for a smoker as dense
# as `dense` (the square of TractorLook.smoke). Billowing: each puff swells
# out of the stack and keeps growing, so the puffs run together into one
# cloud. A light smoker's puffs fade in and thin out soon; a heavy one's
# leave the stack opaque, as narrow as its pipe, and stay thick until they
# have spread into a cloud many times wider (SMOKE_COLUMN_*).
func _shape_puffs(dense: float) -> void:
	var grow := Curve.new()
	grow.max_value = SMOKE_COLUMN_SPREADS
	grow.add_point(Vector2(0.0, lerpf(0.4, SMOKE_COLUMN_FOOT, dense)))
	grow.add_point(Vector2(0.25, 1.8))
	grow.add_point(Vector2(1.0, lerpf(5.0, SMOKE_COLUMN_SPREADS, dense)))
	_smoke.scale_amount_curve = grow
	var fade := Gradient.new()
	fade.set_color(0, Color(1.0, 1.0, 1.0, dense))
	fade.add_point(0.08, Color.WHITE)
	fade.add_point(0.5, Color(1.0, 1.0, 1.0, lerpf(0.7, SMOKE_COLUMN_THICK, dense)))
	fade.set_color(fade.get_point_count() - 1, Color(1.0, 1.0, 1.0, 0.0))
	_smoke.color_ramp = fade


# How much more smoke than the reference engine's an engine of
# `max_net_power_w` makes, from 1 (the reference's or less, or not
# known) to SMOKE_SIZE_MAX.
static func smoke_size_of(max_net_power_w: float) -> float:
	return clampf(sqrt(maxf(max_net_power_w, 0.0) / SMOKE_REFERENCE_POWER_W), 1.0,
			SMOKE_SIZE_MAX)


# Whether an engine of `max_net_power_w` blows flames out of its stack
# when it pulls hard: only the most powerful (FLAME_FROM_POWER_W).
static func can_flame(max_net_power_w: float) -> bool:
	return max_net_power_w > FLAME_FROM_POWER_W


# How hard the engine pulls for a flame, 0 (none) to 1: nearly full fuel
# (FLAME_FROM_FUEL) at nearly full boost (FLAME_FROM_BOOST), the more the
# nearer full; none from an engine that cannot (can_flame()).
static func flame_strength(fuel: float, boost: float, flaming_engine: bool) -> float:
	if not flaming_engine:
		return 0.0
	var on_fuel := inverse_lerp(FLAME_FROM_FUEL, 1.0, clampf(fuel, 0.0, 1.0))
	var on_boost := inverse_lerp(FLAME_FROM_BOOST, 1.0, clampf(boost, 0.0, 1.0))
	if on_fuel < 0.0 or on_boost < 0.0:
		return 0.0
	return clampf(0.5 + 0.25 * (on_fuel + on_boost), 0.0, 1.0)


# The flame at the stack's top (`at`, the body's space), narrower than the
# stack (`radius_m`; FLAME_OUTER_WIDTH, FLAME_INNER_WIDTH of it): an outer
# tongue round a core, in the fuel's colours (_colour_flame()), both lit
# by themselves, pointing up; hidden until the engine pulls hard.
# One tongue at each of the `outlets`, from `at`.
func _add_flame(at: Vector3, radius_m: float,
		outlets := PackedVector3Array([Vector3.ZERO])) -> void:
	_flame.name = "Flame"
	_flame.position = at
	_flame.visible = false
	for layer: Array in [[_flame_outer, FLAME_OUTER_WIDTH], [_flame_inner, FLAME_INNER_WIDTH]]:
		var glow: StandardMaterial3D = layer[0]
		var width: float = layer[1]
		glow.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		glow.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		glow.cull_mode = BaseMaterial3D.CULL_DISABLED
		# A cone of unit height, its base on the stack's top: scaled by
		# _show_flame() to the flame's length.
		for outlet in outlets:
			var tongue := Art.instance(Art.cylinder_mesh(0.0, radius_m * width, 1.0, 12), glow)
			tongue.position = outlet + Vector3(0.0, 0.5, 0.0)
			tongue.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			_flame.add_child(tongue)
	_body.add_child(_flame)


# The flame in its fuel's colours: diesel's red round yellow, methanol's
# pale blue.
func _colour_flame() -> void:
	_flame_outer.albedo_color = METHANOL_FLAME_OUTER if _methanol else FLAME_OUTER
	_flame_inner.albedo_color = METHANOL_FLAME_INNER if _methanol else FLAME_INNER


# The flame shown while the engine pulls hard (flame_strength()), its
# length flickering from FLAME_SHORTEST of FLAME_LENGTH_M up to all of it
# at full strength.
func _show_flame(fuel: float, boost: float, running: bool) -> void:
	var strength := TractorView.flame_strength(fuel, boost, _flaming_engine) if running else 0.0
	_flame.visible = strength > 0.0
	if _flame.visible:
		var length_m := FLAME_LENGTH_M * lerpf(FLAME_SHORTEST, 1.0, _flicker.randf() * strength)
		_flame.scale = Vector3(1.0, length_m, 1.0)


# Where the stack's top is, in the tractor's body (for the tests).
func stack_top() -> Vector3:
	return _flame.position


# Whether the flame shows (for the tests).
func flame_showing() -> bool:
	return _flame.visible


# How black the smoke is, 0 (clean) to 1: the fuel burnt (its share, `fuel`,
# by a class that smokes as `smoke`, TractorLook.smoke), the more so
# with too little boost for it (an engine with a `turbo` only: one without
# never had more air to wait for) and the engine lugging (0 to 1, from its
# rated speed down to the stall). The club's smoke stays grey, the Pro
# Stock's goes jet black.
static func soot(fuel: float, boost: float, lugging: float, turbo: bool = true,
		smoke: float = 1.0) -> float:
	var lagging := 1.0 - clampf(boost, 0.0, 1.0) if turbo else 0.0
	var engine := lerpf(SOOT_SMALL_ENGINE, 1.0, clampf(smoke, 0.0, 1.0))
	var worse := SOOT_RICH * lagging + SOOT_LUGGING * clampf(lugging, 0.0, 1.0)
	return clampf(fuel, 0.0, 1.0) * (SOOT_BASE + (1.0 - SOOT_BASE) * worse) * engine


# The smoke's colour as black as `black` (soot(), 0 to 1).
static func smoke_colour(black: float) -> Color:
	return SMOKE_CLEAN.lerp(SMOKE_SOOTY, clampf(black, 0.0, 1.0))


func _add_dirt(side_m: float, axle_height_m: float) -> void:
	var dirt := CPUParticles3D.new()
	dirt.position = TrackSpace.point(-_rear_radius_m * 0.6, side_m, -axle_height_m + 0.15)
	dirt.amount = Graphics.particles(40)
	dirt.lifetime = 0.9
	dirt.emitting = false
	dirt.local_coords = false
	# Thrown back and up from behind the tire.
	dirt.direction = Vector3(0.0, 0.8, 1.0)
	dirt.spread = 25.0
	dirt.initial_velocity_min = 2.0
	dirt.initial_velocity_max = 5.0
	dirt.gravity = Vector3(0.0, -9.8, 0.0)
	dirt.scale_amount_min = 0.5
	dirt.scale_amount_max = 1.2
	dirt.color = DIRT
	dirt.mesh = _puff_mesh(0.07)
	_body.add_child(dirt)
	_dirt.append(dirt)
	# The dust the spinning lugs raise: soft and low, it hangs behind.
	var dust := CPUParticles3D.new()
	dust.position = dirt.position
	dust.amount = Graphics.particles(30)
	dust.lifetime = 2.5
	dust.emitting = false
	dust.local_coords = false
	dust.direction = Vector3(0.0, 0.5, 1.0)
	dust.spread = 40.0
	dust.initial_velocity_min = 0.5
	dust.initial_velocity_max = 1.5
	dust.gravity = Vector3(0.0, 0.15, 0.0)
	dust.damping_min = 0.5
	dust.damping_max = 1.0
	dust.angle_max = 360.0
	var grow := Curve.new()
	grow.add_point(Vector2(0.0, 0.5))
	grow.add_point(Vector2(1.0, 3.0))
	dust.scale_amount_curve = grow
	var fade := Gradient.new()
	fade.set_color(0, Color(DUST, 0.0))
	fade.add_point(0.15, Color(DUST, 0.45))
	fade.set_color(fade.get_point_count() - 1, Color(DUST, 0.0))
	dust.color_ramp = fade
	dust.mesh = Art.puff_mesh(0.9)
	_body.add_child(dust)
	_dust.append(dust)


# A soft round puff for smoke and dirt, lit and shaded but casting nothing.
func _puff_mesh(radius_m: float) -> SphereMesh:
	var mesh := SphereMesh.new()
	mesh.radius = radius_m
	mesh.height = 2.0 * radius_m
	mesh.radial_segments = 6
	mesh.rings = 3
	var m := StandardMaterial3D.new()
	m.vertex_color_use_as_albedo = true
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.roughness = 1.0
	mesh.material = m
	return mesh


# Drawn as a pulling tractor (behind a roll bar) rather than a farm one.
func pulling_look() -> bool:
	return _pulling_look


# How much bigger than drawn the pulling tractor's body is: 1 for the
# Sport 2.5 t's wheelbase and a farm tractor, more for a longer one.
func body_scale() -> float:
	return _body_scale


# The lugs drawn round a rear tire: the tread as fitted (TREADS).
func rear_lug_count() -> int:
	var carcass := _rear_left.find_child("carcass", true, false)
	if carcass == null or not carcass.has_meta("extras"):
		return 0
	return 2 * int((carcass.get_meta("extras") as Dictionary).get("lugs", 0))


# The front weights' node, its children the weights (and a bracket, marked
# with the "bracket" meta).
func front_weights_node() -> Node3D:
	return _front_weights


# Where the front weights hang, in the world.
func front_weights_position() -> Vector3:
	return _front_weights.global_position


# The rear weights' node, its children the weights (and their shelf, marked
# with the "bracket" meta).
func rear_weights_node() -> Node3D:
	return _rear_weights


# The weights drawn: at the front (x) and at the rear (y).
func weight_counts() -> Vector2i:
	return Vector2i(_count_weights(_front_weights), _count_weights(_rear_weights))


func _count_weights(holder: Node3D) -> int:
	var count := 0
	for child: Node in holder.get_children():
		# A bracket is not a weight.
		if not child.is_queued_for_deletion() and child is Node3D \
				and not child.has_meta("bracket"):
			count += 1
	return count


# A camera at the driver's eyes, looking ahead: it turns and pitches with
# the tractor (CameraRig.cab). Made once.
func cab_camera() -> Camera3D:
	if _cab_camera == null:
		_cab_camera = Camera3D.new()
		_cab_camera.near = CAB_NEAR_M
		_cab_camera.far = CameraRig.FAR_M
		# A bigger driver's eyes, as his body grows about his feet.
		var grow := PRO_DRIVER_SCALE if _pro_stock else 1.0
		_cab_camera.position = TrackSpace.point(
				DRIVER_FEET_AT.x + (EYES_AHEAD_M - DRIVER_FEET_AT.x) * grow, 0.0,
				DRIVER_FEET_AT.z + (EYES_UP_M - DRIVER_FEET_AT.z) * grow)
		_cab_camera.rotation.x = -EYES_DOWN_RAD
		# From inside the driver's helmet: not drawn.
		_cab_camera.set_cull_mask_value(People.HELMET_LAYER, false)
		_cockpit.add_child(_cab_camera)
	return _cab_camera


# Where the chain pulls, in the world.
func hitch_position() -> Vector3:
	return _hitch.global_position


func show_snapshot(s: Dictionary, delta: float) -> void:
	position = TrackSpace.point(s["tractor_x_m"], s["tractor_y_m"], 0.0)
	rotation.y = s["tractor_heading_rad"]
	_body.rotation.x = s["tractor_pitch_rad"]
	var steering: float = s["steering_rad"]
	_front_left_steer.rotation.y = steering
	_front_right_steer.rotation.y = steering
	show_cockpit(s)
	# Rolling forward turns a wheel about -x (TrackSpace): the angle grows
	# with the wheel's speed, and the front wheels roll with the ground.
	_rear_left_angle -= float(s["rear_left_omega_rad_s"]) * delta
	_rear_right_angle -= float(s["rear_right_omega_rad_s"]) * delta
	_front_angle -= float(s["tractor_speed_m_s"]) / _front_radius_m * delta
	_rear_left.rotation.x = wrapf(_rear_left_angle, -PI, PI)
	_rear_right.rotation.x = wrapf(_rear_right_angle, -PI, PI)
	_front_left.rotation.x = wrapf(_front_angle, -PI, PI)
	_front_right.rotation.x = wrapf(_front_angle, -PI, PI)
	_show_squash(s)
	_show_smoke(s)
	var slip: float = s["slip_ratio"]
	var throwing := clampf((slip - DIRT_FROM_SLIP) / (DIRT_FULL_SLIP - DIRT_FROM_SLIP), 0.0, 1.0)
	for dirt in _dirt:
		dirt.emitting = throwing > 0.0
		dirt.initial_velocity_max = 2.0 + 4.0 * throwing
		dirt.color = Color(DIRT, 0.3 + 0.7 * throwing)
	# Dust whenever the tires move dry clay, more as they slip.
	var moving := absf(float(s["tractor_speed_m_s"])) > DUST_FROM_SPEED_M_S
	for dust in _dust:
		dust.emitting = moving or throwing > 0.0
		dust.color = Color(1.0, 1.0, 1.0, clampf(0.35 + 0.65 * throwing, 0.0, 1.0))


# The steering wheel turned with the front wheels; the rev counter from
# standing to past the rated speed, and the boost.
func show_cockpit(s: Dictionary) -> void:
	_steering_wheel.rotation.y = float(s["steering_rad"]) * STEERING_RATIO
	var revs := clampf(float(s["engine_omega_rad_s"]) / (_rated_rad_s * REV_COUNTER_HEADROOM),
			0.0, 1.0)
	_rev_needle.rotation.z = NEEDLE_SWEEP_RAD * (0.5 - revs)
	var boost := clampf(float(s.get("boost", 0.0)), 0.0, 1.0)
	_boost_needle.rotation.z = NEEDLE_SWEEP_RAD * (0.5 - boost)


# More smoke with more fuel, and blacker the less of it burns (soot()): a
# turbo still spooling up or the sled pulling the engine down towards the
# stall.
func _show_smoke(s: Dictionary) -> void:
	var throttle: float = s["throttle"]
	var fuel := float(s.get("fuel", throttle))
	var running: bool = s["engine_running"]
	var omega: float = s["engine_omega_rad_s"]
	var lugging := clampf((_rated_rad_s - omega) / maxf(_rated_rad_s - _stall_rad_s, 1.0), 0.0, 1.0)
	var black := TractorView.soot(fuel, float(s.get("boost", 0.0)), lugging, _turbo,
			smoke_level)
	_smoke.emitting = running and fuel > SMOKE_FROM_FUEL and smoke_level > 0.0
	# The ramp fades each puff out; this sets how dark and thick it starts.
	var thick := clampf(0.2 + 0.8 * fuel * (0.5 + 0.5 * black), 0.0, 1.0)
	_smoke.color = Color(TractorView.smoke_colour(black), thick)
	_shimmer.visible = running and Graphics.level == Graphics.Level.HIGH
	if _shimmer.visible:
		_shimmer_material.set_shader_parameter("strength", lerpf(SHIMMER_IDLE, 1.0, fuel))
	_smoke.initial_velocity_max = (1.5 + 2.5 * fuel) * _smoke_push
	_show_flame(fuel, float(s.get("boost", 0.0)), running)


static func _box_mesh(size: Vector3) -> BoxMesh:
	var mesh := BoxMesh.new()
	mesh.size = size
	return mesh


static func _torus(radius_m: float, thickness_m: float) -> TorusMesh:
	var mesh := TorusMesh.new()
	mesh.inner_radius = radius_m - thickness_m
	mesh.outer_radius = radius_m + thickness_m
	mesh.rings = 16
	mesh.ring_segments = 6
	return mesh
