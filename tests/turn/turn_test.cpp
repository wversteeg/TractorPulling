#include "tp/core/turn/turn.hpp"

#include "tp/core/clutch/clutch.hpp"
#include "tp/core/controls/controls.hpp"
#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/session/inspect.hpp"
#include "tp/core/session/session.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "../controls/reference_controls.hpp"
#include "../sled/reference_sled.hpp"
#include "../track/reference_track.hpp"
#include "../vehicle/reference_vehicle.hpp"

namespace tp::turn {
namespace {

constexpr double kDt_s = 0.001;
// The tires stop at the fenders; the body's pitch moves the hitch by less.
constexpr double kPitched_m = 1e-5;
constexpr run::Rules kRules{.track_length_m = 100.0,
                            .max_duration_s = 120.0,
                            .lane_width_m = 12.0,
                            .full_pull_line_m = 100.0};
// Behind the start line, beside the lane on its right.
constexpr Parking kParking{.x_m = -15.0, .y_m = -10.0};

pull::Model reference_model() {
    const auto model = pull::Model::create({.tractor = vehicle::testing::reference_params(),
                                            .sled = sled::testing::reference_params(),
                                            .track = track::testing::reference_params()});
    if (!model) {
        std::abort();
    }
    return *model;
}

// Moves the tractor, as a crane would, so its hitch stands `along_m` ahead
// of the sled's hook and `across_m` to its left (the sled is straight).
void place_hitch(const pull::Model& model, pull::State& state, double along_m, double across_m) {
    const HitchToHook now = hitch_to_hook(model, state);
    state.tractor.chassis.position_m += along_m - now.along_m;
    state.tractor.chassis.lateral_position_m += across_m - now.across_m;
}

// The chain's span from the hitch to the hook, the height between them
// included [m].
double chain_span_m(const pull::Model& model, const pull::State& state) {
    const pull::ChainEnd hitch = pull::hitch_end(model, state);
    const pull::ChainEnd hook = pull::hook_end(model, state);
    return std::hypot(hitch.x_m - hook.x_m, hitch.y_m - hook.y_m, hitch.z_m - hook.z_m);
}

// Moves the tractor straight ahead of the sled so the chain spans `span_m`
// from the hitch to the hook.
void place_span(const pull::Model& model, pull::State& state, double span_m) {
    const pull::ChainEnd hitch = pull::hitch_end(model, state);
    const pull::ChainEnd hook = pull::hook_end(model, state);
    const double dz_m = hitch.z_m - hook.z_m;
    place_hitch(model, state, std::sqrt(span_m * span_m - dz_m * dz_m), 0.0);
}

// The whole tractor beside the lane, out to its tires' outer edges.
TEST(Parking, MustBeBesideTheTrack) {
    constexpr vehicle::Footprint kWide{.half_width_m = 1.2};
    EXPECT_FALSE(validate(kParking, kRules, kWide));
    EXPECT_FALSE(validate({.x_m = 0.0, .y_m = 7.2}, kRules, kWide));
    EXPECT_EQ(validate({.x_m = 0.0, .y_m = 7.1}, kRules, kWide), ParamError::kInTheLane);
    EXPECT_EQ(validate({.x_m = 0.0, .y_m = -5.9}, kRules, {}), ParamError::kInTheLane);
    EXPECT_EQ(validate({.x_m = std::nan(""), .y_m = -10.0}, kRules, kWide), ParamError::kNotFinite);
}

// Turned square to the track, the tractor's length reaches across it:
// facing the lane its front tires must stay out, facing away its rear
// tires.
TEST(Parking, TurnedItsWholeLengthStaysOut) {
    constexpr vehicle::Footprint kTractor{.half_width_m = 1.2, .behind_m = 0.8, .ahead_m = 2.9};
    constexpr double kFacingLeft_rad = std::numbers::pi / 2.0;
    EXPECT_FALSE(
        validate({.x_m = -12.0, .y_m = -9.0, .heading_rad = kFacingLeft_rad}, kRules, kTractor));
    EXPECT_EQ(
        validate({.x_m = -12.0, .y_m = -8.8, .heading_rad = kFacingLeft_rad}, kRules, kTractor),
        ParamError::kInTheLane);
    EXPECT_FALSE(
        validate({.x_m = -12.0, .y_m = -6.9, .heading_rad = -kFacingLeft_rad}, kRules, kTractor));
    EXPECT_EQ(
        validate({.x_m = -12.0, .y_m = -6.1, .heading_rad = -kFacingLeft_rad}, kRules, kTractor),
        ParamError::kInTheLane)
        << "the rear tires in the lane";
}

TEST(Turn, StartsTurnedAsTheParking) {
    const pull::Model model = reference_model();
    const Parking turned{.x_m = -12.0, .y_m = -10.0, .heading_rad = std::numbers::pi / 2.0};
    const State state = from_the_parking(model, turned);
    EXPECT_DOUBLE_EQ(state.run.pull.tractor.chassis.heading_rad, turned.heading_rad);
}

TEST(Turn, StartsInTheParking) {
    const pull::Model model = reference_model();
    const State state = from_the_parking(model, kParking);
    EXPECT_EQ(state.stage, Stage::kToTheSled);
    EXPECT_TRUE(state.from_the_parking);
    EXPECT_FALSE(state.run.pull.hooked);
    EXPECT_EQ(state.run.pull.sled_mode, pull::SledMode::kHeld);
    const chassis::State& body = state.run.pull.tractor.chassis;
    EXPECT_EQ(body.position_m - model.start_line_m(), kParking.x_m);
    EXPECT_EQ(body.lateral_position_m, kParking.y_m);
    EXPECT_EQ(state.run.pull.tractor.driveline.gear, driveline::kNeutral);
    EXPECT_TRUE(state.run.pull.tractor.engine.running);
    // The sled stands at the start line, as for a pull from the line.
    EXPECT_EQ(state.run.pull.sled.position_m, model.sled_start_m());
}

// The chain hooks on with the tractor standing, its hitch ahead of the
// hook within the chain's length, near the sled's line and straight with
// it; anywhere else it does not.
TEST(Turn, HooksOnInFrontOfTheSled) {
    const pull::Model model = reference_model();
    const double chain_m = model.sled().chain.length_m;
    const auto hooks_at = [&](double along_m, double across_m, double turned_rad,
                              double speed_m_s) {
        State state = from_the_parking(model, kParking);
        state.run.pull.tractor.chassis.heading_rad = turned_rad;
        place_hitch(model, state.run.pull, along_m, across_m);
        state.run.pull.tractor.chassis.velocity_m_s = speed_m_s;
        return hooks_on(model, state.run.pull);
    };
    EXPECT_TRUE(hooks_at(0.8 * chain_m, 0.0, 0.0, 0.0));
    EXPECT_TRUE(hooks_at(0.2, 0.9 * kHookOffLine_m, 0.9 * kHookTurned_rad, -0.9 * kAtRest_m_s));
    EXPECT_FALSE(hooks_at(1.1 * chain_m, 0.0, 0.0, 0.0)) << "out of the chain's reach";
    EXPECT_FALSE(hooks_at(-0.2, 0.0, 0.0, 0.0)) << "behind the hook";
    EXPECT_FALSE(hooks_at(0.8 * chain_m, 1.1 * kHookOffLine_m, 0.0, 0.0)) << "off the line";
    EXPECT_FALSE(hooks_at(0.8 * chain_m, 0.0, 1.1 * kHookTurned_rad, 0.0)) << "turned";
    EXPECT_FALSE(hooks_at(0.8 * chain_m, 0.0, 0.0, -2.0 * kAtRest_m_s)) << "still moving";

    // Stepping hooks it on and moves on to taking up the slack.
    State state = from_the_parking(model, kParking);
    place_hitch(model, state.run.pull, 0.8 * chain_m, 0.0);
    step(state, model, kRules, kParking, {}, kDt_s);
    EXPECT_EQ(state.stage, Stage::kTakingUpSlack);
    EXPECT_TRUE(state.run.pull.hooked);
}

// Backing up too far, the rear tires stop against the sled's fenders: the
// tractor stands there, its hitch where the fenders hold it, and the chain
// hooks on. Clear of the sled to its side they do not hold.
TEST(Turn, TheFendersStopATractorBackingIntoTheSled) {
    const pull::Model model = reference_model();
    const double stop_m = fender_stop_m(model);
    ASSERT_GT(stop_m, 0.0);
    ASSERT_LT(stop_m, model.sled().chain.length_m);
    const auto backed_in = [&](double across_m) {
        State state = from_the_parking(model, kParking);
        place_hitch(model, state.run.pull, stop_m - 0.05, across_m);
        state.run.pull.tractor.chassis.velocity_m_s = -1.0;
        step(state, model, kRules, kParking, {}, kDt_s);
        return state;
    };
    const State state = backed_in(0.0);
    EXPECT_NEAR(hitch_to_hook(model, state.run.pull).along_m, stop_m, kPitched_m);
    EXPECT_NEAR(state.run.pull.tractor.chassis.velocity_m_s, 0.0, 1e-9);
    EXPECT_EQ(state.stage, Stage::kTakingUpSlack);

    const double beside_m =
        vehicle::footprint(model.tractor().params()).half_width_m + 0.5 * model.sled().body.width_m;
    EXPECT_GT(backed_in(0.95 * beside_m).run.pull.tractor.chassis.velocity_m_s, -0.9)
        << "its corner on the sled";
    EXPECT_LT(backed_in(1.05 * beside_m).run.pull.tractor.chassis.velocity_m_s, -0.9)
        << "beside the sled";
}

// After the pull too: backing off, the tractor stops at the fenders, and
// does not drive on through the sled with the chain on.
TEST(Turn, TheFendersStopATractorBackingOffAfterThePull) {
    const pull::Model model = reference_model();
    const double stop_m = fender_stop_m(model);
    State state = from_the_parking(model, kParking);
    state.stage = Stage::kReleasing;
    state.run.pull.hooked = true;
    state.run.result = run::Result{.ending = run::Ending::kStopped, .distance_m = 40.0};
    place_hitch(model, state.run.pull, stop_m - 0.05, 0.0);
    state.run.pull.tractor.chassis.velocity_m_s = -1.0;
    step(state, model, kRules, kParking, {.clutch_pedal = 1.0, .gear = driveline::kReverse}, kDt_s);
    EXPECT_NEAR(hitch_to_hook(model, state.run.pull).along_m, stop_m, kPitched_m);
    EXPECT_EQ(state.run.pull.tractor.chassis.velocity_m_s, 0.0);
    EXPECT_EQ(state.stage, Stage::kToTheParking) << "standing with the chain slack: off";
}

// The slack counts as taken up once the chain is within the ready band of
// tight (kReadyTautWithin_m): the driver creeps into it and stops, no jolt
// on the chain needed. Short of the band the creep goes on.
TEST(Turn, TheSlackIsTakenUpInTheReadyBand) {
    const pull::Model model = reference_model();
    const double chain_m = model.sled().chain.length_m;
    const auto after_a_step = [&](double span_m) {
        State state = from_the_parking(model, kParking);
        state.stage = Stage::kTakingUpSlack;
        state.run.pull.hooked = true;
        place_span(model, state.run.pull, span_m);
        EXPECT_NEAR(chain_slack_m(model, state.run.pull), chain_m - span_m, 1e-9);
        step(state, model, kRules, kParking, {.clutch_pedal = 1.0, .gear = 4}, kDt_s);
        return state.stage;
    };
    EXPECT_EQ(after_a_step(chain_m - 2.0 * kReadyTautWithin_m), Stage::kTakingUpSlack);
    EXPECT_EQ(after_a_step(chain_m - 0.5 * kReadyTautWithin_m), Stage::kWaitingForTheFlag);
    EXPECT_EQ(after_a_step(chain_m), Stage::kWaitingForTheFlag);

    // Creeping into the band: taken up at once, but the flag's count waits
    // until the tractor stands.
    State creeping = from_the_parking(model, kParking);
    creeping.stage = Stage::kTakingUpSlack;
    creeping.run.pull.hooked = true;
    place_span(model, creeping.run.pull, chain_m - 0.5 * kReadyTautWithin_m);
    creeping.run.pull.tractor.chassis.velocity_m_s = 0.5;
    step(creeping, model, kRules, kParking, {.clutch_pedal = 1.0, .gear = 4}, kDt_s);
    EXPECT_EQ(creeping.stage, Stage::kWaitingForTheFlag);
    step(creeping, model, kRules, kParking, {.clutch_pedal = 1.0, .gear = 4}, kDt_s);
    EXPECT_EQ(creeping.ready_steps, 0U) << "still moving";
}

// A pull that stopped short of the restart line may be pulled again from
// the start: the sled and the tractor back at the line, the chain on, the
// turn at taking up the slack, the result gone. Past the line it may not.
TEST(Turn, AShortPullMayBeRestarted) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    state.stage = Stage::kReleasing;
    state.run.pull.hooked = true;
    state.run.pull.sled.position_m += 12.0;
    state.run.result = run::Result{.ending = run::Ending::kSpunOut, .distance_m = 12.0};
    ASSERT_TRUE(may_restart(state));
    restart(state, model);
    const run::State fresh = run::start(model);
    EXPECT_EQ(state.stage, Stage::kTakingUpSlack);
    EXPECT_FALSE(state.run.result.has_value());
    EXPECT_TRUE(state.run.pull.hooked);
    EXPECT_EQ(state.run.pull.sled_mode, pull::SledMode::kHeld);
    EXPECT_EQ(state.run.pull.sled.position_m, fresh.pull.sled.position_m);
    EXPECT_EQ(state.run.pull.tractor.chassis.position_m, fresh.pull.tractor.chassis.position_m);
    EXPECT_EQ(state.run.pull.tractor.driveline.gear, driveline::kNeutral);
    EXPECT_EQ(state.run.steps, 0U);

