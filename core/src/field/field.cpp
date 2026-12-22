#include "tp/core/field/field.hpp"

#include "tp/core/math/curve.hpp"
#include "tp/core/math/random.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/time/fixed_step_clock.hpp"
#include "tp/core/vehicle/tuning.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace tp::field {

namespace {

bool range_valid(const Range& range) noexcept {
    return std::isfinite(range.low) && std::isfinite(range.high) && range.low <= range.high;
}

// The tractor with its engine's torque scaled by `scale`, or by the largest
// scale the class's PTO power limit allows if that is less. PTO power is net
// of the engine's friction, so it does not scale in proportion: the limit is
// found by bisection.
std::optional<vehicle::Params> with_torque_scale(const vehicle::Params& tractor, double scale,
                                                 const rules::ClassRules& class_rules) noexcept {
    const std::optional<double> limit_w = class_rules.max_pto_power_w;
    const auto power_w = [&](double s) {
        vehicle::Params t = tractor;
        const auto engine = engine::with_torque_scale(tractor.engine, s);
        if (!engine) {
            return limit_w.value_or(0.0) * 2.0;
        }
        t.engine = *engine;
        return rules::pto_power_w(t);
    };
    double allowed = scale;
    if (limit_w && power_w(scale) > *limit_w) {
        constexpr int kBisections = 60;
        double low = 0.0;
        double high = scale;
        for (int i = 0; i < kBisections; ++i) {
            const double mid = 0.5 * (low + high);
            (power_w(mid) <= *limit_w ? low : high) = mid;
        }
        allowed = low;
    }
    const auto engine = engine::with_torque_scale(tractor.engine, allowed);
    if (!engine) {
        return std::nullopt;
    }
    vehicle::Params out = tractor;
    out.engine = *engine;
    return out;
}

// `engine` with its governor at `rated_omega_rad_s`, the cut-off's stop at
// most the class's unloaded engine speed (engine::with_rated_speed); nothing
// if the engine cannot take it (not above idle, not below the stop, or a
// cut-off past the torque curve).
std::optional<engine::Params> with_governor(const engine::Params& engine, double rated_omega_rad_s,
                                            const rules::ClassRules& class_rules) noexcept {
    engine::Params stopped = engine;
    const double stop_rad_s =
        engine.max_high_idle_omega_rad_s > 0.0
            ? std::min(engine.max_high_idle_omega_rad_s, class_rules.max_engine_speed_rad_s)
            : class_rules.max_engine_speed_rad_s;
    // An engine whose own high idle is past the class's limit is for the
    // class check to refuse, not for its stop.
    stopped.max_high_idle_omega_rad_s = std::max(stop_rad_s, engine.high_idle_omega_rad_s);
    return engine::with_rated_speed(stopped, rated_omega_rad_s);
}

// One grade of `grades`, each as often; -1 when the range is not set. The
// number is drawn whether or not, so the draws after it do not move.
// Taken from a uniform number in [0, 1), the grade follows it: a puller
// drawn a good grip keeps a good grade.
int draw_grade(const GradeRange& grades, math::SplitMix64& random) noexcept {
    const double share = random.uniform();
    if (grades.lowest < 0) {
        return -1;
    }
    const int choices = grades.highest - grades.lowest + 1;
    return std::min(grades.highest,
                    grades.lowest + static_cast<int>(share * static_cast<double>(choices)));
}

// Whether `grades` is unset, or in order within `tire`'s grades.
bool grades_fit(const GradeRange& grades, const tire::Params& tire) noexcept {
    if (grades.lowest == -1 && grades.highest == -1) {
        return true;
    }
    return grades.lowest >= 0 && grades.lowest <= grades.highest &&
           static_cast<std::size_t>(grades.highest) < tire.grades.count;
}

// The reference with one draw of every varied value, within the class.
std::optional<Puller> draw(const Puller& reference, const Variation& variation,
                           const rules::ClassRules& class_rules,
                           math::SplitMix64& random) noexcept {
    // Draw every value first, so that a clamp never changes the sequence.
    const bool two_kinds = variation.alternate_share > 0.0 && variation.alternate.has_value();
    const bool alternated = two_kinds && random.uniform() < variation.alternate_share;
    const vehicle::Params& base = alternated ? *variation.alternate : reference.tractor;
    const double torque_scale =
        random.uniform(variation.torque_scale.low, variation.torque_scale.high);
    const double mass_kg = random.uniform(variation.mass_kg.low, variation.mass_kg.high);
    const int main_grade = draw_grade(variation.tire_grades, random);
    const int alternate_grade =
        two_kinds ? draw_grade(variation.alternate_tire_grades, random) : -1;
    const int grade = alternated ? alternate_grade : main_grade;
    const double slip_in_s =
        random.uniform(variation.clutch_slip_in_s.low, variation.clutch_slip_in_s.high);
    const double track_reading =
        random.uniform(variation.track_reading.low, variation.track_reading.high);
    const double downshift_share =
        random.uniform(variation.downshift_share.low, variation.downshift_share.high);
    const double hitch_height_m =
        random.uniform(variation.hitch_height_m.low, variation.hitch_height_m.high);
    const int load_downshift_choices =
        variation.most_load_downshift_gears - variation.fewest_load_downshift_gears + 1;
    const int load_downshift_gears =
        variation.fewest_load_downshift_gears +
        static_cast<int>(random.below(static_cast<std::uint64_t>(load_downshift_choices)));
    const double rated_omega_rad_s =
        random.uniform(variation.rated_omega_rad_s.low, variation.rated_omega_rad_s.high);
    const bool boosted = variation.boost_pressure_pa.high > 0.0;
    const double boost_pressure_pa =
        boosted ? random.uniform(variation.boost_pressure_pa.low, variation.boost_pressure_pa.high)
                : 0.0;

    // The governor within the class's engine speed, then an engine within
    // its PTO power at that speed, and a tractor within its weight. The
    // pitch and yaw inertias go with the mass; the balance stays.
    vehicle::Params governed = base;
    if (variation.rated_omega_rad_s.high > 0.0) {
        const auto engine = with_governor(base.engine, rated_omega_rad_s, class_rules);
        if (!engine) {
            return std::nullopt;
        }
        governed.engine = *engine;
    }
    if (boosted) {
        const auto engine = engine::with_boost_pressure(governed.engine, boost_pressure_pa);
        if (!engine) {
            return std::nullopt;
        }
        governed.engine = *engine;
    }
    const auto tractor = with_torque_scale(governed, torque_scale, class_rules);
    if (!tractor) {
        return std::nullopt;
    }
    Puller puller = reference;
    puller.tractor = *tractor;
    const double mass = std::min(mass_kg, class_rules.max_mass_kg);
    puller.tractor.chassis.pitch_inertia_kg_m2 *= mass / base.chassis.mass_kg;
    puller.tractor.chassis.yaw_inertia_kg_m2 *= mass / base.chassis.mass_kg;
    puller.tractor.chassis.mass_kg = mass;
    if (grade >= 0) {
        const std::optional<tire::Params> graded =
            tire::with_grade(puller.tractor.rear_tire, static_cast<std::size_t>(grade));
        if (!graded) {
            return std::nullopt;
        }
        puller.tractor.rear_tire = *graded;
    }
    puller.driver.clutch_slip_in_s = slip_in_s;
    puller.track_reading = track_reading;
    puller.alternate = alternated;
    if (alternated && variation.alternate_spin_fuel) {
        puller.driver.spin_fuel = *variation.alternate_spin_fuel;
    }
    puller.driver.downshift_share = downshift_share;
    if (variation.hitch_height_m.high > 0.0) {
        puller.tractor.chassis.hitch_height_m =
            std::min(hitch_height_m, class_rules.max_hitch_height_m);
        // A rival's drawbar lower than the tractor's lowest hole is its
        // only hole.
        puller.tractor.chassis.hitch_min_height_m = std::min(
            puller.tractor.chassis.hitch_min_height_m, puller.tractor.chassis.hitch_height_m);
    }
    if (variation.most_load_downshift_gears >= 0) {
        puller.tractor.driveline.load_downshift_gears = load_downshift_gears;
    }
    if (vehicle::validate(puller.tractor) || !rules::check(class_rules, puller.tractor).ok()) {
        return std::nullopt;
    }
    return puller;
}

template <std::size_t... I>
std::array<Puller, sizeof...(I)> copies(const Puller& puller,
                                        std::index_sequence<I...> /*indices*/) noexcept {
    return {((void)I, puller)...};
}

}  // namespace

