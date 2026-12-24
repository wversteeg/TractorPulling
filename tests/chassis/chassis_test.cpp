#include "tp/core/chassis/chassis.hpp"

#include "tp/core/units/constants.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>

#include "reference_chassis.hpp"

namespace tp::chassis {
namespace {

using testing::reference_params;
using units::kStandardGravity_m_s2;

constexpr double kDt_s = 0.001;
// Front tires' motion resistance per unit of load on a firm track.
constexpr double kFrontRollingResistance = 0.06;

double weight_n(const Params& params) {
    return params.mass_kg * kStandardGravity_m_s2;
}

// Nose-up moment of the static weight about the rear axle [N·m]: what the
// drive torque must exceed to lift the front.
double tipping_moment_nm(const Params& params) {
    return weight_n(params) * params.cg_ahead_of_rear_axle_m;
}

// The rear axle's height as the body is measured, and at rest [m].
double measured_axle_height_m(const Params& params) {
    return params.rear_axle_height_m - params.rear_tires_measured_deflection_m;
}

double rest_axle_height_m(const Params& params) {
    return params.rear_axle_height_m - rear_tires_rest_deflection_m(params);
}

double cg_above_axle_m(const Params& params) {
    return params.cg_height_m - measured_axle_height_m(params);
}

double pitch_inertia_about_axle(const Params& params) {
    const double b_m = params.cg_ahead_of_rear_axle_m;
    const double h_m = cg_above_axle_m(params);
    return params.pitch_inertia_kg_m2 + params.mass_kg * (b_m * b_m + h_m * h_m);
}

// Pitch at which the wheelie bar tip reaches the ground, by bisection.
double bar_contact_pitch_rad(const Params& params) {
    const double tip_z_m = params.wheelie_bar.tip_height_m - measured_axle_height_m(params);
    const auto depth_m = [&](double pitch_rad) {
        return -rest_axle_height_m(params) +
               params.wheelie_bar.behind_rear_axle_m * std::sin(pitch_rad) -
               tip_z_m * std::cos(pitch_rad);
    };
    double low = 0.0;
    double high = kMaxWheelieBarContactPitch_rad;
    for (int i = 0; i < 60; ++i) {
        const double mid = 0.5 * (low + high);
        (depth_m(mid) > 0.0 ? high : low) = mid;
    }
    return low;
}

// The chassis pitching under constant loads, the longitudinal motion held.
// The axle torque is the reaction of the rear tires' grip: none while they
// are off the ground, and with `grip_limited` in proportion to what they
// carry (the torque given with all the weight on them), as a tire's grip
// is.
struct PitchRig {
    Params params = reference_params();
    State state;
    AxleLoads loads;
    double max_pitch_rad = -1.0;
    double min_pitch_rad = 1.0;
    bool front_lifted = false;
    bool grip_limited = false;

    void run(double axle_torque_nm, double drawbar_n, double acceleration_m_s2, double seconds) {
        run(axle_torque_nm, {.pull_n = drawbar_n}, acceleration_m_s2, seconds);
    }