    // Once only.
    state.stage = Stage::kReleasing;
    state.run.result = run::Result{.ending = run::Ending::kStalled, .distance_m = 5.0};
    EXPECT_FALSE(may_restart(state)) << "restarted once already";
    state.restarts = 0;
    EXPECT_TRUE(may_restart(state));
    state.stage = Stage::kToTheParking;
    EXPECT_FALSE(may_restart(state)) << "the chain off: too late";
    state.stage = Stage::kReleasing;
    state.run.result = run::Result{.ending = run::Ending::kTimedOut, .distance_m = 0.1};
    EXPECT_TRUE(may_restart(state)) << "a nudged sled that stood until the time ran out";
    state.run.result = run::Result{.ending = run::Ending::kStalled, .distance_m = kRestartBefore_m};
    EXPECT_FALSE(may_restart(state)) << "at the restart line";
    state.run.result = run::Result{.ending = run::Ending::kOutOfBounds,
                                   .distance_m = 0.0,
                                   .time_s = 0.0,
                                   .top_speed_m_s = 0.0,
                                   .out_of_bounds_at_m = 12.0};
    EXPECT_TRUE(may_restart(state)) << "out of bounds short of the restart line";
    state.run.result->out_of_bounds_at_m = kRestartBefore_m;
    EXPECT_FALSE(may_restart(state)) << "out of bounds at the restart line: disqualified";
}

// A pull whose engine broke is never pulled again; a restarted pull keeps
// its breakdown (the event's draw), and an engine broken at the start
// stays dead, the driver's clutch pressed or not.
TEST(Turn, ABrokenEngineIsNotRestarted) {
    const pull::Model model = reference_model();
    const run::Breakdown breakdown{.wear_before = 0.3, .draw = 0.25};
    State state = from_the_parking(model, kParking, breakdown);
    ASSERT_TRUE(state.run.breakdown.has_value());
    state.stage = Stage::kReleasing;
    state.run.result = run::Result{.ending = run::Ending::kSpunOut, .distance_m = 12.0};
    ASSERT_TRUE(may_restart(state));
    restart(state, model);
    EXPECT_EQ(state.run.breakdown.value_or(run::Breakdown{}).draw, breakdown.draw);
    EXPECT_EQ(state.run.breakdown.value_or(run::Breakdown{}).wear_before, breakdown.wear_before);

    state.stage = Stage::kReleasing;
    state.run.result = run::Result{
        .ending = run::Ending::kEngineBroke, .distance_m = 5.0, .breakage = engine::Breakage::kRod};
    EXPECT_FALSE(may_restart(state)) << "short of the restart line, but broken";

    State at_start = at_the_line(model, breakdown);
    at_start.run.broke = engine::Breakage::kRod;
    at_start.run.pull.tractor.engine.running = false;
    step(at_start, model, kRules, kParking, {.clutch_pedal = 1.0, .gear = 4}, kDt_s);
    EXPECT_FALSE(at_start.run.pull.tractor.engine.running) << "not started again";
}

// The driver's side of the hook-up: creep forward in 1st until the slack
// is taken up, then press the clutch and stand, putting `pulling_gear` in.
vehicle::Input hook_up_input(const State& state, double t_s, int pulling_gear) {
    if (state.stage == Stage::kTakingUpSlack) {
        return {.throttle = 0.3,
                .clutch_pedal = std::clamp(1.0 - 0.3 * t_s, 0.5, 1.0),
                .gear = t_s < 0.1 ? driveline::kNeutral : 1};
    }
    return {.clutch_pedal = 1.0, .gear = pulling_gear};
}

// Hooked, the tractor creeps forward on the held sled in 1st until the
// chain holds; then the driver stops and puts the pulling gear in, the
// pull not yet begun. The official waves the green flag once the tractor
// has stood ready for kFlagAfter_s. The sled has not moved, and the pull's
// clock starts at the flag, from a standstill, in the gear picked.
TEST(Turn, TheFlagGoesGreenOnceTheTractorStandsReady) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    place_hitch(model, state.run.pull, 0.8 * model.sled().chain.length_m, 0.0);
    step(state, model, kRules, kParking, {}, kDt_s);
    ASSERT_EQ(state.stage, Stage::kTakingUpSlack);

