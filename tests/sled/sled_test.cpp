#include "tp/core/sled/sled.hpp"

#include "tp/core/units/constants.hpp"

#include <gtest/gtest.h>

#include <cmath>

#include "../tire/reference_tire.hpp"
#include "reference_sled.hpp"

namespace tp::sled {
namespace {

using testing::reference_params;
using units::kStandardGravity_m_s2;

constexpr double kDt_s = 0.001;

double weight_n(const Params& params) {
    return total_mass_kg(params) * kStandardGravity_m_s2;
}

Ground reference_ground() {
    const soil::Surface surface = tire::testing::reference_surface();
    return {.pan = surface, .wheels = surface};
}

Loads at(const Params& params, double distance_m, const HookForce& hook = {},
         const Ground& ground = reference_ground()) {
    return loads(params, State{.position_m = distance_m, .distance_m = distance_m}, hook, ground);
}

// The reference sled with its pivot on the track: the frame's tow tips
// nothing, so the weights alone share the load by their levers.
Params pivot_on_the_track() {
    Params params = reference_params();
    params.pivot_height_m = 0.0;
    return params;
}

Ground softer(Ground ground) {
    ground.pan.cone_index_pa *= 0.25;
    ground.wheels.cone_index_pa *= 0.25;
    return ground;
}

TEST(SledParams, ReferenceIsValid) {
    EXPECT_EQ(validate(reference_params()), std::nullopt);
}

TEST(SledParams, RejectsNonsense) {
    const auto with = [](auto mutate) {
        Params p = reference_params();
        mutate(p);
        return validate(p);
    };
    EXPECT_EQ(with([](Params& p) { p.frame_mass_kg = std::nan(""); }), ParamError::kNotFinite);
    EXPECT_EQ(with([](Params& p) { p.frame_mass_kg = 0.0; }), ParamError::kFrameMassNotPositive);
    EXPECT_EQ(with([](Params& p) { p.box_mass_kg = -1.0; }), ParamError::kBoxMassNegative);
    EXPECT_EQ(with([](Params& p) { p.box_mass_kg = p.box_max_mass_kg + 1.0; }),
              ParamError::kBoxOverMax);
    EXPECT_EQ(with([](Params& p) { p.wheel_rolling_losses = -0.01; }),
              ParamError::kWheelLossesOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.wheel_rolling_losses = kMaxWheelRollingLosses + 0.01; }),
              ParamError::kWheelLossesOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.pan_held_share = -0.1; }),
              ParamError::kPanHeldShareOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.pan_held_share = 1.0; }), ParamError::kPanHeldShareOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.pan_mass_kg = -1.0; }), ParamError::kPanInvalid);
    EXPECT_EQ(with([](Params& p) { p.pan_mass_kg = p.frame_mass_kg + 1.0; }),
              ParamError::kPanInvalid);
    EXPECT_EQ(with([](Params& p) { p.pan_length_m = 0.0; }), ParamError::kPanInvalid);
    EXPECT_EQ(with([](Params& p) { p.pivot_height_m = -0.1; }), ParamError::kPanInvalid);
    EXPECT_EQ(with([](Params& p) { p.pan_length_m = 2.0 * p.pan_ahead_of_wheels_m; }),
              ParamError::kPanInvalid)
        << "reaching back past the wheels";
    EXPECT_EQ(with([](Params& p) { p.cylinders_ahead_of_wheels_m = p.pan_ahead_of_wheels_m; }),
              ParamError::kCylindersInvalid);
    EXPECT_EQ(with([](Params& p) {
                  p.cylinders_ahead_of_wheels_m =
                      p.pan_ahead_of_wheels_m - p.pan_length_m / 2.0 - 0.1;
              }),
              ParamError::kCylindersInvalid)
        << "behind the pan";
    EXPECT_EQ(with([](Params& p) { p.pan_ahead_of_wheels_m = 0.0; }),
              ParamError::kPanNotAheadOfWheels);
    EXPECT_EQ(with([](Params& p) { p.frame_cg_ahead_of_wheels_m = 3.5; }),
              ParamError::kFrameCgOutsideSled);
    EXPECT_EQ(with([](Params& p) { p.box_end_ahead_of_wheels_m = 3.5; }),
              ParamError::kBoxOutsideSled);
    EXPECT_EQ(with([](Params& p) { p.box_travel_distance_m = 0.0; }),
              ParamError::kBoxTravelNotPositive);
    EXPECT_EQ(with([](Params& p) { p.hook_height_m = 0.0; }), ParamError::kHookInvalid);
    EXPECT_EQ(with([](Params& p) { p.pushdown_start_m = -1.0; }),
              ParamError::kPushdownStartNegative);
    EXPECT_EQ(with([](Params& p) { p.pushdown_ramp_m = 0.0; }),
              ParamError::kPushdownRampNotPositive);
    EXPECT_EQ(with([](Params& p) { p.pushdown_most_pan_share = 0.0; }),
              ParamError::kPushdownShareOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.pushdown_most_pan_share = 1.1; }),
              ParamError::kPushdownShareOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.pan_friction_coefficient = 0.0; }),
              ParamError::kPanFrictionOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.pan_area_m2 = 0.0; }), ParamError::kPanAreaNotPositive);
    EXPECT_EQ(with([](Params& p) { p.pan_plough_coefficient = -1.0; }),
              ParamError::kPanPloughNegative);
    EXPECT_EQ(with([](Params& p) { p.wheel.radius_m = 0.0; }), ParamError::kWheel);
    EXPECT_EQ(with([](Params& p) { p.wheel_count = 0; }), ParamError::kWheelCountOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.wheel_count = kMaxWheels + 1; }),
              ParamError::kWheelCountOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.chain.length_m = 0.0; }), ParamError::kChainInvalid);
    EXPECT_EQ(with([](Params& p) { p.knives.count = kMaxKnives + 1; }),
              ParamError::kKnivesOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.knives.depth_m = kMaxKnifeDepth_m + 0.01; }),
              ParamError::kKnivesOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.knives.width_m = 0.0; }), ParamError::kKnivesOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.berm.collected_share = 1.5; }), ParamError::kBermOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.berm.spill_distance_m = 0.0; }), ParamError::kBermOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.berm.friction_coefficient = -0.1; }),
              ParamError::kBermOutOfRange);
    EXPECT_EQ(with([](Params& p) {
                  p.knives = {.count = 0, .depth_m = 0.0, .width_m = 0.0};
                  p.pull_off_step = {.box_mass_kg = 100.0};
              }),
              std::nullopt)
        << "no knives need no width";
    EXPECT_EQ(with([](Params& p) { p.pull_off_step = {}; }), ParamError::kPullOffStepNotHeavier);
    EXPECT_EQ(with([](Params& p) { p.pull_off_step = {.box_mass_kg = -100.0, .knives = 2}; }),
              ParamError::kPullOffStepNotHeavier);
}

