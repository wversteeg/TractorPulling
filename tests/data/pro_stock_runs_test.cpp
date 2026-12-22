#include "tp/core/driver/driver.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/field/field.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/garage/garage.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/sled/sled.hpp"
#include "tp/core/units/conversions.hpp"
#include "tp/core/vehicle/tuning.hpp"
#include "tp/data/engine/engine_loader.hpp"
#include "tp/data/season/season_loader.hpp"
#include "tp/data/session/run_setup.hpp"
#include "tp/data/track/track_loader.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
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

// Pro Stock's tractor comes built for pulling (docs/career.md,
// step 4), against the Supersport 4.5 t's rebuilt farm tractor: its centre
// of gravity lower (the driver and the engine set low), its weights' front
// face at the rules' 4.0 m ahead of the rear axle on a longer frame, its mass spread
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

// How a pull went: how far, over how much of it the front tires were off
// the ground and the wheelie bar down, and what it asked of the engine.
struct Pull {
    double distance_m = 0.0;
    double floating_share = 0.0;
    double on_the_bar_share = 0.0;
    /// The engine's mean power through the middle of the track, as a share
    /// of its most (its dynamometer's peak, settled).
    double middle_power_share = 0.0;
    engine::Stress stress{};
};

constexpr double kDt_s = 0.001;
// Counted from here: the launch lifts every tractor's nose.
constexpr double kFrom_m = 10.0;
// The middle of the track, for the engine's power.
constexpr double kMiddleFrom_m = 20.0;
constexpr double kMiddleUntil_m = 80.0;

// The engine's most power once settled [W]: its dynamometer's peak.
double peak_power_w(const engine::Params& engine) {
    constexpr int kSamples = 200;
    double peak_w = 0.0;
    for (int i = 0; i <= kSamples; ++i) {
        const double omega_rad_s = engine.max_high_idle_omega_rad_s * i / kSamples;
        peak_w = std::max(peak_w, engine::settled_net_torque_nm(engine, omega_rad_s) * omega_rad_s);
    }
    return peak_w;
}

// The sharpest map's torque gain the garage's custom map tuning sells
// (its last level).
double map_gain(const data::SeasonDefinition& d) {
    for (const garage::Upgrade& u : d.garage.catalogue.upgrades) {
        if (u.part == garage::Part::kMap && u.level_count > 0) {
            return u.levels.at(u.level_count - 1).value;
        }
    }
    return 0.0;
}

// The top Pro Stock field's sled as its operator sets it after the test
// pulls (sleds/pro_stock.toml is where the operator starts): this many
// pull-off steps heavier. The other levels' sleds as they are.
constexpr int kTopProStockOperatorSteps = 6;

int operator_steps(const std::string& file) {
    return file == "pro_stock_top.toml" ? kTopProStockOperatorSteps : 0;
}

