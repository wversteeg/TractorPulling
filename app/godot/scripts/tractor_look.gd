# How a class's tractors are painted, so the classes look apart at a
# glance: the Standard class's farm tractor in red with a white cab roof,
# the Sport 2.5 t in blue with a white top, the Sport 4.5 t in black and
# gold, the Supersport 3.6 t in white with red trim and rims, the
# Supersport 4.5 t in orange with dark grey trim and rims, Pro Stock in
# green and Super Stock in red, both with silver trim and polished rims. The
# player's tractor wears its class's scheme; the rivals keep the class's
# trim (the top, the rims) in their own paint and numbers.
# The shapes (a cab or a roll bar) come from the tractor's data, not from
# here.
class_name TractorLook
extends RefCounted

# The player's start number, and the rivals' after it.
const PLAYER_NUMBER := "7"
const RIVAL_NUMBERS: Array[String] = ["12", "23", "31", "44"]
# The rivals' paints and their drivers' shirts; those too close to the
# class's own paint are skipped, so no rival looks like the player. No
# green: with the Sport 4.5 t's gold trim it would pass for a maker's
# colours.
const RIVAL_PAINTS: Array[Color] = [Color(0.9, 0.45, 0.1), Color(0.4, 0.16, 0.52),
		Color(0.08, 0.45, 0.45), Color(0.16, 0.3, 0.62), Color(0.72, 0.1, 0.08)]
const RIVAL_SHIRTS: Array[Color] = [Color(0.85, 0.8, 0.2), Color(0.8, 0.8, 0.82),
		Color(0.2, 0.2, 0.22), Color(0.3, 0.55, 0.3)]
# Closer than this to the class's paint (RGB distance), a rival's paint
# would pass for the player's.
const TOO_CLOSE := 0.3
# The darker shade of a paint: louvres and shadowed panels.
const DARKER := 0.4

# The look of a farm tractor (a cab) and of a pulling tractor (a roll bar)
# when the class is not known, as on a scripted run.
const FARM_CLASS := "Standard 3.5 t"
const PULLING_CLASS := "Sport 2.5 t"
const DEFAULT_SMOKE := 0.3

var name := ""
# The body: the hood or bonnet, the fenders; its darker shade.
var paint := Color(0.72, 0.1, 0.08)
var paint_dark := Color(0.45, 0.06, 0.05)
# The trim: a pulling bonnet's top, a farm cab's roof and the hood stripe.
var trim := Color(0.95, 0.95, 0.93)
# The rims; a pulling tractor's rim discs and the ring round them.
var rim := Color(0.93, 0.88, 0.72)
var disc := Color(0.25, 0.26, 0.28)
var ring := Color(0.95, 0.95, 0.93)
var number := PLAYER_NUMBER
var driver_shirt := Color(0.16, 0.26, 0.52)
# The model (TractorModels.STYLES' id), "" for the class's usual tractor.
var style_id := ""
# The models the rivals drive (the class's dealer's styles), each rival
# the next; none: the class's usual tractor.
var rival_styles: Array[String] = []
# The loops made ahead the class's engine sounds from (EngineLoops.ENGINES),
# "" for the sound made as it runs.
var sound := ""
# How much the class smokes, 0 (none: a methanol engine's, the Super
# Stock's) to 1 (the Pro Stock's big black column): the club's farm
# tractors a little grey smoke, each class up a bit more. A class without
# its own look smokes as DEFAULT_SMOKE.
var smoke := DEFAULT_SMOKE