namespace {

// validate() for one kind of tractor: the field's ranges against the
// reference and the class rules.
std::optional<ParamError> validate_kind(const Puller& reference, const Variation& variation,
                                        const rules::ClassRules& class_rules, int count) noexcept {
    const std::array ranges = {variation.torque_scale,      variation.mass_kg,
                               variation.clutch_slip_in_s,  variation.track_reading,
                               variation.downshift_share,   variation.hitch_height_m,
                               variation.rated_omega_rad_s, variation.boost_pressure_pa};
    if (!std::ranges::all_of(
            ranges, [](const Range& r) { return std::isfinite(r.low) && std::isfinite(r.high); })) {
        return ParamError::kNotFinite;
    }
    if (!std::ranges::all_of(ranges, range_valid) || variation.torque_scale.low <= 0.0 ||
        variation.mass_kg.low <= 0.0 || variation.clutch_slip_in_s.low < 0.0 ||
        variation.track_reading.low < 0.0 || variation.track_reading.high > 1.0 ||
        variation.downshift_share.low < 0.0 || variation.downshift_share.high >= 1.0 ||
        variation.hitch_height_m.low < 0.0 ||
        (variation.hitch_height_m.high > 0.0 && variation.hitch_height_m.low <= 0.0) ||
        variation.rated_omega_rad_s.low < 0.0 ||
        (variation.rated_omega_rad_s.high > 0.0 && variation.rated_omega_rad_s.low <= 0.0) ||
        variation.boost_pressure_pa.low < 0.0 ||
        (variation.boost_pressure_pa.high > 0.0 && variation.boost_pressure_pa.low <= 0.0)) {
        return ParamError::kRangeOutOfOrder;
    }
    const auto gear_count = static_cast<int>(reference.tractor.driveline.gear_count);
    if (variation.lowest_gear < 1 || variation.lowest_gear > variation.highest_gear ||
        variation.highest_gear > gear_count) {
        return ParamError::kGearsOutOfRange;
    }
    if (!grades_fit(variation.tire_grades, reference.tractor.rear_tire)) {
        return ParamError::kTireGradesOutOfRange;
    }
    const int fewest = variation.fewest_load_downshift_gears;
    const int most = variation.most_load_downshift_gears;
    if (fewest > most || (fewest < 0) != (most < 0) || most >= gear_count) {
        return ParamError::kLoadDownshiftsOutOfRange;
    }
    if (count < 1 || count > event::kMaxPullers) {
        return ParamError::kCountOutOfRange;
    }
    if (vehicle::validate(reference.tractor) || rules::validate(class_rules) ||
        driver::validate(reference.driver, gear_count)) {
        return ParamError::kReference;
    }
    // The engine takes every governor drawn: the range's ends are enough,
    // since an engine valid at both is valid between.
    const Range& rated = variation.rated_omega_rad_s;
    if (rated.high > 0.0 && (!with_governor(reference.tractor.engine, rated.low, class_rules) ||
                             !with_governor(reference.tractor.engine, rated.high, class_rules))) {
        return ParamError::kGovernorOutOfRange;
    }
    const Range& boost = variation.boost_pressure_pa;
    if (boost.high > 0.0 && (!engine::with_boost_pressure(reference.tractor.engine, boost.low) ||
                             !engine::with_boost_pressure(reference.tractor.engine, boost.high))) {
        return ParamError::kBoostOutOfRange;
    }
    return std::nullopt;
}

// A field's second tractor (Variation::alternate): its share a fraction,
// and when set, a tractor with its grip range and spin fuel that the
// field's ranges and the class rules take, as the reference.
std::optional<ParamError> alternate_error(const Puller& reference, const Variation& variation,
                                          const rules::ClassRules& class_rules,
                                          int count) noexcept {
    if (!std::isfinite(variation.alternate_share) || variation.alternate_share < 0.0 ||
        variation.alternate_share > 1.0) {
        return ParamError::kAlternate;
    }
    // A spin fuel is checked whenever set, a share or not: a typo is
    // caught.
    const std::optional<double> spin_fuel = variation.alternate_spin_fuel;
    if (spin_fuel && (!std::isfinite(*spin_fuel) || *spin_fuel < 0.0 || *spin_fuel > 1.0)) {
        return ParamError::kAlternate;
    }
    if (variation.alternate_share == 0.0) {
        return std::nullopt;
    }
    if (!variation.alternate || variation.alternate_tire_grades.lowest < 0) {
        return ParamError::kAlternate;
    }
    // The other tractor as the reference: one kind, the same ranges.
    Puller other = reference;
    other.tractor = *variation.alternate;
    Variation one_kind = variation;
    one_kind.alternate_share = 0.0;
    one_kind.tire_grades = variation.alternate_tire_grades;
    return validate_kind(other, one_kind, class_rules, count).has_value()
               ? std::optional<ParamError>{ParamError::kAlternate}
               : std::nullopt;
}

}  // namespace