    void run(double axle_torque_nm, const Drawbar& drawbar, double acceleration_m_s2,
             double seconds) {
        for (int i = 0; i < static_cast<int>(seconds / kDt_s); ++i) {
            state.acceleration_m_s2 = acceleration_m_s2;
            loads = axle_loads(params, state);
            front_lifted = front_lifted || loads.front_lifted;
            const double weight = params.mass_kg * kStandardGravity_m_s2;
            // The tires drive only while they carry load; grip-limited, in
            // proportion to it.
            double torque_nm = loads.rear_n > 0.0 ? axle_torque_nm : 0.0;
            if (grip_limited) {
                torque_nm = axle_torque_nm * loads.rear_n / weight;
            }
            advance_pitch(state, params, torque_nm, drawbar, kFrontRollingResistance, kDt_s);
            max_pitch_rad = std::max(max_pitch_rad, state.pitch_rad);
            min_pitch_rad = std::min(min_pitch_rad, state.pitch_rad);
        }
        loads = axle_loads(params, state);
    }
};

TEST(ChassisParams, ReferenceIsValid) {
    EXPECT_EQ(validate(reference_params()), std::nullopt);
}

TEST(ChassisParams, RejectsNonsense) {
    const auto with = [](auto mutate) {
        Params p = reference_params();
        mutate(p);
        return validate(p);
    };
    EXPECT_EQ(with([](Params& p) { p.mass_kg = 0.0; }), ParamError::kMassNotPositive);
    EXPECT_EQ(with([](Params& p) { p.front_weight_kg = 60.0; }), ParamError::kFrontWeightOutOfRange)
        << "no tank place";
    EXPECT_EQ(with([](Params& p) {
                  p.coolant_tank_ahead_of_rear_axle_m = 2.2;
                  p.front_weight_kg = -1.0;
              }),
              ParamError::kFrontWeightOutOfRange);
    EXPECT_EQ(with([](Params& p) {
                  p.coolant_tank_ahead_of_rear_axle_m = 2.2;
                  p.front_weight_kg = p.mass_kg;
              }),
              ParamError::kFrontWeightOutOfRange);
    EXPECT_EQ(with([](Params& p) {
                  p.coolant_tank_ahead_of_rear_axle_m = 2.2;
                  p.front_weight_kg = 60.0;
              }),
              std::nullopt);
    EXPECT_EQ(with([](Params& p) { p.mass_kg = std::nan(""); }), ParamError::kNotFinite);
    EXPECT_EQ(with([](Params& p) {
                  p.wheelie_bar.contact.damping_n_s_per_m = std::numeric_limits<double>::infinity();
              }),
              ParamError::kNotFinite);
    EXPECT_EQ(with([](Params& p) { p.wheelbase_m = -1.0; }), ParamError::kWheelbaseNotPositive);
    EXPECT_EQ(with([](Params& p) { p.cg_ahead_of_rear_axle_m = p.wheelbase_m; }),
              ParamError::kCgOutsideWheelbase);
    EXPECT_EQ(with([](Params& p) { p.cg_ahead_of_rear_axle_m = 0.0; }),
              ParamError::kCgOutsideWheelbase);
    EXPECT_EQ(with([](Params& p) { p.cg_height_m = 0.0; }), ParamError::kCgHeightNotPositive);
    EXPECT_EQ(with([](Params& p) { p.pitch_inertia_kg_m2 = 0.0; }),
              ParamError::kPitchInertiaNotPositive);
    EXPECT_EQ(with([](Params& p) { p.rear_axle_height_m = 0.0; }),
              ParamError::kRearAxleHeightNotPositive);
    EXPECT_EQ(with([](Params& p) { p.rear_track_m = 0.0; }), ParamError::kRearTrackNotPositive);
    EXPECT_EQ(with([](Params& p) { p.hitch_height_m = -0.1; }), ParamError::kHitchHeightNegative);
    EXPECT_EQ(with([](Params& p) { p.hitch_behind_rear_axle_m = -0.1; }),
              ParamError::kHitchAheadOfRearAxle);
    EXPECT_EQ(with([](Params& p) { p.hitch_min_height_m = -0.1; }), ParamError::kHitchRangeInvalid);
    EXPECT_EQ(with([](Params& p) { p.hitch_min_height_m = p.hitch_height_m + 0.01; }),
              ParamError::kHitchRangeInvalid);
    EXPECT_EQ(with([](Params& p) { p.hitch_min_height_m = std::nan(""); }),
              ParamError::kHitchRangeInvalid);
    EXPECT_EQ(with([](Params& p) { p.hitch_min_height_m = p.hitch_height_m; }), std::nullopt);
    EXPECT_EQ(with([](Params& p) { p.front_tires.stiffness_n_per_m = 0.0; }),
              ParamError::kFrontTireStiffnessNotPositive);
    EXPECT_EQ(with([](Params& p) { p.front_tires.damping_n_s_per_m = -1.0; }),
              ParamError::kFrontTireDampingNegative);
    EXPECT_EQ(with([](Params& p) { p.rear_tires.stiffness_n_per_m = 0.0; }),
              ParamError::kRearTireStiffnessNotPositive);
    EXPECT_EQ(with([](Params& p) { p.rear_tires.damping_n_s_per_m = -1.0; }),
              ParamError::kRearTireDampingNegative);
    EXPECT_EQ(with([](Params& p) { p.rear_tires_measured_deflection_m = -0.01; }),
              ParamError::kRearTireDeflectionOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.rear_tires_measured_deflection_m = p.rear_axle_height_m; }),
              ParamError::kRearTireDeflectionOutOfRange);
    // So soft the tractor's weight would squash them flat.
    EXPECT_EQ(with([](Params& p) { p.rear_tires.stiffness_n_per_m = 20000.0; }),
              ParamError::kRearTireDeflectionOutOfRange);
    EXPECT_EQ(with([](Params& p) { p.wheelie_bar.behind_rear_axle_m = 0.0; }),
              ParamError::kWheelieBarNotBehindRearAxle);
    EXPECT_EQ(with([](Params& p) { p.wheelie_bar.tip_height_m = 0.0; }),
              ParamError::kWheelieBarTipNotAboveGround);
    // A short bar with its tip high only touches down past 30° nose-up.
    EXPECT_EQ(with([](Params& p) {
                  p.wheelie_bar.behind_rear_axle_m = 0.5;
                  p.wheelie_bar.tip_height_m = 0.6;
              }),
              ParamError::kWheelieBarTooHigh);
    EXPECT_EQ(with([](Params& p) { p.wheelie_bar.contact.stiffness_n_per_m = 0.0; }),
              ParamError::kWheelieBarStiffnessNotPositive);
    EXPECT_EQ(with([](Params& p) { p.wheelie_bar.contact.damping_n_s_per_m = -1.0; }),
              ParamError::kWheelieBarDampingNegative);
    EXPECT_EQ(with([](Params& p) { p.wheelie_bar.rolling_resistance_coefficient = 1.0; }),
              ParamError::kWheelieBarRollingResistanceOutOfRange);
}

TEST(Chassis, StaticLoadsFollowTheCentreOfGravity) {
    const Params params = reference_params();
    const AxleLoads loads = axle_loads(params, State{});
    EXPECT_NEAR(loads.rear_n, 0.6 * weight_n(params), 1e-9);
    EXPECT_NEAR(loads.front_n, 0.4 * weight_n(params), 1e-9);
    EXPECT_EQ(loads.wheelie_bar_n, 0.0);
    EXPECT_FALSE(loads.front_lifted);
}

// Level and at rest is the balance: the tractor does not drift.
TEST(Chassis, RestsLevel) {
    PitchRig rig;
    rig.run(0.0, 0.0, 0.0, 10.0);
    EXPECT_NEAR(rig.state.pitch_rad, 0.0, 1e-12);
    EXPECT_NEAR(rig.state.pitch_rate_rad_s, 0.0, 1e-12);
}

// Settled, the ground carries exactly the weight, however it is shared:
// on all four tires, with the front light, and standing on the bar.
TEST(Chassis, SettledLoadsAddUpToTheWeight) {
    const Params params = reference_params();
    for (const double fraction : {0.0, 0.5, 1.5}) {
        PitchRig rig;
        rig.grip_limited = fraction > 1.0;
        // On the bar it rocks for a while: the grip grows as the rear
        // tires squash, which feeds the rocking.
        rig.run(fraction * tipping_moment_nm(params), 0.0, 0.0, 15.0);
        EXPECT_NEAR(rig.loads.rear_n + rig.loads.front_n + rig.loads.wheelie_bar_n,
                    weight_n(params), 1e-3 * weight_n(params))
            << fraction;
        EXPECT_GE(rig.loads.rear_n, 0.0);
    }
}

// At rest the rear tires squash under their share of the weight, by its
// ratio to their stiffness; softer tires squash more.
TEST(Chassis, RearTiresSquashUnderTheirShareAtRest) {
    Params params = reference_params();
    const double rear_n = 0.6 * weight_n(params);
    EXPECT_NEAR(rear_tires_rest_deflection_m(params), rear_n / params.rear_tires.stiffness_n_per_m,
                1e-15);
    EXPECT_NEAR(rear_tires_deflection_m(params, State{}), rear_tires_rest_deflection_m(params),
                1e-15);
    const double firm_m = rear_tires_rest_deflection_m(params);
    params.rear_tires.stiffness_n_per_m *= 0.5;
    EXPECT_NEAR(rear_tires_rest_deflection_m(params), 2.0 * firm_m, 1e-15);
    // Without a spring (not yet on its tires) the tires are rigid.
    params.rear_tires.stiffness_n_per_m = 0.0;
    EXPECT_EQ(rear_tires_rest_deflection_m(params), 0.0);
}

