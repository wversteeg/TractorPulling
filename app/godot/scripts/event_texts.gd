# How the event and the season read: the rows of the boards and the lines
# about a pull, from TractorPullEvent's log entries and standings.
class_name EventTexts
extends RefCounted

const KINDS := {
	"test": "test pull",
	"competition": "pull",
	"repull": "re-pull",
	"pull_off": "pull-off",
}


# What kind of pull the player pulls next, from TractorPullEvent.get_event().
static func pull_name(kind: String, pull_off_round: int) -> String:
	if kind == "pull_off":
		return Texts.t("Pull-off %d") % pull_off_round
	var text := Texts.t(String(KINDS.get(kind, kind)))
	return text.left(1).to_upper() + text.substr(1)


# Where a pull got: past the line in force before it, a full pull (the
# event judges it). A test pull that moves the line out (110, 115 or
# 120 m) is not one: it counts its distance.
static func reach(entry: Dictionary) -> String:
	if entry["disqualified"]:
		return Texts.t("out of bounds")
	if entry["full_pull"]:
		return Texts.t("FULL PULL")
	return metres(float(entry["reached_m"]))


# "87.42 m".
static func metres(distance_m: float) -> String:
	return "%s m" % Texts.number(distance_m, 2)


# What the sled operator did after a test pull, or that the puller moved
# back to pull again later; "" for nothing.
static func verdict(entry: Dictionary) -> String:
	var moved: int = entry.get("moved_back", 0)
	if moved > 0:
		return Texts.n("moves back %d place, pulls again later",
				"moves back %d places, pulls again later", moved)
	var steps: int = entry.get("steps", 0)
	match entry.get("change", "none"):
		"lighter":
			return Texts.n("sled lighter, %d step", "sled lighter, %d steps", steps)
		"heavier":
			return Texts.n("sled heavier, %d step", "sled heavier, %d steps", steps)
		"line_extended":
			return Texts.t("line to %.0f m") % float(entry["full_pull_m"])
		"trouble":
			return Texts.t("sled kept: tractor trouble?")
	return ""


# A row of the event board for a log entry: who, what, how far, and the
# operator's verdict or the decision.
static func log_row(entry: Dictionary) -> PackedStringArray:
	if entry.has("deciding"):
		var keeps: bool = entry["keep"]
		return PackedStringArray([_name_of(entry), Texts.t("decides"),
				Texts.t("keeps the test pull") if keeps else Texts.t("pulls again"), ""])
	var who := who_text(entry)
	var kind: String = entry["kind"]
	var what := pull_name(kind, entry["pull_off_round"]).to_lower()
	if int(entry.get("moved_back", 0)) > 0:
		return PackedStringArray([who, what, Texts.t("stopped short"), verdict(entry)])
	if entry.get("withdrew", false):
		return PackedStringArray([who, what, Texts.t("left the event"), ""])
	return PackedStringArray([who, what, reach(entry), verdict(entry)])


# Who pulled: the name, and "(guest)" after a guest's, who pulls at this
# event only, not in the competition. The player ("You") is in the game's
# language, a puller's own name as it is.
static func who_text(line: Dictionary) -> String:
	var name := _name_of(line)
	return Texts.t("%s (guest)") % name if line.get("guest", false) else name


static func _name_of(line: Dictionary) -> String:
	var name: String = line["name"]
	return Texts.t("You") if name == "You" else name


# The main round's result of a line of the standings.
static func main_result(line: Dictionary) -> String:
	if line.get("did_not_start", false):
		return "DNS"
	if line.get("withdrawn", false) and not line.get("made_pull_off", false):
		return Texts.t("out of bounds, DNF") if line["disqualified"] else "DNF"
	if line["disqualified"]:
		return Texts.t("out of bounds")
	if line["full_pull"]:
		return Texts.t("full pull")
	return metres(float(line["distance_m"]))


# A row of the event's standings: place, who, the result that counts (the
# main round's, then each pull-off's) and the points the place scores in
# the championship ("guest" for a guest, outside it). Who left the event
# reads DNS (before hooking on) or DNF; in the pull-off, after their main
# round's result.
static func standing_row(line: Dictionary) -> PackedStringArray:
	var result := main_result(line)
	var left_pull_off: bool = line.get("withdrawn", false) and line.get("made_pull_off", false)
	var rounds: PackedFloat64Array = line.get("pull_off_distances_m", PackedFloat64Array())
	for i in rounds.size():
		result += Texts.t(", pull-off %s") % metres(rounds[i]) if rounds.size() == 1 \
				else Texts.t(", pull-off %d: %s") % [i + 1, metres(rounds[i])]
	if left_pull_off:
		result += Texts.t(", pull-off DNF")
	return PackedStringArray(["%d." % int(line["place"]), who_text(line), result,
			Texts.t("guest") if line.get("guest", false) else points_text(int(line.get("points", 0)))])


