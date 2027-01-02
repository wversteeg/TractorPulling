#pragma once

#include "tp/core/career/career.hpp"
#include "tp/core/field/live_season.hpp"
#include "tp/core/garage/garage.hpp"
#include "tp/core/session/session.hpp"
#include "tp/core/vehicle/tuning.hpp"
#include "tp/data/career/career_loader.hpp"
#include "tp/data/season/season_loader.hpp"
#include "tp/data/season/season_save.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

namespace tp::godot_binding {

class TractorPullRun;

/// Which of the player's pulls a run was set up for: the season object,
/// the event in it and the log's size then. A run is recorded only for the
/// pull it was set up for.
struct PullKey {
    std::uint64_t season_id = 0;
    int event = 0;
    std::int64_t log_size = 0;

    bool operator==(const PullKey&) const = default;
};

/// A season as the game plays it, for GDScript: field::LiveSeason behind
/// Godot types. The player (puller 0, "You") and the season's named rivals
/// pull its events in turn. The scene advances the rivals' work in slices,
/// runs the player's pulls in a TractorPullRun (setup_event_pull) and hands
/// their results and decisions back here. Distances are SI.
class TractorPullEvent : public godot::RefCounted {
    GDCLASS(TractorPullEvent, godot::RefCounted)

public:
    /// Loads a career (data/careers/: its classes, each at its levels, each
    /// level a rung with its season) for the methods below, on its first
    /// rung; no season is started. Returns "" or what is wrong, naming the
    /// file and field.
    godot::String load_career(const godot::String& career_path);
    /// {name, rungs, rung, class_name, level_name, unlocked, next_class,
    /// next_level, next_is_new_class, can_move_up, seasons, min_seasons,
    /// title} of the loaded career:
    /// every rung's "class · level" lowest first, the index of the player's
    /// rung and its class and level, the index of the highest rung open,
    /// the rung above's class and level ("" at the top) and whether it is
    /// another class, whether move_up() would move the player now, the
    /// seasons finished on the player's rung, the ladder's minimum there,
    /// and whether one was won; also {money_eur, may_choose, choices}: the
    /// wallet, whether choose_season() may change the rung now, and for
    /// every rung {rung, class_name, level_name, open, current, stages,
    /// stages_bought, tractor} (stages_bought of the class's garage's stages
    /// on the player's tractor in that class; tractor "" if they have none
    /// there yet). {} without a career.
    [[nodiscard]] godot::Dictionary get_career() const;
    /// A new career: the first rung, the garage's start money and nothing
    /// bought, and its season drawn for `seed`. "" or what is wrong; the
    /// career so far stays then.
    godot::String new_career(std::int64_t seed);
    /// As new_career(), starting on rung `rung` with it the highest open
    /// (career::starting_at), for testing a class without climbing to it.
    godot::String new_career_at(std::int64_t rung, std::int64_t seed);
    /// A new season on the player's rung, drawn for `seed`; money and
    /// upgrades carry over. "" or what is wrong.
    godot::String new_season(std::int64_t seed);
    /// As resume_season(), for the loaded career: the save's class and
    /// level (by name; a class the career no longer has is its first rung, a
    /// level its class's first) and its season.
    godot::String resume_career(const godot::String& save);
    /// Whether this game reads a save (get_save()): "readable", "newer" (a
    /// later version of the game wrote it) or "damaged". A readable one may
    /// still not fit the season as the data has it now: its career does.
    [[nodiscard]] static godot::String check_save(const godot::String& save);
    /// Moves the player up to the rung their titles have opened (career::
    /// move_up) and starts its season, drawn for `seed`; money and upgrades
    /// carry over, by the upgrades' names. Only between seasons: with the
    /// season over, or before the player's first pull in it. "" or why not.
    godot::String move_up(std::int64_t seed);
    /// Starts the next season on rung `rung`, any one open (career::
    /// choose_rung): a lower class or level again, or the highest opened.
    /// Each class has its own tractor: the one the player leaves is kept,
    /// and the one they had in `rung`'s class comes back (a class they have
    /// not pulled in, a new tractor); the money is one wallet. Only between
    /// seasons, as move_up(). "" or why not.
    godot::String choose_season(std::int64_t rung, std::int64_t seed);
    /// Loads a season (res:// paths work) and draws its field for `seed`, a
    /// new season. The player's career (money and upgrades) carries over
    /// from the season before; the first season starts one (the garage's
    /// start money, nothing bought). Returns "" or what is wrong, naming the
    /// file and field.
    godot::String start_season(const godot::String& season_path, std::int64_t seed);
    /// As start_season(), with a new career: the garage's start money and
    /// nothing bought, whatever the career so far. If the season cannot be
    /// started, the career so far stays.
    godot::String start_career(const godot::String& season_path, std::int64_t seed);
    /// The season so far as save text (data::SeasonSave): the season file,
    /// its seed, the player's tuning and career, every event scored, and
    /// the event being pulled up to its last finished pull or decision
    /// (data::SavedEvent): a pull in progress starts over.
    /// "" before a season.
    [[nodiscard]] godot::String get_save() const;
    /// Picks up a season saved by get_save() for `season_path`: the season
    /// drawn again for the saved seed, each saved event scored as it was
    /// (field::LiveSeason::add_pulled_event), and the tuning and career
    /// set (a save from before the garage keeps the career); the next
    /// event is the one after them, or the one that was being pulled, already
    /// started, as it stood (field::LiveEvent::restore; get_event()). One that
    /// no longer fits is dropped, to start again. Returns "" or what is wrong (a broken
    /// save, another season's, or events that no longer fit it), leaving no
    /// season; the save's career is kept even then, for the new season that
    /// follows, as it outlives seasons.
    godot::String resume_season(const godot::String& season_path, const godot::String& save);
    /// {events, scored, index, over, names, crew_advice}: the season's event
    /// count, the events scored, the index of the next event to start,
    /// whether all are scored, every puller's name (the player's first),
    /// and whether the crew chief says what to try (data::SeasonDefinition).
    /// {} before a season.
    [[nodiscard]] godot::Dictionary get_season() const;

