#include "tp/core/field/field.hpp"

#include "tp/core/field/play.hpp"
#include "tp/core/rules/class_rules.hpp"
#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <span>

#include "../rules/reference_class.hpp"
#include "../sled/reference_sled.hpp"
#include "../track/reference_track.hpp"
#include "../vehicle/reference_vehicle.hpp"

namespace tp::field {
namespace {

using rules::testing::ntto_standard_3500;

// The reference tire's grades: two worn ones, then three good ones.
constexpr std::array kGrades = {0.60, 0.65, 0.90, 0.93, 0.95};

Puller reference() {
    Puller puller{
        .tractor = vehicle::testing::reference_params(),
        .driver = {.gear = 6, .select_gear_s = 0.5, .launch_s = 3.0, .clutch_slip_in_s = 3.0}};
    std::ranges::copy(kGrades, puller.tractor.rear_tire.grades.limit.begin());
    puller.tractor.rear_tire.grades.count = kGrades.size();
    return puller;
}

constexpr Variation kVariation{.torque_scale = {.low = 0.95, .high = 1.03},
                               .mass_kg = {.low = 3300.0, .high = 3550.0},
                               .tire_grades = {.lowest = 2, .highest = 4},
                               .lowest_gear = 5,
                               .highest_gear = 6,
                               .clutch_slip_in_s = {.low = 2.0, .high = 4.0},
                               .track_reading = {.low = 0.5, .high = 0.95},
                               .downshift_share = {.low = 0.85, .high = 0.95},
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
                               .tier_count = 0};

Field field_of(int count, std::uint64_t seed, const Variation& variation = kVariation) {
    const auto field = generate(reference(), variation, ntto_standard_3500(), count, seed);
    if (!field) {
        std::abort();
    }
    return *field;
}

TEST(FieldParams, RejectsNonsense) {
    EXPECT_EQ(validate(reference(), kVariation, ntto_standard_3500(), 15), std::nullopt);
    Variation v = kVariation;
    v.mass_kg = {.low = 3500.0, .high = 3300.0};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kRangeOutOfOrder);
    v = kVariation;
    v.highest_gear = 9;
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kGearsOutOfRange);
    v = kVariation;
    v.hitch_height_m = {.low = -0.1, .high = 0.5};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kRangeOutOfOrder);
    v.hitch_height_m = {.low = 0.0, .high = 0.5};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kRangeOutOfOrder)
        << "a drawbar on the ground";
    v = kVariation;
    v.rated_omega_rad_s = {.low = 0.0, .high = 250.0};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kRangeOutOfOrder)
        << "a governor at standstill";
    v.rated_omega_rad_s = {.low = units::rpm_to_rad_s(500.0), .high = units::rpm_to_rad_s(600.0)};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kGovernorOutOfRange)
        << "below idle";
    rules::ClassRules faster = ntto_standard_3500();
    faster.max_engine_speed_rad_s = units::rpm_to_rad_s(3200.0);
    v.rated_omega_rad_s = {.low = units::rpm_to_rad_s(2200.0), .high = units::rpm_to_rad_s(3000.0)};
    EXPECT_EQ(validate(reference(), v, faster, 15), ParamError::kGovernorOutOfRange)
        << "full fuel past the cut-off's stop";
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kGovernorOutOfRange)
        << "full fuel past the class's 2700 rpm";
    Puller unstopped = reference();
    unstopped.tractor.engine.max_high_idle_omega_rad_s = 0.0;
    v.rated_omega_rad_s = {.low = units::rpm_to_rad_s(2200.0), .high = units::rpm_to_rad_s(2700.0)};
    EXPECT_EQ(validate(unstopped, v, faster, 15), ParamError::kGovernorOutOfRange)
        << "the cut-off at the class's 3200 rpm, past the torque curve";
    v.rated_omega_rad_s = {.low = units::rpm_to_rad_s(2200.0), .high = units::rpm_to_rad_s(2650.0)};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), std::nullopt)
        << "below the class's 2700 rpm, the droop shortened";
    v = kVariation;
    v.fewest_load_downshift_gears = 1;
    v.most_load_downshift_gears = 0;
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15),
              ParamError::kLoadDownshiftsOutOfRange);
    v.fewest_load_downshift_gears = -1;
    v.most_load_downshift_gears = 1;
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15),
              ParamError::kLoadDownshiftsOutOfRange)
        << "both kept or both drawn";
    v.fewest_load_downshift_gears = 0;
    v.most_load_downshift_gears = static_cast<int>(reference().tractor.driveline.gear_count);
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15),
              ParamError::kLoadDownshiftsOutOfRange);
    EXPECT_EQ(validate(reference(), kVariation, ntto_standard_3500(), 0),
              ParamError::kCountOutOfRange);
    EXPECT_EQ(validate(reference(), kVariation, ntto_standard_3500(), event::kMaxPullers + 1),
              ParamError::kCountOutOfRange);
    Puller bad = reference();
    bad.driver.gear = 0;
    EXPECT_EQ(validate(bad, kVariation, ntto_standard_3500(), 15), ParamError::kReference);
    EXPECT_FALSE(generate(bad, kVariation, ntto_standard_3500(), 15, 1).has_value());
}