// A top rival's tractor of the top season in `file` (iced, on the pulling
// final drive) on its class's top turbo, `boost_pa`, in `gear`, as the
// reference driver drives it, pulling the top level's sled on `on`.
// `iced`: the level's alternate tractor, the top teams' (else its
// reference tractor, as bought); `map`: on the garage's custom map set so
// (0 soft, 1 the sharpest); `ballast`: the weights' position (0 all back,
// 1 all forward; else as built); `heavier`: the sled so many pull-off
// steps heavier.
Pull top_pull(const char* file, const char* on, int gear, double boost_pa, bool iced = true,
              double map = 0.0, std::optional<double> ballast = std::nullopt, int heavier = 0) {
    const data::SeasonDefinition d = season(file);
    const data::EventDefinition& e = d.event;
    Puller puller = e.reference;
    if (iced) {
        EXPECT_TRUE(e.variation.alternate.has_value());
        puller.tractor = e.variation.alternate.value_or(puller.tractor);
    }
    puller.driver.gear = gear;
    const auto boosted = engine::with_boost_pressure(puller.tractor.engine, boost_pa);
    EXPECT_TRUE(boosted.has_value());
    puller.tractor.engine = boosted.value_or(puller.tractor.engine);
    if (map > 0.0) {
        puller.tractor.engine.settings.map_torque_gain = map_gain(d);
        const auto mapped = engine::with_map(puller.tractor.engine, map);
        EXPECT_TRUE(mapped.has_value());
        puller.tractor.engine = mapped.value_or(puller.tractor.engine);
    }
    if (ballast) {
        vehicle::Tuning tuning = vehicle::as_built(puller.tractor);
        tuning.ballast_position = *ballast;
        puller.tractor = vehicle::tuned(puller.tractor, tuning);
    }
    Venue venue = data::venue(e.sled, track(on));
    venue.sled = sled::heavier(venue.sled, heavier + operator_steps(file));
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
    int middle = 0;
    double middle_power_w = 0.0;
    while (!state.result) {
        const double t_s = static_cast<double>(state.steps) * kDt_s;
        const pull::Output out =
            run::step(state, *model, rules,
                      driver::input(puller.driver, driver, t_s, state.pull.tractor,
                                    model->tractor().params()),
                      kDt_s);
        const double pulled_m = state.pull.sled.position_m - model->sled_start_m();
        if (pulled_m >= kMiddleFrom_m && pulled_m < kMiddleUntil_m) {
            ++middle;
            const engine::Output& power = out.tractor.engine;
            middle_power_w += (power.combustion_torque_nm - power.friction_torque_nm) *
                              state.pull.tractor.engine.omega_rad_s;
        }
        if (pulled_m >= kFrom_m) {
            ++counted;
            const chassis::AxleLoads& loads = out.tractor.axle_loads;
            floating += loads.front_lifted ? 1 : 0;
            on_the_bar += loads.wheelie_bar_n > 0.0 ? 1 : 0;
        }
    }
    const run::Result result = state.result.value_or(run::Result{});
    Pull pull{.distance_m = result.distance_m, .stress = result.stress};
    if (counted > 0) {
        pull.floating_share = static_cast<double>(floating) / counted;
        pull.on_the_bar_share = static_cast<double>(on_the_bar) / counted;
    }
    if (middle > 0) {
        pull.middle_power_share =
            middle_power_w / middle / peak_power_w(model->tractor().params().engine);
    }
    return pull;
}

// The top turbos' boost above the atmosphere (garages/pro_stock.toml,
// garages/supersport_4500.toml: the last boost_bar level).
constexpr double kProStockTopTurbo_pa = 6.0e5;
constexpr double kSupersportTopTurbo_pa = 7.0e5;

// Of the pulling gears, the pull that gets furthest.
Pull best_pull(const char* file, const char* on, double boost_pa, bool iced = true,
               double map = 0.0, std::optional<double> ballast = std::nullopt, int heavier = 0) {
    constexpr int kLowest = 3;
    constexpr int kHighest = 6;
    Pull best;
    for (int gear = kLowest; gear <= kHighest; ++gear) {
        const Pull pull = top_pull(file, on, gear, boost_pa, iced, map, ballast, heavier);
        if (pull.distance_m > best.distance_m) {
            best = pull;
        }
    }
    return best;
}

// The weights' positions a team tries (0 all back, 1 all forward).
constexpr std::array<double, 5> kBallasts{0.0, 0.25, 0.5, 0.75, 1.0};

// Of the weights' positions, each in its best gear, the pull that gets
// furthest.
Pull best_set(const char* file, const char* on, double boost_pa) {
    Pull best;
    for (const double ballast : kBallasts) {
        const Pull pull = best_pull(file, on, boost_pa, true, 0.0, ballast);
        if (pull.distance_m > best.distance_m) {
            best = pull;
        }
    }
    return best;
}

