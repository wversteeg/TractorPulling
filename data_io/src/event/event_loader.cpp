#include "tp/data/event/event_loader.hpp"

#include "tp/core/driveline/driveline.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/core/units/conversions.hpp"
#include "tp/data/rules/class_rules_loader.hpp"
#include "tp/data/sled/sled_loader.hpp"
#include "tp/data/vehicle/tractor_loader.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../common/toml_reader.hpp"

namespace tp::data {

namespace {

struct FieldError {
    std::string_view field;
    std::string_view reason;
};

FieldError describe(event::ParamError error) {
    using event::ParamError;
    switch (error) {
        case ParamError::kNotFinite:
            return {"event.rules", "all values must be finite"};
        case ParamError::kDistancesOutOfOrder:
            return {"event.rules",
                    "need 0 < sled_target_m <= full_pull_m <= pull_off_full_pull_m <= "
                    "max_distance_m, full_pull_m < each of extended_full_pull_lines_m <= "
                    "max_distance_m in ascending order (at most 4), and "
                    "0 < qualifying_below_line_m < full_pull_m"};
        case ParamError::kPlacesOutOfRange:
            return {"event.rules.pull_off_places", "must be 1 to 32"};
        case ParamError::kTurnsOutOfOrder:
            return {"event.rules", "need 0 <= decide_after_pulls < repull_after_pulls"};
        case ParamError::kStepNotPositive:
            return {"event.rules.step_m", "must be > 0"};
        case ParamError::kMaxStepsNotPositive:
            return {"event.rules.max_steps_per_change", "must be >= 1"};
        case ParamError::kFirstPullOffMaxStepsNotPositive:
            return {"event.rules.first_pull_off_max_steps", "must be >= 1"};
        case ParamError::kOperatorJudgementOutOfRange:
            return {"event.rules.trouble_share", "must be 0 <= trouble_share < 1"};
        case ParamError::kSled:
            return {"event.sled", "invalid"};
        case ParamError::kRunningOrder:
            return {"event.pullers", "invalid"};
    }
    return {"event.rules", "invalid"};
}

// Written to also reject NaN.
bool pull_to_pull_valid(const field::PullToPull& pull_to_pull) {
    const auto share_ok = [](double share) { return share >= 0.0 && share < 1.0; };
    return share_ok(pull_to_pull.grip_share) && pull_to_pull.clutch_slip_in_s >= 0.0 &&
           share_ok(pull_to_pull.pan_drag_share);
}

FieldError describe(field::ParamError error) {
    using field::ParamError;
    switch (error) {
        case ParamError::kNotFinite:
            return {"event.field", "all values must be finite"};
        case ParamError::kRangeOutOfOrder:
            return {
                "event.field",
                "every range is [low, high] with low <= high, low > 0, track_reading within "
                "[0, 1], downshift_share within [0, 1); hitch_height_m, boost_bar and rated_rpm "
                "above 0"};
        case ParamError::kGearsOutOfRange:
            return {"event.field.gears", "must be [lowest, highest] within the gearbox"};
        case ParamError::kTireGradesOutOfRange:
            return {"event.field.tire_grades",
                    "must be [lowest, highest] within the rear tire's grades ([[tire.grades]])"};
        case ParamError::kLoadDownshiftsOutOfRange:
            return {"event.field.load_downshift_gears",
                    "must be [fewest, most], fewer than the gearbox's gears"};
        case ParamError::kCountOutOfRange:
            return {"event.pullers", "must be 1 to 32"};
        case ParamError::kReference:
            return {"event.driver", "the reference driver is invalid for the tractor"};
        case ParamError::kGovernorOutOfRange:
            return {"event.field.rated_rpm",
                    "the reference engine cannot take it: above idle, and its unloaded speed "
                    "within the torque curve"};
        case ParamError::kBoostOutOfRange:
            return {"event.field.boost_bar",
                    "the reference engine cannot take it: it must have a boost pressure and "
                    "take a bigger turbo ([engine.turbo.bigger])"};
        case ParamError::kAlternate:
            return {"event.field.alternate_tractor",
                    "alternate_share within [0, 1], and when above 0 the tractor, "
                    "alternate_tire_grades and an alternate_spin_fuel within [0, 1]; the "
                    "field's ranges and the class rules must take the tractor as the reference"};
        case ParamError::kTiers:
            return {"event.field.tiers",
                    "at most 4 tiers, each a count of 1 or more and torque_scale, tire_grades, "
                    "track_reading and boost_bar (where the field sets one) the field takes; "
                    "no more pullers in them than the event has"};
    }
    return {"event.field", "invalid"};
}

field::Range range(detail::Reader& reader, std::string_view path) {
    const std::vector<double> values = reader.numbers(path);
    if (values.size() != 2) {
        reader.fail(path, "must be [low, high]");
        return {};
    }
    return {.low = values[0], .high = values[1]};
}

// A turbo's boost range, in the file in bar.
field::Range boost_range(detail::Reader& reader, std::string_view path) {
    const field::Range bar = range(reader, path);
    return {.low = units::bar_to_pa(bar.low), .high = units::bar_to_pa(bar.high)};
}

// A range of a tire's grades, numbered from 1 (its worst) in the file:
// [lowest, highest], whole numbers.
field::GradeRange grade_range(detail::Reader& reader, std::string_view path) {
    const std::vector<double> values = reader.numbers(path);
    if (values.size() != 2 || !std::ranges::all_of(values, [](double v) {
            return v >= 1.0 && v <= static_cast<double>(tire::kMaxGrades) && v == std::floor(v);
        })) {
        reader.fail(path, "must be [lowest, highest], whole grades from 1 to 12");
        return {};
    }
    return {.lowest = static_cast<int>(values[0]) - 1, .highest = static_cast<int>(values[1]) - 1};
}

// How many guests pull at each event, and the pool's names: optional, an
// event without guests.
std::pair<std::int64_t, std::vector<std::string>> read_game_guests(detail::Reader& reader) {
    const std::int64_t guests =
        reader.has("event.game.guests") ? reader.integer("event.game.guests") : 0;
    std::vector<std::string> names = reader.has("event.game.guest_names")
                                         ? reader.texts("event.game.guest_names")
                                         : std::vector<std::string>{};
    return {guests, std::move(names)};
}

// Optional: a field of two kinds of tractor (field::Variation::alternate):
// its share and grip range read into `variation`; the other tractor's
// path, empty without one.
std::string read_alternate(detail::Reader& reader, field::Variation& variation) {
    if (!reader.has("event.field.alternate_tractor")) {
        return {};
    }
    variation.alternate_share = reader.number("event.field.alternate_share");
    variation.alternate_tire_grades = grade_range(reader, "event.field.alternate_tire_grades");
    if (reader.has("event.field.alternate_spin_fuel")) {
        variation.alternate_spin_fuel = reader.number("event.field.alternate_spin_fuel");
    }
    return reader.text("event.field.alternate_tractor");
}

// The guests' variation: the field's, but for what [event.guests] sets.
field::Variation guests_variation(detail::Reader& reader, const field::Variation& field) {
    field::Variation out = field;
    // Guests come in from elsewhere on the tractor the reference is: one
    // kind, not the field's mix, and not in its tiers.
    out.alternate_share = 0.0;
    out.tier_count = 0;
    for (const auto& [key, target] :
         {std::pair{"event.guests.torque_scale", &field::Variation::torque_scale},
          std::pair{"event.guests.mass_kg", &field::Variation::mass_kg},
          std::pair{"event.guests.track_reading", &field::Variation::track_reading},
          std::pair{"event.guests.hitch_height_m", &field::Variation::hitch_height_m}}) {
        if (reader.has(key)) {
            out.*target = range(reader, key);
        }
    }
    if (reader.has("event.guests.tire_grades")) {
        out.tire_grades = grade_range(reader, "event.guests.tire_grades");
    }
    if (reader.has("event.guests.rated_rpm")) {
        const field::Range rpm = range(reader, "event.guests.rated_rpm");
        out.rated_omega_rad_s = {.low = units::rpm_to_rad_s(rpm.low),
                                 .high = units::rpm_to_rad_s(rpm.high)};
    }
    if (reader.has("event.guests.boost_bar")) {
        out.boost_pressure_pa = boost_range(reader, "event.guests.boost_bar");
    }
    return out;
}

// The guests at each event against their names and the game's pullers.
// The lines past the full-pull line the operator may move it to, into
// `rules` (at most event::kMaxExtendedLines of them); returns how many the
// file gives.
std::size_t read_extended_lines(detail::Reader& reader, event::Rules& rules) {
    const std::vector<double> lines = reader.numbers("event.rules.extended_full_pull_lines_m");
    const std::size_t kept =
        std::min(lines.size(), static_cast<std::size_t>(event::kMaxExtendedLines));
    rules.extended_line_count = static_cast<int>(kept);
    std::copy_n(lines.begin(), kept, rules.extended_lines_m.begin());
    return lines.size();
}

// The rules refused, with `lines_given` extended lines in the file.
std::optional<LoadError> rules_error(std::string_view source, std::size_t lines_given,
                                     const event::Rules& rules) {
    if (lines_given > static_cast<std::size_t>(event::kMaxExtendedLines)) {
        return detail::make_error(source, "event.rules.extended_full_pull_lines_m",
                                  "at most 4 lines");
    }
    if (const auto error = event::validate(rules)) {
        const FieldError field_error = describe(*error);
        return detail::make_error(source, field_error.field, field_error.reason);
    }
    return std::nullopt;
}

std::optional<LoadError> game_guests_error(std::string_view source, std::int64_t guests,
                                           const std::vector<std::string>& names,
                                           const field::Guests& season_guests,
                                           std::int64_t game_pullers) {
    if (!std::ranges::none_of(names, [](const std::string& name) { return name.empty(); })) {
        return detail::make_error(source, "event.game.guest_names", "must not be empty");
    }
    if (guests < 0 || std::cmp_greater(guests, names.size()) ||
        !field::guests_valid(season_guests, static_cast<int>(game_pullers))) {
        return detail::make_error(source, "event.game.guests",
                                  "must be 0 to 8, no more than guest_names, and with the "
                                  "pullers at most 32");
    }
    return std::nullopt;
}

// The guests' pool as a field of the class: refused as a field would be.
std::optional<LoadError> guest_field_error(std::string_view source, const field::Puller& reference,
                                           const field::Guests& guests,
                                           const rules::ClassRules& class_rules) {
    if (guests.pool == 0) {
        return std::nullopt;
    }
    if (const auto error = field::validate(reference, guests.variation, class_rules, guests.pool)) {
        return detail::make_error(source, "event.guests", describe(*error).reason);
    }
    return std::nullopt;
}

template <typename T>
std::optional<T> component(const Result<T>& result, std::optional<LoadError>& error) {
    if (!result) {
        if (!error) {
            error = result.error();
        }
        return std::nullopt;
    }
    return result.value();
}

// The field's optional ranges: without them every puller has the
// reference's drawbar, governor and turbo.
void read_field_options(detail::Reader& reader, field::Variation& variation) {
    if (reader.has("event.field.hitch_height_m")) {
        variation.hitch_height_m = range(reader, "event.field.hitch_height_m");
    }
    if (reader.has("event.field.rated_rpm")) {
        const field::Range rpm = range(reader, "event.field.rated_rpm");
        variation.rated_omega_rad_s = {.low = units::rpm_to_rad_s(rpm.low),
                                       .high = units::rpm_to_rad_s(rpm.high)};
    }
    if (reader.has("event.field.boost_bar")) {
        variation.boost_pressure_pa = boost_range(reader, "event.field.boost_bar");
    }
}

// The pullers in the field's tiers, all counted: the field's last, never
// the player's place.
int pullers_in_tiers(const field::Variation& variation) {
    int in_tiers = 0;
    for (std::size_t t = 0; t < variation.tier_count; ++t) {
        in_tiers += variation.tiers.at(t).count;
    }
    return in_tiers;
}

// The field's tiers ([[event.field.tiers]]: a count each, and any of
// torque_scale, tire_grades, track_reading and, where the field has one,
// boost_bar; the front runners first); none without them. More than the
// field takes are left for field::validate to refuse.
void read_tiers(detail::Reader& reader, field::Variation& variation) {
    for (std::size_t t = 0;; ++t) {
        const std::string tier = "event.field.tiers[" + std::to_string(t) + "]";
        if (!reader.has(tier)) {
            return;
        }
        if (t == field::kMaxTiers) {
            variation.tier_count = field::kMaxTiers + 1;
            return;
        }
        field::Tier& out = variation.tiers.at(t);
        const std::int64_t count = reader.integer(tier + ".count");
        out.count = static_cast<int>(std::clamp<std::int64_t>(count, 0, event::kMaxPullers + 1));
        if (reader.has(tier + ".torque_scale")) {
            out.torque_scale = range(reader, tier + ".torque_scale");
        }
        if (reader.has(tier + ".tire_grades")) {
            out.tire_grades = grade_range(reader, tier + ".tire_grades");
        }
        if (reader.has(tier + ".track_reading")) {
            out.track_reading = range(reader, tier + ".track_reading");
        }
        if (reader.has(tier + ".boost_bar")) {
            out.boost_pressure_pa = boost_range(reader, tier + ".boost_bar");
        }
        variation.tier_count = t + 1;
    }
}

Result<EventDefinition> read_event(const toml::table& root, std::string_view source,
                                   std::string_view base, const ReadFile& read) {
    detail::Reader reader{root, source};
    const std::string class_path = reader.text("event.class");
    const std::string tractor_path = reader.text("event.tractor");
    const std::string sled_path = reader.text("event.sled");
    const std::string track_path = reader.text("event.track");
    const std::int64_t pullers = reader.integer("event.pullers");
    const std::int64_t seed = reader.integer("event.seed");
    const std::int64_t gear = reader.integer("event.driver.gear");
    const std::vector<double> gears = reader.numbers("event.field.gears");
    const std::int64_t game_pullers = reader.integer("event.game.pullers");
    std::vector<std::string> rival_names = reader.texts("event.game.rival_names");
    auto [guests, guest_names] = read_game_guests(reader);
    event::Rules rules{
        .full_pull_m = reader.number("event.rules.full_pull_m"),
        .max_distance_m = reader.number("event.rules.max_distance_m"),
        .pull_off_full_pull_m = reader.number("event.rules.pull_off_full_pull_m"),
        .pull_off_places = static_cast<int>(reader.integer("event.rules.pull_off_places")),
        .qualifying_below_line_m = reader.number("event.rules.qualifying_below_line_m"),
        .decide_after_pulls = static_cast<int>(reader.integer("event.rules.decide_after_pulls")),
        .repull_after_pulls = static_cast<int>(reader.integer("event.rules.repull_after_pulls")),
        .sled_target_m = reader.number("event.rules.sled_target_m"),
        .step_m = reader.number("event.rules.step_m"),
        .max_steps_per_change =
            static_cast<int>(reader.integer("event.rules.max_steps_per_change")),
        .first_pull_off_max_steps =
            static_cast<int>(reader.integer("event.rules.first_pull_off_max_steps")),
        .trouble_share = reader.optional_number("event.rules.trouble_share"),
    };
    const std::size_t extended_lines = read_extended_lines(reader, rules);
    const driver::Plan driver{
        .gear = static_cast<int>(gear),
        .select_gear_s = reader.number("event.driver.select_gear_s"),
        .launch_s = reader.number("event.driver.launch_s"),
        .clutch_slip_in_s = reader.number("event.driver.clutch_slip_in_s"),
        .downshift_share = reader.number("event.driver.downshift_share"),
        // Optional: a driver who holds the launch while the revs are low.
        .launch_hold_share = reader.optional_number("event.driver.launch_hold_share").value_or(0.0),
        .launch_hold_max_s = reader.optional_number("event.driver.launch_hold_max_s").value_or(0.0),
        // Optional: a driver who works the held clutch smoothly.
        .launch_feather_share =
            reader.optional_number("event.driver.launch_feather_share").value_or(0.0),
        // Optional: a driver who plays the throttle against wheelspin.
        .spin_ease_slip = reader.optional_number("event.driver.spin_ease_slip").value_or(0.0),
        .spin_fuel = reader.optional_number("event.driver.spin_fuel").value_or(driver::kSpinFuel),
    };
    field::Variation variation{
        .torque_scale = range(reader, "event.field.torque_scale"),
        .mass_kg = range(reader, "event.field.mass_kg"),
        .tire_grades = grade_range(reader, "event.field.tire_grades"),
        .lowest_gear = 0,
        .highest_gear = 0,
        .clutch_slip_in_s = range(reader, "event.field.clutch_slip_in_s"),
        .track_reading = range(reader, "event.field.track_reading"),
        .downshift_share = range(reader, "event.field.downshift_share"),
        .hitch_height_m = {},
        .fewest_load_downshift_gears = -1,
        .most_load_downshift_gears = -1,
        .rated_omega_rad_s = {},
        .boost_pressure_pa = {},
        .alternate_share = 0.0,
        .alternate = std::nullopt,
        .alternate_tire_grades = {},
        .alternate_spin_fuel = std::nullopt,
        .tiers = {},
        .tier_count = 0,
    };
    const std::string alternate_path = read_alternate(reader, variation);
    const field::PullToPull pull_to_pull{
        .grip_share = reader.number("event.field.pull_to_pull_grip_share"),
        .clutch_slip_in_s = reader.number("event.field.pull_to_pull_clutch_slip_in_s"),
        // Optional: without it the sled's pan drags the same on every pull.
        .pan_drag_share =
            reader.optional_number("event.field.pull_to_pull_pan_drag_share").value_or(0.0),
    };
    if (const std::optional<LoadError>& error = reader.error()) {
        return *error;
    }
    if (gears.size() != 2) {
        return detail::make_error(source, "event.field.gears", "must be [lowest, highest]");
    }
    variation.lowest_gear = static_cast<int>(gears[0]);
    variation.highest_gear = static_cast<int>(gears[1]);
    read_field_options(reader, variation);
    read_tiers(reader, variation);
    if (reader.has("event.field.load_downshift_gears")) {
        const std::vector<double> counts = reader.numbers("event.field.load_downshift_gears");
        const bool whole = std::ranges::all_of(counts, [](double c) {
            return c >= 0.0 && c == std::floor(c) && c <= static_cast<double>(driveline::kMaxGears);
        });
        if (counts.size() != 2 || !whole) {
            return detail::make_error(source, "event.field.load_downshift_gears",
                                      "must be [fewest, most], whole numbers from 0");
        }
        variation.fewest_load_downshift_gears = static_cast<int>(counts[0]);
        variation.most_load_downshift_gears = static_cast<int>(counts[1]);
    }
    const field::Variation guest_variation = guests_variation(reader, variation);
    if (const std::optional<LoadError>& late = reader.error()) {
        return *late;
    }
    if (!pull_to_pull_valid(pull_to_pull)) {
        return detail::make_error(source, "event.field",
                                  "pull_to_pull values must be >= 0, the shares < 1");
    }
    if (seed < 0) {
        return detail::make_error(source, "event.seed", "must not be negative");
    }
    if (pullers < 1 || pullers > event::kMaxPullers) {
        return detail::make_error(source, "event.pullers", "must be 1 to 32");
    }
    if (game_pullers < 2 || game_pullers > event::kMaxPullers) {
        return detail::make_error(source, "event.game.pullers", "must be 2 to 32");
    }
    const bool named =
        std::ranges::none_of(rival_names, [](const std::string& name) { return name.empty(); });
    if (std::cmp_not_equal(rival_names.size(), game_pullers - 1) || !named) {
        return detail::make_error(source, "event.game.rival_names",
                                  "one name, not empty, for every puller but the player");
    }
    const field::Guests season_guests{.variation = guest_variation,
                                      .pool = static_cast<int>(guest_names.size()),
                                      .per_event = static_cast<int>(guests)};
    if (std::optional<LoadError> error =
            game_guests_error(source, guests, guest_names, season_guests, game_pullers)) {
        return *error;
    }

    std::optional<LoadError> error;
    const auto class_rules = component(load_class_rules(resolve(base, class_path), read), error);
    const auto tractor = component(load_tractor(resolve(base, tractor_path), read), error);
    if (!alternate_path.empty()) {
        variation.alternate = component(load_tractor(resolve(base, alternate_path), read), error);
    }
    const auto sled = component(load_sled(resolve(base, sled_path), read), error);
    const auto track = component(load_track(resolve(base, track_path), read), error);
    if (error) {
        return *error;
    }
    if (!class_rules || !tractor || !sled || !track) {
        return detail::make_error(source, "event", "invalid component");
    }
    if (std::optional<LoadError> refused = rules_error(source, extended_lines, rules)) {
        return *refused;
    }
    const field::Puller reference{.tractor = *tractor, .driver = driver};
    const int count = static_cast<int>(pullers);
    if (const auto field_error = field::validate(reference, variation, *class_rules, count)) {
        const FieldError described = describe(*field_error);
        return detail::make_error(source, described.field, described.reason);
    }
    if (pullers_in_tiers(variation) > game_pullers - 1) {
        return detail::make_error(source, "event.field.tiers",
                                  "more pullers in the tiers than the game has rivals");
    }
    if (std::optional<LoadError> guest_error =
            guest_field_error(source, reference, season_guests, *class_rules)) {
        return *guest_error;
    }
    return EventDefinition{.class_rules = *class_rules,
                           .rules = rules,
                           .reference = reference,
                           .variation = variation,
                           .pull_to_pull = pull_to_pull,
                           .pullers = count,
                           .seed = static_cast<std::uint64_t>(seed),
                           .sled = *sled,
                           .track = *track,
                           .game = {.pullers = static_cast<int>(game_pullers),
                                    .rival_names = std::move(rival_names),
                                    .guests = static_cast<int>(guests),
                                    .guest_names = std::move(guest_names),
                                    .guest_variation = guest_variation}};
}

}  // namespace

Result<EventDefinition> parse_event(std::string_view toml_text, std::string_view source_name,
                                    std::string_view base_directory, const ReadFile& read) {
    return detail::parse_then(toml_text, source_name, read_event, base_directory, read);
}

Result<EventDefinition> parse_event(std::string_view toml_text, std::string_view source_name,
                                    const std::filesystem::path& base_directory) {
    return parse_event(toml_text, source_name, base_directory.generic_string(), read_from_disk);
}

Result<EventDefinition> load_event(std::string_view path, const ReadFile& read) {
    const std::string name{path};
    const std::optional<std::string> text = read(name);
    if (!text) {
        return LoadError{name + ": cannot open file"};
    }
    return parse_event(*text, name, directory_of(name), read);
}

Result<EventDefinition> load_event(const std::filesystem::path& path) {
    return load_event(path.generic_string(), read_from_disk);
}

}  // namespace tp::data
