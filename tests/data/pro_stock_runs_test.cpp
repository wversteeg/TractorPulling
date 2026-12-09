#include "tp/core/driver/driver.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/field/field.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/data/season/season_loader.hpp"
#include "tp/data/session/run_setup.hpp"
#include "tp/data/track/track_loader.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>
#include <utility>

namespace tp::field {
namespace {

data::SeasonDefinition season(const char* file) {
    auto loaded = data::load_season(std::filesystem::path{TP_DATA_DIR} / "seasons" / file);
    if (!loaded.ok()) {
        throw std::runtime_error(loaded.error().message);
    }
    return std::move(loaded).value();
}

data::Track track(const char* file) {
    auto loaded = data::load_track(std::filesystem::path{TP_DATA_DIR} / "tracks" / file);
    if (!loaded.ok()) {
        throw std::runtime_error(loaded.error().message);
    }
    return std::move(loaded).value();
}

// Pro Stock's tractor comes built for pulling (docs/plans/pro_stock.md,
// step 4), against the Supersport 4.5 t's rebuilt farm tractor: its centre
// of gravity lower (the driver and the engine set low), its weights at the
// rules' 4.0 m ahead of the rear axle on a longer frame, its mass spread
// along it (more pitch inertia for each kilo), within the class's limits.
TEST(ProStockRuns, TheTractorIsBuiltLowAndLong) {
    const chassis::Params pro = season("pro_stock_promo.toml").event.reference.tractor.chassis;
    const chassis::Params ss = season("supersport_4500_promo.toml").event.reference.tractor.chassis;
    constexpr double kClassMass_kg = 3500.0;
    constexpr double kClassWheelbase_m = 2.9;
    constexpr double kClassReach_m = 4.0;
    EXPECT_DOUBLE_EQ(pro.mass_kg, kClassMass_kg);
    EXPECT_LE(pro.wheelbase_m, kClassWheelbase_m);
    EXPECT_LE(pro.ballast.front_ahead_of_rear_axle_m, kClassReach_m);
    EXPECT_GT(pro.ballast.front_ahead_of_rear_axle_m, ss.ballast.front_ahead_of_rear_axle_m);
    EXPECT_LT(pro.cg_height_m, ss.cg_height_m);
    EXPECT_GT(pro.pitch_inertia_kg_m2 / pro.mass_kg, ss.pitch_inertia_kg_m2 / ss.mass_kg);
}

// How a pull went: how far, and over how much of it the front tires were
// off the ground and the wheelie bar down.
struct Pull {
    double distance_m = 0.0;
    double floating_share = 0.0;
    double on_the_bar_share = 0.0;
};

constexpr double kDt_s = 0.001;
// Counted from here: the launch lifts every tractor's nose.
constexpr double kFrom_m = 10.0;

// A top rival's tractor of the top season in `file` (iced, on the pulling
// final drive) on a 6 bar turbo (Pro Stock's top one), in `gear`, as the
// reference driver drives it, pulling the top level's sled on `on`.
Pull top_pull(const char* file, const char* on, int gear) {
    const data::SeasonDefinition d = season(file);
    const data::EventDefinition& e = d.event;
    Puller puller = e.reference;
    EXPECT_TRUE(e.variation.alternate.has_value());
    puller.tractor = e.variation.alternate.value_or(puller.tractor);
    puller.driver.gear = gear;
    constexpr double kTurbo_pa = 6.0e5;
    const auto boosted = engine::with_boost_pressure(puller.tractor.engine, kTurbo_pa);
    EXPECT_TRUE(boosted.has_value());
    puller.tractor.engine = boosted.value_or(puller.tractor.engine);
    const Venue venue = data::venue(e.sled, track(on));
    const run::Rules rules = trial_pull_rules(e.rules, venue, e.rules.full_pull_m);
    const auto model =
        pull::Model::create({.tractor = puller.tractor, .sled = venue.sled, .track = venue.track});
    EXPECT_TRUE(model.has_value());
    if (!model) {
        return {};
    }
    run::State state = run::start(*model);
    driver::State driver;
    int counted = 0;
    int floating = 0;
    int on_the_bar = 0;
    while (!state.result) {
        const double t_s = static_cast<double>(state.steps) * kDt_s;
        const pull::Output out =
            run::step(state, *model, rules,
                      driver::input(puller.driver, driver, t_s, state.pull.tractor,
                                    model->tractor().params()),
                      kDt_s);
        if (state.pull.sled.position_m - model->sled_start_m() >= kFrom_m) {
            ++counted;
            const chassis::AxleLoads& loads = out.tractor.axle_loads;
            floating += loads.front_lifted ? 1 : 0;
            on_the_bar += loads.wheelie_bar_n > 0.0 ? 1 : 0;
        }
    }
    Pull pull{.distance_m = state.result.value_or(run::Result{}).distance_m};
    if (counted > 0) {
        pull.floating_share = static_cast<double>(floating) / counted;
        pull.on_the_bar_share = static_cast<double>(on_the_bar) / counted;
    }
    return pull;
}

// Built low and long, a top Pro Stock pulls with its front floating: on
// the tracks that grip at the start, its front tires are off the ground
// for most of the pull (here three quarters of it from 10 m) and more
// than a top Supersport 4.5 t's, yet it hardly rides its wheelie bar
// (the owner's: the weights far forward hold the nose between the ground
// and the bar). It pulls its top sled about 100 m.
TEST(ProStockRuns, ATopProStockPullsItsSledWithTheFrontFloating) {
    constexpr double kMostOfThePull = 0.75;
    constexpr double kHardly = 0.1;
    constexpr double kShort_m = 90.0;
    constexpr double kLong_m = 110.0;
    constexpr int kGear = 5;
    for (const char* on : {"ideal_clay_sand.toml", "firm_loam.toml", "watered_start.toml"}) {
        const Pull pro = top_pull("pro_stock_top.toml", on, kGear);
        const Pull ss = top_pull("supersport_4500_top.toml", on, kGear);
        EXPECT_GT(pro.floating_share, kMostOfThePull) << on;
        EXPECT_GT(pro.floating_share, ss.floating_share) << on;
        EXPECT_LT(pro.on_the_bar_share, kHardly) << on;
        EXPECT_GT(pro.distance_m, kShort_m) << on;
        EXPECT_LT(pro.distance_m, kLong_m) << on;
    }
}

}  // namespace
}  // namespace tp::field
