#include "tractor_pull_event.hpp"

#include "tp/core/crew/crew.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/sled/sled.hpp"
#include "tp/core/soil/soil.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/core/track/track.hpp"
#include "tp/core/units/conversions.hpp"
#include "tp/data/garage/career_names.hpp"
#include "tp/data/session/run_setup.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "godot_files.hpp"
#include "tractor_pull_run.hpp"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace tp::godot_binding {

namespace {

// The player's name in the lists; the rivals' come from the event file.
constexpr const char* kPlayerName = "You";

std::string to_std(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data()};
}

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str());
}

const char* kind_name(event::PullKind kind) {
    switch (kind) {
        case event::PullKind::kTest:
            return "test";
        case event::PullKind::kCompetition:
            return "competition";
        case event::PullKind::kRepull:
            return "repull";
        case event::PullKind::kPullOff:
            return "pull_off";
    }
    return "unknown";
}

const char* change_name(event::SledChange change) {
    switch (change) {
        case event::SledChange::kNone:
            return "none";
        case event::SledChange::kLineExtended:
            return "line_extended";
        case event::SledChange::kLighter:
            return "lighter";
        case event::SledChange::kHeavier:
            return "heavier";
        case event::SledChange::kTroubleSuspected:
            return "trouble";
    }
    return "unknown";
}

// An upgrade's part as the garage files name it (data/garages/).
const char* part_name(garage::Part part) {
    switch (part) {
        case garage::Part::kEngineTorque:
            return "engine_torque";
        case garage::Part::kRearTireGrade:
            return "rear_tire_grade";
        case garage::Part::kBallastMass:
            return "ballast_kg";
        case garage::Part::kHitchHeight:
            return "hitch_height_m";
        case garage::Part::kLoadDownshift:
            return "load_downshift_gears";
        case garage::Part::kRatedSpeed:
            return "rated_rpm";
        case garage::Part::kBoostPressure:
            return "boost_bar";
        case garage::Part::kCoolant:
            return "coolant_c";
        case garage::Part::kFuelCurve:
            return "fuel_curve_tilt";
        case garage::Part::kWastegate:
            return "wastegate_range";
        case garage::Part::kWaterPump:
            return "water_max_kg_s";
        case garage::Part::kMap:
            return "map_torque_gain";
        case garage::Part::kTurboStages:
            return "turbo_stages";
        case garage::Part::kMixture:
            return "leanest_fuel_per_air";
    }
    return "";
}

const char* slot_name(garage::Slot slot) {
    switch (slot) {
        case garage::Slot::kEngine:
            return "engine";
        case garage::Slot::kRearTire:
            return "rear_tire";
        case garage::Slot::kDriveline:
            return "driveline";
    }
    return "";
}

constexpr double kWattsPerKw = 1000.0;
constexpr double kGramsPerKilogram = 1000.0;
// Points of a dyno curve, idle to high idle.
constexpr int kDynoPoints = 81;
// The track screen's profile: the ground every this far along [m].
constexpr double kProfileStep_m = 2.5;

// The engine's dyno curve at full throttle: (rpm, kW) from idle to high
// idle, none below 0.
godot::PackedVector2Array dyno_curve(const engine::Params& engine) {
    godot::PackedVector2Array out;
    const double from_rad_s = engine.idle_omega_rad_s;
    const double to_rad_s = engine.high_idle_omega_rad_s;
    for (int i = 0; i < kDynoPoints; ++i) {
        const double omega_rad_s = from_rad_s + (to_rad_s - from_rad_s) * i / (kDynoPoints - 1);
        const double power_w =
            std::max(engine::settled_net_torque_nm(engine, omega_rad_s) * omega_rad_s, 0.0);
        out.push_back(godot::Vector2(static_cast<float>(units::rad_s_to_rpm(omega_rad_s)),
                                     static_cast<float>(power_w / kWattsPerKw)));
    }
    return out;
}

godot::Dictionary dyno(const engine::Params& engine) {
    godot::Dictionary out;
    out["points"] = dyno_curve(engine);
    // The drawn curve's own peak, so the number and the line agree.
    out["hp"] = units::w_to_metric_hp(engine::max_settled_net_power_w(engine));
    return out;
}

const char* breakage_name(engine::Breakage breakage) {
    switch (breakage) {
        case engine::Breakage::kNone:
            return "";
        case engine::Breakage::kBearings:
            return "bearings";
        case engine::Breakage::kRod:
            return "connecting rod";
        case engine::Breakage::kHeadGasket:
            return "head gasket";
        case engine::Breakage::kPiston:
            return "piston";
    }
    return "";
}

godot::String maintenance_error(garage::BuyError error) {
    switch (error) {
        case garage::BuyError::kNotEnoughMoney:
            return "not enough money";
        case garage::BuyError::kNotWorn:
            return "not worn";
        case garage::BuyError::kMaintained:
            return "maintained already";
        case garage::BuyError::kNoSuchUpgrade:
        case garage::BuyError::kTopLevel:
        case garage::BuyError::kOwned:
            break;
    }
    return "no such stage";
}

const char* turn_name(field::LiveEvent::Turn turn) {
    switch (turn) {
        case field::LiveEvent::Turn::kRivals:
            return "rivals";
        case field::LiveEvent::Turn::kPlayerPull:
            return "player_pull";
        case field::LiveEvent::Turn::kPlayerDecision:
            return "player_decision";
        case field::LiveEvent::Turn::kFinished:
            return "finished";
        case field::LiveEvent::Turn::kFailed:
            return "failed";
    }
    return "unknown";
}

}  // namespace

godot::String TractorPullEvent::load_career(const godot::String& career_path) {
    auto loaded = data::load_career(to_std(career_path), read_godot_file);
    if (!loaded) {
        return to_godot(loaded.error().message);
    }
    career_definition_ = std::move(loaded).value();
    progress_ = {};
    return {};
}

std::string TractorPullEvent::class_season() const {
    if (!career_definition_) {
        return {};
    }
    return career_definition_->rungs.at(static_cast<std::size_t>(progress_.rung)).season;
}

std::string TractorPullEvent::rung_class() const {
    if (!career_definition_) {
        return {};
    }
    return career_definition_->rungs.at(static_cast<std::size_t>(progress_.rung)).class_name;
}

const data::GarageDefinition* TractorPullEvent::class_garage(int rung) const {
    if (!career_definition_ || rung < 0 ||
        static_cast<std::size_t>(rung) >= career_definition_->rungs.size()) {
        return nullptr;
    }
    const data::CareerRung& r = career_definition_->rungs[static_cast<std::size_t>(rung)];
    if (const auto found = garages_.find(r.class_name); found != garages_.end()) {
        return &found->second;
    }
    auto loaded = data::load_season(r.season, read_godot_file);
    if (!loaded) {
        return nullptr;
    }
    return &garages_.emplace(r.class_name, std::move(loaded).value().garage).first->second;
}

namespace {

// The stages of `catalogue` bought in `career`, and all it has.
std::pair<int, int> stages(const garage::Catalogue& catalogue, const garage::Career& career) {
    int bought = 0;
    int all = 0;
    for (std::size_t i = 0; i < catalogue.count; ++i) {
        const int top = static_cast<int>(catalogue.upgrades.at(i).level_count) - 1;
        all += top;
        bought += std::clamp(career.levels.at(i), 0, top);
    }
    return {bought, all};
}

}  // namespace

bool TractorPullEvent::between_seasons() const {
    if (!season_) {
        return true;
    }
    return season_->over() ||
           (season_->events_scored() == 0 && season_->player_may_change_tractor());
}

godot::Dictionary TractorPullEvent::get_career() const {
    godot::Dictionary out;
    if (!career_definition_) {
        return out;
    }
    const std::vector<data::CareerRung>& rungs = career_definition_->rungs;
    godot::PackedStringArray names;
    for (const data::CareerRung& r : rungs) {
        names.push_back(to_godot(r.class_name + " · " + r.level_name));
    }
    const data::CareerRung& here = rungs.at(static_cast<std::size_t>(progress_.rung));
    const std::size_t above = static_cast<std::size_t>(progress_.rung) + 1;
    const bool top = above >= rungs.size();
    out["name"] = to_godot(career_definition_->name);
    out["rungs"] = names;
    out["rung"] = progress_.rung;
    out["class_name"] = to_godot(here.class_name);
    out["level_name"] = to_godot(here.level_name);
    out["unlocked"] = progress_.unlocked;
    out["next_class"] = top ? godot::String{} : to_godot(rungs[above].class_name);
    out["next_level"] = top ? godot::String{} : to_godot(rungs[above].level_name);
    out["next_is_new_class"] = !top && rungs[above].class_name != here.class_name;
    out["can_move_up"] = career::may_move_up(progress_) && between_seasons();
    out["seasons"] = progress_.seasons;
    out["min_seasons"] = career_definition_->ladder.min_seasons;
    out["title"] = progress_.title;
    out["promotion_place"] = career_definition_->ladder.promotion_place;
    out["money_eur"] = career_ ? career_->money_eur : 0;
    out["may_choose"] = between_seasons();
    // Every rung: open or not, and the player's tractor in its class.
    godot::Array choices;
    for (std::size_t i = 0; i < rungs.size(); ++i) {
        godot::Dictionary line;
        const data::CareerRung& r = rungs[i];
        line["rung"] = static_cast<int>(i);
        line["class_name"] = to_godot(r.class_name);
        line["level_name"] = to_godot(r.level_name);
        line["open"] = static_cast<int>(i) <= progress_.unlocked;
        line["current"] = static_cast<int>(i) == progress_.rung;
        std::optional<garage::Career> tractor;
        const data::GarageDefinition* garage = class_garage(static_cast<int>(i));
        if (career_ && r.class_name == career_class_ && definition_) {
            garage = &definition_->garage;
            tractor = career_;
        } else if (garage != nullptr) {
            for (const data::SavedTractor& kept : other_tractors_) {
                if (kept.class_name == r.class_name) {
                    const data::SavedCareer named{.money_eur = 0,
                                                  .upgrades = kept.upgrades,
                                                  .choices = kept.choices,
                                                  .class_name = {},
                                                  .level_name = {},
                                                  .unlocked_class = {},
                                                  .unlocked_level = {},
                                                  .seasons_on_level = 0,
                                                  .title_on_level = false,
                                                  .other_tractors = {},
                                                  .look = kept.look,
                                                  .engine_wear = kept.engine_wear,
                                                  .maintained = false,
                                                  .sponsored = false};
                    tractor = data::career_from_names(named, *garage);
                }
            }
        }
        const auto [bought, all] =
            garage != nullptr
                ? stages(garage->catalogue, tractor.value_or(garage::new_career(garage->catalogue)))
                : std::pair{0, 0};
        line["stages"] = all;
        line["stages_bought"] = bought;
        line["tractor"] = tractor.has_value() ? "yours" : "";
        choices.push_back(line);
    }
    out["choices"] = choices;
    return out;
}