    /// Starts the season's next event; "" or what is wrong.
    godot::String start_event();
    /// {name, index, count, pullers, full_pull_m, standard_full_pull_m,
    /// pull_off_places, turn, pull_kind, pull_off_round, track} of the event being
    /// pulled:
    /// `full_pull_m` is the line in force (110, 115 or 120 m after a test
    /// pull that moved it, the pull-off line in a pull-off), `standard_full_pull_m` the
    /// class's own, where the banner stands; `turn` is "rivals",
    /// "player_pull", "player_decision", "finished" or "failed";
    /// `pull_kind` ("test", "competition", "repull", "pull_off") and
    /// `pull_off_round` the player's pull, while it is due; `track` {grip,
    /// cone_index_kpa, tip} the track at the start line and how to set up
    /// for it; `engine_wear` the player's engine's wear so far (0 to 1) and
    /// `engine_wears` whether it wears at all; `under_way` whether the player
    /// has pulled, decided or left in it. {} before one.
    [[nodiscard]] godot::Dictionary get_event() const;
    /// get_event()'s `turn` alone, for a look at it every frame; "" before one.
    [[nodiscard]] godot::String get_turn() const;

    /// Runs the rivals' work for at most `max_steps` 1 ms steps; the steps
    /// run (0 while the player is due).
    std::int64_t advance(std::int64_t max_steps);

