#include "tp/core/collision/collision.hpp"
#include "tp/core/driveline/driveline.hpp"
#include "tp/core/pull/pull.hpp"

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
constexpr double kHardly_m = 1e-6;
// A fence along the left of the track, its near side here.
constexpr double kFence_m = 12.0;

Model model_with(const collision::Solids& solids) {
    const auto model = Model::create({.tractor = vehicle::testing::reference_params(),
                                      .sled = sled::testing::reference_params(),
                                      .track = track::testing::reference_params(),
                                      .solids = solids});
    if (!model) {
        std::abort();
    }
    return *model;
}

Model fenced_model() {
    collision::Solids solids;
    solids.count = 1;
    solids.at[0] = {.x_m = 50.0, .y_m = kFence_m + 0.5, .length_m = 200.0, .width_m = 1.0};
    return model_with(solids);
}

// The chain off, the sled held, the tractor put `x_m`, `y_m` from the start
// line, turned `heading_rad`.
State loose(const Model& model, double x_m, double y_m, double heading_rad) {
    State state = initial_state(model);
    state.hooked = false;
    state.sled_mode = SledMode::kHeld;
    state.tractor.chassis.position_m = model.start_line_m() + x_m;
    state.tractor.chassis.lateral_position_m = y_m;
    state.tractor.chassis.heading_rad = heading_rad;
    return state;
}

// Drives for `duration_s` in `gear`, the clutch let in over 2 s.
template <typename Check>
void drive(State& state, const Model& model, int gear, double duration_s, const Check& check) {
    const int steps = static_cast<int>(duration_s / kDt_s);
    for (int i = 0; i < steps; ++i) {
        const double pedal = std::clamp(1.0 - (i * kDt_s - 0.5) / 2.0, 0.0, 1.0);
        step(state, model, {.throttle = 0.6, .clutch_pedal = pedal, .gear = gear, .pull_on = false},
             kDt_s);
        check();
    }
}

double depth_in_m(const collision::Box& box, const collision::Box& other) {
    const auto found = collision::contact(box, other);
    return found ? found->depth_m : 0.0;
}

TEST(Contacts, AFenceStopsATractorDrivingStraightIntoIt) {
    const Model model = fenced_model();
    State state = loose(model, 30.0, 4.0, std::numbers::pi / 2.0);
    const double nose_m = vehicle::footprint(model.tractor().params()).ahead_m;
    double furthest_m = 0.0;
    drive(state, model, 4, 12.0, [&] {
        furthest_m = std::max(furthest_m, state.tractor.chassis.lateral_position_m + nose_m);
    });
    EXPECT_NEAR(furthest_m, kFence_m, kHardly_m) << "up to the fence, not into it";
    EXPECT_NEAR(state.tractor.chassis.velocity_m_s, 0.0, 0.01);
    // And out of it again, the engine started if it stalled there: the fence
    // pushes, it does not hold.
    state.tractor.engine = engine::initial_state(model.tractor().params().engine);
    drive(state, model, driveline::kReverse, 6.0, [] {});
    EXPECT_LT(state.tractor.chassis.lateral_position_m + nose_m, kFence_m - 0.5);
}

// Hit at a slant, the fence turns the tractor along it: it slides on.
TEST(Contacts, ATractorSlidesAlongAFenceItHitsAtASlant) {
    const Model model = fenced_model();
    State state = loose(model, 20.0, 6.0, 0.3);
    const collision::Box fence = model.solids()[0];
    double deepest_m = 0.0;
    drive(state, model, 4, 15.0, [&] {
        deepest_m =
            std::max(deepest_m, depth_in_m(tractor_box(model, state.tractor.chassis), fence));
    });
    EXPECT_LT(deepest_m, 0.01);
    EXPECT_GT(state.tractor.chassis.velocity_m_s, 0.5) << "drives on";
    EXPECT_NEAR(state.tractor.chassis.heading_rad, 0.0, 0.05) << "along the fence";
}

TEST(Contacts, AParkedTractorIsSolid) {
    const vehicle::Params tractor = vehicle::testing::reference_params();
    collision::Solids solids;
    solids.count = 1;
    solids.at[0] = parked(tractor, 40.0, -10.0, std::numbers::pi / 2.0);
    const Model model = model_with(solids);
    // Into its side, from behind it down the track.
    State state = loose(model, 30.0, -9.0, 0.0);
    drive(state, model, 4, 12.0, [] {});
    const vehicle::Footprint footprint = vehicle::footprint(tractor);
    EXPECT_NEAR(state.tractor.chassis.position_m - model.start_line_m() + footprint.ahead_m,
                40.0 - footprint.half_width_m, 0.01);
}

