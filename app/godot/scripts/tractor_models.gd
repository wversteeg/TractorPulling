# The tractor models a dealer sells (the garage's dealer: data/garages/*,
# by their `style`), as TractorView draws them. For now they only look
# different: each class's tractor pulls the same whatever its model (a
# later version may give them their own engines or weights).
#
# A style is a set of choices on the class's tractor:
# - body: "farm" (a farm tractor's square hood), "pulling" (a pulling
#   tractor's bonnet over a frame out to a bumper) or "rebuilt" (a farm
#   tractor rebuilt for pulling, the Supersport classes': its own hood and
#   grille, as the rules keep them, on a pulling frame with its bumper);
# - hood: the farm hood's shape, "square", "round" (an older one, rounded
#   all over) or "sloped" (a modern one, falling to the nose, lamp strips
#   in the grille);
#   the pulling bonnet's, "round" or "square";
# - hood_height: the hood's or bonnet's height, a share of the usual;
# - cab: "cab" (closed, glass all round), "canopy" (a two-post frame with a
#   roof), "cage" (four posts and a roof, no glass), "open_cage" (four
#   posts, rails and braces, no roof), "cell" (a Supersport driver's roll
#   cage: a narrow cell of arched hoops round the seat), "roll_bar" or
#   "open" (a two-post frame alone);
# - cab_height: the cab's or frame's height, a share of the usual;
# - roof: a cab's or cage's roof, "flat" or "rounded";
# - stack: the exhaust, "single", "twin" (one each side of the hood),
#   "side" (up the cab's front corner), "tall" or "fat" (one big pipe off a
#   pulling turbo). The Sport and Supersport classes allow one turbo, one
#   stage: their tractors have one stack;
# - cell: a cell's tubes, "black", "chrome" or "paint" (the body's);
# - nose: a pulling frame's front, "bumper" (just past the nose), "rack"
#   (a weight rack out ahead of the grille) or "box" (a big weight box in
#   the trim); none on a farm tractor;
# - fenders: "round" (an arc of panels), "flat" (a flat top over the wheel,
#   a modern tractor's), "wide" (an arc wider than the tire) or "short" (a
#   pulling tractor's small arc over the top of the tire, barely wider
#   than it) or "molded" (Pro Stock's: the Blender model
#   assets/models/rear_fender.glb, made by tools/models/rear_fender.py,
#   with a plate behind the seat under them: shield "black" or "paint");
#   the Standard class's farm tractors keep their full fenders;
# - beacon, roof_lamps, grille_lamps, chrome: extras.
# Optional, for tractors built for pulling (Pro Stock's), each its usual
# value when left out:
# - bonnet_model: a bonnet made in Blender (tools/models/bonnets.py) in
#   place of the hood built in code: "modern", "curved" or "classic"
#   (Pro Stock), "round", "angular" or "nineties" (Super Stock; assets/models/bonnet_<name>.glb), fitted to the hood's size (its
#   `hood` shape then unused);
# - hood_reach: how far the hood reaches past the front axle [m] (0.3);
# - hood_width: the hood this much wider (1.0);
# - seat: "low", the driver set down between the rear wheels, the cage
#   from there; usual otherwise;
# - rear_end: "model", the wheelie bar and hitch tower made in Blender
#   (tools/models/rear_end.py); built in code otherwise;
# - stack "huge": one big pipe out of the hood ahead of the cage;
#   stack_ahead: how far ahead of the rear axle it stands [m] (1.4);
# - nose "block": a weight block (the Blender model), its weights on its sides;
#   "wide_box": a Super Stock's (tools/models/super_stock_parts.py), rounded
#   ends outside its weights, in its box_finish: "black", "stainless" or
#   "paint";
# - stack "pair": two short wide pipes side by side, their tops cut
#   (stack_cut) "slant" or "flat";
# - bonnet_bottom_m: the bonnet's bottom, on the frame [m, above the ground];
#   wheel_drop_m, dash_drop_m: the steering wheel and the dash this much
#   lower (the driver as high as ever);
# - firewall "stainless": the housing behind the bonnet, in the paint otherwise.
class_name TractorModels
extends RefCounted

const FARM := "farm"
const PULLING := "pulling"
const REBUILT := "rebuilt"
# How far a Pro Stock's bonnet reaches past the front axle [m]: its weight
# box ahead of it then ends at the class's 4.0 m from the rear axle.
const PRO_STOCK_REACH_M := 0.6

# A Super Stock's low frame [m, its top above the ground]: its bonnet's top
# then stands about as high as its rear tires, for the driver to see the
# track over it.
const SUPER_STOCK_BOTTOM_M := 0.76