// NTTO: a competition pull or a re-pull ends at today's full-pull line, a
// full pull; a test pull (which may move the line) and a pull-off (the
// floating finish) run on until the sled stops, up to the maximum distance.
TEST(PullRules, OnlyTestPullsAndPullOffsRunPastTheLine) {
    event::Rules rules;
    rules.full_pull_m = 100.0;
    rules.extended_lines_m = {110.0};
    rules.extended_line_count = 1;
    rules.max_distance_m = 130.0;
    Venue venue;
    venue.max_duration_s = 120.0;
    venue.lane_width_m = 12.0;
    for (const event::PullKind kind : {event::PullKind::kCompetition, event::PullKind::kRepull}) {
        const run::Rules r = pull_rules(rules, venue, 110.0, kind);
        EXPECT_EQ(r.track_length_m, 110.0);
        EXPECT_EQ(r.full_pull_line_m, 110.0);
    }
    for (const event::PullKind kind : {event::PullKind::kTest, event::PullKind::kPullOff}) {
        const run::Rules r = pull_rules(rules, venue, 100.0, kind);
        EXPECT_EQ(r.track_length_m, 130.0);
        EXPECT_EQ(r.full_pull_line_m, 100.0);
    }
    // A gear trial runs on, to see how far each gear goes.
    EXPECT_EQ(trial_pull_rules(rules, venue, 100.0).track_length_m, 130.0);
    EXPECT_EQ(trial_pull_rules(rules, venue, 100.0).lane_width_m, 12.0);
}

// A driver whose gear trials did not get the sled going in any gear takes
// the lowest, which pulls hardest; otherwise the trials' best.
TEST(Field, NoGearGettingTheSledGoingMeansTheLowest) {
    const GearTrial lowest{.gear = 3, .distance_m = 0.1};
    const GearTrial stuck = gear_for_the_day({.gear = 7, .distance_m = 0.3}, lowest);
    EXPECT_EQ(stuck.gear, 3);
    EXPECT_EQ(stuck.distance_m, 0.1) << "the lowest gear's own distance";
    EXPECT_EQ(gear_for_the_day({.gear = 7, .distance_m = kGetsTheSledGoing_m}, lowest).gear, 7);
    EXPECT_EQ(gear_for_the_day({.gear = 5, .distance_m = 60.0}, lowest).gear, 5);
}

// Every puller may compete in the class, even where the ranges reach past
// its limits: power and weight are clamped to them.
TEST(Field, EveryPullerMayCompete) {
    const Field field = field_of(event::kMaxPullers, 7);
    EXPECT_EQ(field.count, event::kMaxPullers);
    double most_power_w = 0.0;
    for (int i = 0; i < field.count; ++i) {
        const Puller& p = field.pullers[static_cast<std::size_t>(i)];
        most_power_w = std::max(most_power_w, rules::pto_power_w(p.tractor));
        EXPECT_TRUE(rules::check(ntto_standard_3500(), p.tractor).ok()) << i;
        EXPECT_EQ(vehicle::validate(p.tractor), std::nullopt) << i;
        EXPECT_GE(p.track_reading, 0.5);
        EXPECT_LT(p.track_reading, 0.95);
        EXPECT_GE(p.driver.clutch_slip_in_s, 2.0);
        EXPECT_LT(p.driver.clutch_slip_in_s, 4.0);
        // One of the tire's own grades: 0.90, 0.93 or 0.95.
        EXPECT_NE(std::ranges::find(kGrades.begin() + 2, kGrades.end(),
                                    p.tractor.rear_tire.traction.limit),
                  kGrades.end());
    }
    // Some drew more torque than the class allows and were tuned down to
    // its limit.
    const double limit_w = ntto_standard_3500().max_pto_power_w.value_or(0.0);
    EXPECT_NEAR(most_power_w, limit_w, 1e-6 * limit_w);
}

// The pullers differ, and the same seed gives the same field.
TEST(Field, PullersDifferAndTheSeedRepeats) {
    const Field field = field_of(15, 3);
    std::set<double> masses;
    std::set<double> readings;
    for (int i = 0; i < field.count; ++i) {
        masses.insert(field.pullers[static_cast<std::size_t>(i)].tractor.chassis.mass_kg);
        readings.insert(field.pullers[static_cast<std::size_t>(i)].track_reading);
    }
    EXPECT_GT(masses.size(), 10U);
    EXPECT_EQ(readings.size(), static_cast<std::size_t>(field.count));

    const Field again = field_of(15, 3);
    const Field other = field_of(15, 4);
    for (int i = 0; i < field.count; ++i) {
        const auto& a = field.pullers[static_cast<std::size_t>(i)];
        const auto& b = again.pullers[static_cast<std::size_t>(i)];
        EXPECT_EQ(a.tractor.chassis.mass_kg, b.tractor.chassis.mass_kg);
        EXPECT_EQ(a.driver.clutch_slip_in_s, b.driver.clutch_slip_in_s);
    }
    EXPECT_NE(field.pullers[0].tractor.chassis.mass_kg, other.pullers[0].tractor.chassis.mass_kg);
}

// A tier of `count` pullers with the ranges it sets; the rest the field's.
Tier tier(int count, std::optional<Range> torque_scale,
          std::optional<GradeRange> tire_grades = std::nullopt,
          std::optional<Range> track_reading = std::nullopt) {
    return {.count = count,
            .torque_scale = torque_scale,
            .tire_grades = tire_grades,
            .track_reading = track_reading,
            .boost_pressure_pa = std::nullopt};
}

// The lowest torque scale the test's field of twelve draws puller `i` at:
// the last four are the front runners, the three before them the subtop.
double tier_floor(int i) {
    if (i >= 8) {
        return 0.90;
    }
    return i >= 5 ? 0.80 : 0.70;
}