godot::String TractorPullEvent::new_career(std::int64_t seed) {
    return new_career_at(0, seed);
}

godot::String TractorPullEvent::new_career_at(std::int64_t rung, std::int64_t seed) {
    if (!career_definition_) {
        return "no career";
    }
    const std::optional<career::Progress> start = career::starting_at(
        career_definition_->ladder,
        static_cast<int>(std::clamp<std::int64_t>(rung, -1, career::kMaxRungs)));
    if (!start) {
        return "no such rung";
    }
    const career::Progress kept = progress_;
    progress_ = *start;
    godot::String error = start_career(to_godot(class_season()), seed);
    if (!error.is_empty()) {
        progress_ = kept;
    }
    return error;
}

godot::String TractorPullEvent::new_season(std::int64_t seed) {
    if (!career_definition_) {
        return "no career";
    }
    return start_season(to_godot(class_season()), seed);
}

godot::String TractorPullEvent::resume_career(const godot::String& save) {
    if (!career_definition_) {
        return "no career";
    }
    const data::Result<data::SeasonSave> parsed =
        data::parse_season_save(to_std(save), "the saved season");
    if (!parsed) {
        season_.reset();
        return to_godot(parsed.error().message);
    }
    // By name; a class the career no longer has is its first rung, a level
    // its class's first (or a save from before the levels), so the save's
    // money still carries into a new season there (topped up to the start
    // money where the tractor is still to buy: data::career_in_class).
    const auto index_of = [&](const std::string& class_name, const std::string& level_name) {
        const std::vector<data::CareerRung>& rungs = career_definition_->rungs;
        int first_of_class = -1;
        for (std::size_t i = 0; i < rungs.size(); ++i) {
            if (rungs[i].class_name != class_name) {
                continue;
            }
            if (first_of_class < 0) {
                first_of_class = static_cast<int>(i);
            }
            if (rungs[i].level_name == level_name) {
                return static_cast<int>(i);
            }
        }
        return std::max(first_of_class, 0);
    };
    progress_ = {};
    if (const std::optional<data::SavedCareer>& career = parsed.value().career) {
        const career::Progress saved{
            .rung = index_of(career->class_name, career->level_name),
            .unlocked = index_of(career->unlocked_class, career->unlocked_level),
            .seasons = career->seasons_on_level,
            .title = career->title_on_level};
        if (career::valid(saved, career_definition_->ladder)) {
            progress_ = saved;
        } else {
            progress_ = {.rung = saved.rung, .unlocked = saved.rung, .seasons = 0, .title = false};
        }
    }
    return resume_season(to_godot(class_season()), save);
}

godot::String TractorPullEvent::check_save(const godot::String& save) {
    const std::string text = to_std(save);
    if (data::parse_season_save(text, "the saved season")) {
        return "readable";
    }
    return data::is_newer_season_save(text) ? "newer" : "damaged";
}

godot::String TractorPullEvent::move_up(std::int64_t seed) {
    if (!career_definition_) {
        return "no career";
    }
    if (!career::may_move_up(progress_)) {
        return "nothing above is open";
    }
    if (!between_seasons()) {
        return "not during a season";
    }
    const career::Progress kept = progress_;
    career::move_up(progress_);
    godot::String error = new_season(seed);
    if (!error.is_empty()) {
        progress_ = kept;
    }
    return error;
}

godot::String TractorPullEvent::choose_season(std::int64_t rung, std::int64_t seed) {
    if (!career_definition_) {
        return "no career";
    }
    if (!between_seasons()) {
        return "not during a season";
    }
    const career::Progress kept = progress_;
    if (!career::choose_rung(
            progress_, static_cast<int>(std::clamp<std::int64_t>(rung, -1, career::kMaxRungs)))) {
        return "that class and level are not open";
    }
    godot::String error = new_season(seed);
    if (!error.is_empty()) {
        progress_ = kept;
    }
    return error;
}

godot::String TractorPullEvent::start_career(const godot::String& season_path, std::int64_t seed) {
    // The career so far stays if the season cannot be started.
    const std::optional<garage::Career> kept = career_;
    const std::string kept_class = career_class_;
    std::vector<data::SavedTractor> kept_tractors = other_tractors_;
    career_.reset();
    career_class_.clear();
    other_tractors_.clear();
    godot::String error = start_season(season_path, seed);
    if (!error.is_empty()) {
        career_ = kept;
        career_class_ = kept_class;
        other_tractors_ = std::move(kept_tractors);
    }
    return error;
}

godot::String TractorPullEvent::start_season(const godot::String& season_path, std::int64_t seed) {
    // The garage the career was bought in, to carry it by name into
    // another class's.
    std::optional<data::GarageDefinition> bought_from;
    if (definition_) {
        bought_from = definition_->garage;
    }
    season_.reset();
    definition_.reset();
    names_.clear();
    auto loaded = data::load_season(to_std(season_path), read_godot_file);
    if (!loaded) {
        return to_godot(loaded.error().message);
    }
    const data::SeasonDefinition& d = loaded.value();
    const data::EventDefinition& e = d.event;
    std::optional<field::LiveSeason> season =
        field::LiveSeason::create(e.rules, e.reference, e.variation, e.class_rules, e.pull_to_pull,
                                  d.points, e.game.pullers, static_cast<int>(d.rounds.size()),
                                  static_cast<std::uint64_t>(seed), e.game.season_guests());
    if (!season) {
        return "the season's field, points or rules are inconsistent";
    }
    season_ = std::make_unique<field::LiveSeason>(*season);
    const std::string to_class = rung_class();
    if (!career_) {
        career_ = garage::new_career(d.garage.catalogue);
    } else if (bought_from && !career_class_.empty() && !to_class.empty() &&
               career_class_ != to_class) {
        // Another class: its own tractor (data::switch_class).
        data::ClassTractors moved = data::switch_class(
            *career_, *bought_from, career_class_, std::move(other_tractors_), d.garage, to_class);
        career_ = moved.career;
        other_tractors_ = std::move(moved.parked);
    } else if (bought_from) {
        // By name, as a save is read: what the new garage does not offer is
        // left behind, and what it offers that was not bought starts at 0.
        career_ = data::carry_career(*career_, *bought_from, d.garage);
    }
    career_class_ = to_class;
    definition_ = std::move(loaded).value();
    tuning_ = vehicle::as_built(player_tractor());
    names_.emplace_back(kPlayerName);
    names_.insert(names_.end(), definition_->event.game.rival_names.begin(),
                  definition_->event.game.rival_names.end());
    season_path_ = to_std(season_path);
    seed_ = static_cast<std::uint64_t>(seed);
    return {};
}

godot::String TractorPullEvent::get_save() const {
    if (!season_) {
        return {};
    }
    data::SeasonSave save{.season = season_path_,
                          .seed = seed_,
                          .tuning = tuning_,
                          .career = {},
                          .events = {},
                          .wear = {},
                          .lasting = {},
                          .started = {}};
    if (career_ && definition_) {
        data::SavedCareer career{.money_eur = career_->money_eur,
                                 .upgrades = {},
                                 .choices = {},
                                 .class_name = {},
                                 .level_name = {},
                                 .unlocked_class = {},
                                 .unlocked_level = {},
                                 .seasons_on_level = 0,
                                 .title_on_level = false,
                                 .other_tractors = {},
                                 .look = {},
                                 .engine_wear = {},
                                 .maintained = false,
                                 .sponsored = false};
        if (career_definition_) {
            const std::vector<data::CareerRung>& rungs = career_definition_->rungs;
            const data::CareerRung& here = rungs.at(static_cast<std::size_t>(progress_.rung));
            const data::CareerRung& open = rungs.at(static_cast<std::size_t>(progress_.unlocked));
            career.class_name = here.class_name;
            career.level_name = here.level_name;
            career.unlocked_class = open.class_name;
            career.unlocked_level = open.level_name;
            career.seasons_on_level = progress_.seasons;
            career.title_on_level = progress_.title;
        }
        career.other_tractors = other_tractors_;
        data::name_career(*career_, definition_->garage, career);
        save.career = career;
    }
    for (int i = 0; i < season_->events_scored(); ++i) {
        const std::span<const event::Standing> standings = season_->event_standings(i);
        save.events.emplace_back(standings.begin(), standings.end());
    }
    // The competitors' engines as the last event left them.
    const field::Wear& wear = season_->wear();
    save.wear.assign(wear.begin(), wear.begin() + season_->puller_count());
    const field::Wear& lasting = season_->lasting();
    save.lasting.assign(lasting.begin(), lasting.begin() + season_->puller_count());
    save.started = saved_event();
    return to_godot(data::write_season_save(save));
}

