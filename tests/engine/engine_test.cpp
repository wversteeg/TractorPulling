#include "tp/core/engine/engine.hpp"

#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

#include "reference_engine.hpp"

namespace tp::engine {
namespace {

using testing::reference_params;
using units::rpm_to_rad_s;

constexpr double kDt_s = 0.001;

struct RunStats {
    double min_omega_rad_s = std::numeric_limits<double>::infinity();
    double max_omega_rad_s = 0.0;
};

// Runs `seconds` of constant input and returns the speed range seen.
RunStats run(State& state, const Params& params, const Input& input, double seconds) {
    RunStats stats;
    const auto steps = static_cast<int>(std::lround(seconds / kDt_s));
    for (int i = 0; i < steps; ++i) {
        step(state, params, input, kDt_s);
        stats.min_omega_rad_s = std::min(stats.min_omega_rad_s, state.omega_rad_s);
        stats.max_omega_rad_s = std::max(stats.max_omega_rad_s, state.omega_rad_s);
    }
    return stats;
}

TEST(EngineParams, ReferenceIsValid) {
    EXPECT_EQ(validate(reference_params()), std::nullopt);
}

TEST(EngineParams, RejectsNonsense) {
    const auto with = [](auto mutate) {
        Params p = reference_params();
        mutate(p);
        return validate(p);
    };
    EXPECT_EQ(with([](Params& p) { p.inertia_kg_m2 = 0.0; }), ParamError::kInertiaNotPositive);
    EXPECT_EQ(with([](Params& p) { p.inertia_kg_m2 = std::nan(""); }), ParamError::kNotFinite);
    EXPECT_EQ(with([](Params& p) { p.stall_omega_rad_s = 0.0; }), ParamError::kStallNotPositive);
    EXPECT_EQ(with([](Params& p) { p.stall_omega_rad_s = p.idle_omega_rad_s; }),
              ParamError::kStallNotBelowIdle);
    EXPECT_EQ(with([](Params& p) { p.idle_omega_rad_s = p.rated_omega_rad_s; }),
              ParamError::kIdleNotBelowRated);
    EXPECT_EQ(with([](Params& p) { p.rated_omega_rad_s = p.high_idle_omega_rad_s; }),
              ParamError::kRatedNotBelowHighIdle);
    EXPECT_EQ(with([](Params& p) { p.viscous_friction_nm_s_rad = -0.1; }),
              ParamError::kFrictionNegative);
    EXPECT_EQ(with([](Params& p) { p.full_boost_pressure_pa = -1.0; }),
              ParamError::kBoostPressureNegative);
    EXPECT_EQ(with([](Params& p) { p.turbo_lag_s_per_bar = -0.1; }),
              ParamError::kTurboUpgradeNegative);
    EXPECT_EQ(with([](Params& p) { p.cylinders = -1; }), ParamError::kCylindersOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.cylinders = kMaxCylinders + 1; }),
              ParamError::kCylindersOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.cylinders = 6; }), std::nullopt);
    EXPECT_EQ(with([](Params& p) { p.full_boost_pressure_pa = std::nan(""); }),
              ParamError::kNotFinite);
    EXPECT_EQ(with([](Params& p) { p.na_torque_fraction = 0.0; }),
              ParamError::kNaTorqueFractionOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.na_torque_fraction = 1.1; }),
              ParamError::kNaTorqueFractionOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.turbo_time_constant_s = 0.0; }),
              ParamError::kTurboTimeConstantNotPositive);
    EXPECT_EQ(with([](Params& p) { p.boost_onset_omega_rad_s = p.full_boost_omega_rad_s; }),
              ParamError::kBoostRangeInvalid);
    EXPECT_EQ(with([](Params& p) {
                  p.high_idle_omega_rad_s = rpm_to_rad_s(3000.0);
                  p.max_high_idle_omega_rad_s = 0.0;
              }),
              ParamError::kTorqueCurveDoesNotCoverRange);
    EXPECT_EQ(with([](Params& p) { p.max_high_idle_omega_rad_s = rpm_to_rad_s(3000.0); }),
              ParamError::kTorqueCurveDoesNotCoverRange)
        << "the cut-off's stop past the torque curve";
    EXPECT_EQ(with([](Params& p) { p.max_high_idle_omega_rad_s = rpm_to_rad_s(2300.0); }),
              ParamError::kMaxHighIdleBelowHighIdle);
    EXPECT_EQ(with([](Params& p) { p.max_high_idle_omega_rad_s = 0.0; }), std::nullopt)
        << "no stop";
    EXPECT_EQ(with([](Params& p) {
                  p.rated_omega_rad_s = p.high_idle_omega_rad_s - 0.5 * kMinDroop_rad_s;
              }),
              ParamError::kDroopTooShort);
    EXPECT_EQ(with([](Params& p) {
                  p.rated_omega_rad_s = p.high_idle_omega_rad_s - 1.01 * kMinDroop_rad_s;
              }),
              std::nullopt)
        << "the shortest droop";
}