// At the start the box stands behind the wheels: its weight levers the pan
// up, so the pan carries less than the frame alone would put on it, and
// the sled starts more easily.
TEST(Sled, StartsWithMostWeightOnTheWheels) {
    const Params params = pivot_on_the_track();
    ASSERT_LT(params.box_start_ahead_of_wheels_m, 0.0);
    const Loads start = at(params, 0.0);
    const double frame_n = params.frame_mass_kg * kStandardGravity_m_s2;
    const double box_n = params.box_mass_kg * kStandardGravity_m_s2;
    EXPECT_NEAR(start.pan_n, (frame_n * 0.75 + box_n * params.box_start_ahead_of_wheels_m) / 3.0,
                1e-9);
    EXPECT_LT(start.pan_n, frame_n * 0.75 / 3.0) << "lifted by the box behind the wheels";
    EXPECT_NEAR(start.pan_n + start.wheels_n, weight_n(params), 1e-9);
    EXPECT_GT(start.wheels_n, 3.0 * start.pan_n);
    EXPECT_EQ(start.pushdown, 0.0);
}

// A box far enough behind the wheels lifts the pan off the track: with the
// sled's centre of gravity right over the wheels they carry all of its
// weight. Further back it would tip onto its tail, which is refused.
TEST(Sled, ABoxFarBehindTheWheelsLiftsThePan) {
    Params params = pivot_on_the_track();
    params.box_start_ahead_of_wheels_m =
        -params.frame_mass_kg * params.frame_cg_ahead_of_wheels_m / params.box_mass_kg;
    ASSERT_FALSE(validate(params).has_value());
    const Loads start = at(params, 0.0);
    EXPECT_NEAR(start.pan_n, 0.0, 1e-9);
    EXPECT_NEAR(start.wheels_n, weight_n(params), 1e-9);
    params.box_start_ahead_of_wheels_m -= 0.01;
    EXPECT_EQ(validate(params), ParamError::kSledTipsBack) << "on its tail";
}

// The box moves forward with the sled's travel and stops at its end.
TEST(Sled, BoxMovesForwardWithTravel) {
    const Params params = reference_params();
    EXPECT_DOUBLE_EQ(at(params, 0.0).box_ahead_of_wheels_m, params.box_start_ahead_of_wheels_m);
    EXPECT_NEAR(at(params, 0.5 * params.box_travel_distance_m).box_ahead_of_wheels_m,
                (params.box_start_ahead_of_wheels_m + params.box_end_ahead_of_wheels_m) / 2.0,
                1e-12);
    EXPECT_DOUBLE_EQ(at(params, params.box_travel_distance_m).box_ahead_of_wheels_m,
                     params.box_end_ahead_of_wheels_m);
    EXPECT_DOUBLE_EQ(at(params, 130.0).box_ahead_of_wheels_m, params.box_end_ahead_of_wheels_m);
}

// Resistance only grows along the track, and the load always adds up to the
// weight.
TEST(Sled, ResistanceGrowsWithDistance) {
    const Params params = reference_params();
    double previous_n = 0.0;
    for (int metre = 0; metre <= 120; ++metre) {
        const Loads l = at(params, metre);
        ASSERT_GE(l.resistance_n, previous_n - 1e-9) << metre << " m";
        ASSERT_NEAR(l.pan_n + l.wheels_n, weight_n(params), 1e-6);
        previous_n = l.resistance_n;
    }
    EXPECT_GT(at(params, params.pushdown_start_m).resistance_n,
              1.25 * at(params, 0.0).resistance_n);
}

// The class sled tops out shortly after the push-down is set: the weight
// box reaches its front stop as the push-down has the wheels fully off, and
// from there the drag stays at its most (on the track's soil; the berm the
// tires throw comes on top). Until then the push-down's ramp is the steep
// part.
TEST(Sled, TopsOutShortlyAfterThePushdown) {
    const Params params = reference_params();
    const double full_m = params.pushdown_start_m + params.pushdown_ramp_m;
    EXPECT_LE(params.pushdown_ramp_m, 10.0) << "shortly after";
    EXPECT_LE(params.box_travel_distance_m, full_m) << "the box is at its stop by then";
    const double most_n = at(params, full_m).resistance_n;
    for (const double past_m : {1.0, 10.0, 40.0}) {
        EXPECT_EQ(at(params, full_m + past_m).resistance_n, most_n) << past_m << " m past";
    }
    const double before_n = at(params, params.pushdown_start_m).resistance_n;
    EXPECT_GT(most_n, 1.5 * before_n) << "the push-down's ramp is the steep part";
}

// The push-down lifts the wheels over its ramp: from then on the pan
// carries everything and the resistance is the pan's friction (with its
// ploughing) times the weight, plus the knives.
TEST(Sled, PushdownPutsAllWeightOnThePan) {
    const Params params = reference_params();
    EXPECT_EQ(at(params, params.pushdown_start_m).pushdown, 0.0);
    const Loads half = at(params, params.pushdown_start_m + 0.5 * params.pushdown_ramp_m);
    EXPECT_NEAR(half.pushdown, 0.5, 1e-12);
    const Loads full = at(params, params.pushdown_start_m + params.pushdown_ramp_m);
    EXPECT_EQ(full.pushdown, 1.0);
    EXPECT_EQ(full.wheels_n, 0.0);
    EXPECT_NEAR(full.pan_n, weight_n(params), 1e-9);
    EXPECT_NEAR(full.resistance_n, full.pan_friction * weight_n(params) + full.knives_n, 1e-9);
    EXPECT_GT(full.pan_friction, params.pan_friction_coefficient);
    EXPECT_GT(full.resistance_n, 1.5 * at(params, params.pushdown_start_m).resistance_n);
}

// A push-down set to put half the sled on the pan stops there: fully
// engaged, the pan carries half the weight and the wheels the rest, so the
// drag levels out lower than with the wheels lifted off, and the strongest
// tractors pull on past it. Where the pan already carries more (the box
// over it), it adds nothing.
TEST(Sled, APushdownSetToAShareLeavesTheRestOnTheWheels) {
    Params params = reference_params();
    params.pushdown_most_pan_share = 0.5;
    const double full_m = params.pushdown_start_m + params.pushdown_ramp_m;
    const Loads before = at(params, params.pushdown_start_m);
    const Loads full = at(params, full_m);
    EXPECT_EQ(full.pushdown, 1.0);
    EXPECT_NEAR(full.pan_n, 0.5 * weight_n(params), 1e-9);
    EXPECT_NEAR(full.wheels_n, 0.5 * weight_n(params), 1e-9);
    Params all = params;
    all.pushdown_most_pan_share = 1.0;
    EXPECT_LT(full.resistance_n, at(all, full_m).resistance_n);
    EXPECT_GT(full.resistance_n, before.resistance_n);
    Params low = params;
    low.pushdown_most_pan_share = 0.01;
    Params never = params;
    never.pushdown_start_m = 2.0 * full_m;
    EXPECT_NEAR(at(low, full_m).pan_n, at(never, full_m).pan_n, 1e-9)
        << "the pan already carries more";
}