// A field in tiers: the last pullers draw from the front runners' ranges,
// the ones before them from the subtop's, the rest from the field's; a
// range a tier leaves unset is the field's. The same draws either way, so
// the values no tier sets are as without tiers.

TEST(Field, AFieldInTiersDrawsEachTiersRanges) {
    Variation v = kVariation;
    v.torque_scale = {.low = 0.70, .high = 0.72};
    v.tire_grades = {.lowest = 0, .highest = 1};
    v.tiers[0] = tier(4, Range{.low = 0.90, .high = 0.92}, GradeRange{.lowest = 4, .highest = 4},
                      Range{.low = 0.97, .high = 0.99});
    v.tiers[1] = tier(3, Range{.low = 0.80, .high = 0.82});
    v.tier_count = 2;
    constexpr int kCount = 12;
    const double reference_nm = reference().tractor.engine.full_load_torque_nm.max_y();
    const Field tiered = field_of(kCount, 5, v);
    Variation flat = v;
    flat.tier_count = 0;
    const Field untiered = field_of(kCount, 5, flat);
    for (int i = 0; i < kCount; ++i) {
        const Puller& p = tiered.pullers[static_cast<std::size_t>(i)];
        const double scale = p.tractor.engine.full_load_torque_nm.max_y() / reference_nm;
        const double low = tier_floor(i);
        EXPECT_GE(scale, low - 1e-9) << i;
        EXPECT_LE(scale, low + 0.02 + 1e-9) << i;
        const Puller& same = untiered.pullers[static_cast<std::size_t>(i)];
        EXPECT_EQ(p.tractor.chassis.mass_kg, same.tractor.chassis.mass_kg) << i;
        if (i >= 8) {
            EXPECT_EQ(p.tractor.rear_tire.traction.limit, kGrades[4]) << i;
            EXPECT_GE(p.track_reading, 0.97) << i;
        } else {
            EXPECT_EQ(p.tractor.rear_tire.traction.limit, same.tractor.rear_tire.traction.limit)
                << i;
            EXPECT_EQ(p.track_reading, same.track_reading) << i;
        }
    }
}

TEST(FieldParams, RejectsTiersThatDoNotFit) {
    Variation v = kVariation;
    v.tiers[0] = tier(4, Range{.low = 0.90, .high = 0.92});
    v.tier_count = 1;
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), std::nullopt);
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 3), ParamError::kTiers)
        << "more pullers in the tiers than the field";
    v.tiers[0].count = 0;
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kTiers);
    v.tiers[0] = tier(4, Range{.low = 0.92, .high = 0.90});
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kTiers);
    v.tiers[0] = tier(4, {}, GradeRange{.lowest = 2, .highest = 9});
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kTiers)
        << "past the tire's grades";
    v.tiers[0] = tier(4, {}, {}, Range{.low = 0.9, .high = 1.2});
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kTiers);
    v.tiers[0] = tier(4, Range{.low = 0.9, .high = 0.0});
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kTiers)
        << "a range set is checked, never taken for unset";
    v.tiers[0] = tier(4, {}, {}, Range{.low = 0.5, .high = 0.0});
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kTiers);
    v.tiers[0] = tier(1, Range{.low = 0.90, .high = 0.92});
    v.tier_count = kMaxTiers + 1;
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kTiers);
}

// A field of two kinds: about the share set start from the other tractor,
// their grip from its own range; without the share, one kind.
TEST(Field, AMixedFieldDrawsBothTractors) {
    Variation v = kVariation;
    v.alternate_share = 0.5;
    v.alternate = reference().tractor;
    v.alternate_tire_grades = {.lowest = 0, .highest = 1};
    v.alternate_spin_fuel = 0.0;
    ASSERT_EQ(validate(reference(), v, ntto_standard_3500(), 30), std::nullopt);
    const std::optional<Field> field = generate(reference(), v, ntto_standard_3500(), 30, 11);
    if (!field) {
        ADD_FAILURE() << "the mixed field was refused";
        return;
    }
    int other = 0;
    for (int i = 0; i < field->count; ++i) {
        const Puller& puller = field->pullers.at(static_cast<std::size_t>(i));
        const double limit = puller.tractor.rear_tire.traction.limit;
        const bool alternate = limit <= 0.65;
        EXPECT_EQ(puller.alternate, alternate);
        EXPECT_TRUE(alternate || limit >= 0.90) << limit;
        EXPECT_EQ(puller.driver.spin_fuel, alternate ? 0.0 : reference().driver.spin_fuel)
            << "the other tractor's drivers handle spin their own way";
        other += alternate ? 1 : 0;
    }
    EXPECT_GT(other, 5);
    EXPECT_LT(other, 25);
    v.alternate_spin_fuel = 1.5;
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 30), ParamError::kAlternate);
    v.alternate_share = 0.0;
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 30), ParamError::kAlternate)
        << "a bad spin fuel is caught without a share too";
    v.alternate_spin_fuel = 0.0;
    for (const double share : {1.5, -0.1, std::numeric_limits<double>::quiet_NaN()}) {
        v.alternate_share = share;
        EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 30), ParamError::kAlternate)
            << share;
    }
    v.alternate_share = 0.5;
    v.alternate.reset();
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 30), ParamError::kAlternate)
        << "a share without the other tractor";
}

