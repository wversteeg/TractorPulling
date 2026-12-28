# Who sponsors the game: the companies whose logos hang along the track and
# on the sled, as at a real pull, for every player. They are listed in
# assets/sponsors/sponsors.cfg with their logos beside it (its README says
# how to add one). With none listed there are no boards at all.
#
# A sponsor is a picture and nothing more: nothing is fetched, counted or
# sent.
class_name Sponsors
extends RefCounted

const LIST := "res://assets/sponsors/sponsors.cfg"
# Where a sponsor may be shown.
const TRACK := "track"
const SLED := "sled"
const PLACES: Array[String] = [TRACK, SLED]
# What a sponsor's section may hold.
const KEYS: Array[String] = ["logo", "background", "places"]
# The most of a board's width and height its logo fills.
const LOGO_FILL := Vector2(0.9, 0.8)
const SHADER := preload("res://shaders/sponsor.gdshader")


class Sponsor:
	var name := ""
	var logo: Texture2D = null
	# The board behind the logo.
	var background := Color.WHITE
	var places: Array[String] = []


static var _path := LIST
static var _loaded := false
static var _sponsors: Array[Sponsor] = []


# Every sponsor, in the list's order.
static func all() -> Array[Sponsor]:
	if not _loaded:
		_loaded = true
		_sponsors = read(_path)
	return _sponsors


# The sponsors shown at `place`, in the list's order.
static func at(place: String) -> Array[Sponsor]:
	return all().filter(func(s: Sponsor) -> bool: return s.places.has(place))


# Another list from here on, for the tests and the snapshots; what is
# already built keeps its boards.
static func use(path: String) -> void:
	_path = path
	_loaded = false


# The sponsors in the list at `path`. One that cannot be shown is left out
# with an error naming it: a mistake in the list never stops the game.
static func read(path: String) -> Array[Sponsor]:
	var sponsors: Array[Sponsor] = []
	var list := ConfigFile.new()
	var error := list.load(path)
	if error != OK:
		push_error("cannot read the sponsors in %s: %s" % [path, error_string(error)])
		return sponsors
	for name: String in list.get_sections():
		var problem := problem_with(list, name, path.get_base_dir())
		if not problem.is_empty():
			push_error("%s: [%s]: %s" % [path, name, problem])
			continue
		var sponsor := Sponsor.new()
		sponsor.name = name
		sponsor.logo = load(path.get_base_dir().path_join(str(list.get_value(name, "logo"))))
		sponsor.background = Color.html(str(list.get_value(name, "background", "#ffffff")))
		sponsor.places.assign(list.get_value(name, "places", PLACES))
		sponsors.append(sponsor)
	return sponsors


# What is wrong with a sponsor's section, "" if nothing; the logos are in
# `dir`.
static func problem_with(list: ConfigFile, name: String, dir: String) -> String:
	for key in list.get_section_keys(name):
		if not KEYS.has(key):
			return "there is no \"%s\": only %s" % [key, ", ".join(KEYS)]
	var logo: Variant = list.get_value(name, "logo", "")
	if not logo is String or logo == "":
		return "logo is missing: the picture's file name"
	var file := dir.path_join(logo)
	if not ResourceLoader.exists(file, "Texture2D"):
		return "there is no picture %s" % file
	var background: Variant = list.get_value(name, "background", "#ffffff")
	if not background is String or not Color.html_is_valid(background):
		return "background must be a colour like \"#ffffff\""
	var places: Variant = list.get_value(name, "places", PLACES)
	if not places is Array or (places as Array).is_empty() \
			or not (places as Array).all(func(p: Variant) -> bool: return p in PLACES):
		return "places must name one or more of %s" % ", ".join(PLACES)
	return ""


# The share of a board of `size_m` that a logo of `logo_px` covers, as
# large as fits in LOGO_FILL without stretching it.
static func logo_share(logo_px: Vector2, size_m: Vector2) -> Vector2:
	var fill_m := LOGO_FILL * size_m
	return logo_px * minf(fill_m.x / logo_px.x, fill_m.y / logo_px.y) / size_m


# A board of `size_m` as its mesh: one flat face towards +z with the logo
# upright in its middle.
static func board_mesh(sponsor: Sponsor, size_m: Vector2) -> QuadMesh:
	var material := ShaderMaterial.new()
	material.shader = SHADER
	material.set_shader_parameter("logo", sponsor.logo)
	material.set_shader_parameter("background", sponsor.background)
	material.set_shader_parameter("logo_share", logo_share(sponsor.logo.get_size(), size_m))
	var mesh := QuadMesh.new()
	mesh.size = size_m
	mesh.material = material
	return mesh


# One board of `size_m` on its own.
static func board(sponsor: Sponsor, size_m: Vector2) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.mesh = board_mesh(sponsor, size_m)
	return VenueView.quiet(node)
