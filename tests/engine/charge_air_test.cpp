#include "tp/core/engine/engine.hpp"
#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <optional>

#include "reference_engine.hpp"

namespace tp::engine {
namespace {

using testing::reference_params;
using units::rpm_to_rad_s;

constexpr double kDt_s = 0.001;
constexpr double kAmbient_k = 293.15;
constexpr double kAtmosphere_pa = 101325.0;
// The most the evaporating water cools the air, and the right water: all
// of it evaporating.
constexpr double kCooling_k = 30.0;
constexpr double kRightWater = 1.0;

ChargeAir charge_air() {
    return {.ambient_k = kAmbient_k,
            .atmosphere_pa = kAtmosphere_pa,
            .compressor_efficiency = 0.75,
            .cooler_effectiveness = 0.75,
            .core_soak_share = 0.3,
            .core_time_constant_s = 10.0,
            .water_share = kRightWater,
            .water_cooling_max_k = kCooling_k,
            .drowned_torque_per_water = 5.0};
}

Params with_charge_air(const ChargeAir& c = charge_air()) {
    Params p = reference_params();
    p.full_boost_pressure_pa = units::bar_to_pa(3.0);
    p.charge_air = c;
    return p;
}

// Held at a speed (an engine of huge inertia), full throttle, for `s`
// seconds; the last step's output.
Output run_at(const Params& p, State& state, double rpm, double s) {
    state.omega_rad_s = rpm_to_rad_s(rpm);
    Output out;
    for (int i = 0; i < static_cast<int>(std::lround(s / kDt_s)); ++i) {
        out = step(state, p, {.throttle = 1.0}, kDt_s);
        state.omega_rad_s = rpm_to_rad_s(rpm);
    }
    return out;
}

TEST(ChargeAir, IsValidatedWithTheBoostItNeeds) {
    EXPECT_EQ(validate(with_charge_air()), std::nullopt);
    Params no_pressure = with_charge_air();
    no_pressure.full_boost_pressure_pa = 0.0;
    EXPECT_EQ(validate(no_pressure), ParamError::kChargeAirInvalid);
    // Each a charge air with one value out of its range.
    const auto spoilt = [](int which) {
        ChargeAir c = charge_air();
        switch (which) {
            case 0:
                c.compressor_efficiency = 0.0;
                break;
            case 1:
                c.cooler_effectiveness = 1.5;
                break;
            case 2:
                c.core_time_constant_s = 0.0;
                break;
            case 3:
                c.water_share = -0.01;
                break;
            case 4:
                c.water_cooling_max_k = 400.0;
                break;
            default:
                c.ambient_k = std::numeric_limits<double>::quiet_NaN();
                break;
        }
        return c;
    };
    constexpr int kSpoilt = 6;
    for (int which = 0; which < kSpoilt; ++which) {
        EXPECT_EQ(validate(with_charge_air(spoilt(which))), ParamError::kChargeAirInvalid) << which;
    }
}

// The compressor heats the air the more it boosts it, by the ideal gas's
// isentropic rise over its efficiency: at a pressure ratio of 4 the air
// leaves at (4^(2/7) - 1) / 0.75 more than it came in.
TEST(ChargeAir, TheCompressorHeatsTheAirWithTheBoost) {
    ChargeAir dry = charge_air();
    dry.water_share = 0.0;
    const ChargeAirAt at4 = charge_air_at(dry, 4.0, kAmbient_k);
    EXPECT_NEAR(at4.compressor_out_k,
                kAmbient_k * (1.0 + ((std::pow(4.0, 2.0 / 7.0) - 1.0) / 0.75)), 1e-9);
    EXPECT_DOUBLE_EQ(charge_air_at(dry, 1.0, kAmbient_k).compressor_out_k, kAmbient_k);
    double last_k = 0.0;
    // Pressure ratios 1 to 9 in halves.
    constexpr int kRatios = 17;
    for (int i = 0; i < kRatios; ++i) {
        const double ratio = 1.0 + (0.5 * i);
        const double out_k = charge_air_at(dry, ratio, kAmbient_k).compressor_out_k;
        EXPECT_GT(out_k, last_k) << ratio;
        last_k = out_k;
    }
}

// The water cools the compressed air, after the compression: by its share
// of the most it can, the same at any boost high enough (before the
// compression, the compression would multiply it); and never below the
// air it came in as, which with no boost it finds no hot air to evaporate
// in.
TEST(ChargeAir, TheWaterCoolsTheCompressedAir) {
    ChargeAir dry = charge_air();
    dry.water_share = 0.0;
    ChargeAir wet = charge_air();
    constexpr double kShare = 0.6;
    wet.water_share = kShare;
    for (const double ratio : {3.0, 8.0}) {
        EXPECT_NEAR(charge_air_at(wet, ratio, kAmbient_k).compressor_out_k,
                    charge_air_at(dry, ratio, kAmbient_k).compressor_out_k - (kShare * kCooling_k),
                    1e-9)
            << ratio;
    }
    ChargeAir drenched = charge_air();
    drenched.water_share = 1.0;
    for (const double ratio : {1.0, 1.05, 1.2, 2.0}) {
        EXPECT_GE(charge_air_at(drenched, ratio, kAmbient_k).compressor_out_k, kAmbient_k - 1e-9)
            << ratio;
    }
}

// At low boost the compressor hardly heats the air: the water cools it by
// no more than that, never below the ambient air, however much is injected
// (shared physics: every engine with water injection).
TEST(ChargeAir, AtLowBoostTheWaterCoolsOnlyWhatTheCompressorHeated) {
    ChargeAir dry = charge_air();
    dry.water_share = 0.0;
    for (const double share : {0.5, 1.0, 2.0}) {
        ChargeAir wet = charge_air();
        wet.water_share = share;
        EXPECT_DOUBLE_EQ(charge_air_at(wet, 1.0, kAmbient_k).compressor_out_k, kAmbient_k) << share;
        for (const double ratio : {1.02, 1.1, 1.3}) {
            const double dry_out_k = charge_air_at(dry, ratio, kAmbient_k).compressor_out_k;
            const double wet_out_k = charge_air_at(wet, ratio, kAmbient_k).compressor_out_k;
            EXPECT_GE(wet_out_k, kAmbient_k - 1e-9) << share << " " << ratio;
            EXPECT_LE(wet_out_k, dry_out_k) << share << " " << ratio;
        }
    }
}

// Water cools the air as it evaporates, to the most it can take and no
// further; past that it drowns the burn.
TEST(ChargeAir, WaterCoolsToAFloorThenDrowns) {
    ChargeAir c = charge_air();
    double last_k = std::numeric_limits<double>::infinity();
    constexpr int kTenths = 10;
    for (int i = 0; i <= kTenths; ++i) {
        const double water = kRightWater * i / kTenths;
        c.water_share = water;
        const ChargeAirAt at = charge_air_at(c, 3.0, kAmbient_k);
        EXPECT_LT(at.charge_k, last_k) << water;
        EXPECT_DOUBLE_EQ(at.drowned_share, 1.0);
        last_k = at.charge_k;
    }
    c.water_share = 2.0 * kRightWater;
    const ChargeAirAt drowned = charge_air_at(c, 3.0, kAmbient_k);
    EXPECT_NEAR(drowned.charge_k, last_k, 1e-6) << "no cooler than the floor";
    EXPECT_LT(drowned.drowned_share, 1.0);
}

// The full-load curve is the cool core's with the water right: at the
// pull's start the engine makes the torque it makes without the model.
TEST(ChargeAir, ACoolCoreAndTheRightWaterGiveTheCurvesTorque) {
    const Params plain = [] {
        Params p = with_charge_air();
        p.charge_air.reset();
        return p;
    }();
    const Params modelled = with_charge_air();
    State a = initial_state(plain);
    State b = initial_state(modelled);
    EXPECT_EQ(b.cooler_core_k, kAmbient_k);
    a.omega_rad_s = b.omega_rad_s = rpm_to_rad_s(1800.0);
    a.boost = b.boost = 1.0;
    const Prediction pa = predict(a, plain, 1.0, kDt_s);
    const Prediction pb = predict(b, modelled, 1.0, kDt_s);
    EXPECT_NEAR(pb.output.combustion_torque_nm, pa.output.combustion_torque_nm,
                1e-9 * pa.output.combustion_torque_nm);
}

// Over a long pull at full boost the core soaks up heat: the charge air
// warms, settles, and the torque falls with its density.
TEST(ChargeAir, TheCoreSoaksUpHeatAndTheTorqueFades) {
    const Params p = with_charge_air();
    State state = initial_state(p);
    // The turbo spooled up first: the boost the same early and late.
    const Output early = run_at(p, state, 1800.0, 8.0);
    const double core_early_k = state.cooler_core_k;
    const Output late = run_at(p, state, 1800.0, 20.0);
    const double core_late_k = state.cooler_core_k;
    const Output settled = run_at(p, state, 1800.0, 60.0);
    EXPECT_GT(core_early_k, kAmbient_k);
    EXPECT_GT(core_late_k, core_early_k);
    EXPECT_GT(late.charge_air_k, early.charge_air_k);
    EXPECT_LT(late.combustion_torque_nm, early.combustion_torque_nm);
    EXPECT_NEAR(settled.charge_air_k, run_at(p, state, 1800.0, 1.0).charge_air_k, 0.05)
        << "settles";
    // Density: torque in proportion to the charge air's temperature.
    EXPECT_NEAR(late.combustion_torque_nm / early.combustion_torque_nm,
                early.charge_air_k / late.charge_air_k, 1e-4);
}

// Without water the air is hotter and the engine weaker; too much water
// costs power too.
TEST(ChargeAir, TooLittleOrTooMuchWaterCostsTorque) {
    const auto torque_with = [](double water) {
        ChargeAir c = charge_air();
        c.water_share = water;
        const Params p = with_charge_air(c);
        State state = initial_state(p);
        return run_at(p, state, 1800.0, 5.0).combustion_torque_nm;
    };
    const double right = torque_with(kRightWater);
    EXPECT_LT(torque_with(0.0), right);
    EXPECT_LT(torque_with(0.5 * kRightWater), right);
    EXPECT_LT(torque_with(2.0 * kRightWater), right);
}

// The core is hashed only for an engine with the model: every other
// engine's hash is as it was.
TEST(ChargeAir, OnlyAModelledEngineHashesItsCore) {
    const Params plain = reference_params();
    hash::Fnv1a with_field;
    hash::Fnv1a without_field;
    const State s = initial_state(plain);
    hash_append(with_field, s);
    without_field.add(s.omega_rad_s);
    without_field.add(s.boost);
    without_field.add(s.running);
    EXPECT_EQ(with_field.value(), without_field.value());
    const State modelled = initial_state(with_charge_air());
    hash::Fnv1a h;
    hash_append(h, modelled);
    EXPECT_NE(h.value(), with_field.value());
}

}  // namespace
// A water-cooled intercooler: the core starts at the tank's water, colder
// than the air with ice, and warms (1 + m c_w / C) times slower: colder
// charge air, more torque at the start than the curve, and less fade.
TEST(ChargeAir, IceWaterStartsColderAndSoaksSlower) {
    ChargeAir iced = charge_air();
    iced.coolant_start_k = kAmbient_k - 18.0;
    iced.tank_water_kg = 60.0;
    iced.core_heat_capacity_j_per_k = 15000.0;
    iced.water_cooled_effectiveness = 0.85;
    const Params air = with_charge_air();
    const Params ice = with_charge_air(iced);
    EXPECT_EQ(validate(ice), std::nullopt);
    State a = initial_state(air);
    State b = initial_state(ice);
    EXPECT_EQ(b.cooler_core_k, iced.coolant_start_k);
    const Output air_early = run_at(air, a, 1800.0, 8.0);
    const Output ice_early = run_at(ice, b, 1800.0, 8.0);
    EXPECT_LT(ice_early.charge_air_k, air_early.charge_air_k);
    EXPECT_GT(ice_early.combustion_torque_nm, air_early.combustion_torque_nm);
    const double air_warmed_k = a.cooler_core_k - kAmbient_k;
    const double ice_warmed_k = b.cooler_core_k - iced.coolant_start_k;
    EXPECT_GT(air_warmed_k, 0.0);
    EXPECT_LT(ice_warmed_k, air_warmed_k / 5.0) << "the tank's water slows it";
    // Without its tank and core it is no water-cooled intercooler.
    ChargeAir no_tank = iced;
    no_tank.tank_water_kg = 0.0;
    EXPECT_EQ(validate(with_charge_air(no_tank)), ParamError::kChargeAirInvalid);
}

}  // namespace tp::engine

