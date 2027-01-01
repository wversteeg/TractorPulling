# The pull scene: the main scene with its scripted driver for
# 10 s at a fixed 60 fps, then checks that what is drawn is the run. Exits
# non-zero if a check fails (scripts/godot_test.sh runs it).
#
#   godot --fixed-fps 60 --path app/godot --script res://tests/scene_test.gd
extends SceneTree

# The most a mark's step comes to: STEP_M and up to a frame's travel at
# the pull's speed (60 frames a second, a few metres a second) [m].
const MARK_STEP_MOST_M := 0.27
# The venue finds room for at least this many fields round it.
const FIELDS_AT_LEAST := 8
# Past the lane's edge, the venue's outermost things: the tents beyond the
# return lane, whose far side is about 29 m out (the stands' back rows and
# the banks are nearer) [m]. No field may reach inside it.
const VENUE_PAST_LANE_M := 24.0 + VenueView.RETURN_LANE_M
const FRAMES := 600
const TOLERANCE_M := 1e-4
# Companies that do not exist, and lists of them.
const SPONSORS_DIR := "res://tests/data/sponsors"
# How far ahead at most the track first shows over a Pro or Super Stock's bonnet [m].
const TRACK_IN_SIGHT_M := 20.0
# Their rear tires' heights, unloaded (data/tires/
# pro_stock_radial_rear.toml, super_stock_rear.toml) [m].
const PRO_STOCK_TIRE_M := 1.69
const SUPER_STOCK_TIRE_M := 1.71
# The Supersport classes' (data/tires/).
const SUPERSPORT_TIRE_M := 1.76
# The styles their dealers sell (data/garages/), and how far ahead of the
# rear axle the classes let a tractor reach [m].
const SUPERSPORT_STYLES := {
	"supersport_3600": ["ss_eighties", "ss_seventies", "ss_low", "ss_glazed", "ss_angular"],
	"supersport_4500": ["ss_square", "ss_upright", "ss_low", "ss_modern", "ss_angular"],
}
const REACH_LIMIT_M := 4.0
# The room over the driver's head under a roof at least [m].
const HEADROOM_M := 0.08
# The same under a cage's arches, close over the helmet [m].
const CELL_HEADROOM_M := 0.03
# How far the rear weights hang off the ground at least [m].
const REAR_WEIGHTS_CLEAR_M := 0.2
# How far from the tractor's iron they may hang at most [m].
const BOLTED_WITHIN_M := 0.01
# How far a Pro Stock's bonnet nose stands at least above its weight block.
const NOSE_OVER_BLOCK_M := 0.05

var _pull: Node
var _frames := 0
var _failures := 0


func _initialize() -> void:
	# The project's 16:9 screen, with or without a renderer (headless the
	# window is square, which would narrow the cameras' views).
	root.content_scale_aspect = Window.CONTENT_SCALE_ASPECT_KEEP
	var scene: PackedScene = load("res://scenes/pull.tscn")
	_pull = scene.instantiate()
	_pull.set("autoplay", true)
	root.add_child(_pull)