namespace {

// `variation` as tier `tier` draws: the tier's ranges where it sets them.
Variation with_tier(const Variation& variation, const Tier& tier) noexcept {
    Variation out = variation;
    out.tier_count = 0;
    if (tier.torque_scale) {
        out.torque_scale = *tier.torque_scale;
    }
    if (tier.tire_grades) {
        out.tire_grades = *tier.tire_grades;
        out.alternate_tire_grades = *tier.tire_grades;
    }
    if (tier.track_reading) {
        out.track_reading = *tier.track_reading;
    }
    if (tier.boost_pressure_pa) {
        out.boost_pressure_pa = *tier.boost_pressure_pa;
    }
    return out;
}

// The tiers (Variation::tiers): each with a puller or more and ranges the
// field's checks take, no more pullers in them than the field.
std::optional<ParamError> tiers_error(const Puller& reference, const Variation& variation,
                                      const rules::ClassRules& class_rules, int count) noexcept {
    if (variation.tier_count > kMaxTiers) {
        return ParamError::kTiers;
    }
    int in_tiers = 0;
    for (std::size_t t = 0; t < variation.tier_count; ++t) {
        const Tier& tier = variation.tiers.at(t);
        if (tier.count < 1 || tier.count > event::kMaxPullers) {
            return ParamError::kTiers;
        }
        // The boost is drawn only where the ranges set one: a tier alone
        // setting it would shift the next pullers' draws, and one set to
        // nothing would too.
        if (tier.boost_pressure_pa &&
            (variation.boost_pressure_pa.high <= 0.0 || tier.boost_pressure_pa->high <= 0.0)) {
            return ParamError::kTiers;
        }
        const Variation tiered = with_tier(variation, tier);
        if (validate_kind(reference, tiered, class_rules, count) ||
            alternate_error(reference, tiered, class_rules, count)) {
            return ParamError::kTiers;
        }
        in_tiers += tier.count;
    }
    return in_tiers > count ? std::optional<ParamError>{ParamError::kTiers} : std::nullopt;
}

// The tier puller `index` of a field of `count` draws from, counted from
// the field's last puller; none: the field's.
const Tier* tier_of(const Variation& variation, int index, int count) noexcept {
    int from_last = count - 1 - index;
    for (std::size_t t = 0; t < variation.tier_count; ++t) {
        const Tier& tier = variation.tiers.at(t);
        if (from_last < tier.count) {
            return &tier;
        }
        from_last -= tier.count;
    }
    return nullptr;
}

}  // namespace