// The hook is on the pan, which tows the frame through the pivot: the
// chain's pull along the track moves no load between the pan and the
// wheels, and pulling up at the hook lifts the pan itself, one for one,
// leaving the wheels' load as it was. (With the pivot on the track: raised,
// the frame's tow tips it a little, TheFrameStandsOnTheWheelsAndThePivot.)
TEST(Sled, ChainForceShiftsLoadOntoOrOffThePan) {
    const Params params = pivot_on_the_track();
    const Loads free = at(params, 10.0);
    constexpr double kPull_n = 10000.0;
    const Loads pulled = at(params, 10.0, {.forward_n = kPull_n});
    EXPECT_NEAR(pulled.pan_n, free.pan_n, 1e-9);
    EXPECT_NEAR(pulled.pan_n + pulled.wheels_n, weight_n(params), 1e-9);

    constexpr double kUp_n = 2000.0;
    const Loads lifted = at(params, 10.0, {.up_n = kUp_n});
    EXPECT_NEAR(free.pan_n - lifted.pan_n, kUp_n, 1e-9);
    EXPECT_NEAR(lifted.wheels_n, free.wheels_n, 1e-9);
    EXPECT_NEAR(lifted.pan_n + lifted.wheels_n, weight_n(params) - kUp_n, 1e-9);

    const Loads pressed = at(params, 10.0, {.up_n = -kUp_n});
    EXPECT_GT(pressed.resistance_n, free.resistance_n);
}

// With the pivot on the track, the frame and the box share their weight
// between the wheels and the pan by their levers, as one rigid sled would;
// the pan's own weight is the pan's. Raised, the pivot tows the frame from
// over the track, tipping it onto the pan by the wheels' rolling at that
// height: a little more on the pan, as much less on the wheels.
TEST(Sled, TheFrameStandsOnTheWheelsAndThePivot) {
    Params low = reference_params();
    low.pivot_height_m = 0.0;
    const double distance_m = 10.0;
    const Loads flat = at(low, distance_m);
    const double box_m = flat.box_ahead_of_wheels_m;
    const double lever_n =
        (low.frame_mass_kg * low.frame_cg_ahead_of_wheels_m + low.box_mass_kg * box_m) *
        kStandardGravity_m_s2 / low.pan_ahead_of_wheels_m;
    EXPECT_NEAR(flat.pan_n, lever_n, 1e-9);
    EXPECT_NEAR(flat.pivot_n, flat.pan_n - low.pan_mass_kg * kStandardGravity_m_s2, 1e-9);

    constexpr HookForce kPulled{.forward_n = 10000.0};
    const Loads raised = at(reference_params(), distance_m, kPulled);
    EXPECT_GT(raised.pan_n, at(low, distance_m, kPulled).pan_n);
    EXPECT_NEAR(raised.pan_n + raised.wheels_n, weight_n(low), 1e-9);
    // Unpulled it tows nothing.
    EXPECT_NEAR(at(reference_params(), distance_m).pan_n, flat.pan_n, 1e-9);
}

// The push-down's cylinders, behind the pivot, lift the frame off the
// wheels: they push harder than the load they move, the lever's ratio,
// and the pivot carries less by the rest.
TEST(Sled, ThePushdownsCylindersLiftTheFrame) {
    const Params params = pivot_on_the_track();
    Params never = params;
    never.pushdown_start_m = 1.0e6;
    const double full_m = params.pushdown_start_m + params.pushdown_ramp_m;
    const Loads off = at(never, full_m);
    const Loads on = at(params, full_m);
    EXPECT_EQ(off.cylinders_n, 0.0);
    const double moved_n = on.pan_n - off.pan_n;
    EXPECT_GT(moved_n, 0.0);
    const double ratio = params.cylinders_ahead_of_wheels_m / params.pan_ahead_of_wheels_m;
    EXPECT_NEAR(on.cylinders_n, moved_n / (1.0 - ratio), 1e-6);
    EXPECT_NEAR(off.pivot_n - on.pivot_n, on.cylinders_n * ratio, 1e-6);
    EXPECT_NEAR(on.wheels_n, off.wheels_n - moved_n, 1e-6);
}

// Until the push-down the cylinders may hold the pan's back up: that share
// of the pan's load goes onto the wheels, which roll far more easily, so
// the sled drags less; as the push-down engages the pan drops, and fully
// engaged it holds nothing back.
TEST(Sled, AHeldPanStartsLighterAndDropsAtThePushdown) {
    const Params flat = pivot_on_the_track();
    Params held = flat;
    held.pan_held_share = 0.4;
    ASSERT_EQ(validate(held), std::nullopt);
    const Loads down = at(flat, 10.0);
    const Loads up = at(held, 10.0);
    EXPECT_NEAR(up.pan_n, 0.6 * down.pan_n, 1e-6);
    EXPECT_NEAR(up.pan_n + up.wheels_n, down.pan_n + down.wheels_n, 1e-6);
    EXPECT_LT(up.cylinders_n, 0.0) << "holding the pan up";
    EXPECT_LT(up.resistance_n, down.resistance_n);
    const double half_m = held.pushdown_start_m + held.pushdown_ramp_m / 2.0;
    EXPECT_GT(at(held, half_m).pan_n, up.pan_n) << "dropping";
    const double full_m = held.pushdown_start_m + held.pushdown_ramp_m;
    EXPECT_NEAR(at(held, full_m).pan_n, at(flat, full_m).pan_n, 1e-6) << "dropped";
}

// With a trip set, the box passing it drops the pan before the push-down:
// held until the trip, on the track kPanDrop_m later; the box gear moves
// where on the track that is.
TEST(Sled, TheBoxTripsTheHeldPanDown) {
    const Params flat = pivot_on_the_track();
    Params held = flat;
    held.pan_held_share = 0.4;
    held.pan_trip_share = 0.5;
    ASSERT_EQ(validate(held), std::nullopt);
    const double trip_m = held.pan_trip_share * held.box_travel_distance_m;
    ASSERT_LT(trip_m + kPanDrop_m, held.pushdown_start_m);
    EXPECT_NEAR(at(held, trip_m).pan_n, 0.6 * at(flat, trip_m).pan_n, 1e-6) << "held";
    const double after_m = trip_m + kPanDrop_m;
    EXPECT_NEAR(at(held, after_m).pan_n, at(flat, after_m).pan_n, 1e-6) << "dropped";
    EXPECT_GT(at(held, after_m).resistance_n, at(held, trip_m).resistance_n);
    EXPECT_EQ(at(held, trip_m).pan_back_up, 1.0) << "drawn held up";
    EXPECT_NEAR(at(held, trip_m + kPanDrop_m / 2.0).pan_back_up, 0.5, 1e-9) << "dropping";
    EXPECT_EQ(at(held, after_m).pan_back_up, 0.0) << "drawn down";
    EXPECT_EQ(at(flat, trip_m).pan_back_up, 0.0) << "never held";
    Params slower_box = held;
    slower_box.box_travel_distance_m += 10.0;
    Params slower_flat = flat;
    slower_flat.box_travel_distance_m = slower_box.box_travel_distance_m;
    EXPECT_NEAR(at(slower_box, after_m).pan_n, 0.6 * at(slower_flat, after_m).pan_n, 1e-6)
        << "not yet tripped";
    Params wrong = held;
    wrong.pan_trip_share = 1.1;
    EXPECT_EQ(validate(wrong), ParamError::kPanTripShareOutOfRange);
    wrong = flat;
    wrong.pan_trip_share = 0.5;
    EXPECT_EQ(validate(wrong), ParamError::kPanTripShareOutOfRange) << "a trip holding nothing";
}