func _process(_delta: float) -> bool:
	_frames += 1
	if _frames < FRAMES:
		return false
	_check()
	print("scene test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)
	return true


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1


func _check() -> void:
	var run: TractorPullRun = _pull.get("run")
	var s := run.get_snapshot()
	var dimensions := run.get_dimensions()
	_expect(not s.is_empty(), "the run is set up")
	if s.is_empty():
		return
	_expect(float(s["time_s"]) > 9.0, "10 s of frames ran about 10 s of the run: %s" % s["time_s"])
	_expect(float(s["pulled_m"]) > 1.0, "the sled has moved: %s m" % s["pulled_m"])

	var tractor: Node3D = _pull.get("tractor_view")
	var sled: Node3D = _pull.get("sled_view")
	var at_tractor := TrackSpace.point(s["tractor_x_m"], s["tractor_y_m"], 0.0)
	var at_sled := TrackSpace.point(s["sled_x_m"], s["sled_y_m"], 0.0)
	_expect(tractor.position.distance_to(at_tractor) < TOLERANCE_M,
			"the tractor is drawn where the run has it")
	_expect(sled.position.distance_to(at_sled) < TOLERANCE_M,
			"the sled is drawn where the run has it")
	_expect(tractor.position.z < sled.position.z, "the tractor is ahead of the sled (-z)")
	_expect(is_equal_approx(tractor.rotation.y, float(s["tractor_heading_rad"])),
			"the tractor's heading")

	_check_engine_sound()
	_check_smoke()
	_check_warm_up()
	# The box holds a slab for every 500 kg of its mass for the pull, the
	# last a part-slab, as many as fit (14 t); this pull's box shows its own.
	_expect(SledView.weight_count(6000.0) == 12 and SledView.weight_count(1500.0) == 3
			and SledView.weight_count(0.0) == 0 and SledView.weight_count(1.0e5) == 28
			and SledView.weight_count(14000.0) == 28,
			"the weights follow the box's mass")
	var sled_view: SledView = _pull.get("sled_view")
	_expect(sled_view.weights_shown() == SledView.weight_count(float(dimensions["box_mass_kg"])),
			"this pull's box: %d weights for %.0f kg" % [sled_view.weights_shown(),
			float(dimensions["box_mass_kg"])])
	# The last slab a part-slab: every 10 % lighter step the operator takes
	# out of the light class's 2.2 t box shows, though it leaves four slabs.
	_expect(SledView.weight_count(2200.0) == 5 and SledView.weight_count(1980.0) == 4
			and SledView.weight_count(1782.0) == 4, "whole slabs and a part-slab")
	var shown: Array[float] = []
	for mass_kg: float in [2200.0, 1980.0, 1782.0]:
		sled_view.show_box_mass(mass_kg)
		shown.append(float(sled_view.weights_shown() - 1) + sled_view.last_slab_share())
	_expect(is_equal_approx(shown[0], 4.4) and is_equal_approx(shown[1], 3.96)
			and is_equal_approx(shown[2], 3.564), "each lighter step shows: %s" % [shown])
	sled_view.show_box_mass(float(dimensions["box_mass_kg"]))
	# The transport wheels: up for the pull, down once the turn is over and
	# the box runs back; a pull from the line has them up.
	_expect(SledView.transport_wanted({"stage": "pulling"}) == 0.0
			and SledView.transport_wanted({"stage": "taking_up_slack"}) == 0.0
			and SledView.transport_wanted({"stage": "to_the_parking", "chain_hooked": false}) == 1.0
			and SledView.transport_wanted({"stage": "towed_back", "chain_hooked": false}) == 1.0
			and SledView.transport_wanted({"stage": "parked", "chain_hooked": true}) == 0.0,
			"the transport wheels down only to drive back")
	_expect(sled_view.transport == 0.0, "pulling: the transport wheels are up")
	# The class sled holds the pan's back up until the box trips it.
	_expect(is_equal_approx(sled_view.pan_back_lift_m(), SledView.PAN_BACK_LIFT_M),
			"at the start the pan's back is held up: %.3f m" % sled_view.pan_back_lift_m())
	sled_view.call("_show_pan_back", 0.0)
	_expect(is_zero_approx(sled_view.pan_back_lift_m()), "dropped, the pan's back is down")
	sled_view.call("_show_pan_back", 1.0)
	_check_sled_shape(sled_view, dimensions)

	# The chain spans the hitch and the hook: about its length while it pulls.
	var hitch: Vector3 = tractor.call("hitch_position")
	var hook: Vector3 = sled.call("hook_position")
	var chain_m: float = dimensions["chain_length_m"]
	_expect(absf(hitch.distance_to(hook) - chain_m) < 0.1 * chain_m,
			"hitch to hook is the chain's length: %.2f m" % hitch.distance_to(hook))

	# The venue's banner stands at the class's full-pull line, and stays
	# there when a test pull moves the line in force to 110 m; the rest of
	# the venue is not rebuilt.
	var venue: VenueView = _pull.get("venue_view")
	_expect(venue.banner_at_m() == float(dimensions["full_pull_line_m"]),
			"the banner at the full-pull line: %s m" % venue.banner_at_m())
	var parts := venue.get_child_count()
	var first_part := venue.get_child(0).get_instance_id()
	var moved := dimensions.duplicate()
	moved["banner_line_m"] = dimensions["full_pull_line_m"]
	moved["full_pull_line_m"] = 110.0
	venue.build(moved)
	_expect(venue.banner_at_m() == float(dimensions["full_pull_line_m"])
			and venue.get_child_count() == parts
			and venue.get_child(0).get_instance_id() == first_part,
			"the banner stays at 100 m when the line moves, the venue too: %s m"
			% venue.banner_at_m())
	venue.build(dimensions)
	# Another event's track, a wider lane: the venue is built again, with
	# its banner at the line and a working scoreboard.
	var wider := dimensions.duplicate()
	wider["lane_width_m"] = float(dimensions["lane_width_m"]) + 2.0
	venue.build(wider)
	venue.show_distance(12.5)
	var board: Label3D = venue.get("_scoreboard")
	_expect(venue.banner_at_m() == float(dimensions["full_pull_line_m"])
			and venue.get_child_count() == parts
			and venue.get_child(0).get_instance_id() != first_part
			and board != null and board.text.strip_edges() == "12.50 m",
			"a wider lane builds the venue again: %d parts, board %s" % [
			venue.get_child_count(), board.text if board != null else "none"])
	venue.build(dimensions)
	_check_looks(venue, dimensions)
	# The fields round the venue lie above the clay, so none may reach the
	# strip, from the run-up to the overrun, or the stands, banks and tents
	# beside it.
	var length_m: float = dimensions["track_length_m"]
	var clear_half_m := float(dimensions["lane_width_m"]) / 2.0 + VENUE_PAST_LANE_M
	var strip := Rect2(-VenueView.RUN_UP_M, -clear_half_m,
			VenueView.RUN_UP_M + length_m + VenueView.OVERRUN_M, 2.0 * clear_half_m)
	var on_strip := 0
	for field in venue.fields():
		var centre := Vector2(field.x, field.y)
		var nearest := Vector2(clampf(centre.x, strip.position.x, strip.end.x),
				clampf(centre.y, strip.position.y, strip.end.y))
		if nearest.distance_to(centre) < field.z:
			on_strip += 1
	_expect(venue.fields().size() >= FIELDS_AT_LEAST and on_strip == 0,
			"the fields stay off the strip: %d of %d on it" % [on_strip, venue.fields().size()])

	# The sizes the views draw the parts from are there and positive.
	for key: String in ["wheelie_bar_behind_rear_axle_m", "wheelie_bar_tip_height_m",
			"sled_wheel_width_m"]:
		_expect(float(dimensions.get(key, 0.0)) > 0.0, "%s: %s" % [key, dimensions.get(key)])
	_expect(float(dimensions.get("ballast_mass_kg", -1.0)) >= 0.0
			and float(dimensions.get("ballast_position", -1.0)) >= 0.0,
			"the weights: %s kg at %s" % [dimensions.get("ballast_mass_kg"),
			dimensions.get("ballast_position")])

	# The marks the pull left: a rut a tire, a point every 0.2 m of the
	# way, and the band the pan smooths behind the sled.
	var marks: TrackMarks = _pull.get("track_marks")
	var counts := marks.point_counts()
	# Every mark gets a point each time its end has moved STEP_M on, which
	# is a little more than STEP_M (it moves in frames): about the sled's
	# distance in STEP_M to MARK_STEP_MOST_M steps. Half the step would
	# give twice the points.
	var moved_m := float(s["pulled_m"])
	var fewest := int(moved_m / MARK_STEP_MOST_M) - 2
	var most := int(moved_m / TrackMarks.STEP_M) + 2
	_expect(counts.x >= fewest and counts.x <= most and counts.y == counts.x
			and counts.z >= fewest and counts.z <= most,
			"the marks: %s points, %d to %d a mark" % [counts, fewest, most])
	# The knives (the default sled has some) broke clods loose behind it, a
	# few at each of the band's points, none past its points' share.
	var knives := int(dimensions.get("knives", 0))
	_expect(knives == 0 or (marks.clod_count() > counts.z
			and marks.clod_count() <= counts.z * ceili(
				Graphics.particles(TrackMarks.CLODS_PER_POINT) * TrackMarks.ROUGH_CLODS)),
			"the knives' clods: %d on %d band points, %d knives" % [
				marks.clod_count(), counts.z, knives])

	# The weights drawn for their mass at each end, 45 kg each, rounded up so
	# a little weight still shows.
	var view: TractorView = _pull.get("tractor_view")
	for case: Array in [[400.0, 1.0, Vector2i(9, 0)], [400.0, 0.0, Vector2i(0, 9)],
			[100.0, 0.5, Vector2i(2, 2)], [0.0, 0.5, Vector2i(0, 0)],
			# Whole numbers of weights that come out a hair over in doubles.
			[900.0, 0.55, Vector2i(11, 9)], [900.0, 0.45, Vector2i(9, 11)]]:
		var weighted := dimensions.duplicate()
		weighted["ballast_mass_kg"] = case[0]
		weighted["ballast_position"] = case[1]
		view.build(weighted)
		_expect(view.weight_counts() == case[2], "%s kg at %s: %s weights, not %s" % [
				case[0], case[1], view.weight_counts(), case[2]])
	_check_rear_weights(view, dimensions)
	view.build(dimensions)
	# The rev counter's red zone starts at the engine's governed limit:
	# 2400 of a dial to 1.25 × 2200 rpm is the last two of nine ticks; a
	# governor at 0.75 of the rated speed would redden four (0.6 of the dial).
	_expect(view.rev_red_ticks == _red_ticks(dimensions), "the reference engine's red zone: %d ticks"
			% view.rev_red_ticks)
	var low_governor := dimensions.duplicate()
	low_governor["high_idle_omega_rad_s"] = float(dimensions["rated_omega_rad_s"]) * 0.75
	var other := TractorView.new()
	other.build(low_governor)
	_expect(other.rev_red_ticks == 4, "a lower governor reddens more: %d ticks" % other.rev_red_ticks)
	other.free()

	var cameras: Node = _pull.get("cameras")
	var camera: Camera3D = cameras.call("current_camera")
	_expect(camera != null and camera.is_current(), "a camera is current")
	_expect(camera.global_position.distance_to(tractor.global_position) < 50.0,
			"the camera follows the tractor")
	_check_cameras(cameras as CameraRig, tractor as TractorView)
	_check_recovers()
	_check_pulling_look(dimensions)
	_check_class_looks(dimensions)
	_check_flagman()
	_check_people()
	_check_start_official()


# The start's official keeps the same room to the tractor's line: a step
# aside for a sled started left of the middle, a step in for one right of
# it.
func _check_start_official() -> void:
	var official: Flagman = _pull.get("flagman")
	var left_of := func(sled_y_m: float) -> float:
		_pull.call("_show_officials", {"stage": "waiting_for_the_flag", "sled_y_m": sled_y_m,
				"tractor_x_m": 0.0, "flag_progress": 0.0}, 0.0)
		# TrackSpace: Godot's x is minus the left.
		return -official.position.x
	var middle: float = left_of.call(0.0)
	var aside: float = left_of.call(2.0)
	var in_step: float = left_of.call(-1.0)
	left_of.call(0.0)
	_expect(is_equal_approx(aside - middle, 2.0) and is_equal_approx(in_step - middle, -1.0),
			"the start's official steps with the sled's start: %.2f, %.2f, %.2f m"
			% [in_step, middle, aside])


# The triangles of a mesh's coarsest version.
static func _fewest_triangles(mesh: ArrayMesh) -> int:
	var data := RenderingServer.mesh_get_surface(mesh.get_rid(), 0)
	var bytes_each := 2 if int(data["vertex_count"]) <= 65536 else 4
	var fewest := int(data["index_count"]) / 3
	for version: Dictionary in data.get("lods", []):
		fewest = mini(fewest, (version["index_data"] as PackedByteArray).size() / bytes_each / 3)
	return fewest


# Every effect that is hidden or empty until the pull is warmed up as the
# scene is set up (WarmUp), and the specks are gone after that.
func _check_warm_up() -> void:
	var warm_up: WarmUp = _pull.get("warm_up")
	_expect(not warm_up.is_busy() and not warm_up.visible, "warmed up long before now")
	warm_up.begin(_pull)
	_expect(warm_up.is_busy() and warm_up.visible, "a new pull warms up again")
	var warmed := warm_up.materials()
	for emitter: CPUParticles3D in _pull.find_children("*", "CPUParticles3D", true, false):
		_expect(warmed.has(emitter.mesh.surface_get_material(0)) or warmed.has(
				emitter.material_override), "%s is warmed up" % emitter.get_path())
	var on_screen: Node3D = warm_up.get("_on_screen")
	_expect(on_screen.get_child_count() == 0, "no big screen given, none warmed up")
	warm_up.begin(_pull, (_pull.get("venue_view") as VenueView).track_end())
	_expect(on_screen.get_child_count() == warm_up.materials().size(),
			"the big screen's picture is warmed up with the same")
	var tractor: TractorView = _pull.get("tractor_view")
	for flame: StandardMaterial3D in [tractor.get("_flame_outer"), tractor.get("_flame_inner")]:
		_expect(warmed.has(flame), "the flame is warmed up")
	# What has no shape or no copies yet, as the marks before the pull.
	var root := Node3D.new()
	var strip := MeshInstance3D.new()
	strip.mesh = ArrayMesh.new()
	strip.material_override = StandardMaterial3D.new()
	var clods := MultiMeshInstance3D.new()
	clods.multimesh = MultiMesh.new()
	clods.multimesh.mesh = BoxMesh.new()
	clods.multimesh.use_colors = true
	clods.material_override = StandardMaterial3D.new()
	var drawn := Art.instance(BoxMesh.new(), StandardMaterial3D.new())
	for node: Node in [strip, clods, drawn]:
		root.add_child(node)
	_pull.add_child(root)
	warm_up.begin(root)
	warmed = warm_up.materials()
	_expect(warmed.size() == 2 and warmed.has(strip.material_override)
			and warmed.has(clods.material_override),
			"only what is not drawn yet is warmed up: %d" % warmed.size())
	for speck: Node in (warm_up.get("_here") as Node3D).get_children():
		if speck is MultiMeshInstance3D:
			var copies := (speck as MultiMeshInstance3D).multimesh
			_expect(copies.use_colors and not copies.use_custom_data,
					"many copies are warmed up in their own format")
	_pull.remove_child(root)
	root.free()


# A rival's parts joined: far fewer meshes drawn, the same shape, each paint
# once; its weights changed, joined anew; joined twice alike, left alone.
func _check_joined(dimensions: Dictionary) -> void:
	var rival := TractorView.new()
	root.add_child(rival)
	rival.build(dimensions)
	var loose := _drawn_meshes(rival)
	rival.join_parts(dimensions)
	var joined := _drawn_meshes(rival)
	var first := rival.find_child("Joined", true, false)
	_expect(joined * 2 < loose and first != null, "a rival drawn in %d meshes, not %d"
			% [joined, loose])
	# The joined meshes alone, against the parts they stand for.
	var body := first.get_parent() as Node3D
	var parts: Array[Node] = body.find_children("*", "MeshInstance3D", true, false).filter(
			func(part: Node) -> bool: return part.has_meta(Art.JOINED_META))
	var box := _box_within(body, parts)
	var joined_box := _box_within(body, first.get_children())
	_expect(joined_box.position.distance_to(box.position) < 0.001
			and joined_box.end.distance_to(box.end) < 0.001 and box.size.z > 2.0
			and _triangles(first.get_children()) == _triangles(parts),
			"the same shape joined: %s, not %s, %d triangles of %d" % [joined_box, box,
			_triangles(first.get_children()), _triangles(parts)])
	rival.build(dimensions)
	rival.join_parts(dimensions)
	_expect(_drawn_meshes(rival) == joined and rival.find_child("Joined", true, false) == first,
			"joined again for the same, nothing changes")
	var lighter := dimensions.duplicate()
	lighter["ballast_mass_kg"] = 0.0
	rival.build(lighter)
	rival.join_parts(lighter)
	_expect(_drawn_meshes(rival) <= joined and rival.find_children("Joined*", "Node3D", true,
			false).size() == 1, "joined anew for other weights: %d meshes" % _drawn_meshes(rival))
	rival.free()
	# A mirrored part's triangles still face outward.
	var holder := Node3D.new()
	var box_part := Art.box(Vector3.ONE, Color.RED)
	box_part.scale.x = -1.0
	holder.add_child(box_part)
	var arrays := (Art.join(holder).get_child(0) as MeshInstance3D).mesh.surface_get_arrays(0)
	var points: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var indices: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
	var inside_out := 0
	for t in range(0, indices.size(), 3):
		var a := points[indices[t]]
		# Godot's front faces wind clockwise.
		var face := (points[indices[t + 2]] - a).cross(points[indices[t + 1]] - a)
		inside_out += 1 if face.dot(normals[indices[t]]) <= 0.0 \
				or a.dot(normals[indices[t]]) <= 0.0 else 0
	_expect(indices.size() == 36 and inside_out == 0,
			"a mirrored part joined faces outward: %d triangles do not" % inside_out)
	holder.free()


# The box round `parts`' own points, in `space`.
static func _box_within(space: Node3D, parts: Array[Node]) -> AABB:
	var box := AABB()
	var begun := false
	for part: MeshInstance3D in parts:
		var at := space.global_transform.affine_inverse() * part.global_transform
		for i in part.mesh.get_surface_count():
			for point: Vector3 in part.mesh.surface_get_arrays(i)[Mesh.ARRAY_VERTEX]:
				box = box.expand(at * point) if begun else AABB(at * point, Vector3.ZERO)
				begun = true
	return box


static func _triangles(parts: Array[Node]) -> int:
	var count := 0
	for part: MeshInstance3D in parts:
		for i in part.mesh.get_surface_count():
			var arrays := part.mesh.surface_get_arrays(i)
			var corners: int = (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size() \
					if arrays[Mesh.ARRAY_INDEX] == null \
					else (arrays[Mesh.ARRAY_INDEX] as PackedInt32Array).size()
			count += corners / 3
	return count


static func _drawn_meshes(node: Node3D) -> int:
	if not node.visible or node.is_queued_for_deletion():
		return 0
	var part := node as MeshInstance3D
	var count := 1 if part != null and part.mesh != null and part.layers != 0 else 0
	for child in node.get_children():
		if child is Node3D:
			count += _drawn_meshes(child as Node3D)
	return count


# The big screen's live picture: not drawn anew on every frame however slow
# they come, nor while the screen is out of the camera's view.
func _check_screen_redraws(end: TrackEnd) -> void:
	var at := Vector3(0.0, 0.0, -40.0)
	var camera := Camera3D.new()
	root.add_child(camera)
	var before := root.get_camera_3d()
	var face: MeshInstance3D = end.get("_face")
	camera.global_position = face.global_position + Vector3(0.0, 0.0, 30.0)
	camera.look_at(face.global_position)
	camera.make_current()
	end.show_live(at, 1.0)
	var from := end.redraws()
	for i in 20:
		end.show_live(at, 1.0)
	var seen := end.redraws() - from
	camera.look_at(camera.global_position + Vector3(0.0, 0.0, 30.0))
	for i in 20:
		end.show_live(at, 1.0)
	var unseen := end.redraws() - from - seen
	_expect(seen == 20 / TrackEnd.SCREEN_FRAMES_APART and unseen == 0,
			"the big screen redrawn %d times in 20 slow frames, %d out of view" % [seen, unseen])
	camera.free()
	if before != null:
		before.make_current()


# The people's models: each one surface, its slots in the vertex colours,
# standing or seated as tall as the places they are put in need, the crowd's
# light enough for hundreds; the driver's hands on the steering wheel, and
# their head, in a cap or a helmet, left out of their own view.
func _check_people() -> void:
	for seated: bool in [false, true]:
		var models := People.crowd(seated)
		_expect(models.size() == 2, "the crowd's people, two each way")
		for model in models:
			var box := model.get_aabb()
			var triangles := model.surface_get_array_index_len(0) / 3
			var tall_m := 1.78 - (0.42 if seated else 0.0)
			_expect(model.get_surface_count() == 1 and triangles <= 760,
					"one of the crowd: one surface, %d triangles" % triangles)
			_expect(absf(box.position.y) < 0.01 and absf(box.end.y - tall_m) < 0.05,
					"feet on the ground, %.2f m tall: %s" % [tall_m, box])
			_expect(_fewest_triangles(model) >= People.FEWEST_TRIANGLES
					and _fewest_triangles(model) <= triangles / 4,
					"coarser versions for far away, never too coarse: %d of %d triangles"
					% [_fewest_triangles(model), triangles])
			var parts := {}
			for colour: Color in model.surface_get_arrays(0)[Mesh.ARRAY_COLOR]:
				parts[snappedf(colour.a, 0.1)] = true
			_expect(parts.size() == 4, "shirt, skin, trousers and the rest: %s" % [parts.keys()])
	# The main people: boots, and hands with fingers, the official's round the
	# pole of the flag.
	for name: String in ["official", "operator", "driver", "driver_pro"]:
		var boots: Color = People.PARTS["boots"]
		var colours := Array(People.mesh(name).surface_get_arrays(0)[Mesh.ARRAY_COLOR])
		_expect(colours.any(func(c: Color) -> bool:
				return absf(c.r - boots.r) + absf(c.g - boots.g) < 0.01), "%s: boots" % name)
	var fist := People.hand().get_aabb()
	_expect(fist.grow(-0.02).has_point(Vector3.ZERO) and fist.get_longest_axis_size() < 0.16,
			"the official's hand closed round the pole: %s" % fist)
	# A farm tractor and a Sport with the higher wheel, a Supersport and a Pro
	# Stock with the lower one.
	var sleds := {"farm_stock_light": "light_class", "sport_2500": "sport_2500",
			"supersport_4500": "supersport_4500", "pro_stock": "pro_stock"}
	var styles := {"farm_stock_light": "farm_classic", "sport_2500": "pull_classic",
			"supersport_4500": "ss_square", "pro_stock": "ps_square"}
	for id: String in sleds:
		var run := TractorPullRun.new()
		var error := run.setup("res://data/tractors/%s.toml" % id,
				"res://data/sleds/%s.toml" % sleds[id],
				"res://data/tracks/ideal_clay_sand.toml", "")
		_expect(error.is_empty(), "%s set up: %s" % [id, error])
		var view := TractorView.new()
		root.add_child(view)
		view.look.style_id = styles[id]
		view.build(run.get_dimensions())
		var driver: MeshInstance3D = view.find_child("Driver", true, false)
		var rim := _box_of(view._steering_wheel)
		var low_wheel := id in ["supersport_4500", "pro_stock"]
		_expect(driver.mesh == People.mesh("driver_pro" if low_wheel else "driver"),
				"%s: the driver for its steering wheel" % id)
		# The gloves are the only dark part up by the wheel's rim.
		var arrays := driver.mesh.surface_get_arrays(0)
		var hands := [0, 0]
		for i: int in (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size():
			var at: Vector3 = arrays[Mesh.ARRAY_VERTEX][i]
			var colour: Color = arrays[Mesh.ARRAY_COLOR][i]
			var gloves: Color = People.PARTS["gloves"]
			# Kept in 8 bits a channel.
			var gloved := absf(colour.r - gloves.r) + absf(colour.b - gloves.b) < 0.01
			if gloved and rim.grow(0.02).has_point(driver.to_global(at)):
				hands[0 if at.x < 0.0 else 1] += 1
		_expect(hands[0] > 10 and hands[1] > 10, "%s: both hands on the wheel: %s" % [id, hands])
		var helmeted := id != "farm_stock_light"
		var head := driver.find_child("Helmet" if helmeted else "Head", true, false)
		_expect(head != null, "%s: a %s" % [id, "helmet" if helmeted else "cap"])
		var shells := head.find_children("*", "MeshInstance3D", true, false)
		if head is MeshInstance3D:
			shells.append(head)
		_expect(not shells.is_empty() and shells.all(func(m: Node) -> bool:
				return (m as MeshInstance3D).layers == 1 << (People.HELMET_LAYER - 1)),
				"%s: the driver's head left out of their own view" % id)
		view.free()


# The official holds the flag in the hand at the end of the arm, low and
# raised: out to the side and up when low, overhead raised, its cloth
# facing the tractor. In the evening a light wand instead.
func _check_flagman() -> void:
	var official := Flagman.new()
	root.add_child(official)
	official.stand(Vector3.ZERO, Vector3(0.0, 0.0, 10.0))
	var shoulder := official.to_global(People.SHOULDER_M)
	official.show_signal(false, 0.0, false, 0.0)
	var low_hand := official.hand_position()
	var low_tip := official.signal_position()
	_expect(is_equal_approx(low_hand.distance_to(shoulder), People.ARM_M),
			"the flag in the hand, an arm from the shoulder: %s, %s" % [low_hand, shoulder])
	_expect(low_hand.y < shoulder.y and low_tip.y > low_hand.y and low_tip.x > low_hand.x + 0.5,
			"held low, the flag out to the side and up: hand %s, tip %s" % [low_hand, low_tip])
	_expect(absf(official.cloth_normal().dot(Vector3(0.0, 0.0, 1.0))) > 0.95,
			"the cloth faces the tractor: %s" % official.cloth_normal())
	official.show_signal(true, 1.0, true, 0.3)
	var high_hand := official.hand_position()
	var high_tip := official.signal_position()
	_expect(is_equal_approx(high_hand.distance_to(shoulder), People.ARM_M),
			"waved overhead, still in the hand: %s" % high_hand)
	_expect(high_hand.y > 1.9 and high_tip.y > high_hand.y + 0.8,
			"raised, the flag overhead: hand %s, tip %s" % [high_hand, high_tip])
	_expect(absf(official.cloth_normal().dot(Vector3(0.0, 0.0, 1.0))) > 0.95,
			"raised, the cloth still faces the tractor: %s" % official.cloth_normal())
	_expect(official.shown_signal() == "flag" and not official.holds_lamp(), "a flag by day")
	official.use_lamp(true)
	official.show_signal(true, 1.0, false, 0.0)
	var wand_tip := official.signal_position()
	_expect(official.shown_signal() == "lamp" and official.colour_name() == "green"
			and wand_tip.y > official.hand_position().y,
			"in the evening a light wand, held up: %s" % wand_tip)
	_expect(official.lamp_lit(), "the wand lit while it signals")
	official.show_signal(false, 0.0, false, 0.0, false)
	_expect(not official.lamp_lit() and official.colour_name() == "red",
			"no signal yet: the wand dark, not a glowing red stop")
	official.free()


# The rev counter's ticks at or past the engine's high idle.
static func _red_ticks(d: Dictionary) -> int:
	var red_from := float(d["high_idle_omega_rad_s"]) / (float(d["rated_omega_rad_s"])
			* TractorView.REV_COUNTER_HEADROOM)
	var count := 0
	for t in TractorView.DIAL_TICKS:
		if t / float(TractorView.DIAL_TICKS - 1) >= red_from - 1e-6:
			count += 1
	return count


# Each event's look: the first event of the club season is a club event
# in the day; a small pull has no banner and the thinnest crowd; a big one
# the biggest, and a show for a full pull that only it has. The track's
# colour follows its soil: sand paler than clay, wet darker than dry.
func _check_looks(venue: VenueView, dimensions: Dictionary) -> void:
	_expect(venue.look()["size"] == "club" and venue.look()["time"] == "day",
			"the season opens with a club event in the day: %s" % venue.look())
	var people := {}
	var banners := {}
	for size: String in ["small", "club", "big"]:
		venue.set_look({"size": size, "time": "day"})
		venue.build(dimensions)
		people[size] = _people(venue)
		banners[size] = _has_label(venue, "FULL PULL")
		venue.celebrate()
		_expect(venue.show_running() == (size == "big"),
				"a full pull's show at a %s event: %s" % [size, venue.show_running()])
		_expect(venue.cheering_s() == 0.0, "the crowd cheers at a full pull at a %s event" % size)
	_check_solids(venue, dimensions)
	_expect(people["small"] < people["club"] and people["club"] < people["big"],
			"bigger events, bigger crowds: %s" % people)
	_expect(not banners["small"] and banners["club"] and banners["big"],
			"no full-pull banner at a small pull: %s" % banners)
	_check_track_end(venue, dimensions)
	venue.set_look({"time": "nonsense", "size": "huge"})
	_expect(venue.look()["size"] == "club" and venue.look()["time"] == "day"
			and venue.look()["weather"] == "sunny",
			"unknown looks fall back to a sunny club event in the day")
	_check_weather(venue, dimensions)
	_check_crowd()
	_check_joined(dimensions)
	_check_crowd_sound()
	_check_dressing(venue, dimensions)
	_check_sponsors(dimensions)
	_check_life(venue, dimensions)
	var sand := VenueView.track_colours(0.1, 0.1)
	var clay := VenueView.track_colours(0.8, 0.1)
	var wet := VenueView.track_colours(0.8, 0.25)
	_expect(sand[0].get_luminance() > clay[0].get_luminance()
			and wet[0].get_luminance() < clay[0].get_luminance()
			and clay[0].r - clay[0].b > sand[0].r - sand[0].b - 0.05,
			"the track's colour: sand paler, clay redder, wet darker")
	_check_clay(venue, dimensions)
	_check_dirt()
	# Back to the event's own look.
	venue.set_look(_pull.get("event").get_event())
	venue.build(dimensions)


# The venue's life: more people about the bigger the event, walking in the
# pits behind the bays and between the tents past the track's end, and the
# quad riding up and down outside the left fence, clear of the masts and
# the grandstand.
func _check_life(venue: VenueView, dimensions: Dictionary) -> void:
	var lane_m: float = dimensions["lane_width_m"]
	var counts := {}
	for size: String in ["small", "club", "big"]:
		venue.set_look({"size": size, "time": "evening"})
		venue.build(dimensions)
		counts[size] = venue.life().walkers().size()
	var life := venue.life()
	var behind_bays := true
	for place in VenueLife.pit_places(venue.bays(), lane_m):
		for bay in venue.bays():
			# Past the bay's back edge (a bay ends 1 m behind the rear axle).
			behind_bays = behind_bays and -place.y > lane_m / 2.0 + bay.y \
					+ VenueView.BAY_BEHIND_REAR_AXLE_M + 1.0
	var past_pile := true
	for place in VenueLife.tent_places(venue.track_end().tent_spots()):
		past_pile = past_pile and place.x > venue.track_end().pile_at_m().y
	var quad := life.quad()
	var quad_y_m := -quad.position.x
	var masts_m := lane_m / 2.0 + VenueView.FENCE_OUT_M + 1.0
	var poles_m := lane_m / 2.0 + VenueView.STAND_FROM_M - 0.5
	var from := quad.position
	var walker := life.walkers()[0]
	var walker_from := walker.position
	for i in 900:
		life._process(1.0 / 30.0)
	_expect(counts["small"] < counts["club"] and counts["club"] < counts["big"],
			"more people about the bigger the event: %s" % counts)
	_expect(behind_bays and past_pile and life.walkers().size() == counts["big"],
			"people walk behind the bays and at the tents past the pile")
	_expect(quad_y_m - 0.6 > masts_m and quad_y_m + 0.6 < poles_m
			and quad.position.distance_to(from) > 1.0 and walker.position != walker_from,
			"the quad rides between the masts and the grandstand: %.2f m out (masts %.2f, poles %.2f)"
			% [quad_y_m, masts_m, poles_m])


# The sponsors: the game's own list can be shown as it is; what is wrong in a
# list is turned down, naming it; the banners share the track between them,
# clear of the bales and the distance boards and facing the lane; the sled
# has boards on its back and sides; and with no sponsors there is nothing.
func _check_sponsors(dimensions: Dictionary) -> void:
	var shipped := ConfigFile.new()
	_expect(shipped.load(Sponsors.LIST) == OK, "the game's list of sponsors reads")
	for name: String in shipped.get_sections():
		var dir := Sponsors.LIST.get_base_dir()
		var problem := Sponsors.problem_with(shipped, name, dir)
		_expect(problem.is_empty(), "the sponsor %s can be shown: %s" % [name, problem])
		var imported := ConfigFile.new()
		imported.load(dir.path_join(str(shipped.get_value(name, "logo", ""))) + ".import")
		_expect(imported.get_value("params", "mipmaps/generate", false),
				"the logo of %s is imported with mipmaps (assets/sponsors/README.md)" % name)

	var wrong := ConfigFile.new()
	wrong.load(SPONSORS_DIR + "/wrong.cfg")
	for name: String in wrong.get_sections():
		var problem := Sponsors.problem_with(wrong, name, SPONSORS_DIR)
		_expect(problem.is_empty() == (name == "Right"),
				"a sponsor with \"%s\": %s" % [name, problem if problem else "shown"])

	var share := Sponsors.logo_share(Vector2(512, 128), Vector2(4.5, 0.9))
	_expect(is_equal_approx(share.x * 4.5, 4.0 * share.y * 0.9)
			and share.x <= Sponsors.LOGO_FILL.x + 1e-6 and share.y <= Sponsors.LOGO_FILL.y + 1e-6,
			"a logo keeps its shape inside its board: %s of it" % share)

	Sponsors.use(SPONSORS_DIR + "/sponsors.cfg")
	var venue := VenueView.new()
	root.add_child(venue)
	venue.build(dimensions)
	var lane_m: float = dimensions["lane_width_m"]
	var counts: Array[int] = []
	var well_hung := true
	for hung: Array in venue.sponsor_banners().values():
		counts.append(hung.size())
		for at: Transform3D in hung:
			var side := -signf(at.origin.x)
			var out_m := absf(at.origin.x) - lane_m / 2.0 - VenueView.past_lane_m(side)
			var past_board_m := fposmod(-at.origin.z, VenueView.BOARD_EVERY_M)
			well_hung = well_hung and at.basis.z.is_equal_approx(Vector3(side, 0.0, 0.0)) \
					and out_m < VenueView.BALES_OUT_M - VenueView.BALE_SIZE_M.z / 2.0 \
					and is_equal_approx(past_board_m, VenueView.BOARD_EVERY_M / 2.0)
	_expect(counts.size() == 3 and counts.min() >= 6 and counts.max() - counts.min() <= 2,
			"three sponsors share the banners along the track: %s" % [counts])
	_expect(well_hung, "every banner faces the lane before the bales, between two distance boards")
	venue.free()

	var sled := SledView.new()
	sled.build(dimensions)
	var boards := sled.sponsor_boards()
	_expect(boards.size() == 5 and boards[0].position.z > -SledView.rear_of(dimensions)
			and boards[1].get_parent() == boards[3].get_parent() and boards[1].get_parent() != sled,
			"boards on the sled's back, its rear sides and the weight box they ride on: %d"
			% boards.size())
	sled.free()

	Sponsors.use(SPONSORS_DIR + "/none.cfg")
	venue = VenueView.new()
	root.add_child(venue)
	venue.build(dimensions)
	sled = SledView.new()
	sled.build(dimensions)
	_expect(venue.sponsor_banners().is_empty() and sled.sponsor_boards().is_empty(),
			"no sponsors, no boards")
	venue.free()
	sled.free()
	Sponsors.use(Sponsors.LIST)


# The venue dressed: bunting in the class's colours along the fences and
# the stand, flags in them; in the evening the floodlights' beams in the
# haze (from the medium graphics level), and the crowd's cameras flashing
# at sunset and in the evening, none in the day; the big screen's caption.
func _check_dressing(venue: VenueView, dimensions: Dictionary) -> void:
	var blue := Color(0.08, 0.3, 0.72)
	var dressed := VenueView.dress_for(blue)
	var white_class := VenueView.dress_for(Color(0.93, 0.93, 0.91))
	var yellow_class := VenueView.dress_for(Color(0.95, 0.8, 0.1))
	_expect(dressed[0] == blue and dressed[1] == VenueView.DRESS_WHITE
			and dressed[2] == VenueView.DRESS_YELLOW and white_class[1] == VenueView.DRESS_DARK
			and yellow_class[2] == VenueView.DRESS_BLUE,
			"the dress: the class's colour, white or dark, yellow or blue: %s" % [dressed])
	venue.set_look({"size": "club", "time": "day", "dress": blue})
	venue.build(dimensions)
	var pennants := venue.pennants()
	var in_dress := pennants.all(func(c: Color) -> bool: return c in dressed)
	_expect(pennants.size() > 400 and in_dress and pennants.count(blue) > pennants.size() / 4,
			"bunting along the fences and the stand, in the class's colours: %d" % pennants.size())
	_expect(venue.beams().is_empty() and venue.flash_spots().is_empty(),
			"no beams and no flashes in the day")
	var level := Graphics.level
	Graphics.level = Graphics.Level.LOW
	venue.set_look({"size": "club", "time": "evening", "dress": blue})
	venue.build(dimensions)
	var beams := venue.beams()
	var hidden_low := beams.all(func(b: MeshInstance3D) -> bool: return not b.visible)
	venue.set_haze(true)
	var shown := beams.all(func(b: MeshInstance3D) -> bool: return b.visible)
	Graphics.level = level
	venue.set_haze(Graphics.level >= Graphics.Level.MEDIUM)
	# Each beam hangs below its lamp, reaching down towards the ground.
	var downwards := beams.all(func(b: MeshInstance3D) -> bool:
		return b.basis.y.normalized().y > 0.3 and b.position.y < VenueView.FLOODLIGHT_HEIGHT_M)
	var flashes := venue.flash_spots()
	var above_seats := flashes.all(func(at: Vector3) -> bool: return at.y > 0.9)
	_expect(beams.size() >= venue.floodlight_masts().size() and hidden_low and shown and downwards,
			"the evening's beams in the haze, one per lamp, hidden at the low level: %d" % beams.size())
	_expect(flashes.size() > 50 and above_seats,
			"the crowd's cameras flash in the evening: %d" % flashes.size())
	var end := venue.track_end()
	end.show_live(Vector3(0.0, 0.0, -40.0), 1.0, TrackEnd.caption("A. Puller", 42.126))
	var live := end.caption_shown()
	end.show_standings(PackedStringArray())
	_expect(live == "A. Puller   42.13 m" and end.caption_shown().is_empty()
			and TrackEnd.caption("", 7.0) == "7.00 m",
			"the big screen's caption: the puller and the distance, live only: %s" % live)


# The crowd heard: its murmur growing with its excitement, the roar only
# near the line or at a full pull (then fading), louder the bigger the
# event; applause for a pull that got far, more the further; silent behind
# the menus and with the sound off.
func _check_crowd_sound() -> void:
	var club: float = CrowdSound.SIZE_DB["club"]
	var calm := CrowdSound.levels_db(0.0, INF, club)
	var near := CrowdSound.levels_db(1.0, INF, club)
	var full := CrowdSound.levels_db(0.0, 0.0, club)
	var after := CrowdSound.levels_db(0.0, CrowdSound.CHEER_S + CrowdSound.FADE_S, club)
	_expect(near.x > calm.x and calm.y == CrowdSound.SILENT_DB and near.y > calm.y
			and is_equal_approx(full.y, near.y) and after.y == CrowdSound.SILENT_DB
			and CrowdSound.levels_db(0.5, INF, CrowdSound.SIZE_DB["small"]).x
				< CrowdSound.levels_db(0.5, INF, CrowdSound.SIZE_DB["big"]).x,
			"the crowd murmurs, roars near the line and at a full pull: %s %s %s %s"
			% [calm, near, full, after])
	_expect(CrowdSound.applause_db(0.3, club) == CrowdSound.SILENT_DB
			and CrowdSound.applause_db(0.9, club) > CrowdSound.applause_db(0.6, club)
			and CrowdSound.applause_db(0.6, club) > CrowdSound.SILENT_DB
			and _pull.crowd_share({"ending": "out_of_bounds", "distance_m": 90.0}, 100.0) == 0.0
			and is_equal_approx(_pull.crowd_share({"ending": "stopped", "distance_m": 80.0}, 100.0),
				0.8),
			"applause for a pull that got far, none for one put out")
	var crowd := CrowdSound.new()
	root.add_child(crowd)
	crowd.show_heard(1.0, true)
	for i in 30:
		crowd._process(0.1)
	var heard := crowd.heard_levels_db()
	crowd.show_heard(1.0, false)
	for i in 30:
		crowd._process(0.1)
	var menus := crowd.heard_levels_db()
	crowd.enabled = false
	crowd.show_heard(1.0, true)
	for i in 30:
		crowd._process(0.1)
	var off := crowd.heard_levels_db()
	# A full pull: the horn at once, the applause a moment later, both run
	# on under the result; a short pull's applause at once; reset clears.
	crowd.enabled = true
	crowd.show_heard(1.0, true)
	crowd.pull_ended(true, 1.0)
	var horn := crowd.horn.playing
	var full_pending := crowd.applause_pending_db()
	crowd._process(CrowdSound.APPLAUSE_AFTER_S * 0.5)
	var clapping_early := crowd.applause.playing
	crowd.show_heard(1.0, false)
	crowd._process(CrowdSound.APPLAUSE_AFTER_S)
	var under_result := crowd.applause.playing and crowd.heard_levels_db().y > CrowdSound.SILENT_DB
	crowd.reset()
	var cleared := crowd.applause_pending_db() == CrowdSound.SILENT_DB and not crowd.horn.playing
	crowd.show_heard(0.5, true)
	crowd.pull_ended(false, 0.8)
	var short_pending := crowd.applause_pending_db()
	crowd._process(0.01)
	var short_clapping := crowd.applause.playing
	crowd.free()
	_expect(horn and is_equal_approx(full_pending, club + CrowdSound.APPLAUSE_DB)
			and not clapping_early and under_result and cleared
			and is_equal_approx(short_pending, CrowdSound.applause_db(0.8, club)) and short_clapping,
			"a full pull's horn, then applause running on under the result; a short pull's at once")
	_expect(heard.x > CrowdSound.SILENT_DB and heard.y > CrowdSound.SILENT_DB
			and menus == Vector2(CrowdSound.SILENT_DB, CrowdSound.SILENT_DB)
			and off == menus,
			"the crowd heard on the track, not behind the menus nor with the sound off: %s %s %s"
			% [heard, menus, off])
	_expect((_pull.get("crowd_sound") as CrowdSound).is_inside_tree(), "the pull's crowd heard")


# The crowd: jackets on a grey day or in the evening, none in the sun; the
# arms (only they, and both sides) raise from the shoulder for the cheer.
func _check_crowd() -> void:
	_expect(VenueView.jacket_share({"weather": "sunny", "time": "day"}) == 0.0
			and VenueView.jacket_share({"weather": "overcast", "time": "day"}) > 0.5
			and VenueView.jacket_share({"weather": "cloudy", "time": "day"}) > 0.0
			and VenueView.jacket_share({"weather": "sunny", "time": "evening"}) > 0.5,
			"jackets on a grey day and in the evening, T-shirts in the sun")
	_expect(People.crowd_arm(Vector3(0.28, 1.2, 0.0), 1.43, false) == 1.0
			and People.crowd_arm(Vector3(-0.28, 1.2, 0.0), 1.43, false) == -1.0
			and People.crowd_arm(Vector3(0.1, 1.2, 0.0), 1.43, false) == 0.0
			and People.crowd_arm(Vector3(0.1, 0.85, 0.0), 1.43, true) == 1.0
			and People.crowd_arm(Vector3(0.14, 1.6, 0.0), 1.43, true) == 0.0,
			"the crowd's arms and hands raise, the chest and the face not")
	# Every model carries its arms, and no triangle is torn: where its
	# corners raise unalike (part arm, part body or leg), the still ones are
	# at the shoulder, about which the arm turns (a seated person's wrist on
	# the knee, left behind, would not be).
	var armless := 0
	var torn := 0
	for model: ArrayMesh in People.crowd(false) + People.crowd(true):
		var parts := model.surface_get_arrays(0)
		var swing: PackedVector2Array = parts[Mesh.ARRAY_TEX_UV2]
		var shoulders: PackedVector2Array = parts[Mesh.ARRAY_TEX_UV]
		var points: PackedVector3Array = parts[Mesh.ARRAY_VERTEX]
		var indices: PackedInt32Array = parts[Mesh.ARRAY_INDEX]
		var arms := 0
		for weight in swing:
			arms += 1 if absf(weight.x) > 0.5 else 0
		armless += 1 if arms == 0 else 0
		for t in range(0, indices.size(), 3):
			var a := swing[indices[t]].x
			var b := swing[indices[t + 1]].x
			var c := swing[indices[t + 2]].x
			if maxf(absf(a), maxf(absf(b), absf(c))) - minf(absf(a), minf(absf(b), absf(c))) \
					<= 0.5:
				continue
			for k in 3:
				var i := indices[t + k]
				var side := signf(points[i].x) if points[i].x != 0.0 else 1.0
				var shoulder := Vector3(side * People.SHOULDER_M.x, shoulders[i].x, shoulders[i].y)
				if absf(swing[i].x) < 0.5 and points[i].distance_to(shoulder) > 0.2:
					torn += 1
					break
	_expect(armless == 0 and torn == 0,
			"the crowd's models carry their arms (%d without), none torn (%d)" % [armless, torn])


# The officials walk: the legs and the free arm swing with their steps, as
# widely as the pace, and still once they stop; put somewhere far, they are
# not walked there. The hook-man and the unhooking official have nothing in
# hand: the hook-man by the hook while the chain goes on, at his place
# beside the start otherwise; the unhooking official behind the sled as it
# is pulled, at its hook until the chain is off, then back at his place.
# The widest tractor over its rear tires (a Pro Stock's, rear_track_m and
# the section width), and how far clear of them the hook-man stands [m].
const WIDEST_TIRES_M := 2.35
const CLEAR_OF_TIRES_M := 0.3
# About where the sled's front stands, hooked on: this far behind the rear
# axle (_check_sight_behind()).
const SLED_FRONT_BEHIND_M := 3.0


func _check_helpers() -> void:
	_expect(People.walk_swing(Vector3(0.1, 0.1, 0.0)) == Vector2(1.0, 0.0)
			and People.walk_swing(Vector3(-0.1, 0.1, 0.0)) == Vector2(-1.0, 0.0)
			and People.walk_swing(Vector3(0.0, 1.2, 0.0)) == Vector2.ZERO
			and People.walk_swing(Vector3(-0.27, 0.8, 0.05)) == Vector2(0.0, 1.0)
			and People.walk_swing(Vector3(0.0, 0.5, 0.0)).x == 0.0,
			"the legs swing below the hips, the right arm from the shoulder, the chest not")
	var official := Flagman.new()
	root.add_child(official)
	var dt := 1.0 / 60.0
	var swing_most := 0.0
	for i in 60:
		official.stand(Vector3(0.0, 0.0, -Flagman.WALK_M_S * i * dt), Vector3(0.0, 0.0, -100.0))
		official.show_signal(false, 0.0, false, dt)
		swing_most = maxf(swing_most, absf(official.walk_rad()))
	for i in 30:
		official.show_signal(false, 0.0, false, dt)
	var still := absf(official.walk_rad())
	official.stand(Vector3(0.0, 0.0, -20.0), Vector3(0.0, 0.0, -100.0))
	for i in 30:
		official.show_signal(false, 0.0, false, dt)
	_expect(swing_most > 0.6 * Flagman.WALK_SWING_RAD and still < 0.01
			and absf(official.walk_rad()) < 0.01,
			"an official's legs swing as they walk, not standing or put somewhere: %.3f %.3f %.3f"
			% [swing_most, still, official.walk_rad()])
	official.free()
	var hook_man: Flagman = _pull.get("hook_man")
	var unhooker: Flagman = _pull.get("unhooker")
	_expect(hook_man.is_inside_tree() and hook_man.holds_nothing()
			and unhooker.is_inside_tree() and unhooker.holds_nothing()
			and not (_pull.get("flagman") as Flagman).holds_nothing()
			and (hook_man.get("_body_material") as ShaderMaterial).get_shader_parameter("shirt")
				== Flagman.HELPER_SHIRT,
			"the hook-man and the unhooking official at the track, nothing in hand, in orange")
	var hook := Vector2(-3.0, 0.5)
	var home: Vector2 = _pull.hook_man_home(hook, 12.0)
	_expect(home.y < -6.0 and home.x < hook.x
			and absf(_pull.hook_man_target({"stage": "to_the_sled"}, hook, home).y - hook.y)
				> WIDEST_TIRES_M / 2.0 + CLEAR_OF_TIRES_M
			and _pull.hook_man_target({"stage": "taking_up_slack"}, hook, home).distance_to(hook)
				< 2.0
			and _pull.hook_man_target({"stage": "pulling"}, hook, home) == home,
			"the hook-man by the hook while the chain goes on, at his place otherwise")
	var far := Vector2(62.0, 0.3)
	var place: Vector2 = _pull.unhooker_home(100.0, 12.0)
	var unhook: Vector2 = _pull.unhooker_target({"stage": "releasing", "chain_hooked": true},
			far, place)
	# Off the track during the pull: past the lane's edge and the clay
	# beside it (VenueView.CLAY_PAST_LANE_M).
	_expect(is_equal_approx(place.x, 80.0) and -place.y > 6.0 + VenueView.CLAY_PAST_LANE_M
			and _pull.unhooker_target({"stage": "pulling"}, far, place) == place
			and unhook.distance_to(far) < 1.0
			and _pull.unhooker_target({"stage": "releasing", "chain_hooked": false},
				far, place) == place
			and _pull.unhooker_target({"stage": "to_the_parking", "chain_hooked": false},
				far, place) == place,
			"the unhooking official waits beside the track at 80 m, at the hook till the chain is off")
	_expect(_pull.unhooker_pace_m_s({"stage": "pulling"}, 20.0) == _pull.UNHOOKER_WALK_M_S
			and _pull.unhooker_pace_m_s({"stage": "releasing", "chain_hooked": true}, 20.0)
				== _pull.UNHOOKER_RUN_M_S
			and _pull.unhooker_pace_m_s({"stage": "releasing", "chain_hooked": true}, 1.0)
				== _pull.UNHOOKER_WALK_M_S
			and _pull.unhooker_pace_m_s({"stage": "releasing", "chain_hooked": false}, 20.0)
				== _pull.UNHOOKER_WALK_M_S
			and _pull.unhooker_pace_m_s({"stage": "to_the_parking"}, 60.0)
				== _pull.UNHOOKER_WALK_M_S,
			"the unhooking official runs to the stopped sled, walks back")


# The driver moves: the arms (only they) follow the wheel, the hands on its
# rim; the body is pressed back on a launch and settles once the speed is
# steady, swings out of a left turn to the right, and the head nods as the
# chassis pitches and settles again.
func _check_driver_motion(tractor: TractorView) -> void:
	_expect(People.arm_reach(Vector3(0.2, 0.8, 0.1)) == 1.0
			and People.arm_reach(Vector3(0.0, 0.9, -0.3)) == 0.0
			and People.arm_reach(Vector3(0.1, 0.6, -0.2)) == 0.0
			and People.arm_reach(Vector3(0.1, 0.3, 0.0)) == 0.0,
			"only the arms reach for the wheel: the hands, not the chest, belt or legs")
	var material: ShaderMaterial = tractor.get("_driver_material")
	var driver := tractor.find_child("Driver", true, false) as MeshInstance3D
	_expect(material != null and driver != null
			and is_equal_approx(float(material.get_shader_parameter("hands_rad")),
				TractorView.hands_rad((tractor.get("_steering_wheel") as Node3D).rotation.y)),
			"the driver's hands turn with the steering wheel")
	if material == null or driver == null:
		return
	_expect(absf(TractorView.hands_rad(0.1) - 0.1) < 0.001
			and TractorView.hands_rad(3.0) <= TractorView.HANDS_MOST_RAD
			and TractorView.hands_rad(3.0) > 0.7
			and TractorView.hands_rad(-3.0) == -TractorView.hands_rad(3.0),
			"the hands turn with the wheel, then let it slide through")
	_expect(TractorView.body_lean_rad(-0.1, true) == 0.0
			and TractorView.body_lean_rad(0.1, true) == 0.1
			and TractorView.body_lean_rad(-0.1, false) == -0.1,
			"braking tips the body forward, but not into the cab camera")
	# The hands on the wheel's rim: as far from its axis as the rim.
	var centre: Vector3 = material.get_shader_parameter("wheel_centre")
	var axis: Vector3 = material.get_shader_parameter("wheel_axis")
	var arrays := driver.mesh.surface_get_arrays(0)
	var points: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var reaches: PackedVector2Array = arrays[Mesh.ARRAY_TEX_UV]
	# The rim in the driver's own space: the driver is drawn bigger in a
	# Pro Stock (PRO_DRIVER_SCALE).
	var to_driver := (tractor.global_transform.affine_inverse() * driver.global_transform)
	var rim_m := TractorView.WHEEL_RADIUS_M / to_driver.basis.get_scale().x
	# No triangle torn: its corners reach alike (none part arm, part chest
	# or thigh).
	var indices: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
	var torn := 0
	for t in range(0, indices.size(), 3):
		var a := reaches[indices[t]].x
		var b := reaches[indices[t + 1]].x
		var c := reaches[indices[t + 2]].x
		if maxf(a, maxf(b, c)) - minf(a, minf(b, c)) > 0.5:
			torn += 1
	_expect(torn == 0, "no triangle of the driver part arm, part body: %d" % torn)
	# Nothing in trousers reaches (the thighs), in either driver's model.
	var legs := 0
	for model: String in ["driver", "driver_pro"]:
		var parts := People.mesh(model).surface_get_arrays(0)
		var colours: PackedColorArray = parts[Mesh.ARRAY_COLOR]
		var reach: PackedVector2Array = parts[Mesh.ARRAY_TEX_UV]
		for i in colours.size():
			var trousers := is_equal_approx(colours[i].a, People.PARTS["trousers"].a)
			if trousers and reach[i].x > 0.0:
				legs += 1
	_expect(legs == 0, "the driver's legs stay put as the wheel turns: %d" % legs)
	var grip: Vector3 = material.get_shader_parameter("left_grip")
	var grip_out := grip - centre
	_expect(grip.x > 0.0
			and absf((grip_out - axis * grip_out.dot(axis)).length() - rim_m) < 0.05,
			"the left hand's grip on the rim: %s round %s" % [grip, centre])
	# person.gdshader mirrors it for the right hand.
	_expect(absf(centre.x) < 0.001 and absf(axis.x) < 0.001,
			"the wheel straight ahead of the driver: %s, axis %s" % [centre, axis])
	var off_rim := 0
	var hands := 0
	for i in points.size():
		if reaches[i].x > 0.99:
			hands += 1
			var out := points[i] - centre
			var radius_m := (out - axis * out.dot(axis)).length()
			if absf(radius_m - rim_m) > 0.1:
				off_rim += 1
	_expect(hands > 100 and off_rim < hands / 10,
			"the hands on the wheel's rim: %d of %d off it" % [off_rim, hands])
	var s := {"tractor_x_m": 0.0, "tractor_y_m": 0.0, "tractor_heading_rad": 0.0,
			"tractor_pitch_rad": 0.0, "tractor_speed_m_s": 0.0, "steering_rad": 0.0,
			"engine_omega_rad_s": 150.0, "engine_running": true, "throttle": 1.0,
			"rear_left_omega_rad_s": 0.0, "rear_right_omega_rad_s": 0.0, "fuel": 0.5}
	var dt := 1.0 / 60.0
	var lean_most := 0.0
	for i in 60:
		s["tractor_speed_m_s"] = 3.0 * i * dt
		tractor.show_snapshot(s, dt)
		lean_most = maxf(lean_most, tractor.driver_motion().x)
	for i in 120:
		tractor.show_snapshot(s, dt)
	var settled := tractor.driver_motion()
	_expect(lean_most > 0.05 and absf(settled.x) < 0.01,
			"pressed back on the launch, upright again at a steady speed: %.3f, %.3f"
			% [lean_most, settled.x])
	var sway_least := 0.0
	for i in 30:
		s["tractor_heading_rad"] = 0.3 * i * dt
		tractor.show_snapshot(s, dt)
		sway_least = minf(sway_least, tractor.driver_motion().y)
	var nod_most := 0.0
	for i in 10:
		s["tractor_pitch_rad"] = 0.1 * i * i * dt * dt * 60.0
		tractor.show_snapshot(s, dt)
		nod_most = maxf(nod_most, absf(tractor.driver_motion().z))
	for i in 180:
		tractor.show_snapshot(s, dt)
	_expect(sway_least < -0.01, "swung out of a left turn: %.3f" % sway_least)
	_expect(nod_most > 0.02 and absf(tractor.driver_motion().z) < 0.01,
			"the head nods as the chassis pitches, then settles: %.3f, %.3f"
			% [nod_most, tractor.driver_motion().z])
	var neck := People.DRIVER_NECK_M
	_expect(TractorView.driver_head_transform(0.0, 0.0, 0.0).is_equal_approx(
				Transform3D.IDENTITY)
			and (TractorView.driver_head_transform(0.1, 0.0, 0.0) * neck).z < neck.z
			and (TractorView.driver_head_transform(0.0, 0.1, 0.0) * neck).x > neck.x,
			"the head goes with the body: back as it leans back, left as it sways left")


# The weather: read from the event, it covers more of the sky the heavier
# it is, the sun dimmer and its shadows softer, the ambient light fuller
# and the haze thicker; the clouds drawn but on low; the venue reflected in
# the paint at high only.
func _check_weather(venue: VenueView, dimensions: Dictionary) -> void:
	venue.set_look({"weather": "overcast"})
	_expect(venue.look()["weather"] == "overcast", "the event's weather: %s" % venue.look())
	var world := VenueView.environment()
	var sun := DirectionalLight3D.new()
	var lit := {}
	for weather: String in ["sunny", "cloudy", "overcast"]:
		VenueView.light(world, sun, "day", weather)
		var sky := world.environment.sky.sky_material as ShaderMaterial
		lit[weather] = [float(sky.get_shader_parameter("cover")), sun.light_energy,
				sun.shadow_opacity, world.environment.ambient_light_energy,
				world.environment.fog_density]
	for i in 5:
		var rising: bool = i == 0 or i >= 3
		var sunny: float = lit["sunny"][i]
		var cloudy: float = lit["cloudy"][i]
		var overcast: float = lit["overcast"][i]
		_expect(sunny < cloudy and cloudy < overcast if rising
				else sunny > cloudy and cloudy > overcast,
				"the heavier the weather, the more cloud, the less sun: %s" % lit)
	var level := Graphics.level
	for case: Array in [[Graphics.Level.LOW, 0, false], [Graphics.Level.MEDIUM, 4, false],
			[Graphics.Level.HIGH, 5, true]]:
		Graphics.level = case[0]
		VenueView.light(world, sun, "day", "cloudy")
		var octaves: int = (world.environment.sky.sky_material as ShaderMaterial) \
				.get_shader_parameter("octaves")
		venue.set_reflections(Graphics.reflections())
		var probe := venue.reflections()
		_expect(octaves == case[1] and (probe != null) == case[2],
				"the sky's clouds and the reflections at level %d: %d, %s"
				% [case[0], octaves, probe])
		if probe != null:
			# Only the venue's own things in its picture, not the tractor.
			var tractor_view: Node3D = _pull.get("tractor_view")
			var tractor_mesh := tractor_view.find_children("*", "MeshInstance3D", true, false)
			var venue_mesh := venue.find_children("*", "MultiMeshInstance3D", true, false)
			_expect(probe.cull_mask & 1 == 0 and not venue_mesh.is_empty()
					and (venue_mesh[0] as VisualInstance3D).get_layer_mask_value(
						VenueView.REFLECTED_LAYER)
					and not tractor_mesh.is_empty()
					and not (tractor_mesh[0] as VisualInstance3D).get_layer_mask_value(
						VenueView.REFLECTED_LAYER),
					"the reflections take the venue but not the tractor")
	Graphics.level = level
	venue.set_reflections(Graphics.reflections())
	world.free()
	sun.free()


# What the tractor stops against is what is drawn: at each size of event the
# people stand on a solid, all solids clear of the lane, the parking and the
# way back, and few enough with the rivals beside them; the sled as long and
# as wide as it is drawn.
func _check_solids(venue: VenueView, dimensions: Dictionary) -> void:
	var lane_m: float = dimensions["lane_width_m"]
	for size: String in ["small", "club", "big"]:
		venue.set_look({"size": size, "time": "day"})
		venue.build(dimensions)
		var solids := venue.solids()
		_expect(solids.size() + VenueView.RIVAL_BAYS <= 8, "%s: %d solids" % [size, solids.size()])
		var rects: Array[Rect2] = []
		for solid in solids:
			var sides := Vector2(solid["length_m"], solid["width_m"])
			rects.append(Rect2(Vector2(solid["x_m"], solid["y_m"]) - sides / 2.0, sides))
		var clear := Rect2(-100.0, -lane_m / 2.0 - 5.0, 300.0, lane_m + 10.0)
		_expect(rects.all(func(r: Rect2) -> bool: return not r.intersects(clear)),
				"%s: solids out of the lane: %s" % [size, rects])
		for bay in venue.bays():
			var at := Vector2(bay.x, -(lane_m / 2.0 + bay.y))
			_expect(rects.all(func(r: Rect2) -> bool: return not r.has_point(at)),
					"%s: a bay clear of the solids: %s" % [size, at])
		var people := venue.crowd_places().size()
		var inside := venue.crowd_places().filter(func(at: Vector2) -> bool:
				return rects.any(func(r: Rect2) -> bool: return r.grow(0.1).has_point(at))).size()
		_expect(people > 0 and inside == people,
				"%s: %d of %d people behind something solid" % [size, inside, people])
	_expect(is_equal_approx(dimensions["sled_length_m"], SledView.LENGTH_M)
			and is_equal_approx(dimensions["sled_width_m"], SledView.WIDTH_M),
			"the sled as solid as it is drawn")


# The rear tires' dirt: none while the tread grips, thrown faster the
# more it slips, no faster than the most; the dust from a dry track as the
# tractor rolls, none from a wet one. The sled raises dust alone.
func _check_dirt() -> void:
	var spray := DirtSpray.new()
	root.add_child(spray)
	var shades := VenueView.track_colours(0.5, 0.1)
	spray.set_soil(shades, 0.1)
	spray.show_tread(0.1, 2.0)
	var gripping := spray.throwing()
	var rolling_dust := spray.raises_dust()
	spray.show_tread(2.0, 2.0)
	var slow_m_s := spray.throw_speed_m_s()
	spray.show_tread(8.0, 2.0)
	var fast_m_s := spray.throw_speed_m_s()
	spray.show_tread(100.0, 2.0)
	var fastest_m_s := spray.throw_speed_m_s()
	spray.set_soil(shades, DirtSpray.DUST_GONE_MOISTURE)
	spray.show_tread(8.0, 2.0)
	var wet_dust := spray.raises_dust()
	# The sled's plate 1.2 m behind: the clods land short of it, and the
	# throw moves with the tractor.
	spray.set_room_m(1.2)
	spray.set_soil(shades, 0.1)
	spray.show_tread(100.0, 2.0)
	var caught_m_s := spray.throw_speed_m_s()
	var range_m := caught_m_s * caught_m_s * sin(2.0 * DirtSpray.THROW_ANGLE_RAD) \
			/ DirtSpray.GRAVITY_M_S2
	var hooked_moves := spray.moves_with_tractor()
	var lifetime_hooked: float = (spray.get("_dust") as CPUParticles3D).lifetime
	spray.set_room_m(1.1)
	var lifetime_held: float = (spray.get("_dust") as CPUParticles3D).lifetime
	# Unhooked: back in the world, thrown as freely as ever.
	spray.set_room_m(INF)
	spray.show_tread(100.0, 2.0)
	var freed := not spray.moves_with_tractor() \
			and is_equal_approx(spray.throw_speed_m_s(), DirtSpray.THROW_FASTEST_M_S)
	_expect(hooked_moves and caught_m_s < DirtSpray.THROW_FASTEST_M_S
			and range_m <= 1.2 - DirtSpray.ROOM_MARGIN_M + 1e-6 and freed
			and lifetime_hooked == lifetime_held
			and TractorView.dirt_room_m(1.5, true) == 1.5
			and is_inf(TractorView.dirt_room_m(1.5, false))
			and is_inf(TractorView.dirt_room_m(-2.0, true)),
			"the hooked sled's plate catches the throw: %.1f m/s, landing %.2f m back" % [
				caught_m_s, range_m])
	spray.free()
	_expect(not gripping and rolling_dust and slow_m_s > 0.0 and fast_m_s > slow_m_s
			and is_equal_approx(fastest_m_s, DirtSpray.THROW_FASTEST_M_S) and not wet_dust,
			"the dirt thrown at %.1f, %.1f, %.1f m/s; dust rolling %s, on a wet track %s" % [
				slow_m_s, fast_m_s, fastest_m_s, rolling_dust, wet_dust])
	var sled := DirtSpray.new(true)
	root.add_child(sled)
	sled.set_soil(shades, 0.1)
	sled.show_tread(0.0, 3.0)
	_expect(sled.raises_dust() and not sled.throwing() and sled.clod_amount() == 0,
			"the sled raises dust, throws no clods")
	sled.free()


# The prepared clay: the track's shader from the medium graphics level up
# (its shades and moisture), a plain texture at low; a windrow of loose
# dirt along both edges of every piece. The marks in the track's shades:
# the ruts darker than its dark one, sand's paler than clay's.
func _check_clay(venue: VenueView, dimensions: Dictionary) -> void:
	var level := Graphics.level
	for case: Array in [[Graphics.Level.LOW, "small"], [Graphics.Level.MEDIUM, "club"]]:
		Graphics.level = case[0]
		venue.set_look({"size": case[1], "time": "day",
				"track": {"clay_fraction": 0.8, "moisture": 0.25}})
		venue.build(dimensions)
		var pieces := venue.find_children("Clay*", "MeshInstance3D", false, false)
		var windrows := venue.find_children("Windrow*", "MeshInstance3D", false, false)
		var surface: Material = (pieces[0] as MeshInstance3D).material_override if not pieces.is_empty() \
				else null
		var shaded: bool = surface is ShaderMaterial \
				and is_equal_approx(float((surface as ShaderMaterial).get_shader_parameter(
					"moisture")), 0.25) \
				and (surface as ShaderMaterial).get_shader_parameter("dark") \
					== VenueView.track_colours(0.8, 0.25)[0]
		_expect(not pieces.is_empty() and windrows.size() == 2 * pieces.size()
				and (shaded if case[0] == Graphics.Level.MEDIUM
					else surface is StandardMaterial3D),
				"the clay at graphics %d: %d pieces, %d windrows, %s" % [
					case[0], pieces.size(), windrows.size(), surface])
	Graphics.level = level
	var marks := TrackMarks.new()
	var sandy := dimensions.duplicate()
	sandy["clay_fraction"] = 0.1
	sandy["moisture"] = 0.1
	marks.build(sandy)
	var sand := marks.colours()
	var claylike := dimensions.duplicate()
	claylike["clay_fraction"] = 0.8
	marks.build(claylike)
	var clay := marks.colours()
	var smooth := claylike.duplicate()
	smooth["knives"] = 0
	marks.build(smooth)
	var smoothed := marks.colours()
	marks.free()
	_expect(clay[0].get_luminance() < VenueView.track_colours(0.8, 0.15)[0].get_luminance()
			and sand[0].get_luminance() > clay[0].get_luminance()
			and clay[1].get_luminance() > clay[0].get_luminance(),
			"the marks in the track's shades: %s on sand, %s on clay" % [sand, clay])
	_expect(int(claylike.get("knives", 0)) == 0
			or smoothed[1].get_luminance() > clay[1].get_luminance(),
			"behind knives the band loosened, darker than a pan's smoothed one: %s, %s" % [
				clay[1], smoothed[1]])
	_check_rough_furrows(claylike)


# The knives leave the band rougher the more power the chain puts into the
# sled: a light farm class's pull calm, a Pro Stock's at full power rough
# (darker, more and bigger clods), the same model for every class.
func _check_rough_furrows(dimensions: Dictionary) -> void:
	var ploughed := dimensions.duplicate()
	ploughed["knives"] = maxi(int(dimensions.get("knives", 0)), 6)
	var results := []
	# A farm tractor's pull (25 kN at 1.5 m/s), a Pro Stock's (60 kN at 12 m/s).
	for pull: Vector2 in [Vector2(25000.0, 1.5), Vector2(60000.0, 12.0)]:
		var marks := TrackMarks.new()
		marks.build(ploughed)
		for i in 100:
			var x_m := 0.25 * i
			marks.show_snapshot({"tractor_x_m": x_m + 8.0, "tractor_y_m": 0.0,
				"tractor_heading_rad": 0.0, "sled_x_m": x_m, "sled_y_m": 0.0,
				"sled_heading_rad": 0.0, "chain_tension_n": pull.x, "sled_speed_m_s": pull.y})
		results.append([marks.clod_count(), marks.biggest_clod_m(), marks.band_shade()])
		marks.free()
	var calm: Array = results[0]
	var rough: Array = results[1]
	_expect(TrackMarks.roughness({"chain_tension_n": 25000.0, "sled_speed_m_s": 1.5}) == 0.0
			and TrackMarks.roughness({"chain_tension_n": 60000.0, "sled_speed_m_s": 12.0}) == 1.0
			# Halfway between calm and roughest, half rough.
			and is_equal_approx(TrackMarks.roughness({"chain_tension_n": 28000.0,
				"sled_speed_m_s": 10.0}), 0.5)
			and calm[2] == 1.0 and rough[2] < calm[2] and rough[0] > calm[0]
			and rough[1] > TrackMarks.CLOD_LARGEST_M and calm[1] <= TrackMarks.CLOD_LARGEST_M,
			"a Pro Stock's pull leaves the furrows rougher than a farm tractor's: %s, %s"
			% [rough, calm])


# Past the track's end: a pile of dirt across the track from 130 to 140 m
# (on a 100 m track), a box trailer and pop-up tents behind it, at a club
# or big event a generator, a big screen and more tents too. The screen
# follows the tractor during the run and shows the standings after it. At
# sunset a few floodlights stand along the track and by the berm; in the
# evening many more, past the 120 m mark, by the berm, over the parking and
# a lamp post behind each rival's bay.
func _check_track_end(venue: VenueView, dimensions: Dictionary) -> void:
	var length_m := float(dimensions["track_length_m"])
	for size: String in ["small", "club", "big"]:
		venue.set_look({"size": size, "time": "day"})
		venue.build(dimensions)
		var end := venue.track_end()
		_expect(end != null and end.pile_at_m() == Vector2(length_m + 30.0, length_m + 40.0),
				"the pile at the track's end at a %s event: %s" % [size, end.pile_at_m()])
		# The tractor drives over the pile it sees.
		var pile := end.pile()
		var drawn: AABB = (end.get_node("Pile") as MeshInstance3D).get_aabb()
		_expect(is_equal_approx(drawn.size.y, pile["height_m"])
				and is_equal_approx(drawn.size.z, pile["length_m"])
				and is_equal_approx(drawn.size.x, pile["ridge_m"] + 2.0 * pile["end_m"])
				and is_equal_approx(pile["x_m"], length_m + 35.0),
				"%s event: the pile %s drawn as %s" % [size, pile, drawn])
		_expect(end.trailer_count() == (1 if size == "small" else 2)
				and end.has_screen() == (size != "small")
				and end.tent_count() == {"small": 2, "club": 3, "big": 4}[size],
				"%s event: %d trailers, screen %s, %d tents" % [size, end.trailer_count(),
				end.has_screen(), end.tent_count()])
		_expect(venue.floodlight_masts().is_empty(), "no floodlights in the day")
	var end := venue.track_end()
	venue.show_screen_live(TrackSpace.point(40.0, 0.0, 0.0), 1.0)
	_check_screen_redraws(end)
	_expect(end.screen_mode() == "live", "the screen follows the run: %s" % end.screen_mode())
	var rows: Array[PackedStringArray] = [PackedStringArray(["1.", "Henk", "96.20 m", "20"]),
			PackedStringArray(["2.", "You", "95.10 m", "17"])]
	venue.show_screen_standings(rows)
	_expect(end.screen_mode() == "standings" and end.screen_lines().size() == 2
			and end.screen_lines()[0].contains("Henk") and end.screen_lines()[0].contains("96.20 m"),
			"the screen shows the standings after the run: %s" % end.screen_lines())
	venue.set_look({"size": "club", "time": "sunset"})
	venue.set_parking_layout(0)
	venue.build(dimensions)
	var sunset_gap_m := _mast_gap_m(venue, length_m)
	_expect(is_equal_approx(sunset_gap_m, VenueView.FLOODLIGHTS["sunset"]["every_m"])
			and _parking_mast_count(venue, dimensions) == 0 and venue.rival_lights().is_empty(),
			"a few floodlights at sunset, %.0f m apart, none over the parking: %s"
			% [sunset_gap_m, venue.floodlight_masts()])
	venue.set_look({"size": "club", "time": "evening"})
	venue.build(dimensions)
	var evening_gap_m := _mast_gap_m(venue, length_m)
	_expect(is_equal_approx(evening_gap_m, VenueView.FLOODLIGHTS["evening"]["every_m"])
			and evening_gap_m < sunset_gap_m,
			"the evening's floodlights closer together than at sunset: %.0f m, %.0f m"
			% [evening_gap_m, sunset_gap_m])
	var past_120 := false
	for mast in venue.floodlight_masts():
		past_120 = past_120 or mast.x >= length_m + 20.0 + 1.0
	_expect(past_120 and _parking_mast_count(venue, dimensions)
			== VenueView.PARKING_LIGHTS_X_M.size(),
			"evening lights past 120 m and over the parking: %s" % [venue.floodlight_masts()])
	_check_floodlight_reach(venue, dimensions)
	var pile := venue.track_end().pile_at_m()
	var at_berm := 0
	for mast in venue.floodlight_masts():
		at_berm += 1 if mast.x > pile.x and mast.x < pile.y else 0
	_expect(at_berm == 2, "a floodlight either side of the berm: %s" % [venue.floodlight_masts()])
	var posts := venue.rival_lights()
	var rivals := venue.rival_bays()
	var by_each := posts.size() == rivals.size()
	for i in mini(posts.size(), rivals.size()):
		by_each = by_each and is_equal_approx(posts[i].x, rivals[i].x) \
				and posts[i].y < -(float(dimensions["lane_width_m"]) / 2.0 + rivals[i].y)
	_expect(by_each and rivals.size() == VenueView.RIVAL_BAYS,
			"a lamp post behind each rival's bay: %s, bays %s" % [posts, rivals])
	_check_parking_ground(venue, dimensions)
	_check_lit_grass(venue, dimensions)
	_check_clay_under_the_sled(venue, dimensions)


# The clay reaches behind the start line past the sled's rear: the whole
# sled stands on the dirt.
func _check_clay_under_the_sled(venue: VenueView, dimensions: Dictionary) -> void:
	var width_m := float(dimensions["lane_width_m"]) + 2.0 * VenueView.CLAY_PAST_LANE_M
	var behind_m := -INF
	for node: Node in venue.find_children("*", "MeshInstance3D", true, false):
		var mesh := node as MeshInstance3D
		var plane := mesh.mesh as PlaneMesh
		if plane != null and is_equal_approx(plane.size.x, width_m):
			# Godot's z is minus the way down the track (TrackSpace).
			behind_m = maxf(behind_m, mesh.position.z + plane.size.y / 2.0)
	var sled_m := float(dimensions["hook_ahead_of_wheels_m"]) - SledView.rear_of(dimensions)
	_expect(behind_m > sled_m, "the clay %.1f m behind the start, the sled %.1f m"
			% [behind_m, sled_m])


# Under the floodlights the grass is laid in pieces over the field (the
# phone lights a mesh with only its nearest 8 lights, so the field's one
# plane stays black), round the track and the parking, and the crowd's bank
# beside the track is in pieces too: no dark patches.
func _check_lit_grass(venue: VenueView, dimensions: Dictionary) -> void:
	var lane_m := float(dimensions["lane_width_m"])
	var pieces := venue.find_children("LitGrass*", "MeshInstance3D", true, false)
	var covered := Rect2()
	for piece: Node in pieces:
		var mesh := piece as MeshInstance3D
		var size: Vector2 = (mesh.mesh as PlaneMesh).size
		var rect := Rect2(Vector2(mesh.position.x, mesh.position.z) - size / 2.0, size)
		covered = rect if covered.size == Vector2.ZERO else covered.merge(rect)
	# The parking's far corner behind the start line, in Godot's x and z.
	var parking := TrackSpace.point(-VenueView.RUN_UP_M,
			-(lane_m / 2.0 + VenueView.PARKING_FROM_LANE_M.y), 0.0)
	_expect(pieces.size() > 4 and covered.has_point(Vector2(parking.x, parking.z))
			and covered.has_point(Vector2.ZERO),
			"the grass under the floodlights in pieces, round the parking: %d over %s"
			% [pieces.size(), covered])
	var banks := 0
	var short := true
	for box: Node in venue.find_children("*", "MeshInstance3D", true, false):
		var mesh := (box as MeshInstance3D).mesh as BoxMesh
		if mesh != null and is_equal_approx(mesh.size.x, VenueView.BANK_DEPTH_M) \
				and is_equal_approx(mesh.size.y, VenueView.BANK_HEIGHT_M):
			banks += 1
			short = short and mesh.size.z <= VenueView.CLAY_PIECE_M + 0.01
	_expect(banks > 1 and short, "the crowd's bank in pieces: %d" % banks)


# The parking's ground, gravel or grass, is laid in small pieces, so the
# phone's renderer lights each with the parking's own lights (it lights a
# mesh with only its nearest 8): in the evening it is lit, not black under
# the lit tractors. A bay's lamp reaches its bay only.
func _check_parking_ground(venue: VenueView, dimensions: Dictionary) -> void:
	for layout in VenueView.PARKINGS.size():
		venue.set_parking_layout(layout)
		venue.build(dimensions)
		var pieces := venue.find_children("*ParkingGround*", "MeshInstance3D", true, false)
		var small := pieces.size() >= 4
		for piece: Node in pieces:
			var size: Vector2 = ((piece as MeshInstance3D).mesh as PlaneMesh).size
			small = small and size.x <= VenueView.PARKING_PIECE_M + 0.01 \
					and size.y <= VenueView.PARKING_PIECE_M + 0.01
		_expect(small, "the parking's ground (%s) in small pieces: %d" % [
				VenueView.PARKINGS[layout]["ground"], pieces.size()])
	var reach := INF
	for light: Node in venue.find_children("*", "SpotLight3D", true, false):
		var spot := light as SpotLight3D
		if spot.global_position.y < VenueView.RIVAL_LIGHT_HEIGHT_M + 0.5:
			reach = minf(reach, spot.spot_range)
	_expect(is_equal_approx(reach, VenueView.RIVAL_LIGHT_RANGE_M),
			"a bay's lamp reaches its bay: %.0f m" % reach)


# The masts along the track's left side stand this far apart (the smallest
# gap up to 120 m, so not the pair past the end) [m].
func _mast_gap_m(venue: VenueView, length_m: float) -> float:
	var xs: Array[float] = []
	for mast in venue.floodlight_masts():
		if mast.y > 0.0 and mast.x <= length_m + 20.0:
			xs.append(mast.x)
	xs.sort()
	var gap_m := INF
	for i in range(1, xs.size()):
		gap_m = minf(gap_m, xs[i] - xs[i - 1])
	return gap_m


# How many masts stand where the parking's do, beyond its far edge (the
# track's own first one, at the fence, stands nearer).
func _parking_mast_count(venue: VenueView, dimensions: Dictionary) -> int:
	var count := 0
	for mast in venue.floodlight_masts():
		count += 1 if mast.x < -5.0 and mast.y < -float(dimensions["lane_width_m"]) / 2.0 \
				- VenueView.PARKING_FROM_LANE_M.y - VenueView.PARKING_LIGHTS_OUT_M + 0.1 else 0
	return count


# Each floodlight along the track lights its own side's crowd at the fence
# and the grass and fence across the track, not only the clay. This is the
# beam's geometry (angle and reach) only: whether a renderer, with its
# limit of lights per mesh, lights the long crowd and grass meshes is seen
# in the screenshots (tests/snapshots.gd), not here.
func _check_floodlight_reach(venue: VenueView, dimensions: Dictionary) -> void:
	var half_lane_m := float(dimensions["lane_width_m"]) / 2.0
	var length_m := float(dimensions["track_length_m"])
	var spots := 0
	var reach := true
	for child in venue.get_children():
		var spot := child as SpotLight3D
		if spot == null:
			continue
		var at := spot.global_position
		# Back from TrackSpace: x down the track, y to the left.
		var x_m := -at.z
		var side := signf(-at.x)
		if x_m > length_m + VenueView.END_LIGHTS_PAST_M - 1.0:
			continue
		spots += 1
		var fence_m := half_lane_m + VenueView.FENCE_OUT_M
		var crowd := TrackSpace.point(x_m, side * (fence_m + VenueView.past_lane_m(side) + 1.0), 1.5)
		var across := TrackSpace.point(x_m, -side * (fence_m + VenueView.past_lane_m(-side)), 0.5)
		var axis := -spot.global_basis.z
		for target: Vector3 in [crowd, across]:
			var to := target - at
			reach = reach and rad_to_deg(axis.angle_to(to)) <= spot.spot_angle \
					and to.length() <= spot.spot_range
	_expect(spots > 0 and reach,
			"the floodlights light the crowd and the far side too (%d along the track)" % spots)


# The rear weights where pullers bolt them: behind the axle, under the belly
# and just ahead of the rear wheels; never on or in the rear tires, nor
# near the ground.
func _check_rear_weights(view: TractorView, d: Dictionary) -> void:
	var heavy := d.duplicate()
	heavy["ballast_mass_kg"] = 1000.0
	heavy["ballast_position"] = 0.0
	view.build(heavy)
	var tires: Array[AABB] = []
	for tire: Node in view.find_children("Tire", "Node3D", true, false):
		tires.append(_box_of(tire))
	_expect(tires.size() == 4, "four tires: %d" % tires.size())
	var axle_z := _box_of(view._rear_left).get_center().z
	# What the weights bolt to: the engine's or a Pro Stock's frame's sides,
	# the gearbox's or that frame's bottom.
	var framed := view.find_child("ProFrame", true, false)
	var engine := view.find_child("EngineBlock", true, false)
	if engine == null:
		# A farm tractor's engine model: the pads on it for the weights.
		engine = view.find_child("WeightMount", true, false)
	var sides := _box_of(framed if framed != null else engine)
	var belly := _box_of(framed if framed != null else view.find_child("Gearbox", true, false))
	var places := Vector3i.ZERO
	for weight: Node in view.rear_weights_node().get_children():
		if weight.is_queued_for_deletion() or weight.has_meta("bracket"):
			continue
		for plate: Node in weight.get_children():
			var box := _box_of(plate)
			_expect(tires.all(func(tire: AABB) -> bool: return not tire.intersects(box)),
					"%s: a rear weight clear of the tires: %s" % [view.look.style_id, box])
			_expect(box.position.y > REAR_WEIGHTS_CLEAR_M,
					"%s: a rear weight off the ground: %.2f m" % [view.look.style_id, box.position.y])
		# Along the track is -z (TrackSpace.point).
		if _box_of(weight).position.z > axle_z:
			places.x += 1
		elif weight.get_child_count() == 1:
			places.y += 1
			if places.y == 1:
				var top_m := _box_of(weight).end.y
				_expect(absf(top_m - belly.position.y) < BOLTED_WITHIN_M,
						"%s: the belly weights against it: %.3f m, its bottom %.3f m" % [
						view.look.style_id, top_m, belly.position.y])
		else:
			places.z += 1
			if places.z == 1:
				var left := _box_of(weight.get_child(0))
				_expect(absf(left.end.x - sides.position.x) < BOLTED_WITHIN_M
						or absf(left.position.x - sides.end.x) < BOLTED_WITHIN_M,
						"%s: the side weights against it: %s, %s" % [
						view.look.style_id, left, sides])
	_expect(places == Vector3i(4, 4, 4),
			"%s: weights behind the axle, under the belly, ahead of the wheels: %s" % [
			view.look.style_id, places])
	view.build(d)


# A tractor behind a roll bar (the Sport classes) is drawn as a pulling
# tractor, one with a cab as a farm tractor: the run's tractor here is the
# farm one. The pulling tractor gets its own parts, and its front weights
# hang ahead of its bumper, not inside it.
func _check_pulling_look(dimensions: Dictionary) -> void:
	var farm: TractorView = _pull.get("tractor_view")
	_expect(not farm.pulling_look(), "the farm tractor drawn as one")
	_expect(dimensions.get("rear_tire_tread", "") == "farm",
			"the farm tractor's tires drawn as farm tires: %s" % dimensions.get("rear_tire_tread"))
	_expect(farm.find_child("Hood", true, false) != null, "the farm tractor's hood")
	_expect(farm.find_child("SportFrame", true, false) == null, "no pulling frame on a farm tractor")
	var pulling := TractorView.new()
	root.add_child(pulling)
	var d := dimensions.duplicate()
	d["protection"] = "roll_bar"
	d["ballast_position"] = 1.0
	pulling.build(d)
	_expect(pulling.pulling_look(), "a roll-bar tractor drawn as a pulling tractor")
	for part: String in ["ModelBonnet", "Bumper", "SportFrame", "SportEngine", "RollBar",
			"DashColumn", "Helmet"]:
		_expect(pulling.find_child(part, true, false) != null, "the pulling tractor's %s" % part)
	_expect(pulling.find_child("RimDisc", true, false) == null, "no flat disc over a deep rim")
	_expect(pulling.weight_counts().x > 0, "the weights forward hang on the pulling tractor")
	var painted := pulling.front_weights_node().get_children().filter(
			func(plate: Node) -> bool: return not plate.is_queued_for_deletion())
	var back := d.duplicate()
	back["ballast_position"] = 0.0
	pulling.build(back)
	for weight: Node in pulling.rear_weights_node().get_children():
		if not weight.is_queued_for_deletion() and not weight.has_meta("bracket"):
			painted.append_array(weight.get_children())
	_expect(painted.size() > pulling.weight_counts().y - 1 and painted.all(
			func(plate: Node) -> bool:
				var paint := _slot_material(plate, "weight")
				return paint != null and paint.albedo_color in [pulling.look.paint,
						pulling.look.paint_dark]),
			"a Sport tractor's weights in its paint, front and rear")
	# Every model but the rebuilt ones', whose own tractors are checked with
	# them.
	var own_style: String = pulling.look.style_id
	for id: String in TractorModels.STYLES:
		if TractorModels.STYLES[id].get("layout", "") != "pro_stock":
			pulling.look.style_id = id
			_check_rear_weights(pulling, d)
	pulling.look.style_id = own_style
	pulling.build(d)
	var bumper := pulling.find_child("Bumper", true, false) as Node3D
	var weights := pulling.front_weights_position()
	# Along the track is -z (TrackSpace.point).
	var bumper_front_m := -bumper.global_position.z + TractorView.BUMPER_DEPTH_M / 2.0
	_expect(-weights.z > bumper_front_m,
			"the front weights ahead of the bumper (%.2f m, bumper to %.2f m)" % [
			-weights.z, bumper_front_m])
	_expect(pulling.find_children("*", "Label3D", true, false).is_empty(),
			"no race number on a pulling tractor")
	pulling.free()
	# The tread as fitted: a puller tire's many low bars, a farm tire's
	# few tall lugs, one cut for pulling between.
	var rebuilt := TractorView.new()
	root.add_child(rebuilt)
	rebuilt.look.style_id = "ss_eighties"
	rebuilt.build(d)
	_expect(not rebuilt.cab_camera().get_cull_mask_value(People.HELMET_LAYER),
			"the cab camera, inside the helmet, leaves it out")
	var lugs := {}
	for tread: String in ["puller", "cut", "farm"]:
		d["rear_tire_tread"] = tread
		rebuilt.build(d)
		lugs[tread] = rebuilt.rear_lug_count()
	d["rear_tire_tread"] = "radial"
	rebuilt.build(d)
	lugs["radial"] = rebuilt.rear_lug_count()
	_expect(lugs["puller"] > lugs["cut"] and lugs["cut"] > lugs["farm"] and lugs["farm"] > 0
			and lugs["radial"] > lugs["puller"], "the tread drawn as fitted: %s" % lugs)
	rebuilt.free()
	# A Pro Stock: the driver low between the rear wheels, the hood
	# reaching further past the front axle, one huge stack, and a flame
	# out of it only from an engine that big pulling hard.
	var pro := TractorView.new()
	root.add_child(pro)
	pro.look.style_id = "ps_square"
	d["max_net_power_w"] = 1.85e6
	pro.build(d)
	_check_front_axle(pro, "the Pro Stock")
	_check_cockpit(pro, "the Pro Stock", "racing")
	var cockpit := pro.find_child("LowCockpit", true, false) as Node3D
	_expect(cockpit != null and cockpit.position.y < 0.0
			and cockpit.find_child("Helmet", true, false) != null
			and pro.cab_camera().get_parent() == cockpit,
			"the Pro Stock's driver, seat and cell dropped low, the cab camera with them")
	var nose := pro.find_child("Bumper", true, false) as Node3D
	_expect(-nose.global_position.z > bumper_front_m,
			"the Pro Stock's longer hood and frame reach further than a Sport tractor's")
	# Its front weight block the Blender model: the box, its front plate,
	# handle, posts and lip, each a mesh.
	_expect(nose.find_children("*", "MeshInstance3D", true, false).size() >= 4,
			"the Pro Stock's weight block, the model with its front plate and handle")
	# Its frame, the model, low: from between the rear tires (narrower than
	# their gap), into the weight box, up to the bonnet's bottom; the
	# box low, its top under the bonnet's bottom; the cockpit ahead of the
	# rear axle, open between the fenders and the bonnet's back.
	var frame := pro.find_child("ProFrame", true, false) as Node3D
	var frame_box := _box_of(frame)
	var block_box := _box_of(nose)
	var bonnet_box := _box_of(pro.find_child("ModelBonnet", true, false))
	var rear_r := float(d["rear_tire_radius_m"])
	var ground_y := pro.global_position.y
	var between_m := float(d["rear_track_m"]) - float(d["rear_tire_width_m"])
	_expect(frame != null and -frame_box.end.z < rear_r
			and frame_box.size.x < between_m
			and -frame_box.position.z >= -block_box.end.z - 0.01
			and frame_box.position.y - ground_y < float(d["front_tire_radius_m"]) + 0.05
			and absf(frame_box.end.y - bonnet_box.position.y) < 0.02,
			"the Pro Stock's frame low, from between the rear tires into the weight box: %s" % [
			frame_box])
	_expect(block_box.end.y < bonnet_box.position.y + 0.01
			and block_box.position.y - ground_y < float(d["front_tire_radius_m"]) + 0.05,
			"the Pro Stock's weight box low, under its bonnet: %s, %s" % [
			block_box, bonnet_box])
	var fender_front_m := -_box_of(pro.find_child("MoldedFenderLeft", true, false)).position.z
	_expect(-cockpit.global_position.z > 0.2
			and -bonnet_box.end.z > fender_front_m + 0.2,
			"the Pro Stock's cockpit ahead of the axle, open from the fenders (%.2f m) to the "
			% fender_front_m + "bonnet (%.2f m)" % -bonnet_box.end.z)
	_expect(pro.find_children("Rim", "", true, false).size() == 4,
			"the Pro Stock's polished rims, the models, on all four wheels")
	for path: String in [TractorView.REAR_RIM, TractorView.FRONT_RIM,
			TractorView.FARM_REAR_RIM, TractorView.FARM_FRONT_RIM,
			TractorView.SPORT_PART % "rim_rear", TractorView.SPORT_PART % "rim_front"]:
		var through := _see_through(path)
		_expect(through == 0, "%s is closed from both sides: %d lines of sight through it"
				% [path.get_file(), through])
	# The steering column straight into the housing behind the bonnet; the
	# driver drawn bigger, the cab camera at his eyes.
	var housing_box := _box_of(pro.find_child("DashHousing", true, false))
	var column_box := _box_of(pro.find_child("SteeringColumn", true, false))
	_expect(housing_box.size.y > 0.5 and column_box.position.z < housing_box.end.z
			and column_box.end.z > housing_box.end.z,
			"the Pro Stock's steering column into its housing: %s, %s" % [column_box, housing_box])
	# From the cab camera the driver looks over the dash and the bonnet's
	# front down the track, and over the wheel's rim at both dials.
	var eye := pro.cab_camera().global_position
	var dash_box := _box_of(pro.find_child("Dashboard", true, false))
	var over_bonnet := _sightline_y(eye, Vector2(bonnet_box.position.z, bonnet_box.end.y),
			dash_box.position.z)
	_expect(dash_box.end.y < over_bonnet,
			"the Pro Stock's dash (top %.2f m) under the sightline over the bonnet (%.2f m)" % [
			dash_box.end.y, over_bonnet])
	var dials := pro.find_child("Dashboard", true, false).find_children("*Dial", "", true, false)
	_expect(dials.size() == 2, "the Pro Stock's two dials: %d" % dials.size())
	for dial: Node in dials:
		var over_m := _wheel_over_line_m(pro, dial)
		_expect(over_m < 0.0,
				"the Pro Stock's wheel under the sightline to a dial: %.3f m over it" % over_m)
	# The plate behind the seat, the model: between the tires, up under the
	# fenders, behind the cage's back hoop (covering it, the cage not
	# through it).
	var shield := pro.find_child("RearShield", true, false)
	var shield_box := AABB()
	var meshes := [] if shield == null else shield.find_children("*", "MeshInstance3D", true, false)
	for i in meshes.size():
		var mesh := meshes[i] as MeshInstance3D
		var part := mesh.global_transform * mesh.get_aabb()
		shield_box = part if i == 0 else shield_box.merge(part)
	# The axle where the body rests, on its tires squashed under their share.
	var axle_y := pro.global_position.y + float(d["rear_axle_rest_height_m"])
	# The fenders reach back over it: their back end behind its back face.
	var fender := pro.find_child("MoldedFenderLeft", true, false)
	var fender_back_z := -INF
	for node: Node in ([] if fender == null else fender.find_children("*", "MeshInstance3D", true,
			false)):
		var mesh := node as MeshInstance3D
		fender_back_z = maxf(fender_back_z, (mesh.global_transform * mesh.get_aabb()).end.z)
	var cage_back_z := _box_of(pro.find_child("Cell", true, false)).end.z
	_expect(meshes.size() >= 3 and shield_box.end.y > axle_y + 0.8 * float(d["rear_tire_radius_m"])
			and shield_box.size.x < float(d["rear_track_m"]) - float(d["rear_tire_width_m"])
			and shield != null and _sheet_front_z(shield) > cage_back_z
			and shield_box.end.z < fender_back_z
			and shield_box.end.y >= axle_y + pro.fender_underside_m(
					pro.global_position.z - shield_box.end.z),
			"the plate behind the Pro Stock's seat: between the tires, up under the fenders, "
			+ "behind the cage: %s" % shield_box)
	# Its cage wide, out to the fenders' inner decks, and clear of the
	# tires; its wheelie bar and hitch tower the models, reaching back.
	var cell := pro.find_child("Cell", true, false)
	var cell_box := AABB()
	var cell_meshes := [] if cell == null else cell.find_children("*", "MeshInstance3D", true, false)
	for i in cell_meshes.size():
		var mesh := cell_meshes[i] as MeshInstance3D
		var part := mesh.global_transform * mesh.get_aabb()
		cell_box = part if i == 0 else cell_box.merge(part)
	var tire_inside_m := float(d["rear_track_m"]) / 2.0 - float(d["rear_tire_width_m"]) / 2.0
	var tire_w_m := float(d["rear_tire_width_m"])
	var widened_m := tire_inside_m - TractorView.MOLDED_FENDER_INSIDE_TIRE_M * tire_w_m \
			/ TractorView.MOLDED_FENDER_TIRE_WIDTH_M - TractorView.CELL_CLEAR_OF_FENDER_M
	_expect(widened_m > TractorView.CELL_HALF_WIDTH_M + 0.01
			and cell_box.size.x / 2.0 > widened_m + TractorView.ROLL_BAR_TUBE_M / 2.0 - 0.005
			and cell_box.end.x - pro.global_position.x < tire_inside_m,
			"the Pro Stock's cage widened to %.2f m between the tires: %.2f m, their inside %.2f m" % [
			widened_m, cell_box.size.x / 2.0, tire_inside_m])
	for part_name: String in ["WheelieBar", "HitchTower"]:
		var part := pro.find_child(part_name, true, false) as Node3D
		_expect(part != null and part.find_children("*", "MeshInstance3D", true, false).size() > 0
				and part.global_position.z > pro.global_position.z,
				"the Pro Stock's %s, the model, behind the axle" % part_name)
	# The tires drawn squashed by what they carry: at rest as at rest, more
	# under the pull's weight on the rear, the body sagging onto them and
	# pitching up as the front lightens; a front in the air round.
	var rest_rear_m := float(d["rear_tire_rest_deflection_m"])
	var level_rad := pro._body.rotation.x
	pro._show_squash({"rear_tire_deflection_m": rest_rear_m + 0.03,
			"front_tire_deflection_m": 0.0})
	pro._process(0.0)
	var rear_squash: Dictionary = pro._squashed.filter(
			func(t: Dictionary) -> bool: return t["rear"])[0]
	var front_squash: Dictionary = pro._squashed.filter(
			func(t: Dictionary) -> bool: return not t["rear"])[0]
	_expect(rest_rear_m > 0.0 and pro._squashed.size() == 4
			and is_equal_approx(pro._body.position.y, float(d["rear_axle_rest_height_m"]) - 0.03)
			and pro._body.rotation.x > level_rad
			and is_equal_approx(float((rear_squash["material"] as ShaderMaterial)
					.get_shader_parameter("deflection_m")), rest_rear_m + 0.03)
			and float((front_squash["material"] as ShaderMaterial)
					.get_shader_parameter("deflection_m")) == 0.0,
			"the Pro Stock's tires squashed by their loads, the body sagging onto them")
	pro._show_squash({})
	pro._body.rotation.x = level_rad
	# Its weights hung on the box's sides as dark plates, both sides, its
	# front clear.
	var plates := pro.front_weights_node().get_children().filter(
			func(p: Node) -> bool: return not p.is_queued_for_deletion())
	var box_middle_x := block_box.get_center().x
	var left := 0
	var right := 0
	var beside := true
	for p: Node in plates:
		var at := (p as Node3D).global_position
		if at.x > block_box.end.x:
			right += 1
		if at.x < block_box.position.x:
			left += 1
		var plate_box := _box_of(p)
		beside = beside and plate_box.size.x < plate_box.size.z \
				and absf(at.x - box_middle_x) > block_box.size.x / 2.0 \
				and at.z > block_box.position.z and at.z < block_box.end.z
	_expect(plates.size() >= 2 and left > 0 and right > 0 and beside,
			"the Pro Stock's weights hung on the box's sides: %d" % plates.size())
	# The stack out of the hood ahead of the cage, each model's where it
	# has it; the modern one's hood rounding down to its grille.
	var square_stack_m := -pro.stack_top().z
	pro.look.style_id = "ps_low"
	pro.build(d)
	var low_stack_m := -pro.stack_top().z
	_expect(low_stack_m > TractorView.PRO_BONNET_BACK_M and square_stack_m > low_stack_m + 0.4,
			"the stack out of the bonnet, ahead of the dash, further on the eighties model: "
			+ "%.2f, %.2f m" % [square_stack_m, low_stack_m])
	# Each Pro Stock's bonnet a model made in Blender, filling the hood's
	# place: its nose as far forward as the hood's, short of the bumper.
	for style: String in ["ps_square", "ps_low", "ps_curved"]:
		pro.look.style_id = style
		pro.build(d)
		_check_low_bonnet(pro, style, PRO_STOCK_TIRE_M)
		var bonnet := pro.find_child("ModelBonnet", true, false) as Node3D
		var bumper_m := -(pro.find_child("Bumper", true, false) as Node3D).global_position.z
		var reach_m := 0.0
		if bonnet != null:
			for node: Node in bonnet.find_children("*", "MeshInstance3D", true, false):
				var mesh := node as MeshInstance3D
				reach_m = maxf(reach_m, -(mesh.global_transform * mesh.get_aabb()).position.z)
		_expect(bonnet != null and reach_m > bumper_m - 0.6 and reach_m < bumper_m,
				"%s's model bonnet, out to the nose: %.2f m, the bumper %.2f m" % [
				style, reach_m, bumper_m])
		# Its nose stands well above the weight block: the bonnet's top over
		# its last 5 cm at least NOSE_OVER_BLOCK_M over the block's top.
		var nose_top_m := 0.0
		var block_top_m := 0.0
		if bonnet != null:
			for node: Node in bonnet.find_children("*", "MeshInstance3D", true, false):
				var mesh := node as MeshInstance3D
				for v: Vector3 in mesh.mesh.get_faces():
					var g := mesh.global_transform * v
					if -g.z > reach_m - 0.05:
						nose_top_m = maxf(nose_top_m, g.y)
		var block := pro.find_child("Bumper", true, false)
		for node: Node in ([] if block == null else block.find_children(
				"*", "MeshInstance3D", true, false)):
			var mesh := node as MeshInstance3D
			block_top_m = maxf(block_top_m, (mesh.global_transform * mesh.get_aabb()).end.y)
		_expect(block != null and nose_top_m > block_top_m + NOSE_OVER_BLOCK_M,
				"%s's bonnet nose above the weight block: %.2f m, the block %.2f m" % [
				style, nose_top_m, block_top_m])
	_expect(not pro.flame_showing(), "no flame standing still")
	pro._show_flame(1.0, 1.0, true)
	_expect(pro.flame_showing(), "a flame out of the Pro Stock's stack, pulling hard")
	pro._show_flame(1.0, 1.0, false)
	_expect(not pro.flame_showing(), "no flame from a stopped engine")
	for id: String in TractorModels.STYLES:
		if id.begins_with("ps_"):
			pro.look.style_id = id
			_check_rear_weights(pro, d)
	_check_super_stock(pro, d)
	pro.free()
	_expect(farm.find_child("Helmet", true, false) == null, "no helmet in a farm cab")
	_expect(farm.find_children("*", "Label3D", true, false).is_empty(),
			"no race number on a farm tractor")
	# The Supersport classes ask a full roll cage and no cab: every rebuilt
	# model has one.
	for id: String in TractorModels.STYLES:
		var style: Dictionary = TractorModels.STYLES[id]
		_expect(style["body"] != TractorModels.REBUILT or style["cab"] == "cell",
				"a full roll cage round the seat, no cab: %s" % id)
	# The Sport and Supersport classes allow one turbo, one stage, and the
	# Pro Stock one turbo: every pulling or rebuilt model has one stack but
	# the Super Stock's, with three turbos, which have two.
	for id: String in TractorModels.STYLES:
		var style: Dictionary = TractorModels.STYLES[id]
		_expect(not TractorModels.on_pulling_frame(style)
				or (style["stack"] in ["twin", "pair"]) == id.begins_with("st_"),
				"one stack off the single turbo, two off the Super Stock's three: %s" % id)


# The Supersport dealers' models, each on its own class's tractor: a bonnet
# of its own (the angular and the low one in both classes), low enough to see
# the track; one stack out of it, ahead of the cage; the driver low in a full
# cage with room over the helmet; the weight box ahead of the nose, within
# the class's 4.0 m of the rear axle, its weights on its sides, dark or in
# the paint as the model has them, at the rear first ahead of the wheels;
# the fenders painted, their tail lamps red; four rims, ringed on the one
# with dark ones.
func _check_supersport_models() -> void:
	for model_class: String in ["supersport_3600", "supersport_4500"]:
		var run := TractorPullRun.new()
		var error := run.setup("res://data/tractors/%s.toml" % model_class,
				"res://data/sleds/%s.toml" % model_class,
				"res://data/tracks/ideal_clay_sand.toml", "")
		_expect(error.is_empty(), "%s set up: %s" % [model_class, error])
		var d := run.get_dimensions()
		var bonnets := {}
		for id: String in SUPERSPORT_STYLES[model_class]:
			var style: Dictionary = TractorModels.STYLES[id]
			bonnets[style["bonnet_model"]] = id
			var view := TractorView.new()
			root.add_child(view)
			view.look.style_id = id
			_check_rear_weights(view, d)
			_check_low_bonnet(view, id, SUPERSPORT_TIRE_M)
			_check_front_axle(view, "%s, %s" % [model_class, id])
			var named := "%s, %s" % [model_class, id]
			var bonnet := _bonnet_box(view)
			var cage := _box_of(view.find_child("Cell", true, false))
			var helmet := _box_of(view.find_child("Helmet", true, false))
			_expect(cage.end.y - 2.0 * TractorView.PRO_CAGE_TUBE_M - helmet.end.y > CELL_HEADROOM_M,
					"%s: %.2f m of cage over the helmet" % [named, cage.end.y - helmet.end.y])
			_expect(-view.stack_top().z > -cage.position.z
					and -view.stack_top().z < -bonnet.position.z
					and view._smoke.global_position.y > bonnet.end.y + 0.3,
					"%s: its stack out of the bonnet ahead of the cage: %s" % [named,
					view._smoke.global_position])
			var box := _box_of(view.find_child("Bumper", true, false))
			_expect(box.position.z < bonnet.position.z and -box.position.z < REACH_LIMIT_M,
					"%s: its weight box ahead of the nose, to %.2f m" % [named, -box.position.z])
			var loaded := d.duplicate()
			loaded["ballast_mass_kg"] = 400.0
			loaded["ballast_position"] = 1.0
			view.build(loaded)
			var plates := view.front_weights_node().get_children().filter(
					func(p: Node) -> bool: return not p.is_queued_for_deletion())
			var painted: bool = style["weights"] == "paint"
			var as_asked := func(p: Node) -> bool:
				var paint := _slot_material(p, "weight")
				var in_paint: bool = paint.albedo_color in [view.look.paint, view.look.paint_dark]
				return in_paint == painted and paint.albedo_color != TractorView.WEIGHT
			_expect(plates.size() >= 8 and plates.all(as_asked),
					"%s: its %d weights %s" % [named, plates.size(),
					"in the paint" if painted else "dark"])
			# At the rear the first ones ahead of the wheels, on both sides,
			# on arms that are there without them too.
			loaded["ballast_mass_kg"] = 90.0
			loaded["ballast_position"] = 0.0
			view.build(loaded)
			var hung := view.rear_weights_node().get_children().filter(
					func(p: Node) -> bool: return not p.is_queued_for_deletion())
			var tire_front_z := _box_of(view._rear_left).position.z
			_expect(hung.size() == 2 and hung.all(func(p: Node) -> bool:
					return p.get_child_count() == 2 and _box_of(p).end.z < tire_front_z),
					"%s: its first two rear weights ahead of the wheels, a pair each: %d" % [
					named, hung.size()])
			for arm_name: String in ["WeightArmLeft", "WeightArmRight"]:
				var arm := _box_of(view.find_child(arm_name, true, false))
				_expect(arm.size.y > 0.1 and arm.end.z < tire_front_z
						and arm.position.z > _box_of(view._front_left).end.z,
						"%s: its %s between the wheels: %s" % [named, arm_name, arm])
			for side_name: String in ["Left", "Right"]:
				var fender := view.find_child("MoldedFender" + side_name, true, false)
				var lens := _slot_material(fender, "tail_lamp")
				_expect(lens != null and lens.albedo_color == TractorView.TAIL_LAMP
						and _slot_material(fender, "paint_main").albedo_color == view.look.paint,
						"%s: its %s fender painted, its tail lamp red" % [named, side_name])
				_expect((view.find_child("FenderLamps" + side_name, true, false) != null)
						== bool(style["fender_lamps"]), "%s: its fenders' lamps" % named)
			_expect(view.find_children("Rim", "", true, false).size() == 4
					and view.find_children("RimRing*", "", true, false).size()
					== (4 if style["rims"] == "ringed" else 0), "%s: its four rims" % named)
			view.free()
		_expect(bonnets.size() == 5, "five bonnets in %s: %s" % [model_class, bonnets])


# Under every roof the driver sits with room over their head, helmet
# included: the roof's underside well above it.
func _check_headroom(d: Dictionary) -> void:
	for id: String in TractorModels.STYLES:
		var style: Dictionary = TractorModels.STYLES[id]
		# The rebuilt tractors' low cage and driver are checked with them.
		if not style["cab"] in ["cab", "canopy", "cage", "roll_bar"] \
				or style.get("layout", "") == "pro_stock":
			continue
		var view := TractorView.new()
		root.add_child(view)
		view.look = TractorLook.for_class("Standard 3.5 t", "cab")
		view.look.style_id = id
		view.build(d)
		var driver := view.find_child("Driver", true, false)
		var head_y := _box_of(driver).end.y
		var least_m := HEADROOM_M
		var roof_y := 0.0
		if style["cab"] == "cage":
			# The arches' underside, over the helmet.
			least_m = CELL_HEADROOM_M
			roof_y = _box_of(view.find_child("SportCage", true, false)).end.y \
					- 2.0 * TractorView.ROLL_BAR_TUBE_M
		elif style["cab"] == "roll_bar":
			# Behind the driver, not over them: only higher than the helmet.
			least_m = 0.0
			roof_y = _box_of(view.find_child("RollBar", true, false)).end.y
		else:
			roof_y = _box_of(view.find_child("CabRoof", true, false)).position.y
		_expect(roof_y - head_y > least_m,
				"%s: %.2f m of room over the driver's head" % [id, roof_y - head_y])
		view.free()


# The Standard class's farm tractors, each built from the farm models made in
# Blender: a hood of its own from the dash to past the front axle, as high
# as its style has it; the engine under it, rims, fenders and exhausts; the
# front weights hung below the grille; no hood shape shared.
func _check_farm_models(d: Dictionary) -> void:
	var hoods := {}
	for id: String in TractorModels.STYLES:
		if not id.begins_with("farm_"):
			continue
		var style: Dictionary = TractorModels.STYLES[id]
		hoods[style["hood"]] = id
		var view := TractorView.new()
		root.add_child(view)
		view.look = TractorLook.for_class("Standard 3.5 t", "cab")
		view.look.style_id = id
		view.build(d)
		for part: String in ["FarmEngine", "ModelFenderLeft", "ModelFenderRight", "DashColumn"]:
			_expect(view.find_child(part, true, false) != null, "%s: its %s" % [id, part])
		_expect(view.find_children("Rim", "", true, false).size() == 4, "%s: four steel rims" % id)
		_expect(view.find_children("FarmExhaust*", "", true, false).size() >= 1
				and (view.find_child("FarmCab", true, false) != null) == (style["cab"] == "cab"),
				"%s: its exhaust, and a cab if its style has one" % id)
		_check_front_axle(view, id)
		_check_cockpit(view, id, "farm")
		_check_suitcases(view, d, id)
		var frame := view.find_child("SafetyFrame", true, false) as Node3D
		_expect((frame != null) == (style["cab"] != "cab"),
				"%s: a safety frame if it has no cab" % id)
		if frame != null:
			var frame_box := _box_of(frame)
			var head_box := _box_of(view.find_child("Driver", true, false))
			_expect(frame_box.end.y > head_box.end.y + CELL_HEADROOM_M
					and frame_box.end.z > head_box.end.z,
					"%s: its frame behind the driver and over the head: %s, %s" % [id, frame_box,
					head_box])
			var axle := view._rear_left.global_position
			_expect(frame_box.position.y < axle.y and frame_box.position.z < axle.z,
					"%s: its frame clamped round the axle housing: %s" % [id, frame_box])
		var hood := view.find_child("ModelBonnet", true, false) as Node3D
		_expect(hood != null, "%s: its hood a model" % id)
		if hood != null:
			var box := _box_of(hood)
			var body_y := (view.find_child("FarmEngine", true, false) as Node3D) \
					.get_parent_node_3d().global_position.y
			var top_m := box.end.y - body_y
			var usual_m := TractorView.HOOD_TOP_M * float(style["hood_height"])
			_expect(absf(top_m - usual_m) < 0.06 and -box.position.z > float(d["wheelbase_m"]),
					"%s: its hood %.2f m up (%.2f), out past the front axle" % [id, top_m, usual_m])
			var weights := view.front_weights_node()
			var plates_top_m := weights.position.y + TractorView.FARM_PLATE_HEIGHT_M / 2.0
			var hood_bottom_m := TractorView.HOOD_TOP_M - TractorView.HOOD_DEPTH_M
			_expect(plates_top_m < hood_bottom_m,
					"%s: its front weights (%.2f m) below the hood (%.2f m)" % [id, plates_top_m,
					hood_bottom_m])
		view.free()
	_expect(hoods.size() == 5, "each farm model a hood of its own: %s" % [hoods])


# The seat, the steering wheel and the dashboard, the models: the driver on
# the seat, the seat down to the floor, the wheel as big as the hands hold
# it, each dial inside a bezel that does not cover its face.
func _check_cockpit(view: TractorView, named: String, kind: String) -> void:
	var seat := view.find_child("Seat", true, false) as Node3D
	var seat_box := _box_of(seat)
	var driver_box := _box_of(view.find_child("Driver", true, false))
	_expect(_has_model(seat, TractorView.SEAT % kind)
			and _has_model(view._steering_wheel, TractorView.STEERING_WHEEL % kind),
			"%s: a %s seat and steering wheel" % [named, kind])
	var floor_y := view._cockpit.global_position.y + TractorView.CAB_FLOOR_M
	_expect(seat_box.intersects(driver_box) and absf(seat_box.position.y - floor_y) < 0.05,
			"%s: the seat under the driver, on the floor (%.2f m): %s" % [named, floor_y, seat_box])
	var rim_m := _box_of(view._steering_wheel).size.x / 2.0
	_expect(absf(rim_m - TractorView.WHEEL_RADIUS_M) < 0.03,
			"%s: the steering wheel's rim %.3f m out" % [named, rim_m])
	var panel := view.find_child("Dashboard", true, false) as Node3D
	_expect(_has_model(panel, TractorView.DASHBOARD), "%s: the dashboard a model" % named)
	var dials := panel.find_children("*Dial", "", true, false)
	_expect(dials.size() == 2 and dials.all(func(dial: Node) -> bool:
			var at := (dial as Node3D).position
			# Nothing of the panel over the dial's face, as near as the ticks.
			return _in_front(panel, at, TractorView.GAUGE_RADIUS_M * 0.95) == 0),
			"%s: two dials, their faces clear" % named)


# The corners of the dashboard's model that stand before a dial's face,
# within `radius_m` of its middle `at` [m, in the panel].
func _in_front(panel: Node3D, at: Vector3, radius_m: float) -> int:
	var count := 0
	for node: Node in panel.find_children("*", "MeshInstance3D", true, false):
		var mesh := node as MeshInstance3D
		if mesh.name.ends_with("Dial") or mesh.mesh is BoxMesh:
			continue
		var to_panel := panel.global_transform.affine_inverse() * mesh.global_transform
		for i in mesh.mesh.get_surface_count():
			for corner: Vector3 in mesh.mesh.surface_get_arrays(i)[Mesh.ARRAY_VERTEX]:
				var p := to_panel * corner
				if p.z > at.z + 0.007 and Vector2(p.x - at.x, p.y - at.y).length() < radius_m:
					count += 1
	return count


func _has_model(under: Node, path: String) -> bool:
	return under.find_children("*", "", true, false).any(
			func(n: Node) -> bool: return n.scene_file_path == path)


# A farm tractor's front weights: suitcases side by side on their bracket,
# one beside the other about the tractor's middle, clear of the front tires
# and ahead of the axle.
func _check_suitcases(view: TractorView, d: Dictionary, named: String) -> void:
	var full := d.duplicate()
	full["ballast_mass_kg"] = TractorView.PLATE_KG * TractorView.MAX_PLATES
	full["ballast_position"] = 1.0
	view.build(full)
	var hung := view.front_weights_node().get_children().filter(
			func(p: Node) -> bool: return not p.is_queued_for_deletion())
	var cases := hung.filter(func(p: Node) -> bool: return not p.has_meta("bracket"))
	_expect(cases.size() == TractorView.MAX_PLATES and hung.size() == cases.size() + 1
			and cases.all(func(p: Node) -> bool: return _has_model(p, TractorView.SUITCASE)),
			"%s: %d suitcases on a bracket" % [named, cases.size()])
	var row := _box_of(cases[0])
	for i in range(1, cases.size()):
		var next := _box_of(cases[i])
		_expect(not next.intersects(_box_of(cases[i - 1])),
				"%s: suitcase %d beside the one before" % [named, i])
		row = row.merge(next)
	var left := _box_of(view._front_left)
	var right := _box_of(view._front_right)
	_expect(absf(row.get_center().x - view.global_position.x) < 0.01
			and row.position.x > minf(left.end.x, right.end.x)
			and row.end.x < maxf(left.position.x, right.position.x)
			and row.end.z < left.get_center().z,
			"%s: the row of them ahead between the front tires: %s" % [named, row])
	view.build(d)


# The front axle's stubs end in the wheels, its arms turn with them, and the
# tie rod's ends stay on the arms'.
func _check_front_axle(view: TractorView, named: String) -> void:
	var beam := _box_of(view.find_child("Beam", true, false))
	var left := view._front_left_steer.global_position
	var right := view._front_right_steer.global_position
	_expect(absf(beam.position.x - minf(left.x, right.x)) < 0.05
			and absf(beam.end.x - maxf(left.x, right.x)) < 0.05
			and beam.has_point(Vector3(beam.get_center().x, left.y, left.z)),
			"%s: the front axle from wheel to wheel: %s, %s, %s" % [named, beam, left, right])
	var rod: Node3D = view.find_child("TieRod", true, false)
	for steering_rad: float in [-0.5, 0.0, 0.5]:
		view._steer_axle(steering_rad)
		var moved: Array[Vector3] = []
		for side: String in ["Left", "Right"]:
			var arm: Node3D = view.find_child("SteerArm" + side, true, false)
			# In the world, so the model's stretch to the track counts too: the
			# model's x is forward, the world's -z.
			var ahead := arm.global_basis.x
			_expect(is_equal_approx(ahead.length(), 1.0) and is_equal_approx(
					Vector3.FORWARD.signed_angle_to(ahead, Vector3.UP), steering_rad),
					"%s: the %s steering arm turned with its wheel" % [named, side])
			moved.append(arm.global_position - ahead * view._steer_arm_m)
		_expect(view._steer_arm_m > 0.1
				and ((moved[0] + moved[1]) / 2.0).distance_to(rod.global_position) < 0.001,
				"%s: the tie rod between the arms' ends: %s, %s" % [named, moved, rod.global_position])
	view._steer_axle(0.0)


# The Sport classes' tractors, each built from the models made in Blender on
# a tractor of either class's wheelbase: a farm hood of its own standing on the
# frame, the engine inside a closed one and showing under an open one, the
# frame out to the bumper, deep rims, low fenders, one straight stack.
func _check_sport_models(dimensions: Dictionary) -> void:
	for wheelbase_m: float in [2.2, 2.75]:
		var hoods := {}
		for id: String in TractorModels.STYLES:
			var style: Dictionary = TractorModels.STYLES[id]
			if style["body"] != TractorModels.SPORT:
				continue
			hoods[style["hood"]] = id
			var d := dimensions.duplicate()
			d["protection"] = "roll_bar"
			d["wheelbase_m"] = wheelbase_m
			var view := TractorView.new()
			root.add_child(view)
			view.look = TractorLook.for_class("Sport 2.5 t", "roll_bar")
			view.look.style_id = id
			view.build(d)
			_check_front_axle(view, id)
			_check_cockpit(view, id, "farm" if style["cab"] == "cab" else "racing")
			var named := "%s, %.2f m" % [id, wheelbase_m]
			for part: String in ["ModelFenderLeft", "ModelFenderRight", "DashColumn"]:
				_expect(view.find_child(part, true, false) != null, "%s: its %s" % [named, part])
			_expect(view.find_children("Rim", "", true, false).size() == 4
					and view.find_children("SportStack*", "", true, false).size() == 1,
					"%s: four rims, one stack" % named)
			var hood := _box_of(view.find_child("ModelBonnet", true, false))
			var frame := _box_of(view.find_child("SportFrame", true, false))
			var engine := _box_of(view.find_child("SportEngine", true, false))
			var bumper := _box_of(view.find_child("Bumper", true, false))
			_expect(absf(hood.position.y - _box_of(view.find_child("WeightMount", true, false)).end.y)
					< 0.03,
					"%s: its hood (from %.2f m) on the frame (to %.2f m)" % [named, hood.position.y,
					_box_of(view.find_child("WeightMount", true, false)).end.y])
			_expect(engine.end.y < hood.end.y and engine.position.z > hood.position.z
					and engine.end.z < hood.end.z,
					"%s: its engine under the hood: %s, %s" % [named, engine, hood])
			if not style["hood"] in TractorView.SPORT_OPEN_HOODS:
				_expect(engine.position.x > hood.position.x and engine.end.x < hood.end.x,
						"%s: its engine inside the closed hood: %s, %s" % [named, engine, hood])
			_expect(bumper.position.z < hood.position.z and bumper.end.z > frame.position.z - 0.01,
					"%s: its bumper on the frame's end, ahead of the nose" % named)
			view.free()
		_expect(hoods.size() == 6, "six hoods for the Sport classes: %s" % [hoods])


# The Super Stock's models, drawn on the Pro Stock's test tractor (`d`): each
# bonnet a model of its own, wider than every Pro Stock's; two stacks side
# by side out of it; the weight box's rounded ends outside its plates, moving
# out with them; on methanol no smoke and a pale flame, on diesel black
# smoke and a red flame.
func _check_super_stock(view: TractorView, d: Dictionary) -> void:
	var styles := Array(TractorModels.STYLES.keys()).filter(
			func(id: String) -> bool: return id.begins_with("st_"))
	_expect(styles.size() == 3, "three Super Stock models: %s" % [styles])
	var pro_width_m := 0.0
	for id: String in TractorModels.STYLES:
		if id.begins_with("ps_"):
			pro_width_m = maxf(pro_width_m, float(TractorModels.STYLES[id]["bonnet_width_m"]))
	var ballast := d.duplicate()
	ballast["ballast_mass_kg"] = 400.0
	ballast["ballast_position"] = 1.0
	var bare := d.duplicate()
	bare["ballast_mass_kg"] = 0.0
	for id: String in styles:
		view.look.style_id = id
		view.build(bare)
		var bonnet_box := _box_of(view.find_child("ModelBonnet", true, false))
		_expect(bonnet_box.size.x > pro_width_m + 0.05,
				"%s's bonnet wider than a Pro Stock's: %.2f m" % [id, bonnet_box.size.x])
		_check_low_bonnet(view, id, SUPER_STOCK_TIRE_M)
		var left := _box_of(view.find_child("StackLeft", true, false))
		var right := _box_of(view.find_child("StackRight", true, false))
		_expect(left.end.x < right.position.x and left.end.y > bonnet_box.end.y
				and left.position.y < bonnet_box.end.y
				and left.position.z > bonnet_box.position.z,
				"%s's two stacks side by side out of its bonnet: %s, %s" % [id, left, right])
		var middle := _box_of(view.find_child("Bumper", true, false))
		var empty_m := middle.size.x
		_expect(empty_m > bonnet_box.size.x,
				"%s's weight box wider than its bonnet: %.2f m" % [id, empty_m])
		_check_rear_weights(view, bare)
		view.build(ballast)
		var full_m := _box_of(view.find_child("Bumper", true, false)).size.x
		var plates := view.front_weights_node().get_children().filter(
				func(p: Node) -> bool: return not p.is_queued_for_deletion())
		_expect(is_equal_approx(full_m, empty_m + TractorView.PLATE_PITCH_M * plates.size())
				and plates.size() >= 8,
				"%s's box ends outside its %d plates: %.2f m, empty %.2f m" % [
				id, plates.size(), full_m, empty_m])
	var hard := {"throttle": 1.0, "fuel": 1.0, "boost": 1.0, "engine_running": true,
			"engine_omega_rad_s": 600.0}
	var on_methanol := d.duplicate()
	on_methanol["methanol"] = true
	var smoke := view.look.smoke
	view.look.smoke = 1.0
	view.build(on_methanol)
	view._show_smoke(hard)
	var clean := not view._smoke.emitting
	var pale := _flame_colour(view)
	view.build(d)
	view._show_smoke(hard)
	var black := view._smoke.color
	var red := _flame_colour(view)
	view.look.smoke = smoke
	_expect(clean and view._smoke.emitting and black.v < 0.2 and black.a > 0.8,
			"methanol blows no smoke, diesel black smoke: %s" % black)
	_expect(pale.b > pale.r and red.r > red.b,
			"methanol's flame pale blue, diesel's red: %s, %s" % [pale, red])
	_expect(view._flame.get_child_count() == 4, "a flame out of both stacks")
	for id: String in styles:
		view.look.style_id = id
		view.build(d)
		view._show_flame(1.0, 1.0, true)
		_check_flame_on_cut(view, id)


# The left stack's flame stands on the pipe's mouth all round, flat or cut at
# a slant: over the rim's front and back the flame's foot is as high as the
# line between them.
func _check_flame_on_cut(view: TractorView, id: String) -> void:
	var rim := {}
	for at: Vector3 in _corners(view.find_child("StackLeft", true, false)):
		# The highest corner at the pipe's front and at its back (+z).
		for end: float in [-1.0, 1.0]:
			if not rim.has(end) or at.z * end > rim[end].z * end + 0.001 \
					or (at.z * end > rim[end].z * end - 0.001 and at.y > rim[end].y):
				rim[end] = at
	var slanted: bool = TractorModels.STYLES[id]["stack_cut"] == "slant"
	_expect((rim[-1.0].y - rim[1.0].y > 0.1) == slanted,
			"%s: its stacks cut %s: %s" % [id, "at a slant" if slanted else "flat", rim])
	# The foot: the lowest ring of the cone as it is made, upright.
	var tongue := view._flame.get_child(0) as MeshInstance3D
	var foot_y := tongue.mesh.get_aabb().position.y
	var off_m := 0.0
	var feet := 0
	for made: Vector3 in tongue.mesh.get_faces():
		if not is_equal_approx(made.y, foot_y):
			continue
		var at := tongue.global_transform * made
		var share := inverse_lerp(rim[-1.0].z, rim[1.0].z, at.z)
		off_m = maxf(off_m, absf(at.y - lerpf(rim[-1.0].y, rim[1.0].y, share)))
		feet += 1
	_expect(feet > 0 and off_m < 0.01,
			"%s: the flame stands on the pipe's mouth, %.3f m off it" % [id, off_m])


# Every corner of the meshes under `node`, in the world.
func _corners(node: Node) -> PackedVector3Array:
	var corners := PackedVector3Array()
	for mesh: MeshInstance3D in node.find_children("*", "MeshInstance3D", true, false):
		corners.append_array(mesh.global_transform * mesh.mesh.get_faces())
	return corners


# In reverse the driver of every dealer model sees the hook and the sled's
# front: nothing the cab camera draws stands before them, no seat back, head
# rest or tube. Ahead the camera draws the seat and the head rest again.
func _check_sight_behind() -> void:
	var tractors := {"farm_": "farm_stock_light", "pull_": "sport_2500",
			"ss_": "supersport_4500", "ps_": "pro_stock", "st_": "super_stock"}
	var models := 0
	for prefix: String in tractors:
		var run := TractorPullRun.new()
		var error := run.setup("res://data/tractors/%s.toml" % tractors[prefix],
				"res://data/sleds/light_class.toml", "res://data/tracks/ideal_clay_sand.toml", "")
		_expect(error.is_empty(), "%s set up: %s" % [tractors[prefix], error])
		var d := run.get_dimensions()
		for id: String in TractorModels.STYLES:
			if not id.begins_with(prefix):
				continue
			models += 1
			var view := TractorView.new()
			root.add_child(view)
			view.look.style_id = id
			view.build(d)
			var rig := CameraRig.new()
			root.add_child(rig)
			rig.cab = view.cab_camera()
			rig.set_reversing(true)
			rig.follow(Vector3.ZERO, 0.0, false)
			var hidden := _hidden_behind(view, rig.cab)
			_expect(hidden.is_empty(), "%s: in reverse the sled in sight: %s" % [id, hidden])
			rig.set_reversing(false)
			rig.follow(Vector3.ZERO, 0.0, false)
			_expect(rig.cab.get_cull_mask_value(TractorView.SEAT_LAYER),
					"%s: looking ahead the seat drawn" % id)
			rig.free()
			view.free()
	_expect(models == TractorModels.STYLES.size(), "every model looked back from: %d" % models)


# What `eye` draws of the tractor before the front of a sled on its chain, as
# wide as the hook and from it up over the front: by the mesh's name, once.
func _hidden_behind(view: TractorView, eye: Camera3D) -> Array[String]:
	var hidden: Array[String] = []
	for mesh: MeshInstance3D in view.find_children("*", "MeshInstance3D", true, false):
		if not mesh.is_visible_in_tree() or mesh.layers & eye.cull_mask == 0:
			continue
		# A cab's panes are seen through.
		if mesh.name.begins_with("CabGlass"):
			continue
		var to_mesh := mesh.global_transform.affine_inverse()
		var triangles := mesh.mesh.generate_triangle_mesh()
		if triangles == null:
			continue
		for across_m: float in [-0.6, -0.3, 0.0, 0.3, 0.6]:
			for up_m: float in [0.9, 1.2, 1.5]:
				var sled := view.global_transform * TrackSpace.point(
						-SLED_FRONT_BEHIND_M, across_m, up_m)
				if triangles.intersect_segment(to_mesh * eye.global_position,
						to_mesh * sled).is_empty():
					continue
				hidden.append("%s before %.1f m across, %.1f m up" % [mesh.name, across_m, up_m])
	return hidden


# A Pro Stock's or a Super Stock's bonnet low, for the track: about as high
# as its class's rear tires (`tire_m` high, within 7 cm), the driver's line
# over its highest edge down to the ground within TRACK_IN_SIGHT_M; the
# dash under that line, and the wheel's rim under the line to each dial.
func _check_low_bonnet(view: TractorView, id: String, tire_m: float) -> void:
	var bonnet_box := _bonnet_box(view)
	var ground_y := view.global_position.y
	var eye := view.cab_camera().global_position
	_expect(absf(bonnet_box.end.y - ground_y - tire_m) < 0.07,
			"%s's bonnet about as high as its rear tires: %.2f m, %.2f m" % [
			id, bonnet_box.end.y - ground_y, tire_m])
	var down := (eye.y - bonnet_box.end.y) / (eye.z - bonnet_box.position.z)
	_expect(down > 0.0 and (eye.y - ground_y) / down < TRACK_IN_SIGHT_M,
			"%s's driver sees the track over the bonnet from %.0f m on" % [
			id, (eye.y - ground_y) / down])
	var dash_box := _box_of(view.find_child("Dashboard", true, false))
	_expect(dash_box.end.y < _sightline_y(eye,
			Vector2(bonnet_box.position.z, bonnet_box.end.y), dash_box.position.z),
			"%s's dash under the line over the bonnet" % id)
	for dial: Node in view.find_child("Dashboard", true, false).find_children("*Dial", "", true,
			false):
		var over_m := _wheel_over_line_m(view, dial)
		_expect(over_m < 0.0, "%s's wheel under the line to the %s: %.3f m over it" % [
				id, dial.name, over_m])


# How far the steering wheel's highest point against the driver's line to a
# dial's foot stands over that line [m], below 0 under it. Point by point: a
# box round the tilted wheel has its rim's top where only its hub reaches.
func _wheel_over_line_m(view: TractorView, dial: Node) -> float:
	var eye := view.cab_camera().global_position
	var dial_box := _box_of(dial)
	var foot := Vector2(dial_box.get_center().z, dial_box.position.y)
	var over_m := -INF
	for node: Node in view._steering_wheel.find_children("*", "MeshInstance3D", true, false):
		var mesh := node as MeshInstance3D
		for i in mesh.mesh.get_surface_count():
			for corner: Vector3 in mesh.mesh.surface_get_arrays(i)[Mesh.ARRAY_VERTEX]:
				var p := mesh.global_transform * corner
				over_m = maxf(over_m, p.y - _sightline_y(eye, foot, p.z))
	return over_m


# The material a model wears in one of its slots, by the slot's name.
func _slot_material(model: Node, slot: String) -> StandardMaterial3D:
	for node: Node in model.find_children("*", "MeshInstance3D", true, false):
		var mesh := node as MeshInstance3D
		for i in mesh.mesh.get_surface_count():
			var own := mesh.mesh.surface_get_material(i)
			if own != null and own.resource_name == slot:
				return mesh.get_active_material(i) as StandardMaterial3D
	return null


# The model bonnet's box, without an air cleaner on top: that stands off to
# the side of the driver's line.
func _bonnet_box(view: TractorView) -> AABB:
	var box := AABB()
	for node: Node in view.find_child("ModelBonnet", true, false).find_children("*",
			"MeshInstance3D", true, false):
		if node.name != "air_cleaner":
			box = _box_of(node) if box.size == Vector3.ZERO else box.merge(_box_of(node))
	return box


func _flame_colour(view: TractorView) -> Color:
	var tongue := view._flame.get_child(0) as MeshInstance3D
	return (tongue.material_override as StandardMaterial3D).albedo_color


# Each class looks its own: every class of the career has a scheme, no two
# alike; the farm tractor sits in a closed cab; the rivals keep the class's
# trim in paints unlike the player's and each other's; and a tractor given
# another class's look is built again as that class's.
func _check_class_looks(dimensions: Dictionary) -> void:
	var career := TractorPullEvent.new()
	_expect(career.load_career(_pull.get("career_path")).is_empty(), "the career loads")
	var schemes := TractorLook.schemes()
	var paints: Array[Color] = []
	# The standard class too, which the career leaves out for now.
	var classes := PackedStringArray([TractorLook.FARM_CLASS])
	classes.append_array(career.get_career().get("rungs", PackedStringArray()))
	for rung: String in classes:
		var class_label := rung.get_slice(" · ", 0)
		_expect(schemes.has(class_label), "a look for the %s class" % class_label)
		var look: TractorLook = TractorLook.for_class(class_label, "cab")
		if not paints.has(look.paint):
			paints.append(look.paint)
		var rivals: Array[Color] = []
		for i in VenueView.RIVAL_BAYS:
			var rival := look.rival(i)
			_expect(rival.trim == look.trim and rival.rim == look.rim,
					"%s's rivals in its trim" % class_label)
			_expect(TractorLook.distance(rival.paint, look.paint) >= TractorLook.TOO_CLOSE,
					"%s's rival %d unlike the player: %s" % [class_label, i, rival.paint])
			_expect(not rivals.has(rival.paint), "%s's rivals each their own paint" % class_label)
			rivals.append(rival.paint)
	_expect(paints.size() == schemes.size(), "every class its own paint: %s" % [paints])

	var farm: TractorView = _pull.get("tractor_view")
	var glass := farm.find_children("CabGlass*", "", true, false).size()
	_expect(glass == 4, "the farm tractor's cab glazed all round: %d panes" % glass)
	for part: String in ["CabRoof", "Beacon", "Mirror", "CabBackWall"]:
		_expect(farm.find_child(part, true, false) != null, "the farm cab's %s" % part)
	# The back window starts at the fenders' tops, the wall below it.
	var back: MeshInstance3D = farm.find_child("CabGlassBack", true, false)
	var wall: MeshInstance3D = farm.find_child("CabBackWall", true, false)
	_expect(back != null and wall != null
			and back.get_aabb().position.y + back.position.y
			>= wall.get_aabb().end.y + wall.position.y - 0.01,
			"the farm cab's back window above its back wall")

	_check_farm_models(dimensions)
	_check_sport_models(dimensions)
	_check_supersport_models()
	_check_sight_behind()
	_check_headroom(dimensions)

	# One view, built as one class and then another.
	var view := TractorView.new()
	root.add_child(view)
	view.look = TractorLook.for_class("Standard 3.5 t", "cab")
	view.build(dimensions)
	var ticks := view.rev_red_ticks
	var pulling := dimensions.duplicate()
	pulling["protection"] = "roll_bar"
	view.look = TractorLook.for_class("Sport 4.5 t", "roll_bar")
	view.build(pulling)
	_expect(view.pulling_look() and view.find_child("FarmEngine", true, false) == null
			and view.find_child("CabRoof", true, false) == null,
			"built again as a pulling tractor, nothing of the farm one left")
	_expect(view.rev_red_ticks == ticks, "the dashboard drawn once: %d ticks" % view.rev_red_ticks)
	var body := view.get_child(0)
	view.build(pulling)
	_expect(view.get_child(0) == body, "the same look and sizes: not built again")
	# A heavier class's longer tractor: its bonnet, frame and stack bigger
	# in proportion; the shortest as drawn, the farm tractor as it is.
	for case: Array in [[TractorView.BODY_WHEELBASE_M, 1.0], [2.75, 1.25], [1.8, 1.0],
			[4.0, TractorView.BODY_MOST_SCALE]]:
		pulling["wheelbase_m"] = case[0]
		view.build(pulling)
		_expect(is_equal_approx(view.body_scale(), case[1]),
				"a %.2f m wheelbase drawn %.2f×: %.2f" % [case[0], case[1], view.body_scale()])
	view.look = TractorLook.for_class("Standard 3.5 t", "cab")
	view.build(dimensions)
	_expect(view.body_scale() == 1.0, "the farm tractor as drawn: %.2f×" % view.body_scale())
	view.free()


# The sled as real ones are: 12.5 m from its hook to its rear (more only
# where the weight box starts behind it), within 2.55 m across; the pan
# as wide as the sled from under the front (which stands on it) back to the
# middle of the sled, the narrower body clad down to it; the rear section
# closed down to about 30 cm over the track; the transport wheels beside
# the pan, swung up within the width; eight tires on the tandem under the
# frame, clear of the weight box riding above them, a fender over each
# side's; the box's slabs stood in from its back.
func _check_sled_shape(sled: SledView, dimensions: Dictionary) -> void:
	var hook_m: float = dimensions["hook_ahead_of_wheels_m"]
	var rear_m := SledView.rear_of(dimensions)
	_expect(hook_m - rear_m >= SledView.LENGTH_M - 0.001 and hook_m - rear_m < SledView.LENGTH_M
			+ SledView.BOX_SIZE_M.z, "the sled %.2f m long" % (hook_m - rear_m))
	var widest := 0.0
	var tires := 0
	for child: Node in sled.find_children("*", "MeshInstance3D", true, false):
		var mesh := child as MeshInstance3D
		if mesh.name == "Berm" or _under(mesh, "FoldingFender"):
			continue
		var box := _box_in(sled, mesh)
		widest = maxf(widest, maxf(-box.position.x, box.end.x))
	tires = sled.get("_wheel_spin").size()
	_expect(widest <= SledView.WIDTH_M / 2.0 + 0.001,
			"the sled within its width, fenders and all: %.3f m" % (2.0 * widest))
	_expect(tires == 8, "eight tires on the tandem: %d" % tires)
	# Every part made in Blender is there, with a mesh.
	var missing: Array[String] = []
	for part: String in ["Pan", "Knives", "PushPlate", "FoldingFender0", "FoldingFender1", "Mast",
			"Ram0", "Ram1", "SledBody", "WheelFender0", "WheelFender1", "RearSection", "Engine",
			"Cab", "WeightBox"]:
		if not _part_box(sled, part).has_volume():
			missing.append(part)
	_expect(missing.is_empty(), "the sled's parts are all there, missing: %s" % [missing])
	# The body's belly comes down to just over the pan, narrower than it.
	var body := _part_box(sled, "SledBody")
	var over_pan_m := body.position.y - SledView.PAN_THICK_M
	_expect(over_pan_m > 0.0 and over_pan_m <= SledView.BODY_OVER_PAN_M + 0.001
			and body.end.x < SledView.WIDTH_M / 2.0 - 0.2,
			"the body down to %.2f m over the pan, narrower than it (%.2f m)"
			% [over_pan_m, body.size.x])
	# A cover over each side's tires, clear of them.
	for i in 2:
		var cover := _part_box(sled, "WheelFender%d" % i)
		_expect(cover.end.y > 2.0 * float(dimensions["sled_wheel_radius_m"])
				and (cover.get_center().x < 0.0) == (i == 0), "the tandem's cover %d" % i)
	# The rear section's walls rise round the box at its start, the cab on
	# top; the box wider than the body it slides on.
	var rear := _part_box(sled, "RearSection")
	var box_top_m: float = sled.get("_rail_z_m") + SledView.BOX_LIFT_M + SledView.BOX_SIZE_M.y
	_expect(rear.end.y > box_top_m and SledView.BOX_SIZE_M.x > SledView.BODY_WIDTH_M + 0.4,
			"the rear walls %.2f m high, over the box's top %.2f m; the box wider than the body"
			% [rear.end.y, box_top_m])
	_expect(absf(rear.position.y - SledView.COVER_GROUND_M) < 0.01
			and rear.size.x > SledView.WIDTH_M - 0.03,
			"the rear section closed down to %.2f m, %.2f m wide" % [rear.position.y, rear.size.x])
	# The pan hangs on its hinge, its back held up a little.
	var pan := _part_box(sled, "Pan")
	var pan_front_m := -pan.position.z
	var pan_length_m := pan.size.z
	var middle_m := (hook_m + rear_m) / 2.0
	_expect(absf(-pan.end.z - SledView.pan_back_of(dimensions)) < 0.02
			and SledView.pan_back_of(dimensions) <= middle_m + 0.001 and pan_length_m > 4.0,
			"the pan %.1f m long, back to the sled's middle" % pan_length_m)
	_expect(absf(pan.size.x - SledView.WIDTH_M) < 0.02, "the pan as wide as the sled")
	# The push plate's face stands where the tractor's tires meet it.
	var plate := _part_box(sled, "PushPlate")
	_expect(plate.size.y > 1.0 and plate.size.x < SledView.WIDTH_M,
			"the push plate %.2f m high, %.2f m wide" % [plate.size.y, plate.size.x])
	# The transport wheels by the pan's front half: swung down, on the
	# track outside it; swung up, on it beside the body (the width check
	# above has them up, as for the pull).
	var half_w := SledView.TRANSPORT_WIDTH_M / 2.0
	var down := 0
	var up := 0
	for wanted: float in [1.0, 0.0]:
		sled.transport = wanted
		sled.call("_show_transport")
		for spin: Node3D in sled.get("_transport_spin"):
			var at := sled.to_local(spin.global_position)
			var along_m := -at.z
			var by_the_pan := along_m < pan_front_m and along_m > pan_front_m - pan_length_m / 2.0
			if wanted == 1.0 and by_the_pan and absf(at.x) - half_w > SledView.WIDTH_M / 2.0 \
					and absf(at.y - SledView.TRANSPORT_RADIUS_M) < 0.01:
				down += 1
			elif wanted == 0.0 and by_the_pan \
					and absf(at.x) + SledView.TRANSPORT_RADIUS_M < SledView.WIDTH_M / 2.0 \
					and absf(at.y - SledView.PAN_THICK_M - half_w) < 0.01:
				up += 1
	_expect(down == 2 and up == 2, "the transport wheels beside the pan: %d down outside it, %d up"
			% [down, up] + " flat on it")
	# Turning up or down, no point round either tire passes into the body
	# where it is clad over the wheels.
	var through := 0
	var tire_r := SledView.TRANSPORT_RADIUS_M
	for share: float in [0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9]:
		sled.transport = share
		sled.call("_show_transport")
		for spin: Node3D in sled.get("_transport_spin"):
			for k in 24:
				var angle := TAU * k / 24.0
				for across: float in [-half_w, half_w]:
					var at := sled.to_local(spin.to_global(Vector3(across, tire_r * cos(angle),
							tire_r * sin(angle))))
					if absf(at.x) < SledView.BODY_WIDTH_M / 2.0 \
							and at.y > SledView.BODY_OVER_WHEELS_M:
						through += 1
	sled.transport = 0.0
	sled.call("_show_transport")
	_expect(through == 0, "the transport wheels turn clear of the body: %d points in it" % through)
	# The folding fenders unfolded past the sled's width (they fold in to
	# travel; the width check above leaves them out).
	# They stand angled forward at 45° (their outer ends ahead of their
	# hinges, towards the tractor),
	# and swing a little, within bounds, as the sled jerks.
	for key: String in ["_flap_rad", "_flap_rate_rad_s", "_last_speed_m_s"]:
		sled.set(key, 0.0)
	sled.call("_show_flaps")
	var flaps_ok := 0
	for i in 2:
		var flap := sled.find_child("FoldingFender%d" % i, true, false) as Node3D
		var tip := sled.to_local(flap.to_global(Vector3(0.0, 0.0, 0.0)))
		var hinge := sled.to_local((flap.get_parent() as Node3D).global_position)
		var out_m := absf(tip.x) - absf(hinge.x)
		var ahead_m := hinge.z - tip.z
		if absf(tip.x) > SledView.WIDTH_M / 2.0 and out_m > 0.0 \
				and absf(ahead_m - out_m) < 0.02:
			flaps_ok += 1
	_expect(flaps_ok == 2, "the folding fenders out past the width, forward at 45°: %d"
			% flaps_ok)
	var swung := 0.0
	for i in 30:
		sled.call("_swing_flaps", 1.5 if i < 3 else 0.0, 1.0 / 60.0)
		swung = maxf(swung, absf(sled.flap_angle() - SledView.FOLDING_FENDER_ANGLE_RAD))
	_expect(swung > 0.02 and swung <= SledView.FLAP_MOST_RAD + 0.001,
			"a jolt swings the folding fenders %.3f rad" % swung)
	for i in 600:
		sled.call("_swing_flaps", 0.0, 1.0 / 60.0)
	_expect(absf(sled.flap_angle() - SledView.FOLDING_FENDER_ANGLE_RAD) < 0.005,
			"the folding fenders settle back to 45°")
	# The slabs stand in from the box's back (+z, down the track being -z).
	_expect(sled.weights_shown() >= 2 and sled.slab(0).origin.z > sled.slab(1).origin.z
			and sled.slab(0).origin.z > 0.0, "the first slab at the box's back")
	# The box rides over the wheels' tops.
	var box_bottom_m: float = sled.get("_rail_z_m") + SledView.BOX_LIFT_M
	_expect(box_bottom_m > 2.0 * float(dimensions["sled_wheel_radius_m"]),
			"the box %.2f m up, over the wheels" % box_bottom_m)


# How many lines of sight along the axle go through a rim's model (tools/
# models/rims.py), from its face or its back: past every triangle, or
# meeting only their backs, which are not drawn.
static func _see_through(path: String) -> int:
	var model := (load(path) as PackedScene).instantiate() as Node3D
	var faces := PackedVector3Array()
	for child: Node in model.find_children("*", "MeshInstance3D", true, false):
		var mesh := child as MeshInstance3D
		faces.append_array(mesh.transform * mesh.mesh.get_faces())
	model.free()
	var through := 0
	# The model's axle is glTF's z, its rim 0.5 m round.
	for direction: Vector3 in [Vector3.FORWARD, Vector3.BACK]:
		for radius_m: float in [0.05, 0.2, 0.35, 0.41, 0.46]:
			for k in 7:
				var angle := TAU * (k + 0.3) / 7.0
				var from := Vector3(radius_m * cos(angle), radius_m * sin(angle), 0.0) \
						- 2.0 * direction
				var drawn := false
				for i in range(0, faces.size(), 3):
					# Godot's front faces go round clockwise.
					var normal := (faces[i + 2] - faces[i]).cross(faces[i + 1] - faces[i])
					if normal.dot(direction) < 0.0 and Geometry3D.ray_intersects_triangle(from,
							direction, faces[i], faces[i + 1], faces[i + 2]) != null:
						drawn = true
						break
				if not drawn:
					through += 1
	return through


# Whether `node` is part of a model whose name starts with `prefix`.
static func _under(node: Node, prefix: String) -> bool:
	while node != null:
		if node.name.begins_with(prefix):
			return true
		node = node.get_parent()
	return false


# A mesh's box in the sled's axes.
static func _box_in(sled: Node3D, mesh: MeshInstance3D) -> AABB:
	return sled.global_transform.affine_inverse() * mesh.global_transform * mesh.get_aabb()


# The box round every mesh of the sled's part `part_name`, in the sled's
# axes; empty if it has none.
static func _part_box(sled: Node3D, part_name: String) -> AABB:
	var box := AABB()
	var part := sled.find_child(part_name, true, false)
	if part == null:
		return box
	for child: Node in part.find_children("*", "MeshInstance3D", true, false):
		var mesh_box := _box_in(sled, child as MeshInstance3D)
		box = mesh_box if not box.has_volume() else box.merge(mesh_box)
	return box


# How many people a venue's crowds hold.
static func _people(node: Node) -> int:
	var count := 0
	for child in node.get_children():
		if child is MultiMeshInstance3D and (child as MultiMeshInstance3D).multimesh != null \
				and (child as MultiMeshInstance3D).material_override is ShaderMaterial:
			count += (child as MultiMeshInstance3D).multimesh.instance_count
		count += _people(child)
	return count


static func _has_label(node: Node, text: String) -> bool:
	for child in node.get_children():
		if child is Label3D and (child as Label3D).text == text:
			return true
		if _has_label(child, text):
			return true
	return false


# The stack's smoke: blacker with more fuel than the turbo's boost burns
# cleanly and with the engine lugging, none without fuel; more puffs from
# a more powerful engine, the farm stock engine's the least; each class
# smoking a bit more than the one below, from the club's little grey smoke
# to the Pro Stock's black column, the Super Stock none.
func _check_smoke() -> void:
	_expect(TractorView.soot(0.0, 0.0, 1.0) == 0.0
			and TractorView.soot(1.0, 0.0, 0.0) > TractorView.soot(1.0, 1.0, 0.0)
			and TractorView.soot(1.0, 1.0, 1.0) > TractorView.soot(1.0, 1.0, 0.0)
			and TractorView.soot(1.0, 1.0, 0.0) > TractorView.soot(0.5, 1.0, 0.0)
			and TractorView.soot(1.0, 0.0, 1.0) <= 1.0
			and TractorView.soot(1.0, 0.0, 0.0) < TractorView.soot(1.0, 0.0, 1.0)
			and TractorView.soot(1.0, 1.0, 1.0) < TractorView.soot(1.0, 0.0, 1.0)
			and TractorView.soot(1.0, 0.0, 0.0, false) == TractorView.soot(1.0, 1.0, 0.0),
			"the smoke blacker with the fuel, the turbo lagging and the engine lugging")
	# Full fuel, the boost up: grey from the club's class, a bit blacker
	# each class up, jet black from the Pro Stock's.
	var schemes := TractorLook.schemes()
	var order: Array[String] = ["Standard 3.5 t", "Sport 2.5 t", "Sport 4.5 t",
			"Supersport 3.6 t", "Supersport 4.5 t", "Pro Stock"]
	var shades: Array[float] = []
	for label: String in order:
		var level: float = schemes[label].smoke
		shades.append(TractorView.smoke_colour(TractorView.soot(1.0, 1.0, 0.0, true, level)).v)
	var darker := true
	for i in range(1, shades.size()):
		darker = darker and shades[i] < shades[i - 1]
	_expect(darker and shades[0] > 0.3 and shades[-1] < 0.2
			and schemes["Pro Stock"].smoke == 1.0 and schemes["Super Stock"].smoke == 0.0,
			"each class's smoke blacker than the one below: %s" % [shades])
	_expect(TractorView.smoke_size_of(0.0) == 1.0
			and TractorView.smoke_size_of(68000.0) == 1.0
			and TractorView.smoke_size_of(585000.0) > 2.5
			and TractorView.smoke_size_of(1e9) == TractorView.SMOKE_SIZE_MAX,
			"more smoke from a bigger engine")
	# A flame only from the most powerful engines (the Pro Stock's 2,500 hp,
	# not a Supersport's), at nearly full fuel and boost.
	_expect(TractorView.can_flame(1.85e6) and not TractorView.can_flame(1.5e6),
			"a flame from the Pro Stock's engine only")
	_expect(TractorView.flame_strength(1.0, 1.0, true) == 1.0
			and TractorView.flame_strength(0.95, 0.9, true) > 0.0
			and TractorView.flame_strength(0.95, 0.9, true) < 1.0
			and TractorView.flame_strength(0.5, 1.0, true) == 0.0
			and TractorView.flame_strength(1.0, 0.5, true) == 0.0
			and TractorView.flame_strength(1.0, 1.0, false) == 0.0,
			"the flame only at nearly full fuel and boost, the more the nearer full")
	var tractor: TractorView = _pull.get("tractor_view")
	_expect(tractor.smoke_size >= 1.0 and tractor.smoke_size < 1.05,
			"the farm stock tractor's smoke about the reference's: %.4f" % tractor.smoke_size)
	# The heat's shimmer over the stack at the high graphics level only, the
	# farm tractor smoking its class's little.
	var running := {"throttle": 1.0, "fuel": 1.0, "boost": 1.0, "engine_running": true,
			"engine_omega_rad_s": 200.0}
	var level := Graphics.level
	Graphics.level = Graphics.Level.HIGH
	tractor._show_smoke(running)
	# Blown out in a fast stream, but braked by the air within some metres.
	var exit_m_s := tractor._smoke.initial_velocity_max
	var stops_m := exit_m_s * exit_m_s / (2.0 * tractor._smoke.damping_min)
	_expect(exit_m_s >= 20.0 and stops_m > 5.0 and stops_m < 15.0,
			"on full fuel the smoke streams out at %.1f m/s and stops %.1f m up" % [
			exit_m_s, stops_m])
	var churn: float = tractor._pillar_material.get_shader_parameter("churn")
	_expect(is_equal_approx(churn,
			TractorView.SMOKE_CHURN_PER_M_S * TractorView.SMOKE_EXIT_FULL_FUEL_M_S),
			"the pillar churns with the exit speed: %.2f" % churn)
	# Turning slowly it smokes less, in smaller and fewer puffs, whatever
	# the fuel per stroke; and a puff that has stopped is free to drift off.
	var full_size := tractor._smoke.scale_amount_max
	var full_puffs := tractor._puffs_shown.get_offset(1)
	var slow := running.duplicate()
	slow["engine_omega_rad_s"] = 90.0
	tractor._show_smoke(slow)
	_expect(tractor._smoke.emitting and tractor._smoke.scale_amount_max < 0.7 * full_size
			and tractor._puffs_shown.get_offset(1) < 0.7 * full_puffs,
			"smaller, fewer puffs at low revs: %.2f of %.2f, %.2f of %.2f" % [
			tractor._smoke.scale_amount_max, full_size, tractor._puffs_shown.get_offset(1),
			full_puffs])
	# The size eases: the puffs in the air have it too.
	var slow_size := tractor._smoke.scale_amount_max
	tractor._show_smoke(running, 1.0 / 60.0)
	_expect(tractor._smoke.scale_amount_max > slow_size
			and tractor._smoke.scale_amount_max < lerpf(slow_size, full_size, 0.1),
			"the cloud does not jump in size with the revs: %.2f to %.2f in a frame" % [
			slow_size, tractor._smoke.scale_amount_max])
	_expect(TractorView.smoke_flow(1.0, 100.0, 200.0) == 0.5
			and TractorView.smoke_flow(0.5, 300.0, 200.0) == 0.5,
			"the smoke goes with the fuel and the revs")
	_expect(tractor._smoke.damping_curve.sample(0.0) == 1.0
			and is_zero_approx(tractor._smoke.damping_curve.sample(0.5)),
			"the air brakes a puff only until it has stopped")
	tractor._show_smoke(running)
	var high := tractor._shimmer.visible
	Graphics.level = Graphics.Level.MEDIUM
	tractor._show_smoke(running)
	var medium := tractor._shimmer.visible
	Graphics.level = level
	_expect(high and not medium, "the heat shimmers over the stack on high only")
	# A tractor in the club's class smokes as its look has it.
	var club := TractorView.new()
	root.add_child(club)
	club.look = TractorLook.for_class("Standard 3.5 t", "cab")
	club.build((_pull.get("run") as TractorPullRun).get_dimensions())
	var club_smoke := club.smoke_level
	var club_pillar := club.pillar_m()
	club.look = TractorLook.for_class("Pro Stock", "roll_bar")
	club.build((_pull.get("run") as TractorPullRun).get_dimensions())
	var pro_pillar := club.pillar_m()
	# Pulling hard and driving on, the pillar stands, leaning back, and the
	# puffs leave from high up it; idling, no pillar and the puffs from the
	# stack.
	var pulling := {"throttle": 1.0, "fuel": 1.0, "boost": 1.0, "engine_running": true,
			"engine_omega_rad_s": 200.0, "tractor_speed_m_s": 5.0}
	club._show_smoke(pulling)
	var standing := club._pillar.visible
	var lean := club._pillar_foot.rotation.x
	var puffs_up := club._smoke.position.y - club._stack_out.y
	var idling := pulling.duplicate()
	idling["fuel"] = 0.1
	club._show_smoke(idling)
	var idle_pillar := club._pillar.visible
	var idle_puffs := club._smoke.position.distance_to(club._stack_out)
	club.free()
	_expect(standing and lean > 0.0 and puffs_up > 1.0 and not idle_pillar
			and is_zero_approx(idle_puffs),
			"the pillar on full fuel, leaning back %.2f rad, the puffs %.1f m up; none idling" % [
			lean, puffs_up])
	_expect(club_pillar == 0.0 and is_equal_approx(pro_pillar, TractorView.SMOKE_PILLAR_M),
			"a black pillar out of the Pro Stock's stack, none from the club's: %.1f, %.1f m" % [
			club_pillar, pro_pillar])
	_expect(is_equal_approx(club_smoke, TractorLook.schemes()["Standard 3.5 t"].smoke)
			and club_smoke < TractorLook.DEFAULT_SMOKE,
			"the club's farm tractor smokes as its class: %.2f" % club_smoke)


# The engine's sound: a six at 2500 rpm fires at 125 Hz; louder at full
# throttle than at idle, and silent once the engine stops. Made without an
# audio device (sample_frames()). Silent, it makes no samples at all.
func _check_engine_sound() -> void:
	var pulling: EngineSound = _pull.get("engine_sound")
	_expect(pulling.target_volume() > 0.0,
			"the engine is heard in the pull: %.2f" % pulling.target_volume())
	_expect(absf(EngineSound.firing_hz(2500.0 * TAU / 60.0, 6) - 125.0) < 1e-9,
			"a six at 2500 rpm fires at 125 Hz")
	var sound := EngineSound.new()
	sound.configure({"engine_cylinders": 6, "idle_omega_rad_s": 84.0, "rated_omega_rad_s": 262.0})
	# The RMS level of a quarter second; the mean (no DC offset) and the
	# share of samples past the saturation's knee kept for the checks below.
	var mean := [0.0]
	var bent := [0.0]
	var level := func(snapshot: Dictionary) -> float:
		sound.show_snapshot(snapshot)
		sound.sample_frames(int(EngineSound.MIX_RATE_HZ))  # a second to settle
		sound.peak_before_saturation()  # from here on
		var frames := sound.sample_frames(int(EngineSound.MIX_RATE_HZ / 4.0))
		var sum := 0.0
		var total := 0.0
		var over := 0
		for frame in frames:
			sum += frame.x * frame.x
			total += frame.x
			over += 1 if absf(frame.x) > EngineSound.SATURATION_KNEE else 0
		mean[0] = total / frames.size()
		bent[0] = float(over) / frames.size()
		return sqrt(sum / frames.size())
	var idle: float = level.call({"engine_running": true, "engine_omega_rad_s": 84.0,
			"throttle": 0.0, "boost": 0.0})
	var full: float = level.call({"engine_running": true, "engine_omega_rad_s": 262.0,
			"throttle": 1.0, "boost": 1.0})
	# Loudest, lugging at full throttle: the mix itself stays near the
	# saturation's knee (only its peaks bend), and centred.
	level.call({"engine_running": true, "engine_omega_rad_s": 160.0, "throttle": 1.0,
			"boost": 0.8})
	var mixed_peak := sound.peak_before_saturation()
	_expect(mixed_peak <= 0.85 and bent[0] < 0.02 and absf(mean[0]) < 0.01,
			"the loudest mix near the knee and centred: peak %.2f, %.1f %% bent, mean %.4f" % [
			mixed_peak, 100.0 * bent[0], mean[0]])
	# The saturation: untouched below the knee, a soft bend above it short
	# of full scale at any level the mix reaches, never past it.
	_expect(EngineSound.saturated(0.5) == 0.5 and EngineSound.saturated(-0.5) == -0.5
			and EngineSound.saturated(0.7) < 0.7 and EngineSound.saturated(0.7) > 0.65
			and EngineSound.saturated(2.0) < 1.0 and EngineSound.saturated(-2.0) > -1.0
			and EngineSound.saturated(50.0) <= 1.0 and EngineSound.saturated(-50.0) >= -1.0,
			"saturation linear below the knee, soft above")
	var stopped: float = level.call({"engine_running": false, "engine_omega_rad_s": 0.0,
			"throttle": 0.0, "boost": 0.0})
	_expect(idle > 0.01 and full > 2.0 * idle and stopped < 1e-3,
			"the engine's sound: idle %.3f, full %.3f, stopped %.4f" % [idle, full, stopped])
	_expect(not sound.making(), "silent: no samples made")
	_check_turbo_size()
	_check_turbo_spin_down()
	_check_open_stack()
	_check_web_loops()
	_check_engine_loops()
	sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": 84.0})
	_expect(sound.making(), "running: the samples made again")
	sound.free()


# The turbo's sound grows with its size: a farm tractor's 1 bar turbo
# barely heard, a big one plainly. Each sound is made from the same seed,
# so less the same engine with its turbo unheard (its size 0) what is
# left is the turbo alone.
func _check_turbo_size() -> void:
	_expect(EngineSound.turbo_size_of(1.0) < EngineSound.turbo_size_of(3.0)
			and EngineSound.turbo_size_of(0.0) == 1.0
			and EngineSound.turbo_size_of(100.0) == EngineSound.TURBO_SIZE_MAX,
			"the turbo's size from its boost")
	var frames_of := func(full_boost_bar: float, heard: bool) -> PackedVector2Array:
		var sound := EngineSound.new()
		sound.configure({"engine_cylinders": 6, "idle_omega_rad_s": 84.0,
				"rated_omega_rad_s": 262.0, "full_boost_bar": full_boost_bar})
		if not heard:
			sound.turbo_size = 0.0
		sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": 262.0,
				"throttle": 1.0, "boost": 1.0})
		var frames := sound.sample_frames(int(EngineSound.MIX_RATE_HZ))
		sound.free()
		return frames
	# Less the same engine with the turbo unheard (its size 0, the same
	# boost through the stack): the turbo alone.
	var turbo := func(full_boost_bar: float) -> float:
		var frames: PackedVector2Array = frames_of.call(full_boost_bar, true)
		var without: PackedVector2Array = frames_of.call(full_boost_bar, false)
		var sum := 0.0
		for i in frames.size():
			sum += (frames[i].x - without[i].x) ** 2
		return sqrt(sum / frames.size())
	var small: float = turbo.call(1.0)
	var big: float = turbo.call(4.0)
	_expect(small > 0.0 and big > 2.0 * small,
			"a bigger turbo heard more: %.4f against %.4f" % [big, small])


# The turbo wheel spools up with the boost and, the throttle shut, spins
# down slowly on its own (as TURBO_SPIN_DOWN_S says): its whistle still
# heard falling for seconds.
func _check_turbo_spin_down() -> void:
	var sound := EngineSound.new()
	sound.configure({"engine_cylinders": 6, "idle_omega_rad_s": 141.0,
			"rated_omega_rad_s": 550.0, "full_boost_bar": 4.0})
	sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": 500.0, "throttle": 1.0,
			"boost": 1.0})
	sound.sample_frames(int(EngineSound.MIX_RATE_HZ))
	var spooled := sound.turbo_speed()
	sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": 141.0, "throttle": 0.0,
			"boost": 0.0})
	var spinning_down := func(after_s: float) -> float:
		return EngineSound.TURBO_LOW_SHARE + (spooled - EngineSound.TURBO_LOW_SHARE) \
				* exp(-after_s / EngineSound.TURBO_SPIN_DOWN_S)
	sound.sample_frames(int(EngineSound.MIX_RATE_HZ / 2.0))
	var half_second := sound.turbo_speed()
	sound.sample_frames(int(EngineSound.MIX_RATE_HZ * 4.0))
	var later := sound.turbo_speed()
	# The boost itself falls away over FOLLOW_S first: a little slower.
	var off := 0.03
	_expect(spooled > 0.95 and half_second > 0.5
			and absf(half_second - spinning_down.call(0.5)) < off
			and absf(later - spinning_down.call(4.5)) < off,
			"the turbo spins down slowly: %.2f, %.2f after half a second, %.2f later" % [
			spooled, half_second, later])
	sound.free()


