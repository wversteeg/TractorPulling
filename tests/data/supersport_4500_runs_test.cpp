#include "tp/core/driver/driver.hpp"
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
// stopped short).
struct TopPull {
    double ground_kmh = 0.0;
    double to_the_line_s = 0.0;
};

constexpr double kDt_s = 0.001;
constexpr double kKmhPerM_s = 3.6;
constexpr double kMoved_m = 0.1;
constexpr double kLine_m = 100.0;
constexpr double kMiddleFrom_m = 40.0;
constexpr double kMiddleUntil_m = 60.0;

// The class's reference tractor (fully built on the stock turbo, the 9.0 l
// on the pulling final drive) in `gear`, as the reference driver drives
// it, pulling the top level's sled on `on`.
TopPull top_pull(const char* on, int gear) {
    const data::SeasonDefinition d = top_season();
    const data::EventDefinition& e = d.event;
    Puller puller = e.reference;
    puller.driver.gear = gear;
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
    return out;
}

// A top Supersport 4.5 t pull, as a video of the class's strongest tractor
// shows it: a full pull about 12 to 13 s after the sled first moved, over
// 30 km/h through the middle of the track. The class's fully built
// reference tractor, on its stock turbo, full-pulls the top level's sled
// on the clay-sand and the firm loam in 5th about as quickly.
TEST(SupersportRuns, ATopSupersport45FullPullsInAboutTwelveSeconds) {
    constexpr int kGear = 5;
    constexpr double kQuickest_s = 10.5;
    constexpr double kSlowest_s = 14.0;
    constexpr double kGround_kmh = 30.0;
    for (const char* on : {"ideal_clay_sand.toml", "firm_loam.toml"}) {
        const TopPull pull = top_pull(on, kGear);
        EXPECT_GT(pull.to_the_line_s, kQuickest_s) << on;
        EXPECT_LT(pull.to_the_line_s, kSlowest_s) << on;
        EXPECT_GT(pull.ground_kmh, kGround_kmh) << on;
    }
}

}  // namespace
}  // namespace tp::field