std::optional<ParamError> validate(const Puller& reference, const Variation& variation,
                                   const rules::ClassRules& class_rules, int count) noexcept {
    if (const auto error = validate_kind(reference, variation, class_rules, count)) {
        return error;
    }
    if (const auto error = alternate_error(reference, variation, class_rules, count)) {
        return error;
    }
    return tiers_error(reference, variation, class_rules, count);
}

std::optional<Field> generate(const Puller& reference, const Variation& variation,
                              const rules::ClassRules& class_rules, int count,
                              std::uint64_t seed) noexcept {
    if (validate(reference, variation, class_rules, count)) {
        return std::nullopt;
    }
    Field field{.pullers = copies(reference, std::make_index_sequence<event::kMaxPullers>{}),
                .count = 0};
    math::SplitMix64 random{seed};
    for (int i = 0; i < count; ++i) {
        const Tier* tier = tier_of(variation, i, count);
        const std::optional<Puller> puller =
            tier != nullptr ? draw(reference, with_tier(variation, *tier), class_rules, random)
                            : draw(reference, variation, class_rules, random);
        if (!puller) {
            return std::nullopt;
        }
        field.pullers[static_cast<std::size_t>(i)] = *puller;
    }
    field.count = count;
    return field;
}

}  // namespace tp::field