# The open stack: each cylinder's own strength averages out (the lope
# leaves the loudness as it is), and the stack's pops and roar grow with
# the gas a firing pushes out: a Pro Stock's 4 bar against a farm
# tractor's 1. The same turbo's sound in each, and the same seed, so less
# the same engine unboosted (0 bar) what is left is the stack's part the
# boost adds.
func _check_open_stack() -> void:
	var biases := EngineSound.cylinder_biases(6)
	var mean := 0.0
	var spread := 0.0
	for bias in biases:
		mean += bias / biases.size()
		spread = maxf(spread, absf(bias))
	_expect(biases.size() == 6 and absf(mean) < 1e-9 and spread > 0.1,
			"each cylinder its own strength, averaging out: mean %.3f, spread %.2f" % [mean, spread])
	var frames_of := func(full_boost_bar: float) -> PackedVector2Array:
		var sound := EngineSound.new()
		sound.configure({"engine_cylinders": 6, "idle_omega_rad_s": 84.0,
				"rated_omega_rad_s": 262.0, "full_boost_bar": full_boost_bar})
		sound.turbo_size = 1.0
		sound.full_boost_bar = full_boost_bar
		sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": 262.0,
				"throttle": 1.0, "boost": 1.0})
		var frames := sound.sample_frames(int(EngineSound.MIX_RATE_HZ))
		sound.free()
		return frames
	var unboosted: PackedVector2Array = frames_of.call(0.0)
	var stack := func(full_boost_bar: float) -> float:
		var frames: PackedVector2Array = frames_of.call(full_boost_bar)
		var sum := 0.0
		for i in frames.size():
			sum += (frames[i].x - unboosted[i].x) ** 2
		return sqrt(sum / frames.size())
	var farm: float = stack.call(1.0)
	var pro: float = stack.call(4.0)
	_expect(farm > 0.0 and pro > 2.5 * farm,
			"a bigger boost pops and roars more: %.4f against %.4f" % [pro, farm])