// A puller's tire grips as its grade does, never a value of its own: two
// pullers on the same grade have the same limit to the bit, and a range
// past the tire's grades is refused.
TEST(Field, PullersDrawTheirTiresGradeNotAGripOfTheirOwn) {
    const Field field = field_of(event::kMaxPullers, 3);
    std::set<double> limits;
    for (int i = 0; i < field.count; ++i) {
        limits.insert(
            field.pullers.at(static_cast<std::size_t>(i)).tractor.rear_tire.traction.limit);
    }
    EXPECT_EQ(limits, (std::set<double>{0.90, 0.93, 0.95}));
    Variation v = kVariation;
    v.tire_grades = {.lowest = 3, .highest = 5};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15),
              ParamError::kTireGradesOutOfRange);
    v.tire_grades = {.lowest = 3, .highest = 2};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15),
              ParamError::kTireGradesOutOfRange);
    v.tire_grades = {};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), std::nullopt)
        << "unset: the tire as fitted";
}

// Left out, the drawbar and the powershift are the reference's; given,
// each puller draws them, the drawbar held to the class's limit.
TEST(Field, DrawbarAndPowershiftVary) {
    const Field kept = field_of(10, 5);
    const vehicle::Params& base = reference().tractor;
    for (int i = 0; i < kept.count; ++i) {
        const vehicle::Params& t = kept.pullers[static_cast<std::size_t>(i)].tractor;
        EXPECT_EQ(t.chassis.hitch_height_m, base.chassis.hitch_height_m);
        EXPECT_EQ(t.driveline.load_downshift_gears, base.driveline.load_downshift_gears);
    }
    Variation v = kVariation;
    v.hitch_height_m = {.low = 0.36, .high = 0.6};
    v.fewest_load_downshift_gears = 0;
    v.most_load_downshift_gears = 1;
    const Field field = field_of(event::kMaxPullers, 5, v);
    std::set<int> counts;
    bool at_the_limit = false;
    for (int i = 0; i < field.count; ++i) {
        const vehicle::Params& t = field.pullers[static_cast<std::size_t>(i)].tractor;
        EXPECT_GE(t.chassis.hitch_height_m, 0.36) << i;
        EXPECT_LE(t.chassis.hitch_height_m, ntto_standard_3500().max_hitch_height_m) << i;
        at_the_limit =
            at_the_limit || t.chassis.hitch_height_m == ntto_standard_3500().max_hitch_height_m;
        counts.insert(t.driveline.load_downshift_gears);
        EXPECT_TRUE(rules::check(ntto_standard_3500(), t).ok()) << i;
    }
    EXPECT_TRUE(at_the_limit) << "a draw past the class's drawbar limit is held to it";
    EXPECT_EQ(counts, (std::set<int>{0, 1}));
}

// A tractor whose hitch is set per pull from 0.40 m up: a rival drawing a
// drawbar lower than that has it as its only hole, and may compete.
TEST(Field, ADrawbarBelowTheLowestHoleIsTheOnlyHole) {
    Puller base = reference();
    base.tractor.chassis.hitch_min_height_m = 0.40;
    Variation v = kVariation;
    v.hitch_height_m = {.low = 0.36, .high = 0.45};
    const auto field = generate(base, v, ntto_standard_3500(), event::kMaxPullers, 5);
    if (!field) {
        FAIL() << "the field was refused";
    }
    const Field& drawn = *field;
    bool below = false;
    for (int i = 0; i < drawn.count; ++i) {
        const chassis::Params& c = drawn.pullers[static_cast<std::size_t>(i)].tractor.chassis;
        EXPECT_LE(c.hitch_min_height_m, c.hitch_height_m) << i;
        below = below || c.hitch_height_m < 0.40;
        if (c.hitch_height_m < 0.40) {
            EXPECT_EQ(c.hitch_min_height_m, c.hitch_height_m) << i;
        } else {
            EXPECT_EQ(c.hitch_min_height_m, 0.40) << i;
        }
    }
    EXPECT_TRUE(below) << "some drawbars drawn below the lowest hole";
}

// Given, each puller draws a governor, held to the class's unloaded engine
// speed; left out, every one has the reference's.
TEST(Field, GovernorsVary) {
    const vehicle::Params& base = reference().tractor;
    const Field kept = field_of(10, 5);
    for (int i = 0; i < kept.count; ++i) {
        EXPECT_EQ(kept.pullers[static_cast<std::size_t>(i)].tractor.engine.rated_omega_rad_s,
                  base.engine.rated_omega_rad_s);
    }
    Variation v = kVariation;
    v.rated_omega_rad_s = {.low = base.engine.rated_omega_rad_s,
                           .high = units::rpm_to_rad_s(2650.0)};
    const Field field = field_of(event::kMaxPullers, 5, v);
    bool raised = false;
    bool at_the_limit = false;
    for (int i = 0; i < field.count; ++i) {
        const engine::Params& e = field.pullers[static_cast<std::size_t>(i)].tractor.engine;
        EXPECT_GE(e.rated_omega_rad_s, base.engine.rated_omega_rad_s) << i;
        EXPECT_LE(e.high_idle_omega_rad_s, ntto_standard_3500().max_engine_speed_rad_s + 1e-9) << i;
        raised = raised || e.rated_omega_rad_s > base.engine.rated_omega_rad_s;
        at_the_limit = at_the_limit || std::abs(e.high_idle_omega_rad_s -
                                                ntto_standard_3500().max_engine_speed_rad_s) < 1e-9;
        EXPECT_TRUE(
            rules::check(ntto_standard_3500(), field.pullers[static_cast<std::size_t>(i)].tractor)
                .ok())
            << i;
    }
    EXPECT_TRUE(raised);
    EXPECT_TRUE(at_the_limit) << "a draw near the class's engine speed cuts off at it";
}