namespace tp::field {

namespace {

constexpr double kStep_s =
    static_cast<double>(kSimulationStepNs) / static_cast<double>(kNanosecondsPerSecond);

// A scripted pull: the driver's inputs, a step at a time, until the run
// ends; `on_step` sees each step (the state after it, the model, the
// step's output and input). run_pull and logged_pull share it, so a logged
// pull is the same pull.
template <typename OnStep>
std::optional<run::Result> scripted_pull(const Puller& puller, const sled::Params& sled,
                                         const track::Params& track, const run::Rules& rules,
                                         std::optional<run::Breakdown> breakdown,
                                         OnStep on_step) noexcept {
    const auto model = pull::Model::create({.tractor = puller.tractor,
                                            .sled = sled,
                                            .track = track,
                                            .start_y_m = puller.driver.start_y_m});
    if (!model || run::validate(rules)) {
        return std::nullopt;
    }
    run::State state = run::start(*model, breakdown);
    driver::State driver;
    while (!state.result) {
        const double t_s = static_cast<double>(state.steps) * kStep_s;
        const vehicle::Input input = driver::input(puller.driver, driver, t_s, state.pull.tractor,
                                                   model->tractor().params());
        const pull::Output output = run::step(state, *model, rules, input, kStep_s);
        on_step(state, *model, output, input);
    }
    return state.result;
}

}  // namespace

std::optional<run::Result> run_pull(const Puller& puller, const sled::Params& sled,
                                    const track::Params& track, const run::Rules& rules,
                                    std::optional<run::Breakdown> breakdown) noexcept {
    return scripted_pull(puller, sled, track, rules, breakdown,
                         [](const run::State&, const pull::Model&, const pull::Output&,
                            const vehicle::Input&) noexcept {});
}

std::optional<run::Result> logged_pull(const Puller& puller, const sled::Params& sled,
                                       const track::Params& track, const run::Rules& rules,
                                       session::PullLog& log) noexcept {
    const auto every = static_cast<std::uint64_t>(std::llround(session::kLogInterval_s / kStep_s));
    log.clear();
    return scripted_pull(
        puller, sled, track, rules, std::nullopt,
        [&](const run::State& state, const pull::Model& model, const pull::Output& output,
            const vehicle::Input& input) noexcept {
            const double logged_s = static_cast<double>(state.steps) * kStep_s;
            if (state.result) {
                log.record_end(session::sample_of(state, model, output, input, logged_s));
            } else if (state.steps % every == 0) {
                (void)log.record(session::sample_of(state, model, output, input, logged_s));
            }
        });
}

}  // namespace tp::field