# The Super Stock's and the Pro Stock's sound: loops made ahead, every one
# there, all of the same length and rate so that one pitch keeps them at the
# same crank angle; the class's look names whose; the throttle and the
# engine's power choose the state heard and how loud, its speed the pitch and
# the loops.
func _check_engine_loops() -> void:
	var sound := EngineSound.new()
	_pull.add_child(sound)
	var run := func(rpm: float, throttle: float, boost: float, power_w: float,
			seconds: float) -> void:
		sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": rpm * TAU / 60.0,
				"throttle": throttle, "boost": boost, "engine_power_w": power_w})
		for i in int(seconds * 60.0):
			sound._process(1.0 / 60.0)
	var super_stock := TractorLook.for_class("Super Stock", "cab").sound
	sound.configure({"engine_cylinders": 6, "full_boost_bar": 10.0, "methanol": true,
			"max_net_power_w": 3e6}, super_stock)
	var loops := sound.made_ahead
	_expect(loops.engine_name == EngineLoops.SUPER_STOCK, "a Super Stock: its own loops")
	_check_loops_alike(loops)
	run.call(1500.0, 0.0, 0.0, 0.0, 1.0)
	_expect(loops.players()[0].playing and loops.state_level(EngineLoops.SHUT) > 0.9
			and loops.state_level(EngineLoops.BOOST) < 0.01
			and absf(loops.players()[0].pitch_scale - 0.5) < 0.01
			and absf(db_to_linear(loops.players()[0].volume_db) - EngineLoops.SHUT_LEVEL) < 0.01,
			"idling: the shut loops, quieter than revved up")
	var idling := 0.0
	for level: float in loops.get("_levels"):
		idling += level
	_expect(idling > 0.3 and idling < 0.55, "idling, the shut loops at their own level: %.2f" % idling)
	run.call(6000.0, 1.0, 1.0, 0.0, 1.0)
	var unloaded := db_to_linear(loops.players()[0].volume_db)
	_expect(loops.state_level(EngineLoops.OPEN) > 0.9 and loops.state_level(EngineLoops.SHUT) < 0.01
			and loops.state_level(EngineLoops.BOOST) < 0.01,
			"the throttle open, nothing pulled yet: the open loops, boost or not")
	# The throttle open, the boost and the speed the same: the power is heard.
	run.call(6000.0, 1.0, 1.0, 2e6, 1.0)
	var weak := db_to_linear(loops.players()[0].volume_db)
	run.call(6000.0, 1.0, 1.0, 3.2e6, 1.0)
	var strong := db_to_linear(loops.players()[0].volume_db)
	_expect(loops.state_level(EngineLoops.BOOST) > 0.9 and loops.state_level(EngineLoops.OPEN) < 0.01
			and strong > 1.25 * weak and weak > 1.25 * unloaded,
			"the harder it pulls, the louder: %.2f, %.2f, %.2f" % [unloaded, weak, strong])
	# One player for all the loops, so one pitch keeps them together without
	# locking the mixer (on Android a buffer of silence each time).
	var pitch := loops.players()[0].pitch_scale
	var together := loops.players()[0].stream as AudioStreamSynchronized
	_expect(together != null and together.stream_count == loops.loops().size()
			and loops.players().size() == 1 and absf(pitch - 2.0) < 0.01,
			"every engine loop in one stream at the engine's pitch: %.2f" % pitch)
	_check_loops_apart(loops)
	# Letting off, the turbos blow off once; not again idling, nor without boost.
	_expect(not loops.blowing_off(), "no blow-off while it pulls")
	run.call(5500.0, 0.0, 0.1, 0.0, 0.1)
	_expect(loops.blowing_off(), "the throttle shut under boost: the turbos blow off")
	loops.get("_blow_off").stop()
	run.call(1500.0, 0.0, 0.8, 0.0, 0.5)
	_expect(not loops.blowing_off(), "once only")
	run.call(3000.0, 1.0, 0.05, 0.0, 1.0)
	run.call(3000.0, 0.0, 0.05, 0.0, 0.1)
	_expect(not loops.blowing_off(), "a blip without boost blows nothing off")
	# The diesels cut from held speeds, each its own: louder pulling than
	# revved up, and their turbos blow off.
	var diesels := {"Pro Stock": EngineLoops.PRO_STOCK,
			"Supersport 3.6 t": EngineLoops.SUPERSPORT_3600,
			"Supersport 4.5 t": EngineLoops.SUPERSPORT_4500}
	for label: String in diesels:
		var engine := {"engine_cylinders": 6, "full_boost_bar": 3.0, "methanol": false,
				"max_net_power_w": 7.5e5}
		sound.configure(engine, TractorLook.for_class(label, "cab").sound)
		loops = sound.made_ahead
		_expect(loops.engine_name == diesels[label], "a %s: its own loops" % label)
		sound.configure(engine, TractorLook.for_class(label, "cab").sound)
		_expect(sound.made_ahead == loops, "the same engine again: the same loops")
		_check_loops_alike(loops)
		run.call(3000.0, 1.0, 1.0, 0.0, 1.0)
		var revved := db_to_linear(loops.players()[0].volume_db)
		run.call(3000.0, 1.0, 1.0, 8e5, 1.0)
		_expect(loops.players()[0].playing and loops.state_level(EngineLoops.BOOST) > 0.9
				and db_to_linear(loops.players()[0].volume_db) > 1.5 * revved
				and absf(loops.players()[0].pitch_scale - 1.0) < 0.01,
				"the %s at full power: its loops, louder than unloaded" % label)
		run.call(3000.0, 0.0, 0.1, 0.0, 0.1)
		_expect(loops.blowing_off(), "the %s let off: its turbo blows off" % label)
	# A Pro Stock at its own speed and power: past its fastest loop, on that one.
	sound.configure({"engine_cylinders": 6, "full_boost_bar": 4.0, "methanol": false,
			"max_net_power_w": 2e6}, TractorLook.for_class("Pro Stock", "cab").sound)
	loops = sound.made_ahead
	run.call(5400.0, 1.0, 1.0, 2.1e6, 1.0)
	_expect(loops.players()[0].playing and loops.state_level(EngineLoops.BOOST) > 0.9
			and absf(loops.players()[0].pitch_scale - 1.8) < 0.01,
			"the Pro Stock at 5400 rpm and full power: its loops at its pitch")
	# Another engine next: these loops fall silent and stop.
	sound.configure({"engine_cylinders": 6, "full_boost_bar": 4.0},
			TractorLook.for_class("Sport 4.5 t", "cab").sound)
	run.call(1500.0, 0.0, 0.0, 0.0, 1.0)
	_expect(not loops.players()[0].playing and sound.making(),
			"an engine without loops of its own: the loops stop")
	# A scripted run names no class: methanol still sounds as a Super Stock.
	sound.configure({"engine_cylinders": 6, "full_boost_bar": 10.0, "methanol": true})
	_expect(sound.made_ahead.engine_name == EngineLoops.SUPER_STOCK, "methanol, no class named")
	sound.queue_free()