TEST(EngineParams, RejectsNegativeTorque) {
    const std::array<math::CurvePoint, 2> negative = {{{0.0, -1.0}, {500.0, 100.0}}};
    const auto curve = math::Curve::create(negative);
    if (!curve) {
        FAIL() << "invalid test curve";
    }
    Params p = reference_params();
    p.full_load_torque_nm = *curve;
    EXPECT_EQ(validate(p), ParamError::kTorqueCurveNegative);
}

// An engine with a 3 bar turbo that takes a bigger one.
Params turbo_engine() {
    Params p = reference_params();
    p.full_boost_pressure_pa = units::bar_to_pa(3.0);
    p.turbo_torque_gain_per_bar = 0.1;
    p.turbo_spool_omega_per_bar_rad_s = rpm_to_rad_s(100.0);
    p.turbo_lag_s_per_bar = 0.1;
    return p;
}

TEST(EngineBoost, ItsOwnPressureChangesNothing) {
    const Params p = turbo_engine();
    const std::optional<Params> same_or = with_boost_pressure(p, p.full_boost_pressure_pa);
    ASSERT_TRUE(same_or.has_value());
    const Params same = same_or.value_or(p);
    EXPECT_EQ(max_net_power_w(same), max_net_power_w(p));
    EXPECT_EQ(same.na_torque_fraction, p.na_torque_fraction);
    EXPECT_EQ(same.boost_onset_omega_rad_s, p.boost_onset_omega_rad_s);
}

// More boost: more torque at full boost by the gain per bar, the torque
// without boost the same, and the boost later and slower.
TEST(EngineBoost, MoreBoostMoreTopTorqueLaterAndSlower) {
    const Params p = turbo_engine();
    const std::optional<Params> big_or = with_boost_pressure(p, units::bar_to_pa(6.0));
    ASSERT_TRUE(big_or.has_value());
    const Params big = big_or.value_or(p);
    const double omega_rad_s = p.rated_omega_rad_s;
    const double gain = 1.0 + (3.0 * p.turbo_torque_gain_per_bar);
    EXPECT_NEAR(big.full_load_torque_nm.evaluate(omega_rad_s),
                gain * p.full_load_torque_nm.evaluate(omega_rad_s), 1e-9);
    EXPECT_NEAR(big.na_torque_fraction * big.full_load_torque_nm.evaluate(omega_rad_s),
                p.na_torque_fraction * p.full_load_torque_nm.evaluate(omega_rad_s), 1e-9);
    EXPECT_NEAR(big.boost_onset_omega_rad_s - p.boost_onset_omega_rad_s, rpm_to_rad_s(300.0), 1e-9);
    EXPECT_NEAR(big.full_boost_omega_rad_s - p.full_boost_omega_rad_s, rpm_to_rad_s(300.0), 1e-9);
    EXPECT_NEAR(big.turbo_time_constant_s - p.turbo_time_constant_s, 0.3, 1e-12);
    EXPECT_GT(max_net_power_w(big), max_net_power_w(p));
    // Measured from the turbo fitted: through 4.5 bar the spool comes as
    // late as straight from 3 bar, but the torque gain compounds.
    const std::optional<Params> half = with_boost_pressure(p, units::bar_to_pa(4.5));
    ASSERT_TRUE(half.has_value());
    const std::optional<Params> again =
        with_boost_pressure(half.value_or(p), units::bar_to_pa(6.0));
    ASSERT_TRUE(again.has_value());
    EXPECT_NEAR(again.value_or(p).boost_onset_omega_rad_s, big.boost_onset_omega_rad_s, 1e-9);
    EXPECT_NEAR(again.value_or(p).full_load_torque_nm.evaluate(omega_rad_s),
                1.15 * 1.15 * p.full_load_torque_nm.evaluate(omega_rad_s), 1e-9);
}