// Built low and long, a top Pro Stock pulls with its front floating (the
// owner's): set right, its weights far forward, its front tires are just
// off the ground for most of the pull ("a beer bottle under them": here
// three quarters of it from 10 m), more than a top Supersport 4.5 t's,
// each on its top turbo, its weights and gear set where it pulls furthest,
// and on its wheelie bar for at most about a fifth of it; with its weights
// all back it rides the bar all the way (or, on the watered start, spins
// out early), and pulls shorter. Set right it
// pulls its top sled about 100 m.
TEST(ProStockRuns, ATopProStockPullsItsSledWithTheFrontFloating) {
    constexpr double kMostOfThePull = 0.75;
    constexpr double kAFifth = 0.25;
    constexpr double kAllTheWay = 0.75;
    constexpr double kShort_m = 90.0;
    constexpr double kLong_m = 110.0;
    for (const char* on : {"ideal_clay_sand.toml", "firm_loam.toml", "watered_start.toml"}) {
        const Pull pro = best_set("pro_stock_top.toml", on, kProStockTopTurbo_pa);
        const Pull ss = best_set("supersport_4500_top.toml", on, kSupersportTopTurbo_pa);
        EXPECT_GT(pro.floating_share, kMostOfThePull) << on;
        EXPECT_GT(pro.floating_share, ss.floating_share) << on;
        EXPECT_LT(pro.on_the_bar_share, kAFifth) << on;
        EXPECT_GT(pro.distance_m, kShort_m) << on;
        EXPECT_LT(pro.distance_m, kLong_m) << on;
        const Pull back =
            best_pull("pro_stock_top.toml", on, kProStockTopTurbo_pa, true, 0.0, kBallasts.front());
        EXPECT_TRUE(back.on_the_bar_share > kAllTheWay || back.distance_m < kShort_m / 2.0)
            << on << ": " << back.on_the_bar_share << " on the bar, " << back.distance_m << " m";
        EXPECT_LT(back.distance_m, pro.distance_m) << on;
    }
}

// Dry hard clay grips the most (the owner's, K-7): a top Pro Stock, set
// right, puts its engine's power down there, about 2500 kW, through the
// middle of the track (here at least 85 % of its peak on average from
// 20 to 80 m), more than on the loose clay-sand, where its wheels spin up
// and the engine runs away from its most power.
TEST(ProStockRuns, OnTheDryHardClayATopProStockPutsItsPowerDown) {
    constexpr double kMostOfItsPower = 0.85;
    const Pull hard = best_set("pro_stock_top.toml", "dry_hard_clay.toml", kProStockTopTurbo_pa);
    const Pull loose = best_set("pro_stock_top.toml", "sandy_clay.toml", kProStockTopTurbo_pa);
    EXPECT_GT(hard.middle_power_share, kMostOfItsPower);
    EXPECT_GT(hard.middle_power_share, loose.middle_power_share);
}

// Its radials' long, soft footprint keeps pulling spun fast, and dry clay
// rolled hard holds together under their bars: a top Pro Stock pulls its
// top sled at least as far on the dry hard clay as on the clay-sand, its
// wheels spun to 80 to 110 km/h (soil::Surface::spin_hold).
TEST(ProStockRuns, ATopProStockPullsAsFarOnTheDryHardClayAsOnTheClaySand) {
    const Pull hard = best_pull("pro_stock_top.toml", "dry_hard_clay.toml", kProStockTopTurbo_pa);
    const Pull loose =
        best_pull("pro_stock_top.toml", "ideal_clay_sand.toml", kProStockTopTurbo_pa);
    EXPECT_GE(hard.distance_m, loose.distance_m);
}