// Pulling on the hitch while the rear tires carry the pull at the ground
// moves load from the front to the rear axle by F h_hitch / L, as for a
// rigid tractor; accelerating moves m a h_cg / L. The settled pitch is a few
// mrad, so the rigid result holds to well under 1 %.
TEST(Chassis, SettlesToTheRigidWeightTransfer) {
    const Params params = reference_params();
    const double static_front_n = 0.4 * weight_n(params);

    // The tires carry the pull at the ground, below the axle where it
    // stands.
    const double axle_m = rest_axle_height_m(params);
    constexpr double kPull_n = 10000.0;
    PitchRig pulling;
    pulling.run(kPull_n * axle_m, kPull_n, 0.0, 5.0);
    const double pull_transfer_n = kPull_n * params.hitch_height_m / params.wheelbase_m;
    EXPECT_NEAR(static_front_n - pulling.loads.front_n, pull_transfer_n, 0.01 * pull_transfer_n);
    EXPECT_NEAR(pulling.loads.rear_n + pulling.loads.front_n, weight_n(params), 0.05);

    constexpr double kAcceleration_m_s2 = 1.0;
    const double force_n = params.mass_kg * kAcceleration_m_s2;
    PitchRig accelerating;
    accelerating.run(force_n * axle_m, 0.0, kAcceleration_m_s2, 5.0);
    const double accel_transfer_n = force_n * params.cg_height_m / params.wheelbase_m;
    EXPECT_NEAR(static_front_n - accelerating.loads.front_n, accel_transfer_n,
                0.01 * accel_transfer_n);
}

// Raising the axle torque slowly, the front lifts once its reaction
// outweighs the tractor about the rear axle, and not before.
TEST(Chassis, AxleTorqueBeyondTheWeightLiftsTheFront) {
    const Params params = reference_params();
    const auto ramp_to = [&](double fraction) {
        PitchRig rig;
        for (int i = 1; i <= 2000; ++i) {
            rig.run(fraction * tipping_moment_nm(params) * i / 2000.0, 0.0, 0.0, kDt_s);
        }
        rig.run(fraction * tipping_moment_nm(params), 0.0, 0.0, 1.0);
        return rig;
    };
    // Not 0.98: the nose rises some 0.8° before the front lets go, which
    // shortens the weight's lever by 0.3 %.
    const PitchRig below = ramp_to(0.95);
    EXPECT_FALSE(below.front_lifted);
    EXPECT_GT(below.loads.front_n, 0.0);

    const PitchRig above = ramp_to(1.02);
    EXPECT_TRUE(above.loads.front_lifted);
    EXPECT_EQ(above.loads.front_n, 0.0);
}

// With the centre of gravity above the axle, the weight's lever shrinks as
// the nose rises: resting on the bar, a wheelie holds on less torque than it
// took to lift the front (about 97 % here).
TEST(Chassis, AWheelieHoldsOnLessTorqueThanItTakesToLift) {
    const Params params = reference_params();
    const auto from_the_bar = [&](double fraction) {
        PitchRig rig;
        // Standing on the bar, the rear tires carry nearly all the weight:
        // the axle sinks, and the nose stands that much lower on the bar.
        rig.state.rear_sink_m = 0.4 * weight_n(params) / params.rear_tires.stiffness_n_per_m;
        rig.state.pitch_rad = bar_contact_pitch_rad(params) -
                              rig.state.rear_sink_m / params.wheelie_bar.behind_rear_axle_m;
        rig.run(fraction * tipping_moment_nm(params), 0.0, 0.0, 3.0);
        return rig;
    };
    const PitchRig held = from_the_bar(0.99);
    EXPECT_GT(held.loads.wheelie_bar_n, 0.0);
    EXPECT_GT(held.min_pitch_rad, 0.8 * bar_contact_pitch_rad(params));

    const PitchRig dropped = from_the_bar(0.8);
    EXPECT_FALSE(dropped.loads.front_lifted);
    EXPECT_EQ(dropped.loads.wheelie_bar_n, 0.0);
}

// In a wheelie the bar catches the tractor: pitch stops a little past the
// bar's touch-down angle, and the bar and rear tires carry everything.
// Hitting the bar with 1.5 times the tipping torque, the tractor rocks onto
// it, lifting the rear tires' load, and settles on it with the rear tires
// carrying nearly all the weight, the axle sunk and the nose that much
// lower. It overshoots by some 3° and rocks on the bar for several
// seconds, the grip growing and shrinking with the rear tires' load.
TEST(Chassis, WheelieBarCatchesTheTractor) {
    const Params params = reference_params();
    const double contact_rad = bar_contact_pitch_rad(params);
    PitchRig rig;
    rig.grip_limited = true;
    rig.run(1.5 * tipping_moment_nm(params), 0.0, 0.0, 15.0);
    EXPECT_GT(rig.max_pitch_rad, contact_rad);
    EXPECT_LT(rig.max_pitch_rad, contact_rad + 0.07);
    EXPECT_NEAR(rig.state.pitch_rad, contact_rad, 0.04);
    EXPECT_EQ(rig.loads.front_n, 0.0);
    EXPECT_TRUE(rig.loads.front_lifted);
    EXPECT_GT(rig.loads.wheelie_bar_n, 0.0);
    EXPECT_NEAR(rig.loads.rear_n + rig.loads.wheelie_bar_n, weight_n(params),
                1e-3 * weight_n(params));
    EXPECT_GT(rig.state.rear_sink_m, 0.0) << "the rear tires carry more than at rest";
}

// A strong pull at a low hitch pitches the nose down a little and loads the
// rear: the hitch below the axle pulls the body round nose-down.
TEST(Chassis, LowHitchHoldsTheNoseDown) {
    const Params params = reference_params();
    PitchRig rig;
    rig.run(0.0, 20000.0, 0.0, 3.0);
    EXPECT_LT(rig.state.pitch_rad, 0.0);
    EXPECT_GT(rig.loads.front_n, 0.4 * weight_n(params));
}