    /// The event's pulls and decisions from `from` on, oldest first, each
    /// {puller, name, kind, pull_off_round, reached_m, disqualified,
    /// full_pull, gear, change, steps, full_pull_m} for a pull (`full_pull`
    /// judged against the line in force before the pull, `full_pull_m` the
    /// line after it: a test pull past 100 m that moves it out is a full
    /// pull; `change` the sled operator's: "none", "line_extended",
    /// "lighter", "heavier"; `steps` how many), or {deciding, name, keep}
    /// for a test puller's keep-or-re-pull. A pull also has the puller's
    /// engine wear after it (`wear_after`, 0 to 1) and what broke in it
    /// (`breakage`: "" for nothing, "bearings", "connecting rod", "head
    /// gasket", "piston"; the engine is rebuilt before its next pull). A
    /// player's move back has `moved_back` (the places), their leaving the
    /// event `withdrew` (true).
    [[nodiscard]] godot::Array get_log(std::int64_t from) const;
    [[nodiscard]] std::int64_t get_log_size() const;
    /// The event's standings so far, best first: {place, puller, name,
    /// distance_m, full_pull, disqualified, withdrawn, did_not_start,
    /// made_pull_off, pull_off_rounds, pull_off_distance_m, pull_off_distances_m (each
    /// round's, the first first)}: `withdrawn` for a DNF (or a DNS, with
    /// `did_not_start`).
    [[nodiscard]] godot::Array get_standings() const;

    /// Records the player's pull `run` has finished (it must be the pull
    /// setup_event_pull() set up): the operator's verdict as a log entry
    /// (get_log()), or {} if no pull of the player's is due or the run is
    /// not finished. It also has the engine's wear before the pull
    /// (`wear_before`).
    godot::Dictionary record_pull(const godot::Ref<TractorPullRun>& run);
    /// The player's pull stopped short of the restart line: instead of
    /// recording it, they pull again event::kDeferPlaces later (field::
    /// LiveEvent::defer_player). The log entry for the move, or {} if the
    /// player is not due or could not move back (the last to pull, a
    /// pull-off).
    godot::Dictionary move_back();
    /// What withdraw(run, hooked_on, moved_back) would make of the player,
    /// worked out on a copy of the event: "dns" (never hooked on at the
    /// event: no points), "dq" (their recorded pull was out of bounds: last,
    /// no points), "dnf" (last in the event), "pull_off" (behind those
    /// still in the pull-off) or "recorded" (the ended pull counts and
    /// nothing was left to give up); "" if leaving changes nothing.
    [[nodiscard]] godot::String get_withdrawal(const godot::Ref<TractorPullRun>& run,
                                               bool hooked_on, bool moved_back) const;
    /// The player leaves the event in `run`, the pull setup_event_pull()
    /// set up (`hooked_on`: the chain has been on in it; `moved_back`: it
    /// stopped short and they chose to pull again later), by field::
    /// LiveEvent::leave_player. The rivals pull the event to its end. The
    /// log entry of the leaving (or of the recorded pull), or {} if nothing
    /// changed.
    godot::Dictionary withdraw(const godot::Ref<TractorPullRun>& run, bool hooked_on,
                               bool moved_back);
    /// What a sensible test puller would do, while the player decides.
    [[nodiscard]] bool get_suggested_keep() const;
    /// The player's keep (true) or re-pull (false), while it is due.
    void decide(bool keep);

    /// Scores the finished event in the championship and pays the player
    /// their prize (get_event_prize()), and after the season's last event
    /// their place in the championship (get_season_prize()); false if it
    /// is not finished or already scored. The last event of a season in the career's class
    /// counts the season (career::finish_season): a title opens the class
    /// above.
    bool score_event();
    /// What the event being pulled pays the player for their place so far
    /// [EUR] (garage::prize_eur); 0 before an event.
    [[nodiscard]] std::int64_t get_event_prize() const;
    /// What the season paid the player for their place in the championship
    /// once its last event is scored [EUR] (garage::season_prize_eur); 0
    /// before the season is over.
    [[nodiscard]] std::int64_t get_season_prize() const;
    /// What the sponsor gave as the last event was scored [EUR] (garage::
    /// sponsor): after a career's first event, else 0.
    [[nodiscard]] std::int64_t get_sponsor_money() const;