// On the dyno, a bigger turbo makes more torque at the top and less low
// down, where it has not spooled yet.
TEST(EngineBoost, TheDynoShowsABigTurboWeakLowDown) {
    const Params p = turbo_engine();
    const Params big = with_boost_pressure(p, units::bar_to_pa(6.0)).value_or(p);
    const double low_rad_s = p.boost_onset_omega_rad_s + rpm_to_rad_s(100.0);
    EXPECT_LT(settled_net_torque_nm(big, low_rad_s), settled_net_torque_nm(p, low_rad_s));
    EXPECT_GT(settled_net_torque_nm(big, p.rated_omega_rad_s),
              settled_net_torque_nm(p, p.rated_omega_rad_s));
    // Fully spooled, it is the full-boost curve.
    EXPECT_DOUBLE_EQ(settled_net_torque_nm(p, p.rated_omega_rad_s),
                     full_throttle_net_torque_nm(p, p.rated_omega_rad_s));
}

TEST(EngineBoost, RefusesWhatItCannotBe) {
    Params p = turbo_engine();
    EXPECT_FALSE(with_boost_pressure(p, std::nan("")).has_value());
    // So much less boost that no torque is left.
    EXPECT_FALSE(with_boost_pressure(p, units::bar_to_pa(-8.0)).has_value());
    // A turbo that changes nothing but the gauge.
    Params plain = p;
    plain.turbo_torque_gain_per_bar = 0.0;
    plain.turbo_spool_omega_per_bar_rad_s = 0.0;
    plain.turbo_lag_s_per_bar = 0.0;
    EXPECT_FALSE(with_boost_pressure(plain, units::bar_to_pa(4.0)).has_value());
    EXPECT_TRUE(with_boost_pressure(plain, p.full_boost_pressure_pa).has_value());
    // No boost pressure of its own to measure from.
    p.full_boost_pressure_pa = 0.0;
    EXPECT_FALSE(with_boost_pressure(p, units::bar_to_pa(4.0)).has_value());
}

// Full fuel starts a droop below the governor's target: at rated speed at
// full throttle, rising with the throttle.
TEST(Engine, FullFuelSpeedFollowsTheThrottle) {
    const Params params = reference_params();
    const double droop_rad_s = params.high_idle_omega_rad_s - params.rated_omega_rad_s;
    EXPECT_NEAR(full_fuel_omega_rad_s(params, 1.0), params.rated_omega_rad_s, 1e-9);
    EXPECT_NEAR(full_fuel_omega_rad_s(params, 0.0), params.idle_omega_rad_s - droop_rad_s, 1e-9);
    EXPECT_LT(full_fuel_omega_rad_s(params, 0.3), full_fuel_omega_rad_s(params, 0.6));
    // The throttle is held to its travel.
    EXPECT_EQ(full_fuel_omega_rad_s(params, 1.5), full_fuel_omega_rad_s(params, 1.0));
    EXPECT_EQ(full_fuel_omega_rad_s(params, -0.5), full_fuel_omega_rad_s(params, 0.0));
    // Just below it the governor gives full fuel, just above it less.
    const double at_rad_s = full_fuel_omega_rad_s(params, 0.5);
    State below = initial_state(params);
    below.omega_rad_s = at_rad_s - 1.0;
    EXPECT_EQ(predict(below, params, 0.5, 0.001).output.fuel, 1.0);
    State above = below;
    above.omega_rad_s = at_rad_s + 1.0;
    EXPECT_LT(predict(above, params, 0.5, 0.001).output.fuel, 1.0);
}

