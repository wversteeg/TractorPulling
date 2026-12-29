# Makes the game's icons: the Super Stock as the game draws it, its front
# wheels up and flames out of its stacks, as a sticker with a white edge on
# blue rays and brown soil. Writes res://icons/; run it again after changing
# the tractor or the picture (needs the godot build), under Xvfb if there is
# no display:
#
#   godot --rendering-method gl_compatibility --path app/godot \
#       --script res://tools/make_icons.gd
#
# icon.png is the project's icon (the Windows game's and Google Play's too);
# Android takes the legacy 192 px icon and the adaptive icon's two 432 px
# layers, the background (rays and soil) and the foreground (the tractor),
# whose middle two thirds every launcher's mask keeps. The web export, an
# installable web app, takes 144 px (its manifest) and 180 px (the icon an
# iPhone puts on the home screen), and icon.png for 512 px.
extends SceneTree

enum Layer { BACK = 1, FRONT = 2 }

const BOTH := Layer.BACK | Layer.FRONT
# File, size [px], for an adaptive icon, what is on it.
const JOBS := [
	["res://icons/icon.png", 512, false, BOTH],
	["res://icons/android_192.png", 192, false, BOTH],
	["res://icons/android_background_432.png", 432, true, Layer.BACK],
	["res://icons/android_foreground_432.png", 432, true, Layer.FRONT],
	["res://icons/web_144.png", 144, false, BOTH],
	["res://icons/web_180.png", 180, false, BOTH],
]

# Drawn this large, then scaled down: smooth edges at every size [px]. The
# picture's places below are in these pixels.
const DRAW_PX := 1024
const PHOTO_PX := 1600
# An adaptive icon's layers show the middle 66 % in the launcher's mask, a
# circle on many phones: the tractor smaller there, inside the circle.
const ADAPTIVE_SHARE := 0.66
const IN_CIRCLE := 0.86

# The tractor and where it is seen from [m, degrees].
const TRACTOR := "super_stock"
const CLASS_NAME := "Super Stock"
const STYLE := "st_nineties"
const PAINT := Color(0.85, 0.05, 0.03)
const NOSE_UP_DEG := 13.0
const EYE_M := Vector3(5.6, -2.6, 0.7)
const LOOK_AT_M := Vector3(1.35, 0.0, 1.3)
const VIEW_DEG := 62.0

# The tractor's width in the icon, where its rear tires stand, and its
# flames' foot, behind the bonnet, as a share of its own width and height.
const TRACTOR_WIDTH_PX := 900.0
const TIRES_Y_PX := 890.0
const FLAMES_FOOT := Vector2(0.47, 0.19)
const REAR_TIRE_X := 0.1

const GROUND_Y_PX := 800.0
const RAYS := 14
const RAYS_MIDDLE_PX := Vector2(560.0, 430.0)
const RAY_DARK := Color(0.07, 0.36, 0.74)
const RAY_LIGHT := Color(0.15, 0.52, 0.9)
const GLOW := Color(0.8, 0.94, 1.0, 0.75)
const GLOW_PX := 480.0
const SOIL := Color(0.38, 0.21, 0.1)
const SOIL_DARK := Color(0.29, 0.155, 0.07)
const CLOD := Color(0.25, 0.135, 0.06)
# The flames' colours, from outside in, each with its share of the size.
const FLAMES := [[1.0, Color(0.88, 0.14, 0.03)], [0.76, Color(1.0, 0.5, 0.03)],
		[0.48, Color(1.0, 0.9, 0.42)]]
# A flame's outline round its foot, one wide [1] and one high [1].
const FLAME_SHAPE: Array[Vector2] = [Vector2(-0.22, 0.0), Vector2(-0.46, 0.2), Vector2(-0.5, 0.4),
		Vector2(-0.62, 0.62), Vector2(-0.36, 0.52), Vector2(-0.34, 0.74), Vector2(-0.44, 1.0),
		Vector2(-0.1, 0.8), Vector2(0.06, 0.58), Vector2(0.17, 0.74), Vector2(0.36, 0.42),
		Vector2(0.4, 0.2), Vector2(0.22, 0.0)]
const FLAME_PX := Vector2(300.0, 360.0)
const CLODS := 26
const SEED := 11

