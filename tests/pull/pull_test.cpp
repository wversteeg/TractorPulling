#include "tp/core/pull/pull.hpp"

#include "tp/core/hash/fnv1a.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>

#include "../sled/reference_sled.hpp"
#include "../track/reference_track.hpp"
#include "../vehicle/reference_vehicle.hpp"

namespace tp::pull {
namespace {

constexpr double kDt_s = 0.001;
constexpr double kSpunOutSlip = 0.9;

Model reference_model() {
    const auto model = Model::create({.tractor = vehicle::testing::reference_params(),
                                      .sled = sled::testing::reference_params(),
                                      .track = track::testing::reference_params()});
    if (!model) {
        std::abort();
    }
    return *model;
}

// A driver: idle in neutral, select the gear, rev up with the clutch
// pressed, slip it in over 3 s or dump it, and pull at full throttle until
// the engine stalls, the wheels spin with the sled stopped, or 100 m.
struct Driver {
    Model model = reference_model();
    State state = initial_state(model);
    Output last;
    bool stalled = false;
    bool spun_out = false;
    double max_tension_n = 0.0;
    // When the chain first pulled 5 kN, and the most the wheels slipped
    // within a second of letting the clutch go.
    double taut_s = -1.0;
    double launch_slip = 0.0;
    double resistance_at_20_m_n = 0.0;
    double resistance_at_50_m_n = 0.0;
    double steering_rad = 0.0;