// A boost range gives each rival its own turbo (engine::with_boost_pressure),
// within the range; without one every rival keeps the reference's.
TEST(Field, TurbosVary) {
    Puller turbo = reference();
    turbo.tractor.engine.full_boost_pressure_pa = units::bar_to_pa(1.5);
    turbo.tractor.engine.turbo_torque_gain_per_bar = 0.1;
    Variation v = kVariation;
    v.boost_pressure_pa = {.low = units::bar_to_pa(1.5), .high = units::bar_to_pa(2.0)};
    const std::optional<Field> field =
        generate(turbo, v, ntto_standard_3500(), event::kMaxPullers, 5);
    if (!field) {
        FAIL() << "the field was refused";
        return;
    }
    bool bigger = false;
    for (int i = 0; i < field->count; ++i) {
        const double pa =
            field->pullers.at(static_cast<std::size_t>(i)).tractor.engine.full_boost_pressure_pa;
        EXPECT_GE(pa, v.boost_pressure_pa.low) << i;
        EXPECT_LE(pa, v.boost_pressure_pa.high) << i;
        bigger = bigger || pa > v.boost_pressure_pa.low;
    }
    EXPECT_TRUE(bigger);
    v.boost_pressure_pa = {.low = 0.0, .high = units::bar_to_pa(2.0)};
    EXPECT_EQ(validate(turbo, v, ntto_standard_3500(), 15), ParamError::kRangeOutOfOrder);
    v.boost_pressure_pa = {.low = units::bar_to_pa(1.5), .high = units::bar_to_pa(2.0)};
    EXPECT_EQ(validate(reference(), v, ntto_standard_3500(), 15), ParamError::kBoostOutOfRange)
        << "an engine that takes no other turbo";
}

// A tier's own boost range is its pullers' turbos; everyone else, and
// every other value drawn, is as without it. A tier may set one only where
// the field does.
TEST(Field, ATierMayRunItsOwnTurbos) {
    Puller turbo = reference();
    turbo.tractor.engine.full_boost_pressure_pa = units::bar_to_pa(1.5);
    turbo.tractor.engine.turbo_torque_gain_per_bar = 0.1;
    Variation v = kVariation;
    v.boost_pressure_pa = {.low = units::bar_to_pa(1.5), .high = units::bar_to_pa(1.6)};
    const Range top{.low = units::bar_to_pa(1.9), .high = units::bar_to_pa(2.0)};
    constexpr int kCount = 12;
    const std::optional<Field> flat = generate(turbo, v, ntto_standard_3500(), kCount, 5);
    v.tiers[0] = tier(4, {});
    v.tiers[0].boost_pressure_pa = top;
    v.tier_count = 1;
    const std::optional<Field> tiered = generate(turbo, v, ntto_standard_3500(), kCount, 5);
    if (!flat || !tiered) {
        FAIL() << "the field was refused";
        return;
    }
    for (int i = 0; i < kCount; ++i) {
        const Puller& p = tiered->pullers.at(static_cast<std::size_t>(i));
        const Puller& same = flat->pullers.at(static_cast<std::size_t>(i));
        const double pa = p.tractor.engine.full_boost_pressure_pa;
        if (i >= kCount - 4) {
            EXPECT_GE(pa, top.low) << i;
            EXPECT_LE(pa, top.high) << i;
        } else {
            EXPECT_EQ(pa, same.tractor.engine.full_boost_pressure_pa) << i;
        }
        EXPECT_EQ(p.tractor.chassis.mass_kg, same.tractor.chassis.mass_kg) << i;
        EXPECT_EQ(p.track_reading, same.track_reading) << i;
    }
    v.tiers[0].boost_pressure_pa = Range{};
    EXPECT_EQ(validate(turbo, v, ntto_standard_3500(), 15), ParamError::kTiers)
        << "a boost set to nothing";
    v.tiers[0].boost_pressure_pa = top;
    v.boost_pressure_pa = {};
    EXPECT_EQ(validate(turbo, v, ntto_standard_3500(), 15), ParamError::kTiers)
        << "a boost where the field sets none";
}

// A heavier tractor keeps its balance: the pitch inertia scales with the
// mass and the centre of gravity stays.
TEST(Field, MassKeepsTheBalance) {
    const Field field = field_of(5, 11);
    const vehicle::Params& base = reference().tractor;
    for (int i = 0; i < field.count; ++i) {
        const chassis::Params& c = field.pullers[static_cast<std::size_t>(i)].tractor.chassis;
        EXPECT_NEAR(c.pitch_inertia_kg_m2 / c.mass_kg,
                    base.chassis.pitch_inertia_kg_m2 / base.chassis.mass_kg, 1e-12);
        EXPECT_EQ(c.cg_ahead_of_rear_axle_m, base.chassis.cg_ahead_of_rear_axle_m);
    }
}

// An event's pull: on to 130 m, the chalk lines counting to 100 m.
constexpr run::Rules kRules{.track_length_m = 130.0,
                            .max_duration_s = 120.0,
                            .lane_width_m = 12.0,
                            .full_pull_line_m = 100.0};

