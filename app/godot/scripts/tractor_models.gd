# The tractor models a dealer sells (the garage's dealer: data/garages/*,
# by their `style`), as TractorView draws them. For now they only look
# different: each class's tractor pulls the same whatever its model (a
# later version may give them their own engines or weights).
#
# A style is a set of choices on the class's tractor:
# - body: "farm" (a farm tractor's square hood), "sport" (a
#   farm tractor's hood on a pulling frame out to a bumper, the Sport
#   classes': models made in Blender, tools/models/sport_hoods.py and
#   sport_parts.py) or "rebuilt" (a
#   tractor rebuilt or built for pulling, the Supersport classes', Pro
#   Stock's and Super Stock's, always with "layout" "pro_stock": its bonnet
#   on a low frame, the driver between the rear wheels);
# - hood: a farm or Sport tractor's hood, a model made in Blender. A farm
#   tractor's is assets/models/farm_hood_<name>.glb
#   (tools/models/farm_hoods.py): "square", "round" (an older one, rounded
#   all over), "sloped" (a modern one, falling to the nose), "low" (flat
#   and angular) or "tall" (high and boxy); a Sport tractor's is
#   assets/models/sport_hood_<name>.glb: "sixties" and "seventies" over an
#   open engine, "wedge", "boxy", "nineties", "modern";
# - hood_height: the hood's height, a share of the usual;
# - cab: "cab" (closed, glass all round), "canopy" (a two-post frame with a
#   roof), "cage" (a Sport driver's narrow cage of tubes, no roof), "cell" (a full roll
#   cage of arched hoops round a low seat), "roll_bar" or
#   "open" (a two-post frame alone);
# - cab_height: the cab's or frame's height, a share of the usual; a roof
#   needs 1.0 at least, for the driver's head, a helmet's a little more;
# - roof: a cab's or cage's roof, "flat" or "rounded";
# - stack: the exhaust, "single", "twin" (one each side of the hood),
#   "side" (up the cab's front corner), "tall" or "fat" (one big pipe off a
#   pulling turbo). The Sport and Supersport classes allow one turbo, one
#   stage: their tractors have one stack;
# - cell: a cell's, a cage's or a roll bar's tubes, "black", "chrome",
#   "white" or "paint" (the body's);
# - rail: a Sport tractor's frame, "black", "grey", "paint" or "trim"; a
#   rebuilt one's, "paint" or "black";
# - nose: a rebuilt tractor's weight box, below;
# - fenders: "round" (an arc), "flat" (a flat top over the wheel, a modern
#   tractor's), "wide" (an arc wider than the tire), "low" (a Sport
#   tractor's, close over the tire), "squared" (a Supersport's, a flat top
#   between two slopes) or "molded" (a rebuilt tractor's: the
#   Blender model assets/models/rear_fender.glb, made by
#   tools/models/rear_fender.py, with a plate behind the seat under them:
#   shield "black" or "paint");
#   the Standard class's farm tractors keep their full fenders;
# - beacon, roof_lamps, grille_lamps, chrome: extras.
# For rebuilt tractors, each its usual value when left out:
# - bonnet_model: a bonnet made in Blender in place of a hood, fitted to its size
#   (assets/models/bonnet_<name>.glb): "modern", "curved" or "classic" (Pro
#   Stock, tools/models/bonnets.py), "round", "angular" or "nineties"
#   (Super Stock, super_stock_bonnets.py), "ss_<name>" (Supersport,
#   supersport_bonnets.py);
# - hood_reach: how far the hood reaches past the front axle [m] (0.3);
# - seat: "low", the driver set down between the rear wheels, the cage
#   from there; usual otherwise;
# - rear_end: "model", the wheelie bar and hitch tower made in Blender
#   (tools/models/rear_end.py); built in code otherwise;
# - stack "huge": one big pipe out of the hood ahead of the cage;
#   stack_ahead: how far ahead of the rear axle it stands [m]; stack_width: this
#   much wider than a Pro Stock's (1.0);
# - nose "block": a weight block (the Blender model), its weights on its sides;
#   "wide_box": a Super Stock's (tools/models/super_stock_parts.py), rounded
#   ends outside its weights; "supersport_box": a Supersport's; both in
#   their box_finish: "black", "stainless" or "paint";
# - weights: the plates on the box, dark, or "paint" (the body's);
# - weight: a Supersport's weights' shape on its sides (its own parts:
#   tools/models/supersport_parts.py), "suitcase" (ribbed) or "round" (its
#   edge cut flat); they hang ahead of the rear wheels, on arms, first;
# - fender_lamps: two round lamps on each rear fender's front;
# - cage "open": a cage with flat-topped hoops and rails running out behind;
# - rims: "polished", deep and shining all round; "deep", the front ones
#   painted; "ringed", dark ones with a ring in the trim;
# - stack "pair": two short wide pipes side by side, their tops cut
#   (stack_cut) "slant" or "flat";
# - firewall "stainless": the housing behind the bonnet, in the paint otherwise.
class_name TractorModels
extends RefCounted

