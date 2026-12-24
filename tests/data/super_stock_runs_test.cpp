#include "tp/core/driver/driver.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/field/field.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/garage/garage.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/sled/sled.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/core/units/conversions.hpp"
#include "tp/core/vehicle/tuning.hpp"
#include "tp/data/season/season_loader.hpp"
#include "tp/data/session/run_setup.hpp"
#include "tp/data/track/track_loader.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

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

// A tractor with every part of its garage at the share `share` of its
// levels, on the pulling final drive (the garage's only choice, its second)
// for all but a new one.
vehicle::Params built(const data::SeasonDefinition& d, double share) {
    const garage::Catalogue& c = d.garage.catalogue;
    garage::Career career = garage::new_career(c);
    for (std::size_t i = 0; i < c.count; ++i) {
        career.levels.at(i) =
            static_cast<int>(share * (static_cast<double>(c.upgrades.at(i).level_count) - 1.0));
    }
    if (share > 0.0) {
        constexpr std::uint32_t kBoth = 0b11U;
        career.owned.at(0) = kBoth;
        career.fitted.at(0) = 1;
    }
    const std::optional<vehicle::Params> tractor =
        garage::equipped(d.event.reference.tractor, c, career);
    if (!tractor) {
        throw std::runtime_error("the garage's tractor was refused");
    }
    return *tractor;
}

// A rival's tractor drawn at this torque, boost and tire grade
// (events/super_stock_top.toml).
vehicle::Params rival(const vehicle::Params& reference, double torque_scale, double boost_pa,
                      std::size_t grade) {
    vehicle::Params tractor = reference;
    const auto boosted = engine::with_boost_pressure(tractor.engine, boost_pa);
    const auto scaled = engine::with_torque_scale(boosted.value_or(tractor.engine), torque_scale);
    const auto tire = tire::with_grade(tractor.rear_tire, grade);
    if (!boosted || !scaled || !tire) {
        throw std::runtime_error("the rival's tractor was refused");
    }
    tractor.engine = *scaled;
    tractor.rear_tire = *tire;
    return tractor;
}

// The best of the top Pro Stocks, on its class's top turbo and best tire.
vehicle::Params top_pro_stock() {
    const data::SeasonDefinition d = season("pro_stock_top.toml");
    const vehicle::Params reference =
        d.event.variation.alternate.value_or(d.event.reference.tractor);
    constexpr double kTopTurbo_pa = 6.0e5;
    constexpr std::size_t kGrade = 7;
    return rival(reference, 1.0, kTopTurbo_pa, kGrade);
}

// How a pull went, its means through the middle of the track.
struct Pull {
    double distance_m = 0.0;
    double slip = 0.0;
    double wheel_m_s = 0.0;
    double ground_m_s = 0.0;
    double omega_rad_s = 0.0;
    double boost_pa = 0.0;
    double floating_share = 0.0;
    engine::Stress stress{};
};

constexpr double kDt_s = 0.001;
constexpr double kMiddleFrom_m = 20.0;
constexpr double kMiddleUntil_m = 80.0;
// The top class's sled as its operator sets it after the test pulls.
constexpr int kOperatorSteps = 3;

// `tractor` on the Super Stock's top sled on `on`, driven as the class's
// reference driver does, in `gear` with its weights at `ballast`.
Pull pull_of(const vehicle::Params& tractor, const char* on, int gear, double ballast) {
    static const data::SeasonDefinition d = season("super_stock_top.toml");
    const data::EventDefinition& e = d.event;
    Puller puller = e.reference;
    vehicle::Tuning tuning = vehicle::as_built(tractor);
    tuning.ballast_position = ballast;
    puller.tractor = vehicle::tuned(tractor, tuning);
    puller.driver.gear = gear;
    Venue venue = data::venue(e.sled, track(on));
    venue.sled = sled::heavier(venue.sled, kOperatorSteps);
    const run::Rules rules = trial_pull_rules(e.rules, venue, e.rules.full_pull_m);
    const auto model =
        pull::Model::create({.tractor = puller.tractor, .sled = venue.sled, .track = venue.track});
    EXPECT_TRUE(model.has_value());
    if (!model) {
        return {};
    }
    run::State state = run::start(*model);
    driver::State driver;
    Pull p;
    std::int64_t counted = 0;
    while (!state.result) {
        const double t_s = static_cast<double>(state.steps) * kDt_s;
        const pull::Output out =
            run::step(state, *model, rules,
                      driver::input(puller.driver, driver, t_s, state.pull.tractor,
                                    model->tractor().params()),
                      kDt_s);
        const double pulled_m = state.pull.sled.position_m - model->sled_start_m();
        if (pulled_m < kMiddleFrom_m || pulled_m >= kMiddleUntil_m) {
            continue;
        }
        ++counted;
        const double ground_m_s = state.pull.tractor.chassis.velocity_m_s;
        const double slip = std::min(out.tractor.slip_ratio, 0.99);
        p.slip += slip;
        p.ground_m_s += ground_m_s;
        p.wheel_m_s += ground_m_s / (1.0 - slip);
        p.omega_rad_s += state.pull.tractor.engine.omega_rad_s;
        p.boost_pa += state.pull.tractor.engine.boost *
                      model->tractor().params().engine.full_boost_pressure_pa;
        p.floating_share += out.tractor.axle_loads.front_lifted ? 1.0 : 0.0;
    }
    if (counted > 0) {
        for (double* mean : {&p.slip, &p.ground_m_s, &p.wheel_m_s, &p.omega_rad_s, &p.boost_pa,
                             &p.floating_share}) {
            *mean /= static_cast<double>(counted);
        }
    }
    const run::Result result = state.result.value_or(run::Result{});
    p.distance_m = result.distance_m;
    p.stress = result.stress;
    return p;
}