// A logged pull is the same pull as run_pull's, its log sampled every
// 50 ms and ending where the pull ended.
TEST(Driver, ALoggedPullIsThePullWithItsLog) {
    const Puller puller = reference();
    const sled::Params sled = sled::testing::reference_params();
    const track::Params track = track::testing::reference_params();
    const std::optional<run::Result> plain = run_pull(puller, sled, track, kRules);
    session::PullLog log;
    const std::optional<run::Result> logged = logged_pull(puller, sled, track, kRules, log);
    ASSERT_TRUE(plain.has_value());
    ASSERT_TRUE(logged.has_value());
    EXPECT_EQ(logged.value_or(run::Result{}).distance_m, plain.value_or(run::Result{}).distance_m);
    EXPECT_EQ(logged.value_or(run::Result{}).time_s, plain.value_or(run::Result{}).time_s);
    const std::span<const session::LogSample> samples = log.samples();
    ASSERT_GT(samples.size(), 2U);
    EXPECT_FLOAT_EQ(samples[1].time_s - samples[0].time_s,
                    static_cast<float>(session::kLogInterval_s));
    EXPECT_NEAR(samples.back().pulled_m, plain.value_or(run::Result{}).distance_m, 0.01);
    EXPECT_TRUE(std::ranges::any_of(
        samples, [](const session::LogSample& s) { return s.engine_omega_rad_s > 0.0F; }));
}

// The best gear is the one that pulls furthest: no other gear in the range
// gets further.
TEST(Driver, BestGearPullsFurthest) {
    const Puller puller = reference();
    const sled::Params sled = sled::testing::reference_params();
    const track::Params track = track::testing::reference_params();
    const std::optional<int> best = best_gear(puller, sled, track, 4, 6, kRules);
    ASSERT_TRUE(best.has_value());
    Puller in_best = puller;
    in_best.driver.gear = best.value_or(0);
    const double best_m = run_pull(in_best, sled, track, kRules).value_or(run::Result{}).distance_m;
    for (int gear = 4; gear <= 6; ++gear) {
        Puller other = puller;
        other.driver.gear = gear;
        EXPECT_LE(run_pull(other, sled, track, kRules).value_or(run::Result{}).distance_m, best_m)
            << "gear " << gear;
    }
}

// A driver who always reads the track right picks the best gear; one who
// never does is one gear off, within the range.
TEST(Driver, GuessesAreTheBestGearOrOneOff) {
    Puller sharp = reference();
    sharp.track_reading = 1.0;
    Puller lost = reference();
    lost.track_reading = 0.0;
    math::SplitMix64 random{9};
    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(guess_gear(sharp, 5, 4, 6, random), 5);
        const int guess = guess_gear(lost, 5, 4, 6, random);
        EXPECT_TRUE(guess == 4 || guess == 6) << guess;
        EXPECT_EQ(guess_gear(lost, 4, 4, 6, random), 5);
        EXPECT_EQ(guess_gear(lost, 6, 4, 6, random), 5);
    }
}

// The weights for the day: the furthest of the trials; a tie (full pulls)
// to the position nearest as built; a driver who reads the track right
// sets the best, one who does not sets one position off.
TEST(Driver, SetsTheWeightsThatPullFurthest) {
    EXPECT_EQ(best_weights({80.0, 90.0, 95.0, 85.0}, 0.5), 2U);
    EXPECT_EQ(best_weights({100.0, 100.0, 100.0, 100.0}, 0.5), 1U) << "a tie: as built";
    EXPECT_EQ(best_weights({100.0, 100.0, 100.0, 100.0}, 0.9), 3U);
    Puller sharp = reference();
    sharp.track_reading = 1.0;
    Puller lost = reference();
    lost.track_reading = 0.0;
    math::SplitMix64 random{3};
    for (int i = 0; i < 50; ++i) {
        EXPECT_EQ(guess_weights(sharp, 2, random), 2U);
        const std::size_t guess = guess_weights(lost, 2, random);
        EXPECT_TRUE(guess == 1 || guess == 3) << guess;
        EXPECT_EQ(guess_weights(lost, 0, random), 1U);
        EXPECT_EQ(guess_weights(lost, kWeightPositions.size() - 1, random),
                  kWeightPositions.size() - 2);
    }
}

// The weights move where they are set, within the tractor's range.
TEST(Driver, MovesTheWeights) {
    const Puller puller = reference();
    ASSERT_TRUE(sets_weights(puller)) << "the reference tractor carries weights";
    const Puller back = with_weights(puller, 0);
    const Puller forward = with_weights(puller, kWeightPositions.size() - 1);
    EXPECT_NE(back.tractor.chassis.ballast.position, forward.tractor.chassis.ballast.position);
    EXPECT_LT(back.tractor.chassis.ballast.position, forward.tractor.chassis.ballast.position);
}

// The reference puller with an engine that has every setting: a 3 bar
// turbo, a charge air model and the ranges.
Puller with_engine_settings() {
    Puller puller = reference();
    engine::Params& e = puller.tractor.engine;
    e.full_boost_pressure_pa = units::bar_to_pa(3.0);
    e.charge_air = engine::ChargeAir{.ambient_k = 293.15,
                                     .atmosphere_pa = 101325.0,
                                     .compressor_efficiency = 0.72,
                                     .cooler_effectiveness = 0.75,
                                     .core_soak_share = 0.15,
                                     .core_time_constant_s = 15.0,
                                     .water_kg_s = 0.004,
                                     .displacement_m3 = 4.4e-3,
                                     .volumetric_efficiency = 0.9,
                                     .water_cooling_max_k = 30.0,
                                     .drowned_torque_per_water = 4.0};
    e.settings = {.fuel_curve_tilt = 0.15, .wastegate_range = 0.4, .water_max_kg_s = 0.012};
    return puller;
}

