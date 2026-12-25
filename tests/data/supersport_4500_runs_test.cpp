#include "tp/core/crew/log_reading.hpp"
#include "tp/core/driver/driver.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/field/field.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/garage/garage.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/vehicle/tuning.hpp"
#include "tp/data/crew/log_reading_loader.hpp"
#include "tp/data/files.hpp"
#include "tp/data/season/season_loader.hpp"
#include "tp/data/session/run_setup.hpp"
#include "tp/data/track/track_loader.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

namespace tp::field {
namespace {

data::SeasonDefinition top_season() {
    auto loaded = data::load_season(std::filesystem::path{TP_DATA_DIR} / "seasons" /
                                    "supersport_4500_top.toml");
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

// How the pull went: the ground speed averaged through the middle of the
// track, and how long the sled took from first moving to 100 m (0 if it
// stopped short), and the engine's stress.
struct TopPull {
    double ground_kmh = 0.0;
    double to_the_line_s = 0.0;
    /// What it asked of the engine (engine wear).
    engine::Stress stress{};
};

constexpr double kDt_s = 0.001;
constexpr double kKmhPerM_s = 3.6;
constexpr double kMoved_m = 0.1;
constexpr double kLine_m = 100.0;
constexpr double kMiddleFrom_m = 40.0;
constexpr double kMiddleUntil_m = 60.0;

// A top rival's tractor (the 8.36 l iced on the pulling final drive) on
// a 6 bar turbo, in `gear`, as the reference driver drives it, pulling the
// top level's sled on `on`.
TopPull top_pull(const char* on, int gear, double boost_pa = 6.0e5) {
    const data::SeasonDefinition d = top_season();
    const data::EventDefinition& e = d.event;
    Puller puller = e.reference;
    EXPECT_TRUE(e.variation.alternate.has_value());
    puller.tractor = e.variation.alternate.value_or(puller.tractor);
    puller.driver.gear = gear;
    const auto boosted = engine::with_boost_pressure(puller.tractor.engine, boost_pa);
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
    TopPull out;
    double moved_s = -1.0;
    int middle_steps = 0;
    while (!state.result) {
        const double t_s = static_cast<double>(state.steps) * kDt_s;
        run::step(state, *model, rules,
                  driver::input(puller.driver, driver, t_s, state.pull.tractor,
                                model->tractor().params()),
                  kDt_s);
        const double pulled_m = state.pull.sled.position_m - model->sled_start_m();
        if (moved_s < 0.0 && pulled_m > kMoved_m) {
            moved_s = t_s;
        }
        if (out.to_the_line_s == 0.0 && pulled_m >= kLine_m) {
            out.to_the_line_s = t_s - moved_s;
        }
        if (pulled_m >= kMiddleFrom_m && pulled_m < kMiddleUntil_m) {
            out.ground_kmh += state.pull.tractor.chassis.velocity_m_s * kKmhPerM_s;
            ++middle_steps;
        }
    }
    if (middle_steps > 0) {
        out.ground_kmh /= middle_steps;
    }
    out.stress = state.result.value_or(run::Result{}).stress;
    return out;
}

// A top Supersport 4.5 t pull, as a video of the class's strongest tractor
// shows it: a full pull about 12 to 13 s after the sled first moved (a
// guide for the very top; here up to 15 s: the sled is set as heavy as its
// operator sets it for the field, and the reference driver is no top
// driver), over
// 30 km/h through the middle of the track. A top rival's tractor, on a
// 6 bar turbo, full-pulls the top level's sled
// on the clay-sand and the firm loam in 6th about as quickly.
TEST(SupersportRuns, ATopSupersport45FullPullsInAboutTwelveSeconds) {
    constexpr int kGear = 6;
    constexpr double kQuickest_s = 10.5;
    constexpr double kSlowest_s = 15.0;
    constexpr double kGround_kmh = 30.0;
    for (const char* on : {"ideal_clay_sand.toml", "firm_loam.toml"}) {
        const TopPull pull = top_pull(on, kGear);
        EXPECT_GT(pull.to_the_line_s, kQuickest_s) << on;
        EXPECT_LT(pull.to_the_line_s, kSlowest_s) << on;
        EXPECT_GT(pull.ground_kmh, kGround_kmh) << on;
    }
}

// The ice-water intercooler keeps the charge air cool enough for the fuel
// map's full power on 7 bar, where the air-to-air one runs hot and the map
// backs off: the water-cooled build pulls further on the dry hard clay, which grips the most,
// where the track holds the tires' grip and power counts, on sleds heavy
// enough that no build full-pulls them, the weights set where they pull
// furthest for each. On looser and faster tracks the grip, not the power,
// holds a fully built tractor back.
TEST(SupersportRuns, AWaterCooledIntercoolerPullsFurther) {
    const data::SeasonDefinition d = top_season();
    const data::EventDefinition& e = d.event;
    const garage::Catalogue& cat = d.garage.catalogue;
    std::size_t cooler = cat.count;
    for (std::size_t i = 0; i < cat.count; ++i) {
        if (cat.upgrades.at(i).part == garage::Part::kCoolant) {
            cooler = i;
        }
    }
    ASSERT_LT(cooler, cat.count);
    constexpr int kLevels = 3;
    constexpr int kWeightSteps = 8;
    constexpr double kGain_m = 0.2;
    struct Day {
        const char* track;
        int heavier;
    };
    for (const Day day : {Day{.track = "dry_hard_clay.toml", .heavier = 4},
                          Day{.track = "dry_hard_clay.toml", .heavier = 8}}) {
        const Venue venue = data::venue(e.sled, track(day.track));
        const sled::Params sled = sled::heavier(venue.sled, day.heavier);
        const run::Rules rules = trial_pull_rules(e.rules, venue, e.rules.full_pull_m);
        std::array<double, kLevels> pulled_m{};
        vehicle::Params air_to_air = e.reference.tractor;
        for (int level = 0; level < kLevels; ++level) {
            garage::Career c = garage::new_career(cat);
            for (std::size_t i = 0; i < cat.count; ++i) {
                c.levels.at(i) = static_cast<int>(cat.upgrades.at(i).level_count) - 1;
            }
            c.levels.at(cooler) = level;
            c.owned.fill(std::numeric_limits<std::uint8_t>::max());
            for (std::size_t k = 0; k < cat.choice_count; ++k) {
                if (cat.choices.at(k).slot == garage::Slot::kRearTire) {
                    c.fitted.at(k) = 1;  // the puller tires
                }
            }
            const std::optional<vehicle::Params> built =
                garage::equipped(e.reference.tractor, cat, c);
            ASSERT_TRUE(built.has_value());
            const vehicle::Params& tractor = built.value_or(e.reference.tractor);
            if (level == 0) {
                air_to_air = tractor;
            } else {
                // The tank in place of the fixed front weight: the mass,
                // the balance and the free weights as with the air-to-air.
                EXPECT_EQ(tractor.chassis.mass_kg, air_to_air.chassis.mass_kg);
                EXPECT_EQ(tractor.chassis.cg_ahead_of_rear_axle_m,
                          air_to_air.chassis.cg_ahead_of_rear_axle_m);
                EXPECT_EQ(tractor.chassis.ballast.mass_kg, air_to_air.chassis.ballast.mass_kg);
            }
            double best_m = 0.0;
            for (int w = 0; w <= kWeightSteps; ++w) {
                Puller p = e.reference;
                vehicle::Tuning t = vehicle::as_built(tractor);
                t.ballast_position = static_cast<double>(w) / kWeightSteps;
                p.tractor = vehicle::tuned(tractor, t);
                const auto trial = best_gear_trial(p, sled, venue.track, 3, 6, rules);
                best_m = std::max(best_m, trial ? trial->distance_m : 0.0);
            }
            pulled_m.at(static_cast<std::size_t>(level)) = best_m;
        }
        EXPECT_GT(pulled_m[1], pulled_m[0] + kGain_m) << day.track;
        EXPECT_GE(pulled_m[2], pulled_m[1]) << day.track;
    }
}

// Each bar more on the pit board wears the engine more: a 6 bar top pull
// about 4 to 7 % of its life (owner: about 5 % a pull), a 7 bar one
// clearly more (P-38); the
// extra bar comes from the boost (the ice water
// keeps the charge air below its limit, and the revs stay where the pulling
// governor holds them).
TEST(SupersportRuns, MoreBoostWearsTheEngineMore) {
    const data::SeasonDefinition d = top_season();
    const std::optional<engine::Durability>& durability =
        d.event.variation.alternate.value_or(d.event.reference.tractor).engine.durability;
    ASSERT_TRUE(durability.has_value());
    const engine::Durability& wears = durability.value_or(engine::Durability{});
    const TopPull six = top_pull("ideal_clay_sand.toml", 6, 6.0e5);
    const TopPull seven = top_pull("ideal_clay_sand.toml", 6, 7.0e5);
    const double six_wear = engine::wear_of(wears, six.stress);
    const double seven_wear = engine::wear_of(wears, seven.stress);
    EXPECT_GT(six_wear, 0.04);
    EXPECT_LT(six_wear, 0.07);
    EXPECT_GT(seven_wear, six_wear * 1.3);
    EXPECT_GT(seven.stress.boost_bar_s, six.stress.boost_bar_s);
    EXPECT_GE(seven.stress.heat_k_s, six.stress.heat_k_s);
}

}  // namespace
}  // namespace tp::field

namespace tp::field {
namespace {

// The promo season, its field's engines as they were drawn when the trials
// below were set (the field's range moves as the career is balanced; these
// tests are about the engine's settings and the crew reading a log, so
// their tractor stays put).
constexpr field::Range kTrialTorqueScale{.low = 0.78, .high = 0.92};

data::SeasonDefinition promo_season() {
    auto loaded = data::load_season(std::filesystem::path{TP_DATA_DIR} / "seasons" /
                                    "supersport_4500_promo.toml");
    if (!loaded.ok()) {
        throw std::runtime_error(loaded.error().message);
    }
    data::SeasonDefinition d = std::move(loaded).value();
    d.event.variation.torque_scale = kTrialTorqueScale;
    return d;
}

// The field's first rival of `d`, and its sled `steps` pull-off steps
// heavier on `on`, in the gear that pulls it furthest as the engine comes.
struct Trial {
    Puller puller;
    Venue venue;
    run::Rules rules;
};

Trial trial_of(const data::SeasonDefinition& d, const char* on, int steps,
               const engine::SettingRanges& ranges) {
    const data::EventDefinition& e = d.event;
    const std::optional<Field> field =
        generate(e.reference, e.variation, e.class_rules, e.pullers, e.seed);
    EXPECT_TRUE(field.has_value());
    Trial out{.puller = field ? field->pullers[0] : e.reference,
              .venue = data::venue(e.sled, track(on)),
              .rules = {}};
    out.puller.tractor.engine.settings = ranges;
    out.venue.sled = sled::heavier(out.venue.sled, steps);
    out.rules = trial_pull_rules(e.rules, out.venue, e.rules.full_pull_m);
    const std::optional<int> gear =
        best_gear(out.puller, out.venue.sled, out.venue.track, e.variation.lowest_gear,
                  e.variation.highest_gear, out.rules);
    EXPECT_TRUE(gear.has_value());
    out.puller.driver.gear = gear.value_or(out.puller.driver.gear);
    return out;
}

// The settings' ranges the top teams have (engines/supersport_4500_*_iced.toml).
engine::SettingRanges top_ranges() {
    return top_season()
        .event.variation.alternate.value_or(top_season().event.reference.tractor)
        .engine.settings;
}

// `trial`'s pull with its engine tuned as `set` says.
run::Result tuned_pull(const Trial& trial, const auto& set) {
    Puller puller = trial.puller;
    vehicle::Tuning tuning = vehicle::as_built(puller.tractor);
    set(tuning);
    puller.tractor = vehicle::tuned(puller.tractor, tuning);
    const std::optional<run::Result> result =
        run_pull(puller, trial.venue.sled, trial.venue.track, trial.rules);
    EXPECT_TRUE(result.has_value());
    return result.value_or(run::Result{});
}

// A promo tractor's trial on the dry hard clay, which grips the most, its
// sled a little heavier than the others' trials (the track grips more) and
// in 4th, a gear taller than the 3rd it spins its wheels in: its engine
// lugged down below its rated speed.
Trial lugging_trial(const data::SeasonDefinition& promo) {
    constexpr int kHeavier = 8;
    constexpr int kLuggingGear = 4;
    Trial out = trial_of(promo, "dry_hard_clay.toml", kHeavier, top_ranges());
    out.puller.driver.gear = kLuggingGear;
    return out;
}

double fuel_curve_m(const Trial& trial, double curve) {
    return tuned_pull(trial, [&](vehicle::Tuning& t) { t.fuel_curve = curve; }).distance_m;
}

// The garage's race pumps (K-19), on each engine fully built: the fuel
// curve tilted all the way to either end is still a valid engine, and
// differs from it as built (else vehicle::tuned would keep the curve as
// built, and the slider would do nothing); the most water never takes
// much across the band the engine works in.
TEST(SupersportRuns, TheRacePumpsGiveAValidEngineAtTheirEnds) {
    constexpr double kRaceTilt = 0.30;
    constexpr double kRaceWater_kg_s = 0.045;
    constexpr double kMostDrowned = 0.9;
    constexpr int kBandSamples = 8;
    const data::SeasonDefinition d = top_season();
    const garage::Catalogue& cat = d.garage.catalogue;
    const std::optional<std::size_t> engines = garage::engine_choice(cat);
    ASSERT_TRUE(engines.has_value());
    const std::size_t choice = engines.value_or(0);
    for (std::size_t alternative = 0; alternative < cat.choices.at(choice).alternative_count;
         ++alternative) {
        garage::Career c = garage::new_career(cat);
        for (std::size_t i = 0; i < cat.count; ++i) {
            c.levels.at(i) = static_cast<int>(cat.upgrades.at(i).level_count) - 1;
        }
        c.owned.fill(std::numeric_limits<std::uint8_t>::max());
        c.fitted.at(choice) = static_cast<std::uint8_t>(alternative);
        const std::optional<vehicle::Params> built =
            garage::equipped(d.event.reference.tractor, cat, c);
        ASSERT_TRUE(built.has_value());
        const engine::Params& engine = built.value_or(d.event.reference.tractor).engine;
        EXPECT_EQ(engine.settings.fuel_curve_tilt, kRaceTilt);
        EXPECT_EQ(engine.settings.water_max_kg_s, kRaceWater_kg_s);
        const double rated_rad_s = engine.rated_omega_rad_s;
        for (const double tilt : {-1.0, 1.0}) {
            const std::optional<engine::Params> tilted = engine::with_fuel_curve(engine, tilt);
            ASSERT_TRUE(tilted.has_value()) << "alternative " << alternative << ", tilt " << tilt;
            EXPECT_NE(engine::settled_net_torque_nm(tilted.value_or(engine), rated_rad_s),
                      engine::settled_net_torque_nm(engine, rated_rad_s));
        }
        engine::Params soaked = engine;
        ASSERT_TRUE(soaked.charge_air.has_value());
        const engine::Params own = engine;
        soaked.charge_air->water_kg_s = vehicle::water_flow_kg_s(engine, 1.0);
        EXPECT_EQ(soaked.charge_air->water_kg_s, kRaceWater_kg_s);
        const double peak_rad_s = engine::torque_peak_omega_rad_s(engine);
        for (int i = 0; i <= kBandSamples; ++i) {
            const double omega_rad_s = peak_rad_s + ((rated_rad_s - peak_rad_s) * i / kBandSamples);
            EXPECT_GT(engine::settled_net_torque_nm(soaked, omega_rad_s),
                      kMostDrowned * engine::settled_net_torque_nm(own, omega_rad_s))
                << "alternative " << alternative << " at " << omega_rad_s << " rad/s";
        }
    }
}

// No fuel curve is best everywhere (K-17): a promo tractor, its engine
// given the top teams' ranges, on the dry hard clay, which grips the most,
// in a gear tall enough not to spin, is lugged down below its rated speed
// and the low end pulls furthest, the top end far shorter; on a fast
// clay-sand it spins, its engine up at its governor, and the top end
// pulls furthest (by under a metre).
TEST(SupersportRuns, NoFuelCurveIsBestOnEveryTrack) {
    constexpr int kHeavier = 6;
    const data::SeasonDefinition promo = promo_season();
    const Trial heavy = lugging_trial(promo);
    const Trial fast = trial_of(promo, "ideal_clay_sand.toml", kHeavier, top_ranges());
    ASSERT_TRUE(sets_engine(heavy.puller, EngineSetting::kFuelCurve));
    const double heavy_low_m = fuel_curve_m(heavy, -1.0);
    const double fast_top_m = fuel_curve_m(fast, 1.0);
    EXPECT_GT(heavy_low_m, fuel_curve_m(heavy, 0.0) + 1.0);
    EXPECT_GT(heavy_low_m, fuel_curve_m(heavy, 1.0) + 10.0);
    EXPECT_GT(fast_top_m, fuel_curve_m(fast, 0.0));
    EXPECT_GT(fast_top_m, fuel_curve_m(fast, -1.0) + 0.5);
}

// The wastegate trades distance for the engine (K-17): a cap only takes
// power, so it never pulls further, but under the boost's wear limit the
// pull wears the engine far less.
TEST(SupersportRuns, AWastegateCapSavesTheEngineForDistance) {
    const Trial trial = trial_of(top_season(), "ideal_clay_sand.toml", 9, top_ranges());
    const engine::Params& engine = trial.puller.tractor.engine;
    ASSERT_TRUE(engine.durability.has_value());
    const engine::Durability wears = engine.durability.value_or(engine::Durability{});
    const run::Result open = tuned_pull(trial, [](vehicle::Tuning&) {});
    const run::Result capped = tuned_pull(trial, [](vehicle::Tuning& t) { t.wastegate = 1.0; });
    EXPECT_LT(capped.distance_m, open.distance_m);
    EXPECT_LT(engine::wear_of(wears, capped.stress), 0.6 * engine::wear_of(wears, open.stress));
}

crew::ReadingParams log_reading() {
    auto loaded = data::load_log_reading(std::string{TP_DATA_DIR} + "/crew/log_reading.toml",
                                         data::read_from_disk);
    if (!loaded.ok()) {
        throw std::runtime_error(loaded.error().message);
    }
    return loaded.value();
}

// `trial`'s pull with the fuel curve and the water as given, logged, and
// the crew chief's reading of it.
struct Read {
    double distance_m = 0.0;
    crew::Reading reading;
};

Read read_pull(const Trial& trial, double fuel_curve, double water) {
    Puller puller = trial.puller;
    vehicle::Tuning tuning = vehicle::as_built(puller.tractor);
    tuning.fuel_curve = fuel_curve;
    tuning.water = water;
    puller.tractor = vehicle::tuned(puller.tractor, tuning);
    session::PullLog log;
    const std::optional<run::Result> result =
        logged_pull(puller, trial.venue.sled, trial.venue.track, trial.rules, log);
    EXPECT_TRUE(result.has_value());
    return {.distance_m = result ? result->distance_m : 0.0,
            .reading = crew::read_log(
                log.samples(), crew::log_context(puller.tractor.engine, tuning), log_reading())};
}

std::optional<crew::Mark> mark_of(const crew::Reading& reading, crew::Sight sight) {
    const std::span marks{reading.marks.data(), reading.count};
    const auto it = std::ranges::find(marks, sight, &crew::Mark::sight);
    return it == marks.end() ? std::nullopt : std::optional{*it};
}

bool advises(const crew::Reading& reading) {
    const std::span marks{reading.marks.data(), reading.count};
    return std::ranges::any_of(marks,
                               [](const crew::Mark& m) { return m.advice != crew::Advice::kNone; });
}

// The crew chief reads each wrong setting off the log and says what to try
// (U-35): the top end on the dry hard clay, which grips the most bogs the engine (the low end),
// too much water drowns it (less water), and on a fast clay-sand the
// engine sits at its governor (the top end). Each piece of advice taken
// pulls further.
TEST(SupersportRuns, TheCrewChiefReadsEachWrongSetting) {
    constexpr int kHeavier = 6;
    const data::SeasonDefinition promo = promo_season();
    const Trial heavy = lugging_trial(promo);
    const Trial fast = trial_of(promo, "ideal_clay_sand.toml", kHeavier, top_ranges());

    const Read bogged = read_pull(heavy, 1.0, 0.0);
    const std::optional<crew::Mark> bog = mark_of(bogged.reading, crew::Sight::kBog);
    ASSERT_TRUE(bog.has_value());
    EXPECT_EQ(bog.value_or(crew::Mark{}).advice, crew::Advice::kFuelCurveLowEnd);
    // It bogs once the sled has grown heavy, well before the end.
    EXPECT_LT(bog.value_or(crew::Mark{}).from_m, 0.8 * bogged.distance_m);
    EXPECT_GT(read_pull(heavy, 0.0, 0.0).distance_m, bogged.distance_m + 4.0);
    EXPECT_GT(read_pull(heavy, -1.0, 0.0).distance_m, bogged.distance_m + 10.0);

    const Read drowned = read_pull(heavy, -1.0, 1.0);
    const std::optional<crew::Mark> wet = mark_of(drowned.reading, crew::Sight::kDrowned);
    ASSERT_TRUE(wet.has_value());
    EXPECT_EQ(wet.value_or(crew::Mark{}).advice, crew::Advice::kLessWater);
    EXPECT_GT(read_pull(heavy, -1.0, 0.5).distance_m, drowned.distance_m);

    const Read governed = read_pull(fast, 0.0, 0.0);
    const std::optional<crew::Mark> governor =
        mark_of(governed.reading, crew::Sight::kAtTheGovernor);
    ASSERT_TRUE(governor.has_value());
    EXPECT_EQ(governor.value_or(crew::Mark{}).advice, crew::Advice::kFuelCurveTopEnd);
    EXPECT_GT(read_pull(fast, 1.0, 0.0).distance_m, governed.distance_m);
}

// A well-set pull gets no advice (U-35): the low end and no water on the
// dry hard clay, the top end on the clay-sand, at either level.
TEST(SupersportRuns, AWellSetPullGetsNoAdvice) {
    constexpr int kHeavier = 6;
    const data::SeasonDefinition promo = promo_season();
    const data::SeasonDefinition top = top_season();
    EXPECT_FALSE(advises(read_pull(lugging_trial(promo), -1.0, 0.0).reading));
    EXPECT_FALSE(
        advises(read_pull(trial_of(promo, "ideal_clay_sand.toml", kHeavier, top_ranges()), 1.0, 0.0)
                    .reading));
    EXPECT_FALSE(advises(
        read_pull(trial_of(top, "dry_hard_clay.toml", kHeavier, top_ranges()), 0.0, 0.0).reading));
    EXPECT_FALSE(
        advises(read_pull(trial_of(top, "ideal_clay_sand.toml", kHeavier, top_ranges()), 1.0, 0.0)
                    .reading));
}

}  // namespace
}  // namespace tp::field