    /// The garage: {money_eur, can_buy, fully_upgraded, data_logger,
    /// power_hp, upgrades, choices} (`data_logger`: the class's tractors
    /// have one, data::GarageDefinition), each upgrade {name, part, level, levels, label, labels,
    /// costs, next_label, next_cost_eur, counts, for} (`part` as the garage
    /// files name it, `labels` and `costs` every level's, the next ones ""
    /// and 0 at the top level; `for` the alternative it belongs to, "" for
    /// none, and `counts` whether that is fitted), each choice {name, slot,
    /// fitted, alternatives}, each alternative {label, cost_eur, owned};
    /// `power_hp` the tractor's peak in metric hp. `can_buy` is false while the
    /// player has pulled in the event being pulled: a tractor changes
    /// between events, not during one. `engine` the engine's health for a
    /// garage that maintains engines ({} for one that does not): {wears
    /// (the fitted engine wears), wear (0 fresh to 1 worn out; in an event,
    /// as its pulls left it), can_maintain (between events, and in an event
    /// until the player's first pull), maintained (maintained since the
    /// last event: once between events), lasting (the wear maintenance no
    /// longer takes off, garage::EngineWear), stages (each {name, takes_off
    /// (the share of the wear above the lasting wear), cost_eur}, each with
    /// the ones before it), rebuild_cost_eur (after a breakage),
    /// new_engine_cost_eur}. {} before a season.
    [[nodiscard]] godot::Dictionary get_garage() const;
    /// The engine's dyno curve for upgrade `index`'s screen: {now, next},
    /// each {points, hp}: (rpm, kW) at full throttle from idle to high idle
    /// and the peak in metric hp; `next` with the upgrade's next level
    /// bought, left out at its top. {} for no such upgrade.
    [[nodiscard]] godot::Dictionary get_upgrade_dyno(std::int64_t index) const;
    /// Each alternative of choice `choice` as if fitted, with the career's
    /// builds: its dyno curve {points, hp} (an engine slot's; the others'
    /// engine is the tractor's).
    [[nodiscard]] godot::Array get_choice_dynos(std::int64_t choice) const;
    /// Buys the next level of upgrade `index`; "" or why not ("top level",
    /// "not enough money", "not during an event", "no such upgrade").
    godot::String buy_upgrade(std::int64_t index);
    /// Maintains the fitted engine up to stage `stage` (garage::maintain),
    /// once between events; "" or why not ("not worn", "maintained
    /// already", "not enough money", "not during an event", "no such
    /// stage").
    godot::String maintain(std::int64_t stage);
    /// A new engine of the kind fitted, wear 0 (garage::new_engine); "" or
    /// why not, as maintain().
    godot::String new_engine();
    /// Buys alternative `alternative` of choice `choice` and fits it; "" or
    /// why not ("owned already", "not enough money", "not during an
    /// event", "no such part").
    godot::String buy_alternative(std::int64_t choice, std::int64_t alternative);
    /// Fits an alternative owned, for nothing; "" or why not ("not bought
    /// yet", "not during an event", "no such part").
    godot::String fit_alternative(std::int64_t choice, std::int64_t alternative);
    /// The class's tractor dealer: {money_eur, needs_tractor, can_buy,
    /// model, paint, paint_cost_eur, models, paints}; `model` and `paint`
    /// the tractor's (model -1 before it is bought), each model {name,
    /// style, about, cost_eur, price_eur} (`price_eur` what it costs now:
    /// the cheapest no dearer than the money there is), each paint {name,
    /// paint, trim, rims} ("#rrggbb"). `needs_tractor`: a season in the
    /// class waits for the tractor to be bought. {} before a season; no
    /// models for a class without a dealer.
    [[nodiscard]] godot::Dictionary get_dealer() const;
    /// The player's tractor as built and tuned, as TractorPullRun's
    /// get_dimensions() gives the tractor's keys, to draw it off the track
    /// (the dealer's turntable). {} before a season.
    [[nodiscard]] godot::Dictionary get_tractor_dimensions() const;
    /// Buys the class's tractor as model `model` in paint `paint`; "" or why
    /// not ("owned already", "not enough money", "not during an event", "no
    /// such model").
    godot::String buy_tractor(std::int64_t model, std::int64_t paint);
    /// Paints the tractor in paint `paint`, for the dealer's paint cost; ""
    /// or why not ("not bought yet", "painted so already", "not enough
    /// money", "not during an event", "no such paint").
    godot::String repaint(std::int64_t paint);
    /// For testing: adds `amount_eur` to the player's money (a negative
    /// amount takes it away, to no less than 0); false without a career.
    bool add_money(std::int64_t amount_eur);
    /// The championship so far, best first: {place, puller, name, points,
    /// wins}.
    [[nodiscard]] godot::Array get_season_standings() const;