godot::String TractorPullEvent::resume_season(const godot::String& season_path,
                                              const godot::String& save) {
    const data::Result<data::SeasonSave> parsed =
        data::parse_season_save(to_std(save), "the saved season");
    if (!parsed) {
        season_.reset();
        return to_godot(parsed.error().message);
    }
    const data::SeasonSave& saved = parsed.value();
    if (godot::String error = start_season(season_path, static_cast<std::int64_t>(saved.seed));
        !error.is_empty()) {
        return error;
    }
    // The career first: it outlives seasons, so a season the save no longer
    // fits (another season's, or events the data has changed under) gives
    // way to a new season with the career kept, not to a new career.
    if (saved.career && definition_) {
        // By name: what the garage no longer offers is dropped, and a class
        // the career no longer has gives way to its first's
        // (data::career_in_class).
        career_class_ = rung_class();
        data::ClassTractors tractors =
            data::career_in_class(*saved.career, definition_->garage, career_class_);
        career_ = tractors.career;
        other_tractors_ = std::move(tractors.parked);
    }
    if (saved.season != to_std(season_path)) {
        season_.reset();
        return godot::vformat("the saved season is %s's", to_godot(saved.season));
    }
    for (const std::vector<event::Standing>& standings : saved.events) {
        if (!season_->add_pulled_event(standings)) {
            season_.reset();
            return "the saved events do not fit the season";
        }
    }
    if (!saved.wear.empty() && !season_->set_wear(saved.wear, saved.lasting)) {
        season_.reset();
        return "the saved engines' wear does not fit the season";
    }
    set_tuning(saved.tuning.ballast_position, saved.tuning.rear_tire_pressure_bar,
               saved.tuning.hitch_height_m);
    set_engine_tuning(saved.tuning.fuel_curve, saved.tuning.wastegate, saved.tuning.water,
                      saved.tuning.map, saved.tuning.mixture);
    if (saved.started && !resume_event(*saved.started)) {
        godot::UtilityFunctions::push_warning(
            "the event under way does not fit the season: it starts again");
    }
    return {};
}

std::optional<data::SavedEvent> TractorPullEvent::saved_event() const {
    if (season_->between_events() || season_->event() == nullptr || !started_career_ ||
        !definition_ || !season_->event()->restorable()) {
        return std::nullopt;
    }
    const field::LiveEvent& event = *season_->event();
    // The parts by name, as the career's.
    data::SavedCareer named;
    data::name_career(*started_career_, definition_->garage, named);
    return data::SavedEvent{.upgrades = std::move(named.upgrades),
                            .choices = std::move(named.choices),
                            .tuning = started_tuning_,
                            .start_y_m = start_y_m_,
                            .trials = {event.trials().begin(), event.trials().end()},
                            .log = {event.log().begin(), event.log().end()}};
}

bool TractorPullEvent::resume_event(const data::SavedEvent& saved) {
    if (!definition_ || season_->over()) {
        return false;
    }
    // On the heap: a season is large.
    const auto before = std::make_unique<field::LiveSeason>(*season_);
    data::SavedCareer named;
    named.upgrades = saved.upgrades;
    named.choices = saved.choices;
    if (start_next_event(data::career_from_names(named, definition_->garage), saved.tuning) &&
        season_->event()->restore(saved.trials, saved.log)) {
        start_y_m_ = saved.start_y_m;
        return true;
    }
    *season_ = *before;
    started_career_.reset();
    return false;
}

godot::Dictionary TractorPullEvent::get_season() const {
    godot::Dictionary out;
    if (!season_) {
        return out;
    }
    out["events"] = season_->event_count();
    out["scored"] = season_->events_scored();
    out["index"] = season_->events_started();
    out["over"] = season_->over();
    out["crew_advice"] = definition_ && definition_->crew_advice;
    godot::PackedStringArray names;
    for (const std::string& name : names_) {
        names.push_back(to_godot(name));
    }
    out["names"] = names;
    return out;
}

godot::String TractorPullEvent::start_event() {
    if (!season_ || !definition_) {
        return "no season";
    }
    if (season_->over()) {
        return "the season is over";
    }
    if (!career_ || !start_next_event(*career_, tuning_)) {
        const auto index = static_cast<std::size_t>(season_->events_started());
        return godot::vformat("cannot start %s", to_godot(definition_->rounds.at(index).name));
    }
    return {};
}

bool TractorPullEvent::start_next_event(const garage::Career& career,
                                        const vehicle::Tuning& tuning) {
    if (!definition_) {
        return false;
    }
    const auto index = static_cast<std::size_t>(season_->events_started());
    // The sled operator's trials see the player's own tractor, tuned.
    // The player's engine as the career left it (garage maintenance).
    const double wear =
        career_ ? garage::engine_wear(definition_->garage.catalogue, *career_) : 0.0;
    if (!season_->start_event(
            data::venue(definition_->event.sled, definition_->rounds.at(index).track),
            vehicle::tuned(tractor_of(career), tuning), wear)) {
        return false;
    }
    started_career_ = career;
    started_tuning_ = tuning;
    start_y_m_ = 0.0;
    practice_sled_steps_ = 0;
    return true;
}

// A track as the pit board and its track screen show it: the ground as
// prepared at the start line and along it to the full-pull line
// (`full_pull_m`), not the hard and weak spots, which only the crew's report
// tells. Its grip is the track's own (tire::track_grip: the grip factor and
// the cohesion a tire's bars shear), the same whatever tractor pulls on it.
godot::Dictionary track_info(const data::Track& track, double full_pull_m) {
    godot::Dictionary ground;
    if (const std::optional<track::Model> model = track::Model::create(track.ground)) {
        const soil::Surface start = model->surface_without_spots(0.0);
        ground["grip"] = tire::track_grip(start);
        ground["cone_index_kpa"] = units::pa_to_kpa(start.cone_index_pa);
        godot::Array profile;
        // Every step, and the full-pull line itself (a 110 m line, or one
        // between two steps).
        const double until_m = full_pull_m;
        const int steps = static_cast<int>(std::ceil(until_m / kProfileStep_m));
        for (int i = 0; i <= steps; ++i) {
            const double at_m = std::min(static_cast<double>(i) * kProfileStep_m, until_m);
            // A step a rounding past the line would repeat it.
            if (i > 0 && at_m <= static_cast<double>(i - 1) * kProfileStep_m) {
                break;
            }
            const soil::Surface here = model->surface_without_spots(at_m);
            godot::Dictionary point;
            point["at_m"] = at_m;
            point["grip"] = tire::track_grip(here);
            point["cone_index_kpa"] = units::pa_to_kpa(here.cone_index_pa);
            point["moisture"] = track::composition_at(track.ground, at_m).moisture;
            profile.push_back(point);
        }
        ground["profile"] = profile;
    }
    ground["clay_fraction"] = track.ground.soil.clay_fraction;
    ground["moisture"] = track::composition_at(track.ground, 0.0).moisture;
    ground["tip"] = to_godot(track.setup_tip);
    return ground;
}

godot::String TractorPullEvent::get_turn() const {
    const field::LiveEvent* event = season_ ? season_->event() : nullptr;
    return event != nullptr ? godot::String{turn_name(event->turn())} : godot::String{};
}

godot::Dictionary TractorPullEvent::get_event() const {
    godot::Dictionary out;
    if (!season_ || !definition_ || season_->event() == nullptr) {
        return out;
    }
    const field::LiveEvent& event = *season_->event();
    const int index = season_->events_started() - 1;
    out["name"] = to_godot(definition_->rounds.at(static_cast<std::size_t>(index)).name);
    out["index"] = index;
    out["count"] = season_->event_count();
    out["pullers"] = event.puller_count();
    out["full_pull_m"] = event.full_pull_m();
    out["standard_full_pull_m"] = first_line_m();
    out["pull_off_places"] = definition_->event.rules.pull_off_places;
    out["turn"] = turn_name(event.turn());
    if (const std::optional<event::Pull> pull = event.pending_pull()) {
        out["pull_kind"] = kind_name(pull->kind);
        out["pull_off_round"] = pull->pull_off_round;
    }
    // A pull stopped short of the restart line may move this many places
    // later (move_back()), if it may at all.
    out["move_back_places"] = event.may_defer_player() ? event::kDeferPlaces : 0;
    // How big the event is, when it is pulled and in what weather, for the
    // venue's look.
    const data::SeasonRound& round = definition_->rounds.at(static_cast<std::size_t>(index));
    out["size"] = to_godot(std::string{data::name_of(round.size)});
    out["time"] = to_godot(std::string{data::name_of(round.time_of_day)});
    out["weather"] = to_godot(std::string{data::name_of(round.weather)});
    // The track at the start line, and along it to the full-pull line, for
    // the pit board and its track screen: the ground as prepared, not the
    // hard and weak spots, which only the crew's report tells.
    out["track"] = track_info(round.track, event.full_pull_m());
    out["engine_wear"] = event.wear().at(static_cast<std::size_t>(field::LiveSeason::kPlayer));
    out["engine_wears"] = player_tractor().engine.durability.has_value();
    out["under_way"] = std::ranges::any_of(event.log(), [&](const field::LogEntry& e) {
        return (e.deciding >= 0 ? e.deciding : e.pull.puller) == event.player();
    });
    return out;
}

std::int64_t TractorPullEvent::advance(std::int64_t max_steps) {
    if (!season_ || season_->event() == nullptr) {
        return 0;
    }
    return season_->event()->advance(max_steps);
}