    bool waited = false;
    std::uint64_t ready_before_the_flag = 0;
    for (std::uint64_t steps = 0; state.stage != Stage::kPulling && steps < 30000; ++steps) {
        const double t_s = static_cast<double>(steps) * kDt_s;
        waited = waited || state.stage == Stage::kWaitingForTheFlag;
        ready_before_the_flag = state.ready_steps;
        step(state, model, kRules, kParking, hook_up_input(state, t_s, 4), kDt_s);
        ASSERT_EQ(state.run.pull.sled.position_m, model.sled_start_m());
        ASSERT_EQ(state.run.steps, 0U) << "no pull clock before the flag";
    }
    ASSERT_EQ(state.stage, Stage::kPulling);
    EXPECT_TRUE(waited);
    EXPECT_EQ(state.run.pull.sled_mode, pull::SledMode::kOnTheChain);
    EXPECT_EQ(static_cast<double>(ready_before_the_flag + 1), std::round(kFlagAfter_s / kDt_s));
    EXPECT_EQ(state.run.pull.tractor.driveline.gear, 4) << "the gear picked while waiting";
    EXPECT_LE(std::abs(state.run.pull.tractor.chassis.velocity_m_s), kAtRest_m_s);
    // The jolt that ended the creep has eased out of the chain.
    EXPECT_LE(chain_span_m(model, state.run.pull), model.sled().chain.length_m + kReadyStretched_m);
    EXPECT_FALSE(state.run.result);
}

// Waiting for the flag, moving or letting the clutch in lowers the flag:
// the count starts again. In neutral the clutch does not matter.
TEST(Turn, MovingOrLettingTheClutchInLowersTheFlag) {
    const pull::Model model = reference_model();
    const auto waiting = [&](double speed_m_s, vehicle::Input input) {
        State state = from_the_parking(model, kParking);
        state.stage = Stage::kWaitingForTheFlag;
        state.run.pull.hooked = true;
        state.ready_steps = 1500;
        state.run.pull.tractor.driveline.gear = input.gear;
        place_span(model, state.run.pull, model.sled().chain.length_m);
        state.run.pull.tractor.chassis.velocity_m_s = speed_m_s;
        step(state, model, kRules, kParking, input, kDt_s);
        return state;
    };
    const State ready = waiting(0.0, {.clutch_pedal = 1.0, .gear = 4});
    EXPECT_EQ(ready.ready_steps, 1501U) << "standing, the chain tight, the clutch pressed";
    EXPECT_EQ(waiting(0.0, {.clutch_pedal = 0.0, .gear = driveline::kNeutral}).ready_steps, 1501U)
        << "in neutral";
    const State moving = waiting(4.0 * kAtRest_m_s, {.clutch_pedal = 1.0, .gear = 4});
    EXPECT_EQ(moving.ready_steps, 0U);
    EXPECT_EQ(moving.stage, Stage::kWaitingForTheFlag);
    const State clutch_in = waiting(0.0, {.clutch_pedal = 0.0, .gear = 4});
    EXPECT_EQ(clutch_in.ready_steps, 0U) << "the clutch let in";
    EXPECT_EQ(clutch_in.stage, Stage::kWaitingForTheFlag);
}

// The green flag waits for the jolt to ease out of the chain: stretched
// past kReadyStretched_m, the tractor is not ready yet, however long the
// count has run.
TEST(Turn, AStretchedChainIsNotReady) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    state.stage = Stage::kWaitingForTheFlag;
    state.run.pull.hooked = true;
    state.ready_steps = 1500;
    place_span(model, state.run.pull, model.sled().chain.length_m + 0.05);
    step(state, model, kRules, kParking, {.clutch_pedal = 1.0, .gear = 4}, kDt_s);
    EXPECT_EQ(state.ready_steps, 0U);
    EXPECT_EQ(state.stage, Stage::kWaitingForTheFlag);
    EXPECT_LT(chain_span_m(model, state.run.pull), model.sled().chain.length_m + 0.05)
        << "eased back";
}

// Creeping into the held sled with the clutch slipping stretches the chain;
// pressing the clutch then lets it ease the tractor back by the stretch
// alone. Steel chain and shackles do not spring back like a rubber band:
// their damping takes the jolt's energy, so the tractor does not bounce
// back off the sled (with a fifth of the damping it went back 7 cm, at
// 0.14 m/s).
TEST(Turn, AJoltIntoTheHeldChainDoesNotThrowTheTractorBack) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    place_hitch(model, state.run.pull, 0.6 * model.sled().chain.length_m, 0.0);
    const auto input = [](double t_s) -> vehicle::Input {
        if (t_s < 0.1) {
            return {.clutch_pedal = 1.0, .gear = driveline::kNeutral};
        }
        if (t_s < 0.3) {
            return {.clutch_pedal = 1.0, .gear = 1};
        }
        if (t_s < 3.0) {
            return {.throttle = 0.4, .clutch_pedal = 0.5, .gear = 1};
        }
        return {.clutch_pedal = 1.0, .gear = 1};
    };
    constexpr int kPressedAt = 3000;
    constexpr int kSteps = 4500;
    double stretch_m = 0.0;
    double pressed_x_m = 0.0;
    double back_x_m = 0.0;
    double fastest_back_m_s = 0.0;
    for (int i = 0; i < kSteps; ++i) {
        const pull::Output out = step(state, model, kRules, kParking, input(i * kDt_s), kDt_s);
        const chassis::State& body = state.run.pull.tractor.chassis;
        if (i == kPressedAt - 1) {
            stretch_m = out.chain.tension_n / model.sled().chain.stiffness_n_per_m;
            pressed_x_m = body.position_m;
            back_x_m = body.position_m;
        }
        if (i >= kPressedAt) {
            back_x_m = std::min(back_x_m, body.position_m);
            fastest_back_m_s = std::min(fastest_back_m_s, body.velocity_m_s);
        }
    }
    ASSERT_GT(stretch_m, 0.01) << "the creep stretched the chain";
    ASSERT_NE(state.stage, Stage::kPulling);
    EXPECT_LE(pressed_x_m - back_x_m, stretch_m + 0.002) << "back by the stretch, no more";
    EXPECT_GT(fastest_back_m_s, -0.06) << "eased back, not thrown";
}