    /// The player's tractor as they set it before a pull (vehicle::Tuning),
    /// kept for the season: {ballast, ballast_kg, ballast_position, rear_share,
    /// pressure, pressure_bar, min_bar, max_bar, hitch, hitch_m,
    /// min_hitch_m, max_hitch_m}. `ballast`, `pressure` and `hitch` say
    /// whether the tractor has weights to move, rear tires whose pressure
    /// can be set and an adjustable pulling hitch (from its lowest hole to
    /// the top one its drawbar has); `ballast_position` runs from 0
    /// (rearmost) to 1 (foremost), and `rear_share` is the share of the
    /// weight then on the rear axle at rest (0 to 1). The engine's
    /// settings: {fuel_curve, fuel_curve_share (-1 low end to 1 top end),
    /// fuel_curve_tilt, wastegate, wastegate_share, full_boost_bar,
    /// boost_cap_bar, min_boost_cap_bar, water, water_share, water_g_s,
    /// own_water_g_s, max_water_g_s, methanol (whether it runs on it),
    /// mixture, mixture_share, fuel_per_air (as set), own_fuel_per_air,
    /// leanest_fuel_per_air (kg per kg of air), map, map_share (0 soft to 1 the
    /// sharpest), map_torque_gain (the sharpest's, a share), map_gain_share
    /// (as set), break_chance_soft, break_chance (a typical pull's chance
    /// of breaking the engine at its wear now, on the soft map and as set:
    /// engine::estimated_break_chance, 0 to 1)}; `fuel_curve`, `wastegate`,
    /// `water`, `mixture` and `map` say whether the engine has them (garage parts); with any,
    /// engine_dyno {as_built, set, peak_rpm, band_from_rpm, rated_rpm}: the
    /// engine as it comes and as set, each {points, hp} as
    /// get_upgrade_dyno()'s; the torque peak as set (the crew chief reads a
    /// bog below it); and the band the fuel curve tilts over, from the
    /// torque peak as it comes to the rated speed [rpm]. {} before a
    /// season.
    [[nodiscard]] godot::Dictionary get_tuning() const;
    /// Sets the player's engine (vehicle::Tuning): the fuel curve from -1
    /// to 1, the wastegate's and the water pump's shares, the custom map and
    /// the mixture (0 rich to 1 its leanest) from 0 to 1, each clamped (a
    /// value that is not finite changes nothing). Kept for the season even
    /// while the engine lacks the part.
    void set_engine_tuning(double fuel_curve, double wastegate, double water, double map = 0.0,
                           double mixture = 0.0);
    /// Sets the player's tuning, each held to its range (a value that is not
    /// finite changes nothing); their next pulls and practice pulls are on
    /// the tuned tractor. `hitch_m` 0 (the default) puts the hitch in its
    /// top hole.
    void set_tuning(double ballast_position, double pressure_bar, double hitch_m);