// Level, the hitch sits where the data puts it, give or take the rear
// tires squashing more or less at rest than as measured; nose-up, a hitch
// behind the axle swings down and forward; the rear sinking lowers it.
TEST(Chassis, HitchFollowsThePitch) {
    const Params params = reference_params();
    const Hitch level = hitch(params, State{.position_m = 10.0});
    EXPECT_DOUBLE_EQ(level.x_m, 10.0 - params.hitch_behind_rear_axle_m);
    EXPECT_NEAR(level.z_m,
                params.hitch_height_m + params.rear_tires_measured_deflection_m -
                    rear_tires_rest_deflection_m(params),
                1e-15);
    const Hitch sunk = hitch(params, State{.position_m = 10.0, .rear_sink_m = 0.02});
    EXPECT_NEAR(sunk.z_m, level.z_m - 0.02, 1e-15);

    const Hitch raised = hitch(params, State{.position_m = 10.0, .pitch_rad = 0.12});
    EXPECT_LT(raised.z_m, level.z_m - 0.04) << "about 5 cm lower on the wheelie bar";
    EXPECT_GT(raised.x_m, level.x_m);
}

// The hitch's velocity is the time derivative of its position.
TEST(Chassis, HitchVelocityMatchesItsMotion) {
    const Params params = reference_params();
    const State state{.position_m = 3.0,
                      .velocity_m_s = 2.0,
                      .pitch_rad = 0.05,
                      .pitch_rate_rad_s = 0.4,
                      .rear_sink_m = 0.01,
                      .rear_sink_rate_m_s = 0.3};
    constexpr double kStep_s = 1e-6;
    State later = state;
    later.position_m += state.velocity_m_s * kStep_s;
    later.pitch_rad += state.pitch_rate_rad_s * kStep_s;
    later.rear_sink_m += state.rear_sink_rate_m_s * kStep_s;
    const Hitch now = hitch(params, state);
    const Hitch next = hitch(params, later);
    EXPECT_NEAR(now.velocity_x_m_s, (next.x_m - now.x_m) / kStep_s, 1e-6);
    EXPECT_NEAR(now.velocity_z_m_s, (next.z_m - now.z_m) / kStep_s, 1e-6);
}

// A drawbar pulling the hitch down loads the rear tires by more than its
// own pull: the hitch is behind the axle, so it also levers weight off the
// front, by F d / L (2 % more: the rear sinking pitches the nose up a
// little, shortening the weight's lever).
TEST(Chassis, DownwardPullAtTheHitchLoadsTheRearTires) {
    const Params params = reference_params();
    constexpr double kDown_n = 5000.0;
    PitchRig level;
    level.run(0.0, 0.0, 0.0, 3.0);
    PitchRig pulled_down;
    pulled_down.run(0.0, Drawbar{.lift_n = -kDown_n}, 0.0, 5.0);
    const double lever_n = kDown_n * params.hitch_behind_rear_axle_m / params.wheelbase_m;
    EXPECT_NEAR(level.loads.front_n - pulled_down.loads.front_n, lever_n, 0.03 * lever_n);
    EXPECT_NEAR(pulled_down.loads.rear_n - level.loads.rear_n, kDown_n + lever_n, 0.01 * kDown_n);
    // The rear tires give under it: the axle sinks by the extra load over
    // their stiffness.
    EXPECT_NEAR(pulled_down.state.rear_sink_m,
                (kDown_n + lever_n) / pulled_down.params.rear_tires.stiffness_n_per_m,
                0.01 * kDown_n / pulled_down.params.rear_tires.stiffness_n_per_m);
}

// The body's energy: its motion (pitch and heave, coupled through the
// centre of gravity's lever), its height, and the tires' springs.
double pitch_energy_j(const Params& params, const State& state) {
    const double b_m = params.cg_ahead_of_rear_axle_m;
    const double h_m = cg_above_axle_m(params);
    const double s = std::sin(state.pitch_rad);
    const double c = std::cos(state.pitch_rad);
    const double x_c = b_m * c - h_m * s;
    const double sink_rate = state.rear_sink_rate_m_s;
    const double pitch_rate = state.pitch_rate_rad_s;
    const double kinetic_j = 0.5 * params.mass_kg * sink_rate * sink_rate -
                             params.mass_kg * x_c * sink_rate * pitch_rate +
                             0.5 * pitch_inertia_about_axle(params) * pitch_rate * pitch_rate;
    const double potential_j = weight_n(params) * (b_m * s + h_m * c - state.rear_sink_m);
    const double preload_m = 0.4 * weight_n(params) / params.front_tires.stiffness_n_per_m;
    const double front_m = std::max(preload_m + state.rear_sink_m - params.wheelbase_m * s, 0.0);
    const double rear_m = std::max(rear_tires_rest_deflection_m(params) + state.rear_sink_m, 0.0);
    return kinetic_j + potential_j +
           0.5 * params.front_tires.stiffness_n_per_m * front_m * front_m +
           0.5 * params.rear_tires.stiffness_n_per_m * rear_m * rear_m;
}

// Without damping the front tires bounce forever: the integrator neither
// creates nor (noticeably) destroys energy.
TEST(Chassis, UndampedPitchKeepsItsEnergy) {
    PitchRig rig;
    rig.params.front_tires.damping_n_s_per_m = 0.0;
    rig.params.rear_tires.damping_n_s_per_m = 0.0;
    rig.state.pitch_rad = 0.01;
    const double start_j = pitch_energy_j(rig.params, rig.state);
    const double swing_j = start_j - pitch_energy_j(rig.params, State{});
    for (int i = 0; i < 5; ++i) {
        rig.run(0.0, 0.0, 0.0, 1.0);
        EXPECT_NEAR(pitch_energy_j(rig.params, rig.state), start_j, 0.01 * swing_j);
    }
    // Pitch and heave swap energy, so the swing is not one pitch mode.
    EXPECT_LT(rig.min_pitch_rad, -0.005) << "still swinging through";
}