# Every style, by its id.
const STYLES := {
	# Farm tractors: the Standard 3.5 t.
	"farm_classic": {"body": FARM, "hood": "square", "hood_height": 1.0, "cab": "cab",
			"cab_height": 1.0, "roof": "flat", "stack": "single", "fenders": "round",
			"beacon": true, "roof_lamps": true, "grille_lamps": false, "chrome": false},
	"farm_vintage": {"body": FARM, "hood": "round", "hood_height": 0.95, "cab": "open",
			"cab_height": 0.95, "roof": "flat", "stack": "tall", "fenders": "round",
			"beacon": false, "roof_lamps": false, "grille_lamps": true, "chrome": true},
	"farm_low": {"body": FARM, "hood": "square", "hood_height": 0.76, "cab": "cab",
			"cab_height": 0.82, "roof": "flat", "stack": "side", "fenders": "flat",
			"beacon": false, "roof_lamps": true, "grille_lamps": false, "chrome": false},
	"farm_high": {"body": FARM, "hood": "square", "hood_height": 1.18, "cab": "cab",
			"cab_height": 1.12, "roof": "rounded", "stack": "twin", "fenders": "wide",
			"beacon": true, "roof_lamps": true, "grille_lamps": false, "chrome": true},
	"farm_modern": {"body": FARM, "hood": "sloped", "hood_height": 1.05, "cab": "cab",
			"cab_height": 1.05, "roof": "rounded", "stack": "side", "fenders": "flat",
			"beacon": true, "roof_lamps": true, "grille_lamps": true, "chrome": false},
	# Pulling tractors: the Sport classes.
	"pull_classic": {"body": PULLING, "hood": "round", "hood_height": 1.0, "cab": "roll_bar",
			"cab_height": 1.0, "roof": "flat", "stack": "single", "fenders": "round",
			"beacon": false, "roof_lamps": false, "grille_lamps": true, "chrome": true},
	"pull_low": {"body": PULLING, "hood": "round", "hood_height": 0.84, "cab": "roll_bar",
			"cab_height": 0.9, "roof": "flat", "stack": "tall", "fenders": "short",
			"beacon": false, "roof_lamps": false, "grille_lamps": true, "chrome": true},
	"pull_high": {"body": PULLING, "hood": "square", "hood_height": 1.16, "cab": "roll_bar",
			"cab_height": 1.08, "roof": "flat", "stack": "fat", "fenders": "short",
			"beacon": false, "roof_lamps": false, "grille_lamps": true, "chrome": true},
	"pull_cage": {"body": PULLING, "hood": "round", "hood_height": 1.0, "cab": "cage",
			"cab_height": 1.0, "roof": "rounded", "stack": "single", "fenders": "wide",
			"beacon": false, "roof_lamps": true, "grille_lamps": true, "chrome": false},
	"pull_farm": {"body": FARM, "hood": "square", "hood_height": 1.0, "cab": "roll_bar",
			"cab_height": 1.0, "roof": "flat", "stack": "tall", "fenders": "round",
			"beacon": false, "roof_lamps": false, "grille_lamps": false, "chrome": true},
	"pull_cab": {"body": PULLING, "hood": "square", "hood_height": 1.05, "cab": "cab",
			"cab_height": 0.95, "roof": "rounded", "stack": "single", "fenders": "flat",
			"beacon": true, "roof_lamps": true, "grille_lamps": true, "chrome": false},
	# Farm tractors rebuilt for pulling: the Supersport classes. Each keeps
	# its maker's hood and grille (the rules' "look of the farm tractor"):
	# an eighties tractor's square one, an older round one, a modern sloped
	# one; no cab but a full roll cage round the seat (a cell of arched
	# hoops), as the class asks; one big stack off the single turbo, and a
	# weight rack or a big weight box out ahead of the grille.
	"ss_square": {"body": REBUILT, "hood": "square", "hood_height": 1.05, "cab": "cell",
			"cell": "black", "cab_height": 1.0, "roof": "flat", "stack": "fat",
			"fenders": "wide", "nose": "rack", "beacon": false, "roof_lamps": false,
			"grille_lamps": false, "chrome": false},
	"ss_round": {"body": REBUILT, "hood": "round", "hood_height": 1.0, "cab": "cell",
			"cell": "chrome", "cab_height": 1.0, "roof": "flat", "stack": "tall",
			"fenders": "round", "nose": "box", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"ss_low": {"body": REBUILT, "hood": "square", "hood_height": 0.84, "cab": "cell",
			"cell": "black", "cab_height": 0.92, "roof": "flat", "stack": "fat",
			"fenders": "short", "nose": "rack", "beacon": false, "roof_lamps": false,
			"grille_lamps": false, "chrome": true},
	"ss_sloped": {"body": REBUILT, "hood": "sloped", "hood_height": 1.05, "cab": "cell",
			"cell": "paint", "cab_height": 1.0, "roof": "flat", "stack": "fat",
			"fenders": "flat", "nose": "box", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": false},
	"ss_high": {"body": REBUILT, "hood": "square", "hood_height": 1.15, "cab": "cell",
			"cell": "chrome", "cab_height": 1.04, "roof": "flat", "stack": "single",
			"fenders": "short", "nose": "box", "beacon": false, "roof_lamps": false,
			"grille_lamps": false, "chrome": true},
	# Tractors built for pulling: Pro Stock, after the owner's photos
	# ("layout" "pro_stock", TractorView): a tall bonnet made in Blender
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
			"bonnet_top_m": 1.88, "bonnet_width_m": 0.8, "hood": "square", "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "chrome",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.35,
			"stack_top_m": 2.45, "fenders": "molded", "rear_end": "model", "shield": "black",
			"nose": "block", "rims": "polished", "beacon": false, "roof_lamps": false,
			"grille_lamps": false, "chrome": true},
	"ps_low": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "modern",
			"bonnet_top_m": 1.82, "bonnet_width_m": 0.88, "hood": "square", "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 1.75,
			"stack_top_m": 2.4, "fenders": "molded", "rear_end": "model", "shield": "paint",
			"nose": "block", "rims": "polished", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": true},
	"ps_curved": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "curved",
			"bonnet_top_m": 1.95, "bonnet_width_m": 0.96, "hood": "square", "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "huge", "stack_ahead": 2.0,
			"stack_top_m": 2.55, "fenders": "molded", "rear_end": "model", "shield": "paint",
			"nose": "block", "rims": "polished", "beacon": false, "roof_lamps": false,
			"grille_lamps": true, "chrome": false},
	# The Super Stocks, after the owner's photos: the Pro Stock's layout with
	# a wider bonnet closed over the three turbos, two short wide stacks
	# side by side well forward, a weight box as wide as the front wheels
	# with rounded ends, and a stainless firewall. A round one with a dark
	# nose, an angular one, and a flat, square one from the nineties.
	"st_round": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "round",
			"bonnet_top_m": 1.76, "bonnet_bottom_m": SUPER_STOCK_BOTTOM_M,
			"wheel_drop_m": 0.15, "dash_drop_m": 0.17, "bonnet_width_m": 1.1, "hood": "square", "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "black",
			"cab_height": 1.0, "roof": "flat", "stack": "pair", "stack_cut": "slant",
			"stack_ahead": 2.75, "stack_top_m": 2.06, "fenders": "molded", "rear_end": "model",
			"shield": "paint", "nose": "wide_box", "box_finish": "black", "firewall": "stainless",
			"rims": "polished", "beacon": false, "roof_lamps": false, "grille_lamps": true,
			"chrome": false},
	"st_angular": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "angular",
			"bonnet_top_m": 1.75, "bonnet_bottom_m": SUPER_STOCK_BOTTOM_M,
			"wheel_drop_m": 0.15, "dash_drop_m": 0.17, "bonnet_width_m": 1.12, "hood": "square", "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "pair", "stack_cut": "slant",
			"stack_ahead": 2.6, "stack_top_m": 2.05, "fenders": "molded", "rear_end": "model",
			"shield": "paint", "nose": "wide_box", "box_finish": "stainless", "firewall": "stainless",
			"rims": "polished", "beacon": false, "roof_lamps": false, "grille_lamps": true,
			"chrome": true},
	"st_nineties": {"body": REBUILT, "layout": "pro_stock", "bonnet_model": "nineties",
			"bonnet_top_m": 1.72, "bonnet_bottom_m": SUPER_STOCK_BOTTOM_M,
			"wheel_drop_m": 0.15, "dash_drop_m": 0.17, "bonnet_width_m": 1.06, "hood": "square", "hood_height": 1.0,
			"hood_reach": PRO_STOCK_REACH_M, "seat": "low", "cab": "cell", "cell": "paint",
			"cab_height": 1.0, "roof": "flat", "stack": "pair", "stack_cut": "flat",
			"stack_ahead": 2.8, "stack_top_m": 1.94, "fenders": "molded", "rear_end": "model",
			"shield": "black", "nose": "wide_box", "box_finish": "black", "firewall": "stainless",
			"rims": "polished", "beacon": false, "roof_lamps": false, "grille_lamps": true,
			"chrome": true},
}


# Whether a style draws the pulling tractor's parts (its frame and bumper,
# the discs, the high-backed seat): a pulling or a rebuilt tractor.
static func on_pulling_frame(s: Dictionary) -> bool:
	return s["body"] != FARM


# The style `id`, or the class's usual one when there is none by that name:
# a farm tractor behind a cab, a pulling tractor behind a roll bar
# (`protection`, from the tractor's data).
static func style(id: String, protection: String) -> Dictionary:
	if STYLES.has(id):
		return STYLES[id]
	return STYLES["pull_classic" if protection == "roll_bar" else "farm_classic"]