// The fixed knives sit at the pan's back: held up, they cut nothing, and
// once the pan drops they cut fully. The push-down's knives cut as it
// engages.
TEST(Sled, KnivesCutOnlyWithThePansBackDownOrPressedDown) {
    Params held = pivot_on_the_track();
    held.knives = {.count = 8, .depth_m = 0.04, .width_m = 0.05};
    held.pan_held_share = 0.4;
    held.pan_trip_share = 0.5;
    ASSERT_EQ(validate(held), std::nullopt);
    const double trip_m = held.pan_trip_share * held.box_travel_distance_m;
    EXPECT_EQ(at(held, trip_m).knives_n, 0.0) << "held up";
    const double cut_n = at(held, trip_m + kPanDrop_m).knives_n;
    EXPECT_GT(cut_n, 0.0) << "dropped";
    Params pressed = held;
    pressed.pushdown_knives = {.count = 4, .depth_m = 0.06, .width_m = 0.05};
    ASSERT_EQ(validate(pressed), std::nullopt);
    EXPECT_EQ(at(pressed, trip_m + kPanDrop_m).knives_n, cut_n) << "push-down not on";
    const double half_m = held.pushdown_start_m + held.pushdown_ramp_m / 2.0;
    const double full_m = held.pushdown_start_m + held.pushdown_ramp_m;
    const double extra_half_n = at(pressed, half_m).knives_n - at(held, half_m).knives_n;
    const double extra_full_n = at(pressed, full_m).knives_n - at(held, full_m).knives_n;
    EXPECT_GT(extra_half_n, 0.0);
    EXPECT_NEAR(extra_full_n, 2.0 * extra_half_n, 1e-6 * extra_full_n);
}

// A push-down at the box's end follows the box gear: moving it takes the
// gear that reaches its end there or before, and a heavier step one gear
// earlier.
TEST(Sled, APushdownAtTheBoxsEndFollowsTheBoxGear) {
    Params sled = reference_params();
    sled.box_gearbox = {.first_m = 75.0, .step_m = 5.0, .gears = 6};
    sled.box_travel_distance_m = 90.0;
    sled.pushdown_start_m = 90.0;
    sled.pushdown_at_box_end = true;
    sled.pull_off_step.pushdown_earlier_m = 5.0;
    ASSERT_EQ(validate(sled), std::nullopt);
    const Params moved = with_pushdown_at(sled, 83.0);
    EXPECT_EQ(moved.box_travel_distance_m, 80.0);
    EXPECT_EQ(moved.pushdown_start_m, 80.0);
    EXPECT_EQ(with_pushdown_at(sled, 10.0).box_travel_distance_m, 75.0) << "first gear";
    EXPECT_EQ(with_pushdown_at(sled, 300.0).box_travel_distance_m, 100.0) << "last gear";
    const Params next = heavier(sled);
    EXPECT_EQ(next.box_travel_distance_m, 85.0);
    EXPECT_EQ(validate(next), std::nullopt);
    EXPECT_EQ(
        with_conditions(sled, {.pushdown_start_m = 77.0, .box_travel_distance_m = std::nullopt})
            .pushdown_start_m,
        75.0);
    EXPECT_EQ(
        with_conditions(sled, {.pushdown_start_m = std::nullopt, .box_travel_distance_m = 95.0})
            .pushdown_start_m,
        95.0);
    Params wrong = sled;
    wrong.pushdown_start_m = 70.0;
    EXPECT_EQ(validate(wrong), ParamError::kPushdownNotAtBoxEnd);
    EXPECT_EQ(at(sled, 89.9).pushdown, 0.0);
    EXPECT_GT(at(sled, 91.0).pushdown, 0.0);
}

// Each pull-off step drags harder everywhere along the track, and several
// steps more than one.
TEST(Sled, PullOffStepsAreHeavierEverywhere) {
    const Params first = reference_params();
    const Params second = heavier(first);
    const Params fourth = heavier(first, 3);
    EXPECT_EQ(validate(second), std::nullopt);
    EXPECT_EQ(second.knives.count, first.knives.count + first.pull_off_step.knives);
    EXPECT_EQ(fourth.knives.count, first.knives.count + 3 * first.pull_off_step.knives);
    for (int metre = 0; metre <= 100; ++metre) {
        ASSERT_GT(at(second, metre).resistance_n, at(first, metre).resistance_n) << metre;
        ASSERT_GT(at(fourth, metre).resistance_n, at(second, metre).resistance_n) << metre;
    }
}

// A full box and every knife in leave the step nothing to add: it sets the
// knives deeper, up to their most, so a further pull-off is not pulled on
// the same sled again.
TEST(Sled, AHeavierStepSetsTheKnivesDeeperOnceTheBoxIsFullAndTheKnivesAreIn) {
    const Params light = reference_params();
    // Through adjusted(): the heavy box starts where the sled balances.
    Params sled =
        adjusted(light, {.box_mass_kg = light.box_max_mass_kg - 500.0 - light.box_mass_kg});
    sled.pull_off_step = {.box_mass_kg = 500.0, .knives = 1};
    sled.knives.count = kMaxKnives - 2;
    sled.knives.depth_m = 0.06;
    ASSERT_EQ(validate(sled), std::nullopt);
    const Params full = heavier(sled, 2);
    EXPECT_EQ(full.box_mass_kg, sled.box_max_mass_kg);
    EXPECT_EQ(full.knives.count, kMaxKnives);
    EXPECT_EQ(full.knives.depth_m, sled.knives.depth_m) << "the last knife went in";
    const Params deeper = heavier(full, 2);
    EXPECT_NEAR(deeper.knives.depth_m, full.knives.depth_m + 2 * kDeeperKnivesStep_m, 1e-12);
    EXPECT_EQ(deeper.knives.depth_m, heavier(sled, 4).knives.depth_m) << "steps add up";
    EXPECT_EQ(validate(deeper), std::nullopt);
    for (int metre = 0; metre <= 100; ++metre) {
        ASSERT_GE(at(deeper, metre).resistance_n, at(full, metre).resistance_n) << metre;
    }
    EXPECT_GT(at(deeper, 100.0).resistance_n, at(full, 100.0).resistance_n);
    EXPECT_EQ(heavier(full, 100).knives.depth_m, kMaxKnifeDepth_m);
    const Params lighter = heavier(full, -2);
    EXPECT_EQ(lighter.box_mass_kg, full.box_mass_kg - 1000.0);
    EXPECT_EQ(lighter.knives.count, kMaxKnives - 2);
    EXPECT_EQ(lighter.knives.depth_m, full.knives.depth_m);
}