// With damping the bounce dies away and never gains energy.
TEST(Chassis, DampedPitchSettles) {
    PitchRig rig;
    rig.state.pitch_rad = 0.01;
    rig.state.rear_sink_m = 0.005;
    double energy_j = pitch_energy_j(rig.params, rig.state);
    for (int i = 0; i < 4000; ++i) {
        rig.run(0.0, 0.0, 0.0, kDt_s);
        const double next_j = pitch_energy_j(rig.params, rig.state);
        ASSERT_LE(next_j, energy_j + 1e-6);
        energy_j = next_j;
    }
    // About 15 % of critical damping: the swing decays as e^(-2.8 t).
    EXPECT_NEAR(rig.state.pitch_rad, 0.0, 1e-6);
    EXPECT_NEAR(rig.state.rear_sink_m, 0.0, 1e-6);
}

// Thrown upwards (a hard bump), the tractor leaves its rear tires: they
// carry nothing while the axle is above their unloaded height, and it
// comes down and settles on them again.
TEST(Chassis, TheRearTiresLeaveTheGroundWhenThrownUp) {
    PitchRig rig;
    rig.state.rear_sink_rate_m_s = -1.5;
    double min_sink_m = 0.0;
    bool rear_off = false;
    for (int i = 0; i < 300; ++i) {
        rig.run(0.0, 0.0, 0.0, kDt_s);
        min_sink_m = std::min(min_sink_m, rig.state.rear_sink_m);
        rear_off = rear_off || rig.loads.rear_n == 0.0;
    }
    EXPECT_TRUE(rear_off);
    EXPECT_LT(min_sink_m, -rear_tires_rest_deflection_m(rig.params))
        << "the axle above the tires' radius";
    rig.run(0.0, 0.0, 0.0, 10.0);
    EXPECT_NEAR(rig.state.rear_sink_m, 0.0, 1e-4);
    EXPECT_NEAR(rig.loads.rear_n + rig.loads.front_n, weight_n(rig.params),
                1e-3 * weight_n(rig.params));
}

// A contact's damper takes hold as it presses in (Hunt and Crossley): the
// front tires coming down fast are not struck by the whole damper at first
// touch. The pitch rate changes smoothly through the touchdown: its
// acceleration jumps well under a third of what the full damper's kick
// (c v L dt / I) would make it in one step.
TEST(Chassis, AContactsDamperTakesHoldAsItPressesIn) {
    PitchRig rig;
    const Params& params = rig.params;
    const double preload_m = weight_n(params) * params.cg_ahead_of_rear_axle_m /
                             params.wheelbase_m / params.front_tires.stiffness_n_per_m;
    // The front just clear of the ground, coming down.
    rig.state.pitch_rad = std::asin(preload_m / params.wheelbase_m) + 0.002;
    constexpr double kDown_rad_s = -0.5;
    rig.state.pitch_rate_rad_s = kDown_rad_s;
    // The largest step-to-step change in the pitch's acceleration over the
    // touchdown.
    double last_rate = rig.state.pitch_rate_rad_s;
    double last_change = 0.0;
    double kick = 0.0;
    bool touched = false;
    for (int i = 0; i < 50; ++i) {
        rig.run(0.0, 0.0, 0.0, kDt_s);
        const double change = rig.state.pitch_rate_rad_s - last_rate;
        if (i > 0) {
            kick = std::max(kick, std::abs(change - last_change));
        }
        touched = touched || rig.loads.front_n > 0.0;
        last_change = change;
        last_rate = rig.state.pitch_rate_rad_s;
    }
    ASSERT_TRUE(touched);
    const double full_kick = params.front_tires.damping_n_s_per_m * std::abs(kDown_rad_s) *
                             params.wheelbase_m * params.wheelbase_m * kDt_s /
                             pitch_inertia_about_axle(params);
    EXPECT_LT(kick, 0.3 * full_kick) << kick << " against " << full_kick;
}

TEST(Chassis, ConstantForceAcceleratesTheMass) {
    const Params params = reference_params();
    State state;
    constexpr double kForce_n = 7000.0;
    for (int i = 0; i < 1000; ++i) {
        const Prediction p = predict(state, params, 0.0, kDt_s);
        advance(state, p, kForce_n, kDt_s);
    }
    const double a_m_s2 = kForce_n / params.mass_kg;
    EXPECT_NEAR(state.velocity_m_s, a_m_s2 * 1.0, 1e-9);
    EXPECT_NEAR(state.acceleration_m_s2, a_m_s2, 1e-9);
    // Semi-implicit Euler is half a step ahead of the exact a t² / 2.
    EXPECT_NEAR(state.position_m, 0.5 * a_m_s2 * (1.0 + kDt_s), 1e-9);
}

// end_velocity_m_s() is the speed advance() moves to: the solvers that
// look ahead rely on it.
TEST(Chassis, EndVelocityIsWhatAdvanceSets) {
    const Params params = reference_params();
    for (const double force_n : {-30000.0, 0.0, 5000.0}) {
        State state{.velocity_m_s = 1.0};
        const Prediction p = predict(state, params, 8000.0, kDt_s);
        const double expected_m_s = end_velocity_m_s(p, force_n);
        advance(state, p, force_n, kDt_s);
        EXPECT_EQ(state.velocity_m_s, expected_m_s) << force_n;
        EXPECT_GE(expected_m_s, 0.0);
    }
}

TEST(Chassis, ResistanceHoldsAtRestWithoutPushingBack) {
    const Params params = reference_params();
    State state;
    for (int i = 0; i < 1000; ++i) {
        const Prediction p = predict(state, params, 20000.0, kDt_s);
        advance(state, p, 5000.0, kDt_s);
        ASSERT_EQ(state.velocity_m_s, 0.0);
        ASSERT_EQ(state.position_m, 0.0);
    }
}

// ---- Moving in the ground plane

TEST(ChassisPlane, StaysOnTheLineWithoutSideForces) {
    const Params params = reference_params();
    State state;
    for (int i = 0; i < 1000; ++i) {
        const Prediction p = predict(state, params, 0.0, kDt_s);
        advance_lateral(state, params, {}, kDt_s);
        advance(state, p, 7000.0, kDt_s);
    }
    EXPECT_GT(state.position_m, 0.5);
    EXPECT_EQ(state.lateral_position_m, 0.0);
    EXPECT_EQ(state.heading_rad, 0.0);
    EXPECT_EQ(state.lateral_velocity_m_s, 0.0);
    EXPECT_EQ(state.yaw_rate_rad_s, 0.0);
}