// Unhooking, the clutch let in lurches the tractor into the held sled's
// chain and stalls it there, in gear. The stretched chain drags it back
// until the tires hold it: the chain only ever eases, and the nose stays
// down. Held however hard the chain pulled, the tractor reared up against
// it until the state was no number any more.
TEST(Turn, AStalledTractorInGearSlidesBackOnAStretchedChain) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    state.stage = Stage::kReleasing;
    state.run.result = run::Result{.ending = run::Ending::kStopped, .distance_m = 40.0};
    pull::State& pull = state.run.pull;
    pull.hooked = true;
    ASSERT_EQ(pull.sled_mode, pull::SledMode::kHeld);
    pull.tractor.engine.omega_rad_s = 0.0;
    pull.tractor.engine.running = false;
    pull.tractor.driveline.gear = 4;
    constexpr double kStretch_m = 0.07;
    place_span(model, pull, model.sled().chain.length_m + kStretch_m);

    const vehicle::Input clutch_in{.clutch_pedal = 0.0, .gear = 4};
    const double stretched_n =
        step(state, model, kRules, kParking, clutch_in, kDt_s).chain.tension_n;
    double highest_n = 0.0;
    double highest_pitch_rad = 0.0;
    double last_n = stretched_n;
    for (int i = 0; i < 5000; ++i) {
        last_n = step(state, model, kRules, kParking, clutch_in, kDt_s).chain.tension_n;
        highest_n = std::max(highest_n, last_n);
        highest_pitch_rad = std::max(highest_pitch_rad, pull.tractor.chassis.pitch_rad);
    }
    ASSERT_TRUE(std::isfinite(pull.tractor.chassis.position_m));
    EXPECT_LE(highest_n, 1.05 * stretched_n) << "the chain's pull does not feed itself";
    EXPECT_LT(last_n, 0.5 * stretched_n) << "eased";
    constexpr double kNoseDown_rad = 0.2;
    EXPECT_LT(highest_pitch_rad, kNoseDown_rad);
}

// A pull that ends with the sled still rolling (here a full pull on a
// short track) leaves it on the chain until it has stopped; then it is
// held, standing still for good, its speeds all 0. The pull's rules hold
// until then: the gearbox goes down only by its powershift, as in the
// pull; once the sled stands any gear may be chosen again.
TEST(Turn, ASledStillRollingAfterThePullStopsBeforeItIsHeld) {
    const pull::Model model = reference_model();
    run::Rules short_track = kRules;
    short_track.track_length_m = 5.0;
    short_track.full_pull_line_m = 5.0;
    State state = from_the_parking(model, kParking);
    place_hitch(model, state.run.pull, 0.8 * model.sled().chain.length_m, 0.0);
    step(state, model, short_track, kParking, {}, kDt_s);
    ASSERT_EQ(state.stage, Stage::kTakingUpSlack);
    // Hooked up for 4th, then full throttle until the full pull, the
    // clutch let in over two seconds from the flag.
    double clutch = 1.0;
    for (int i = 0; state.stage != Stage::kReleasing && i < 60000; ++i) {
        const double t_s = i * kDt_s;
        vehicle::Input in = hook_up_input(state, t_s, 4);
        if (state.stage == Stage::kPulling) {
            clutch = std::max(clutch - 0.5 * kDt_s, 0.0);
            in = {.throttle = 1.0, .clutch_pedal = clutch, .gear = 4};
        }
        step(state, model, short_track, kParking, in, kDt_s);
    }
    ASSERT_EQ(state.stage, Stage::kReleasing);
    ASSERT_TRUE(state.run.result);
    EXPECT_EQ(state.run.result.value_or(run::Result{}).ending, run::Ending::kFullPull);
    EXPECT_GT(state.run.pull.sled.velocity_m_s, 0.0) << "still rolling at the result";
    EXPECT_EQ(state.run.pull.sled_mode, pull::SledMode::kOnTheChain);
    EXPECT_TRUE(pull_rules_apply(state)) << "the sled rolls on: still the pull";

    // Throttle closed, the clutch pressed, 1st asked for: it rolls to a stop
    // on the chain, and only then is held (here and unhooked at once: the
    // tractor stands with the chain slack). Until it stops the gearbox
    // stays above its floor; then 1st goes in.
    const driveline::Params& gearbox = model.tractor().driveline();
    const vehicle::Input stopping{
        .clutch_pedal = 1.0, .gear = 1, .brake_left = 1.0, .brake_right = 1.0};
    int steps = 0;
    bool floor_held = true;
    while (state.run.pull.sled_mode == pull::SledMode::kOnTheChain && steps < 30000) {
        const int floor = driveline::lowest_gear(state.run.pull.tractor.driveline, gearbox);
        step(state, model, short_track, kParking, stopping, kDt_s);
        floor_held = floor_held && floor > 1 && state.run.pull.tractor.driveline.gear >= floor;
        ++steps;
    }
    EXPECT_TRUE(floor_held) << "the powershift's floor holds while the sled rolls";
    EXPECT_NE(state.run.pull.sled_mode, pull::SledMode::kOnTheChain);
    EXPECT_EQ(state.run.pull.sled.velocity_m_s, 0.0) << "it stood when it was held";
    EXPECT_FALSE(pull_rules_apply(state));
    step(state, model, short_track, kParking, stopping, kDt_s);
    EXPECT_EQ(state.run.pull.tractor.driveline.gear, 1) << "the sled stands: any gear";
}

// In the easy layout the driver stands ready by letting go of the gas:
// the clutch assist takes the drive out and the brakes hold the tractor.
// Driven through the assist from hooking on to the green flag: creep in
// 1st on part throttle, then off the gas with 6th asked for.
TEST(Turn, OffTheGasTheEasyLayoutGetsTheFlag) {
    const pull::Model model = reference_model();
    const vehicle::Params& params = model.tractor().params();
    State state = from_the_parking(model, kParking);
    place_hitch(model, state.run.pull, 0.8 * model.sled().chain.length_m, 0.0);
    step(state, model, kRules, kParking, {}, kDt_s);
    ASSERT_EQ(state.stage, Stage::kTakingUpSlack);

    controls::AssistState assist;
    bool waited = false;
    bool held_by_the_brakes = false;
    for (int i = 0; state.stage != Stage::kPulling && i < 30000; ++i) {
        const bool creeping = state.stage == Stage::kTakingUpSlack;
        waited = waited || state.stage == Stage::kWaitingForTheFlag;
        const vehicle::Input input = controls::easy(
            creeping ? controls::EasyInput{.throttle = 0.3, .gear = 1}
                     : controls::EasyInput{.throttle = 0.0, .gear = 6},
            controls::testing::kReferenceEasy, assist, params, state.run.pull.tractor, kDt_s);
        held_by_the_brakes = held_by_the_brakes ||
                             (!creeping && input.brake_left == 1.0 && input.brake_right == 1.0);
        step(state, model, kRules, kParking, input, kDt_s);
        ASSERT_EQ(state.run.pull.sled.position_m, model.sled_start_m());
    }
    ASSERT_EQ(state.stage, Stage::kPulling);
    EXPECT_TRUE(waited);
    EXPECT_TRUE(held_by_the_brakes);
    EXPECT_EQ(state.run.pull.tractor.driveline.gear, 6);
}

// Backing off while waiting slackens the chain: the slack is to be taken
// up again, and the flag's count starts again.
TEST(Turn, ASlackChainIsTakenUpAgain) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    state.stage = Stage::kWaitingForTheFlag;
    state.run.pull.hooked = true;
    state.ready_steps = 900;
    place_hitch(model, state.run.pull, 0.5 * model.sled().chain.length_m, 0.0);
    step(state, model, kRules, kParking, {}, kDt_s);
    EXPECT_EQ(state.ready_steps, 0U);
    EXPECT_EQ(state.stage, Stage::kTakingUpSlack);
}