const FARM := "farm"
const SPORT := "sport"
const REBUILT := "rebuilt"
# How far a Pro Stock's bonnet reaches past the front axle [m]: its weight
# box ahead of it then ends at the class's 4.0 m from the rear axle.
const PRO_STOCK_REACH_M := 0.6

# Every style, by its id.
const STYLES := {
	# Farm tractors: the Standard 3.5 t.
	"farm_classic": {"body": FARM, "hood": "square", "hood_height": 1.0, "cab": "cab",
			"cab_height": 1.06, "roof": "flat", "stack": "single", "fenders": "round",
			"beacon": true, "roof_lamps": true, "grille_lamps": false, "chrome": false},
	"farm_vintage": {"body": FARM, "hood": "round", "hood_height": 0.95, "cab": "open",
			"cab_height": 0.95, "roof": "flat", "stack": "tall", "fenders": "round",
			"beacon": false, "roof_lamps": false, "grille_lamps": true, "chrome": true},
	"farm_low": {"body": FARM, "hood": "low", "hood_height": 0.76, "cab": "cab",
			"cab_height": 1.0, "roof": "flat", "stack": "side", "fenders": "flat",
			"beacon": false, "roof_lamps": true, "grille_lamps": false, "chrome": false},
	"farm_high": {"body": FARM, "hood": "tall", "hood_height": 1.18, "cab": "cab",
			"cab_height": 1.16, "roof": "rounded", "stack": "twin", "fenders": "wide",
			"beacon": true, "roof_lamps": true, "grille_lamps": false, "chrome": true},
	"farm_modern": {"body": FARM, "hood": "sloped", "hood_height": 1.05, "cab": "cab",
			"cab_height": 1.09, "roof": "rounded", "stack": "side", "fenders": "flat",
			"beacon": true, "roof_lamps": true, "grille_lamps": true, "chrome": false},
	# Farm tractors on a pulling frame: the Sport classes, after the owner's
	# photos. Each keeps a farm tractor's hood and grille, a model made in
	# Blender (sport_hoods.py), on two rails out to a heavy bumper; behind a
	# roll bar, in a narrow cage or, one, in a farm cab.
	"pull_classic": {"body": SPORT, "hood": "sixties", "hood_height": 1.14, "cab": "roll_bar",
			"cell": "chrome", "rail": "paint", "cab_height": 1.0, "roof": "flat",
			"stack": "single", "fenders": "low", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"pull_low": {"body": SPORT, "hood": "seventies", "hood_height": 1.04, "cab": "roll_bar",
			"cell": "black", "rail": "trim", "cab_height": 0.98, "roof": "flat",
			"stack": "tall", "fenders": "low", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"pull_high": {"body": SPORT, "hood": "boxy", "hood_height": 1.3, "cab": "cage",
			"cell": "black", "rail": "paint", "cab_height": 1.06, "roof": "flat",
			"stack": "fat", "fenders": "low", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"pull_cage": {"body": SPORT, "hood": "modern", "hood_height": 1.2, "cab": "cage",
			"cell": "paint", "rail": "black", "cab_height": 1.06, "roof": "flat",
			"stack": "single", "fenders": "low", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"pull_farm": {"body": SPORT, "hood": "wedge", "hood_height": 1.2, "cab": "roll_bar",
			"cell": "paint", "rail": "grey", "cab_height": 1.0, "roof": "flat",
			"stack": "fat", "fenders": "low", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"pull_nineties": {"body": SPORT, "hood": "nineties", "hood_height": 1.16, "cab": "roll_bar",
			"cell": "chrome", "rail": "black", "cab_height": 1.0, "roof": "flat",
			"stack": "fat", "fenders": "low", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"pull_cab": {"body": SPORT, "hood": "modern", "hood_height": 1.16, "cab": "cab",
			"cell": "black", "rail": "black", "cab_height": 1.05, "roof": "rounded",
			"stack": "single", "fenders": "low", "beacon": true, "roof_lamps": true,
			"grille_lamps": true, "chrome": true},
	# Farm tractors rebuilt for pulling: the Supersport classes, after the
	# owner's photos. Each keeps a farm tractor's hood and grille (the
	# rules' "look of the farm tractor"), closed down to the frame, on the
	# Pro Stock's layout: a full roll cage low between molded fenders, as
	# the class asks, one big stack off the single turbo, polished rear
	# rims and a big weight box with its weights on its sides. The 4.5 t's:
	# an old upright one, a square eighties one, a modern round-nosed one
	# and an angular one on dark, ringed rims.
	"ss_upright": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "ss_upright",
			"bonnet_top_m": 1.75, "bonnet_width_m": 0.9, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "black",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 1.85,
			"stack_top_m": 2.3, "stack_width": 0.95, "fenders": "molded",
			"fender_lamps": true, "rear_end": "model", "weight": "suitcase", "cage": "open",
			"shield": "paint", "nose": "supersport_box", "box_finish": "paint",
			"weights": "paint", "rail": "paint", "rims": "polished", "beacon": false,
			"roof_lamps": false, "grille_lamps": true, "chrome": true},
	"ss_square": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "ss_square",
			"bonnet_top_m": 1.75, "bonnet_width_m": 0.94, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "white",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.25,
			"stack_top_m": 2.3, "stack_width": 1.0, "fenders": "squared",
			"fender_lamps": false, "rear_end": "model", "weight": "suitcase", "cage": "open",
			"shield": "black", "nose": "supersport_box", "box_finish": "black",
			"weights": "black", "rail": "paint", "rims": "polished", "beacon": false,
			"roof_lamps": false, "grille_lamps": true, "chrome": true},
	"ss_modern": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "ss_modern",
			"bonnet_top_m": 1.75, "bonnet_width_m": 0.98, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "black",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 1.8,
			"stack_top_m": 2.28, "stack_width": 1.05, "fenders": "molded",
			"fender_lamps": false, "rear_end": "model", "weight": "round", "cage": "open",
			"shield": "paint", "nose": "supersport_box", "box_finish": "black",
			"weights": "black", "rail": "paint", "rims": "polished", "beacon": false,
			"roof_lamps": false, "grille_lamps": true, "chrome": false},
	"ss_angular": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "ss_angular",
			"bonnet_top_m": 1.75, "bonnet_width_m": 0.98, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "black",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.0,
			"stack_top_m": 2.28, "stack_width": 0.8, "fenders": "molded",
			"fender_lamps": false, "rear_end": "model", "weight": "suitcase", "cage": "open",
			"shield": "black", "nose": "supersport_box", "box_finish": "black",
			"weights": "black", "rail": "paint", "rims": "ringed", "beacon": false,
			"roof_lamps": false, "grille_lamps": true, "chrome": false},
	# The 3.6 t's, on a black frame, their front rims painted: an eighties
	# one with a bright lamp panel, a seventies one with its air cleaner on
	# top, and one with dark windows in its nose and sides.
	"ss_eighties": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "ss_eighties",
			"bonnet_top_m": 1.75, "bonnet_width_m": 0.88, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.2,
			"stack_top_m": 2.36, "stack_width": 0.95, "fenders": "squared",
			"fender_lamps": true, "rear_end": "model", "weight": "suitcase", "cage": "open",
			"shield": "paint", "nose": "supersport_box", "box_finish": "black",
			"weights": "paint", "rail": "black", "rims": "polished", "beacon": false,
			"roof_lamps": false, "grille_lamps": true, "chrome": true},
	"ss_seventies": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "ss_seventies",
			"bonnet_top_m": 1.75, "bonnet_width_m": 0.86, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "black",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.45,
			"stack_top_m": 2.24, "stack_width": 0.8, "fenders": "squared",
			"fender_lamps": false, "rear_end": "model", "weight": "suitcase", "cage": "open",
			"shield": "black", "nose": "supersport_box", "box_finish": "black",
			"weights": "black", "rail": "black", "rims": "deep", "beacon": false,
			"roof_lamps": false, "grille_lamps": true, "chrome": true},
	"ss_glazed": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "ss_glazed",
			"bonnet_top_m": 1.75, "bonnet_width_m": 0.92, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "black",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 1.85,
			"stack_top_m": 2.34, "stack_width": 0.85, "fenders": "molded",
			"fender_lamps": false, "rear_end": "model", "weight": "suitcase", "cage": "open",
			"shield": "paint", "nose": "supersport_box", "box_finish": "black",
			"weights": "black", "rail": "black", "rims": "deep", "beacon": false,
			"roof_lamps": false, "grille_lamps": true, "chrome": false},
	# A low, wide one, falling to its nose, in both classes.
	"ss_low": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "ss_low",
			"bonnet_top_m": 1.7, "bonnet_width_m": 0.96, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "chrome",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.0,
			"stack_top_m": 2.2, "stack_width": 1.1, "fenders": "squared",
			"fender_lamps": true, "rear_end": "model", "weight": "suitcase",
			"shield": "black", "nose": "supersport_box", "box_finish": "paint",
			"weights": "paint", "rail": "black", "rims": "polished", "beacon": false,
			"roof_lamps": false, "grille_lamps": true, "chrome": true},
	# Tractors built for pulling: Pro Stock, after the owner's photos
	# ("layout" "pro_stock", TractorView): a bonnet made in Blender
	# (bonnet_top_m its top above the ground, bonnet_width_m) on a low
	# frame in the paint, the cockpit open between the bonnet's back and
	# the fenders, the driver in a tall cage standing above them, a long
	# stainless weight box low at the nose, polished rims and one big chrome
	# stack (stack_ahead of the rear axle, its top stack_top_m above the
	# ground). The eighties one: a flat sheet over the open V8, chrome bands
	# in its grille, a chrome cage; the square one: tall and square, its
	# grille and lamps upright; the modern one: tall, rounding down in a big
	# curve to its nose.
	"ps_square": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "classic",
			"bonnet_top_m": 1.73, "bonnet_width_m": 0.8, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "chrome",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.35,
			"stack_top_m": 2.26, "fenders": "molded", "rear_end": "model", "shield": "black",
			"nose": "block", "rims": "polished", "beacon": false, "roof_lamps": false,
			"grille_lamps": false, "chrome": true},
	"ps_low": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "modern",
			"bonnet_top_m": 1.7, "bonnet_width_m": 0.88, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 1.75,
			"stack_top_m": 2.22, "fenders": "molded", "rear_end": "model", "shield": "paint",
			"nose": "block", "rims": "polished", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"ps_curved": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "curved",
			"bonnet_top_m": 1.75, "bonnet_width_m": 0.96, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.0,
			"stack_top_m": 2.33, "fenders": "molded", "rear_end": "model", "shield": "paint",
			"nose": "block", "rims": "polished", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": false},
	# The Super Stocks, after the owner's photos: the Pro Stock's layout with
	# a wider bonnet closed over the three turbos, two short wide stacks
	# side by side well forward, a weight box as wide as the front wheels
	# with rounded ends, and a stainless firewall. A round one with a dark
	# nose, an angular one, and a flat, square one from the nineties.
	"st_round": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "round",
			"bonnet_top_m": 1.76, "bonnet_width_m": 1.1, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "black",
			"cab_height": 1.0, "roof": "flat", "stack": "pair", "stack_cut": "slant",
			"stack_ahead": 2.75, "stack_top_m": 2.06, "fenders": "molded", "rear_end": "model",
			"shield": "paint", "nose": "wide_box", "box_finish": "black", "firewall": "stainless",
			"rims": "polished", "beacon": false, "roof_lamps": false, "grille_lamps": true,
			"chrome": false},
	"st_angular": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "angular",
			"bonnet_top_m": 1.75, "bonnet_width_m": 1.12, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "pair", "stack_cut": "slant",
			"stack_ahead": 2.6, "stack_top_m": 2.05, "fenders": "molded", "rear_end": "model",
			"shield": "paint", "nose": "wide_box", "box_finish": "stainless", "firewall": "stainless",
			"rims": "polished", "beacon": false, "roof_lamps": false, "grille_lamps": true,
			"chrome": true},
	"st_nineties": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "nineties",
			"bonnet_top_m": 1.72, "bonnet_width_m": 1.06, "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "pair", "stack_cut": "flat",
			"stack_ahead": 2.8, "stack_top_m": 1.94, "fenders": "molded", "rear_end": "model",
			"shield": "black", "nose": "wide_box", "box_finish": "black", "firewall": "stainless",
			"rims": "polished", "beacon": false, "roof_lamps": false, "grille_lamps": true,
			"chrome": true},
}


# Whether a style draws the pulling tractor's parts (its frame and bumper,
# the discs, the high-backed seat): a Sport or a rebuilt tractor.
static func on_pulling_frame(s: Dictionary) -> bool:
	return s["body"] != FARM


# The style `id`, or the class's usual one when there is none by that name:
# a farm tractor behind a cab, a pulling tractor behind a roll bar
# (`protection`, from the tractor's data).
static func style(id: String, protection: String) -> Dictionary:
	if STYLES.has(id):
		return STYLES[id]
	return STYLES["pull_classic" if protection == "roll_bar" else "farm_classic"]