// Side forces balanced about the centre of gravity push the body sideways
// without turning it.
TEST(ChassisPlane, ForceThroughTheCentreOfGravityDoesNotTurn) {
    const Params params = reference_params();
    const double b_m = params.cg_ahead_of_rear_axle_m;
    constexpr double kSide_n = 3500.0;
    // F_f (L - b) = F_r b, F_f + F_r = kSide_n.
    const SideForces forces{.front_n = kSide_n * b_m / params.wheelbase_m,
                            .rear_n = kSide_n * (params.wheelbase_m - b_m) / params.wheelbase_m};
    State state;
    for (int i = 0; i < 1000; ++i) {
        advance_lateral(state, params, forces, kDt_s);
    }
    EXPECT_NEAR(state.yaw_rate_rad_s, 0.0, 1e-12);
    EXPECT_NEAR(state.lateral_velocity_m_s, kSide_n / params.mass_kg * 1.0, 1e-9);
}

TEST(ChassisPlane, FrontForceTurnsTowardsIt) {
    const Params params = reference_params();
    State state;
    constexpr double kSide_n = 1000.0;
    for (int i = 0; i < 100; ++i) {
        advance_lateral(state, params, {.front_n = kSide_n}, kDt_s);
    }
    const double moment_nm = kSide_n * (params.wheelbase_m - params.cg_ahead_of_rear_axle_m);
    EXPECT_NEAR(state.yaw_rate_rad_s, moment_nm / params.yaw_inertia_kg_m2 * 0.1, 1e-12);
    EXPECT_GT(state.heading_rad, 0.0);
    // A drawbar pulling the hitch to the right turns the nose left.
    State towed;
    advance_lateral(towed, params, {.hitch_n = -kSide_n}, kDt_s);
    EXPECT_GT(towed.yaw_rate_rad_s, 0.0);
}

TEST(ChassisPlane, MovesAlongItsHeading) {
    const Params params = reference_params();
    State state{.velocity_m_s = 2.0, .heading_rad = 0.3};
    const Prediction p = predict(state, params, 0.0, kDt_s);
    advance(state, p, 0.0, kDt_s);
    EXPECT_NEAR(state.position_m, 2.0 * std::cos(0.3) * kDt_s, 1e-15);
    EXPECT_NEAR(state.lateral_position_m, 2.0 * std::sin(0.3) * kDt_s, 1e-15);
}

// Turning at r while sliding sideways at v_cg feeds the forward speed by
// v_cg r: the body's momentum turns with it.
TEST(ChassisPlane, TurningSwapsSidewaysForForwardSpeed) {
    const Params params = reference_params();
    const State state{.lateral_velocity_m_s = 0.5, .yaw_rate_rad_s = 0.2};
    const Prediction p = predict(state, params, 0.0, kDt_s);
    const double cg_side_m_s = 0.5 + params.cg_ahead_of_rear_axle_m * 0.2;
    EXPECT_NEAR(p.free_velocity_m_s, cg_side_m_s * 0.2 * kDt_s, 1e-15);
}

TEST(ChassisPlane, HitchSwingsWithTheHeading) {
    const Params params = reference_params();
    const Hitch straight = hitch(params, State{.position_m = 10.0});
    const Hitch turned = hitch(params, State{.position_m = 10.0, .heading_rad = 0.2});
    const double behind_m = 10.0 - straight.x_m;
    EXPECT_NEAR(turned.x_m, 10.0 - behind_m * std::cos(0.2), 1e-12);
    // Turned left, the hitch behind the axle swings right.
    EXPECT_NEAR(turned.y_m, -behind_m * std::sin(0.2), 1e-12);
    // Turning left, it moves right.
    const Hitch turning = hitch(params, State{.yaw_rate_rad_s = 0.5});
    EXPECT_NEAR(turning.velocity_y_m_s, -behind_m * 0.5, 1e-12);
}

TEST(ChassisPlane, RejectsNoYawInertia) {
    Params params = reference_params();
    params.yaw_inertia_kg_m2 = 0.0;
    EXPECT_EQ(validate(params), ParamError::kYawInertiaNotPositive);
}

// The ballast where it was built in leaves the tractor as it is, bit for
// bit, so an untuned tractor pulls exactly as before.
TEST(Ballast, AsBuiltIsTheTractor) {
    const Params params = reference_params();
    const Params same = with_ballast_at(params, params.ballast.position);
    EXPECT_EQ(same.cg_ahead_of_rear_axle_m, params.cg_ahead_of_rear_axle_m);
    EXPECT_EQ(same.pitch_inertia_kg_m2, params.pitch_inertia_kg_m2);
    EXPECT_EQ(same.yaw_inertia_kg_m2, params.yaw_inertia_kg_m2);
}

// Moving the weights forward moves the centre of gravity forward by their
// share of the mass and the distance, and takes load off the rear axle;
// the mass stays.
TEST(Ballast, MovesTheCentreOfGravity) {
    const Params params = reference_params();
    const Ballast& ballast = params.ballast;
    const Params rear = with_ballast_at(params, 0.0);
    const Params front = with_ballast_at(params, 1.0);
    const double span_m = ballast.front_ahead_of_rear_axle_m - ballast.rear_ahead_of_rear_axle_m;
    EXPECT_NEAR(front.cg_ahead_of_rear_axle_m - rear.cg_ahead_of_rear_axle_m,
                ballast.mass_kg * span_m / params.mass_kg, 1e-12);
    EXPECT_EQ(front.mass_kg, params.mass_kg);
    EXPECT_GT(rear_axle_share(rear), rear_axle_share(params));
    EXPECT_LT(rear_axle_share(front), rear_axle_share(params));
    // The shipped range: about 68 % to 52 % on the rear axle.
    EXPECT_NEAR(rear_axle_share(rear), 0.68, 0.01);
    EXPECT_NEAR(rear_axle_share(front), 0.52, 0.01);
    // Held to its range; not finite leaves it where it was built.
    EXPECT_EQ(with_ballast_at(params, 2.0).cg_ahead_of_rear_axle_m, front.cg_ahead_of_rear_axle_m);
    EXPECT_EQ(
        with_ballast_at(params, std::numeric_limits<double>::quiet_NaN()).cg_ahead_of_rear_axle_m,
        params.cg_ahead_of_rear_axle_m);
    EXPECT_EQ(
        with_ballast_at(params, std::numeric_limits<double>::infinity()).cg_ahead_of_rear_axle_m,
        params.cg_ahead_of_rear_axle_m);
}