// After the pull the chain comes off once it is slack and the tractor
// stands: the sled then drives itself back.
TEST(Turn, TheChainComesOffOnceSlack) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    state.stage = Stage::kReleasing;
    state.run.pull.hooked = true;
    ASSERT_EQ(state.run.pull.sled_mode, pull::SledMode::kHeld);
    state.run.result = run::Result{.ending = run::Ending::kStopped, .distance_m = 40.0};
    const double chain_m = model.sled().chain.length_m;
    place_hitch(model, state.run.pull, chain_m - 0.5 * kReleaseSlack_m, 0.0);
    step(state, model, kRules, kParking, {}, kDt_s);
    EXPECT_EQ(state.stage, Stage::kReleasing) << "not slack enough";
    place_hitch(model, state.run.pull, chain_m - 2.0 * kReleaseSlack_m, 0.0);
    step(state, model, kRules, kParking, {}, kDt_s);
    EXPECT_EQ(state.stage, Stage::kToTheParking);
    EXPECT_FALSE(state.run.pull.hooked);
    EXPECT_EQ(state.run.pull.sled_mode, pull::SledMode::kDrivingBack);
}

// A pull that ended short of the restart line keeps the chain on while
// the driver may still pull again, however slack: a sled coasting up to a
// tractor that stopped first (a stall) slackens the chain at once, and the
// choice must not come off with it. Declined, the chain comes off.
TEST(Turn, TheChainStaysOnWhileTheRestartIsOpen) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    // Declined before it was on offer (in the pull): nothing.
    decline_restart(state);
    EXPECT_FALSE(state.restart_declined);
    state.stage = Stage::kReleasing;
    state.run.pull.hooked = true;
    state.run.result = run::Result{.ending = run::Ending::kStalled, .distance_m = 12.0};
    place_hitch(model, state.run.pull, model.sled().chain.length_m - 2.0 * kReleaseSlack_m, 0.0);
    for (int i = 0; i < 1000; ++i) {
        step(state, model, kRules, kParking, {.clutch_pedal = 1.0}, kDt_s);
    }
    EXPECT_EQ(state.stage, Stage::kReleasing);
    EXPECT_TRUE(state.run.pull.hooked);
    EXPECT_TRUE(may_restart(state));

    decline_restart(state);
    EXPECT_FALSE(may_restart(state));
    EXPECT_TRUE(state.restart_declined);
    step(state, model, kRules, kParking, {.clutch_pedal = 1.0}, kDt_s);
    EXPECT_EQ(state.stage, Stage::kToTheParking);
    EXPECT_FALSE(state.run.pull.hooked);
}

// Back in the parking, standing: the turn is over.
TEST(Turn, OverOnceParked) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    state.stage = Stage::kToTheParking;
    state.run.pull.tractor.chassis.lateral_position_m += 0.5 * kParkedWithin_m;
    step(state, model, kRules, kParking, {}, kDt_s);
    EXPECT_EQ(state.stage, Stage::kParked);

    State away = from_the_parking(model, kParking);
    away.stage = Stage::kToTheParking;
    away.run.pull.tractor.chassis.lateral_position_m += 1.5 * kParkedWithin_m;
    step(away, model, kRules, kParking, {}, kDt_s);
    EXPECT_EQ(away.stage, Stage::kToTheParking);
}

// Off the pull a stalled engine starts again once the clutch is pressed.
TEST(Turn, AStalledEngineStartsAgainOffThePull) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    state.run.pull.tractor.engine.running = false;
    state.run.pull.tractor.engine.omega_rad_s = 0.0;
    state.run.pull.tractor.driveline.gear = 2;
    step(state, model, kRules, kParking, {.clutch_pedal = 0.0, .gear = 2}, kDt_s);
    EXPECT_FALSE(state.run.pull.tractor.engine.running) << "the clutch is in";
    step(state, model, kRules, kParking, {.clutch_pedal = 1.0, .gear = 2}, kDt_s);
    EXPECT_TRUE(state.run.pull.tractor.engine.running);
}

// In the pull, before the sled has moved, a stall is no stop: the engine
// starts again once the clutch is pressed, ready to pull. Further on it is
// a stop (run::kStallRestartsWithin_m).
TEST(Turn, AStallBeforeTheSledMovesStartsAgain) {
    const pull::Model model = reference_model();
    State state = from_the_parking(model, kParking);
    state.run = run::start(model);
    state.stage = Stage::kPulling;
    state.run.pull.tractor.engine.running = false;
    state.run.pull.tractor.engine.omega_rad_s = 0.0;
    state.run.pull.tractor.driveline.gear = 6;
    step(state, model, kRules, kParking, {.clutch_pedal = 0.0, .gear = 6}, kDt_s);
    EXPECT_FALSE(state.run.pull.tractor.engine.running) << "the clutch is in";
    step(state, model, kRules, kParking, {.clutch_pedal = 1.0, .gear = 6}, kDt_s);
    EXPECT_TRUE(state.run.pull.tractor.engine.running);
    EXPECT_EQ(state.stage, Stage::kPulling);
    EXPECT_FALSE(state.run.result.has_value());
}

// ---- A whole turn, played through the session

struct Point {
    double x_m;
    double y_m;
};

// A scripted driver in the pro layout: follows a path of points by pure
// pursuit, forwards or in reverse, at a crawl; stops with the clutch
// pressed and both brakes on.
class Driver {
public:
    explicit Driver(const session::Snapshot& now) : now_(&now) {}

    // Steering towards the path, and whether its end is reached.
    session::Controls follow(std::span<const Point> path, int gear, bool reverse) {
        const double heading_rad = now_->tractor_heading_rad + (reverse ? std::numbers::pi : 0.0);
        if (path.empty()) {
            return stop(gear);
        }
        // A shorter path than the last one: its last point at most.
        const std::size_t last = path.size() - 1;
        std::size_t next = std::min(next_, last);
        while (next < last && distance_m(path[next]) < kLookAhead_m) {
            ++next;
        }
        next_ = next;
        const Point target = path[next];
        const double bearing_rad =
            std::atan2(target.y_m - now_->tractor_y_m, target.x_m - now_->tractor_x_m);
        const double alpha_rad = std::remainder(bearing_rad - heading_rad, 2.0 * std::numbers::pi);
        const double wheels_rad =
            std::atan(2.0 * kWheelbase_m * std::sin(alpha_rad) / kLookAhead_m);
        const double steering =
            std::clamp((reverse ? -wheels_rad : wheels_rad) / kMaxSteer_rad, -1.0, 1.0);
        ramp_ = std::min(ramp_ + kDt_s, 1.0);
        return {.throttle = 0.35, .clutch_pedal = 1.0 - ramp_, .gear = gear, .steering = steering};
    }

    [[nodiscard]] bool at_end(std::span<const Point> path) const {
        return next_ + 1 == path.size() && distance_m(path.back()) < kArrived_m;
    }

    // Clutch pressed, brakes on; ready for the next path.
    session::Controls stop(int gear) {
        next_ = 0;
        ramp_ = 0.0;
        return {.clutch_pedal = 1.0, .gear = gear, .brake_left = 1.0, .brake_right = 1.0};
    }

private:
    static constexpr double kLookAhead_m = 4.0;
    static constexpr double kArrived_m = 1.0;
    static constexpr double kWheelbase_m = 2.4;
    static constexpr double kMaxSteer_rad = 40.0 * std::numbers::pi / 180.0;

    [[nodiscard]] double distance_m(const Point& p) const {
        return std::hypot(p.x_m - now_->tractor_x_m, p.y_m - now_->tractor_y_m);
    }

    const session::Snapshot* now_;
    std::size_t next_ = 0;
    double ramp_ = 0.0;
};