const EDGE_PX := 13.0
# The white edge round what is drawn, and its shadow.
const STICKER := "shader_type canvas_item;
uniform float edge_px;
float cover(sampler2D image, vec2 at, vec2 px, float radius) {
	float most = 0.0;
	for (int ring = 1; ring <= 4; ring++) {
		for (int i = 0; i < 32; i++) {
			float turn = float(i) * 0.19635;
			most = max(most, texture(image, at + vec2(cos(turn), sin(turn)) * px * radius * float(ring) / 4.0).a);
		}
	}
	return most;
}
float soft(sampler2D image, vec2 at, vec2 px, float radius) {
	float sum = 0.0;
	for (int ring = 1; ring <= 4; ring++) {
		for (int i = 0; i < 32; i++) {
			float turn = float(i) * 0.19635;
			sum += texture(image, at + vec2(cos(turn), sin(turn)) * px * radius * float(ring) / 4.0).a;
		}
	}
	return sum / 128.0;
}
void fragment() {
	vec4 drawn = texture(TEXTURE, UV);
	float edge = max(cover(TEXTURE, UV, TEXTURE_PIXEL_SIZE, edge_px), drawn.a);
	float shadow = 0.5 * soft(TEXTURE, UV - vec2(6.0, 14.0) * TEXTURE_PIXEL_SIZE, TEXTURE_PIXEL_SIZE, 34.0);
	vec3 colour = drawn.a > 0.0 ? drawn.rgb : vec3(1.0);
	vec3 sticker = mix(vec3(1.0), colour, drawn.a);
	COLOR = vec4(mix(vec3(0.05, 0.03, 0.02), sticker, edge), max(edge, shadow));
}"


# Kept here: a texture made while drawing is gone before it is drawn.
var _glow := _make_glow()


func _initialize() -> void:
	_make.call_deferred()


func _make() -> void:
	var photo := await _photo()
	if photo == null:
		quit(1)
		return
	var failed := false
	for job: Array in JOBS:
		var image := await _draw_icon(photo, job[2], job[3])
		image.resize(job[1], job[1], Image.INTERPOLATE_LANCZOS)
		var error := image.save_png(ProjectSettings.globalize_path(job[0]))
		print("%s: %s" % [job[0], error_string(error)])
		failed = failed or error != OK
	quit(1 if failed else 0)


# The tractor alone, cut to its outline.
func _photo() -> ImageTexture:
	var run := TractorPullRun.new()
	var error: String = run.setup("res://data/tractors/%s.toml" % TRACTOR,
			"res://data/sleds/%s.toml" % TRACTOR, "res://data/tracks/ideal_clay_sand.toml",
			"res://data/controls/easy.toml")
	if not error.is_empty():
		printerr(error)
		return null
	var viewport := _viewport(PHOTO_PX)
	viewport.own_world_3d = true
	viewport.msaa_3d = Viewport.MSAA_4X
	_light(viewport)
	var tractor := TractorView.new()
	tractor.look = TractorLook.for_class(CLASS_NAME, str(run.get_dimensions().get("protection", "")))
	tractor.look.style_id = STYLE
	tractor.look.paint = PAINT
	var pitched := Node3D.new()
	pitched.rotation_degrees.x = NOSE_UP_DEG
	pitched.add_child(tractor)
	viewport.add_child(pitched)
	tractor.build(run.get_dimensions())
	var camera := Camera3D.new()
	viewport.add_child(camera)
	camera.fov = VIEW_DEG
	camera.position = TrackSpace.point(EYE_M.x, EYE_M.y, EYE_M.z)
	camera.look_at(TrackSpace.point(LOOK_AT_M.x, LOOK_AT_M.y, LOOK_AT_M.z))
	camera.current = true
	var image := await _taken(viewport)
	image = image.get_region(image.get_used_rect())
	image.generate_mipmaps()
	return ImageTexture.create_from_image(image)


# Daylight from the front, an orange evening light from the side, and a sky
# for the chrome to reflect.
func _light(viewport: SubViewport) -> void:
	var sky := ProceduralSkyMaterial.new()
	sky.sky_top_color = Color(0.3, 0.4, 0.8)
	sky.sky_horizon_color = Color(1.0, 0.75, 0.4)
	sky.ground_horizon_color = Color(0.9, 0.5, 0.2)
	var environment := Environment.new()
	environment.sky = Sky.new()
	environment.sky.sky_material = sky
	environment.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.ambient_light_color = Color(0.75, 0.8, 1.0)
	environment.ambient_light_energy = 0.75
	var world := WorldEnvironment.new()
	world.environment = environment
	viewport.add_child(world)
	for light: Array in [[Vector3(-35.0, -50.0, 0.0), 1.8, Color(1.0, 0.95, 0.85)],
			[Vector3(-20.0, 120.0, 0.0), 1.6, Color(1.0, 0.6, 0.25)]]:
		var lamp := DirectionalLight3D.new()
		lamp.rotation_degrees = light[0]
		lamp.light_energy = light[1]
		lamp.light_color = light[2]
		viewport.add_child(lamp)


func _draw_icon(photo: ImageTexture, adaptive: bool, layers: int) -> Image:
	var middle := Vector2.ONE * DRAW_PX / 2.0
	var share := ADAPTIVE_SHARE if adaptive else 1.0
	var viewport := _viewport(DRAW_PX)
	if layers & Layer.BACK:
		var back := Node2D.new()
		back.draw.connect(_draw_back.bind(back))
		back.scale = Vector2.ONE * share
		back.position = middle * (1.0 - share)
		viewport.add_child(back)
	if layers & Layer.FRONT:
		if adaptive:
			share *= IN_CIRCLE
		var front := _viewport(DRAW_PX)
		var drawn := Node2D.new()
		drawn.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
		drawn.draw.connect(_draw_front.bind(drawn, photo))
		drawn.scale = Vector2.ONE * share
		drawn.position = middle * (1.0 - share)
		front.add_child(drawn)
		var picture := await _taken(front)
		var sticker := Sprite2D.new()
		sticker.centered = false
		sticker.texture = ImageTexture.create_from_image(picture)
		var material := ShaderMaterial.new()
		material.shader = Shader.new()
		material.shader.code = STICKER
		material.set_shader_parameter("edge_px", EDGE_PX * share)
		sticker.material = material
		viewport.add_child(sticker)
	return await _taken(viewport)