godot::String TractorPullEvent::name_of(int puller) const {
    if (puller >= 0 && static_cast<std::size_t>(puller) < names_.size()) {
        return to_godot(names_[static_cast<std::size_t>(puller)]);
    }
    // A guest at the event being pulled: after the competitors, the
    // pool's guests drawn for it.
    if (season_ && definition_ && season_->events_started() > 0) {
        const int i = puller - season_->puller_count();
        const std::vector<std::string>& pool = definition_->event.game.guest_names;
        if (i >= 0 && i < season_->guests().per_event) {
            const int guest = season_->guests_at_event(season_->events_started() - 1)
                                  .at(static_cast<std::size_t>(i));
            if (guest >= 0 && static_cast<std::size_t>(guest) < pool.size()) {
                return to_godot(pool[static_cast<std::size_t>(guest)]);
            }
        }
    }
    return godot::vformat("#%d", puller + 1);
}

double TractorPullEvent::first_line_m() const {
    return definition_ ? definition_->event.rules.full_pull_m : 0.0;
}

godot::Dictionary TractorPullEvent::get_tuning() const {
    godot::Dictionary out;
    if (!season_) {
        return out;
    }
    const vehicle::Params tractor = player_tractor();
    const vehicle::Params set = vehicle::tuned(tractor, tuning_);
    const tire::Pressure& pressure = tractor.rear_tire.pressure;
    out["ballast"] = tractor.chassis.ballast.mass_kg > 0.0;
    out["ballast_kg"] = tractor.chassis.ballast.mass_kg;
    out["ballast_position"] = set.chassis.ballast.position;
    out["rear_share"] = chassis::rear_axle_share(set.chassis);
    out["pressure"] = pressure.reference_bar > 0.0;
    out["pressure_bar"] = tuning_.rear_tire_pressure_bar;
    out["min_bar"] = pressure.min_bar;
    out["max_bar"] = pressure.max_bar;
    // Adjustable once a drawbar above the lowest hole is bought: with the
    // farm drawbar alone there is one hole.
    out["hitch"] = tractor.chassis.hitch_min_height_m > 0.0 &&
                   tractor.chassis.hitch_height_m > tractor.chassis.hitch_min_height_m;
    out["hitch_m"] = set.chassis.hitch_height_m;
    out["min_hitch_m"] = tractor.chassis.hitch_min_height_m;
    out["max_hitch_m"] = tractor.chassis.hitch_height_m;
    // The engine's settings, and what they set (vehicle::tuned holds each
    // to its range).
    const engine::SettingRanges& ranges = tractor.engine.settings;
    out["fuel_curve"] = ranges.fuel_curve_tilt > 0.0;
    out["fuel_curve_share"] = tuning_.fuel_curve;
    out["fuel_curve_tilt"] = ranges.fuel_curve_tilt;
    out["wastegate"] = ranges.wastegate_range > 0.0;
    out["wastegate_share"] = tuning_.wastegate;
    out["full_boost_bar"] = units::pa_to_bar(tractor.engine.full_boost_pressure_pa);
    out["boost_cap_bar"] =
        units::pa_to_bar(set.engine.boost_cap_pa > 0.0 ? set.engine.boost_cap_pa
                                                       : tractor.engine.full_boost_pressure_pa);
    out["min_boost_cap_bar"] =
        units::pa_to_bar(tractor.engine.full_boost_pressure_pa * (1.0 - ranges.wastegate_range));
    out["water"] = ranges.water_max_kg_s > 0.0 && tractor.engine.charge_air.has_value();
    out["water_share"] = tuning_.water;
    out["water_g_s"] =
        set.engine.charge_air ? set.engine.charge_air->water_kg_s * kGramsPerKilogram : 0.0;
    out["own_water_g_s"] =
        tractor.engine.charge_air ? tractor.engine.charge_air->water_kg_s * kGramsPerKilogram : 0.0;
    out["max_water_g_s"] = ranges.water_max_kg_s * kGramsPerKilogram;
    // The mixture on methanol, fuel per kg of air: as set, the engine's own
    // (rich) and the leanest it goes.
    const auto fuel_per_air = [](const engine::Params& engine) {
        return engine.charge_air.value_or(engine::ChargeAir{})
            .methanol.value_or(engine::Methanol{})
            .fuel_per_air;
    };
    out["methanol"] = fuel_per_air(tractor.engine) > 0.0;
    out["mixture"] = ranges.leanest_fuel_per_air > 0.0;
    out["mixture_share"] = tuning_.mixture;
    out["fuel_per_air"] = fuel_per_air(set.engine);
    out["own_fuel_per_air"] = fuel_per_air(tractor.engine);
    out["leanest_fuel_per_air"] = ranges.leanest_fuel_per_air;
    // The custom map: the torque it adds at the setting, and the chance
    // the event's typical pulls break the engine from its wear now, soft
    // and as set (engine::estimated_break_chance) at the boost as set, so
    // the screen shows the risk.
    out["map"] = ranges.map_torque_gain > 0.0;
    out["map_share"] = tuning_.map;
    out["map_torque_gain"] = ranges.map_torque_gain;
    out["map_gain_share"] = set.engine.map * ranges.map_torque_gain;
    const engine::Durability durability = tractor.engine.durability.value_or(engine::Durability{});
    const double wear = player_engine_wear();
    const double boost_pa = engine::capped_full_boost_pa(set.engine);
    const int pulls = player_pulls_left();
    out["break_chance_soft"] =
        engine::estimated_break_chance(durability, wear, boost_pa, 0.0, pulls);
    out["break_chance"] =
        engine::estimated_break_chance(durability, wear, boost_pa, set.engine.map, pulls);
    // The engine card's dyno: as it comes, and as set.
    if (ranges.fuel_curve_tilt > 0.0 || ranges.wastegate_range > 0.0 ||
        ranges.water_max_kg_s > 0.0 || ranges.map_torque_gain > 0.0 ||
        ranges.leanest_fuel_per_air > 0.0) {
        godot::Dictionary engine_dyno;
        engine_dyno["as_built"] = dyno(tractor.engine);
        engine_dyno["set"] = dyno(set.engine);
        // The torque peak as set, which the crew chief reads a bog below
        // (crew::log_context), and the band the fuel curve tilts over, as
        // it comes: from its torque peak to its rated speed.
        engine_dyno["peak_rpm"] = units::rad_s_to_rpm(engine::torque_peak_omega_rad_s(set.engine));
        engine_dyno["band_from_rpm"] =
            units::rad_s_to_rpm(engine::torque_peak_omega_rad_s(tractor.engine));
        engine_dyno["rated_rpm"] = units::rad_s_to_rpm(tractor.engine.rated_omega_rad_s);
        out["engine_dyno"] = engine_dyno;
    }
    return out;
}

void TractorPullEvent::set_engine_tuning(double fuel_curve, double wastegate, double water,
                                         double map, double mixture) {
    if (!season_ || !std::isfinite(fuel_curve) || !std::isfinite(wastegate) ||
        !std::isfinite(water) || !std::isfinite(map) || !std::isfinite(mixture)) {
        return;
    }
    // Kept whatever the engine has, so a part bought later starts from the
    // setting; vehicle::tuned ignores a setting the engine does not have.
    tuning_.fuel_curve = std::clamp(fuel_curve, -1.0, 1.0);
    tuning_.wastegate = std::clamp(wastegate, 0.0, 1.0);
    tuning_.water = std::clamp(water, 0.0, 1.0);
    tuning_.map = std::clamp(map, 0.0, 1.0);
    tuning_.mixture = std::clamp(mixture, 0.0, 1.0);
}

void TractorPullEvent::set_tuning(double ballast_position, double pressure_bar, double hitch_m) {
    // A setting that is not a number (a 0/0 in GDScript) leaves the tuning
    // as it is: std::clamp would keep it, and the save would refuse it.
    if (!season_ || !std::isfinite(ballast_position) || !std::isfinite(pressure_bar) ||
        !std::isfinite(hitch_m)) {
        return;
    }
    // The top hole is kept as 0, so a drawbar bought later raises it
    // (vehicle::hitch_setting); vehicle::tuned holds the rest to the
    // tractor's holes.
    tuning_.hitch_height_m = vehicle::hitch_setting(player_tractor(), hitch_m);
    const tire::Pressure pressure = player_tractor().rear_tire.pressure;
    tuning_.ballast_position = std::clamp(ballast_position, 0.0, 1.0);
    if (pressure.reference_bar > 0.0) {
        tuning_.rear_tire_pressure_bar =
            std::clamp(pressure_bar, pressure.min_bar, pressure.max_bar);
    }
}

PullKey TractorPullEvent::pull_key() const {
    return {.season_id = get_instance_id(),
            .event = season_ ? season_->events_started() : 0,
            .log_size = get_log_size()};
}

godot::Dictionary TractorPullEvent::entry(const field::LogEntry& e, double line_before_m) const {
    godot::Dictionary out;
    if (e.deciding >= 0) {
        out["deciding"] = e.deciding;
        out["name"] = name_of(e.deciding);
        out["keep"] = e.keep;
        return out;
    }
    out["puller"] = e.pull.puller;
    out["name"] = name_of(e.pull.puller);
    out["guest"] = season_->event()->guest(e.pull.puller);
    out["kind"] = kind_name(e.pull.kind);
    out["pull_off_round"] = e.pull.pull_off_round;
    out["reached_m"] = e.reached_m;
    out["disqualified"] = e.disqualified;
    // A test pull between the line and the extended line moved the line
    // instead: it counts its distance, not a full pull.
    out["full_pull"] = !e.disqualified && e.reached_m >= line_before_m &&
                       e.outcome.change != event::SledChange::kLineExtended;
    out["gear"] = e.gear;
    out["change"] = change_name(e.outcome.change);
    out["steps"] = e.outcome.steps;
    out["full_pull_m"] = e.full_pull_m;
    out["moved_back"] = e.moved_back;
    out["withdrew"] = e.withdrew;
    out["wear_after"] = e.wear_after;
    out["breakage"] = breakage_name(e.breakage);
    return out;
}