# What the season paid for the championship `place` (1 the title): " The
# season pays you € … for …", or "" when it paid nothing.
static func season_prize(prize_eur: int, place: int) -> String:
	if prize_eur <= 0:
		return ""
	if place <= 1:
		return Texts.t(" The season pays you %s for the title.") % GarageScreen.euros(prize_eur)
	return Texts.t(" The season pays you %s for your %s place.") % [
			GarageScreen.euros(prize_eur), Texts.ordinal(place)]


# "1 point", "17 points".
static func points_text(points: int) -> String:
	return Texts.n("%d point", "%d points", points)


# The rows of the event's log (one per entry, as log_row()) to show in
# bold: each puller's pull that counts in the main round (their last pull,
# or the test pull they kept), the competitors' best `places` of them (the
# pull-off's places, TractorPullEvent.get_event()) and a guest's further
# than the last of those, who would pull off too; and the best pull of the
# pull-off round under way, the one to beat.
static func leading_rows(log: Array, places: int) -> PackedInt32Array:
	var counting := {}
	var pull_off_round := 0
	var best_pull_off := -1
	for i in log.size():
		var entry: Dictionary = log[i]
		if entry.has("deciding") or int(entry.get("moved_back", 0)) > 0 \
				or entry.get("withdrew", false):
			continue
		if entry["kind"] == "pull_off":
			var round: int = entry["pull_off_round"]
			if round != pull_off_round:
				pull_off_round = round
				best_pull_off = -1
			if best_pull_off < 0 or _distance(entry) > _distance(log[best_pull_off]):
				best_pull_off = i
			continue
		counting[int(entry["puller"])] = i
	var rows: Array = counting.values()
	rows.sort_custom(func(a: int, b: int) -> bool:
		return _distance(log[a]) > _distance(log[b]))
	var competitors := rows.filter(func(i: int) -> bool: return not log[i].get("guest", false))
	var out := PackedInt32Array(competitors.slice(0, places))
	var last := -INF if out.size() < places else _distance(log[out[out.size() - 1]])
	for i: int in rows:
		if log[i].get("guest", false) and _distance(log[i]) > last:
			out.append(i)
	if best_pull_off >= 0:
		out.append(best_pull_off)
	return out


static func _distance(entry: Dictionary) -> float:
	return 0.0 if entry["disqualified"] else float(entry["reached_m"])


# The event's results, a row for every puller in the standings
# (TractorPullEvent.get_standings()), best first.
static func standing_rows(standings: Array) -> Array[PackedStringArray]:
	var rows: Array[PackedStringArray] = []
	for line: Dictionary in standings:
		rows.append(standing_row(line))
	return rows


# The standings in short: place, who and the distance of their last pull
# (the last pull-off's, or the main round's result).
static func short_standing_rows(standings: Array) -> Array[PackedStringArray]:
	var rows: Array[PackedStringArray] = []
	for line: Dictionary in standings:
		var rounds: PackedFloat64Array = line.get("pull_off_distances_m", PackedFloat64Array())
		var last := main_result(line)
		if line.get("withdrawn", false) and line.get("made_pull_off", false):
			last = "DNF"
		elif not rounds.is_empty():
			last = metres(rounds[rounds.size() - 1])
		rows.append(PackedStringArray(["%d." % int(line["place"]), who_text(line), last]))
	return rows


# The championship, a row for every puller (get_season_standings()).
static func season_rows(standings: Array) -> Array[PackedStringArray]:
	var rows: Array[PackedStringArray] = []
	for line: Dictionary in standings:
		rows.append(season_row(line))
	return rows


# Which of those rows are the player's (puller 0), to highlight.
static func player_rows(standings: Array) -> PackedInt32Array:
	var rows := PackedInt32Array()
	for i in standings.size():
		if int(standings[i]["puller"]) == 0:
			rows.append(i)
	return rows


# A row of the championship: place, who, points and wins.
static func season_row(line: Dictionary) -> PackedStringArray:
	var wins: int = line["wins"]
	return PackedStringArray(["%d." % int(line["place"]), who_text(line),
			points_text(int(line["points"])),
			"" if wins == 0 else Texts.n("%d win", "%d wins", wins)])