// The extra depth comes only when the step itself changes nothing: not on
// top of a step that still moves the push-down or deepens the knives. A step
// of box weight alone is used up with the box full, however many knives are
// in; a sled without knives has none to deepen.
TEST(Sled, AHeavierStepThatStillChangesTheSledSetsTheKnivesNoDeeper) {
    const Params light = reference_params();
    Params full = adjusted(light, {.box_mass_kg = light.box_max_mass_kg - light.box_mass_kg});
    full.knives.count = kMaxKnives;
    full.knives.depth_m = 0.06;
    full.pushdown_at_box_end = false;
    full.pushdown_start_m = 80.0;
    full.pull_off_step = {.box_mass_kg = 500.0, .knives = 1, .pushdown_earlier_m = 5.0};
    EXPECT_EQ(heavier(full).pushdown_start_m, 75.0);
    EXPECT_EQ(heavier(full).knives.depth_m, full.knives.depth_m);
    full.pull_off_step = {.box_mass_kg = 500.0, .knives = 1, .knife_depth_m = 0.005};
    EXPECT_NEAR(heavier(full).knives.depth_m, full.knives.depth_m + 0.005, 1e-12);
    full.pull_off_step = {.box_mass_kg = 500.0};
    full.knives.count = 4;
    EXPECT_NEAR(heavier(full).knives.depth_m, full.knives.depth_m + kDeeperKnivesStep_m, 1e-12);
    full.knives.count = 0;
    EXPECT_EQ(heavier(full).knives.depth_m, full.knives.depth_m);
}

// The operator's changes add up, either way, and stay within what the sled
// can take: no negative box, knives within their count and depth, the
// push-down on the track.
TEST(Sled, AdjustmentsStayValid) {
    const Params sled = reference_params();
    const Adjustment heavier_by{
        .box_mass_kg = 200.0, .knives = 2, .knife_depth_m = 0.01, .pushdown_earlier_m = 5.0};
    const Params up = adjusted(sled, heavier_by);
    EXPECT_EQ(up.box_mass_kg, sled.box_mass_kg + 200.0);
    EXPECT_EQ(up.knives.count, sled.knives.count + 2);
    EXPECT_NEAR(up.knives.depth_m, sled.knives.depth_m + 0.01, 1e-15);
    EXPECT_EQ(up.pushdown_start_m, sled.pushdown_start_m - 5.0);
    const Params back = adjusted(
        up,
        {.box_mass_kg = -200.0, .knives = -2, .knife_depth_m = -0.01, .pushdown_earlier_m = -5.0});
    EXPECT_EQ(back.box_mass_kg, sled.box_mass_kg);
    EXPECT_EQ(back.knives.count, sled.knives.count);
    EXPECT_EQ(back.pushdown_start_m, sled.pushdown_start_m);

    for (const int times : {-100, 100}) {
        const Params extreme = adjusted(sled, heavier_by, times);
        EXPECT_EQ(validate(extreme), std::nullopt) << times;
    }
    EXPECT_EQ(adjusted(sled, heavier_by, -100).box_mass_kg, 0.0);
    // Much heavier, the box behind the wheels moves up to where the sled
    // still balances on them.
    EXPECT_GT(adjusted(sled, heavier_by, 100).box_start_ahead_of_wheels_m,
              sled.box_start_ahead_of_wheels_m);
    EXPECT_EQ(adjusted(sled, heavier_by, 100).knives.count, kMaxKnives);
    // The operator loads the box no fuller than it holds.
    EXPECT_EQ(adjusted(sled, heavier_by, 100).box_mass_kg, sled.box_max_mass_kg);
    EXPECT_EQ(adjusted(sled, heavier_by, 100).pushdown_start_m, 0.0);
}

// Knives cut harder on a firmer track and the deeper they go; without
// knives the pan only slides.
TEST(Sled, KnivesCutWithTheSoilsStrength) {
    const Params params = reference_params();
    const Loads firm = at(params, 30.0);
    const Loads soft = at(params, 30.0, {}, softer(reference_ground()));
    EXPECT_GT(firm.knives_n, 0.0);
    EXPECT_NEAR(soft.knives_n, 0.25 * firm.knives_n, 1e-9);

    const Params deeper = adjusted(params, {.knife_depth_m = 0.02});
    EXPECT_NEAR(at(deeper, 30.0).knives_n,
                firm.knives_n * deeper.knives.depth_m / params.knives.depth_m, 1e-9);

    // On very hard ground they no longer reach full depth: the draft levels
    // off instead of growing with the strength.
    Ground hard = reference_ground();
    hard.pan.cone_index_pa = 4.0e6;
    Ground harder = hard;
    harder.pan.cone_index_pa = 6.0e6;
    EXPECT_GT(at(params, 30.0, {}, hard).knives_n, firm.knives_n);
    EXPECT_EQ(at(params, 30.0, {}, harder).knives_n, at(params, 30.0, {}, hard).knives_n);

    Params bare = params;
    bare.knives.count = 0;
    EXPECT_EQ(at(bare, 30.0).knives_n, 0.0);
    EXPECT_NEAR(at(params, 30.0).resistance_n - at(bare, 30.0).resistance_n, firm.knives_n, 1e-9);
}

Loads moving_at(const Params& params, double distance_m, double speed_m_s,
                const Ground& ground = reference_ground()) {
    return loads(
        params,
        State{.position_m = distance_m, .velocity_m_s = speed_m_s, .distance_m = distance_m}, {},
        ground);
}

// The soil the knives cut out of their grooves is thrown up to the sled's
// speed: a drag that grows with the square of the speed, nothing at rest,
// the same on any soil (it is the soil's mass, not its strength), and
// none without knives. A crawling sled hardly feels it.
TEST(Sled, KnivesThrowTheirSoilHarderTheFasterTheSledGoes) {
    const Params params = reference_params();
    EXPECT_EQ(moving_at(params, 30.0, 0.0).knives_throwing_n, 0.0);
    const Loads slow = moving_at(params, 30.0, 5.0);
    const Loads fast = moving_at(params, 30.0, 10.0);
    EXPECT_GT(slow.knives_throwing_n, 0.0);
    EXPECT_NEAR(fast.knives_throwing_n, 4.0 * slow.knives_throwing_n, 1e-9);
    EXPECT_NEAR(fast.resistance_n - slow.resistance_n,
                fast.knives_throwing_n - slow.knives_throwing_n, 1e-9)
        << "only the throwing changes with speed";
    double previous_n = 0.0;
    for (int tenth = 0; tenth <= 150; ++tenth) {
        const double drag_n = moving_at(params, 30.0, 0.1 * tenth).knives_throwing_n;
        ASSERT_GE(drag_n, previous_n) << 0.1 * tenth << " m/s";
        previous_n = drag_n;
    }
    EXPECT_EQ(moving_at(params, 30.0, 5.0, softer(reference_ground())).knives_throwing_n,
              slow.knives_throwing_n);
    EXPECT_LT(moving_at(params, 30.0, 1.0).knives_throwing_n, 0.01 * slow.resistance_n)
        << "a crawl";

    Params bare = params;
    bare.knives.count = 0;
    EXPECT_EQ(moving_at(bare, 30.0, 10.0).knives_throwing_n, 0.0);
    const Params deeper = adjusted(params, {.knife_depth_m = 0.02});
    EXPECT_NEAR(moving_at(deeper, 30.0, 5.0).knives_throwing_n,
                slow.knives_throwing_n * deeper.knives.depth_m / params.knives.depth_m, 1e-9);
}