# The web's way, tried here: a player for each loop, all at one pitch, each
# as loud as `together` has it in its one stream.
func _check_loops_apart(together: EngineLoops) -> void:
	var apart := EngineLoops.new(together.engine_name, true)
	_pull.add_child(apart)
	apart.max_power_w = together.max_power_w
	apart.show_snapshot({"engine_running": true, "engine_omega_rad_s": 6000.0 * TAU / 60.0,
			"throttle": 1.0, "boost": 1.0, "engine_power_w": 3.2e6})
	for i in 60:
		apart.advance(1.0 / 60.0)
	# After a second the whole is at full volume, which a player of its own
	# has in its level and the one stream has not.
	var stream := together.players()[0].stream as AudioStreamSynchronized
	var alike := apart.players().size() == apart.loops().size()
	for i in apart.loops().size():
		var player := apart.players()[i]
		alike = alike and player.playing and player.stream == apart.loops()[i] \
				and absf(player.pitch_scale - 2.0) < 0.01 \
				and absf(db_to_linear(player.volume_db)
				- db_to_linear(stream.get_sync_stream_volume(i))) < 0.01
	_expect(alike, "the web's loops, each its own player: at one pitch, as loud")
	apart.queue_free()


# An engine's loops: all there, looping, as long and at one rate, so they
# stay at the same crank angle; and at any speed blended level.
func _check_loops_alike(loops: EngineLoops) -> void:
	var length_s := 0.0
	var rate_hz := 0
	var alike := true
	for i in loops.loops().size():
		var wav := loops.loops()[i] as AudioStreamWAV
		if wav == null:
			_expect(false, "%s: engine loop %d is missing" % [loops.engine_name, i])
			continue
		length_s = wav.get_length() if i == 0 else length_s
		rate_hz = wav.mix_rate if i == 0 else rate_hz
		alike = alike and wav.loop_mode == AudioStreamWAV.LOOP_FORWARD \
				and absf(wav.get_length() - length_s) < 1e-6 and wav.mix_rate == rate_hz
	_expect(alike and length_s > 1.0, "%s: the loops all as long, at one rate: %.2f s, %d Hz" % [
			loops.engine_name, length_s, rate_hz])
	var by_speed: Dictionary = EngineLoops.ENGINES[loops.engine_name]["loops"][EngineLoops.BOOST]
	for rpm: float in [500.0, 1500.0, 2000.0, 3500.0, 6000.0, 7000.0]:
		var sum := 0.0
		for weight in EngineLoops.speed_weights(by_speed.keys(), rpm):
			sum += weight
		_expect(sum > 0.99 and sum < 1.2, "a speed's loops blended level at %.0f rpm: %.2f" % [
				rpm, sum])