namespace tp::engine {
namespace {

// The fuel map holds its torque while the charge air stays below its
// limit, and gives back a share per kelvin above it; a limit far above the
// charge air changes nothing, and no derate is refused below zero.
TEST(ChargeAir, HotChargeAirMakesTheMapGiveBackTorque) {
    State free_state;
    const Output free_out = run_at(with_charge_air(), free_state, 2000.0, 1.0);
    ChargeAir high = charge_air();
    high.map_limit_k = free_out.charge_air_k + 50.0;
    high.map_derate_per_k = 0.01;
    State high_state;
    EXPECT_NEAR(run_at(with_charge_air(high), high_state, 2000.0, 1.0).combustion_torque_nm,
                free_out.combustion_torque_nm, 1e-9);
    ChargeAir low = high;
    low.map_limit_k = free_out.charge_air_k - 10.0;
    State low_state;
    const Output limited = run_at(with_charge_air(low), low_state, 2000.0, 1.0);
    EXPECT_NEAR(limited.combustion_torque_nm, 0.9 * free_out.combustion_torque_nm,
                0.01 * free_out.combustion_torque_nm);
    ChargeAir wrong = high;
    wrong.map_derate_per_k = -0.01;
    EXPECT_EQ(validate(with_charge_air(wrong)), ParamError::kChargeAirInvalid);
}

}  // namespace
}  // namespace tp::engine