// At rest the sled breaks away as it did: the throwing needs speed.
TEST(Sled, KnivesThrowNothingAtRest) {
    const Params params = reference_params();
    const Loads rest = moving_at(params, 30.0, 0.0);
    const Loads creeping = moving_at(params, 30.0, 1e-9);
    EXPECT_NEAR(rest.resistance_n, params.breakaway_ratio * creeping.resistance_n, 1e-6);
}

// Knives held out of the track throw nothing; the push-down's throw as it
// engages, as they cut.
TEST(Sled, KnivesThrowOnlyWhileTheyCut) {
    Params held = pivot_on_the_track();
    held.knives = {.count = 8, .depth_m = 0.04, .width_m = 0.05};
    held.pushdown_knives = {.count = 4, .depth_m = 0.06, .width_m = 0.05};
    held.pan_held_share = 0.4;
    held.pan_trip_share = 0.5;
    ASSERT_EQ(validate(held), std::nullopt);
    const double trip_m = held.pan_trip_share * held.box_travel_distance_m;
    EXPECT_EQ(moving_at(held, trip_m, 8.0).knives_throwing_n, 0.0) << "held up";
    const double dropped_n = moving_at(held, trip_m + kPanDrop_m, 8.0).knives_throwing_n;
    EXPECT_GT(dropped_n, 0.0);
    const double full_m = held.pushdown_start_m + held.pushdown_ramp_m;
    const double fixed_m2 = 8 * 0.04 * 0.05;
    const double pressed_m2 = 4 * 0.06 * 0.05;
    EXPECT_NEAR(moving_at(held, full_m, 8.0).knives_throwing_n,
                dropped_n * (fixed_m2 + pressed_m2) / fixed_m2, 1e-9)
        << "the push-down's grooves add theirs";
}

// Soil thrown back lands in front of the pan; standing still, nothing
// spills, so a tractor spinning in place buries its own sled.
// On a hard spot the pan's friction and the knives' cutting grow with the
// ground's drag scale; the weights on pan and wheels do not change.
TEST(Sled, AHardSpotDragsHarder) {
    const Params params = reference_params();
    Ground hard_spot = reference_ground();
    hard_spot.pan.drag_scale = 1.5;
    const Loads even = at(params, 30.0);
    const Loads spot = at(params, 30.0, {}, hard_spot);
    EXPECT_DOUBLE_EQ(spot.pan_n, even.pan_n);
    EXPECT_DOUBLE_EQ(spot.pan_friction, 1.5 * even.pan_friction);
    EXPECT_DOUBLE_EQ(spot.knives_n, 1.5 * even.knives_n);
    EXPECT_GT(spot.resistance_n, 1.3 * even.resistance_n);
}

TEST(Sled, ThrownSoilBuildsABermAtRest) {
    const Params params = reference_params();
    State state;
    constexpr double kThrown_m3_s = 0.01;
    for (int i = 0; i < 1000; ++i) {
        collect(state, params, kThrown_m3_s, kDt_s);
    }
    EXPECT_NEAR(state.berm_kg,
                params.berm.collected_share * soil::kLooseDensity_kg_m3 * kThrown_m3_s * 1.0, 1e-9);
    const Loads l = loads(params, state, {}, reference_ground());
    EXPECT_NEAR(l.berm_n, params.berm.friction_coefficient * state.berm_kg * kStandardGravity_m_s2,
                1e-9);
}

// Moving, the berm spills to the sides: with nothing thrown it shrinks by
// e over its spill distance, and with a steady supply it levels off where
// what lands balances what spills.
TEST(Sled, BermSpillsAsTheSledMoves) {
    const Params params = reference_params();
    constexpr double kSpeed_m_s = 2.0;
    State coasting{.velocity_m_s = kSpeed_m_s, .berm_kg = 300.0};
    const int steps = static_cast<int>(params.berm.spill_distance_m / kSpeed_m_s / kDt_s);
    for (int i = 0; i < steps; ++i) {
        collect(coasting, params, 0.0, kDt_s);
    }
    EXPECT_NEAR(coasting.berm_kg, 300.0 / std::exp(1.0), 0.5);

    constexpr double kThrown_m3_s = 0.02;
    State fed{.velocity_m_s = kSpeed_m_s};
    for (int i = 0; i < 20 * steps; ++i) {
        collect(fed, params, kThrown_m3_s, kDt_s);
    }
    const double landing_kg_s =
        params.berm.collected_share * soil::kLooseDensity_kg_m3 * kThrown_m3_s;
    EXPECT_NEAR(fed.berm_kg, landing_kg_s * params.berm.spill_distance_m / kSpeed_m_s,
                0.01 * fed.berm_kg);
}

// The berm only adds drag, and only ever holds the sled.
TEST(Sled, BermAddsToTheResistance) {
    const Params params = reference_params();
    const State clean{.position_m = 30.0, .distance_m = 30.0};
    State buried = clean;
    buried.berm_kg = 200.0;
    const Loads a = loads(params, clean, {}, reference_ground());
    const Loads b = loads(params, buried, {}, reference_ground());
    EXPECT_EQ(a.berm_n, 0.0);
    EXPECT_NEAR(b.resistance_n - a.resistance_n, b.berm_n, 1e-9);
}

// The day's track sets the push-down; the rest of the class's sled stays.
TEST(Sled, ConditionsSetThePushdown) {
    const Params sled = reference_params();
    const Params wet =
        with_conditions(sled, {.pushdown_start_m = 75.0, .box_travel_distance_m = {}});
    EXPECT_EQ(wet.pushdown_start_m, 75.0);
    EXPECT_EQ(wet.box_mass_kg, sled.box_mass_kg);
    EXPECT_EQ(wet.box_travel_distance_m, sled.box_travel_distance_m);
    EXPECT_EQ(validate(wet), std::nullopt);
    EXPECT_EQ(with_conditions(sled, {}).pushdown_start_m, sled.pushdown_start_m);
}

