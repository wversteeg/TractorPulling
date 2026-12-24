#include "tp/core/pull/pull.hpp"
#include "tp/core/soil/soil.hpp"
#include "tp/core/terrain/terrain.hpp"
#include "tp/core/units/constants.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

#include "../sled/reference_sled.hpp"
#include "../track/reference_track.hpp"
#include "../vehicle/reference_vehicle.hpp"

namespace tp::pull {
namespace {

constexpr double kDt_s = 0.001;
constexpr double kPileAt_m = 135.0;

Model model_with_pile() {
    const auto model = Model::create({.tractor = vehicle::testing::reference_params(),
                                      .sled = sled::testing::reference_params(),
                                      .track = track::testing::reference_params(),
                                      .pile = {.x_m = kPileAt_m,
                                               .height_m = 2.6,
                                               .half_length_m = 5.0,
                                               .half_width_m = 6.0,
                                               .end_length_m = 5.0}});
    if (!model) {
        std::abort();
    }
    return *model;
}

// The chain off, the sled held, the tractor's rear axle `x_m` from the
// start line, facing down the track or back up it.
State loose(const Model& model, double x_m, double heading_rad = 0.0) {
    State state = initial_state(model);
    state.hooked = false;
    state.sled_mode = SledMode::kHeld;
    state.tractor.chassis.position_m = model.start_line_m() + x_m;
    state.tractor.chassis.heading_rad = heading_rad;
    return state;
}

double x_m(const Model& model, const State& state) {
    return state.tractor.chassis.position_m - model.start_line_m();
}

template <typename Check>
void drive(State& state, const Model& model, int gear, double duration_s, const Check& check) {
    const int steps = static_cast<int>(duration_s / kDt_s);
    for (int i = 0; i < steps; ++i) {
        const double pedal = std::clamp(1.0 - (i * kDt_s - 0.5) / 2.0, 0.0, 1.0);
        step(state, model, {.throttle = 1.0, .clutch_pedal = pedal, .gear = gear, .pull_on = false},
             kDt_s);
        check();
    }
}

// Stands with the clutch pressed.
void stand(State& state, const Model& model, int gear, double brakes, double duration_s) {
    const int steps = static_cast<int>(duration_s / kDt_s);
    for (int i = 0; i < steps; ++i) {
        step(state, model,
             {.clutch_pedal = 1.0,
              .gear = gear,
              .brake_left = brakes,
              .brake_right = brakes,
              .pull_on = false},
             kDt_s);
    }
}

TEST(Mounds, ASteepPileIsRefused) {
    const Params params{.tractor = vehicle::testing::reference_params(),
                        .sled = sled::testing::reference_params(),
                        .track = track::testing::reference_params(),
                        .pile = {.height_m = 2.0, .half_length_m = 1.0, .end_length_m = 5.0}};
    EXPECT_EQ(validate(params), ParamError::kPile);
}

TEST(Mounds, TheTractorDrivesOverThePileAndOn) {
    const Model model = model_with_pile();
    State state = loose(model, 118.0);
    double highest_m = 0.0;
    double nose_up_rad = 0.0;
    double nose_down_rad = 0.0;
    double lowest_wheels_m = 0.0;
    drive(state, model, 2, 40.0, [&] {
        const chassis::State& body = state.tractor.chassis;
        highest_m = std::max(highest_m, -body.rear_sink_m);
        nose_up_rad = std::max(nose_up_rad, body.pitch_rad);
        nose_down_rad = std::min(nose_down_rad, body.pitch_rad);
        const double ground_m = relief(model, state).rear.height_m;
        lowest_wheels_m = std::min(lowest_wheels_m, -body.rear_sink_m - ground_m);
    });
    EXPECT_GT(x_m(model, state), kPileAt_m + 8.0) << "nothing stops it";
    EXPECT_NEAR(highest_m, 2.5, 0.15) << "the axle rises by the pile's height";
    // The flanks lean 27.5 degrees.
    const double flank_rad = std::atan(2.6 / 5.0);
    EXPECT_NEAR(nose_up_rad, flank_rad, 0.12);
    EXPECT_NEAR(nose_down_rad, -flank_rad, 0.12);
    EXPECT_GT(lowest_wheels_m, -0.25) << "the tires stay on the ground, not in it";
    EXPECT_NEAR(state.tractor.chassis.rear_sink_m, 0.0, 0.02) << "level again past it";
    EXPECT_NEAR(state.tractor.chassis.pitch_rad, 0.0, 0.02);
}

TEST(Mounds, OnTheFlankItRollsBackUnlessBraked) {
    const Model model = model_with_pile();
    State state = loose(model, kPileAt_m - 3.5);
    state.tractor.chassis.rear_sink_m = -0.8;
    state.tractor.chassis.pitch_rad = std::atan(2.6 / 5.0);
    stand(state, model, driveline::kNeutral, 1.0, 3.0);
    const double held_m = x_m(model, state);
    EXPECT_NEAR(held_m, kPileAt_m - 3.5, 0.3) << "the brakes hold it";
    stand(state, model, driveline::kNeutral, 1.0, 2.0);
    EXPECT_NEAR(x_m(model, state), held_m, 0.01);
    stand(state, model, driveline::kNeutral, 0.0, 6.0);
    EXPECT_LT(x_m(model, state), kPileAt_m - 5.0) << "off the brakes it rolls down";
}

TEST(Mounds, BackingUpTheFlankItRollsForwardWithTheClutchPressed) {
    const Model model = model_with_pile();
    State state = loose(model, kPileAt_m + 2.5);
    state.tractor.chassis.rear_sink_m = -1.3;
    state.tractor.chassis.pitch_rad = -std::atan(2.6 / 5.0);
    stand(state, model, driveline::kReverse, 0.0, 6.0);
    EXPECT_GT(x_m(model, state), kPileAt_m + 5.0);
}

TEST(Mounds, RollingDownGainsNoMoreThanTheHeightGives) {
    const Model model = model_with_pile();
    State state = loose(model, kPileAt_m - 2.5);
    state.tractor.chassis.rear_sink_m = -1.3;
    state.tractor.chassis.pitch_rad = std::atan(2.6 / 5.0);
    const double weight_per_kg = units::kStandardGravity_m_s2;
    double fastest_m_s = 0.0;
    for (int i = 0; i < 6000; ++i) {
        step(state, model, {.clutch_pedal = 1.0, .gear = driveline::kNeutral, .pull_on = false},
             kDt_s);
        fastest_m_s = std::max(fastest_m_s, std::abs(state.tractor.chassis.velocity_m_s));
    }
    // Its centre of gravity starts at most the front axle's height up.
    EXPECT_LT(fastest_m_s, std::sqrt(2.0 * weight_per_kg * 2.6));
    EXPECT_GT(fastest_m_s, 1.0);
}

// The sled at `at_m` after a pull, a berm of `berm_kg` before its pan, then
// driven back to the start.
State after_the_sled_drove_back(const Model& model, double at_m, double berm_kg) {
    State state = loose(model, at_m + 30.0);
    state.sled.position_m = model.start_line_m() + at_m;
    state.sled.distance_m = at_m;
    state.sled.berm_kg = berm_kg;
    state.sled_mode = SledMode::kDrivingBack;
    for (int i = 0; i < 100000; ++i) {
        step(state, model,
             {.clutch_pedal = 1.0, .brake_left = 1.0, .brake_right = 1.0, .pull_on = false}, kDt_s);
    }
    return state;
}

TEST(Mounds, TheBermStaysWhereTheSledStopped) {
    const Model model = model_with_pile();
    State state = loose(model, 90.0);
    state.sled.position_m = model.start_line_m() + 50.0;
    state.sled.berm_kg = 700.0;
    const sled::Heap before = berm(model, state);
    EXPECT_GT(before.x_m, state.sled.position_m + model.sled().hook_ahead_of_wheels_m)
        << "in front of the sled";
    state = after_the_sled_drove_back(model, 50.0, 700.0);
    EXPECT_NEAR(state.sled.position_m, model.sled_start_m(), 1e-9) << "the sled is back";
    const sled::Heap after = berm(model, state);
    EXPECT_EQ(after.mass_kg, before.mass_kg);
    EXPECT_EQ(after.x_m, before.x_m);
    EXPECT_EQ(after.y_m, before.y_m);
    // The next run starts on a prepared track.
    EXPECT_EQ(berm(model, initial_state(model)).mass_kg, 0.0);
}

TEST(Mounds, TheBermUnderTheTiresCountsOnceTheSledStandsHeld) {
    const Model model = model_with_pile();
    State state = loose(model, 60.0);
    state.sled.position_m = model.start_line_m() + 50.0;
    state.sled.berm_kg = 1500.0;
    state.tractor.chassis.position_m = berm(model, state).x_m;
    EXPECT_GT(relief(model, state).rear.height_m, 0.1) << "backing off to release the chain";
    state.sled_mode = SledMode::kOnTheChain;
    EXPECT_EQ(relief(model, state).rear.height_m, 0.0) << "the pull itself";
}

TEST(Mounds, ReversingOverTheBermRaisesTheTractorALittle) {
    const Model model = model_with_pile();
    State state = after_the_sled_drove_back(model, 50.0, 1500.0);
    const sled::Heap heap = berm(model, state);
    const terrain::Mound mound = sled::mound(model.sled(), heap);
    state.tractor.chassis = {};
    state.tractor.chassis.position_m = heap.x_m + 6.0;
    double rear_m = 0.0;
    double nose_up_rad = 0.0;
    double nose_down_rad = 0.0;
    drive(state, model, driveline::kReverse, 25.0, [&] {
        const chassis::State& body = state.tractor.chassis;
        rear_m = std::max(rear_m, -body.rear_sink_m);
        nose_up_rad = std::max(nose_up_rad, body.pitch_rad);
        nose_down_rad = std::min(nose_down_rad, body.pitch_rad);
    });
    EXPECT_LT(state.tractor.chassis.position_m, heap.x_m - 6.0) << "over it";
    EXPECT_NEAR(rear_m, mound.height_m, 0.08);
    EXPECT_GT(rear_m, 0.1);
    EXPECT_LT(nose_down_rad, -0.03) << "first the rear wheels climb it";
    EXPECT_GT(nose_up_rad, 0.03) << "then the front wheels";
}

TEST(Mounds, ABiggerBermIsHigherAndNoneIsFlat) {
    const sled::Params params = sled::testing::reference_params();
    double last_m = 0.0;
    for (const double mass_kg : {100.0, 400.0, 1500.0, 3000.0, 6000.0}) {
        const terrain::Mound mound = sled::mound(params, {.mass_kg = mass_kg});
        EXPECT_TRUE(terrain::valid(mound));
        EXPECT_GT(mound.height_m, last_m);
        last_m = mound.height_m;
        // Its volume is the soil's, packed.
        const double volume_m3 = mound.height_m * mound.half_length_m * 2.0 * mound.half_width_m;
        EXPECT_NEAR(volume_m3, sled::kPackedShare * mass_kg / soil::kLooseDensity_kg_m3, 1e-9);
    }
    EXPECT_EQ(sled::mound(params, {}).height_m, 0.0);
}

TEST(Mounds, ThePullFeelsNoPileFarAhead) {
    const Model model = model_with_pile();
    const State state = initial_state(model);
    const chassis::Relief flat = relief(model, state);
    EXPECT_EQ(flat.rear.height_m, 0.0);
    EXPECT_EQ(flat.front.height_m, 0.0);
}

}  // namespace
}  // namespace tp::pull