// The inertias follow the parallel axis theorem: the same weights moved by
// the same amount either way from the middle of the rest of the tractor
// change them the same, and moving weights away from the centre of
// gravity adds inertia.
TEST(Ballast, TheInertiasFollow) {
    Params params = reference_params();
    // Built in at the centre of gravity, the ballast can move as far either
    // way from it.
    const double cg_m = params.cg_ahead_of_rear_axle_m;
    params.ballast.rear_ahead_of_rear_axle_m = cg_m - 1.0;
    params.ballast.front_ahead_of_rear_axle_m = cg_m + 1.0;
    params.ballast.position = 0.5;
    ASSERT_EQ(validate(params), std::nullopt);
    const Params rear = with_ballast_at(params, 0.0);
    const Params front = with_ballast_at(params, 1.0);
    EXPECT_NEAR(rear.pitch_inertia_kg_m2, front.pitch_inertia_kg_m2, 1e-9);
    EXPECT_GT(front.pitch_inertia_kg_m2, params.pitch_inertia_kg_m2);
    EXPECT_GT(front.yaw_inertia_kg_m2, params.yaw_inertia_kg_m2);
    // Moved there and back: the tractor as built.
    Params there = front;
    there.ballast.position = 1.0;
    const Params back = with_ballast_at(there, 0.5);
    EXPECT_NEAR(back.cg_ahead_of_rear_axle_m, params.cg_ahead_of_rear_axle_m, 1e-12);
    EXPECT_NEAR(back.pitch_inertia_kg_m2, params.pitch_inertia_kg_m2, 1e-9);
}

TEST(Ballast, RejectsNonsense) {
    const auto with = [](auto change) {
        Params params = reference_params();
        change(params.ballast);
        return validate(params);
    };
    EXPECT_EQ(with([](Ballast&) {}), std::nullopt);
    EXPECT_EQ(with([](Ballast& b) { b = {}; }), std::nullopt) << "no ballast";
    EXPECT_EQ(with([](Ballast& b) { b.mass_kg = -1.0; }), ParamError::kBallastOutOfRange);
    EXPECT_EQ(with([](Ballast& b) { b.mass_kg = 3500.0; }), ParamError::kBallastOutOfRange);
    EXPECT_EQ(with([](Ballast& b) { b.position = -0.1; }), ParamError::kBallastOutOfRange);
    EXPECT_EQ(with([](Ballast& b) { b.front_ahead_of_rear_axle_m = -1.0; }),
              ParamError::kBallastOutOfRange);
    // Far enough forward to take the centre of gravity past the front axle.
    EXPECT_EQ(with([](Ballast& b) { b.front_ahead_of_rear_axle_m = 9.0; }),
              ParamError::kBallastOutOfRange);
    EXPECT_EQ(with([](Ballast& b) { b.position = std::numeric_limits<double>::quiet_NaN(); }),
              ParamError::kNotFinite);
}

// A heavy ballast whose ends both give a positive inertia, while the rest
// of the tractor's own inertia is negative: the inertia is lowest with the
// weights at the rest's centre of gravity, between the ends, and negative
// there. Refused, though both ends pass.
TEST(Ballast, RejectsAnInertiaThatTurnsNegativeBetweenTheEnds) {
    Params params = reference_params();
    params.mass_kg = 1000.0;
    params.wheelbase_m = 3.0;
    params.ballast = {.mass_kg = 500.0,
                      .rear_ahead_of_rear_axle_m = -0.5,
                      .front_ahead_of_rear_axle_m = 3.5,
                      .position = 0.0};
    // The rest of the tractor at 1.5 m: with the weights at -0.5 m the
    // centre of gravity is at 0.5 m, and the weights 2 m from the rest's
    // centre of gravity add μ 2² = 250 · 4 = 1000 kg·m² to its own inertia.
    params.cg_ahead_of_rear_axle_m = 0.5;
    constexpr double kOwnInertia_kg_m2 = -100.0;
    params.pitch_inertia_kg_m2 = kOwnInertia_kg_m2 + 1000.0;
    params.yaw_inertia_kg_m2 = params.pitch_inertia_kg_m2;
    ASSERT_GT(with_ballast_at(params, 1.0).pitch_inertia_kg_m2, 0.0);
    ASSERT_LT(with_ballast_at(params, 0.5).pitch_inertia_kg_m2, 0.0);
    EXPECT_EQ(validate(params), ParamError::kBallastOutOfRange);
    params.pitch_inertia_kg_m2 = params.yaw_inertia_kg_m2 = 1100.0;
    EXPECT_EQ(validate(params), std::nullopt);
    // Either inertia alone is enough to refuse it.
    params.yaw_inertia_kg_m2 = 900.0;
    EXPECT_EQ(validate(params), ParamError::kBallastOutOfRange);
    params.yaw_inertia_kg_m2 = 1100.0;
    params.pitch_inertia_kg_m2 = 900.0;
    EXPECT_EQ(validate(params), ParamError::kBallastOutOfRange);
}