TEST(Engine, StartsRunningAtIdle) {
    const Params params = reference_params();
    const State state = initial_state(params);
    EXPECT_TRUE(state.running);
    EXPECT_DOUBLE_EQ(state.omega_rad_s, params.idle_omega_rad_s);
    EXPECT_DOUBLE_EQ(state.boost, 0.0);
}

TEST(Engine, HoldsIdleWithoutThrottle) {
    const Params params = reference_params();
    State state = initial_state(params);
    run(state, params, {.throttle = 0.0}, 5.0);
    const RunStats settled = run(state, params, {.throttle = 0.0}, 1.0);
    EXPECT_TRUE(state.running);
    EXPECT_LE(settled.max_omega_rad_s, params.idle_omega_rad_s);
    EXPECT_GT(settled.min_omega_rad_s,
              params.idle_omega_rad_s - (params.high_idle_omega_rad_s - params.rated_omega_rad_s));
}

// Full throttle with no load: the governor settles just below high idle,
// which it never exceeds, and does not oscillate.
TEST(Engine, GovernorHoldsHighIdleWithoutOvershoot) {
    const Params params = reference_params();
    State state = initial_state(params);
    const RunStats rev_up = run(state, params, {.throttle = 1.0}, 5.0);
    const RunStats settled = run(state, params, {.throttle = 1.0}, 1.0);
    EXPECT_LE(rev_up.max_omega_rad_s, params.high_idle_omega_rad_s);
    EXPECT_GT(settled.min_omega_rad_s, params.rated_omega_rad_s);
    EXPECT_LT(settled.max_omega_rad_s - settled.min_omega_rad_s, rpm_to_rad_s(1.0));
}

TEST(Engine, ThrottleIsClamped) {
    const Params params = reference_params();
    State full = initial_state(params);
    State over = initial_state(params);
    run(full, params, {.throttle = 1.0}, 2.0);
    run(over, params, {.throttle = 5.0}, 2.0);
    EXPECT_EQ(full.omega_rad_s, over.omega_rad_s);
}

// Governor droop: at full throttle, steady speed falls as the load rises,
// and the engine still holds above rated speed up to its rated torque. The
// load is applied after revving up: at idle, without boost, it would stall.
TEST(Engine, SteadySpeedDroopsWithLoad) {
    const Params params = reference_params();
    double previous_omega_rad_s = std::numeric_limits<double>::infinity();
    for (const double load_nm : {0.0, 50.0, 100.0, 200.0, 280.0}) {
        State state = initial_state(params);
        run(state, params, {.throttle = 1.0}, 3.0);
        run(state, params, {.throttle = 1.0, .load_torque_nm = load_nm}, 10.0);
        EXPECT_TRUE(state.running) << "load " << load_nm;
        EXPECT_LT(state.omega_rad_s, previous_omega_rad_s) << "load " << load_nm;
        EXPECT_GT(state.omega_rad_s, params.rated_omega_rad_s) << "load " << load_nm;
        previous_omega_rad_s = state.omega_rad_s;
    }
}

// Above rated torque the engine lugs down the torque curve, and holds where
// the falling curve meets the load (torque backup).
TEST(Engine, LugsDownBelowRatedSpeedUnderHeavyLoad) {
    const Params params = reference_params();
    State state = initial_state(params);
    run(state, params, {.throttle = 1.0}, 3.0);
    const double load_nm = 0.84 * params.full_load_torque_nm.max_y();
    run(state, params, {.throttle = 1.0, .load_torque_nm = load_nm}, 10.0);
    EXPECT_TRUE(state.running);
    EXPECT_LT(state.omega_rad_s, params.rated_omega_rad_s);
    EXPECT_GT(state.omega_rad_s, rpm_to_rad_s(1400.0));
}

TEST(Engine, StallsWhenLoadedAtIdle) {
    const Params params = reference_params();
    State state = initial_state(params);
    run(state, params, {.throttle = 1.0, .load_torque_nm = 250.0}, 2.0);
    EXPECT_FALSE(state.running);
}