    /// What the player's crew reports of the track's hard and weak spots
    /// before their next pull (field::LiveEvent::player_crew_report),
    /// sharper with every pull already pulled and in the pull-off:
    /// {spots, uncertainty, pulls_seen, pull_off, suggested_y_m, gear, max_y_m,
    /// start_y_m, lane_width_m, full_pull_m, rear_track_m,
    /// rear_tire_width_m, pan_half_width_m, along_error_m,
    /// across_error_m}; the last two say how far off a reported spot may
    /// be. Each spot is {kind ("hard" or
    /// "weak"), at_m (its middle, from the start line), y_m (its middle,
    /// to the left of the lane's middle), width_m, length_m, strength (a
    /// hard spot's extra drag, a weak spot's grip lost, as shares)}.
    /// `suggested_y_m` is where the crew would put the sled
    /// (crew::best_line_m), `max_y_m` how far off the middle it may go
    /// either way, `start_y_m` where the player has put it; `gear` the gear
    /// the player's tractor, as tuned when the event started, went
    /// furthest in at the event's gear trials
    /// (field::LiveEvent::player_best_gear; 0 before them): set up
    /// differently on the pit board, it may pull best in another. {}
    /// before an event.
    [[nodiscard]] godot::Dictionary get_crew_report() const;
    /// The track in `track_path` as get_event()["track"] shows the event's,
    /// for a practice pull on it; {} if it cannot be loaded.
    [[nodiscard]] godot::Dictionary get_track_info(const godot::String& track_path) const;
    /// Where the player puts the sled across the lane for their next pulls
    /// and practice pulls, to the left of the middle [m]; held to the
    /// lane's limits for the tractor (run::max_start_offset_m) when a pull
    /// is set up. Back to the middle at each new event.
    void set_start(double y_m);
    /// The sled of a practice pull (at the event, or with `track_path` on
    /// that track), set as the player asks (event::practice_sled()):
    /// {steps (from its operator's setting, within its range), lightest,
    /// heaviest (event::practice_steps()), kg (in all), knives, knife_depth_m, pushdown_m
    /// (where the push-down starts; -1 for none in the pull)}. {} before an
    /// event.
    [[nodiscard]] godot::Dictionary get_practice_sled(const godot::String& track_path) const;
    /// How many of the operator's steps heavier (negative: lighter) than
    /// its operator's setting the player wants the practice sled: on
    /// every practice track, kept between practice pulls, back to 0 at
    /// each new event.
    void set_practice_sled(int steps);