# The web's way, tried here: the engine's sound made ahead as two seamless
# loops for this engine, idling and pulling; their pitch follows the
# engine's speed, the throttle blends from one to the other, and silent
# they stop.
func _check_web_loops() -> void:
	var sound := EngineSound.new()
	sound.loops = true
	_pull.add_child(sound)
	sound.configure({"engine_cylinders": 6, "idle_omega_rad_s": 84.0, "rated_omega_rad_s": 262.0})
	var loop: AudioStreamWAV = sound.load_loop.stream
	_expect(loop != null and loop.loop_mode == AudioStreamWAV.LOOP_FORWARD
			and loop.loop_end > int(EngineSound.MIX_RATE_HZ * 0.4), "a loop made for the web")
	# Seamless: the step from the loop's end to its start is no bigger than
	# its steps elsewhere.
	var data := loop.data
	var last := data.decode_s16((loop.loop_end - 1) * 2)
	var seam := absi(data.decode_s16(0) - last)
	var biggest := 0
	for i in range(1, loop.loop_end):
		biggest = maxi(biggest, absi(data.decode_s16(i * 2) - data.decode_s16((i - 1) * 2)))
	_expect(seam <= biggest, "the loop seamless: %d at the seam, %d at most elsewhere" % [seam,
			biggest])
	sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": 262.0, "throttle": 1.0,
			"boost": 1.0})
	for i in 30:
		sound._process(1.0 / 60.0)
	_expect(sound.load_loop.playing and sound.load_loop.volume_db > sound.idle_loop.volume_db
			and absf(sound.load_loop.pitch_scale - 1.0) < 0.05,
			"pulling: the pulling loop at its own pitch, louder: %.1f dB, %.1f dB, x%.2f" % [
			sound.load_loop.volume_db, sound.idle_loop.volume_db, sound.load_loop.pitch_scale])
	# Lugging, louder than the loop was made: never above its own level.
	sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": 160.0, "throttle": 1.0,
			"boost": 0.8})
	for i in 30:
		sound._process(1.0 / 60.0)
	_expect(sound.load_loop.volume_db <= 0.0, "lugging: no gain past the loop's own level: %.1f dB"
			% sound.load_loop.volume_db)
	# A second sound for the same engine uses the loops made for the first.
	var again := EngineSound.new()
	again.loops = true
	_pull.add_child(again)
	again.configure({"engine_cylinders": 6, "idle_omega_rad_s": 84.0, "rated_omega_rad_s": 262.0})
	_expect(again.load_loop.stream == sound.load_loop.stream, "the loops made once per engine")
	again.queue_free()
	sound.show_snapshot({"engine_running": false})
	for i in 60:
		sound._process(1.0 / 60.0)
	_expect(not sound.load_loop.playing and not sound.idle_loop.playing, "silent: the loops stop")
	sound.queue_free()


