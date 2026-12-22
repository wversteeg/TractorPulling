#include "tp/core/vehicle/tuning.hpp"

#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <cmath>

#include "reference_vehicle.hpp"

namespace tp::vehicle {
namespace {

using testing::reference_params;

// As built, the tuned tractor is the tractor, bit for bit: an untuned
// puller's runs keep their hashes.
TEST(Tuning, AsBuiltIsTheTractor) {
    const Params params = reference_params();
    const Tuning built = as_built(params);
    EXPECT_EQ(built.ballast_position, params.chassis.ballast.position);
    EXPECT_EQ(built.rear_tire_pressure_bar, params.rear_tire.pressure.reference_bar);
    const Params same = tuned(params, built);
    EXPECT_EQ(same.chassis.cg_ahead_of_rear_axle_m, params.chassis.cg_ahead_of_rear_axle_m);
    EXPECT_EQ(same.chassis.pitch_inertia_kg_m2, params.chassis.pitch_inertia_kg_m2);
    EXPECT_EQ(same.rear_tire.size.deflection_m, params.rear_tire.size.deflection_m);
    EXPECT_EQ(same.rear_tire.traction.limit, params.rear_tire.traction.limit);
}

// Both settings reach the tractor, and only the rear tires' pressure
// changes: the front tires keep theirs. The tuned tractor is valid.
TEST(Tuning, SetsTheBallastAndTheRearTires) {
    const Params params = reference_params();
    const Params set = tuned(
        params, {.ballast_position = 0.0, .rear_tire_pressure_bar = 0.7, .hitch_height_m = 0.0});
    EXPECT_GT(set.chassis.cg_ahead_of_rear_axle_m, 0.0);
    EXPECT_LT(set.chassis.cg_ahead_of_rear_axle_m, params.chassis.cg_ahead_of_rear_axle_m);
    EXPECT_GT(set.rear_tire.size.deflection_m, params.rear_tire.size.deflection_m);
    EXPECT_EQ(set.front_tire.deflection_m, params.front_tire.deflection_m);
    EXPECT_EQ(validate(set), std::nullopt);
    EXPECT_TRUE(Model::create(set).has_value());
}

// An adjustable hitch is set within its holes, the lowest to the top one
// the tractor is built with; 0 or nonsense keeps the top hole, and a fixed
// hitch stays where it is.
TEST(Tuning, SetsTheHitchWithinItsHoles) {
    Params params = reference_params();
    const double top_m = params.chassis.hitch_height_m;
    const auto hitch_m = [&](double wanted_m) {
        Tuning tuning = as_built(params);
        tuning.hitch_height_m = wanted_m;
        return tuned(params, tuning).chassis.hitch_height_m;
    };
    EXPECT_EQ(hitch_m(top_m - 0.05), top_m) << "a fixed hitch";
    params.chassis.hitch_min_height_m = top_m - 0.1;
    EXPECT_EQ(as_built(params).hitch_height_m, top_m);
    EXPECT_EQ(hitch_m(top_m - 0.05), top_m - 0.05);
    EXPECT_EQ(hitch_m(top_m - 0.3), top_m - 0.1);
    EXPECT_EQ(hitch_m(top_m + 0.5), top_m);
    EXPECT_EQ(hitch_m(0.0), top_m);
    EXPECT_EQ(hitch_m(std::nan("")), top_m);
    Tuning low = as_built(params);
    low.hitch_height_m = top_m - 0.1;
    EXPECT_EQ(validate(tuned(params, low)), std::nullopt);
}

// A hitch set in the top hole is kept as the top hole (0), so a higher
// drawbar bought later raises it; one set lower stays where it was set.
TEST(Tuning, AHitchInTheTopHoleFollowsAHigherDrawbar) {
    Params stock = reference_params();
    stock.chassis.hitch_min_height_m = 0.30;
    stock.chassis.hitch_height_m = 0.40;
    Params raised = stock;
    raised.chassis.hitch_height_m = 0.50;
    Tuning top = as_built(stock);
    top.hitch_height_m = hitch_setting(stock, 0.40);
    EXPECT_EQ(top.hitch_height_m, 0.0);
    EXPECT_EQ(tuned(raised, top).chassis.hitch_height_m, 0.50);
    Tuning low = as_built(stock);
    low.hitch_height_m = hitch_setting(stock, 0.34);
    EXPECT_EQ(low.hitch_height_m, 0.34);
    EXPECT_EQ(tuned(raised, low).chassis.hitch_height_m, 0.34);
    EXPECT_EQ(hitch_setting(stock, 0.0), 0.0);
    EXPECT_EQ(hitch_setting(stock, -1.0), 0.0);
    EXPECT_EQ(hitch_setting(stock, std::nan("")), 0.0);
}

// A tractor whose engine has every setting: a turbo of 3 bar, a charge air
// model and the ranges.
Params with_engine_settings() {
    Params params = reference_params();
    params.engine.full_boost_pressure_pa = units::bar_to_pa(3.0);
    params.engine.charge_air = engine::ChargeAir{.ambient_k = 293.15,
                                                 .atmosphere_pa = 101325.0,
                                                 .compressor_efficiency = 0.72,
                                                 .cooler_effectiveness = 0.75,
                                                 .core_soak_share = 0.15,
                                                 .core_time_constant_s = 15.0,
                                                 .water_kg_s = 0.010,
                                                 .displacement_m3 = 4.4e-3,
                                                 .volumetric_efficiency = 0.9,
                                                 .water_cooling_max_k = 30.0,
                                                 .drowned_torque_per_water = 4.0};
    params.engine.settings = {
        .fuel_curve_tilt = 0.15, .wastegate_range = 0.4, .water_max_kg_s = 0.030};
    return params;
}

// The engine's settings reach the engine, each held to its range; as
// built (0) each leaves it as it comes, and an engine without a setting
// ignores it.
TEST(Tuning, SetsTheEngineWithinItsRanges) {
    const Params params = with_engine_settings();
    ASSERT_EQ(validate(params), std::nullopt);
    const Tuning built = as_built(params);
    EXPECT_EQ(built.fuel_curve, 0.0);
    EXPECT_EQ(built.wastegate, 0.0);
    EXPECT_EQ(built.water, 0.0);
    const Params same = tuned(params, built);
    EXPECT_EQ(same.engine.boost_cap_pa, 0.0);
    EXPECT_EQ(same.engine.charge_air.value_or(engine::ChargeAir{}).water_kg_s, 0.010);
    EXPECT_EQ(same.engine.full_load_torque_nm.max_y(), params.engine.full_load_torque_nm.max_y());

    Tuning set = built;
    set.fuel_curve = 1.0;
    set.wastegate = 0.5;
    set.water = 0.5;
    const Params on = tuned(params, set);
    EXPECT_NE(on.engine.full_load_torque_nm.max_y(), params.engine.full_load_torque_nm.max_y());
    EXPECT_DOUBLE_EQ(on.engine.boost_cap_pa, units::bar_to_pa(3.0 * 0.8));
    EXPECT_DOUBLE_EQ(on.engine.charge_air.value_or(engine::ChargeAir{}).water_kg_s, 0.020)
        << "halfway from its own 10 g/s to the pump's 30";
    EXPECT_EQ(validate(on), std::nullopt);

    Tuning beyond = built;
    beyond.wastegate = 2.0;
    beyond.water = 2.0;
    const Params held = tuned(params, beyond);
    EXPECT_DOUBLE_EQ(held.engine.boost_cap_pa, units::bar_to_pa(3.0 * 0.6));
    EXPECT_EQ(held.engine.charge_air.value_or(engine::ChargeAir{}).water_kg_s, 0.030);

    const Params plain = reference_params();
    const Params ignored = tuned(plain, set);
    EXPECT_EQ(ignored.engine.boost_cap_pa, 0.0);
    EXPECT_EQ(ignored.engine.full_load_torque_nm.max_y(), plain.engine.full_load_torque_nm.max_y());
}

// The water rises from the engine's own flow to the pump's most, and a
// pump's most is never below the engine's own flow.
TEST(Tuning, TheWaterRisesFromTheEnginesOwnFlow) {
    Params params = with_engine_settings();
    double last_kg_s = 0.0;
    for (const double share : {0.0, 0.05, 0.5, 1.0}) {
        const double flow_kg_s = water_flow_kg_s(params.engine, share);
        EXPECT_GE(flow_kg_s, 0.010) << share;
        EXPECT_GE(flow_kg_s, last_kg_s) << share;
        last_kg_s = flow_kg_s;
    }
    EXPECT_DOUBLE_EQ(last_kg_s, 0.030);
    params.engine.settings.water_max_kg_s = 0.005;
    EXPECT_NE(validate(params), std::nullopt);
}

// The settings are shares, so they go with the turbo and the pump: a
// bigger turbo keeps the wastegate's share of its own boost.
TEST(Tuning, TheEngineSettingsGoWithTheTurboAndPump) {
    Params params = with_engine_settings();
    Tuning set = as_built(params);
    set.wastegate = 1.0;
    set.water = 1.0;
    params.engine.full_boost_pressure_pa = units::bar_to_pa(5.0);
    params.engine.settings.water_max_kg_s = 0.040;
    const Params bigger = tuned(params, set);
    EXPECT_DOUBLE_EQ(bigger.engine.boost_cap_pa, units::bar_to_pa(5.0 * 0.6));
    EXPECT_DOUBLE_EQ(bigger.engine.charge_air.value_or(engine::ChargeAir{}).water_kg_s, 0.040);
}

// The custom map raises the engine's torque by its share of the most the
// garage's map adds, held to the sharpest, and marks the engine for the
// wear; an engine without one ignores it.
TEST(Tuning, TheCustomMapRaisesTheTorque) {
    Params params = with_engine_settings();
    params.engine.settings.map_torque_gain = 0.10;
    ASSERT_EQ(validate(params), std::nullopt);
    Tuning set = as_built(params);
    EXPECT_EQ(set.map, 0.0);
    const double own_nm = params.engine.full_load_torque_nm.max_y();
    EXPECT_EQ(tuned(params, set).engine.full_load_torque_nm.max_y(), own_nm);
    set.map = 0.5;
    const Params half = tuned(params, set);
    EXPECT_NEAR(half.engine.full_load_torque_nm.max_y(), own_nm * 1.05, 1e-9);
    EXPECT_EQ(half.engine.map, 0.5);
    set.map = 2.0;
    EXPECT_EQ(tuned(params, set).engine.map, 1.0);
    params.engine.settings.map_torque_gain = 0.0;
    EXPECT_EQ(tuned(params, set).engine.map, 0.0);
    EXPECT_EQ(tuned(params, set).engine.full_load_torque_nm.max_y(), own_nm);
}

// On methanol the puller sets the mixture from the engine's own, rich, to
// the leanest it goes, held to that range.
TEST(Tuning, TheMixtureRunsFromItsOwnToTheLeanest) {
    Params params = with_engine_settings();
    params.engine.settings.water_max_kg_s = 0.0;
    engine::ChargeAir air = params.engine.charge_air.value_or(engine::ChargeAir{});
    air.water_kg_s = 0.0;
    air.methanol = engine::Methanol{.fuel_per_air = 0.30,
                                    .curve_fuel_per_air = 0.30,
                                    .best_fuel_per_air = 0.20,
                                    .burn_loss = 0.75,
                                    .evaporating_share = 0.8};
    params.engine.charge_air = air;
    const auto set_to = [&params](double share) {
        Tuning set = as_built(params);
        set.mixture = share;
        return tuned(params, set)
            .engine.charge_air.value_or(engine::ChargeAir{})
            .methanol.value_or(engine::Methanol{});
    };
    ASSERT_EQ(validate(params), std::nullopt);
    EXPECT_EQ(set_to(1.0).fuel_per_air, 0.30) << "not adjustable";
    params.engine.settings.leanest_fuel_per_air = 0.20;
    ASSERT_EQ(validate(params), std::nullopt);
    EXPECT_EQ(set_to(0.0).fuel_per_air, 0.30);
    EXPECT_NEAR(set_to(0.5).fuel_per_air, 0.25, 1e-12);
    EXPECT_EQ(set_to(0.5).curve_fuel_per_air, 0.30) << "the curve stays its own mixture's";
    EXPECT_NEAR(set_to(2.0).fuel_per_air, 0.20, 1e-12);
    EXPECT_EQ(set_to(std::nan("")).fuel_per_air, 0.30);
}

}  // namespace
}  // namespace tp::vehicle