    void drive(int gear, bool dump, double max_seconds = 90.0) {
        for (int i = 0; i < static_cast<int>(max_seconds / kDt_s); ++i) {
            const double t_s = i * kDt_s;
            vehicle::Input input{.throttle = t_s < 0.5 ? 0.0 : 1.0,
                                 .clutch_pedal = 1.0,
                                 .gear = t_s < 0.5 ? driveline::kNeutral : gear,
                                 .steering_rad = t_s < 3.0 ? 0.0 : steering_rad};
            if (t_s >= 3.0) {
                input.clutch_pedal = dump ? 0.0 : std::max(0.0, 1.0 - (t_s - 3.0) / 3.0);
            }
            last = step(state, model, input, kDt_s);
            max_tension_n = std::max(max_tension_n, last.chain.tension_n);
            constexpr double kTaut_n = 5000.0;
            if (taut_s < 0.0 && last.chain.tension_n > kTaut_n) {
                taut_s = t_s;
            }
            if (t_s >= 3.0 && t_s < 4.0) {
                launch_slip = std::max(launch_slip, last.tractor.slip_ratio);
            }
            if (state.sled.distance_m < 20.0) {
                resistance_at_20_m_n = last.sled.resistance_n;
            }
            if (state.sled.distance_m < 50.0) {
                resistance_at_50_m_n = last.sled.resistance_n;
            }
            if (!state.tractor.engine.running) {
                stalled = true;
                return;
            }
            if (t_s > 10.0 && state.sled.velocity_m_s == 0.0 &&
                last.tractor.slip_ratio > kSpunOutSlip) {
                spun_out = true;
                return;
            }
            if (state.sled.distance_m >= 100.0) {
                return;
            }
        }
    }
};

TEST(PullParams, NamesTheInvalidPart) {
    Params params{.tractor = vehicle::testing::reference_params(),
                  .sled = sled::testing::reference_params(),
                  .track = track::testing::reference_params()};
    EXPECT_EQ(validate(params), std::nullopt);
    params.sled.pushdown_ramp_m = 0.0;
    EXPECT_EQ(validate(params), ParamError::kSled);
    EXPECT_FALSE(Model::create(params).has_value());
    params = {.tractor = vehicle::testing::reference_params(),
              .sled = sled::testing::reference_params(),
              .track = track::testing::reference_params()};
    params.tractor.chassis.mass_kg = 0.0;
    EXPECT_EQ(validate(params), ParamError::kTractor);
    params = {.tractor = vehicle::testing::reference_params(),
              .sled = sled::testing::reference_params(),
              .track = track::testing::reference_params()};
    params.track.soil.moisture = -0.1;
    EXPECT_EQ(validate(params), ParamError::kTrack);
    params = {.tractor = vehicle::testing::reference_params(),
              .sled = sled::testing::reference_params(),
              .track = track::testing::reference_params(),
              .start_y_m = std::numeric_limits<double>::quiet_NaN()};
    EXPECT_EQ(validate(params), ParamError::kStartPosition);
}

// The team puts the sled off the centre line: the tractor stands in line
// with it, both straight down the track, and a straight pull stays on that
// line; after the pull the sled drives back to it.
TEST(Pull, StartsWhereTheTeamPutsTheSled) {
    constexpr double kOffset_m = -2.5;
    const auto model = Model::create({.tractor = vehicle::testing::reference_params(),
                                      .sled = sled::testing::reference_params(),
                                      .track = track::testing::reference_params(),
                                      .start_y_m = kOffset_m});
    if (!model) {
        FAIL() << "the pull was refused";
    }
    Driver run;
    run.model = *model;
    run.state = initial_state(run.model);
    EXPECT_EQ(run.state.tractor.chassis.lateral_position_m, kOffset_m);
    EXPECT_EQ(run.state.sled.lateral_position_m, kOffset_m);
    EXPECT_EQ(run.state.tractor.chassis.heading_rad, 0.0);
    // In line: the chain's pull has nothing sideways.
    EXPECT_DOUBLE_EQ(hitch_end(run.model, run.state).y_m, kOffset_m);
    EXPECT_DOUBLE_EQ(hook_end(run.model, run.state).y_m, kOffset_m);
    run.drive(6, false, 20.0);
    ASSERT_GT(run.state.sled.position_m - run.model.sled_start_m(), 10.0);
    EXPECT_NEAR(run.state.tractor.chassis.lateral_position_m, kOffset_m, 1e-6);
    EXPECT_NEAR(run.state.sled.lateral_position_m, kOffset_m, 1e-6);
    run.state.hooked = false;
    run.state.sled_mode = SledMode::kDrivingBack;
    run.state.sled.lateral_position_m = kOffset_m + 0.4;
    for (int i = 0; i < 200000 && run.state.sled.position_m > run.model.sled_start_m(); ++i) {
        step(run.state, run.model, vehicle::Input{}, kDt_s);
    }
    EXPECT_EQ(run.state.sled.position_m, run.model.sled_start_m());
    EXPECT_EQ(run.state.sled.lateral_position_m, kOffset_m);
}

TEST(Chain, PullsOnlyWhenStretched) {
    const sled::Chain chain = sled::testing::reference_params().chain;
    const ChainEnd hook{.x_m = 0.0, .z_m = 0.45};
    const ChainForce slack = chain_force(chain, {.x_m = 1.0, .z_m = 0.45}, hook);
    EXPECT_EQ(slack.tension_n, 0.0);
    const ChainForce taut = chain_force(chain, {.x_m = chain.length_m + 0.01, .z_m = 0.45}, hook);
    EXPECT_NEAR(taut.tension_n, chain.stiffness_n_per_m * 0.01, 1e-6);
    EXPECT_DOUBLE_EQ(taut.direction_x, 1.0);
    EXPECT_DOUBLE_EQ(taut.direction_z, 0.0);
}

// Stretched but closing fast, the damper would push: a chain never does.
TEST(Chain, NeverPushes) {
    const sled::Chain chain = sled::testing::reference_params().chain;
    const ChainForce closing =
        chain_force(chain, {.x_m = chain.length_m + 0.001, .z_m = 0.45, .velocity_x_m_s = -2.0},
                    {.x_m = 0.0, .z_m = 0.45});
    EXPECT_EQ(closing.tension_n, 0.0);
    const ChainForce opening =
        chain_force(chain, {.x_m = chain.length_m + 0.001, .z_m = 0.45, .velocity_x_m_s = 0.1},
                    {.x_m = 0.0, .z_m = 0.45});
    EXPECT_NEAR(opening.tension_n, chain.stiffness_n_per_m * 0.001 + chain.damping_n_s_per_m * 0.1,
                1e-6);
}

// The start line is at the sled's front, its hook, as it stands at the
// start: the sled's rear wheels start behind it by the hook's distance,
// and the tractor's rear axle stands ahead of it.
TEST(Model, StartLineIsAtTheSledsFront) {
    const Model model = reference_model();
    const State state = initial_state(model);
    EXPECT_EQ(model.sled_start_m(), state.sled.position_m);
    EXPECT_EQ(model.start_line_m(), state.sled.position_m + model.sled().hook_ahead_of_wheels_m);
    EXPECT_GT(state.tractor.chassis.position_m, model.start_line_m());
}

// The chain pulls along its own line: from a hitch above the hook it lifts
// the sled's front a little and pulls the hitch down. Nose-up on the
// wheelie bar, the hitch drops about 5 cm, level with the hook, and the
// chain runs flat.
TEST(Chain, RunsFromHookToHitch) {
    const Model model = reference_model();
    State state = initial_state(model);
    const chassis::Params& chassis = model.tractor().params().chassis;
    const double hook_x_m = state.sled.position_m + model.sled().hook_ahead_of_wheels_m;
    const auto direction_z = [&](double pitch_rad) {
        state.tractor.chassis.pitch_rad = pitch_rad;
        const chassis::Hitch hitch = chassis::hitch(chassis, state.tractor.chassis);
        return chain_force(model.sled().chain, {.x_m = hitch.x_m + 0.01, .z_m = hitch.z_m},
                           {.x_m = hook_x_m, .z_m = model.sled().hook_height_m})
            .direction_z;
    };
    EXPECT_NEAR(direction_z(0.0),
                (chassis.hitch_height_m - model.sled().hook_height_m) / model.sled().chain.length_m,
                1e-2);
    EXPECT_GT(direction_z(0.0), 0.0);
    EXPECT_LT(std::abs(direction_z(0.12)), 0.1 * direction_z(0.0));
}

// At the start line the chain lies slack: nothing pulls while the tractor
// idles in neutral.
TEST(Pull, StartsWithTheChainSlack) {
    Driver run;
    for (int i = 0; i < 3000; ++i) {
        run.last = step(run.state, run.model, {}, kDt_s);
        ASSERT_EQ(run.last.chain.tension_n, 0.0);
    }
    EXPECT_EQ(run.state.sled.distance_m, 0.0);
    EXPECT_EQ(run.state.tractor.chassis.position_m, 0.0);
}

// In its pulling gear the light class pulls on torque: the sled drags
// harder as the box moves forward, and after the push-down the engine lugs
// down and stalls with the tires still gripping, short of a full pull.
TEST(Pull, PullingGearStallsAfterThePushdown) {
    Driver run;
    run.drive(6, false);
    EXPECT_TRUE(run.stalled);
    const sled::Params& sled = run.model.sled();
    EXPECT_GT(run.state.sled.distance_m, sled.pushdown_start_m);
    EXPECT_LT(run.state.sled.distance_m, 100.0);
    EXPECT_GT(run.resistance_at_50_m_n, 1.1 * run.resistance_at_20_m_n);
    EXPECT_LT(run.last.tractor.slip_ratio, 0.2) << "below the grip peak at the stall";
}

// In a low gear the engine has torque to spare: the wheels break loose
// once the push-down loads the sled, and the run ends in wheelspin.
TEST(Pull, LowGearSpinsOutAfterThePushdown) {
    Driver run;
    run.drive(4, false);
    EXPECT_TRUE(run.spun_out);
    EXPECT_FALSE(run.stalled);
    EXPECT_GT(run.state.sled.distance_m, run.model.sled().pushdown_start_m);
}

// Dumping the clutch snaps the chain tight at once and spins the wheels:
// the rear tires squash under the chain's pull only as fast as they give,
// so the jolt finds them short of grip. Slipped in, the chain comes tight
// a second later with the wheels gripping.
TEST(Pull, DumpingTheClutchSnapsTheChain) {
    Driver slipped;
    slipped.drive(5, false, 10.0);
    Driver dumped;
    dumped.drive(5, true, 10.0);
    ASSERT_GT(dumped.taut_s, 0.0);
    EXPECT_LT(dumped.taut_s, 3.1);
    EXPECT_GT(slipped.taut_s, dumped.taut_s + 0.5);
    EXPECT_GT(dumped.launch_slip, 0.8);
    EXPECT_LT(slipped.launch_slip, 0.2);
}

// Tractor and sled move as one: the chain keeps them about its length
// apart all the way.
TEST(Pull, TheChainKeepsTractorAndSledTogether) {
    Driver run;
    run.drive(6, false, 20.0);
    const double gap_m = run.state.tractor.chassis.position_m - run.state.sled.position_m;
    const State start = initial_state(run.model);
    const double start_gap_m = start.tractor.chassis.position_m - start.sled.position_m;
    EXPECT_NEAR(gap_m, start_gap_m, 0.05);
}

// Off the hook the chain pulls neither end: the tractor drives away, and
// the sled stays where it was.
TEST(Pull, UnhookedTheChainPullsNothing) {
    Driver run;
    run.state.hooked = false;
    run.drive(6, false, 15.0);
    const State start = initial_state(run.model);
    EXPECT_EQ(run.max_tension_n, 0.0);
    EXPECT_EQ(run.state.sled.position_m, start.sled.position_m);
    EXPECT_EQ(run.state.sled.velocity_m_s, 0.0);
    EXPECT_GT(run.state.tractor.chassis.position_m - start.tractor.chassis.position_m, 10.0);
}

// Held, the sled stays put however hard the chain pulls: the tractor takes
// up the slack and stands on the stretched chain, its wheels spinning.
TEST(Pull, AHeldSledStaysPut) {
    Driver run;
    run.state.sled_mode = SledMode::kHeld;
    // Speeds it had before it was held do not move it, nor its hook.
    run.state.sled.velocity_m_s = 1.0;
    run.state.sled.lateral_velocity_m_s = 0.2;
    run.state.sled.yaw_rate_rad_s = 0.1;
    run.drive(4, false, 10.0);
    const State start = initial_state(run.model);
    EXPECT_GT(run.max_tension_n, 5000.0);
    EXPECT_EQ(run.state.sled.position_m, start.sled.position_m);
    EXPECT_EQ(run.state.sled.distance_m, 0.0);
    EXPECT_EQ(run.state.sled.velocity_m_s, 0.0);
    EXPECT_EQ(run.state.sled.lateral_velocity_m_s, 0.0);
    EXPECT_EQ(run.state.sled.yaw_rate_rad_s, 0.0);
    EXPECT_LT(run.state.tractor.chassis.position_m - start.tractor.chassis.position_m, 0.1);
}

// After a pull, off the chain, the operator runs the box back first, the
// sled standing; then the sled drives itself back: straight to the start
// line, at its own speed.
TEST(Pull, TheSledDrivesItselfBack) {
    Driver run;
    run.drive(6, false, 20.0);
    const double pulled_m = run.state.sled.position_m - run.model.sled_start_m();
    ASSERT_GT(pulled_m, 10.0);
    run.state.hooked = false;
    run.state.sled_mode = SledMode::kDrivingBack;
    run.state.sled.lateral_position_m = 0.4;
    run.state.sled.heading_rad = 0.05;
    const sled::Params& sled = run.model.sled();
    const double box_at_m =
        sled.box_start_ahead_of_wheels_m +
        (sled.box_end_ahead_of_wheels_m - sled.box_start_ahead_of_wheels_m) *
            std::min(run.state.sled.distance_m / sled.box_travel_distance_m, 1.0);
    const double box_back_s = (box_at_m - sled.box_start_ahead_of_wheels_m) / sled::kBoxBack_m_s;
    ASSERT_GT(box_back_s, 0.1);
    double previous_m = run.state.sled.position_m;
    double previous_travel_m = run.state.sled.distance_m;
    int steps = 0;
    const vehicle::Input idle{};
    // The box first: the sled stands while its travel winds back.
    while (run.state.sled.distance_m > 0.0 && steps < 100000) {
        step(run.state, run.model, idle, kDt_s);
        ASSERT_EQ(run.state.sled.position_m, previous_m);
        ASSERT_LT(run.state.sled.distance_m, previous_travel_m);
        previous_travel_m = run.state.sled.distance_m;
        ++steps;
    }
    EXPECT_NEAR(steps * kDt_s, box_back_s, 0.01);
    steps = 0;
    while (run.state.sled.position_m > run.model.sled_start_m() && steps < 100000) {
        step(run.state, run.model, idle, kDt_s);
        ASSERT_LT(run.state.sled.position_m, previous_m);
        ASSERT_GE(run.state.sled.lateral_position_m, 0.0);
        previous_m = run.state.sled.position_m;
        ++steps;
    }
    EXPECT_NEAR(steps * kDt_s, pulled_m / sled::kDriveBack_m_s, 0.01);
    EXPECT_EQ(run.state.sled.position_m, run.model.sled_start_m());
    EXPECT_EQ(run.state.sled.lateral_position_m, 0.0);
    EXPECT_EQ(run.state.sled.heading_rad, 0.0);
    EXPECT_EQ(run.state.sled.velocity_m_s, 0.0);
    EXPECT_EQ(run.state.sled.distance_m, 0.0);
    EXPECT_EQ(run.state.sled.berm_kg, 0.0);
    // There it stays.
    step(run.state, run.model, idle, kDt_s);
    EXPECT_EQ(run.state.sled.position_m, run.model.sled_start_m());
}

TEST(Chain, RunsSidewaysToAnOffsetHitch) {
    const sled::Chain chain{.length_m = 3.0, .stiffness_n_per_m = 1e5, .damping_n_s_per_m = 0.0};
    const ChainForce force = chain_force(chain, {.x_m = 4.0, .y_m = 0.5}, {.x_m = 0.0});
    const double span_m = std::sqrt(4.0 * 4.0 + 0.5 * 0.5);
    EXPECT_NEAR(force.direction_y, 0.5 / span_m, 1e-15);
    EXPECT_NEAR(force.tension_n, 1e5 * (span_m - 3.0), 1e-6);
}

// The sled follows the tractor sideways like a trailer: the same way, but
// later and less far.
TEST(Pull, SledFollowsTheTractorSideways) {
    Driver run;
    run.steering_rad = 0.02;
    run.drive(6, false, 20.0);
    const double tractor_m = run.state.tractor.chassis.lateral_position_m;
    const double sled_m = run.state.sled.lateral_position_m;
    EXPECT_GT(tractor_m, 1.0);
    EXPECT_GT(sled_m, 0.5 * tractor_m);
    EXPECT_LT(sled_m, tractor_m);
    EXPECT_GT(run.state.sled.heading_rad, 0.0);
}

// The dog-tail: when the tractor steers back after drifting to one side,
// the sled, still swinging out, ends up wider than the tractor. Near a
// chalk line the sled crosses it while the tractor stays in.
TEST(Pull, SledSwingsWideWhenTheTractorCorrects) {
    const Model model = reference_model();
    State state = initial_state(model);
    double widest_lead_m = 0.0;
    for (int i = 0; i < 22000; ++i) {
        const double t_s = i * kDt_s;
        // Drift left, steer back right, straighten.
        constexpr double kSteer_rad = 0.12;
        double steering_rad = 0.0;
        if (t_s >= 12.0 && t_s < 16.0) {
            steering_rad = -kSteer_rad;
        } else if (t_s >= 10.0 && t_s < 18.0) {
            steering_rad = kSteer_rad;
        }
        const vehicle::Input input{
            .throttle = t_s < 0.5 ? 0.0 : 1.0,
            .clutch_pedal = t_s < 3.0 ? 1.0 : std::max(0.0, 1.0 - (t_s - 3.0) / 3.0),
            .gear = t_s < 0.5 ? driveline::kNeutral : 6,
            .steering_rad = steering_rad};
        step(state, model, input, kDt_s);
        widest_lead_m = std::max(widest_lead_m, state.sled.lateral_position_m -
                                                    state.tractor.chassis.lateral_position_m);
    }
    EXPECT_GT(widest_lead_m, 0.5);
    // And it settles back in line behind the tractor.
    EXPECT_NEAR(state.sled.lateral_position_m, state.tractor.chassis.lateral_position_m, 0.05);
}

// Straight, then left, then right: exercises the chain at an angle.
double hash_steering_rad(double t_s) {
    if (t_s < 8.0) {
        return 0.0;
    }
    return t_s < 12.0 ? 0.05 : -0.05;
}

std::uint64_t pull_hash() {
    Driver run;
    hash::Fnv1a hash;
    for (int i = 0; i < 20000; ++i) {
        const double t_s = i * kDt_s;
        const vehicle::Input input{
            .throttle = t_s < 0.5 ? 0.0 : 1.0,
            .clutch_pedal = t_s < 3.0 ? 1.0 : std::max(0.0, 1.0 - (t_s - 3.0) / 3.0),
            .gear = t_s < 0.5 ? driveline::kNeutral : 6,
            .steering_rad = hash_steering_rad(t_s)};
        step(run.state, run.model, input, kDt_s);
        hash_append(hash, run.state);
    }
    return hash.value();
}

TEST(Pull, IsDeterministic) {
    EXPECT_EQ(pull_hash(), pull_hash());
}

// Regression hash; must match on every compiler, build type and platform.
TEST(Pull, MatchesRegressionHash) {
    EXPECT_EQ(pull_hash(), 0x2e6ad7907ae8a775ULL);
}

}  // namespace
}  // namespace tp::pull
