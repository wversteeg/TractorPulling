# The menus for the store page's pictures (store/README.md): the garage, the
# pit board and the dealer of a career under way, in one language, saved as
# `<out_dir>/<screen>.jpg`. Needs a display (or Xvfb) and a renderer:
#
#   godot --fixed-fps 60 --rendering-method gl_compatibility --resolution 1920x1080 \
#       --path app/godot --script res://tests/store_screens.gd -- <en|nl> <out_dir>
extends SceneTree

# The Supersport 4.5 t at top: its garage and pit board have the most to show.
const RUNG := 7
# The dealer with the most different models: the Super Stock's.
const DEALER_RUNG := 10
const SEED := 2026
# To buy each part's first stage with, and what is left to show after it.
const MONEY_EUR := 200_000
const MONEY_LEFT_EUR := 14_500
# Drawn before a picture, so the screen has laid itself out and the tractor
# in it is lit.
const SETTLE_FRAMES := 20
const JPG_QUALITY := 0.92

var _out_dir := ""


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() != 2:
		push_error("usage: -- <en|nl> <out dir>")
		quit(2)
		return
	_out_dir = args[1]
	DirAccess.make_dir_recursive_absolute(_out_dir)
	_shoot.call_deferred(args[0])


func _shoot(language: String) -> void:
	var pull: Node = (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	# Nothing of this machine's own game, and nothing kept.
	for path: String in ["settings_path", "save_path", "guide_path"]:
		pull.set(path, "")
	pull.set("season_seed", SEED)
	pull.set("language", language)
	root.add_child(pull)
	await process_frame
	Texts.apply(language)
	var event: TractorPullEvent = pull.get("event")
	_career(event, RUNG)
	pull.call("_show_garage")
	await _save("garage")
	event.start_event()
	pull.call("_show_setup", true)
	await _save("pit_board")
	event.new_career_at(DEALER_RUNG, SEED)
	pull.call("_show_dealer", false)
	await _save("dealer")
	quit()


# A new career on `rung` with a tractor bought and each part a stage up.
func _career(event: TractorPullEvent, rung: int) -> void:
	event.new_career_at(rung, SEED)
	event.add_money(MONEY_EUR)
	event.buy_tractor(0, 0)
	for i in (event.get_garage()["upgrades"] as Array).size():
		event.buy_upgrade(i)
	event.add_money(MONEY_LEFT_EUR - int(event.get_garage()["money_eur"]))


func _save(screen: String) -> void:
	for i in SETTLE_FRAMES:
		await process_frame
	var path := "%s/%s.jpg" % [_out_dir, screen]
	root.get_texture().get_image().save_jpg(path, JPG_QUALITY)
	print("saved ", path)
