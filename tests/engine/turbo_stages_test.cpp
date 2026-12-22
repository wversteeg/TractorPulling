#include "tp/core/engine/engine.hpp"
#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>

#include "reference_engine.hpp"

namespace tp::engine {
namespace {

using testing::reference_params;
using units::rpm_to_rad_s;

constexpr double kDt_s = 0.001;
constexpr double kAtmosphere_pa = 101325.0;

// The reference engine with one 2 bar turbo.
Params one_stage() {
    Params p = reference_params();
    p.full_boost_pressure_pa = units::bar_to_pa(2.0);
    p.turbo_torque_gain_per_bar = 0.1;
    return p;
}

// The same first turbo with two more stages behind it: 3.0 × 2.0 × 1.5
// times the atmosphere at full boost, each coming in later than the last.
Params three_stages() {
    Params p = one_stage();
    const double first_ratio = 1.0 + (p.full_boost_pressure_pa / kAtmosphere_pa);
    p.later_stages = {{{.pressure_ratio = 2.0,
                        .boost_onset_omega_rad_s = rpm_to_rad_s(1100.0),
                        .full_boost_omega_rad_s = rpm_to_rad_s(1800.0),
                        .time_constant_s = 0.8},
                       {.pressure_ratio = 1.5,
                        .boost_onset_omega_rad_s = rpm_to_rad_s(1200.0),
                        .full_boost_omega_rad_s = rpm_to_rad_s(2000.0),
                        .time_constant_s = 0.8}}};
    p.later_stage_count = 2;
    // Most of its torque comes from the boost, so one stage alone still
    // makes more than none.
    p.na_torque_fraction = 0.2;
    p.full_boost_pressure_pa = ((first_ratio * 2.0 * 1.5) - 1.0) * kAtmosphere_pa;
    return p;
}

// Holds the engine at `omega_rad_s` for `time_s`, as a dynamometer would.
void hold(State& state, const Params& params, double omega_rad_s, double throttle, double time_s) {
    const auto steps = static_cast<int>(std::lround(time_s / kDt_s));
    for (int i = 0; i < steps; ++i) {
        state.omega_rad_s = omega_rad_s;
        advance(state, params, predict(state, params, throttle, kDt_s), 0.0);
    }
    state.omega_rad_s = omega_rad_s;
}

double boost_pa(const State& state, const Params& params) {
    return state.boost * params.full_boost_pressure_pa;
}

// The time to `share` of full boost held at rated speed from no boost.
double spool_time_s(const Params& params, double share) {
    State state = initial_state(params);
    constexpr int kMostSteps = 60'000;
    for (int i = 0; i < kMostSteps; ++i) {
        if (state.boost >= share) {
            return i * kDt_s;
        }
        hold(state, params, params.rated_omega_rad_s, 1.0, kDt_s);
    }
    return std::numeric_limits<double>::infinity();
}

TEST(TurboStages, TheReferenceIsValid) {
    EXPECT_EQ(validate(three_stages()), std::nullopt);
}

TEST(TurboStages, RejectsStagesThatCannotBe) {
    const auto error_with = [](auto change) {
        Params p = three_stages();
        change(p);
        return validate(p);
    };
    const auto expected = ParamError::kTurboStagesInvalid;
    EXPECT_EQ(error_with([](Params& p) { p.later_stage_count = kMaxTurboStages; }), expected);
    EXPECT_EQ(error_with([](Params& p) { p.later_stages[0].pressure_ratio = 1.0; }), expected);
    EXPECT_EQ(error_with([](Params& p) { p.later_stages[1].pressure_ratio = std::nan(""); }),
              expected);
    EXPECT_EQ(error_with([](Params& p) { p.later_stages[1].time_constant_s = 0.0; }), expected);
    EXPECT_EQ(
        error_with([](Params& p) { p.later_stages[0].boost_onset_omega_rad_s = std::nan(""); }),
        expected);
    EXPECT_EQ(error_with([](Params& p) {
                  p.later_stages[0].boost_onset_omega_rad_s =
                      p.later_stages[0].full_boost_omega_rad_s;
              }),
              expected);
    // Nothing known of the pressure, or none left for the first stage.
    EXPECT_EQ(error_with([](Params& p) { p.full_boost_pressure_pa = 0.0; }), expected);
    EXPECT_EQ(error_with([](Params& p) { p.full_boost_pressure_pa = units::bar_to_pa(1.9); }),
              expected);
}

// Held at full throttle at rated speed, every stage gets to its full boost
// and together they make the engine's.
TEST(TurboStages, TheirPressuresMultiplyToTheFullBoost) {
    const Params p = three_stages();
    State state = initial_state(p);
    hold(state, p, p.rated_omega_rad_s, 1.0, 20.0);
    EXPECT_NEAR(state.boost, 1.0, 1e-6);
    // Half the last stage's boost takes a quarter off its 1.5 times.
    State half = state;
    half.stage_boost[2] = 0.5;
    const double full_ratio = 1.0 + (p.full_boost_pressure_pa / kAtmosphere_pa);
    const double next = predict(half, p, 1.0, 1e-9).boost_next;
    EXPECT_NEAR(1.0 + (next * (full_ratio - 1.0)), full_ratio * 1.25 / 1.5, 1e-6);
}

TEST(TurboStages, ComeInOneAfterTheOther) {
    const Params p = three_stages();
    State state = initial_state(p);
    for (int i = 0; i < 3000; ++i) {
        const double before = state.boost;
        hold(state, p, p.rated_omega_rad_s, 1.0, kDt_s);
        ASSERT_GE(state.boost, before);
        ASSERT_GT(state.stage_boost[0], state.stage_boost[1]) << "step " << i;
        ASSERT_GT(state.stage_boost[1], state.stage_boost[2]) << "step " << i;
    }
    // Below its onset a stage stays at rest, though the first one boosts.
    State slow = initial_state(p);
    hold(slow, p, rpm_to_rad_s(1050.0), 1.0, 5.0);
    EXPECT_GT(slow.stage_boost[0], 0.0);
    EXPECT_EQ(slow.stage_boost[1], 0.0);
    EXPECT_EQ(slow.stage_boost[2], 0.0);
}

// A turbine's energy is the fuel burnt in the air it gets, and the stage
// before gives less of that air at part fuel: so half fuel leaves the
// stages a half, a quarter and an eighth of their boost.
TEST(TurboStages, PartFuelCostsEachLaterStageMore) {
    const Params p = three_stages();
    const double half_fuel_rad_s = (p.rated_omega_rad_s + p.high_idle_omega_rad_s) / 2.0;
    State state = initial_state(p);
    hold(state, p, half_fuel_rad_s, 1.0, 20.0);
    EXPECT_NEAR(predict(state, p, 1.0, kDt_s).output.fuel, 0.5, 1e-9);
    EXPECT_NEAR(state.stage_boost[0], 0.5, 1e-6);
    EXPECT_NEAR(state.stage_boost[1], 0.25, 1e-6);
    EXPECT_NEAR(state.stage_boost[2], 0.125, 1e-6);
}

// More stages: more pressure in the end, but a longer wait for it, from the
// start and again after the throttle was shut for a moment.
TEST(TurboStages, MakeMoreBoostLater) {
    const Params one = one_stage();
    const Params three = three_stages();
    EXPECT_GT(spool_time_s(three, 0.9), 1.5 * spool_time_s(one, 0.9));

    const auto share_after_a_lift = [](const Params& p) {
        State state = initial_state(p);
        hold(state, p, p.rated_omega_rad_s, 1.0, 20.0);
        hold(state, p, p.rated_omega_rad_s, 0.0, 0.5);
        hold(state, p, p.rated_omega_rad_s, 1.0, 0.5);
        return state.boost;
    };
    EXPECT_LT(share_after_a_lift(three), share_after_a_lift(one));

    State a = initial_state(one);
    State b = initial_state(three);
    hold(a, one, one.rated_omega_rad_s, 1.0, 20.0);
    hold(b, three, three.rated_omega_rad_s, 1.0, 20.0);
    EXPECT_GT(boost_pa(b, three), 2.0 * boost_pa(a, one));
}

// The wastegate holds the stages together to its cap, also while a late
// stage is still slowing down.
TEST(TurboStages, TheWastegateCapsThemTogether) {
    for (const double cap : {0.2, 0.5, 0.8}) {
        Params p = three_stages();
        p.boost_cap_pa = cap * p.full_boost_pressure_pa;
        State state = initial_state(p);
        for (int i = 0; i < 200; ++i) {
            hold(state, p, p.rated_omega_rad_s, i % 20 < 15 ? 1.0 : 0.0, 0.1);
            ASSERT_LE(state.boost, cap);
        }
        hold(state, p, p.rated_omega_rad_s, 1.0, 20.0);
        EXPECT_NEAR(state.boost, cap, 1e-6);
    }
}

// The dynamometer's settled torque is what the engine makes held there.
TEST(TurboStages, TheDynoHoldsTheSettledBoost) {
    const Params p = three_stages();
    for (const double rpm : {1100.0, 1500.0, 1900.0, 2200.0}) {
        const double omega_rad_s = rpm_to_rad_s(rpm);
        State state = initial_state(p);
        hold(state, p, omega_rad_s, 1.0, 30.0);
        const Output out = predict(state, p, 1.0, kDt_s).output;
        EXPECT_NEAR(out.combustion_torque_nm - out.friction_torque_nm,
                    settled_net_torque_nm(p, omega_rad_s), 0.01)
            << rpm << " rpm";
    }
}

// Stages taken off leave the first ones as they were, and the engine's
// torque without boost.
TEST(TurboStages, FewerStagesLessBoostAndTorque) {
    const Params p = three_stages();
    const double omega_rad_s = p.rated_omega_rad_s;
    double last_pa = 0.0;
    double last_nm = 0.0;
    for (std::size_t stages = 1; stages <= 3; ++stages) {
        const std::optional<Params> fitted_or = with_turbo_stages(p, stages);
        ASSERT_TRUE(fitted_or.has_value()) << stages;
        const Params fitted = fitted_or.value_or(p);
        EXPECT_EQ(validate(fitted), std::nullopt);
        EXPECT_EQ(fitted.later_stage_count, stages - 1);
        const double torque_nm = fitted.full_load_torque_nm.evaluate(omega_rad_s);
        EXPECT_GT(fitted.full_boost_pressure_pa, last_pa);
        EXPECT_GT(torque_nm, last_nm);
        EXPECT_NEAR(fitted.na_torque_fraction * torque_nm,
                    p.na_torque_fraction * p.full_load_torque_nm.evaluate(omega_rad_s), 1e-9);
        last_pa = fitted.full_boost_pressure_pa;
        last_nm = torque_nm;
    }
    EXPECT_NEAR(with_turbo_stages(p, 1).value_or(p).full_boost_pressure_pa,
                one_stage().full_boost_pressure_pa, 1e-6);
    EXPECT_FALSE(with_turbo_stages(p, 0).has_value());
    EXPECT_FALSE(with_turbo_stages(p, 4).has_value());
    Params no_gain = p;
    no_gain.turbo_torque_gain_per_bar = 0.0;
    EXPECT_FALSE(with_turbo_stages(no_gain, 1).has_value());
}

// The pressure behind each stage, for the data log: higher after each one
// and the whole boost behind the last, capped with it by the wastegate; an
// engine with one turbo has none to tell apart.
TEST(TurboStages, ThePressureBehindEachStageEndsAtTheWholeBoost) {
    Params p = three_stages();
    for (const double cap_pa : {0.0, units::bar_to_pa(4.0)}) {
        p.boost_cap_pa = cap_pa;
        State state = initial_state(p);
        for (int i = 0; i < 20; ++i) {
            hold(state, p, p.rated_omega_rad_s, 1.0, 0.2);
            const auto behind_pa = stage_pressures_pa(p, state);
            EXPECT_GT(behind_pa[0], 0.0);
            EXPECT_GE(behind_pa[1], behind_pa[0]);
            EXPECT_GE(behind_pa[2], behind_pa[1]);
            EXPECT_NEAR(behind_pa[2], boost_pa(state, p), 1.0);
        }
    }
    const Params one = one_stage();
    State state = initial_state(one);
    hold(state, one, one.rated_omega_rad_s, 1.0, 5.0);
    for (const double pa : stage_pressures_pa(one, state)) {
        EXPECT_EQ(pa, 0.0);
    }
}

// The stages are state: two engines alike but for one hash differently,
// and an engine with one turbo hashes as if there were none.
TEST(TurboStages, TheirBoostIsHashedWhereThereIsAny) {
    const auto hash_of = [](const State& s) {
        hash::Fnv1a h;
        hash_append(h, s);
        return h.value();
    };
    State a{.omega_rad_s = 200.0, .boost = 0.4, .running = true};
    hash::Fnv1a plain;
    plain.add(a.omega_rad_s);
    plain.add(a.boost);
    plain.add(a.running);
    EXPECT_EQ(hash_of(a), plain.value());
    a.stage_boost = {0.6, 0.3, 0.1};
    State b = a;
    b.stage_boost[2] = 0.2;
    EXPECT_NE(hash_of(a), hash_of(b));

    // Also while only a later stage still turns, the first at rest already.
    a.stage_boost = {0.0, 0.0, 0.1};
    b.stage_boost = {0.0, 0.0, 0.2};
    EXPECT_NE(hash_of(a), hash_of(b));

    State one = initial_state(one_stage());
    hold(one, one_stage(), one_stage().rated_omega_rad_s, 1.0, 1.0);
    EXPECT_GT(one.boost, 0.0);
    EXPECT_EQ(one.stage_boost[0], 0.0);
}

}  // namespace
}  // namespace tp::engine