# The schemes by the class's name, as the career names it.
static func schemes() -> Dictionary:
	var standard := TractorLook.new()
	standard.name = "Standard 3.5 t"
	standard.smoke = 0.15
	var sport_2500 := TractorLook.new()
	sport_2500.name = "Sport 2.5 t"
	sport_2500.smoke = 0.3
	sport_2500.paint = Color(0.08, 0.3, 0.72)
	sport_2500.paint_dark = sport_2500.paint.darkened(DARKER)
	sport_2500.rim = Color(0.92, 0.92, 0.94)
	sport_2500.driver_shirt = Color(0.88, 0.88, 0.9)
	var sport_4500 := TractorLook.new()
	sport_4500.name = "Sport 4.5 t"
	sport_4500.smoke = 0.45
	sport_4500.paint = Color(0.07, 0.07, 0.08)
	sport_4500.paint_dark = Color(0.2, 0.2, 0.22)
	sport_4500.trim = Color(0.92, 0.7, 0.15)
	sport_4500.rim = Color(0.92, 0.7, 0.15)
	sport_4500.disc = Color(0.08, 0.08, 0.09)
	sport_4500.ring = sport_4500.trim
	sport_4500.driver_shirt = Color(0.8, 0.12, 0.1)
	var supersport_3600 := TractorLook.new()
	supersport_3600.name = "Supersport 3.6 t"
	supersport_3600.smoke = 0.6
	supersport_3600.paint = Color(0.93, 0.93, 0.91)
	supersport_3600.paint_dark = Color(0.62, 0.62, 0.6)
	supersport_3600.trim = Color(0.78, 0.1, 0.09)
	supersport_3600.rim = Color(0.78, 0.1, 0.09)
	supersport_3600.disc = Color(0.12, 0.12, 0.13)
	supersport_3600.ring = supersport_3600.trim
	supersport_3600.driver_shirt = Color(0.12, 0.12, 0.13)
	# A rebuilt farm tractor until the dealer's model is picked, never the
	# Sport classes' pulling bonnet.
	supersport_3600.style_id = "ss_square"
	var supersport_4500 := TractorLook.new()
	supersport_4500.name = "Supersport 4.5 t"
	supersport_4500.smoke = 0.75
	supersport_4500.paint = Color(0.89, 0.42, 0.08)
	supersport_4500.paint_dark = supersport_4500.paint.darkened(DARKER)
	supersport_4500.trim = Color(0.22, 0.23, 0.25)
	supersport_4500.rim = Color(0.22, 0.23, 0.25)
	supersport_4500.disc = Color(0.1, 0.1, 0.11)
	supersport_4500.ring = supersport_4500.trim
	supersport_4500.driver_shirt = Color(0.92, 0.92, 0.9)
	# The class's biggest rebuilt farm tractors: a modern one's sloping
	# hood until the dealer's model is picked.
	supersport_4500.style_id = "ss_sloped"
	var pro_stock := TractorLook.new()
	pro_stock.name = "Pro Stock"
	pro_stock.smoke = 1.0
	pro_stock.paint = Color(0.12, 0.42, 0.2)
	pro_stock.paint_dark = pro_stock.paint.darkened(DARKER)
	pro_stock.trim = Color(0.78, 0.79, 0.8)
	pro_stock.rim = Color(0.86, 0.87, 0.89)
	pro_stock.disc = Color(0.62, 0.63, 0.66)
	pro_stock.ring = pro_stock.rim
	pro_stock.driver_shirt = Color(0.95, 0.85, 0.2)
	# A tractor built for pulling: its eighties-hood model until the
	# dealer's model is picked.
	pro_stock.style_id = "ps_square"
	pro_stock.sound = EngineLoops.PRO_STOCK
	var super_stock := TractorLook.new()
	super_stock.name = "Super Stock"
	super_stock.smoke = 0.0
	super_stock.paint = Color(0.72, 0.08, 0.1)
	super_stock.paint_dark = super_stock.paint.darkened(DARKER)
	super_stock.trim = Color(0.78, 0.79, 0.8)
	super_stock.rim = Color(0.86, 0.87, 0.89)
	super_stock.disc = Color(0.62, 0.63, 0.66)
	super_stock.ring = super_stock.rim
	super_stock.driver_shirt = Color(0.1, 0.1, 0.11)
	super_stock.style_id = "st_round"
	super_stock.sound = EngineLoops.SUPER_STOCK
	return {standard.name: standard, sport_2500.name: sport_2500, sport_4500.name: sport_4500,
			supersport_3600.name: supersport_3600, supersport_4500.name: supersport_4500,
			pro_stock.name: pro_stock, super_stock.name: super_stock}


# The class's look; for a class without its own (or none named), a farm or
# pulling tractor's by `protection` ("cab" or "roll_bar").
static func for_class(class_label: String, protection: String) -> TractorLook:
	var all := schemes()
	if all.has(class_label):
		return all[class_label]
	return all[PULLING_CLASS if protection == "roll_bar" else FARM_CLASS]


# The `i`th rival's look in this class: the class's trim in the rival's
# own paint, shirt and number.
func rival(i: int) -> TractorLook:
	var paints: Array[Color] = []
	for colour: Color in RIVAL_PAINTS:
		if distance(colour, paint) >= TOO_CLOSE:
			paints.append(colour)
	# Enough left for every bay, each its own (VenueView.RIVAL_BAYS).
	assert(paints.size() >= VenueView.RIVAL_BAYS, "too few rival paints unlike %s" % paint)
	var other := TractorLook.new()
	other.name = name
	other.paint = paints[i % paints.size()]
	other.paint_dark = other.paint.darkened(DARKER)
	other.trim = trim
	other.smoke = smoke
	other.rim = rim
	other.disc = disc
	other.ring = ring
	other.number = RIVAL_NUMBERS[i % RIVAL_NUMBERS.size()]
	other.driver_shirt = RIVAL_SHIRTS[i % RIVAL_SHIRTS.size()]
	# The player's own model left for last, so the parking shows the others.
	var styles := rival_styles.filter(func(id: String) -> bool: return id != style_id)
	other.style_id = styles[i % styles.size()] if not styles.is_empty() else style_id
	return other


# This look painted in `paint` with `trim` (a cab roof, a bonnet top, the
# stripe) and rims in `rim`: the player's colours from the dealer.
func painted(paint_colour: Color, trim_colour: Color, rim_colour: Color) -> TractorLook:
	var out := TractorLook.new()
	out.name = name
	out.paint = paint_colour
	out.paint_dark = paint_colour.darkened(DARKER)
	out.trim = trim_colour
	out.rim = rim_colour
	out.disc = disc
	out.ring = trim_colour
	out.number = number
	out.driver_shirt = driver_shirt
	out.style_id = style_id
	out.smoke = smoke
	out.sound = sound
	return out


# How far apart two paints are (RGB distance).
static func distance(a: Color, b: Color) -> float:
	return Vector3(a.r - b.r, a.g - b.g, a.b - b.b).length()