// Each setting's step for the day: the furthest of the trials; a tie (full
// pulls) to the step nearest the engine as it comes: the fuel curve even,
// the water nearest the pump's own flow.
TEST(Driver, SetsTheEngineStepThatPullsFurthest) {
    const vehicle::Params tractor = with_engine_settings().tractor;
    constexpr std::array<double, kMaxEngineSteps> kTie = {100.0, 100.0, 100.0, 100.0};
    EXPECT_EQ(best_engine_step({80.0, 90.0, 85.0, 0.0}, tractor, EngineSetting::kFuelCurve), 1U);
    EXPECT_EQ(best_engine_step({80.0, 90.0, 95.0, 99.0}, tractor, EngineSetting::kFuelCurve), 2U)
        << "only its own three steps";
    EXPECT_EQ(best_engine_step(kTie, tractor, EngineSetting::kFuelCurve), 1U);
    // 4 g/s of a 12 g/s pump: nearest its first step, 3 g/s.
    EXPECT_EQ(best_engine_step(kTie, tractor, EngineSetting::kWater), 0U);
    EXPECT_EQ(best_engine_step({90.0, 95.0, 97.0, 96.0}, tractor, EngineSetting::kWater), 2U);
    Puller lost = with_engine_settings();
    lost.track_reading = 0.0;
    math::SplitMix64 random{5};
    for (int i = 0; i < 50; ++i) {
        const std::size_t guess = guess_step(lost, 1, 3, random);
        EXPECT_TRUE(guess == 0 || guess == 2) << guess;
        EXPECT_EQ(guess_step(lost, 2, 3, random), 1U);
    }
}

// On methanol the mixture is set in the water's place; a tie goes to the
// rich one it comes with, and the trials take a leaner one where it burns
// better.
TEST(Driver, SetsTheMixtureOnMethanol) {
    Puller sharp = with_engine_settings();
    sharp.track_reading = 1.0;
    engine::Params& e = sharp.tractor.engine;
    if (!e.charge_air) {
        FAIL();
    }
    e.charge_air->water_kg_s = 0.0;
    e.charge_air->cooler_effectiveness = 0.0;
    e.charge_air->core_soak_share = 0.0;
    e.charge_air->water_cooling_max_k = 0.0;
    e.charge_air->drowned_torque_per_water = 0.0;
    e.charge_air->methanol = engine::Methanol{.fuel_per_air = 0.30,
                                              .curve_fuel_per_air = 0.30,
                                              .best_fuel_per_air = 0.20,
                                              .burn_loss = 0.75,
                                              .evaporating_share = 0.8};
    e.settings = {.leanest_fuel_per_air = 0.20};
    ASSERT_EQ(vehicle::validate(sharp.tractor), std::nullopt);
    for (const EngineSetting setting : kEngineSettings) {
        EXPECT_EQ(sets_engine(sharp, setting), setting == EngineSetting::kMixture);
    }
    constexpr std::array<double, kMaxEngineSteps> kTie = {100.0, 100.0, 100.0, 100.0};
    EXPECT_EQ(best_engine_step(kTie, sharp.tractor, EngineSetting::kMixture), 0U);
    math::SplitMix64 random{6};
    const sled::Params sled = sled::testing::reference_params();
    const std::optional<Puller> set =
        engine_for_the_day(sharp, sled, track::testing::reference_params(), kRules, random);
    ASSERT_TRUE(set.has_value());
    const auto fuel_per_air = [](const Puller& p) {
        return p.tractor.engine.charge_air.value_or(engine::ChargeAir{})
            .methanol.value_or(engine::Methanol{})
            .fuel_per_air;
    };
    EXPECT_LT(fuel_per_air(set.value_or(sharp)), fuel_per_air(sharp));
}

// An engine without settings is left as it comes; one with them is set by
// a coordinate search: with the settings before it as chosen, no other step
// of the last one pulls the trial sled further than the one a sharp driver
// sets.
TEST(Driver, SetsTheEngineForTheDay) {
    const sled::Params sled = sled::testing::reference_params();
    const track::Params track = track::testing::reference_params();
    math::SplitMix64 random{6};
    const Puller plain = reference();
    for (const EngineSetting setting : kEngineSettings) {
        EXPECT_FALSE(sets_engine(plain, setting));
    }
    const std::optional<Puller> untouched = engine_for_the_day(plain, sled, track, kRules, random);
    if (!untouched) {
        FAIL();
    }
    EXPECT_EQ(untouched->tractor.engine.full_load_torque_nm.max_y(),
              plain.tractor.engine.full_load_torque_nm.max_y());

    Puller sharp = with_engine_settings();
    sharp.track_reading = 1.0;
    ASSERT_EQ(vehicle::validate(sharp.tractor), std::nullopt);
    // A diesel has no mixture to set.
    for (const EngineSetting setting : kEngineSettings) {
        EXPECT_EQ(sets_engine(sharp, setting), setting != EngineSetting::kMixture);
    }
    const std::optional<Puller> set = engine_for_the_day(sharp, sled, track, kRules, random);
    ASSERT_TRUE(set.has_value());
    if (!set) {
        return;
    }
    EXPECT_EQ(vehicle::validate(set->tractor), std::nullopt);
    const double set_m = run_pull(*set, sled::heavier(sled, kWeightsSteps), track, kRules)
                             .value_or(run::Result{})
                             .distance_m;
    const double water_kg_s =
        set->tractor.engine.charge_air.value_or(engine::ChargeAir{}).water_kg_s;
    for (std::size_t step = 0; step < step_count(EngineSetting::kWater); ++step) {
        Puller other = *set;
        if (!other.tractor.engine.charge_air) {
            FAIL();
        }
        other.tractor.engine.charge_air->water_kg_s =
            vehicle::water_flow_kg_s(sharp.tractor.engine, vehicle::kWaterSteps.at(step));
        EXPECT_LE(run_pull(other, sled::heavier(sled, kWeightsSteps), track, kRules)
                      .value_or(run::Result{})
                      .distance_m,
                  set_m)
            << "water " << step << " against " << water_kg_s;
    }
}

