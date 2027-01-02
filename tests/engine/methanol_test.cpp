#include "tp/core/engine/engine.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <optional>

#include "reference_engine.hpp"

namespace tp::engine {
namespace {

using testing::reference_params;

constexpr double kDt_s = 0.001;
constexpr double kAmbient_k = 293.15;
constexpr double kAtmosphere_pa = 101325.0;
constexpr double kBest = 0.20;
constexpr double kOwn = 0.30;

// The reference engine on methanol at 9 bar, rich as it comes, no
// intercooler.
Params methanol_engine(double fuel_per_air = kOwn) {
    Params p = reference_params();
    p.full_boost_pressure_pa = units::bar_to_pa(9.0);
    p.charge_air = ChargeAir{.ambient_k = kAmbient_k,
                             .atmosphere_pa = kAtmosphere_pa,
                             .compressor_efficiency = 0.72,
                             .core_time_constant_s = 10.0,
                             .displacement_m3 = 4.4e-3,
                             .volumetric_efficiency = 0.9,
                             .methanol = Methanol{.fuel_per_air = fuel_per_air,
                                                  .curve_fuel_per_air = kOwn,
                                                  .best_fuel_per_air = kBest,
                                                  .burn_loss = 0.75,
                                                  .evaporating_share = 0.8}};
    return p;
}

// The step's output held at rated speed, full throttle and `boost`.
Output at_boost(const Params& p, double boost) {
    State state = initial_state(p);
    state.omega_rad_s = p.rated_omega_rad_s;
    state.boost = boost;
    return predict(state, p, 1.0, 1e-9).output;
}

TEST(Methanol, IsValidated) {
    EXPECT_EQ(validate(methanol_engine()), std::nullopt);
    const auto error_with = [](auto change) {
        Params p = methanol_engine();
        change(*p.charge_air);
        return validate(p);
    };
    const auto expected = ParamError::kChargeAirInvalid;
    EXPECT_EQ(error_with([](ChargeAir& c) { c.water_kg_s = 0.01; }), expected) << "no water";
    EXPECT_EQ(error_with([](ChargeAir& c) { c.methanol->fuel_per_air = 0.0; }), expected);
    EXPECT_EQ(error_with([](ChargeAir& c) { c.methanol->best_fuel_per_air = std::nan(""); }),
              expected);
    EXPECT_EQ(error_with([](ChargeAir& c) { c.methanol->evaporating_share = 1.1; }), expected);
    EXPECT_EQ(error_with([](ChargeAir& c) { c.methanol->burn_loss = 5.0; }), expected)
        << "no torque left at the engine's own mixture";

    Params lean = methanol_engine();
    lean.settings.leanest_fuel_per_air = 0.18;
    EXPECT_EQ(validate(lean), std::nullopt);
    lean.settings.leanest_fuel_per_air = 0.31;
    EXPECT_EQ(validate(lean), ParamError::kSettingsInvalid) << "richer than its own";
    // No burn left at a twentieth of the best mixture with this loss.
    if (lean.charge_air && lean.charge_air->methanol) {
        lean.charge_air->methanol->burn_loss = 1.2;
    }
    lean.settings.leanest_fuel_per_air = 0.01;
    EXPECT_EQ(validate(lean), ParamError::kSettingsInvalid) << "no torque at its leanest";
    EXPECT_EQ(error_with([](ChargeAir& c) {
                  c.methanol->burn_loss = 1.2;
                  c.methanol->fuel_per_air = 0.01;
              }),
              expected)
        << "no torque at the mixture set";
    Params pump = methanol_engine();
    pump.settings.water_max_kg_s = 0.02;
    EXPECT_EQ(validate(pump), ParamError::kSettingsInvalid) << "no water to set";
    Params diesel = reference_params();
    diesel.settings.leanest_fuel_per_air = 0.18;
    EXPECT_EQ(validate(diesel), ParamError::kSettingsInvalid);
}

// The fuel takes its heat of evaporation off the compressed air, whatever
// the engine's speed, and never cools it below the air it came from.
TEST(Methanol, CoolsTheChargeAirAsItEvaporates) {
    const ChargeAir c = methanol_engine().charge_air.value_or(ChargeAir{});
    const double ratio = 1.0 + (units::bar_to_pa(9.0) / kAtmosphere_pa);
    const double dry_k = kAmbient_k * (1.0 + ((std::pow(ratio, 2.0 / 7.0) - 1.0) / 0.72));
    const double cooling_k =
        0.8 * kOwn * kMethanolEvaporation_j_per_kg / kAirHeatCapacity_j_per_kg_k;
    EXPECT_NEAR(charge_air_at(c, ratio, 0.0, kAmbient_k).charge_k, dry_k - cooling_k, 1e-6);
    EXPECT_NEAR(charge_air_at(c, 1.5, 0.0, kAmbient_k).charge_k, kAmbient_k, 1e-9)
        << "little boost";
    // Far more than the most water does.
    EXPECT_GT(cooling_k, 200.0);
}

// At its own mixture the engine makes its curve's torque, at any boost.
TEST(Methanol, ItsOwnMixtureGivesItsCurve) {
    Params plain = methanol_engine();
    plain.charge_air.reset();
    for (const double boost : {0.0, 0.3, 1.0}) {
        EXPECT_NEAR(at_boost(methanol_engine(), boost).combustion_torque_nm,
                    at_boost(plain, boost).combustion_torque_nm, 1e-9)
            << boost;
    }
}

// Rich drowns the burn, lean heats the air: the most torque is in between,
// and leaner always runs hotter.
TEST(Methanol, TheBestMixtureIsBetweenRichAndLean) {
    const auto torque_nm = [](double fuel_per_air) {
        return at_boost(methanol_engine(fuel_per_air), 1.0).combustion_torque_nm;
    };
    const double between_nm = torque_nm(0.25);
    EXPECT_GT(between_nm, 1.03 * torque_nm(kOwn));
    EXPECT_GT(between_nm, 1.03 * torque_nm(0.18));
    EXPECT_LT(torque_nm(0.36), torque_nm(kOwn)) << "richer still";
    double last_k = 0.0;
    for (const double fuel_per_air : {0.32, 0.28, 0.24, 0.20, 0.16}) {
        const double charge_k = at_boost(methanol_engine(fuel_per_air), 1.0).charge_air_k;
        EXPECT_GT(charge_k, last_k) << fuel_per_air;
        last_k = charge_k;
    }
}

// The power shown for a dyno curve is that curve's own peak: a leaner mixture
// that lifts the whole curve raises it, where the full-load curve's peak
// knows nothing of the mixture.
TEST(Methanol, ThePeakPowerFollowsTheMixture) {
    const Params rich = methanol_engine();
    const Params leaner = methanol_engine(0.25);
    for (const double share : {0.7, 0.8, 0.9, 1.0}) {
        const double omega_rad_s = share * rich.rated_omega_rad_s;
        EXPECT_GT(settled_net_torque_nm(leaner, omega_rad_s),
                  settled_net_torque_nm(rich, omega_rad_s))
            << share;
    }
    EXPECT_GT(max_settled_net_power_w(leaner), 1.03 * max_settled_net_power_w(rich));
    EXPECT_DOUBLE_EQ(max_net_power_w(leaner), max_net_power_w(rich));
}

// The less boost, the less heat to take off: a mixture that burns better
// then costs nothing in the air's density.
TEST(Methanol, LittleBoostWantsItLean) {
    EXPECT_GT(at_boost(methanol_engine(kBest), 0.05).combustion_torque_nm,
              at_boost(methanol_engine(0.25), 0.05).combustion_torque_nm);
}

// Past the fuel map's limit the hot air costs torque by its rate, on top
// of the thinner air: a lean mixture passes it where the engine's own does
// not.
TEST(Methanol, ALeanMixturePassesTheMapsLimit) {
    constexpr double kDerate_per_k = 0.002;
    const auto air_k = [](double fuel_per_air) {
        return at_boost(methanol_engine(fuel_per_air), 1.0).charge_air_k;
    };
    const double limit_k = 0.5 * (air_k(kOwn) + air_k(0.20));
    // The torque with the limit over that without.
    const auto kept = [limit_k](double fuel_per_air) {
        Params p = methanol_engine(fuel_per_air);
        const double free_nm = at_boost(p, 1.0).combustion_torque_nm;
        p.charge_air->map_limit_k = limit_k;
        p.charge_air->map_derate_per_k = kDerate_per_k;
        EXPECT_EQ(validate(p), std::nullopt);
        return at_boost(p, 1.0).combustion_torque_nm / free_nm;
    };
    EXPECT_DOUBLE_EQ(kept(kOwn), 1.0);
    EXPECT_NEAR(kept(0.20), 1.0 - (kDerate_per_k * (air_k(0.20) - limit_k)), 1e-9);
}

// The hotter air wears the engine more.
TEST(Methanol, ALeanMixtureWearsTheEngineMore) {
    const auto wear = [](double fuel_per_air) {
        Params p = methanol_engine(fuel_per_air);
        p.durability = Durability{.rev_limit_rad_s = p.rated_omega_rad_s,
                                  .boost_limit_pa = units::bar_to_pa(20.0),
                                  .heat_limit_k = kAmbient_k + 100.0,
                                  .wear_per_k_s = 1e-5};
        EXPECT_EQ(validate(p), std::nullopt);
        State state = initial_state(p);
        state.omega_rad_s = p.rated_omega_rad_s;
        state.boost = 1.0;
        Stress stress;
        add_stress(stress, p, state, predict(state, p, 1.0, kDt_s).output, 1.0);
        return wear_of(p.durability.value_or(Durability{}), stress);
    };
    EXPECT_GT(wear(0.20), wear(0.25));
    EXPECT_GT(wear(0.25), wear(kOwn));
}

}  // namespace
}  // namespace tp::engine