    /// The player's next pull, for TractorPullRun: nothing unless one is
    /// due.
    [[nodiscard]] std::optional<session::Setup> player_setup() const;
    /// Whether the class's tractors are towed back after a pull
    /// (rules::ClassRules::towed_back).
    [[nodiscard]] bool towed_back() const;
    /// A practice pull at the event: the player's tractor on the event's
    /// sled as it is now; nothing before an event.
    /// A practice pull at the event, or with `track` on that track instead
    /// (the class's sled as its operator first sets it there).
    [[nodiscard]] std::optional<session::Setup> practice_setup(
        const data::Track* track = nullptr) const;
    /// As practice_setup_as_set(), on the track in `track_path` ("" the
    /// event's own); nothing if it does not load.
    [[nodiscard]] std::optional<session::Setup> practice_setup_on(
        const godot::String& track_path) const;
    /// The practice sled's steps the player asked for, within how far
    /// `as_set` (its operator's setting) can be set (event::practice_steps()).
    [[nodiscard]] int practice_steps(const sled::Params& as_set) const;
    /// As practice_setup(), the sled as its operator has set it.
    [[nodiscard]] std::optional<session::Setup> practice_setup_as_set(
        const data::Track* track) const;
    /// The player's pull due now, for setup_event_pull() to remember.
    [[nodiscard]] PullKey pull_key() const;
    /// withdraw()'s work on `event` (the season's, or a copy of it).
    [[nodiscard]] field::LiveEvent::Left leave(field::LiveEvent& event, const TractorPullRun* run,
                                               bool hooked_on, bool moved_back) const;

protected:
    static void _bind_methods();

private:
    /// Starts the season's next event with the player's tractor of `career`
    /// tuned as `tuning`, its engine worn as the career's is now; false if it
    /// is refused.
    bool start_next_event(const garage::Career& career, const vehicle::Tuning& tuning);
    /// Picks up the event `saved` was under way; false, the season as it
    /// was before it, if it does not fit.
    bool resume_event(const data::SavedEvent& saved);
    /// The event under way for get_save(); nothing between events.
    [[nodiscard]] std::optional<data::SavedEvent> saved_event() const;
    [[nodiscard]] godot::String name_of(int puller) const;
    /// Whether the player may maintain their engine: between events, and
    /// in an event until their first pull (field::LiveSeason::
    /// set_player_wear).
    [[nodiscard]] bool may_maintain() const;
    /// The event pulls on from the career's engine as maintained.
    void keep_player_wear();
    /// The player's engine's wear now: the event's while one is pulled,
    /// the career's between events.
    [[nodiscard]] double player_engine_wear() const;
    /// The pulls the risk shown counts (get_tuning): at an event those the
    /// player may still pull (field::LiveEvent::pulls_ahead), between
    /// events a pull and a pull-off.
    [[nodiscard]] int player_pulls_left() const;
    /// get_garage()'s `engine`.
    [[nodiscard]] godot::Dictionary engine_health() const;
    /// `setup` starting where the player put the sled, within its limits.
    [[nodiscard]] session::Setup started(session::Setup setup) const;
    /// `line_before_m`: the full-pull line in force before the pull.
    [[nodiscard]] godot::Dictionary entry(const field::LogEntry& entry, double line_before_m) const;
    /// The full-pull line each event starts with.
    [[nodiscard]] double first_line_m() const;
    /// The player's tractor as their career has it (garage::equipped),
    /// before the tuning.
    [[nodiscard]] vehicle::Params player_tractor() const;
    /// The same for another career's.
    [[nodiscard]] vehicle::Params tractor_of(const garage::Career& career) const;

    /// The season of the player's rung in the loaded career; "" without
    /// one.
    [[nodiscard]] std::string class_season() const;
    /// Whether the season is the career's and the player has not pulled in
    /// it yet, or it is over: a class may change.
    [[nodiscard]] bool between_seasons() const;
    /// The class of the player's rung in the loaded career; "" without one.
    [[nodiscard]] std::string rung_class() const;
    /// The garage of rung `rung`'s class, loaded once; nothing if its season
    /// does not load.
    [[nodiscard]] const data::GarageDefinition* class_garage(int rung) const;

    std::optional<data::CareerDefinition> career_definition_;
    career::Progress progress_;
    std::optional<data::SeasonDefinition> definition_;
    /// The season file and seed start_season() was given, for get_save().
    std::string season_path_;
    std::uint64_t seed_ = 0;
    std::vector<std::string> names_;
    vehicle::Tuning tuning_;
    /// The player's career and tuning when the event under way started:
    /// its trials saw that tractor, whatever was bought since.
    std::optional<garage::Career> started_career_;
    vehicle::Tuning started_tuning_;
    double start_y_m_ = 0.0;
    /// A practice sled's steps from its operator's setting; 0 as set.
    int practice_sled_steps_ = 0;
    /// Kept from season to season; set by the first start_season().
    std::optional<garage::Career> career_;
    /// The class career_'s tractor is for ("" outside a career), and the
    /// player's tractors in the other classes, kept by name for when they
    /// go back (data::SavedTractor).
    std::string career_class_;
    std::vector<data::SavedTractor> other_tractors_;
    /// Each class's garage, by class, as class_garage() loads them.
    mutable std::map<std::string, data::GarageDefinition> garages_;
    // Large plain data: on the heap.
    std::unique_ptr<field::LiveSeason> season_;
};

}  // namespace tp::godot_binding