// In a pull-off the teams gear again when the sled has been made heavier;
// not for other pulls, nor on the same sled.
TEST(Driver, GearsAgainForAHeavierPullOffSled) {
    const sled::Params day = sled::testing::reference_params();
    sled::Params heavier = day;
    heavier.box_mass_kg += 500.0;
    EXPECT_TRUE(gears_again(event::PullKind::kPullOff, day, heavier));
    EXPECT_FALSE(gears_again(event::PullKind::kPullOff, day, day));
    EXPECT_FALSE(gears_again(event::PullKind::kCompetition, day, heavier));
}

// No two pulls are quite the same: grip, clutch timing and the sled pan's
// drag vary within the set bounds, and not at all with zero bounds.
TEST(Driver, EveryPullDiffersALittle) {
    const Puller puller = reference();
    const sled::Params sled = sled::testing::reference_params();
    const PullToPull variation{.grip_share = 0.01, .clutch_slip_in_s = 0.3, .pan_drag_share = 0.04};
    math::SplitMix64 random{4};
    std::set<double> grips;
    std::set<double> drags;
    for (int i = 0; i < 50; ++i) {
        const ThisPull today = on_this_pull(puller, sled, variation, random);
        const double share = today.puller.tractor.rear_tire.traction.limit /
                                 puller.tractor.rear_tire.traction.limit -
                             1.0;
        EXPECT_LE(std::abs(share), 0.01 + 1e-12);
        EXPECT_LE(std::abs(today.puller.driver.clutch_slip_in_s - puller.driver.clutch_slip_in_s),
                  0.3 + 1e-12);
        const double drag = today.sled.pan_friction_coefficient / sled.pan_friction_coefficient;
        EXPECT_LE(std::abs(drag - 1.0), 0.04 + 1e-12);
        EXPECT_DOUBLE_EQ(today.sled.pan_plough_coefficient / sled.pan_plough_coefficient, drag);
        grips.insert(today.puller.tractor.rear_tire.traction.limit);
        drags.insert(drag);
    }
    EXPECT_GT(grips.size(), 40U);
    EXPECT_GT(drags.size(), 40U);
    const ThisPull same = on_this_pull(puller, sled, {}, random);
    EXPECT_EQ(same.puller.tractor.rear_tire.traction.limit,
              puller.tractor.rear_tire.traction.limit);
    EXPECT_EQ(same.sled.pan_friction_coefficient, sled.pan_friction_coefficient);
}

// The event's hash is the exact bits of every entry: a pull one ulp
// further, another decision or one entry fewer is another hash.
TEST(LogHash, IsTheExactBitsOfEveryEntry) {
    std::array<LogEntry, 2> log{};
    log[0].pull = {.puller = 4, .kind = event::PullKind::kTest, .pull_off_round = 0};
    log[0].reached_m = 92.5;
    log[0].full_pull_m = 100.0;
    log[1].deciding = 4;
    log[1].keep = true;
    const std::uint64_t base = log_hash(log);
    EXPECT_EQ(base, log_hash(log));

    std::array<LogEntry, 2> further = log;
    further[0].reached_m = std::nextafter(92.5, 100.0);
    EXPECT_NE(log_hash(further), base);
    std::array<LogEntry, 2> repull = log;
    repull[1].keep = false;
    EXPECT_NE(log_hash(repull), base);
    EXPECT_NE(log_hash(std::span{log}.first(1)), base);
}

// The trial tries each gear at each of kTrialThrottles and keeps the one
// that went furthest, its throttle with it.
TEST(Field, TheTrialTriesAnEasedThrottle) {
    const Puller puller = reference();
    const sled::Params sled = sled::testing::reference_params();
    const track::Params track = track::testing::reference_params();
    const std::optional<GearTrial> trial = best_gear_trial(puller, sled, track, 4, 6, kRules);
    if (!trial) {
        FAIL() << "the trial was refused";
        return;
    }
    EXPECT_TRUE(std::ranges::find(kTrialThrottles, trial->throttle) != kTrialThrottles.end());
    for (int gear = 4; gear <= 6; ++gear) {
        for (const double throttle : kTrialThrottles) {
            Puller other = puller;
            other.driver.gear = gear;
            other.driver.throttle = throttle;
            EXPECT_LE(run_pull(other, sled, track, kRules).value_or(run::Result{}).distance_m,
                      trial->distance_m)
                << "gear " << gear << " at " << throttle;
        }
    }
}

}  // namespace
}  // namespace tp::field