// What a whole turn did.
struct Played {
    std::vector<Stage> stages;
    std::optional<run::Result> result;
    session::Snapshot end;
    bool hooked_while_pulling_off = false;
    /// The chain stayed on while the driver stood over the restart choice.
    bool held_for_the_choice = false;
    std::uint64_t hash = 0;
};

// The steps the driver stands over the restart choice before declining it.
constexpr int kChoosingSteps = 2000;

// The whole turn; with `lift_off_s`, the driver lifts off and brakes that
// long into the pull, stopping short of the restart line, stands over the
// choice for kChoosingSteps and declines it.
Played play_a_whole_turn(std::optional<double> lift_off_s = std::nullopt) {
    const session::Setup setup{.tractor = vehicle::testing::reference_params(),
                               .sled = sled::testing::reference_params(),
                               .ground = track::testing::reference_params(),
                               .rules = kRules,
                               .layout = session::Layout::kPro,
                               .easy = controls::testing::kReferenceEasy,
                               .pro = controls::testing::kReferencePro,
                               .parking = kParking};
    std::optional<session::Session> made = session::Session::create(setup);
    if (!made) {
        std::abort();
    }
    session::Session& session = *made;
    const session::Snapshot& now = session.current();
    Driver driver{now};
    Played played;
    const double chain_m = setup.sled.chain.length_m;

    // Out of the parking, along the lane's right and into it, past the
    // sled; then straight back to it.
    const std::array to_the_lane{Point{0.0, -10.0}, Point{10.0, -8.0}, Point{18.0, -3.0},
                                 Point{24.0, 0.0}, Point{32.0, 0.0}};
    const std::array back_to_the_sled{Point{20.0, 0.0}, Point{-20.0, 0.0}};
    bool backing = false;
    // The pull: the slack taken up in 6th, then full throttle.
    double pull_clutch = 1.0;
    // Home: round to the right and back along the lane's right.
    std::vector<Point> home;
    bool released = false;
    int pulling_steps = 0;
    int choosing_steps = 0;

    for (int step = 0; step < 600000 && !(session.over() && now.sled_back); ++step) {
        if (played.stages.empty() || played.stages.back() != now.stage) {
            played.stages.push_back(now.stage);
        }
        session::Controls controls;
        switch (now.stage) {
            case Stage::kToTheSled:
                if (!backing) {
                    controls = driver.follow(to_the_lane, 2, false);
                    if (driver.at_end(to_the_lane) || now.tractor_x_m > 32.0) {
                        backing = true;
                        controls = driver.stop(2);
                    }
                } else if (std::abs(now.tractor_speed_m_s) > 0.01 && now.gear != -1) {
                    controls = driver.stop(driveline::kNeutral);
                } else if (now.hitch_along_m < 0.75 * chain_m) {
                    controls = driver.stop(driveline::kReverse);
                } else {
                    controls = driver.follow(back_to_the_sled, driveline::kReverse, true);
                }
                break;
            case Stage::kTakingUpSlack:
                // Creep in 1st until the chain holds.
                pull_clutch = std::max(pull_clutch - 0.4 * kDt_s, 0.55);
                controls = {.throttle = 0.3, .clutch_pedal = pull_clutch, .gear = 1};
                break;
            case Stage::kWaitingForTheFlag:
                // Stand ready in 6th, the clutch pressed.
                pull_clutch = 1.0;
                controls = {.clutch_pedal = 1.0, .gear = 6};
                break;
            case Stage::kPulling:
                pull_clutch = std::max(pull_clutch - 0.5 * kDt_s, 0.0);
                controls = {.throttle = 1.0, .clutch_pedal = pull_clutch, .gear = 6};
                if (lift_off_s && ++pulling_steps * kDt_s >= *lift_off_s) {
                    controls = driver.stop(6);
                }
                break;
            case Stage::kReleasing:
                if (session.may_restart()) {
                    // Standing over the choice: the chain stays on.
                    controls = driver.stop(driveline::kNeutral);
                    if (choosing_steps == 0) {
                        played.held_for_the_choice = true;
                    }
                    played.held_for_the_choice = played.held_for_the_choice && now.chain_hooked;
                    if (++choosing_steps >= kChoosingSteps) {
                        session.decline_restart();
                    }
                    break;
                }
                // Stand, then reverse a little; it comes off by itself.
                if (now.gear != driveline::kReverse) {
                    controls =
                        driver.stop(std::abs(now.tractor_speed_m_s) > 0.01 ? driveline::kNeutral
                                                                           : driveline::kReverse);
                } else {
                    const std::array straight_back{Point{now.tractor_x_m - 10.0, 0.0}};
                    controls = driver.follow(straight_back, driveline::kReverse, true);
                    if (now.hitch_to_hook_m < chain_m - 2.0 * kReleaseSlack_m) {
                        controls = driver.stop(driveline::kReverse);
                    }
                }
                break;
            case Stage::kToTheParking: {
                if (!released) {
                    released = true;
                    const double x0 = now.tractor_x_m;
                    for (int i = 0; i <= 8; ++i) {
                        const double a = std::numbers::pi * i / 8.0;
                        home.push_back({x0 + 3.0 + 5.0 * std::sin(a), -5.0 + 5.0 * std::cos(a)});
                    }
                    home.push_back({0.0, -10.0});
                    home.push_back({kParking.x_m, kParking.y_m});
                }
                const bool rolling_back = now.gear != 2 && std::abs(now.tractor_speed_m_s) > 0.01;
                const bool home_now =
                    std::hypot(now.tractor_x_m - kParking.x_m, now.tractor_y_m - kParking.y_m) <
                    0.5 * kParkedWithin_m;
                if (rolling_back || home_now) {
                    controls = driver.stop(driveline::kNeutral);
                } else {
                    controls = driver.follow(home, 2, false);
                }
                break;
            }
            case Stage::kClearingTheSled:
            case Stage::kPickedUp:
            case Stage::kTowedBack:
            case Stage::kParked:
                controls = driver.stop(driveline::kNeutral);
                break;
        }
        session.advance(controls, kSimulationStepNs);
        played.hooked_while_pulling_off = played.hooked_while_pulling_off ||
                                          (now.stage == Stage::kToTheParking && now.chain_hooked);
    }
    if (played.stages.back() != now.stage) {
        played.stages.push_back(now.stage);
    }
    played.result = session.result();
    played.end = now;
    played.hash = session.hash();
    return played;
}

// The whole turn as the game plays it, every stage in order: out of the
// parking, backing up to the sled, the slack taken up, the flag, the pull,
// the chain off, and back to the parking as the sled drives itself back.
TEST(Turn, AWholeTurnFromTheParkingAndBack) {
    const Played played = play_a_whole_turn();
    const std::vector<Stage> in_order{
        Stage::kToTheSled, Stage::kTakingUpSlack, Stage::kWaitingForTheFlag,
        Stage::kPulling,   Stage::kReleasing,     Stage::kToTheParking,
        Stage::kParked};
    EXPECT_EQ(played.stages, in_order);
    if (!played.result) {
        FAIL() << "the pull did not end";
    }
    const run::Result& result = *played.result;
    // Driving to the sled and away crosses the chalk lines freely: only the
    // pull counts them.
    EXPECT_NE(result.ending, run::Ending::kOutOfBounds);
    EXPECT_GT(result.distance_m, 20.0);
    EXPECT_EQ(played.end.pulled_m, 0.0);
    EXPECT_EQ(played.end.sled_y_m, 0.0);
    EXPECT_TRUE(played.end.sled_back);
    EXPECT_FALSE(played.end.chain_hooked);
    EXPECT_FALSE(played.hooked_while_pulling_off);
    EXPECT_LT(
        std::hypot(played.end.tractor_x_m - kParking.x_m, played.end.tractor_y_m - kParking.y_m),
        kParkedWithin_m);
    // The pull's clock ran from the flag to the sled's stop only.
    EXPECT_EQ(played.end.time_s, result.time_s);
}