TEST(Engine, StallsUnderOverloadAndStaysStalled) {
    const Params params = reference_params();
    State state = initial_state(params);
    run(state, params, {.throttle = 1.0}, 3.0);
    const double overload_nm = 1.2 * params.full_load_torque_nm.max_y();
    run(state, params, {.throttle = 1.0, .load_torque_nm = overload_nm}, 5.0);
    EXPECT_FALSE(state.running);

    const Output out = step(state, params, {.throttle = 1.0}, kDt_s);
    EXPECT_DOUBLE_EQ(out.fuel, 0.0);
    EXPECT_DOUBLE_EQ(out.combustion_torque_nm, 0.0);
}

// A stopped engine only loses speed, comes to rest, and never turns backwards.
TEST(Engine, CoastsDownToRestWhenStopped) {
    const Params params = reference_params();
    State state{.omega_rad_s = rpm_to_rad_s(2000.0), .boost = 0.0, .running = false};
    double previous_omega_rad_s = state.omega_rad_s;
    for (int i = 0; i < 60'000; ++i) {
        step(state, params, {}, kDt_s);
        ASSERT_LE(state.omega_rad_s, previous_omega_rad_s);
        ASSERT_GE(state.omega_rad_s, 0.0);
        previous_omega_rad_s = state.omega_rad_s;
    }
    EXPECT_DOUBLE_EQ(state.omega_rad_s, 0.0);
}

// Turbo lag in isolation: hold the speed with a huge inertia and check the
// first-order response, boost reaching ~63 % after one time constant.
TEST(Engine, TurboSpoolsUpWithFirstOrderLag) {
    Params params = reference_params();
    params.inertia_kg_m2 = 1e12;
    State state{.omega_rad_s = rpm_to_rad_s(1800.0), .boost = 0.0, .running = true};

    double previous_torque_nm = 0.0;
    const auto steps = static_cast<int>(std::lround(params.turbo_time_constant_s / kDt_s));
    for (int i = 0; i < steps; ++i) {
        const Output out = step(state, params, {.throttle = 1.0}, kDt_s);
        ASSERT_GE(out.combustion_torque_nm, previous_torque_nm);
        previous_torque_nm = out.combustion_torque_nm;
    }
    EXPECT_NEAR(state.boost, 1.0 - std::exp(-1.0), 0.005);
}

TEST(Engine, NoBoostBelowOnsetSpeed) {
    Params params = reference_params();
    params.inertia_kg_m2 = 1e12;
    State state{.omega_rad_s = rpm_to_rad_s(900.0), .boost = 0.0, .running = true};
    run(state, params, {.throttle = 1.0}, 5.0);
    EXPECT_DOUBLE_EQ(state.boost, 0.0);
}

// Without boost the engine makes exactly the naturally aspirated fraction of
// its full-load torque.
TEST(Engine, TorqueWithoutBoostIsNaturallyAspiratedFraction) {
    const Params params = reference_params();
    State state{.omega_rad_s = rpm_to_rad_s(900.0), .boost = 0.0, .running = true};
    const Output out = step(state, params, {.throttle = 1.0}, kDt_s);
    EXPECT_DOUBLE_EQ(out.fuel, 1.0);
    EXPECT_DOUBLE_EQ(
        out.combustion_torque_nm,
        params.na_torque_fraction * params.full_load_torque_nm.evaluate(rpm_to_rad_s(900.0)));
}

// When the driveline drives the engine above its governed speed, the governor
// cuts fuel completely.
TEST(Engine, CutsFuelWhenOverrun) {
    const Params params = reference_params();
    State state{.omega_rad_s = params.high_idle_omega_rad_s + 1.0, .boost = 1.0, .running = true};
    const Output out = step(state, params, {.throttle = 1.0, .load_torque_nm = -500.0}, kDt_s);
    EXPECT_DOUBLE_EQ(out.fuel, 0.0);
    EXPECT_DOUBLE_EQ(out.combustion_torque_nm, 0.0);
}