namespace tp::field {

std::optional<int> best_gear(const Puller& puller, const sled::Params& sled,
                             const track::Params& track, int lowest, int highest,
                             const run::Rules& rules) noexcept {
    const std::optional<GearTrial> trial =
        best_gear_trial(puller, sled, track, lowest, highest, rules);
    return trial ? std::optional<int>{trial->gear} : std::nullopt;
}

std::optional<GearTrial> best_gear_trial(const Puller& puller, const sled::Params& sled,
                                         const track::Params& track, int lowest, int highest,
                                         const run::Rules& rules) noexcept {
    std::optional<GearTrial> best;
    GearTrial lowest_trial{.gear = lowest};
    double best_m = -1.0;
    for (int gear = lowest; gear <= highest; ++gear) {
        for (const double throttle : kTrialThrottles) {
            Puller trying = puller;
            trying.driver.gear = gear;
            trying.driver.throttle = throttle;
            const std::optional<run::Result> result = run_pull(trying, sled, track, rules);
            if (!result) {
                return std::nullopt;
            }
            if (gear == lowest && throttle == kTrialThrottles.back()) {
                lowest_trial.distance_m = result->distance_m;
            }
            // On a tie the higher gear and the fuller throttle: it gets
            // there quicker.
            if (result->distance_m >= best_m) {
                best_m = result->distance_m;
                best = GearTrial{.gear = gear, .distance_m = best_m, .throttle = throttle};
            }
        }
    }
    if (best) {
        best = gear_for_the_day(*best, lowest_trial);
    }
    return best;
}

GearTrial gear_for_the_day(const GearTrial& best, const GearTrial& lowest) noexcept {
    return best.distance_m < kGetsTheSledGoing_m ? lowest : best;
}

int guess_gear(const Puller& puller, int best, int lowest, int highest,
               math::SplitMix64& random) noexcept {
    const bool reads_it = random.uniform() < puller.track_reading;
    const bool higher = random.uniform() < 0.5;
    if (reads_it || lowest == highest) {
        return best;
    }
    if (best == lowest) {
        return best + 1;
    }
    if (best == highest) {
        return best - 1;
    }
    return higher ? best + 1 : best - 1;
}

bool gears_again(event::PullKind kind, const sled::Params& geared_for,
                 const sled::Params& now) noexcept {
    return kind == event::PullKind::kPullOff &&
           (geared_for.box_mass_kg != now.box_mass_kg ||
            geared_for.knives.count != now.knives.count ||
            geared_for.knives.depth_m != now.knives.depth_m ||
            geared_for.pushdown_start_m != now.pushdown_start_m);
}

bool sets_weights(const Puller& puller) noexcept {
    return puller.tractor.chassis.ballast.mass_kg > 0.0;
}

Puller with_weights(const Puller& puller, std::size_t index) noexcept {
    Puller out = puller;
    vehicle::Tuning tuning = vehicle::as_built(puller.tractor);
    tuning.ballast_position = kWeightPositions.at(std::min(index, kWeightPositions.size() - 1));
    out.tractor = vehicle::tuned(puller.tractor, tuning);
    return out;
}

std::size_t best_weights(const std::array<double, kWeightPositions.size()>& reached_m,
                         double as_built) noexcept {
    std::size_t best = 0;
    for (std::size_t i = 1; i < reached_m.size(); ++i) {
        // Exactly equal: full pulls stop at the line, to the bit.
        const bool further = reached_m.at(i) > reached_m.at(best);
        const bool nearer = reached_m.at(i) == reached_m.at(best) &&
                            std::abs(kWeightPositions.at(i) - as_built) <
                                std::abs(kWeightPositions.at(best) - as_built);
        if (further || nearer) {
            best = i;
        }
    }
    return best;
}

std::size_t guess_step(const Puller& puller, std::size_t best, std::size_t count,
                       math::SplitMix64& random) noexcept {
    // Two draws whatever the outcome, as guess_gear: the stream stays in step.
    const bool reads_it = random.uniform() < puller.track_reading;
    const bool further = random.uniform() < 0.5;
    if (reads_it || count < 2) {
        return best;
    }
    if (best == 0) {
        return 1;
    }
    if (best + 1 >= count) {
        return best - 1;
    }
    return further ? best + 1 : best - 1;
}

std::size_t guess_weights(const Puller& puller, std::size_t best,
                          math::SplitMix64& random) noexcept {
    return guess_step(puller, best, kWeightPositions.size(), random);
}

std::optional<Puller> weights_for_the_day(const Puller& puller, const sled::Params& sled,
                                          const track::Params& track, const run::Rules& rules,
                                          math::SplitMix64& random) noexcept {
    if (!sets_weights(puller)) {
        return puller;
    }
    std::array<double, kWeightPositions.size()> reached_m{};
    for (std::size_t i = 0; i < kWeightPositions.size(); ++i) {
        const std::optional<run::Result> result =
            run_pull(with_weights(puller, i), sled::heavier(sled, kWeightsSteps), track, rules);
        if (!result) {
            return std::nullopt;
        }
        reached_m.at(i) = result->distance_m;
    }
    const double as_built = vehicle::as_built(puller.tractor).ballast_position;
    return with_weights(puller, guess_weights(puller, best_weights(reached_m, as_built), random));
}

std::size_t step_count(EngineSetting setting) noexcept {
    switch (setting) {
        case EngineSetting::kFuelCurve:
            return vehicle::kFuelCurveSteps.size();
        case EngineSetting::kWater:
            return vehicle::kWaterSteps.size();
        case EngineSetting::kMixture:
            return vehicle::kMixtureSteps.size();
    }
    return 0;
}

bool sets_engine(const Puller& puller, EngineSetting setting) noexcept {
    const engine::Params& engine = puller.tractor.engine;
    switch (setting) {
        case EngineSetting::kFuelCurve:
            return engine.settings.fuel_curve_tilt > 0.0;
        case EngineSetting::kWater:
            return engine.settings.water_max_kg_s > 0.0 && engine.charge_air.has_value();
        case EngineSetting::kMixture:
            return engine.settings.leanest_fuel_per_air > 0.0;
    }
    return false;
}

namespace {

// A setting's step `step`, and the engine as it comes, in one measure: the
// fuel curve's tilt, the water's flow [kg/s], the mixture's share of its
// range.
double step_value(const vehicle::Params& tractor, EngineSetting setting,
                  std::size_t step) noexcept {
    const std::size_t at = std::min(step, step_count(setting) - 1);
    switch (setting) {
        case EngineSetting::kFuelCurve:
            return vehicle::kFuelCurveSteps.at(at);
        case EngineSetting::kWater:
            return vehicle::water_flow_kg_s(tractor.engine, vehicle::kWaterSteps.at(at));
        case EngineSetting::kMixture:
            return vehicle::kMixtureSteps.at(at);
    }
    return 0.0;
}

double as_it_comes(const vehicle::Params& tractor, EngineSetting setting) noexcept {
    if (setting == EngineSetting::kWater && tractor.engine.charge_air) {
        return tractor.engine.charge_air->water_kg_s;
    }
    return 0.0;
}

}  // namespace

vehicle::Tuning with_engine_step(const vehicle::Params& tractor, vehicle::Tuning tuning,
                                 EngineSetting setting, std::size_t step) noexcept {
    switch (setting) {
        case EngineSetting::kFuelCurve:
            tuning.fuel_curve = step_value(tractor, setting, step);
            break;
        case EngineSetting::kWater:
            tuning.water = vehicle::kWaterSteps.at(std::min(step, step_count(setting) - 1));
            break;
        case EngineSetting::kMixture:
            tuning.mixture = step_value(tractor, setting, step);
            break;
    }
    return tuning;
}

std::size_t best_engine_step(const std::array<double, kMaxEngineSteps>& reached_m,
                             const vehicle::Params& tractor, EngineSetting setting) noexcept {
    const double own = as_it_comes(tractor, setting);
    std::size_t best = 0;
    for (std::size_t i = 1; i < step_count(setting); ++i) {
        // Exactly equal: full pulls stop at the line, to the bit.
        const bool further = reached_m.at(i) > reached_m.at(best);
        const bool nearer = reached_m.at(i) == reached_m.at(best) &&
                            std::abs(step_value(tractor, setting, i) - own) <
                                std::abs(step_value(tractor, setting, best) - own);
        if (further || nearer) {
            best = i;
        }
    }
    return best;
}

namespace {

// `puller` with each engine setting it has set in kEngineSettings's order,
// a trial pull per step on `trial_sled`, the step `pick(best, count)` of
// the best; nothing if a trial is refused.
template <typename Pick>
std::optional<Puller> engine_set(const Puller& puller, const sled::Params& trial_sled,
                                 const track::Params& track, const run::Rules& rules,
                                 Pick pick) noexcept {
    if (std::ranges::none_of(kEngineSettings,
                             [&](EngineSetting s) { return sets_engine(puller, s); })) {
        return puller;
    }
    // Each trial tunes the engine as it comes: the settings never compound.
    vehicle::Tuning tuning = vehicle::as_built(puller.tractor);
    for (const EngineSetting setting : kEngineSettings) {
        if (!sets_engine(puller, setting)) {
            continue;
        }
        std::array<double, kMaxEngineSteps> reached_m{};
        for (std::size_t i = 0; i < step_count(setting); ++i) {
            Puller trying = puller;
            trying.tractor = vehicle::tuned(puller.tractor,
                                            with_engine_step(puller.tractor, tuning, setting, i));
            const std::optional<run::Result> result = run_pull(trying, trial_sled, track, rules);
            if (!result) {
                return std::nullopt;
            }
            reached_m.at(i) = result->distance_m;
        }
        const std::size_t best = best_engine_step(reached_m, puller.tractor, setting);
        tuning = with_engine_step(puller.tractor, tuning, setting, pick(best, step_count(setting)));
    }
    Puller out = puller;
    out.tractor = vehicle::tuned(puller.tractor, tuning);
    return out;
}

}  // namespace

std::optional<Puller> engine_for_the_day(const Puller& puller, const sled::Params& sled,
                                         const track::Params& track, const run::Rules& rules,
                                         math::SplitMix64& random) noexcept {
    return engine_set(puller, sled::heavier(sled, kWeightsSteps), track, rules,
                      [&](std::size_t best, std::size_t count) {
                          return guess_step(puller, best, count, random);
                      });
}

std::optional<Puller> best_engine(const Puller& puller, const sled::Params& sled,
                                  const track::Params& track, const run::Rules& rules) noexcept {
    return engine_set(puller, sled, track, rules,
                      [](std::size_t best, std::size_t /*count*/) { return best; });
}

ThisPull on_this_pull(const Puller& puller, const sled::Params& sled, const PullToPull& variation,
                      math::SplitMix64& random) noexcept {
    ThisPull out{.puller = puller, .sled = sled};
    out.puller.tractor.rear_tire.traction.limit *=
        1.0 + random.uniform(-variation.grip_share, variation.grip_share);
    out.puller.driver.clutch_slip_in_s =
        std::max(puller.driver.clutch_slip_in_s +
                     random.uniform(-variation.clutch_slip_in_s, variation.clutch_slip_in_s),
                 0.0);
    // Drawn only when it varies, so a field without it draws as before.
    if (variation.pan_drag_share > 0.0) {
        const double scale =
            1.0 + random.uniform(-variation.pan_drag_share, variation.pan_drag_share);
        out.sled.pan_friction_coefficient *= scale;
        out.sled.pan_plough_coefficient *= scale;
    }
    return out;
}

}  // namespace tp::field