// How far the nose may come up before the wheelie bar's tip touches the
// ground: there the tip, swung down behind the rear axle, reaches the
// ground (a right angle's geometry, -b sin θ + t cos θ = -h), within the
// most a bar may allow; a longer bar touches sooner.
TEST(Chassis, TheWheelieBarTouchesDownAtItsPitch) {
    const Params params = reference_params();
    const double touch_rad = wheelie_bar_contact_pitch_rad(params);
    EXPECT_GT(touch_rad, 0.0);
    EXPECT_LT(touch_rad, kMaxWheelieBarContactPitch_rad);
    const double b = params.wheelie_bar.behind_rear_axle_m;
    const double t = params.wheelie_bar.tip_height_m - measured_axle_height_m(params);
    const double h = rest_axle_height_m(params);
    EXPECT_NEAR(-b * std::sin(touch_rad) + t * std::cos(touch_rad), -h, 1e-9);
    Params longer = params;
    longer.wheelie_bar.behind_rear_axle_m += 0.5;
    EXPECT_LT(wheelie_bar_contact_pitch_rad(longer), touch_rad);
}

}  // namespace
// A tank moved to the front in place of as much of the tractor's own
// weight: the same mass, the centre of gravity forward by m d / M, more on
// the front tires at rest, the inertias up (a point mass further out); no
// mass moved, the tractor as it is.
TEST(Chassis, AMassMovedForwardShiftsTheBalance) {
    const Params p = reference_params();
    constexpr double kTank_kg = 60.0;
    constexpr double kAt_m = 2.0;
    const Params moved = with_mass_moved(p, kTank_kg, kAt_m);
    EXPECT_EQ(moved.mass_kg, p.mass_kg);
    EXPECT_NEAR(moved.cg_ahead_of_rear_axle_m - p.cg_ahead_of_rear_axle_m,
                kTank_kg * (kAt_m - p.cg_ahead_of_rear_axle_m) / p.mass_kg, 1e-12);
    EXPECT_GT(moved.pitch_inertia_kg_m2, p.pitch_inertia_kg_m2);
    EXPECT_GT(axle_loads_at_rest(moved).front_n, axle_loads_at_rest(p).front_n);
    const Params none = with_mass_moved(p, 0.0, kAt_m);
    EXPECT_EQ(none.cg_ahead_of_rear_axle_m, p.cg_ahead_of_rear_axle_m);
    EXPECT_EQ(none.pitch_inertia_kg_m2, p.pitch_inertia_kg_m2);
}

// A tank in place of as much of the free weights: the whole mass the same,
// the free weights that much less, the centre of gravity as with the
// weights moved there; past the free weights, the rest from the tractor's
// own mass.
TEST(Chassis, ATankTakesThePlaceOfFreeWeights) {
    Params p = reference_params();
    p.ballast = {.mass_kg = 100.0,
                 .rear_ahead_of_rear_axle_m = -0.5,
                 .front_ahead_of_rear_axle_m = 2.5,
                 .position = 0.5};
    constexpr double kTank_kg = 60.0;
    constexpr double kAt_m = 2.2;
    const Params tank = with_tank(p, kTank_kg, kAt_m);
    EXPECT_EQ(tank.mass_kg, p.mass_kg);
    EXPECT_DOUBLE_EQ(tank.ballast.mass_kg, p.ballast.mass_kg - kTank_kg);
    const double weights_at_m = -0.5 + (0.5 * 3.0);
    EXPECT_NEAR(tank.cg_ahead_of_rear_axle_m - p.cg_ahead_of_rear_axle_m,
                kTank_kg * (kAt_m - weights_at_m) / p.mass_kg, 1e-12);
    const Params bigger = with_tank(p, 150.0, kAt_m);
    EXPECT_DOUBLE_EQ(bigger.ballast.mass_kg, 0.0);
    EXPECT_GT(bigger.cg_ahead_of_rear_axle_m, tank.cg_ahead_of_rear_axle_m);
}

// A fixed front weight at the tank's place: the tank takes its place
// first, so nothing moves and the free weights stay; a tank heavier than
// it takes the rest from the free weights.
TEST(Chassis, ATankTakesThePlaceOfTheFrontWeightFirst) {
    Params p = reference_params();
    p.ballast = {.mass_kg = 100.0,
                 .rear_ahead_of_rear_axle_m = -0.5,
                 .front_ahead_of_rear_axle_m = 2.5,
                 .position = 0.5};
    constexpr double kAt_m = 2.2;
    p.coolant_tank_ahead_of_rear_axle_m = kAt_m;
    p.front_weight_kg = 60.0;
    const Params tank = with_tank(p, 60.0, kAt_m);
    EXPECT_EQ(tank.mass_kg, p.mass_kg);
    EXPECT_EQ(tank.front_weight_kg, 0.0);
    EXPECT_EQ(tank.ballast.mass_kg, p.ballast.mass_kg);
    EXPECT_EQ(tank.cg_ahead_of_rear_axle_m, p.cg_ahead_of_rear_axle_m);
    EXPECT_EQ(tank.pitch_inertia_kg_m2, p.pitch_inertia_kg_m2);
    EXPECT_EQ(tank.yaw_inertia_kg_m2, p.yaw_inertia_kg_m2);
    const Params bigger = with_tank(p, 80.0, kAt_m);
    EXPECT_EQ(bigger.front_weight_kg, 0.0);
    EXPECT_DOUBLE_EQ(bigger.ballast.mass_kg, p.ballast.mass_kg - 20.0);
    // Only the 20 kg past the front weight move: from the free weights
    // (halfway, 1.0 m) to the tank.
    const double weights_at_m = -0.5 + (0.5 * 3.0);
    EXPECT_NEAR(bigger.cg_ahead_of_rear_axle_m - p.cg_ahead_of_rear_axle_m,
                20.0 * (kAt_m - weights_at_m) / p.mass_kg, 1e-12);
}

// Rolling drag at the front tires turns the nose down on the flat, and up
// once they stand above the rear axle, as on a steep pile; backwards the
// other way round.
TEST(ChassisOnAHeap, TheFrontTiresDragTurnsRoundAboveTheRearAxle) {
    const Params params = reference_params();
    const auto drag_turns = [&](double front_height_m, double velocity_m_s) {
        const auto pitch_rate = [&](double front_rolling_resistance) {
            State state;
            state.velocity_m_s = velocity_m_s;
            state.pitch_rad = std::asin(front_height_m / params.wheelbase_m);
            advance_pitch(state, params, 0.0, {}, front_rolling_resistance, kDt_s,
                          {.rear = {}, .front = {.height_m = front_height_m}});
            return state.pitch_rate_rad_s;
        };
        return pitch_rate(0.2) - pitch_rate(0.0);
    };
    const double above_m = params.rear_axle_height_m + 0.3;
    EXPECT_LT(drag_turns(0.0, 1.0), 0.0);
    EXPECT_GT(drag_turns(above_m, 1.0), 0.0);
    EXPECT_GT(drag_turns(0.0, -1.0), 0.0);
    EXPECT_LT(drag_turns(above_m, -1.0), 0.0);
}

}  // namespace tp::chassis