// The decaying turbo lag must settle at exactly zero instead of sliding into
// subnormal numbers, which are very slow on many CPUs.
TEST(Engine, BoostDecaysToExactlyZero) {
    const Params params = reference_params();
    State state{.omega_rad_s = 0.0, .boost = 1.0, .running = false};
    for (int i = 0; i < 1'000'000; ++i) {
        step(state, params, {}, kDt_s);
        ASSERT_NE(std::fpclassify(state.boost), FP_SUBNORMAL) << "step " << i;
    }
    EXPECT_EQ(state.boost, 0.0);
}

TEST(Engine, PredictDoesNotChangeState) {
    const Params params = reference_params();
    const State before{.omega_rad_s = rpm_to_rad_s(1500.0), .boost = 0.3, .running = true};
    const State state = before;
    static_cast<void>(predict(state, params, 1.0, kDt_s));
    EXPECT_EQ(state.omega_rad_s, before.omega_rad_s);
    EXPECT_EQ(state.boost, before.boost);
}

// The linear speed prediction a coupling solves against must match what
// advance() then does for any load torque.
TEST(Engine, ShaftPredictionMatchesAdvance) {
    const Params params = reference_params();
    const State start{.omega_rad_s = rpm_to_rad_s(1500.0), .boost = 0.3, .running = true};
    const Prediction p = predict(start, params, 0.7, kDt_s);
    const coupling::ShaftPrediction shaft = shaft_prediction(p);
    for (const double load_nm : {-300.0, 0.0, 150.0, 600.0}) {
        State state = start;
        advance(state, params, p, load_nm);
        const double predicted_rad_s =
            shaft.free_omega_next_rad_s + shaft.omega_per_torque * -load_nm;
        EXPECT_NEAR(state.omega_rad_s, predicted_rad_s, 1e-12) << "load " << load_nm;
    }
    EXPECT_GT(shaft.omega_per_torque, 0.0);
}

TEST(Engine, StepEqualsPredictThenAdvance) {
    const Params params = reference_params();
    State stepped{.omega_rad_s = rpm_to_rad_s(1500.0), .boost = 0.3, .running = true};
    State split = stepped;
    const Output out = step(stepped, params, {.throttle = 0.7, .load_torque_nm = 120.0}, kDt_s);
    const Prediction p = predict(split, params, 0.7, kDt_s);
    advance(split, params, p, 120.0);
    EXPECT_EQ(stepped.omega_rad_s, split.omega_rad_s);
    EXPECT_EQ(stepped.boost, split.boost);
    EXPECT_EQ(out.combustion_torque_nm, p.output.combustion_torque_nm);
}

// Net shaft power at full throttle and full boost, by brute force.
double net_power_w(const Params& params, double omega_rad_s) {
    const double fuel = std::clamp((params.high_idle_omega_rad_s - omega_rad_s) /
                                       (params.high_idle_omega_rad_s - params.rated_omega_rad_s),
                                   0.0, 1.0);
    const double torque_nm = fuel * params.full_load_torque_nm.evaluate(omega_rad_s) -
                             params.friction_torque_nm -
                             params.viscous_friction_nm_s_rad * omega_rad_s;
    return torque_nm * omega_rad_s;
}

TEST(Engine, MaxNetPowerIsThePeakOfTheFullLoadCurve) {
    const Params params = reference_params();
    double brute_force_w = 0.0;
    for (int rpm = 800; rpm <= 2400; ++rpm) {
        brute_force_w = std::max(brute_force_w, net_power_w(params, rpm_to_rad_s(rpm)));
    }
    EXPECT_GE(max_net_power_w(params), brute_force_w);
    EXPECT_NEAR(max_net_power_w(params), brute_force_w, 1e-4 * brute_force_w);
    // Above rated speed the governor takes fuel away: no power at high idle.
    EXPECT_LT(net_power_w(params, params.high_idle_omega_rad_s), 0.0);
}

// The dynamometer's curve the garage draws is the one the peak is taken
// from: full fuel up to the rated speed, the governor's droop above it.
TEST(Engine, FullThrottleNetTorqueIsTheDynoCurve) {
    const Params params = reference_params();
    for (const int rpm : {900, 1500, 2100, 2300, 2400}) {
        const double omega_rad_s = rpm_to_rad_s(rpm);
        EXPECT_NEAR(full_throttle_net_torque_nm(params, omega_rad_s) * omega_rad_s,
                    net_power_w(params, omega_rad_s), 1e-9)
            << rpm << " rpm";
    }
    EXPECT_LT(full_throttle_net_torque_nm(params, params.high_idle_omega_rad_s), 0.0);
}