godot::Array TractorPullEvent::get_log(std::int64_t from) const {
    godot::Array out;
    if (!season_ || season_->event() == nullptr) {
        return out;
    }
    // The line before each pull is the line after the one before it.
    double line_m = first_line_m();
    const auto log = season_->event()->log();
    for (std::size_t i = 0; i < log.size(); ++i) {
        if (static_cast<std::int64_t>(i) >= from) {
            out.push_back(entry(log[i], line_m));
        }
        if (log[i].deciding < 0) {
            line_m = log[i].full_pull_m;
        }
    }
    return out;
}

std::int64_t TractorPullEvent::get_log_size() const {
    if (!season_ || season_->event() == nullptr) {
        return 0;
    }
    return static_cast<std::int64_t>(season_->event()->log().size());
}

godot::Array TractorPullEvent::get_standings() const {
    godot::Array out;
    if (!season_ || season_->event() == nullptr) {
        return out;
    }
    const std::span<const event::Standing> standings = season_->event()->standings();
    // What each place scores in the championship once the event is over:
    // by place among the competitors, nothing for a guest.
    const std::array<int, event::kMaxPullers> points =
        season::event_points(season_->points(), standings);
    for (std::size_t i = 0; i < standings.size(); ++i) {
        const event::Standing& s = standings[i];
        godot::Dictionary line;
        line["place"] = s.place;
        line["guest"] = s.guest;
        line["puller"] = s.puller;
        line["name"] = name_of(s.puller);
        line["distance_m"] = s.distance_m;
        line["full_pull"] = s.full_pull;
        line["disqualified"] = s.disqualified;
        line["withdrawn"] = s.withdrawn;
        line["did_not_start"] = s.did_not_start;
        line["made_pull_off"] = s.made_pull_off;
        line["pull_off_rounds"] = s.pull_off_rounds;
        line["pull_off_distance_m"] = s.pull_off_distance_m();
        godot::PackedFloat64Array rounds;
        for (int r = 0; r < s.pull_off_rounds; ++r) {
            rounds.push_back(s.pull_off_distances_m.at(static_cast<std::size_t>(r)));
        }
        line["pull_off_distances_m"] = rounds;
        line["points"] = points.at(i);
        out.push_back(line);
    }
    return out;
}

session::Setup TractorPullEvent::started(session::Setup setup) const {
    const double max_m = run::max_start_offset_m(setup.tractor, setup.rules);
    setup.start_y_m = std::clamp(start_y_m_, -max_m, max_m);
    return setup;
}

std::optional<session::Setup> TractorPullEvent::player_setup() const {
    if (!season_ || season_->event() == nullptr ||
        season_->event()->turn() != field::LiveEvent::Turn::kPlayerPull) {
        return std::nullopt;
    }
    session::Setup setup =
        started(data::run_setup(vehicle::tuned(player_tractor(), tuning_), *season_->event()));
    // The counting pull may break the engine (a practice pull never does).
    setup.breakdown = season_->event()->player_breakdown();
    return setup;
}

bool TractorPullEvent::towed_back() const {
    return definition_ && definition_->event.class_rules.towed_back;
}

std::optional<session::Setup> TractorPullEvent::practice_setup(const data::Track* track) const {
    std::optional<session::Setup> setup = practice_setup_as_set(track);
    if (setup && definition_ && practice_sled_steps_ != 0) {
        setup->sled = event::practice_sled(setup->sled, definition_->event.rules,
                                           practice_steps(setup->sled));
    }
    return setup;
}

std::optional<session::Setup> TractorPullEvent::practice_setup_on(
    const godot::String& track_path) const {
    if (track_path.is_empty()) {
        return practice_setup_as_set(nullptr);
    }
    const auto track = data::load_track(to_std(track_path), read_godot_file);
    if (!track) {
        return std::nullopt;
    }
    return practice_setup_as_set(&track.value());
}

int TractorPullEvent::practice_steps(const sled::Params& as_set) const {
    if (!definition_) {
        return 0;
    }
    const event::PracticeSteps range = event::practice_steps(as_set, definition_->event.rules);
    return std::clamp(practice_sled_steps_, range.lightest, range.heaviest);
}

godot::Dictionary TractorPullEvent::get_practice_sled(const godot::String& track_path) const {
    const std::optional<session::Setup> setup = practice_setup_on(track_path);
    if (!setup || !definition_) {
        return {};
    }
    const event::Rules& rules = definition_->event.rules;
    const sled::Params& as_set = setup->sled;
    const event::PracticeSteps range = event::practice_steps(as_set, rules);
    const int steps = practice_steps(as_set);
    const sled::Params pulled = event::practice_sled(as_set, rules, steps);
    godot::Dictionary out;
    out["steps"] = steps;
    out["lightest"] = range.lightest;
    out["heaviest"] = range.heaviest;
    out["kg"] = sled::total_mass_kg(pulled);
    out["knives"] = pulled.knives.count;
    out["knife_depth_m"] = pulled.knives.depth_m;
    // Past the furthest a pull goes, the push-down plays no part: -1.
    out["pushdown_m"] =
        pulled.pushdown_start_m < rules.max_distance_m ? pulled.pushdown_start_m : -1.0;
    return out;
}

void TractorPullEvent::set_practice_sled(int steps) {
    practice_sled_steps_ = std::clamp(steps, -event::kMostPracticeSteps, event::kMostPracticeSteps);
}

std::optional<session::Setup> TractorPullEvent::practice_setup_as_set(
    const data::Track* track) const {
    if (!season_ || !definition_ || season_->event() == nullptr) {
        return std::nullopt;
    }
    const vehicle::Params tractor = vehicle::tuned(player_tractor(), tuning_);
    if (track != nullptr) {
        // The class's sled on the chosen track, as its operator first sets
        // it, and the class's rules there: a competition pull to its
        // full-pull line, as a practice pull at the event is.
        session::Setup setup = data::run_setup(tractor, definition_->event.sled, *track, 0);
        const event::Rules& rules = definition_->event.rules;
        setup.rules = field::pull_rules(rules, data::venue(definition_->event.sled, *track),
                                        rules.full_pull_m, event::PullKind::kCompetition);
        return started(setup);
    }
    return started(data::run_setup(tractor, *season_->event()));
}

godot::Dictionary TractorPullEvent::get_track_info(const godot::String& track_path) const {
    const auto track = data::load_track(to_std(track_path), read_godot_file);
    if (!track) {
        return {};
    }
    // To the class's full-pull line, as the pull there will have it.
    const double line_m =
        definition_ ? definition_->event.rules.full_pull_m : track.value().rules.full_pull_line_m;
    return track_info(track.value(), line_m);
}

godot::Dictionary TractorPullEvent::get_crew_report() const {
    godot::Dictionary out;
    if (!season_ || season_->event() == nullptr) {
        return out;
    }
    const field::LiveEvent& event = *season_->event();
    const run::Rules rules = event.pull_rules();
    const vehicle::Params tractor = vehicle::tuned(player_tractor(), tuning_);
    const double max_m = run::max_start_offset_m(tractor, rules);
    // About 15 KB: on the heap, not the stack of a Godot call.
    const auto report = std::make_unique<crew::Report>(event.player_crew_report());
    godot::Array spots;
    for (const crew::ReportedSpot& spot : report->view()) {
        godot::Dictionary line;
        line["kind"] = spot.kind == crew::SpotKind::kHard ? "hard" : "weak";
        line["at_m"] = spot.at_m;
        line["y_m"] = spot.centre_y_m;
        line["width_m"] = spot.width_m;
        line["length_m"] = spot.length_m;
        line["strength"] = spot.strength;
        spots.push_back(line);
    }
    const std::optional<event::Pull> pull = event.pending_pull();
    out["spots"] = spots;
    out["uncertainty"] = report->uncertainty;
    out["pulls_seen"] = event.pulls_done();
    out["pull_off"] = pull.has_value() && pull->kind == event::PullKind::kPullOff;
    out["suggested_y_m"] = crew::best_line_m(*report, tractor, max_m);
    // The gear the player's own tractor, as brought to the event, went
    // furthest in at its gear trials: the crew's idea, not the rivals'
    // choices.
    out["gear"] = event.player_best_gear();
    out["max_y_m"] = max_m;
    out["start_y_m"] = std::clamp(start_y_m_, -max_m, max_m);
    out["lane_width_m"] = rules.lane_width_m;
    out["full_pull_m"] = rules.full_pull_line_m;
    // For drawing the line: the rear tires' track and width, the pan's
    // width, and how far off a reported spot may be.
    out["rear_track_m"] = tractor.chassis.rear_track_m;
    out["rear_tire_width_m"] = tractor.rear_tire.size.section_width_m;
    out["pan_half_width_m"] = sled::kPanHalfWidth_m;
    out["along_error_m"] = crew::kAlongError_m * report->uncertainty;
    out["across_error_m"] = crew::kAcrossError_m * report->uncertainty;
    return out;
}

void TractorPullEvent::set_start(double y_m) {
    if (std::isfinite(y_m)) {
        start_y_m_ = y_m;
    }
}

godot::Dictionary TractorPullEvent::record_pull(const godot::Ref<TractorPullRun>& run) {
    if (!season_ || season_->event() == nullptr || run.is_null()) {
        return {};
    }
    field::LiveEvent& event = *season_->event();
    const session::Session* session = run->session();
    if (event.turn() != field::LiveEvent::Turn::kPlayerPull || session == nullptr ||
        run->event_pull() != std::optional<PullKey>{pull_key()}) {
        return {};
    }
    const std::optional<run::Result>& result = session->result();
    if (!result.has_value()) {
        return {};
    }
    const double line_before_m = event.full_pull_m();
    const double wear_before =
        event.wear().at(static_cast<std::size_t>(field::LiveSeason::kPlayer));
    event.record_player(*result, session->current().gear);
    godot::Dictionary out = entry(event.log().back(), line_before_m);
    out["wear_before"] = wear_before;
    return out;
}