# The rays, the light in their middle and the soil, on past the icon's
# edges: an adaptive icon's background is larger than what shows.
func _draw_back(on: Node2D) -> void:
	var past := float(DRAW_PX)
	on.draw_rect(Rect2(-past, -past, 3.0 * past, 3.0 * past), RAY_DARK)
	for ray in RAYS:
		var turn := TAU * ray / RAYS
		var points := PackedVector2Array([RAYS_MIDDLE_PX])
		for side: float in [turn, turn + PI / RAYS]:
			points.append(RAYS_MIDDLE_PX + Vector2.from_angle(side) * 4.0 * past)
		on.draw_colored_polygon(points, RAY_LIGHT)
	on.draw_texture_rect(_glow, Rect2(RAYS_MIDDLE_PX - Vector2.ONE * GLOW_PX,
			Vector2.ONE * 2.0 * GLOW_PX), false)
	on.draw_rect(Rect2(-past, GROUND_Y_PX, 3.0 * past, 2.0 * past), SOIL)
	for furrow in 6:
		var y := GROUND_Y_PX + 14.0 * pow(furrow + 0.4, 1.7)
		on.draw_line(Vector2(-past, y), Vector2(2.0 * past, y), SOIL_DARK, 5.0 + 2.0 * furrow)


func _make_glow() -> GradientTexture2D:
	var glow := GradientTexture2D.new()
	glow.gradient = Gradient.new()
	glow.gradient.set_color(0, GLOW)
	glow.gradient.set_color(1, Color(GLOW, 0.0))
	glow.fill = GradientTexture2D.FILL_RADIAL
	glow.fill_from = Vector2(0.5, 0.5)
	glow.fill_to = Vector2(1.0, 0.5)
	glow.width = 512
	glow.height = 512
	return glow


func _draw_front(on: Node2D, photo: ImageTexture) -> void:
	var size := photo.get_size() * TRACTOR_WIDTH_PX / photo.get_width()
	var corner := Vector2((DRAW_PX - size.x) / 2.0, TIRES_Y_PX - size.y)
	_draw_flames(on, corner + size * FLAMES_FOOT)
	_draw_clods(on, Vector2(corner.x + size.x * REAR_TIRE_X, TIRES_Y_PX))
	on.draw_texture_rect(photo, Rect2(corner, size), false)


func _draw_flames(on: Node2D, foot: Vector2) -> void:
	var curve := Curve2D.new()
	for i in FLAME_SHAPE.size():
		var before := FLAME_SHAPE[maxi(i - 1, 0)]
		var after := FLAME_SHAPE[mini(i + 1, FLAME_SHAPE.size() - 1)]
		# The tongues' tips stay sharp, the rest is round.
		var tip := FLAME_SHAPE[i].y > before.y and FLAME_SHAPE[i].y > after.y
		var along := Vector2.ZERO if tip else (after - before) / 6.0
		curve.add_point(FLAME_SHAPE[i], -along, along)
	var outline := curve.tessellate(6, 1.0)
	for flame: Array in FLAMES:
		var points := PackedVector2Array()
		for point in outline:
			points.append(foot + Vector2(point.x, -point.y) * FLAME_PX * float(flame[0]))
		on.draw_colored_polygon(points, flame[1])


# The dirt the rear tires throw up behind them.
func _draw_clods(on: Node2D, tire: Vector2) -> void:
	var random := RandomNumberGenerator.new()
	random.seed = SEED
	for clod in CLODS:
		var away := random.randf()
		var turn := deg_to_rad(random.randf_range(205.0, 275.0))
		var middle := tire + Vector2.from_angle(turn) * (150.0 + 330.0 * away)
		var radius := random.randf_range(12.0, 25.0) * (1.15 - 0.5 * away)
		var points := PackedVector2Array()
		for corner in 7:
			points.append(middle + Vector2.from_angle(TAU * corner / 7.0)
					* radius * random.randf_range(0.8, 1.15))
		on.draw_colored_polygon(points, CLOD)


func _viewport(size_px: int) -> SubViewport:
	var viewport := SubViewport.new()
	viewport.size = Vector2i.ONE * size_px
	viewport.transparent_bg = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	root.add_child(viewport)
	return viewport


# What the viewport shows, once drawn; the viewport goes. A few frames: the
# sky's reflections are not there in the first.
func _taken(viewport: SubViewport) -> Image:
	for frame in 8:
		await process_frame
	var image := viewport.get_texture().get_image()
	viewport.queue_free()
	return image