TEST(Contacts, TheSledsSideStopsTheTractor) {
    const Model model = model_with({});
    const double nose_m = vehicle::footprint(model.tractor().params()).ahead_m;
    State state = loose(model, -5.0, -8.0, std::numbers::pi / 2.0);
    drive(state, model, 4, 12.0, [] {});
    EXPECT_NEAR(state.tractor.chassis.lateral_position_m + nose_m, -0.5 * model.sled().body.width_m,
                0.01);
}

// Driving itself back, the sled waits for a tractor behind it, and goes on
// to the start line once the tractor is gone.
TEST(Contacts, TheSledDrivingBackWaitsForTheTractor) {
    const Model model = model_with({});
    State state = loose(model, 5.0, 0.0, std::numbers::pi / 2.0);
    state.sled.position_m = model.sled_start_m() + 40.0;
    state.sled_mode = SledMode::kDrivingBack;
    const vehicle::Input standing{.brake_left = 1.0, .brake_right = 1.0, .pull_on = false};
    const auto let_go_s = [&](double duration_s) {
        for (int i = 0; i < static_cast<int>(duration_s / kDt_s); ++i) {
            step(state, model, standing, kDt_s);
        }
    };
    const double tractor_x_m = state.tractor.chassis.position_m;
    let_go_s(40.0);
    EXPECT_GT(state.sled.position_m, model.sled_start_m() + 5.0) << "waits";
    EXPECT_EQ(state.sled.velocity_m_s, 0.0);
    EXPECT_NEAR(state.tractor.chassis.position_m, tractor_x_m, 0.01) << "pushes nothing";
    state.tractor.chassis.lateral_position_m = -10.0;
    let_go_s(40.0);
    EXPECT_EQ(state.sled.position_m, model.sled_start_m());
}

// A sled rolling on up to a slower tractor pushes it on: their momentum
// together stays, and the energy does not grow.
TEST(Contacts, ARollingSledPushesTheTractorOn) {
    const Model model = model_with({});
    State state = initial_state(model);
    const sled::Params& sled = model.sled();
    const double tractor_kg = model.tractor().params().chassis.mass_kg;
    const double sled_kg = sled.frame_mass_kg + sled.box_mass_kg;
    // Its tires a millimetre from the fenders.
    const collision::Box box = tractor_box(model, state.tractor.chassis);
    const collision::Box behind = sled_box(sled, state.sled);
    const double gap_m = (box.x_m - box.half_length_m) - (behind.x_m + behind.half_length_m);
    state.sled.position_m += gap_m - 0.001;
    state.sled.velocity_m_s = 2.0;
    state.tractor.driveline.output_omega_rad_s = 0.0;
    step(state, model, {.clutch_pedal = 1.0}, kDt_s);
    const double tractor_m_s = state.tractor.chassis.velocity_m_s;
    const double sled_m_s = state.sled.velocity_m_s;
    EXPECT_NEAR(tractor_m_s, sled_m_s, 1e-9) << "on together";
    // Within what the ground takes in a step or two.
    EXPECT_NEAR(tractor_kg * tractor_m_s + sled_kg * sled_m_s, sled_kg * 2.0, 0.01 * sled_kg);
    EXPECT_LT(tractor_kg * tractor_m_s * tractor_m_s + sled_kg * sled_m_s * sled_m_s,
              sled_kg * 4.0);
}

// Off its centre of gravity, a hit turns the body and takes energy, never
// gives any; the spot that touches ends up with no speed into the wall.
TEST(Contacts, AHitTakesEnergyAndTurnsTheBody) {
    const chassis::Params body = vehicle::testing::reference_params().chassis;
    chassis::State state{.velocity_m_s = 3.0, .lateral_velocity_m_s = 0.2};
    const auto energy_j = [&] {
        const double cg_side_m_s =
            state.lateral_velocity_m_s + body.cg_ahead_of_rear_axle_m * state.yaw_rate_rad_s;
        return 0.5 * body.mass_kg *
                   (state.velocity_m_s * state.velocity_m_s + cg_side_m_s * cg_side_m_s) +
               0.5 * body.yaw_inertia_kg_m2 * state.yaw_rate_rad_s * state.yaw_rate_rad_s;
    };
    const double before_j = energy_j();
    // A post against the left front.
    const chassis::Obstacle post{.normal_x = -1.0, .x_m = 2.5, .y_m = 1.0};
    EXPECT_GT(chassis::stop_against(state, body, post), 0.0);
    EXPECT_LT(energy_j(), before_j);
    EXPECT_GT(state.yaw_rate_rad_s, 0.0) << "turned left, round the post";
    EXPECT_NEAR(state.velocity_m_s - state.yaw_rate_rad_s * post.y_m, 0.0, 1e-9);
    const chassis::State after = state;
    EXPECT_NEAR(chassis::stop_against(state, body, post), 0.0, 1e-6) << "stopped already";
    EXPECT_NEAR(state.velocity_m_s, after.velocity_m_s, 1e-9);
}

}  // namespace
}  // namespace tp::pull