# A pull whose numbers went wrong (NaN) spoils that pull only: the next one
# sets the cameras and the tractor's wheels up afresh.
func _check_recovers() -> void:
	var run: TractorPullRun = _pull.get("run")
	var view := TractorView.new()
	root.add_child(view)
	view.build(run.get_dimensions())
	var broken := run.get_snapshot()
	for key: String in ["rear_left_omega_rad_s", "rear_right_omega_rad_s", "tractor_speed_m_s", "fuel",
			"boost"]:
		broken[key] = NAN
	view.show_snapshot(broken, 0.1)
	view.build(run.get_dimensions())
	view.show_snapshot(run.get_snapshot(), 0.1)
	var tires := view.find_children("Tire", "", true, false)
	_expect(tires.size() == 4, "four tires: %d" % tires.size())
	for tire: Node3D in tires:
		_expect(tire.global_transform.is_finite(), "a tire drawn again on the next pull")
	_expect(is_finite(view.get("_eased_flow")), "the smoke flows again on the next pull")
	view.queue_free()

	var rig := CameraRig.new()
	root.add_child(rig)
	rig.show_hitch(true, NAN, NAN)
	rig.show_tow(true)
	rig.follow_tow(Vector3(NAN, 0.0, NAN), 0.1)
	rig.follow(Vector3(NAN, 0.0, NAN), 0.1, true, NAN)
	rig.reset_framing()
	rig.follow(Vector3.ZERO, 0.0, false, 0.0)
	rig.show_hitch(true, 3.0, 0.0)
	rig.show_tow(true)
	rig.follow_tow(Vector3.ZERO, 0.1)
	rig.follow(Vector3.ZERO, 0.1, true, 0.0)
	var cameras: Array[Camera3D] = rig.get("_cameras").duplicate()
	cameras.append(rig.get("_hitch_camera"))
	cameras.append(rig.get("_tow_camera"))
	for i in cameras.size():
		_expect(cameras[i].global_transform.is_finite(), "camera %d sees the next pull" % i)
	rig.queue_free()