// The engine fully built (its full curve; no governor to buy): about
// 2500 hp on the stock turbo's 4 bar, about 3000 hp on the top turbo's
// 6 bar (docs/career.md, a game estimate).
TEST(ProStockRuns, TheEngineMakesAbout2500HpAnd3000OnTheTopTurbo) {
    auto loaded = data::load_engine(std::string{TP_DATA_DIR} + "/engines/pro_stock_8l.toml");
    ASSERT_TRUE(loaded.ok()) << loaded.error().message;
    const engine::Params& built = loaded.value();
    const auto top = engine::with_boost_pressure(built, kProStockTopTurbo_pa);
    if (!top) {
        FAIL() << "the top turbo was refused";
    }
    constexpr double kWithin_hp = 150.0;
    EXPECT_NEAR(units::w_to_metric_hp(engine::max_net_power_w(built)), 2500.0, kWithin_hp);
    EXPECT_NEAR(units::w_to_metric_hp(engine::max_net_power_w(*top)), 3000.0, kWithin_hp);
}

// The flame out of the stack is for a built Pro Stock (and up) alone: the game
// draws one from an engine of more than 1.62 MW (TractorView's
// FLAME_FROM_POWER_W, kept equal), which the Pro Stock's engines pass on
// their stock turbo and no Supersport 4.5 t engine reaches on its top one.
TEST(ProStockRuns, OnlyAProStockFlames) {
    constexpr double kFlameFromPower_w = 1.62e6;
    const auto power_w = [](const std::string& file, double boost_pa) {
        auto loaded = data::load_engine(std::string{TP_DATA_DIR} + "/engines/" + file);
        if (!loaded.ok()) {
            ADD_FAILURE() << loaded.error().message;
            return 0.0;
        }
        const auto boosted = engine::with_boost_pressure(loaded.value(), boost_pa);
        if (!boosted) {
            ADD_FAILURE() << file << ": the boost was refused";
            return 0.0;
        }
        return engine::max_net_power_w(*boosted);
    };
    for (const char* file : {"supersport_4500_8l.toml", "supersport_4500_8l_iced.toml",
                             "supersport_4500_9l.toml", "supersport_4500_9l_iced.toml"}) {
        EXPECT_LT(power_w(file, kSupersportTopTurbo_pa), kFlameFromPower_w) << file;
    }
    for (const char* file : {"pro_stock_8l.toml", "pro_stock_8l_iced.toml"}) {
        auto loaded = data::load_engine(std::string{TP_DATA_DIR} + "/engines/" + file);
        ASSERT_TRUE(loaded.ok()) << loaded.error().message;
        EXPECT_GT(engine::max_net_power_w(loaded.value()), kFlameFromPower_w) << file;
    }
}

// No governor (owner; a Pro Stock's pump turned up past its own): full
// fuel to near the engine's own top, which the class's limit takes as its
// speed, and the most power where real Pro Stocks run down the track,
// 4500 to 5500 rpm. The garage sells no governor.
TEST(ProStockRuns, TheEngineRunsWithoutAGovernorAt4500To5500Rpm) {
    constexpr double kDownTrackFrom_rpm = 4500.0;
    constexpr double kDownTrackTo_rpm = 5500.0;
    constexpr double kFullFuelToTheTop = 0.95;  // of the engine's own top
    for (const char* file : {"pro_stock_8l.toml", "pro_stock_8l_iced.toml"}) {
        auto loaded = data::load_engine(std::string{TP_DATA_DIR} + "/engines/" + file);
        ASSERT_TRUE(loaded.ok()) << loaded.error().message;
        const engine::Params& e = loaded.value();
        EXPECT_DOUBLE_EQ(e.high_idle_omega_rad_s, e.max_high_idle_omega_rad_s) << file;
        EXPECT_GT(e.rated_omega_rad_s, kFullFuelToTheTop * e.max_high_idle_omega_rad_s) << file;
        EXPECT_GE(e.rated_omega_rad_s, units::rpm_to_rad_s(kDownTrackFrom_rpm)) << file;
        EXPECT_LE(e.max_high_idle_omega_rad_s, units::rpm_to_rad_s(kDownTrackTo_rpm)) << file;
    }
    const auto& garage = season("pro_stock_promo.toml").garage.catalogue.upgrades;
    for (const auto& upgrade : garage) {
        EXPECT_NE(upgrade.part, garage::Part::kRatedSpeed);
    }
}