godot::Dictionary TractorPullEvent::move_back() {
    if (!season_ || season_->event() == nullptr) {
        return {};
    }
    field::LiveEvent& event = *season_->event();
    const double line_m = event.full_pull_m();
    if (event.defer_player() == 0) {
        return {};
    }
    return entry(event.log().back(), line_m);
}

field::LiveEvent::Left TractorPullEvent::leave(field::LiveEvent& event, const TractorPullRun* run,
                                               bool hooked_on, bool moved_back) const {
    const session::Session* session = run != nullptr ? run->session() : nullptr;
    const bool ours = session != nullptr && event.turn() == field::LiveEvent::Turn::kPlayerPull &&
                      run->event_pull() == std::optional<PullKey>{pull_key()};
    if (!ours) {
        field::LiveEvent::Leaving leaving;
        leaving.hooked_on = hooked_on;
        return event.leave_player(leaving);
    }
    return event.leave_player({.ended = session->result(),
                               .gear = session->current().gear,
                               .moved_back = moved_back,
                               .hooked_on = hooked_on,
                               .so_far = session->so_far()});
}

godot::String TractorPullEvent::get_withdrawal(const godot::Ref<TractorPullRun>& run,
                                               bool hooked_on, bool moved_back) const {
    if (!season_ || season_->event() == nullptr) {
        return "";
    }
    // On the heap: a LiveEvent is large.
    const auto copy = std::make_unique<field::LiveEvent>(*season_->event());
    switch (leave(*copy, run.ptr(), hooked_on, moved_back)) {
        case field::LiveEvent::Left::kNothing:
            return "";
        case field::LiveEvent::Left::kRecorded:
            return "recorded";
        case field::LiveEvent::Left::kWithdrawn:
            break;
    }
    for (const event::Standing& s : copy->standings()) {
        if (s.puller != copy->player()) {
            continue;
        }
        if (s.did_not_start) {
            return "dns";
        }
        if (s.made_pull_off) {
            return "pull_off";
        }
        return s.disqualified ? "dq" : "dnf";
    }
    return "";
}

godot::Dictionary TractorPullEvent::withdraw(const godot::Ref<TractorPullRun>& run, bool hooked_on,
                                             bool moved_back) {
    if (!season_ || season_->event() == nullptr) {
        return {};
    }
    field::LiveEvent& event = *season_->event();
    const double line_m = event.full_pull_m();
    if (leave(event, run.ptr(), hooked_on, moved_back) == field::LiveEvent::Left::kNothing) {
        return {};
    }
    return entry(event.log().back(), line_m);
}

bool TractorPullEvent::get_suggested_keep() const {
    return season_ && season_->event() != nullptr && season_->event()->suggested_keep();
}

void TractorPullEvent::decide(bool keep) {
    if (season_ && season_->event() != nullptr) {
        season_->event()->decide_player(keep);
    }
}

bool TractorPullEvent::score_event() {
    if (!season_ || !definition_ || !career_) {
        return false;
    }
    if (!season_->score_event(definition_->prize_money_eur, definition_->garage.catalogue, *career_,
                              definition_->season_prize_eur)) {
        return false;
    }
    // A season in the career's class counts, once: its last event is
    // scored once.
    if (season_->over() && career_definition_ && season_path_ == class_season()) {
        career::finish_season(progress_, career_definition_->ladder, season_->standings(),
                              field::LiveSeason::kPlayer);
    }
    return true;
}

std::int64_t TractorPullEvent::get_event_prize() const {
    if (!season_ || !definition_) {
        return 0;
    }
    const std::optional<event::Standing> standing = season_->player_standing();
    return standing ? garage::prize_eur(definition_->prize_money_eur, *standing) : 0;
}

std::int64_t TractorPullEvent::get_season_prize() const {
    if (!season_ || !definition_ || !season_->over()) {
        return 0;
    }
    return garage::season_prize_eur(definition_->season_prize_eur,
                                    season_->player_championship_place());
}

std::int64_t TractorPullEvent::get_sponsor_money() const {
    return season_ ? season_->sponsor_paid_eur() : 0;
}

vehicle::Params TractorPullEvent::player_tractor() const {
    return career_ ? tractor_of(*career_) : season_->player().tractor;
}

vehicle::Params TractorPullEvent::tractor_of(const garage::Career& career) const {
    const vehicle::Params& reference = season_->player().tractor;
    if (!definition_) {
        return reference;
    }
    const garage::Catalogue& catalogue = definition_->garage.catalogue;
    // The season loader checked every level against the class, so this
    // holds; were it ever refused, the tractor the career starts with is the
    // honest fallback, not the rivals' reference.
    const std::optional<vehicle::Params> equipped = garage::equipped(reference, catalogue, career);
    if (equipped) {
        return *equipped;
    }
    return garage::equipped(reference, catalogue, garage::new_career(catalogue))
        .value_or(reference);
}

godot::Dictionary TractorPullEvent::get_garage() const {
    godot::Dictionary out;
    if (!season_ || !definition_ || !career_) {
        return out;
    }
    const data::GarageDefinition& garage = definition_->garage;
    out["money_eur"] = career_->money_eur;
    out["can_buy"] = season_->player_may_change_tractor();
    out["fully_upgraded"] = garage::fully_upgraded(garage.catalogue, *career_);
    out["data_logger"] = garage.data_logger;
    godot::Array upgrades;
    for (std::size_t i = 0; i < garage.catalogue.count; ++i) {
        const garage::Upgrade& upgrade = garage.catalogue.upgrades.at(i);
        const data::UpgradeText& text = garage.texts.at(i);
        const auto top = static_cast<int>(upgrade.level_count) - 1;
        const int level = std::clamp(career_->levels.at(i), 0, top);
        godot::Dictionary line;
        line["name"] = to_godot(text.name);
        line["level"] = level;
        line["levels"] = static_cast<int>(upgrade.level_count);
        line["label"] = to_godot(text.level_labels.at(static_cast<std::size_t>(level)));
        const bool at_top = level >= top;
        const auto next = static_cast<std::size_t>(at_top ? level : level + 1);
        line["next_label"] = at_top ? godot::String{} : to_godot(text.level_labels.at(next));
        line["next_cost_eur"] = at_top ? std::int64_t{0} : upgrade.levels.at(next).cost_eur;
        line["counts"] = garage::counts(garage.catalogue, *career_, i);
        line["part"] = part_name(upgrade.part);
        godot::PackedStringArray labels;
        godot::Array costs;
        for (std::size_t l = 0; l < upgrade.level_count; ++l) {
            labels.push_back(to_godot(text.level_labels.at(l)));
            costs.push_back(upgrade.levels.at(l).cost_eur);
        }
        line["labels"] = labels;
        line["costs"] = costs;
        line["for"] =
            upgrade.choice == garage::kNoChoice
                ? godot::String{}
                : to_godot(
                      garage.choice_texts.at(static_cast<std::size_t>(upgrade.choice))
                          .alternative_labels.at(static_cast<std::size_t>(upgrade.alternative)));
        upgrades.push_back(line);
    }
    out["upgrades"] = upgrades;
    godot::Array choices;
    for (std::size_t c = 0; c < garage.catalogue.choice_count; ++c) {
        const garage::Choice& choice = garage.catalogue.choices.at(c);
        const data::ChoiceText& text = garage.choice_texts.at(c);
        godot::Dictionary line;
        line["name"] = to_godot(text.name);
        line["fitted"] = static_cast<std::int64_t>(garage::fitted(garage.catalogue, *career_, c));
        line["slot"] = slot_name(choice.slot);
        godot::Array alternatives;
        for (std::size_t a = 0; a < choice.alternative_count; ++a) {
            godot::Dictionary alternative;
            alternative["label"] = to_godot(text.alternative_labels.at(a));
            alternative["cost_eur"] = choice.alternatives.at(a).cost_eur;
            alternative["owned"] = garage::owns(*career_, c, a);
            // What it is made for (a final drive's tires): "Puller tires",
            // or "" for any.
            const garage::Alternative& made = choice.alternatives.at(a);
            alternative["suits"] =
                made.suits_choice == garage::kNoChoice
                    ? godot::String{}
                    : to_godot(garage.choice_texts.at(static_cast<std::size_t>(made.suits_choice))
                                   .alternative_labels.at(
                                       static_cast<std::size_t>(made.suits_alternative)));
            alternatives.push_back(alternative);
        }
        line["alternatives"] = alternatives;
        choices.push_back(line);
    }
    out["choices"] = choices;
    // The crew chief's advice: the alternative that suits what is fitted
    // (garage::advice), e.g. the final drive for the tires; {} when all
    // suits.
    godot::Dictionary advice;
    if (const std::optional<garage::Advice> a = garage::advice(garage.catalogue, *career_)) {
        const data::ChoiceText& text = garage.choice_texts.at(a->choice);
        const garage::Alternative& suited =
            garage.catalogue.choices.at(a->choice).alternatives.at(a->alternative);
        advice["choice"] = static_cast<std::int64_t>(a->choice);
        advice["alternative"] = static_cast<std::int64_t>(a->alternative);
        advice["label"] = to_godot(text.alternative_labels.at(a->alternative));
        advice["for"] = to_godot(
            garage.choice_texts.at(static_cast<std::size_t>(suited.suits_choice))
                .alternative_labels.at(static_cast<std::size_t>(suited.suits_alternative)));
        advice["owned"] = garage::owns(*career_, a->choice, a->alternative);
    }
    out["advice"] = advice;
    out["power_hp"] =
        units::w_to_metric_hp(engine::max_settled_net_power_w(player_tractor().engine));
    out["engine"] = engine_health();
    return out;
}