# The close camera stands just behind the tractor, which fills about two
# thirds of its height, turning with it; the cab camera rides on the
# tractor; next() goes round every view and back.
func _check_cameras(cameras: CameraRig, tractor: TractorView) -> void:
	var close: Camera3D = cameras.get("_cameras")[CameraRig.View.CLOSE]
	var target := tractor.global_position
	cameras.follow(target, 0.0, false, 0.0)
	# Down the track is -z (TrackSpace): behind is +z.
	var behind_m := (close.global_position - target).z
	_expect(is_equal_approx(behind_m, CameraRig.CLOSE_BACK_M) and close.global_position.y > target.y,
			"the close camera just behind and over the tractor: %.1f m" % behind_m)
	# The tractor's height from the ground to its top (its cab camera's
	# eyes, a little under its roof or helmet) on the screen.
	var height_px := root.get_visible_rect().size.y
	var top_px := close.unproject_position(cameras.cab.global_position + Vector3.UP * 0.4).y
	var ground_px := close.unproject_position(target).y
	var share := (ground_px - top_px) / height_px
	_expect(share > 0.45 and share < 0.85 and top_px > 0.0,
			"the tractor fills about two thirds of the close camera's height: %.2f" % share)
	# The tractor turned: the camera turns with it, still as far back.
	var heading_rad := 0.3
	cameras.follow(target, 0.0, false, heading_rad)
	var back := TrackSpace.point(-cos(heading_rad), -sin(heading_rad), 0.0)
	_expect(close.is_position_in_frustum(target)
			and close.is_position_in_frustum(cameras.cab.global_position)
			and is_equal_approx((close.global_position - target).dot(back), CameraRig.CLOSE_BACK_M),
			"turned, the close camera behind the tractor along its heading")
	var chase: Camera3D = cameras.get("_cameras")[CameraRig.View.CHASE]
	_expect((chase.global_position - target).dot(back) > -CameraRig.CHASE_OFFSET.x * 0.9,
			"the chase camera turns with the tractor too")
	cameras.follow(target, 0.0, false, 0.0)
	_expect(cameras.cab != null and tractor.is_ancestor_of(cameras.cab),
			"the cab camera rides on the tractor")
	# Looking ahead the driver sees the dashboard's dials and the wheel's rim.
	var rev: Node3D = tractor.get("_rev_needle")
	var boost: Node3D = tractor.get("_boost_needle")
	var steering_wheel: Node3D = tractor.get("_steering_wheel")
	_expect(cameras.cab.is_position_in_frustum(rev.global_position)
			and cameras.cab.is_position_in_frustum(boost.global_position)
			and cameras.cab.is_position_in_frustum(steering_wheel.global_transform
				* Vector3(0.0, 0.0, -TractorView.WHEEL_RADIUS_M)),
			"the cab camera sees the dials and the steering wheel")
	# The needles sweep clockwise (rotation.z falls) as the engine speeds up
	# and the boost builds; the wheel turns with the front wheels, left
	# (positive) one way.
	tractor.show_cockpit({"steering_rad": 0.0, "engine_omega_rad_s": 80.0, "boost": 0.1})
	var slow_rev := rev.rotation.z
	var low_boost := boost.rotation.z
	tractor.show_cockpit({"steering_rad": 0.1, "engine_omega_rad_s": 220.0, "boost": 0.8})
	_expect(rev.rotation.z < slow_rev and boost.rotation.z < low_boost,
			"the needles rise with the engine's speed and the boost")
	_expect(is_equal_approx(steering_wheel.rotation.y, 0.1 * TractorView.STEERING_RATIO),
			"the steering wheel turns with the front wheels")
	_check_driver_motion(tractor)
	_check_helpers()
	# In reverse it looks back over the seat: the backs of both rear wheels
	# (the tractor's own reference) and the chain leaving the hitch in view.
	cameras.set_reversing(true)
	cameras.follow(target, 0.0, false, 0.0)
	var r: float = tractor.get("_rear_radius_m")
	var basis := tractor.global_transform.basis
	var wheel_backs := true
	for wheel: Node3D in [tractor.get("_rear_left"), tractor.get("_rear_right")]:
		wheel_backs = wheel_backs and cameras.cab.is_position_in_frustum(
				wheel.global_position + basis * TrackSpace.point(-0.8 * r, 0.0, 0.7 * r))
	var chain := tractor.hitch_position() + basis * TrackSpace.point(-1.0, 0.0, 0.0)
	_expect(wheel_backs and cameras.cab.is_position_in_frustum(chain),
			"in reverse the cab camera sees the backs of the rear wheels and the chain at the hitch")
	cameras.set_reversing(false)
	cameras.follow(target, 0.0, false, 0.0)
	var seen: Array[Camera3D] = []
	for i in CameraRig.View.size():
		var current := cameras.current_camera()
		_expect(current.is_current(), "view %d is current" % cameras.view)
		seen.append(current)
		cameras.next()
	_expect(cameras.view == CameraRig.View.CHASE and seen.has(cameras.cab),
			"next() goes round every view, the cab too")
	_check_hitch_camera(cameras)


# The hitch from the side while it meets the hook, back to the view picked
# after; a tap dismisses it to the view picked; never from the cab. In
# reverse the cab camera looks back, and ahead again after.
func _check_hitch_camera(cameras: CameraRig) -> void:
	var chain_m := 1.15
	var near := {"stage": "to_the_sled", "hitch_to_hook_m": 2.0, "hitch_along_m": 2.0,
			"hitch_across_m": 0.3, "gear": -1}
	_expect(_pull.framing_hitch(near, chain_m), "the last metre to the hook: framed")
	near["gear"] = 1
	_expect(not _pull.framing_hitch(near, chain_m), "driving forwards in front of it: not framed")
	near["gear"] = -1
	near["hitch_to_hook_m"] = 4.0
	_expect(not _pull.framing_hitch(near, chain_m), "further out: the view behind to steer by")
	near["hitch_to_hook_m"] = 2.0
	near["gear"] = 3
	near["hitch_across_m"] = 4.0
	_expect(not _pull.framing_hitch(near, chain_m), "passing beside the sled: not framed")
	near["hitch_along_m"] = -1.0
	near["gear"] = -1
	_expect(not _pull.framing_hitch(near, chain_m), "behind the hook: not framed")
	_expect(_pull.framing_hitch({"stage": "releasing", "gear": -1}, chain_m)
			and not _pull.framing_hitch({"stage": "releasing", "gear": 2}, chain_m),
			"backing off in R after the pull: framed")

	# The following cameras look back while the tractor drives backwards off
	# the chain, keep looking back while it barely moves, and never on it.
	var off := {"chain_hooked": false, "tractor_speed_m_s": -1.0}
	_expect(_pull.driving_back(off, false), "backing off the chain: looking back")
	off["tractor_speed_m_s"] = -0.1
	_expect(_pull.driving_back(off, true) and not _pull.driving_back(off, false),
			"barely moving: as before")
	off["tractor_speed_m_s"] = 1.0
	_expect(not _pull.driving_back(off, true), "forwards: looking ahead")
	_expect(not _pull.driving_back({"chain_hooked": true, "tractor_speed_m_s": -1.0}, true),
			"on the chain (releasing): never")

	# The sled's lamp stays green from the slack taken up through the pull,
	# though the chain eases while the tractor waits for the flag.
	_expect(SledView.lamp_colour({"stage": "waiting_for_the_flag", "chain_tension_n": 200.0},
			1000.0) == SledView.LAMP_GREEN
			and SledView.lamp_colour({"stage": "pulling", "chain_tension_n": 0.0}, 1000.0)
			== SledView.LAMP_GREEN
			and SledView.lamp_colour({"stage": "taking_up_slack", "chain_tension_n": 200.0},
			1000.0) == SledView.LAMP_DARK, "the lamp green from the slack taken up")

	var picked := cameras.view
	cameras.show_hitch(true, 3.0, 0.0)
	_expect(cameras.showing_hitch() and cameras.current_camera().is_current(), "the hitch shown")
	cameras.next()
	_expect(not cameras.showing_hitch() and cameras.view == picked, "a tap: back to the view picked")
	cameras.show_hitch(false)
	cameras.show_hitch(true, 3.0, 0.0)
	_expect(cameras.showing_hitch(), "wanted again: shown again")
	cameras.show_hitch(false)
	_expect(not cameras.showing_hitch() and cameras.view == picked, "off: the view picked")
	var ahead := cameras.cab.position
	cameras.set_reversing(true)
	cameras.follow(Vector3.ZERO, 0.0, false)
	_expect(is_equal_approx(cameras.cab.rotation.y, PI), "reversing: the cab looks back")
	cameras.set_reversing(false)
	cameras.follow(Vector3.ZERO, 0.0, false)
	_expect(cameras.cab.position.is_equal_approx(ahead) and is_zero_approx(cameras.cab.rotation.y),
			"the cab looks ahead again")


# The front of the plate model's sheet (its node "plate"; its flanges, bent
# forward at its sides, clear the cage), as global z (behind is +z).
# The world box round `node` and every mesh under it (empty without one).
# The height of the line from `eye` to `to` (track z, height) at track z
# `at_z` [m].
func _sightline_y(eye: Vector3, to: Vector2, at_z: float) -> float:
	return eye.y + (to.y - eye.y) * (at_z - eye.z) / (to.x - eye.z)


func _box_of(node: Node) -> AABB:
	var box := AABB()
	var first := true
	var meshes: Array[Node] = [] if node == null else node.find_children("*", "MeshInstance3D",
			true, false)
	if node is MeshInstance3D:
		meshes.append(node)
	for child: Node in meshes:
		var mesh := child as MeshInstance3D
		var part := mesh.global_transform * mesh.get_aabb()
		box = part if first else box.merge(part)
		first = false
	return box


func _sheet_front_z(shield: Node) -> float:
	var sheet := shield.find_child("plate", true, false) as MeshInstance3D
	return -INF if sheet == null else (sheet.global_transform * sheet.get_aabb()).position.z