// A sled with a gearbox: its box reaches its end by one of the gears'
// travels (75, 80, 85 or 90 m), as the day's track may choose.
Params geared() {
    Params params = reference_params();
    params.box_gearbox = {.first_m = 75.0, .step_m = 5.0, .gears = 4};
    params.box_travel_distance_m = 90.0;
    return params;
}

TEST(Sled, TheBoxTravelsByOneOfItsGears) {
    EXPECT_EQ(validate(geared()), std::nullopt);
    for (const double travel_m : {75.0, 80.0, 85.0}) {
        Params params = geared();
        params.box_travel_distance_m = travel_m;
        EXPECT_EQ(validate(params), std::nullopt) << travel_m;
    }
    for (const double travel_m : {70.0, 88.0, 95.0}) {
        Params params = geared();
        params.box_travel_distance_m = travel_m;
        EXPECT_EQ(validate(params), ParamError::kBoxTravelNotAGear) << travel_m;
    }
    for (const BoxGearbox gearbox :
         {BoxGearbox{.first_m = 0.0, .step_m = 5.0, .gears = 4},
          BoxGearbox{.first_m = 75.0, .step_m = 0.0, .gears = 4},
          BoxGearbox{.first_m = 75.0, .step_m = 5.0, .gears = -1},
          BoxGearbox{.first_m = 75.0, .step_m = 5.0, .gears = kMaxBoxGears + 1}}) {
        Params params = geared();
        params.box_gearbox = gearbox;
        EXPECT_EQ(validate(params), ParamError::kBoxGearboxInvalid);
    }
    // No gearbox: any travel.
    Params free = geared();
    free.box_gearbox = {};
    free.box_travel_distance_m = 88.0;
    EXPECT_EQ(validate(free), std::nullopt);
}

// The track's gear: the box reaches its end earlier, so the sled drags
// harder sooner; the same distance on a later gear drags less.
TEST(Sled, AnEarlierGearPutsTheBoxForwardSooner) {
    const Params late = geared();
    const Params early =
        with_conditions(late, {.pushdown_start_m = {}, .box_travel_distance_m = 75.0});
    EXPECT_EQ(validate(early), std::nullopt);
    EXPECT_EQ(early.box_travel_distance_m, 75.0);
    EXPECT_DOUBLE_EQ(at(early, 75.0).box_ahead_of_wheels_m, early.box_end_ahead_of_wheels_m);
    EXPECT_LT(at(late, 75.0).box_ahead_of_wheels_m, early.box_end_ahead_of_wheels_m);
    EXPECT_GT(at(early, 60.0).resistance_n, at(late, 60.0).resistance_n);
}

// On softer ground the pan ploughs deeper and the wheels sink in: the same
// sled drags harder everywhere.
TEST(Sled, SofterTrackDragsHarder) {
    const Params params = reference_params();
    for (int metre = 0; metre <= 100; metre += 5) {
        const Loads firm = at(params, metre);
        const Loads soft = at(params, metre, {}, softer(reference_ground()));
        ASSERT_GT(soft.resistance_n, firm.resistance_n) << metre << " m";
        ASSERT_GT(soft.pan_friction, firm.pan_friction) << metre << " m";
    }
}

// Ploughing grows with the pan's pressure over the soil's strength; without
// it the pan just slides.
TEST(Sled, PanPloughsWithPressure) {
    Params params = reference_params();
    const Loads start = at(params, 0.0);
    const Loads end = at(params, 100.0);
    ASSERT_GT(end.pan_n, start.pan_n);
    EXPECT_GT(end.pan_friction, start.pan_friction);
    const double cone_index_pa = reference_ground().pan.cone_index_pa;
    EXPECT_NEAR(end.pan_friction,
                params.pan_friction_coefficient * (1.0 + params.pan_plough_coefficient * end.pan_n /
                                                             params.pan_area_m2 / cone_index_pa),
                1e-12);

    params.pan_plough_coefficient = 0.0;
    EXPECT_EQ(at(params, 100.0).pan_friction, params.pan_friction_coefficient);
}

// The wheels roll as towed tires: their resistance is Brixius' for their
// share of the load.
TEST(Sled, WheelsRollAsTowedTires) {
    Params params = reference_params();
    params.pan_plough_coefficient = 0.0;
    const Loads start = at(params, 0.0);
    const double per_wheel_n = start.wheels_n / params.wheel_count;
    const double rolling =
        tire::towed_rolling_resistance(params.wheel, per_wheel_n, reference_ground().wheels);
    EXPECT_NEAR(
        start.resistance_n,
        params.pan_friction_coefficient * start.pan_n + start.knives_n + rolling * start.wheels_n,
        1e-9);
    EXPECT_GT(rolling, 0.04);
    EXPECT_LT(rolling, 0.15);
}

// A sled's hard-pumped tires lose less in their carcass than a tractor's
// soft ones: their own losses, on top of sinking in.
TEST(Sled, TheWheelsOwnLossesAddToTheirRolling) {
    const Params soft = pivot_on_the_track();
    Params hard = soft;
    hard.wheel_rolling_losses = soft.wheel_rolling_losses / 2.0;
    const Loads soft_loads = at(soft, 0.0);
    const Loads hard_loads = at(hard, 0.0);
    EXPECT_NEAR(soft_loads.resistance_n - hard_loads.resistance_n,
                (soft.wheel_rolling_losses - hard.wheel_rolling_losses) * soft_loads.wheels_n,
                1e-6);
}

TEST(Sled, ResistanceHoldsAtRestWithoutPullingBack) {
    const Params params = reference_params();
    State state;
    for (int i = 0; i < 1000; ++i) {
        const Prediction p = predict(state, params, 20000.0, kDt_s);
        advance(state, p, 5000.0, kDt_s);
        ASSERT_EQ(state.velocity_m_s, 0.0);
        ASSERT_EQ(state.distance_m, 0.0);
    }
}

TEST(Sled, NetForceAcceleratesTheWholeSled) {
    const Params params = reference_params();
    State state{.position_m = 5.0};
    constexpr double kNet_n = 6500.0;
    for (int i = 0; i < 1000; ++i) {
        const Prediction p = predict(state, params, 1000.0, kDt_s);
        advance(state, p, 1000.0 + kNet_n, kDt_s);
    }
    EXPECT_NEAR(state.velocity_m_s, kNet_n / total_mass_kg(params), 1e-9);
    EXPECT_NEAR(state.position_m - 5.0, state.distance_m, 1e-12);
}

// ---- Sideways

// Steps only the sideways motion, at a fixed forward speed, with a side
// pull at the hook.
State swing(const Params& params, double forward_m_s, double hook_side_n, int steps) {
    State state{.position_m = 10.0, .velocity_m_s = forward_m_s, .distance_m = 10.0};
    const Ground ground = reference_ground();
    for (int i = 0; i < steps; ++i) {
        const Loads l = loads(params, state, {.forward_n = 20000.0}, ground);
        advance_lateral(state, params, l, hook_side_n, ground.wheels, kDt_s);
    }
    return state;
}

