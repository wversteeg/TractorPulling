#include "tp/core/engine/wear.hpp"

#include "tp/core/engine/engine.hpp"
#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <limits>

#include "reference_engine.hpp"

namespace tp::engine {
namespace {

using testing::reference_params;

constexpr double kDt_s = 0.001;
constexpr double kFullBoost_pa = 3.0e5;

Durability durability() {
    return {.wear_per_full_load_s = 0.001,
            .rev_limit_rad_s = 1.05 * reference_params().rated_omega_rad_s,
            .wear_per_rev_share_s = 0.05,
            .boost_limit_pa = 2.5e5,
            .wear_per_bar_s = 0.01,
            .heat_limit_k = 330.0,
            .wear_per_k_s = 0.0005,
            .break_per_wear = 20.0};
}

Params wearing() {
    Params p = reference_params();
    p.full_boost_pressure_pa = kFullBoost_pa;
    p.durability = durability();
    return p;
}

// Ten seconds at full fuel at `revs_share` of the rated speed, `boost`
// (0 to 1) and charge air at `charge_k`.
Stress ten_seconds(double revs_share, double boost, double charge_k) {
    const Params p = wearing();
    const State state{.omega_rad_s = revs_share * p.rated_omega_rad_s,
                      .boost = boost,
                      .running = true,
                      .cooler_core_k = 0.0};
    const Output out{.fuel = 1.0,
                     .combustion_torque_nm = 0.0,
                     .friction_torque_nm = 0.0,
                     .charge_air_k = charge_k};
    Stress stress;
    for (int i = 0; i < 10000; ++i) {
        add_stress(stress, p, state, out, kDt_s);
    }
    return stress;
}

TEST(EngineWear, WithinItsLimitsOnlyTheFullLoadWearsIt) {
    const Stress mild = ten_seconds(1.0, 0.5, 320.0);
    EXPECT_NEAR(mild.full_load_s, 10.0, 1e-9);
    EXPECT_EQ(mild.rev_share_s, 0.0);
    EXPECT_EQ(mild.boost_bar_s, 0.0);
    EXPECT_EQ(mild.heat_k_s, 0.0);
    EXPECT_NEAR(wear_of(durability(), mild), 0.01, 1e-12);
}

TEST(EngineWear, RevsBoostAndHeatEachWearItMoreTheFurtherPastTheirLimit) {
    const double base = wear_of(durability(), ten_seconds(1.0, 0.5, 320.0));
    double last = base;
    for (const double revs : {1.1, 1.2, 1.3}) {
        const double w = wear_of(durability(), ten_seconds(revs, 0.5, 320.0));
        EXPECT_GT(w, last) << revs;
        last = w;
    }
    EXPECT_GT(wear_of(durability(), ten_seconds(1.0, 1.0, 320.0)), base) << "3 bar over 2.5";
    EXPECT_GT(wear_of(durability(), ten_seconds(1.0, 0.5, 360.0)), base) << "hot charge air";
    EXPECT_EQ(weakest(durability(), ten_seconds(1.3, 0.5, 320.0)), Breakage::kRod);
    EXPECT_EQ(weakest(durability(), ten_seconds(1.0, 1.0, 320.0)), Breakage::kHeadGasket);
    EXPECT_EQ(weakest(durability(), ten_seconds(1.0, 0.5, 400.0)), Breakage::kPiston);
    EXPECT_EQ(weakest(durability(), ten_seconds(1.0, 0.5, 320.0)), Breakage::kBearings);
}

TEST(EngineWear, AnEngineWithoutDurabilityNeverWears) {
    Params p = wearing();
    p.durability = std::nullopt;
    Stress stress;
    add_stress(stress, p, State{.omega_rad_s = 2.0 * p.rated_omega_rad_s, .boost = 1.0},
               Output{.fuel = 1.0, .charge_air_k = 500.0}, kDt_s);
    EXPECT_EQ(stress.full_load_s, 0.0);
    EXPECT_EQ(stress.rev_share_s, 0.0);
}

// A fresh engine rarely breaks; the same pull on a worn one more often; a
// worn-out one always. The draw decides, so a replay breaks it the same.
TEST(EngineWear, AWornEngineBreaksMoreOftenAndAWornOutOneAlways) {
    const Durability d = durability();
    constexpr double kPull = 0.02;
    const double fresh = break_chance(d, 0.0, kPull);
    const double half = break_chance(d, 0.5, kPull);
    const double nearly = break_chance(d, 0.9, kPull);
    EXPECT_LT(fresh, 0.001);
    EXPECT_GT(half, 10.0 * fresh);
    EXPECT_GT(nearly, half);
    EXPECT_LT(nearly, 1.0);
    EXPECT_EQ(break_chance(d, 0.99, kPull), 1.0) << "worn out";
    EXPECT_EQ(break_chance(d, 1.0, 0.0), 0.0) << "a pull that wears nothing breaks nothing";
    const Stress hard = ten_seconds(1.1, 0.9, 340.0);
    const double chance = break_chance(d, 0.5, wear_of(d, hard));
    ASSERT_GT(chance, 0.0);
    ASSERT_LT(chance, 1.0);
    EXPECT_EQ(breaks(d, 0.5, hard, chance * 0.99), weakest(d, hard));
    EXPECT_EQ(breaks(d, 0.5, hard, chance), Breakage::kNone);
}

TEST(EngineWear, NonsenseDurabilityIsRefused) {
    // reference_params has no charge air model, so no heat wear.
    Durability cool = durability();
    cool.wear_per_k_s = 0.0;
    Params p = wearing();
    p.durability = cool;
    ASSERT_EQ(validate(p), std::nullopt);
    const auto refused = [&p, &cool](auto spoil) {
        Durability d = cool;
        spoil(d);
        p.durability = d;
        return validate(p) == ParamError::kDurabilityInvalid;
    };
    EXPECT_TRUE(refused([](Durability& d) { d.wear_per_bar_s = -1.0; }));
    EXPECT_TRUE(refused([](Durability& d) { d.map_wear_gain = -1.0; }));
    EXPECT_TRUE(refused([](Durability& d) { d.map_break_per_wear = -0.1; }));
    EXPECT_TRUE(refused([](Durability& d) { d.typical_pull_wear = -0.1; }));
    EXPECT_TRUE(refused([](Durability& d) { d.rev_limit_rad_s = 0.0; }));
    EXPECT_TRUE(refused([](Durability& d) { d.boost_limit_pa = 0.0; }));
    EXPECT_TRUE(refused([](Durability& d) { d.heat_limit_k = 0.0; }));
    EXPECT_TRUE(
        refused([](Durability& d) { d.heat_limit_k = std::numeric_limits<double>::quiet_NaN(); }));
    EXPECT_TRUE(refused([](Durability& d) { d.wear_per_k_s = 0.0005; }))
        << "heat wear without a charge air model to give the heat";
}

Durability mapped() {
    Durability d = durability();
    d.map_wear_gain = 1.0;
    d.map_break_per_wear = 2.5;
    d.typical_pull_wear = 0.1;
    return d;
}

// The pull records the map it ran on; a sharper map wears the engine
// faster (at the sharpest twice, here) and breaks it on its own beside the
// wear, a fresh engine about half the time at the sharpest; on the soft
// map exactly as without one.
TEST(EngineWear, ASharperMapWearsTheEngineFasterAndBreaksItMoreOften) {
    const Durability d = mapped();
    Params p = wearing();
    p.durability = d;
    p.map = 0.5;
    Stress recorded;
    add_stress(recorded, p,
               State{.omega_rad_s = p.rated_omega_rad_s, .boost = 1.0, .running = true},
               Output{.fuel = 1.0}, kDt_s);
    EXPECT_EQ(recorded.map, 0.5);

    const Stress soft = ten_seconds(1.1, 0.9, 340.0);
    EXPECT_EQ(wear_of(d, soft), wear_of(durability(), soft)) << "the soft map as without one";
    Stress sharpest = soft;
    sharpest.map = 1.0;
    EXPECT_DOUBLE_EQ(wear_of(d, sharpest), 2.0 * wear_of(d, soft));

    constexpr double kPull = 0.2;
    EXPECT_EQ(break_chance(d, 0.0, kPull, 0.0), break_chance(durability(), 0.0, kPull));
    const double worn = break_chance(d, 0.0, kPull, 0.0);
    const double fresh_sharpest = break_chance(d, 0.0, kPull, 1.0);
    EXPECT_NEAR(fresh_sharpest, 1.0 - ((1.0 - worn) * 0.5), 1e-12) << "either breaks it";
    EXPECT_GT(fresh_sharpest, 0.5);
    EXPECT_LT(break_chance(d, 0.0, kPull, 0.5), fresh_sharpest);
    EXPECT_GT(break_chance(d, 0.0, kPull, 0.5), worn);
    EXPECT_EQ(break_chance(d, 0.0, kPull, 7.0), fresh_sharpest) << "held to the sharpest";
}

// A heavy pull, which wears the engine more, breaks it more often than a
// light one, on any map.
TEST(EngineWear, AHeavyPullBreaksTheEngineMoreOftenThanALightOne) {
    const Durability d = mapped();
    constexpr double kLight = 0.04;
    constexpr double kHeavy = 0.12;
    for (const double map : {0.0, 0.5, 1.0}) {
        EXPECT_GT(break_chance(d, 0.3, kHeavy, map), break_chance(d, 0.3, kLight, map)) << map;
    }
}

// The risk shown before a pull is a typical pull's, worn faster on the map
// as it runs; none without a typical pull to go by.
TEST(EngineWear, TheEstimateIsATypicalPullsChance) {
    const Durability d = mapped();
    EXPECT_EQ(estimated_break_chance(d, 0.3, 0.0), break_chance(d, 0.3, 0.1, 0.0));
    EXPECT_EQ(estimated_break_chance(d, 0.3, 1.0), break_chance(d, 0.3, 0.2, 1.0));
    EXPECT_GT(estimated_break_chance(d, 0.3, 1.0), estimated_break_chance(d, 0.3, 0.5));
    EXPECT_GT(estimated_break_chance(d, 0.6, 0.0), estimated_break_chance(d, 0.3, 0.0));
    EXPECT_EQ(estimated_break_chance(d, 0.3, std::numeric_limits<double>::quiet_NaN()),
              estimated_break_chance(d, 0.3, 0.0));
    EXPECT_EQ(estimated_break_chance(durability(), 0.3, 1.0), 0.0) << "no typical pull";
}

}  // namespace
}  // namespace tp::engine