bool TractorPullEvent::may_maintain() const {
    return season_ && season_->player_may_maintain();
}

void TractorPullEvent::keep_player_wear() {
    // The event started from the career's wear: it pulls on from the
    // maintained engine.
    if (!season_ || !definition_ || !career_) {
        return;
    }
    // may_maintain() held before the career paid, and a maintained engine's
    // wear is in [0, 1): the season takes it.
    [[maybe_unused]] const bool kept =
        season_->set_player_wear(garage::engine_wear(definition_->garage.catalogue, *career_));
    assert(kept);
}

int TractorPullEvent::player_pulls_left() const {
    // Between events: the next event's pull and a place in its pull-off.
    constexpr int kEventPulls = 2;
    if (!season_ || season_->between_events() || season_->event() == nullptr) {
        return kEventPulls;
    }
    return season_->event()->pulls_ahead(field::LiveSeason::kPlayer);
}

double TractorPullEvent::player_engine_wear() const {
    if (!season_ || !definition_ || !career_) {
        return 0.0;
    }
    // During an event the engine wears pull by pull; the career has it
    // again once the event is scored.
    if (!season_->between_events() && season_->event() != nullptr) {
        return season_->event()->wear().at(static_cast<std::size_t>(field::LiveSeason::kPlayer));
    }
    return garage::engine_wear(definition_->garage.catalogue, *career_);
}

godot::Dictionary TractorPullEvent::engine_health() const {
    godot::Dictionary out;
    if (!season_ || !definition_) {
        return out;
    }
    const data::GarageDefinition& garage = definition_->garage;
    const garage::Maintenance& maintenance = garage.catalogue.maintenance;
    if (maintenance.stage_count == 0) {
        return out;
    }
    out["wears"] = player_tractor().engine.durability.has_value();
    out["wear"] = player_engine_wear();
    // Until the player's first pull of an event: the start screen starts
    // the event before the player sees the garage.
    out["can_maintain"] = may_maintain();
    // Once between events; the wear maintenance no longer takes off.
    out["maintained"] = career_ && career_->maintained;
    out["lasting"] = career_ ? garage::engine_condition(garage.catalogue, *career_).lasting : 0.0;
    godot::Array stages;
    for (std::size_t i = 0; i < maintenance.stage_count; ++i) {
        const garage::MaintenanceStage& stage = maintenance.stages.at(i);
        godot::Dictionary line;
        line["name"] = to_godot(garage.stage_names.at(i));
        line["takes_off"] = stage.takes_off;
        line["cost_eur"] = stage.cost_eur;
        stages.push_back(line);
    }
    out["stages"] = stages;
    out["rebuild_cost_eur"] = maintenance.rebuild_cost_eur;
    out["new_engine_cost_eur"] = maintenance.new_engine_cost_eur;
    return out;
}

godot::String TractorPullEvent::maintain(std::int64_t stage) {
    if (!season_ || !definition_ || !career_ || stage < 0) {
        return "no such stage";
    }
    if (!may_maintain()) {
        return "not during an event";
    }
    const std::optional<garage::BuyError> error =
        garage::maintain(*career_, definition_->garage.catalogue, static_cast<std::size_t>(stage));
    if (error) {
        return maintenance_error(*error);
    }
    keep_player_wear();
    return {};
}

godot::String TractorPullEvent::new_engine() {
    if (!season_ || !definition_ || !career_) {
        return "no such stage";
    }
    if (!may_maintain()) {
        return "not during an event";
    }
    const std::optional<garage::BuyError> error =
        garage::new_engine(*career_, definition_->garage.catalogue);
    if (error) {
        return maintenance_error(*error);
    }
    keep_player_wear();
    return {};
}

godot::Dictionary TractorPullEvent::get_upgrade_dyno(std::int64_t index) const {
    godot::Dictionary out;
    if (!season_ || !definition_ || !career_ || index < 0 ||
        static_cast<std::size_t>(index) >= definition_->garage.catalogue.count) {
        return out;
    }
    const garage::Catalogue& catalogue = definition_->garage.catalogue;
    const vehicle::Params& reference = season_->player().tractor;
    const auto i = static_cast<std::size_t>(index);
    out["now"] = dyno(player_tractor().engine);
    garage::Career next = *career_;
    const int top = static_cast<int>(catalogue.upgrades.at(i).level_count) - 1;
    if (next.levels.at(i) < top) {
        ++next.levels.at(i);
        if (const std::optional<vehicle::Params> built =
                garage::equipped(reference, catalogue, next)) {
            out["next"] = dyno(built->engine);
        }
    }
    return out;
}

godot::Array TractorPullEvent::get_choice_dynos(std::int64_t choice) const {
    godot::Array out;
    if (!season_ || !definition_ || !career_ || choice < 0 ||
        static_cast<std::size_t>(choice) >= definition_->garage.catalogue.choice_count) {
        return out;
    }
    const garage::Catalogue& catalogue = definition_->garage.catalogue;
    const vehicle::Params& reference = season_->player().tractor;
    const auto c = static_cast<std::size_t>(choice);
    // Each alternative as if fitted, with the career's builds.
    for (std::size_t a = 0; a < catalogue.choices.at(c).alternative_count; ++a) {
        garage::Career trying = *career_;
        trying.owned.at(c) = static_cast<std::uint8_t>(trying.owned.at(c) | (1U << a));
        trying.fitted.at(c) = static_cast<int>(a);
        const std::optional<vehicle::Params> built = garage::equipped(reference, catalogue, trying);
        out.push_back(built ? dyno(built->engine) : godot::Dictionary{});
    }
    return out;
}

godot::String TractorPullEvent::buy_alternative(std::int64_t choice, std::int64_t alternative) {
    if (!season_ || !definition_ || !career_ || choice < 0 || alternative < 0) {
        return "no such part";
    }
    if (!season_->player_may_change_tractor()) {
        return "not during an event";
    }
    const std::optional<garage::BuyError> error = garage::buy_alternative(
        *career_, definition_->garage.catalogue, static_cast<std::size_t>(choice),
        static_cast<std::size_t>(alternative));
    if (error) {
        switch (*error) {
            case garage::BuyError::kNoSuchUpgrade:
            case garage::BuyError::kTopLevel:
            case garage::BuyError::kNotWorn:
            case garage::BuyError::kMaintained:
                return "no such part";
            case garage::BuyError::kOwned:
                return "owned already";
            case garage::BuyError::kNotEnoughMoney:
                return "not enough money";
        }
    }
    set_tuning(tuning_.ballast_position, tuning_.rear_tire_pressure_bar, tuning_.hitch_height_m);
    return {};
}

godot::String TractorPullEvent::fit_alternative(std::int64_t choice, std::int64_t alternative) {
    if (!season_ || !definition_ || !career_ || choice < 0 || alternative < 0) {
        return "no such part";
    }
    if (!season_->player_may_change_tractor()) {
        return "not during an event";
    }
    const std::optional<garage::FitError> error =
        garage::fit(*career_, definition_->garage.catalogue, static_cast<std::size_t>(choice),
                    static_cast<std::size_t>(alternative));
    if (error) {
        switch (*error) {
            case garage::FitError::kNoSuchAlternative:
                return "no such part";
            case garage::FitError::kNotOwned:
                return "not bought yet";
        }
    }
    set_tuning(tuning_.ballast_position, tuning_.rear_tire_pressure_bar, tuning_.hitch_height_m);
    return {};
}

godot::String TractorPullEvent::buy_upgrade(std::int64_t index) {
    if (!season_ || !definition_ || !career_ || index < 0) {
        return "no such upgrade";
    }
    if (!season_->player_may_change_tractor()) {
        return "not during an event";
    }
    const std::optional<garage::BuyError> error =
        garage::buy(*career_, definition_->garage.catalogue, static_cast<std::size_t>(index));
    if (error) {
        switch (*error) {
            case garage::BuyError::kNoSuchUpgrade:
                return "no such upgrade";
            case garage::BuyError::kTopLevel:
            case garage::BuyError::kNotWorn:
            case garage::BuyError::kMaintained:
                return "top level";
            case garage::BuyError::kNotEnoughMoney:
                return "not enough money";
            case garage::BuyError::kOwned:
                return "owned already";
        }
    }
    // The tuning keeps its settings, held to the new tractor's ranges.
    set_tuning(tuning_.ballast_position, tuning_.rear_tire_pressure_bar, tuning_.hitch_height_m);
    return {};
}

godot::Dictionary TractorPullEvent::get_dealer() const {
    godot::Dictionary out;
    if (!season_ || !definition_ || !career_) {
        return out;
    }
    const data::GarageDefinition& garage = definition_->garage;
    const garage::Dealer& dealer = garage.catalogue.dealer;
    out["money_eur"] = career_->money_eur;
    out["needs_tractor"] = garage::needs_tractor(garage.catalogue, *career_);
    out["can_buy"] = season_->player_may_change_tractor();
    out["model"] = career_->model;
    out["paint"] = career_->paint;
    out["paint_cost_eur"] = dealer.paint_cost_eur;
    godot::Array models;
    for (std::size_t m = 0; m < dealer.model_count && m < garage.model_texts.size(); ++m) {
        const data::ModelText& text = garage.model_texts[m];
        godot::Dictionary line;
        line["name"] = to_godot(text.name);
        line["style"] = to_godot(text.style);
        line["about"] = to_godot(text.about);
        line["cost_eur"] = dealer.model_cost_eur.at(m);
        line["price_eur"] = garage::model_price_eur(garage.catalogue, m, career_->money_eur);
        models.push_back(line);
    }
    out["models"] = models;
    godot::Array paints;
    for (const data::PaintText& text : garage.paint_texts) {
        godot::Dictionary line;
        line["name"] = to_godot(text.name);
        line["paint"] = to_godot(text.paint);
        line["trim"] = to_godot(text.trim);
        line["rims"] = to_godot(text.rims);
        paints.push_back(line);
    }
    out["paints"] = paints;
    return out;
}