// In its best gear with its weights where they pull furthest.
Pull best_set(const vehicle::Params& tractor, const char* on) {
    Pull best;
    for (const int gear : {4, 5, 6}) {
        for (const double ballast : {0.25, 0.5, 0.75, 1.0}) {
            const Pull pull = pull_of(tractor, on, gear, ballast);
            if (pull.distance_m > best.distance_m) {
                best = pull;
            }
        }
    }
    return best;
}

double peak_hp(const vehicle::Params& tractor) {
    return units::w_to_metric_hp(engine::max_net_power_w(tractor.engine));
}

constexpr double kKmhPerMs = 3.6;
constexpr double kBuilt = 1.0;

// Power (owner): 3500 to 4500 hp, the very top 4500 to 5000 hp, on 8 to
// 12 bar out of three stages without an intercooler; a new one, on one
// stage, less than half of it.
TEST(SuperStockRuns, TheEngineMakesTheOwnersPowerOnThreeStagesAndMethanol) {
    const data::SeasonDefinition d = season("super_stock_top.toml");
    const engine::Params& e = d.event.reference.tractor.engine;
    EXPECT_EQ(e.later_stage_count, 2U);
    EXPECT_TRUE(e.charge_air.value_or(engine::ChargeAir{}).methanol.has_value());
    const vehicle::Params full = built(d, kBuilt);
    EXPECT_EQ(full.engine.full_boost_pressure_pa, units::bar_to_pa(12.0));
    vehicle::Tuning lean = vehicle::as_built(full);
    lean.mixture = 0.5;
    EXPECT_GT(peak_hp(full), 4300.0);
    EXPECT_GT(peak_hp(vehicle::tuned(full, lean)), 4500.0);
    EXPECT_LT(peak_hp(vehicle::tuned(full, lean)), 5000.0);
    const vehicle::Params fresh = built(d, 0.0);
    EXPECT_EQ(fresh.engine.later_stage_count, 0U);
    EXPECT_GT(peak_hp(fresh), 1000.0);
    EXPECT_LT(peak_hp(fresh), 0.5 * peak_hp(full));
    // The front runners, their own mixture still rich.
    const vehicle::Params leader =
        rival(d.event.reference.tractor, 0.95, units::bar_to_pa(11.0), 7);
    EXPECT_GT(peak_hp(leader), 3500.0);
    EXPECT_LT(peak_hp(leader), 4600.0);
}

// The bigger engine and its turbos sit further forward (owner): the centre
// of gravity 30 cm ahead of a Pro Stock's, on the same 3500 kg, wheelbase,
// height and 400 kg of weights.
TEST(SuperStockRuns, ItsWeightSitsThirtyCentimetresAheadOfAProStocks) {
    const chassis::Params ss = season("super_stock_top.toml").event.reference.tractor.chassis;
    const chassis::Params pro = season("pro_stock_top.toml").event.reference.tractor.chassis;
    EXPECT_NEAR(ss.cg_ahead_of_rear_axle_m - pro.cg_ahead_of_rear_axle_m, 0.30, 1e-9);
    EXPECT_EQ(ss.mass_kg, pro.mass_kg);
    EXPECT_EQ(ss.wheelbase_m, pro.wheelbase_m);
    EXPECT_EQ(ss.cg_height_m, pro.cg_height_m);
    EXPECT_EQ(ss.ballast.mass_kg, pro.ballast.mass_kg);
}

