#include "tp/core/field/field.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/session/pull_log.hpp"
#include "tp/data/event/event_loader.hpp"
#include "tp/data/session/run_setup.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>

namespace tp::field {
namespace {

// The engine swings when its speed falls by this share of its rated speed
// and comes back by as much.
constexpr double kSwing_share = 0.1;

// How often the engine swings between the clutch first coming up and it
// being fully in, but for a tractor rearing onto its wheelie bar: its tires
// flare and catch as it bounces there, whatever the driver does: a swing
// that touches the bar at any point is left out whole.
int swings_in_the_launch(std::span<const session::LogSample> samples, double launch_s,
                         double rated_rad_s) {
    const double least_rad_s = kSwing_share * rated_rad_s;
    int swings = 0;
    bool falling = false;
    bool on_the_bar = false;
    double highest_rad_s = 0.0;
    double lowest_rad_s = 0.0;
    for (const session::LogSample& s : samples) {
        const auto time_s = static_cast<double>(s.time_s);
        if (time_s < launch_s) {
            continue;
        }
        if (time_s > launch_s + 1.0 && s.clutch_pedal <= 0.0F) {
            break;
        }
        const auto omega_rad_s = static_cast<double>(s.engine_omega_rad_s);
        const bool on_the_bar_now = s.wheelie_bar_load_n > 0.0F;
        on_the_bar = on_the_bar || on_the_bar_now;
        if (falling) {
            lowest_rad_s = std::min(lowest_rad_s, omega_rad_s);
            if (omega_rad_s > lowest_rad_s + least_rad_s) {
                swings += on_the_bar ? 0 : 1;
                falling = false;
                highest_rad_s = omega_rad_s;
                on_the_bar = on_the_bar_now;
            }
        } else {
            if (omega_rad_s > highest_rad_s) {
                highest_rad_s = omega_rad_s;
                on_the_bar = on_the_bar_now;
            }
            if (omega_rad_s < highest_rad_s - least_rad_s) {
                falling = true;
                lowest_rad_s = omega_rad_s;
            }
        }
    }
    return swings;
}

class LaunchRuns : public ::testing::TestWithParam<const char*> {};

// Every class's scripted puller lets the clutch in without swinging the
// engine up and down: it may dip once as the clutch bites, and come back.
TEST_P(LaunchRuns, TheEngineDoesNotSwing) {
    const auto loaded = data::load_event(std::filesystem::path{TP_DATA_DIR} / "events" /
                                         (std::string{GetParam()} + ".toml"));
    ASSERT_TRUE(loaded) << loaded.error().message;
    const data::EventDefinition& event = loaded.value();
    const Venue venue = data::venue(event.sled, event.track);
    const run::Rules rules = trial_pull_rules(event.rules, venue, event.rules.full_pull_m);
    for (int gear = event.variation.lowest_gear; gear <= event.variation.highest_gear; ++gear) {
        Puller puller = event.reference;
        puller.driver.gear = gear;
        const auto log = std::make_unique<session::PullLog>();
        ASSERT_TRUE(logged_pull(puller, venue.sled, venue.track, rules, *log)) << "gear " << gear;
        EXPECT_LE(swings_in_the_launch(log->samples(), puller.driver.launch_s,
                                       puller.tractor.engine.rated_omega_rad_s),
                  1)
            << "gear " << gear;
    }
}

INSTANTIATE_TEST_SUITE_P(Classes, LaunchRuns,
                         ::testing::Values("standard_3500", "sport_2500_top", "sport_4500_top",
                                           "supersport_3600_top", "supersport_4500_top",
                                           "pro_stock_top", "super_stock_top"),
                         [](const auto& test) { return std::string{test.param}; });

}  // namespace
}  // namespace tp::field
