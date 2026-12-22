#include "tp/core/crew/log_reading.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "../engine/reference_engine.hpp"

namespace tp::crew {
namespace {

constexpr double kRated_rad_s = 300.0;
constexpr ReadingParams kParams{.launch_m = 5.0,
                                .bog_speed_share = 0.8,
                                .bog_min_m = 12.0,
                                .drowned_share = 0.97,
                                .drowned_min_m = 10.0,
                                .rich_share = 0.9,
                                .rich_min_m = 10.0,
                                .lean_min_m = 10.0,
                                .governor_speed_share = 0.97,
                                .governor_pull_share = 0.8,
                                .governor_min_m = 20.0};
constexpr LogContext kAdjustable{.rated_omega_rad_s = kRated_rad_s,
                                 .fuel_curve_adjustable = true,
                                 .fuel_curve = 0.0,
                                 .water_adjustable = true,
                                 .water = 0.5};

// A pull of `length_m`, a sample every metre, at `revs` of the rated speed
// and a burn of `drowned` as the metre pulled says.
template <typename Revs, typename Drowned>
std::vector<session::LogSample> pull(int length_m, Revs revs, Drowned drowned) {
    std::vector<session::LogSample> out;
    for (int m = 0; m <= length_m; ++m) {
        const double at_m = m;
        out.push_back({.pulled_m = static_cast<float>(at_m),
                       .engine_omega_rad_s = static_cast<float>(revs(at_m) * kRated_rad_s),
                       .drowned_share = static_cast<float>(drowned(at_m))});
    }
    return out;
}

auto at(double share) {
    return [share](double) { return share; };
}

std::optional<Mark> mark_of(const Reading& reading, Sight sight) {
    for (std::size_t i = 0; i < reading.count; ++i) {
        if (reading.marks.at(i).sight == sight) {
            return reading.marks.at(i);
        }
    }
    return std::nullopt;
}

TEST(LogReading, AnEngineWellAboveItsBogAndBelowItsGovernorShowsNothing) {
    const Reading r = read_log(pull(80, at(0.9), at(1.0)), kAdjustable, kParams);
    EXPECT_EQ(r.count, 0U);
}

TEST(LogReading, ATooShortLogOrNoRatedSpeedReadsNothing) {
    const std::vector<session::LogSample> one = pull(0, at(0.5), at(0.5));
    EXPECT_EQ(read_log(one, kAdjustable, kParams).count, 0U);
    LogContext no_rated = kAdjustable;
    no_rated.rated_omega_rad_s = 0.0;
    EXPECT_EQ(read_log(pull(80, at(0.5), at(0.5)), no_rated, kParams).count, 0U);
}

// The revs sagging for long enough beyond the launch: a bog, where it is,
// and the low end to try.
TEST(LogReading, SaggingRevsAreABogWithTheLowEndToTry) {
    const Reading r = read_log(
        pull(80, [](double m) { return m > 50.0 ? 0.6 : 0.9; }, at(1.0)), kAdjustable, kParams);
    const std::optional<Mark> bog = mark_of(r, Sight::kBog);
    ASSERT_TRUE(bog.has_value());
    EXPECT_DOUBLE_EQ(bog.value_or(Mark{}).from_m, 51.0);
    EXPECT_DOUBLE_EQ(bog.value_or(Mark{}).to_m, 80.0);
    EXPECT_EQ(bog.value_or(Mark{}).advice, Advice::kFuelCurveLowEnd);
}

// A driver working the clutch breaks a bog into pieces as the revs recover;
// the pieces add up, and the mark spans them.
TEST(LogReading, ABogBrokenIntoPiecesStillCounts) {
    const auto sawtooth = [](double m) {
        return m > 10.0 && static_cast<int>(m) % 2 == 0 ? 0.6 : 1.0;
    };
    const std::optional<Mark> bog =
        mark_of(read_log(pull(60, sawtooth, at(1.0)), kAdjustable, kParams), Sight::kBog);
    ASSERT_TRUE(bog.has_value());
    EXPECT_DOUBLE_EQ(bog.value_or(Mark{}).from_m, 12.0);
    EXPECT_DOUBLE_EQ(bog.value_or(Mark{}).to_m, 60.0);
}

// The end of every pull that stops short bogs; a few metres is no mark, nor
// is the launch.
TEST(LogReading, AShortBogOrOneAtTheLaunchIsNoMark) {
    const auto end = [](double m) { return m > 70.0 ? 0.3 : 0.9; };
    EXPECT_FALSE(mark_of(read_log(pull(80, end, at(1.0)), kAdjustable, kParams), Sight::kBog));
    ReadingParams long_launch = kParams;
    long_launch.launch_m = 40.0;
    const auto launch = [](double m) { return m < 30.0 ? 0.3 : 0.9; };
    EXPECT_FALSE(
        mark_of(read_log(pull(80, launch, at(1.0)), kAdjustable, long_launch), Sight::kBog));
}

TEST(LogReading, ABogWithTheLowEndSetOrNoFuelCurveAsksForALowerGear) {
    LogContext low_end = kAdjustable;
    low_end.fuel_curve = -1.0;
    LogContext fixed = kAdjustable;
    fixed.fuel_curve_adjustable = false;
    for (const LogContext& context : {low_end, fixed}) {
        const std::optional<Mark> bog =
            mark_of(read_log(pull(80, at(0.6), at(1.0)), context, kParams), Sight::kBog);
        ASSERT_TRUE(bog.has_value());
        EXPECT_EQ(bog.value_or(Mark{}).advice, Advice::kLowerGear);
    }
}

TEST(LogReading, ADrownedBurnAsksForLessWaterOnlyIfThereIsAnyToTakeAway) {
    const auto wet = pull(80, at(0.9), [](double m) { return m > 30.0 ? 0.9 : 1.0; });
    const std::optional<Mark> drowned =
        mark_of(read_log(wet, kAdjustable, kParams), Sight::kDrowned);
    ASSERT_TRUE(drowned.has_value());
    EXPECT_DOUBLE_EQ(drowned.value_or(Mark{}).from_m, 31.0);
    EXPECT_EQ(drowned.value_or(Mark{}).advice, Advice::kLessWater);
    LogContext own_flow = kAdjustable;
    own_flow.water = 0.0;
    LogContext fixed = kAdjustable;
    fixed.water_adjustable = false;
    for (const LogContext& context : {own_flow, fixed}) {
        const std::optional<Mark> seen = mark_of(read_log(wet, context, kParams), Sight::kDrowned);
        ASSERT_TRUE(seen.has_value());
        EXPECT_EQ(seen.value_or(Mark{}).advice, Advice::kNone);
    }
}

TEST(LogReading, AnEngineAtItsGovernorAllPullAsksForTheTopEndUntilItIsSet) {
    const auto governed = pull(80, at(1.0), at(1.0));
    const std::optional<Mark> mark =
        mark_of(read_log(governed, kAdjustable, kParams), Sight::kAtTheGovernor);
    ASSERT_TRUE(mark.has_value());
    EXPECT_DOUBLE_EQ(mark.value_or(Mark{}).from_m, 6.0);
    EXPECT_DOUBLE_EQ(mark.value_or(Mark{}).to_m, 80.0);
    EXPECT_EQ(mark.value_or(Mark{}).advice, Advice::kFuelCurveTopEnd);
    LogContext top_end = kAdjustable;
    top_end.fuel_curve = 1.0;
    const std::optional<Mark> set =
        mark_of(read_log(governed, top_end, kParams), Sight::kAtTheGovernor);
    ASSERT_TRUE(set.has_value());
    EXPECT_EQ(set.value_or(Mark{}).advice, Advice::kNone);
}

TEST(LogReading, AnEngineAtItsGovernorForPartOfThePullOrAShortOneIsNoMark) {
    const auto half = [](double m) { return m > 40.0 ? 1.0 : 0.9; };
    EXPECT_FALSE(
        mark_of(read_log(pull(80, half, at(1.0)), kAdjustable, kParams), Sight::kAtTheGovernor));
    EXPECT_FALSE(
        mark_of(read_log(pull(20, at(1.0), at(1.0)), kAdjustable, kParams), Sight::kAtTheGovernor));
}

TEST(LogReading, MarksComeInTheOrderOfWhereTheyStart) {
    const Reading r = read_log(pull(
                                   80, [](double m) { return m > 40.0 ? 0.6 : 0.9; },
                                   [](double m) { return m > 20.0 ? 0.9 : 1.0; }),
                               kAdjustable, kParams);
    ASSERT_EQ(r.count, 2U);
    EXPECT_EQ(r.marks[0].sight, Sight::kDrowned);
    EXPECT_EQ(r.marks[1].sight, Sight::kBog);
}

// Revs under the bog's share of the rated speed but above the torque
// peak: the engine works there, its wheels spinning; below the peak it
// bogs.
TEST(LogReading, AboveTheTorquePeakTheEngineWorksBelowItItBogs) {
    LogContext context = kAdjustable;
    context.torque_peak_omega_rad_s = 0.75 * kRated_rad_s;
    EXPECT_EQ(read_log(pull(80, at(0.78), at(1.0)), context, kParams).count, 0U);
    const Reading r = read_log(pull(80, at(0.7), at(1.0)), context, kParams);
    EXPECT_TRUE(mark_of(r, Sight::kBog).has_value());
    // A peak above the bog's share leaves the share to decide.
    context.torque_peak_omega_rad_s = 0.9 * kRated_rad_s;
    EXPECT_EQ(read_log(pull(80, at(0.85), at(1.0)), context, kParams).count, 0U);
}

// On methanol the burn and the heat are the mixture's: a burn well off its
// best while richer than it is too rich, charge air over the engine's limit
// too lean, each with the way to turn it while there is any left.
constexpr LogContext kMethanol{.rated_omega_rad_s = kRated_rad_s,
                               .methanol = true,
                               .mixture_adjustable = true,
                               .mixture = 0.5,
                               .richer_than_best = true,
                               .heat_limit_k = 500.0};

std::vector<session::LogSample> pull_at(double burn, float charge_air_k) {
    std::vector<session::LogSample> out = pull(80, at(0.9), at(burn));
    for (session::LogSample& s : out) {
        s.charge_air_k = charge_air_k;
    }
    return out;
}

TEST(LogReading, ATooRichMixtureAsksForALeanerOneWhileThereIsAny) {
    const auto rich = pull_at(0.81, 440.0F);
    const std::optional<Mark> seen_rich =
        mark_of(read_log(rich, kMethanol, kParams), Sight::kTooRich);
    ASSERT_TRUE(seen_rich.has_value());
    EXPECT_EQ(seen_rich.value_or(Mark{}).advice, Advice::kLeaner);
    EXPECT_FALSE(mark_of(read_log(rich, kMethanol, kParams), Sight::kDrowned)) << "no water";
    LogContext leanest = kMethanol;
    leanest.mixture = 1.0;
    LogContext fixed = kMethanol;
    fixed.mixture_adjustable = false;
    for (const LogContext& context : {leanest, fixed}) {
        EXPECT_EQ(mark_of(read_log(rich, context, kParams), Sight::kTooRich)
                      .value_or(Mark{.advice = Advice::kLowerGear})
                      .advice,
                  Advice::kNone);
    }
    // A little rich of the best burn, as pulls best: nothing to say.
    EXPECT_EQ(read_log(pull_at(0.95, 480.0F), kMethanol, kParams).count, 0U);
}

TEST(LogReading, ATooLeanMixtureRunsHotAndAsksForARicherOne) {
    const std::optional<Mark> hot =
        mark_of(read_log(pull_at(0.99, 520.0F), kMethanol, kParams), Sight::kTooLean);
    ASSERT_TRUE(hot.has_value());
    EXPECT_EQ(hot.value_or(Mark{}).advice, Advice::kRicher);
    // Past the best burn the burn falls off again: too lean too, not rich.
    LogContext past = kMethanol;
    past.richer_than_best = false;
    const Reading r = read_log(pull_at(0.8, 440.0F), past, kParams);
    EXPECT_TRUE(mark_of(r, Sight::kTooLean).has_value());
    EXPECT_FALSE(mark_of(r, Sight::kTooRich).has_value());
}

// Rich and hot at once: one mark, and no advice to heat it further.
TEST(LogReading, ARichMixtureThatRunsHotIsNotAlsoTooLean) {
    const Reading r = read_log(pull_at(0.81, 520.0F), kMethanol, kParams);
    EXPECT_EQ(r.count, 1U);
    EXPECT_EQ(mark_of(r, Sight::kTooRich).value_or(Mark{.advice = Advice::kLeaner}).advice,
              Advice::kNone);
    EXPECT_FALSE(mark_of(r, Sight::kTooLean).has_value());
}

TEST(LogReading, TheContextComesFromTheEngineAndItsSettings) {
    engine::Params engine = engine::testing::reference_params();
    engine.settings = {};
    engine.charge_air.reset();
    const vehicle::Tuning tuning{.fuel_curve = -0.5, .water = 0.25};
    const LogContext plain = log_context(engine, tuning);
    EXPECT_EQ(plain.rated_omega_rad_s, engine.rated_omega_rad_s);
    EXPECT_EQ(plain.torque_peak_omega_rad_s, engine::torque_peak_omega_rad_s(engine));
    EXPECT_GT(plain.torque_peak_omega_rad_s, 0.0);
    EXPECT_LT(plain.torque_peak_omega_rad_s, engine.rated_omega_rad_s);
    EXPECT_FALSE(plain.fuel_curve_adjustable);
    EXPECT_FALSE(plain.water_adjustable);
    engine.settings = {.fuel_curve_tilt = 0.1, .water_max_kg_s = 0.03};
    engine.charge_air = engine::ChargeAir{};
    const LogContext set = log_context(engine, tuning);
    EXPECT_TRUE(set.fuel_curve_adjustable);
    EXPECT_TRUE(set.water_adjustable);
    EXPECT_EQ(set.fuel_curve, -0.5);
    EXPECT_EQ(set.water, 0.25);
    EXPECT_FALSE(set.methanol);
    engine.charge_air->methanol = engine::Methanol{.fuel_per_air = 0.25, .best_fuel_per_air = 0.20};
    engine.settings.leanest_fuel_per_air = 0.20;
    engine.durability = engine::Durability{.heat_limit_k = 500.0};
    const LogContext methanol = log_context(engine, {.mixture = 0.5});
    EXPECT_TRUE(methanol.methanol);
    EXPECT_TRUE(methanol.mixture_adjustable);
    EXPECT_EQ(methanol.mixture, 0.5);
    EXPECT_TRUE(methanol.richer_than_best);
    EXPECT_EQ(methanol.heat_limit_k, 500.0);
}

TEST(LogReading, TheShippedValuesAreValidAndNonsenseIsNot) {
    EXPECT_FALSE(validate(kParams).has_value());
    ReadingParams p = kParams;
    p.bog_min_m = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(validate(p), ReadingError::kNotFinite);
    p = kParams;
    p.drowned_share = 0.0;
    EXPECT_EQ(validate(p), ReadingError::kShareInvalid);
    p = kParams;
    p.governor_pull_share = 1.5;
    EXPECT_EQ(validate(p), ReadingError::kShareInvalid);
    p = kParams;
    p.launch_m = -1.0;
    EXPECT_EQ(validate(p), ReadingError::kDistanceInvalid);
    p = kParams;
    p.governor_min_m = 0.0;
    EXPECT_EQ(validate(p), ReadingError::kDistanceInvalid);
    p = kParams;
    p.bog_speed_share = 0.98;
    EXPECT_EQ(validate(p), ReadingError::kBogNotBelowGovernor);
}

}  // namespace
}  // namespace tp::crew