// A whole turn that stops short of the restart line: the chain stays on
// while the driver stands over the choice; declined, it comes off as they
// back away, and the turn ends in the parking with the short pull counted.
TEST(Turn, ADeclinedRestartEndsTheTurnInTheParking) {
    constexpr double kLiftOff_s = 4.0;
    const Played played = play_a_whole_turn(kLiftOff_s);
    if (!played.result) {
        FAIL() << "the pull did not end";
    }
    EXPECT_LT(played.result->distance_m, kRestartBefore_m);
    EXPECT_TRUE(played.held_for_the_choice);
    EXPECT_EQ(played.stages.back(), Stage::kParked);
    EXPECT_FALSE(played.end.chain_hooked);
    EXPECT_TRUE(played.end.sled_back);
}

TEST(Turn, AWholeTurnIsDeterministic) {
    EXPECT_EQ(play_a_whole_turn().hash, play_a_whole_turn().hash);
}

// The pull over, the sled held, the tractor standing with the chain slack.
State after_the_pull(const pull::Model& model, double pulled_m) {
    State state = from_the_parking(model, kParking);
    state.stage = Stage::kReleasing;
    state.run.result =
        run::Result{.ending = run::Ending::kStopped, .distance_m = pulled_m, .breakage = {}};
    state.run.pull.hooked = true;
    state.run.pull.sled.position_m += pulled_m;
    state.run.pull.tractor.chassis.heading_rad = 0.0;
    place_span(model, state.run.pull, model.sled().chain.length_m - 2.0 * kReleaseSlack_m);
    return state;
}

// Drives on in first gear until the pickup has the tractor.
vehicle::Input drive_clear(const State& state) {
    if (state.stage != Stage::kClearingTheSled) {
        return {.clutch_pedal = 1.0};
    }
    const bool in_gear = state.run.pull.tractor.driveline.gear == 1;
    return {.throttle = 0.6, .clutch_pedal = in_gear ? 0.0 : 1.0, .gear = 1};
}

// Where a class is towed back: the chain off, the tractor drives about ten
// metres clear of the sled, is stopped, raised and towed into its bay with
// its engine idling, while the sled drives itself back.
TEST(Turn, ATowedClassIsPickedUpClearOfTheSled) {
    const pull::Model model = reference_model();
    Parking parking = kParking;
    parking.y_m = -14.0;
    parking.heading_rad = std::numbers::pi / 2.0;
    parking.towed_back = true;
    State state = after_the_pull(model, 60.0);
    const pull::State& pull = state.run.pull;
    const double unhooked_at_m = pull.tractor.chassis.position_m;
    std::vector<Stage> stages{state.stage};
    double picked_up_at_m = 0.0;
    double most_pitch_rad = 0.0;
    for (int i = 0; i < 200000 && state.stage != Stage::kParked; ++i) {
        const pull::Output out = step(state, model, kRules, parking, drive_clear(state), kDt_s);
        if (stages.back() == Stage::kTowedBack && pull.tractor.chassis.velocity_m_s > 0.5) {
            ASSERT_NEAR(out.tractor.slip_ratio, 0.0, 0.01) << "its wheels roll along";
        }
        if (stages.back() != state.stage) {
            stages.push_back(state.stage);
            if (state.stage == Stage::kPickedUp) {
                picked_up_at_m = pull.tractor.chassis.position_m;
            }
        }
        if (state.stage == Stage::kTowedBack) {
            most_pitch_rad = std::max(most_pitch_rad, pull.tractor.chassis.pitch_rad);
        }
        ASSERT_TRUE(pull.tractor.engine.running) << "it idles on, cooling down";
    }
    EXPECT_EQ(stages, (std::vector<Stage>{Stage::kReleasing, Stage::kClearingTheSled,
                                          Stage::kPickedUp, Stage::kTowedBack, Stage::kParked}));
    EXPECT_GE(picked_up_at_m - unhooked_at_m, kClearOfSled_m);
    EXPECT_LT(picked_up_at_m - unhooked_at_m, kClearOfSled_m + 3.0);
    EXPECT_NEAR(most_pitch_rad * vehicle::pickup_hook_ahead_m(model.tractor().params()),
                tow::kRaise_m, 1e-9);
    const chassis::State& body = pull.tractor.chassis;
    EXPECT_NEAR(body.position_m, model.start_line_m() + parking.x_m, 0.8);
    EXPECT_NEAR(body.lateral_position_m, parking.y_m, 0.8);
    EXPECT_NEAR(body.heading_rad, -parking.heading_rad, 0.25) << "nose away from the lane";
    EXPECT_NEAR(body.pitch_rad, 0.0, 0.01);
    EXPECT_FALSE(to_be_towed(state, kParking));
}

// Only driving on takes the tractor clear of the sled: backing up to it
// leaves it further to go.
TEST(Turn, BackingUpDoesNotClearTheSled) {
    const pull::Model model = reference_model();
    Parking parking = kParking;
    parking.towed_back = true;
    State state = after_the_pull(model, 60.0);
    step(state, model, kRules, parking, {.clutch_pedal = 1.0}, kDt_s);
    ASSERT_EQ(state.stage, Stage::kClearingTheSled);
    chassis::State& body = state.run.pull.tractor.chassis;
    body.position_m = state.unhooked_x_m - 4.0;
    EXPECT_NEAR(clear_to_go_m(state), kClearOfSled_m + 4.0, 0.01);
    body.position_m = state.unhooked_x_m + 4.0;
    EXPECT_NEAR(clear_to_go_m(state), kClearOfSled_m - 4.0, 0.01);
}

// A driver who does not drive on is fetched all the same, where they stand.
TEST(Turn, ADriverWhoStaysPutIsFetchedInTime) {
    const pull::Model model = reference_model();
    Parking parking = kParking;
    parking.towed_back = true;
    State state = after_the_pull(model, 60.0);
    int steps = 0;
    while (state.stage != Stage::kPickedUp && steps < 100000) {
        step(state, model, kRules, parking, {.clutch_pedal = 1.0}, kDt_s);
        ++steps;
    }
    EXPECT_NEAR(steps * kDt_s, kClearWithin_s, 1.0);
    EXPECT_NEAR(state.run.pull.tractor.chassis.position_m, state.unhooked_x_m, 0.1);
}

// A broken engine does not drive off: its tractor is fetched where it
// stands in any class, the chain taken off though it cannot back away.
TEST(Turn, ABrokenTractorIsFetchedWhereItStands) {
    const pull::Model model = reference_model();
    State state = after_the_pull(model, 40.0);
    place_span(model, state.run.pull, model.sled().chain.length_m);
    state.run.result = run::Result{.ending = run::Ending::kEngineBroke,
                                   .distance_m = 40.0,
                                   .breakage = engine::Breakage::kRod};
    state.run.broke = engine::Breakage::kRod;
    state.run.pull.tractor.engine.running = false;
    state.run.pull.tractor.engine.omega_rad_s = 0.0;
    const double at_m = state.run.pull.tractor.chassis.position_m;
    EXPECT_TRUE(to_be_towed(state, kParking));
    for (int i = 0; i < 200000 && state.stage != Stage::kTowedBack; ++i) {
        step(state, model, kRules, kParking, {.clutch_pedal = 1.0}, kDt_s);
        ASSERT_NE(state.stage, Stage::kClearingTheSled);
        ASSERT_FALSE(state.run.pull.tractor.engine.running);
        if (state.stage == Stage::kPickedUp) {
            ASSERT_NEAR(state.run.pull.tractor.chassis.position_m, at_m, 0.1);
        }
    }
    EXPECT_EQ(state.stage, Stage::kTowedBack);
    EXPECT_FALSE(state.run.pull.hooked);
}