struct Ground {
    const char* file;
    double slip_least;
    double slip_most;
    double wheel_most_km_h = 125.0;
    bool nose_up = true;
};

void PrintTo(const Ground& ground, std::ostream* out) {
    *out << ground.file;
}

class SuperStockOnTrack : public ::testing::TestWithParam<Ground> {};

// A built Super Stock pulls as the owner's figures say: its wheels at 90 to
// 120 km/h, the tractor at 35 to 55, its engine near 5000 to 6000 rpm on 8
// to 12 bar, its slip in the track's band, the front wheels off the ground
// for most of it; and further than the best Pro Stock on the same sled.
// On the loose sandy clay it pulls furthest with its weights forward, its
// front wheels on the ground and its rear ones spun a little faster (owner).
TEST_P(SuperStockOnTrack, PullsAsTheOwnersFiguresAndPastAProStock) {
    const Ground ground = GetParam();
    const Pull ss = best_set(built(season("super_stock_top.toml"), kBuilt), ground.file);
    const Pull pro = best_set(top_pro_stock(), ground.file);
    constexpr double kFurther_m = 4.0;
    EXPECT_GT(ss.distance_m, pro.distance_m + kFurther_m);
    EXPECT_GT(ss.slip, ground.slip_least);
    EXPECT_LT(ss.slip, ground.slip_most);
    EXPECT_GT(ss.wheel_m_s * kKmhPerMs, 88.0);
    EXPECT_LT(ss.wheel_m_s * kKmhPerMs, ground.wheel_most_km_h);
    EXPECT_GT(ss.ground_m_s * kKmhPerMs, 30.0);
    EXPECT_LT(ss.ground_m_s * kKmhPerMs, 56.0);
    EXPECT_GT(ss.omega_rad_s, units::rpm_to_rad_s(4900.0));
    EXPECT_LT(ss.omega_rad_s, units::rpm_to_rad_s(6200.0));
    EXPECT_GT(ss.boost_pa, units::bar_to_pa(8.0));
    EXPECT_LE(ss.boost_pa, units::bar_to_pa(12.0));
    if (ground.nose_up) {
        EXPECT_GT(ss.floating_share, 0.7);
    } else {
        EXPECT_LT(ss.floating_share, 0.1);
    }
}

// Slip on dry hard clay 0.50 to 0.65, on a normal track 0.55 to 0.75 and
// never under 0.45, on heavy clay and clay-sand 0.65 to 0.80: a little
// either way.
INSTANTIATE_TEST_SUITE_P(Tracks, SuperStockOnTrack,
                         ::testing::Values(Ground{"dry_hard_clay.toml", 0.45, 0.65},
                                           Ground{"firm_loam.toml", 0.50, 0.75},
                                           Ground{"covered_heavy_clay.toml", 0.55, 0.80},
                                           Ground{"sandy_clay.toml", 0.60, 0.82, 130.0, false}),
                         [](const auto& param) {
                             const std::string file = param.param.file;
                             return file.substr(0, file.find('.'));
                         });

// Its engine wears about as fast as a top Pro Stock's, and breaks as one's
// does: a fresh one hardly ever, a worn one often. The leanest mixture
// runs hot and wears it more.
TEST(SuperStockRuns, ATopPullWearsTheEngineAndALeanMixtureMore) {
    const data::SeasonDefinition d = season("super_stock_top.toml");
    const vehicle::Params rich = built(d, kBuilt);
    vehicle::Tuning tuning = vehicle::as_built(rich);
    tuning.mixture = 1.0;
    const vehicle::Params lean = vehicle::tuned(rich, tuning);
    const engine::Durability wears = rich.engine.durability.value_or(engine::Durability{});
    constexpr int kGear = 6;
    constexpr double kBallast = 1.0;
    constexpr double kWorn = 0.6;
    for (const char* on : {"firm_loam.toml", "ideal_clay_sand.toml"}) {
        const double rich_wear = engine::wear_of(wears, pull_of(rich, on, kGear, kBallast).stress);
        const double lean_wear = engine::wear_of(wears, pull_of(lean, on, kGear, kBallast).stress);
        EXPECT_GT(rich_wear, 0.03) << on;
        EXPECT_LT(rich_wear, 0.10) << on;
        EXPECT_GT(lean_wear, 1.1 * rich_wear) << on;
        EXPECT_LT(engine::break_chance(wears, 0.0, rich_wear), 0.03) << on;
        EXPECT_GT(engine::break_chance(wears, kWorn, rich_wear), 0.05) << on;
    }
}

}  // namespace
}  // namespace tp::field