// The settled dyno's peak is its curve's highest power, and a wastegate's cap
// lowers both.
TEST(EngineBoost, TheSettledPeakIsThePeakOfItsCurve) {
    const Params open = turbo_engine();
    Params capped = open;
    capped.boost_cap_pa = 0.6 * open.full_boost_pressure_pa;
    for (const Params& p : {open, capped}) {
        double curve_w = 0.0;
        for (int rpm = 800; rpm <= 2400; ++rpm) {
            const double rad_s = rpm_to_rad_s(rpm);
            curve_w = std::max(curve_w, settled_net_torque_nm(p, rad_s) * rad_s);
        }
        EXPECT_NEAR(max_settled_net_power_w(p), curve_w, 1e-3 * curve_w);
    }
    EXPECT_LT(max_settled_net_power_w(capped), max_settled_net_power_w(open));
}

// Power scales with torque when there is no friction.
TEST(Engine, MaxNetPowerScalesWithTorque) {
    Params params = reference_params();
    params.friction_torque_nm = 0.0;
    params.viscous_friction_nm_s_rad = 0.0;
    const double base_w = max_net_power_w(params);
    std::vector<math::CurvePoint> doubled;
    for (const math::CurvePoint& point : params.full_load_torque_nm.points()) {
        doubled.push_back({.x = point.x, .y = 2.0 * point.y});
    }
    const auto curve = math::Curve::create(doubled);
    ASSERT_TRUE(curve.has_value());
    params.full_load_torque_nm = curve.value_or(params.full_load_torque_nm);
    EXPECT_DOUBLE_EQ(max_net_power_w(params), 2.0 * base_w);
}