TEST(SledPlane, StaysInLineWithoutSidePull) {
    const State state = swing(reference_params(), 2.0, 0.0, 1000);
    EXPECT_EQ(state.lateral_velocity_m_s, 0.0);
    EXPECT_EQ(state.yaw_rate_rad_s, 0.0);
    EXPECT_EQ(state.heading_rad, 0.0);
    EXPECT_EQ(state.wheel_side_deflection_m, 0.0);
}

// Pulled left at the hook, ahead of the wheels, the sled turns left.
TEST(SledPlane, SidePullAtTheHookTurnsItThatWay) {
    const State left = swing(reference_params(), 2.0, 3000.0, 500);
    EXPECT_GT(left.heading_rad, 0.0);
    const State right = swing(reference_params(), 2.0, -3000.0, 500);
    EXPECT_EQ(right.heading_rad, -left.heading_rad);
}

// Sliding friction acts against the pan's sliding direction: sliding
// forward, little of it is left to resist sideways, so a moving sled
// swings far more easily than one at rest (the dog-tail).
TEST(SledPlane, SlidingSledSwingsMoreEasily) {
    const State moving = swing(reference_params(), 2.0, 3000.0, 500);
    const State at_rest = swing(reference_params(), 0.0, 3000.0, 500);
    EXPECT_GT(std::abs(moving.heading_rad), 5.0 * std::abs(at_rest.heading_rad));
}

TEST(SledPlane, HookSwingsWithTheHeading) {
    const Params params = reference_params();
    const Hook straight = hook(params, State{.position_m = 5.0, .velocity_m_s = 2.0});
    EXPECT_EQ(straight.x_m, 5.0 + params.hook_ahead_of_wheels_m);
    EXPECT_EQ(straight.y_m, 0.0);
    EXPECT_EQ(straight.z_m, params.hook_height_m);
    EXPECT_EQ(straight.velocity_x_m_s, 2.0);
    const Hook turned =
        hook(params, State{.position_m = 5.0, .heading_rad = 0.2, .yaw_rate_rad_s = 0.1});
    EXPECT_NEAR(turned.y_m, params.hook_ahead_of_wheels_m * std::sin(0.2), 1e-15);
    // Turning left, the hook ahead of the wheels moves left.
    EXPECT_NEAR(turned.velocity_y_m_s, params.hook_ahead_of_wheels_m * 0.1 * std::cos(0.2), 1e-15);
}

TEST(SledPlane, MovesAlongItsHeading) {
    const Params params = reference_params();
    State state{.velocity_m_s = 2.0, .heading_rad = 0.3};
    const Prediction p = predict(state, params, 0.0, kDt_s);
    advance(state, p, 0.0, kDt_s);
    EXPECT_NEAR(state.position_m, 2.0 * std::cos(0.3) * kDt_s, 1e-15);
    EXPECT_NEAR(state.lateral_position_m, 2.0 * std::sin(0.3) * kDt_s, 1e-15);
    EXPECT_NEAR(state.distance_m, 2.0 * kDt_s, 1e-15);
}

TEST(SledPlane, RejectsNonsense) {
    Params params = reference_params();
    params.frame_yaw_inertia_kg_m2 = 0.0;
    EXPECT_EQ(validate(params), ParamError::kYawInertiaNotPositive);
    params = reference_params();
    params.wheel_cornering.limit = 0.0;
    EXPECT_EQ(validate(params), ParamError::kWheelCornering);
}

// At rest the sled holds against its breakaway ratio times what it drags
// rolling, with the chain pulling as it pulls, every time it starts from a
// standstill: the chain's upward pull at the hook unloads the pan at rest
// as moving, and a heavier box breaks away harder. A ratio below 1 is
// refused.
TEST(Sled, BreaksAwayHarderThanItRolls) {
    Params params = reference_params();
    params.breakaway_ratio = 1.5;
    const HookForce level{.forward_n = 10000.0};
    // Creeping: rolling, but too slow for the knives to throw their soil.
    constexpr double kCreep_m_s = 1e-6;
    const double rolling_n =
        loads(params, State{.velocity_m_s = kCreep_m_s}, level, reference_ground()).resistance_n;
    const double rest_n = loads(params, State{}, level, reference_ground()).resistance_n;
    EXPECT_NEAR(rest_n, 1.5 * rolling_n, 1e-6);
    EXPECT_NEAR(loads(params, State{.distance_m = 50.0}, level, reference_ground()).resistance_n,
                1.5 * loads(params, State{.velocity_m_s = kCreep_m_s, .distance_m = 50.0}, level,
                            reference_ground())
                          .resistance_n,
                1e-6)
        << "stopped in the pull: it breaks away again";
    const HookForce lifting{.forward_n = 10000.0, .up_n = 4000.0};
    EXPECT_LT(loads(params, State{}, lifting, reference_ground()).resistance_n, rest_n)
        << "the chain's lift unloads the pan at rest too";
    Params heavier = params;
    heavier.box_mass_kg += 2000.0;
    EXPECT_GT(loads(heavier, State{}, level, reference_ground()).resistance_n, rest_n);
    params.breakaway_ratio = 1.0;
    EXPECT_NEAR(loads(params, State{}, level, reference_ground()).resistance_n, rolling_n, 1e-6)
        << "at 1, no more than rolling";
    params.breakaway_ratio = 0.9;
    EXPECT_EQ(validate(params), ParamError::kBreakawayOutOfRange);
}

// A box made heavier or lighter behind the wheels is moved only as far
// forward as the sled balances; however the masses round, it never tips.
TEST(SledParams, ABoxChangedBehindTheWheelsNeverTipsTheSled) {
    Params sled = reference_params();
    sled.box_start_ahead_of_wheels_m = -0.65;
    sled.box_max_mass_kg = 40000.0;
    constexpr int kBoxes = 300;
    for (int i = 0; i < kBoxes; ++i) {
        const double box_kg = 500.0 + 97.3 * i;
        Params changed = sled;
        changed.box_mass_kg = box_kg;
        changed = adjusted(changed, {.box_mass_kg = 0.0}, 1);
        ASSERT_EQ(validate(changed), std::nullopt) << box_kg;
        ASSERT_EQ(validate(adjusted(changed, {.box_mass_kg = box_kg * 0.1}, -1)), std::nullopt)
            << box_kg;
    }
    Params tail_heavy = sled;  // unvalidated: the frame behind the wheels
    tail_heavy.frame_cg_ahead_of_wheels_m = -0.5;
    tail_heavy.box_mass_kg = 5000.0;
    const Params moved = adjusted(tail_heavy, {.box_mass_kg = 0.0}, 1);
    EXPECT_GE(tail_heavy.frame_mass_kg * tail_heavy.frame_cg_ahead_of_wheels_m +
                  moved.box_mass_kg * moved.box_start_ahead_of_wheels_m,
              0.0)
        << "moved forward until it balances";
}

}  // namespace
}  // namespace tp::sled