// The pickup sets off while the pull still slows down, once no restart can
// follow; not where the tractors drive back.
TEST(Turn, ThePickupIsCalledAsThePullSlowsDown) {
    const pull::Model model = reference_model();
    Parking parking = kParking;
    parking.towed_back = true;
    const auto phase_after = [&](double pulled_m, double share_of_top, const Parking& at) {
        State state = from_the_parking(model, at);
        state.stage = Stage::kPulling;
        state.run.top_speed_m_s = 5.0;
        pull::State& pull = state.run.pull;
        pull.hooked = true;
        pull.sled_mode = pull::SledMode::kOnTheChain;
        pull.sled.position_m += pulled_m;
        pull.sled.velocity_m_s = share_of_top * state.run.top_speed_m_s;
        pull.tractor.chassis.heading_rad = 0.0;
        pull.tractor.chassis.velocity_m_s = pull.sled.velocity_m_s;
        place_span(model, pull, model.sled().chain.length_m);
        step(state, model, kRules, at, {.throttle = 1.0, .clutch_pedal = 1.0}, kDt_s);
        EXPECT_EQ(state.stage, Stage::kPulling);
        return state.tow.phase;
    };
    EXPECT_EQ(phase_after(60.0, 0.9, parking), tow::Phase::kWaiting) << "still going well";
    EXPECT_EQ(phase_after(60.0, 0.5, parking), tow::Phase::kComing);
    EXPECT_EQ(phase_after(20.0, 0.5, parking), tow::Phase::kWaiting) << "may be restarted";
    EXPECT_EQ(phase_after(60.0, 0.5, kParking), tow::Phase::kWaiting) << "drives back itself";
}

// The pickup waits at the end of the track, beside the pile and clear of
// its foot, wherever the full-pull line in force is.
TEST(Turn, ThePickupWaitsBesideThePile) {
    constexpr terrain::Mound kPile{.x_m = 135.0,
                                   .height_m = 2.6,
                                   .half_length_m = 5.0,
                                   .half_width_m = 5.5,
                                   .end_length_m = 4.0};
    const auto model = pull::Model::create({.tractor = vehicle::testing::reference_params(),
                                            .sled = sled::testing::reference_params(),
                                            .track = track::testing::reference_params(),
                                            .pile = kPile});
    if (!model) {
        FAIL() << "invalid model";
    }
    run::Rules further = kRules;
    further.full_pull_line_m = 120.0;
    for (const run::Rules& rules : {kRules, further}) {
        const tow::Pose waiting = tow::waiting_place(tow_site(*model, rules, kParking));
        EXPECT_DOUBLE_EQ(waiting.x_m - model->start_line_m(), kPile.x_m);
        EXPECT_LT(waiting.y_m, -(kPile.half_width_m + kPile.end_length_m + 1.3))
            << "its near wheels off the foot, on the parking's side";
        EXPECT_EQ(terrain::spot(model->pile(), waiting.x_m, waiting.y_m).height_m, 0.0);
    }
}

pull::Model model_with_a_pile() {
    const auto model = pull::Model::create({.tractor = vehicle::testing::reference_params(),
                                            .sled = sled::testing::reference_params(),
                                            .track = track::testing::reference_params(),
                                            .pile = {.x_m = 135.0,
                                                     .height_m = 1.5,
                                                     .half_length_m = 5.0,
                                                     .half_width_m = 6.0,
                                                     .end_length_m = 3.0}});
    if (!model) {
        std::abort();
    }
    return *model;
}

// The pickup keeps off the pile past the track's end while it hooks on: a
// tractor that got nearly there drives less far, or not at all.
TEST(Turn, ATractorNearThePileDrivesLessFar) {
    const pull::Model model = model_with_a_pile();
    Parking parking = kParking;
    parking.towed_back = true;
    const auto clear_by_m = [&](double pulled_m) {
        State state = after_the_pull(model, pulled_m);
        step(state, model, kRules, parking, {.clutch_pedal = 1.0}, kDt_s);
        EXPECT_EQ(state.stage, Stage::kClearingTheSled);
        return state.clear_by_m;
    };
    EXPECT_EQ(clear_by_m(60.0), kClearOfSled_m);
    const double near_m = clear_by_m(109.0);
    EXPECT_GT(near_m, 0.0);
    EXPECT_LT(near_m, kClearOfSled_m);
    EXPECT_EQ(clear_by_m(125.0), 0.0);
}

// Stopped too close to the pile, or over it, for the pickup to get at the
// nose without driving onto it: the driver backs off, however long it takes,
// and only then does the pickup set off.
TEST(Turn, ThePickupWaitsUntilTheTractorHasBackedOffThePile) {
    const pull::Model model = model_with_a_pile();
    Parking parking = kParking;
    parking.towed_back = true;
    State state = after_the_pull(model, 122.0);
    chassis::State& body = state.run.pull.tractor.chassis;
    const auto stand = [&](int steps) {
        for (int i = 0; i < steps && state.stage != Stage::kPickedUp; ++i) {
            step(state, model, kRules, parking, {.clutch_pedal = 1.0}, kDt_s);
        }
    };
    stand(2 * static_cast<int>(kClearWithin_s / kDt_s));
    EXPECT_EQ(state.stage, Stage::kClearingTheSled);
    EXPECT_EQ(state.tow.phase, tow::Phase::kWaiting);
    EXPECT_EQ(clear_to_go_m(state), 0.0) << "not told to drive on";
    const double straight_m = make_room_m(state, model, kRules, parking);
    EXPECT_GT(straight_m, 5.0);
    body.heading_rad = -0.8;
    EXPECT_LT(make_room_m(state, model, kRules, parking), straight_m - 3.0)
        << "the nose to the return lane, less room is needed";
    body.heading_rad = 0.0;
    body.position_m -= straight_m + 0.1;
    stand(5000);
    EXPECT_EQ(state.stage, Stage::kPickedUp);
    EXPECT_EQ(make_room_m(state, model, kRules, parking), 0.0);
}

// With a broken engine it cannot back off: the officials push it.
TEST(Turn, ABrokenTractorIsPushedBackFromThePile) {
    const pull::Model model = model_with_a_pile();
    State state = after_the_pull(model, 118.0);
    state.run.result = run::Result{.ending = run::Ending::kEngineBroke,
                                   .distance_m = 118.0,
                                   .breakage = engine::Breakage::kRod};
    state.run.broke = engine::Breakage::kRod;
    state.run.pull.tractor.engine.running = false;
    state.run.pull.tractor.engine.omega_rad_s = 0.0;
    const double at_m = state.run.pull.tractor.chassis.position_m;
    for (int i = 0; i < 60000 && state.stage != Stage::kPickedUp; ++i) {
        step(state, model, kRules, kParking, {.clutch_pedal = 1.0}, kDt_s);
    }
    EXPECT_EQ(state.stage, Stage::kPickedUp);
    EXPECT_LT(state.run.pull.tractor.chassis.position_m, at_m - 1.0);
}

// Pushed along its own line, not slid sideways; one across the track is
// dragged up it.
TEST(Turn, TheOfficialsPushATurnedTractorAlongItsLine) {
    const pull::Model model = model_with_a_pile();
    const auto moved = [&](double heading_rad) {
        State state = after_the_pull(model, 122.0);
        state.run.broke = engine::Breakage::kRod;
        state.run.pull.tractor.engine.running = false;
        chassis::State& body = state.run.pull.tractor.chassis;
        for (int i = 0; i < 2000 && state.stage != Stage::kClearingTheSled; ++i) {
            step(state, model, kRules, kParking, {}, kDt_s);
        }
        EXPECT_EQ(state.stage, Stage::kClearingTheSled);
        body.heading_rad = heading_rad;
        // Clear of the sled first, which it now stands against.
        body.position_m += 1.0;
        step(state, model, kRules, kParking, {}, kDt_s);
        const double x_m = body.position_m;
        const double y_m = body.lateral_position_m;
        for (int i = 0; i < 1000; ++i) {
            step(state, model, kRules, kParking, {}, kDt_s);
        }
        return std::pair{body.position_m - x_m, body.lateral_position_m - y_m};
    };
    const auto [along_x_m, along_y_m] = moved(-0.6);
    EXPECT_LT(along_x_m, -0.5);
    EXPECT_NEAR(along_y_m / along_x_m, std::tan(-0.6), 0.1);
    EXPECT_LT(moved(1.5).first, -0.5) << "across the track";
}

}  // namespace
}  // namespace tp::turn