// A Pro Stock wears its engine fast (owner: about twice the Supersport
// 4.5 t's, checked after every event), and a top team's the fastest, as it
// asks the most of it: on its top turbo a pull wears it about 7 % on
// average over the tracks, more than a promo team's on its stock engine and middle
// turbo, though that one's charge air runs hot. Most of a top pull's
// wear is the boost (cylinder pressure) over 3.5 bar. The risk shown before
// a pull estimates a typical pull's wear at the turbo fitted
// (engine::typical_pull_wear): in the same bands.
TEST(ProStockRuns, ATopPullWearsTheEngineAboutSevenPercentAndMoreThanAPromoOne) {
    constexpr double kPromoTurbo_pa = 4.5e5;  // events/pro_stock_promo.toml: 4 to 5 bar
    const std::array<const char*, 3> tracks{"ideal_clay_sand.toml", "firm_loam.toml",
                                            "sandy_clay.toml"};
    // Over the tracks: the mean wear of a pull, its boost part's mean,
    // and the least and most of a single pull.
    struct Wear {
        double mean = 0.0;
        double boost = 0.0;
        double least = 1.0;
        double most = 0.0;
        /// The risk shown's typical pull at the turbo (typical_pull_wear).
        double typical = 0.0;
    };
    const auto wear_over_tracks = [&](const char* file, double boost_pa, bool iced) {
        const data::SeasonDefinition d = season(file);
        const engine::Durability wears =
            (iced ? d.event.variation.alternate.value_or(d.event.reference.tractor)
                  : d.event.reference.tractor)
                .engine.durability.value_or(engine::Durability{});
        Wear w;
        w.typical = engine::typical_pull_wear(wears, boost_pa, 0.0);
        for (const char* on : tracks) {
            const Pull pull = best_pull(file, on, boost_pa, iced);
            const double wear = engine::wear_of(wears, pull.stress);
            w.mean += wear;
            w.boost += wears.wear_per_bar_s * pull.stress.boost_bar_s;
            w.least = std::min(w.least, wear);
            w.most = std::max(w.most, wear);
        }
        const auto n = static_cast<double>(tracks.size());
        w.mean /= n;
        w.boost /= n;
        return w;
    };
    const Wear top = wear_over_tracks("pro_stock_top.toml", kProStockTopTurbo_pa, true);
    const Wear promo = wear_over_tracks("pro_stock_promo.toml", kPromoTurbo_pa, false);
    constexpr double kLeast = 0.04;
    constexpr double kMost = 0.09;
    EXPECT_GT(top.mean, kLeast);
    EXPECT_LT(top.mean, kMost);
    // No single track far out of the band.
    constexpr double kTrackLeast = 0.02;
    constexpr double kTrackMost = 0.12;
    EXPECT_GT(top.least, kTrackLeast);
    EXPECT_LT(top.most, kTrackMost);
    // A promo pull about 3 %.
    constexpr double kPromoLeast = 0.02;
    constexpr double kPromoMost = 0.05;
    EXPECT_GT(promo.mean, kPromoLeast);
    EXPECT_LT(promo.mean, kPromoMost);
    EXPECT_GT(top.mean, promo.mean);
    EXPECT_GT(top.boost, top.mean / 2.0);
    // The risk shown before a pull goes by a typical pull's wear at the
    // turbo fitted: in each level's band.
    EXPECT_GT(top.typical, kLeast);
    EXPECT_LT(top.typical, kMost);
    EXPECT_GT(promo.typical, kPromoLeast);
    EXPECT_LT(promo.typical, kPromoMost);
}