godot::Dictionary TractorPullEvent::get_tractor_dimensions() const {
    if (!season_ || !definition_ || !career_) {
        return {};
    }
    return TractorPullRun::tractor_dimensions(vehicle::tuned(player_tractor(), tuning_));
}

godot::String TractorPullEvent::buy_tractor(std::int64_t model, std::int64_t paint) {
    if (!season_ || !definition_ || !career_ || model < 0 || paint < 0) {
        return "no such model";
    }
    if (!season_->player_may_change_tractor()) {
        return "not during an event";
    }
    const std::optional<garage::BuyError> error =
        garage::buy_model(*career_, definition_->garage.catalogue, static_cast<std::size_t>(model),
                          static_cast<std::size_t>(paint));
    if (!error) {
        return {};
    }
    switch (*error) {
        case garage::BuyError::kOwned:
            return "owned already";
        case garage::BuyError::kNotEnoughMoney:
            return "not enough money";
        case garage::BuyError::kNoSuchUpgrade:
        case garage::BuyError::kTopLevel:
        case garage::BuyError::kNotWorn:
        case garage::BuyError::kMaintained:
            break;
    }
    return "no such model";
}

godot::String TractorPullEvent::repaint(std::int64_t paint) {
    if (!season_ || !definition_ || !career_ || paint < 0) {
        return "no such paint";
    }
    if (!season_->player_may_change_tractor()) {
        return "not during an event";
    }
    if (career_->model == garage::kNoModel) {
        return "not bought yet";
    }
    const std::optional<garage::BuyError> error =
        garage::repaint(*career_, definition_->garage.catalogue, static_cast<std::size_t>(paint));
    if (!error) {
        return {};
    }
    switch (*error) {
        case garage::BuyError::kOwned:
            return "painted so already";
        case garage::BuyError::kNotEnoughMoney:
            return "not enough money";
        case garage::BuyError::kNoSuchUpgrade:
        case garage::BuyError::kTopLevel:
        case garage::BuyError::kNotWorn:
        case garage::BuyError::kMaintained:
            break;
    }
    return "no such paint";
}

bool TractorPullEvent::add_money(std::int64_t amount_eur) {
    if (!career_) {
        return false;
    }
    career_->money_eur = std::max<std::int64_t>(career_->money_eur + amount_eur, 0);
    return true;
}

godot::Array TractorPullEvent::get_season_standings() const {
    godot::Array out;
    if (!season_) {
        return out;
    }
    for (const season::Standing& s : season_->standings()) {
        godot::Dictionary line;
        line["place"] = s.place;
        line["puller"] = s.puller;
        line["name"] = name_of(s.puller);
        line["points"] = s.points;
        line["wins"] = s.wins;
        out.push_back(line);
    }
    return out;
}

void TractorPullEvent::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    ClassDB::bind_method(D_METHOD("start_season", "season_path", "seed"),
                         &TractorPullEvent::start_season);
    ClassDB::bind_method(D_METHOD("load_career", "career_path"), &TractorPullEvent::load_career);
    ClassDB::bind_method(D_METHOD("get_career"), &TractorPullEvent::get_career);
    ClassDB::bind_method(D_METHOD("new_career", "seed"), &TractorPullEvent::new_career);
    ClassDB::bind_method(D_METHOD("new_career_at", "rung", "seed"),
                         &TractorPullEvent::new_career_at);
    ClassDB::bind_method(D_METHOD("new_season", "seed"), &TractorPullEvent::new_season);
    ClassDB::bind_method(D_METHOD("resume_career", "save"), &TractorPullEvent::resume_career);
    ClassDB::bind_method(D_METHOD("move_up", "seed"), &TractorPullEvent::move_up);
    ClassDB::bind_method(D_METHOD("choose_season", "rung", "seed"),
                         &TractorPullEvent::choose_season);
    ClassDB::bind_method(D_METHOD("start_career", "season_path", "seed"),
                         &TractorPullEvent::start_career);
    ClassDB::bind_method(D_METHOD("get_save"), &TractorPullEvent::get_save);
    ClassDB::bind_static_method("TractorPullEvent", D_METHOD("check_save", "save"),
                                &TractorPullEvent::check_save);
    ClassDB::bind_method(D_METHOD("resume_season", "season_path", "save"),
                         &TractorPullEvent::resume_season);
    ClassDB::bind_method(D_METHOD("get_season"), &TractorPullEvent::get_season);
    ClassDB::bind_method(D_METHOD("start_event"), &TractorPullEvent::start_event);
    ClassDB::bind_method(D_METHOD("get_event"), &TractorPullEvent::get_event);
    ClassDB::bind_method(D_METHOD("get_turn"), &TractorPullEvent::get_turn);
    ClassDB::bind_method(D_METHOD("advance", "max_steps"), &TractorPullEvent::advance);
    ClassDB::bind_method(D_METHOD("get_log", "from"), &TractorPullEvent::get_log);
    ClassDB::bind_method(D_METHOD("get_log_size"), &TractorPullEvent::get_log_size);
    ClassDB::bind_method(D_METHOD("get_standings"), &TractorPullEvent::get_standings);
    ClassDB::bind_method(D_METHOD("record_pull", "run"), &TractorPullEvent::record_pull);
    ClassDB::bind_method(D_METHOD("move_back"), &TractorPullEvent::move_back);
    ClassDB::bind_method(D_METHOD("get_withdrawal", "run", "hooked_on", "moved_back"),
                         &TractorPullEvent::get_withdrawal);
    ClassDB::bind_method(D_METHOD("withdraw", "run", "hooked_on", "moved_back"),
                         &TractorPullEvent::withdraw);
    ClassDB::bind_method(D_METHOD("get_suggested_keep"), &TractorPullEvent::get_suggested_keep);
    ClassDB::bind_method(D_METHOD("decide", "keep"), &TractorPullEvent::decide);
    ClassDB::bind_method(D_METHOD("score_event"), &TractorPullEvent::score_event);
    ClassDB::bind_method(D_METHOD("get_season_standings"), &TractorPullEvent::get_season_standings);
    ClassDB::bind_method(D_METHOD("get_event_prize"), &TractorPullEvent::get_event_prize);
    ClassDB::bind_method(D_METHOD("get_season_prize"), &TractorPullEvent::get_season_prize);
    ClassDB::bind_method(D_METHOD("get_sponsor_money"), &TractorPullEvent::get_sponsor_money);
    ClassDB::bind_method(D_METHOD("get_garage"), &TractorPullEvent::get_garage);
    ClassDB::bind_method(D_METHOD("buy_upgrade", "index"), &TractorPullEvent::buy_upgrade);
    ClassDB::bind_method(D_METHOD("maintain", "stage"), &TractorPullEvent::maintain);
    ClassDB::bind_method(D_METHOD("new_engine"), &TractorPullEvent::new_engine);
    ClassDB::bind_method(D_METHOD("get_upgrade_dyno", "index"),
                         &TractorPullEvent::get_upgrade_dyno);
    ClassDB::bind_method(D_METHOD("get_choice_dynos", "choice"),
                         &TractorPullEvent::get_choice_dynos);
    ClassDB::bind_method(D_METHOD("buy_alternative", "choice", "alternative"),
                         &TractorPullEvent::buy_alternative);
    ClassDB::bind_method(D_METHOD("fit_alternative", "choice", "alternative"),
                         &TractorPullEvent::fit_alternative);
    ClassDB::bind_method(D_METHOD("get_dealer"), &TractorPullEvent::get_dealer);
    ClassDB::bind_method(D_METHOD("get_tractor_dimensions"),
                         &TractorPullEvent::get_tractor_dimensions);
    ClassDB::bind_method(D_METHOD("buy_tractor", "model", "paint"), &TractorPullEvent::buy_tractor);
    ClassDB::bind_method(D_METHOD("repaint", "paint"), &TractorPullEvent::repaint);
    ClassDB::bind_method(D_METHOD("add_money", "amount_eur"), &TractorPullEvent::add_money);
    ClassDB::bind_method(D_METHOD("get_tuning"), &TractorPullEvent::get_tuning);
    ClassDB::bind_method(D_METHOD("get_crew_report"), &TractorPullEvent::get_crew_report);
    ClassDB::bind_method(D_METHOD("get_track_info", "track_path"),
                         &TractorPullEvent::get_track_info);
    ClassDB::bind_method(D_METHOD("set_start", "y_m"), &TractorPullEvent::set_start);
    ClassDB::bind_method(D_METHOD("get_practice_sled", "track_path"),
                         &TractorPullEvent::get_practice_sled, DEFVAL(godot::String()));
    ClassDB::bind_method(D_METHOD("set_practice_sled", "steps"),
                         &TractorPullEvent::set_practice_sled);
    ClassDB::bind_method(
        D_METHOD("set_engine_tuning", "fuel_curve", "wastegate", "water", "map", "mixture"),
        &TractorPullEvent::set_engine_tuning, DEFVAL(0.0), DEFVAL(0.0));
    ClassDB::bind_method(D_METHOD("set_tuning", "ballast_position", "pressure_bar", "hitch_m"),
                         &TractorPullEvent::set_tuning, DEFVAL(0.0));
}

}  // namespace tp::godot_binding