namespace tp::field {

namespace {

// Spreads a crew's puller and pulls seen over the seed's bits.
constexpr std::uint64_t kCrewStream = 0xd1b54a32d192ed03ULL;
constexpr std::uint64_t kPullerStride = 0x632be59bd9b4e019ULL;
constexpr std::uint64_t kSeenStride = 0x8cb92ba72f3d8dd7ULL;

}  // namespace

std::uint64_t crew_seed(std::uint64_t event_seed, int puller, int pulls_seen) noexcept {
    return (event_seed ^ kCrewStream) + kPullerStride * static_cast<std::uint64_t>(puller) +
           kSeenStride * static_cast<std::uint64_t>(pulls_seen);
}

crew::Report crew_report(const track::Model& track, event::PullKind kind, int pulls_seen,
                         const run::Rules& rules, std::uint64_t seed) noexcept {
    return crew::report(track,
                        {.pulls_seen = pulls_seen, .pull_off = kind == event::PullKind::kPullOff},
                        rules.full_pull_line_m, seed);
}

double crew_line(const crew::Report& report, const Puller& puller,
                 const run::Rules& rules) noexcept {
    return crew::best_line_m(report, puller.tractor,
                             run::max_start_offset_m(puller.tractor, rules));
}

}  // namespace tp::field