// A worn engine breaks the more often the heavier the pull: a top
// tractor's long, lugging pull on the covered heavy clay with its sled a
// few steps heavier, at full boost most of it, wears it far more than an
// easy full pull of a light sled on the ideal clay-sand, so it breaks it more often (owner: a heavy
// pull before a light, easy full pull). Half worn, the easy one about one in twelve: the chance
// grows with the cube of the wear, so a well-kept engine seldom breaks (owner: a steeper curve).
TEST(ProStockRuns, AHeavyPullIsLikelierToBreakTheEngineThanAnEasyOne) {
    const data::SeasonDefinition d = season("pro_stock_top.toml");
    const engine::Durability wears = d.event.variation.alternate.value_or(d.event.reference.tractor)
                                         .engine.durability.value_or(engine::Durability{});
    constexpr int kLighterSled = -15;  // pull-off steps: a light sled, pulled full
    constexpr int kHeavierSled = 4;
    const Pull easy = best_pull("pro_stock_top.toml", "ideal_clay_sand.toml", kProStockTopTurbo_pa,
                                true, 0.0, std::nullopt, kLighterSled);
    const Pull heavy = best_pull("pro_stock_top.toml", "covered_heavy_clay.toml",
                                 kProStockTopTurbo_pa, true, 0.0, std::nullopt, kHeavierSled);
    EXPECT_GE(easy.distance_m, d.event.rules.full_pull_m);
    const double easy_wear = engine::wear_of(wears, easy.stress);
    const double heavy_wear = engine::wear_of(wears, heavy.stress);
    EXPECT_GT(heavy_wear, 1.3 * easy_wear);
    constexpr double kHalfWorn = 0.5;
    const double easy_chance = engine::break_chance(wears, kHalfWorn, easy_wear);
    EXPECT_GT(engine::break_chance(wears, kHalfWorn, heavy_wear), 1.3 * easy_chance);
    EXPECT_GT(easy_chance, 0.05);
    EXPECT_LT(easy_chance, 0.15);
}

// The garage's custom map tuning: the sharpest map adds 10 % torque, but a
// top tractor has more power than grip, so it pulls at most a little
// further (the wheels only spin faster), while it wears the engine about
// twice as fast and breaks even a fresh one about half the pulls (on a
// heavy track, which wears it the most, up to about four in five); the
// soft map rarely. The rivals' teams run the soft map.
TEST(ProStockRuns, TheSharpestMapPullsLittleFurtherAtAGreatRisk) {
    const data::SeasonDefinition d = season("pro_stock_top.toml");
    EXPECT_DOUBLE_EQ(map_gain(d), 0.10);
    const engine::Params rival =
        d.event.variation.alternate.value_or(d.event.reference.tractor).engine;
    EXPECT_EQ(rival.settings.map_torque_gain, 0.0) << "the rivals have no custom map";
    const engine::Durability wears = rival.durability.value_or(engine::Durability{});
    for (const char* on : {"ideal_clay_sand.toml", "firm_loam.toml", "covered_heavy_clay.toml"}) {
        const Pull soft = best_pull("pro_stock_top.toml", on, kProStockTopTurbo_pa);
        const Pull sharp = best_pull("pro_stock_top.toml", on, kProStockTopTurbo_pa, true, 1.0);
        EXPECT_GT(sharp.distance_m, soft.distance_m - 0.5) << on;
        EXPECT_LT(sharp.distance_m, soft.distance_m + 3.0) << on;
        EXPECT_EQ(sharp.stress.map, 1.0) << on;
        const double soft_wear = engine::wear_of(wears, soft.stress);
        const double sharp_wear = engine::wear_of(wears, sharp.stress);
        EXPECT_GT(sharp_wear, 1.5 * soft_wear) << on;
        const double fresh_sharp = engine::break_chance(wears, 0.0, sharp_wear, 1.0);
        EXPECT_GT(fresh_sharp, 0.3) << on;
        EXPECT_LT(fresh_sharp, 0.85) << on;
        EXPECT_LT(engine::break_chance(wears, 0.0, soft_wear), 0.03) << on;
    }
}

}  // namespace
}  // namespace tp::field