// Combustion less friction, at the flywheel; holding back, it is negative.
TEST(Engine, OutputPowerIsNetOfFriction) {
    const Output pulling{.combustion_torque_nm = 500.0, .friction_torque_nm = 100.0};
    EXPECT_DOUBLE_EQ(output_power_w(pulling, 200.0), 80'000.0);
    const Output braking{.combustion_torque_nm = 0.0, .friction_torque_nm = 100.0};
    EXPECT_DOUBLE_EQ(output_power_w(braking, 200.0), -20'000.0);
}

// A governor set higher (the garage's): full fuel up to a higher speed and
// the high idle moved with it, the droop and the torque curve kept. Under
// a load the engine holds a higher speed, giving the same torque there.
TEST(Engine, AGovernorSetHigherHoldsAHigherSpeed) {
    const Params stock = reference_params();
    const std::optional<Params> raised = with_rated_speed(stock, rpm_to_rad_s(2500.0));
    ASSERT_TRUE(raised.has_value());
    const Params& p = raised.value_or(stock);
    EXPECT_EQ(p.rated_omega_rad_s, rpm_to_rad_s(2500.0));
    EXPECT_DOUBLE_EQ(p.high_idle_omega_rad_s - p.rated_omega_rad_s,
                     stock.high_idle_omega_rad_s - stock.rated_omega_rad_s);
    EXPECT_EQ(p.full_load_torque_nm.points().size(), stock.full_load_torque_nm.points().size());
    EXPECT_EQ(with_rated_speed(stock, stock.rated_omega_rad_s).value_or(p).high_idle_omega_rad_s,
              stock.high_idle_omega_rad_s);

    constexpr double kLoad_nm = 200.0;
    State held = initial_state(stock);
    State faster = initial_state(p);
    run(held, stock, {.throttle = 1.0}, 3.0);
    run(faster, p, {.throttle = 1.0}, 3.0);
    run(held, stock, {.throttle = 1.0, .load_torque_nm = kLoad_nm}, 10.0);
    run(faster, p, {.throttle = 1.0, .load_torque_nm = kLoad_nm}, 10.0);
    EXPECT_GT(faster.omega_rad_s, held.omega_rad_s + rpm_to_rad_s(250.0));
    // About the same power at the higher speed: within 10 % of the peak.
    EXPECT_GT(max_net_power_w(p), 0.9 * max_net_power_w(stock));
}

// Turned up past where its cut-off reaches the stop (the class's 2700 rpm),
// the cut-off stays there and the droop shortens: a pulling governor. Under
// a load the engine then runs on full fuel to just below the limit, and
// the moment the load eases (the tires spinning up) it runs into it.
TEST(Engine, APullingGovernorRunsUpToItsStop) {
    const Params stock = reference_params();
    const std::optional<Params> pulling = with_rated_speed(stock, rpm_to_rad_s(2650.0));
    ASSERT_TRUE(pulling.has_value());
    const Params& p = pulling.value_or(stock);
    EXPECT_EQ(p.rated_omega_rad_s, rpm_to_rad_s(2650.0));
    EXPECT_EQ(p.high_idle_omega_rad_s, stock.max_high_idle_omega_rad_s);
    EXPECT_EQ(p.max_high_idle_omega_rad_s, stock.max_high_idle_omega_rad_s);

    // Full fuel to the rated speed, none at the cut-off.
    EXPECT_GT(full_throttle_net_torque_nm(p, rpm_to_rad_s(2640.0)),
              0.95 * (p.full_load_torque_nm.evaluate(rpm_to_rad_s(2640.0)) - p.friction_torque_nm -
                      p.viscous_friction_nm_s_rad * rpm_to_rad_s(2640.0)));
    EXPECT_LT(full_throttle_net_torque_nm(p, p.high_idle_omega_rad_s), 0.0);

    // A load the farm governor holds well below the limit, the pulling one
    // within 60 rpm of it, and never past it.
    constexpr double kLoad_nm = 150.0;
    State farm = initial_state(stock);
    State pulling_state = initial_state(p);
    run(farm, stock, {.throttle = 1.0}, 3.0);
    run(pulling_state, p, {.throttle = 1.0}, 3.0);
    run(farm, stock, {.throttle = 1.0, .load_torque_nm = kLoad_nm}, 10.0);
    const RunStats loaded =
        run(pulling_state, p, {.throttle = 1.0, .load_torque_nm = kLoad_nm}, 10.0);
    EXPECT_LT(farm.omega_rad_s, rpm_to_rad_s(2450.0));
    EXPECT_GT(pulling_state.omega_rad_s, rpm_to_rad_s(2640.0));
    EXPECT_LE(loaded.max_omega_rad_s, p.high_idle_omega_rad_s);

    // At or past the stop, or so close below it that the droop would be
    // too short to govern steadily, there is no governor.
    EXPECT_FALSE(with_rated_speed(stock, stock.max_high_idle_omega_rad_s).has_value());
    EXPECT_FALSE(with_rated_speed(stock, stock.max_high_idle_omega_rad_s - 0.5 * kMinDroop_rad_s)
                     .has_value());
    EXPECT_TRUE(with_rated_speed(stock, stock.max_high_idle_omega_rad_s - 1.01 * kMinDroop_rad_s)
                    .has_value());

    // The droop kept is the engine's own: turned up to the stop and back
    // down, the cut-off does not come back to where it was. Callers apply
    // it to the reference engine.
    const std::optional<Params> back = with_rated_speed(p, stock.rated_omega_rad_s);
    ASSERT_TRUE(back.has_value());
    EXPECT_LT(back.value_or(p).high_idle_omega_rad_s, stock.high_idle_omega_rad_s);
}

// Beyond what the torque curve covers, or not above idle, it is no engine.
TEST(Engine, AGovernorNeedsTheTorqueCurve) {
    Params stock = reference_params();
    stock.max_high_idle_omega_rad_s = 0.0;
    EXPECT_FALSE(with_rated_speed(stock, stock.full_load_torque_nm.max_x()).has_value());
    EXPECT_FALSE(with_rated_speed(stock, stock.idle_omega_rad_s).has_value());
    EXPECT_FALSE(with_rated_speed(stock, std::numeric_limits<double>::quiet_NaN()).has_value());
}

}  // namespace
}  // namespace tp::engine
