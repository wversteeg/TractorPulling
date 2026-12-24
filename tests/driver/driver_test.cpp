#include "tp/core/driver/driver.hpp"

#include <gtest/gtest.h>

#include <cmath>

#include "../vehicle/reference_vehicle.hpp"

namespace tp::driver {
namespace {

constexpr Plan kPlan{.gear = 6, .select_gear_s = 0.5, .launch_s = 3.0, .clutch_slip_in_s = 2.0};

TEST(DriverPlan, RejectsNonsense) {
    EXPECT_EQ(validate(kPlan, 8), std::nullopt);
    Plan p = kPlan;
    p.gear = 0;
    EXPECT_EQ(validate(p, 8), ParamError::kGearOutOfRange);
    p.gear = 9;
    EXPECT_EQ(validate(p, 8), ParamError::kGearOutOfRange);
    p = kPlan;
    p.launch_s = 0.2;
    EXPECT_EQ(validate(p, 8), ParamError::kTimesOutOfOrder);
    p.launch_s = std::nan("");
    EXPECT_EQ(validate(p, 8), ParamError::kNotFinite);
    for (const double share : {-0.1, 1.0, std::nan("")}) {
        p = kPlan;
        p.downshift_share = share;
        EXPECT_EQ(validate(p, 8), ParamError::kDownshiftShareOutOfRange) << share;
        p = kPlan;
        p.launch_hold_share = share;
        EXPECT_EQ(validate(p, 8), ParamError::kLaunchHoldOutOfRange) << share;
    }
    p = kPlan;
    p.launch_hold_max_s = -1.0;
    EXPECT_EQ(validate(p, 8), ParamError::kLaunchHoldOutOfRange);
}

// The input at `t_s` with the tractor as it stands still in 6th, the engine
// at its rated speed: what a time-only plan sees.
vehicle::Input input(const Plan& plan, double t_s) {
    const vehicle::Params params = vehicle::testing::reference_params();
    vehicle::State tractor;
    tractor.engine.running = true;
    tractor.engine.omega_rad_s = params.engine.rated_omega_rad_s;
    tractor.driveline.gear = plan.gear;
    State state;
    return input(plan, state, t_s, tractor, params);
}

// Neutral at first, then the gear with the clutch pressed at full throttle,
// then the clutch coming up linearly until it is fully engaged.
TEST(Driver, SelectsTheGearRevsUpAndLetsTheClutchIn) {
    const vehicle::Input idle = input(kPlan, 0.2);
    EXPECT_EQ(idle.gear, driveline::kNeutral);
    EXPECT_EQ(idle.throttle, 0.0);
    EXPECT_EQ(idle.clutch_pedal, 1.0);

    const vehicle::Input revving = input(kPlan, 2.0);
    EXPECT_EQ(revving.gear, 6);
    EXPECT_EQ(revving.throttle, 1.0);
    EXPECT_EQ(revving.clutch_pedal, 1.0);

    EXPECT_DOUBLE_EQ(input(kPlan, 4.0).clutch_pedal, 0.5);
    EXPECT_EQ(input(kPlan, 5.0).clutch_pedal, 0.0);
    EXPECT_EQ(input(kPlan, 60.0).clutch_pedal, 0.0);
    EXPECT_EQ(input(kPlan, 60.0).throttle, 1.0);
}

TEST(Driver, ZeroSlipInDumpsTheClutch) {
    Plan dump = kPlan;
    dump.clutch_slip_in_s = 0.0;
    EXPECT_EQ(input(dump, 2.999).clutch_pedal, 1.0);
    EXPECT_EQ(input(dump, 3.0).clutch_pedal, 0.0);
}

// With the clutch fully in, the driver waits for the engine to come back
// from the launch; when the sled then pulls it below the share, they shift
// one gear down, once, and stay in it.
TEST(Driver, ShiftsDownOnceAsTheSledPullsTheEngineDown) {
    const vehicle::Params params = vehicle::testing::reference_params();
    Plan plan = kPlan;
    plan.downshift_share = 0.9;
    const double rated_rad_s = params.engine.rated_omega_rad_s;
    vehicle::State tractor;
    tractor.engine.running = true;
    tractor.driveline.gear = 6;
    driveline::start_pull(tractor.driveline);
    State state;
    const auto gear_at = [&](double t_s, double share_of_rated) {
        tractor.engine.omega_rad_s = share_of_rated * rated_rad_s;
        return input(plan, state, t_s, tractor, params).gear;
    };
    EXPECT_EQ(gear_at(4.0, 0.6), 6) << "the clutch is still coming in";
    EXPECT_EQ(gear_at(6.0, 0.6), 6) << "the launch's dip";
    EXPECT_FALSE(state.watching);
    EXPECT_EQ(gear_at(8.0, 1.0), 6);
    EXPECT_TRUE(state.watching);
    EXPECT_EQ(gear_at(20.0, 0.91), 6);
    EXPECT_EQ(gear_at(24.0, 0.89), 6) << "a wobble at the shift point is not the sled's";
    EXPECT_EQ(gear_at(25.0, 0.87), 5) << "lugging";
    tractor.driveline.gear = 5;
    tractor.driveline.load_shift_gears = 1;
    EXPECT_EQ(gear_at(26.0, 0.8), 5) << "once";
    EXPECT_EQ(gear_at(27.0, 1.0), 5) << "and no shift back up";

    // A driver who never shifts, or a gearbox that cannot, stays in 6th.
    const Plan never = kPlan;
    State fresh{.watching = true};
    tractor.driveline = {.gear = 6};
    tractor.engine.omega_rad_s = 0.5 * rated_rad_s;
    EXPECT_EQ(input(never, fresh, 25.0, tractor, params).gear, 6);
    vehicle::Params plain = params;
    plain.driveline.load_downshift_gears = 0;
    EXPECT_EQ(input(plan, fresh, 25.0, tractor, plain).gear, 6);
    tractor.engine.running = false;
    EXPECT_EQ(input(plan, fresh, 25.0, tractor, params).gear, 6) << "stalled";
}

// A driver who holds the launch lets the clutch come up at the plan's rate
// while the engine keeps its speed, eases it back at that rate while the
// engine is below the share, and gives up holding after the longest hold.
TEST(Driver, HoldsTheLaunchWhileTheEngineIsLow) {
    const vehicle::Params params = vehicle::testing::reference_params();
    Plan plan = kPlan;
    plan.launch_hold_share = 0.8;
    plan.launch_hold_max_s = 1.0;
    const double rated_rad_s = params.engine.rated_omega_rad_s;
    vehicle::State tractor;
    tractor.engine.running = true;
    tractor.driveline.gear = 6;
    State state;
    const auto pedal_at = [&](double t_s, double share_of_rated) {
        tractor.engine.omega_rad_s = share_of_rated * rated_rad_s;
        return input(plan, state, t_s, tractor, params).clutch_pedal;
    };
    EXPECT_EQ(pedal_at(3.0, 1.0), 1.0) << "the launch";
    EXPECT_DOUBLE_EQ(pedal_at(3.5, 1.0), 0.75) << "half a second of two";
    EXPECT_DOUBLE_EQ(pedal_at(4.0, 0.7), 1.0) << "eased back: the engine is low";
    EXPECT_DOUBLE_EQ(pedal_at(4.5, 1.0), 0.75) << "on again";
    EXPECT_DOUBLE_EQ(pedal_at(5.0, 0.7), 1.0) << "eased back, a second in all";
    EXPECT_DOUBLE_EQ(pedal_at(5.5, 0.7), 0.75) << "held its longest: on regardless";
    EXPECT_DOUBLE_EQ(pedal_at(6.5, 0.7), 0.25);
    EXPECT_EQ(pedal_at(7.0, 0.7), 0.0);
    EXPECT_EQ(pedal_at(9.0, 1.0), 0.0);

    // Fully in, the launch is over: revs dropping later, with hold time
    // left, are the sled's, and the clutch stays in.
    State quick;
    Plan short_hold = plan;
    short_hold.launch_hold_max_s = 5.0;
    tractor.engine.omega_rad_s = rated_rad_s;
    EXPECT_EQ(input(short_hold, quick, 5.0, tractor, params).clutch_pedal, 0.0);
    EXPECT_TRUE(quick.launched);
    tractor.engine.omega_rad_s = 0.7 * rated_rad_s;
    EXPECT_EQ(input(short_hold, quick, 20.0, tractor, params).clutch_pedal, 0.0);
    EXPECT_EQ(input(short_hold, quick, 21.0, tractor, params).clutch_pedal, 0.0);

    // The first input after the launch counts from the launch, wherever the
    // steps fall.
    State late;
    tractor.engine.omega_rad_s = rated_rad_s;
    EXPECT_DOUBLE_EQ(input(plan, late, 3.001, tractor, params).clutch_pedal, 1.0 - 0.001 / 2.0);

    // Without a hold share the clutch comes in on time, the engine low or not.
    State timed;
    tractor.engine.omega_rad_s = 0.5 * rated_rad_s;
    EXPECT_DOUBLE_EQ(input(kPlan, timed, 4.0, tractor, params).clutch_pedal, 0.5);
}

// A feathered launch: the clutch comes up the slower the nearer the revs
// are to the hold, and eases back the same way below it, with no jump at
// the hold.
TEST(Driver, FeathersTheHeldLaunch) {
    const vehicle::Params params = vehicle::testing::reference_params();
    Plan plan = kPlan;
    plan.launch_hold_share = 0.8;
    plan.launch_hold_max_s = 5.0;
    plan.launch_feather_share = 0.1;
    const double rated_rad_s = params.engine.rated_omega_rad_s;
    vehicle::State tractor;
    tractor.engine.running = true;
    tractor.driveline.gear = plan.gear;
    State state;
    const auto pedal_at = [&](double t_s, double share_of_rated) {
        tractor.engine.omega_rad_s = share_of_rated * rated_rad_s;
        // Steady there since the last input: neither rising nor falling.
        state.last_engine_omega_rad_s = tractor.engine.omega_rad_s;
        return input(plan, state, t_s, tractor, params).clutch_pedal;
    };
    EXPECT_EQ(pedal_at(3.0, 1.0), 1.0) << "the launch";
    EXPECT_NEAR(pedal_at(3.5, 1.0), 0.75, 1e-12) << "well above the band: the full rate";
    EXPECT_NEAR(pedal_at(4.0, 0.85), 0.625, 1e-12) << "half way up the band: half the rate";
    EXPECT_NEAR(pedal_at(4.5, 0.8), 0.625, 1e-12) << "at the hold: still";
    EXPECT_NEAR(pedal_at(5.0, 0.75), 0.75, 1e-12) << "below: eased back at half the rate";
    plan.launch_feather_share = 1.0;
    EXPECT_EQ(validate(plan, 8), ParamError::kLaunchHoldOutOfRange);
}

// The feathering driver hears where the revs are going: falling fast above
// the hold the clutch already eases back, and rising fast below it the
// clutch already comes up.
TEST(Driver, FeathersByWhereTheRevsAreGoing) {
    const vehicle::Params params = vehicle::testing::reference_params();
    Plan plan = kPlan;
    plan.launch_hold_share = 0.8;
    plan.launch_hold_max_s = 5.0;
    plan.launch_feather_share = 0.1;
    const double rated_rad_s = params.engine.rated_omega_rad_s;
    constexpr double kStep_s = 0.001;
    vehicle::State tractor;
    tractor.engine.running = true;
    tractor.driveline.gear = plan.gear;
    // The clutch's move over a step, half in, at `share` of the rated speed
    // and changing by `share_per_s` of it each second.
    const auto move = [&](double share, double share_per_s) {
        State state;
        state.clutch_in = 0.5;
        state.last_t_s = 4.0;
        state.last_engine_omega_rad_s = (share - (share_per_s * kStep_s)) * rated_rad_s;
        tractor.engine.omega_rad_s = share * rated_rad_s;
        return 0.5 - input(plan, state, 4.0 + kStep_s, tractor, params).clutch_pedal;
    };
    const double full = kStep_s / plan.clutch_slip_in_s;
    EXPECT_NEAR(move(0.85, 0.0), 0.5 * full, 1e-9) << "steady above the hold: up";
    EXPECT_NEAR(move(0.85, -0.5), -0.5 * full, 1e-9) << "falling there: back already";
    EXPECT_NEAR(move(0.75, 0.5), 0.5 * full, 1e-9) << "rising below it: up already";
}

// Wheels flaring past the spin ease point in a feathered launch: the clutch
// eases back, at up to kSpinClutchRate times the slip-in rate at full spin,
// whatever the revs, and the throttle stays full while the clutch works.
// Once the clutch is in, the fuel is trimmed instead.
TEST(Driver, CatchesFlaringWheelsWithTheClutch) {
    const vehicle::Params params = vehicle::testing::reference_params();
    Plan plan = kPlan;
    plan.launch_hold_share = 0.8;
    plan.launch_hold_max_s = 5.0;
    plan.launch_feather_share = 0.1;
    plan.spin_ease_slip = 0.6;
    const double radius_m = params.rear_tire.size.radius_m;
    vehicle::State tractor;
    tractor.engine.running = true;
    tractor.engine.omega_rad_s = params.engine.rated_omega_rad_s;
    tractor.driveline.gear = plan.gear;
    State state;
    EXPECT_EQ(input(plan, state, 3.0, tractor, params).clutch_pedal, 1.0) << "the launch";
    EXPECT_NEAR(input(plan, state, 4.0, tractor, params).clutch_pedal, 0.5, 1e-12)
        << "gripping, revs up: the full rate";
    tractor.driveline.output_omega_rad_s = 10.0 / radius_m;
    tractor.chassis.velocity_m_s = 0.0;
    const vehicle::Input flaring = input(plan, state, 4.1, tractor, params);
    EXPECT_NEAR(flaring.clutch_pedal, 0.5 + (kSpinClutchRate * 0.1 / plan.clutch_slip_in_s), 1e-12)
        << "full spin: back at the spin rate, the revs high as they are";
    EXPECT_EQ(flaring.throttle, plan.throttle) << "the clutch catches them, not the fuel";
    State in;
    in.launched = true;
    in.last_t_s = 9.0;
    EXPECT_LT(input(plan, in, 9.001, tractor, params).throttle, plan.throttle)
        << "clutch in: the fuel is trimmed";
}

// A feathered launch that settles at the hold still runs out of hold time:
// then the clutch comes in at the plan's rate whatever the revs.
TEST(Driver, AFeatheredLaunchAtTheHoldTimesOut) {
    const vehicle::Params params = vehicle::testing::reference_params();
    Plan plan = kPlan;
    plan.launch_hold_share = 0.8;
    plan.launch_hold_max_s = 1.0;
    plan.launch_feather_share = 0.1;
    vehicle::State tractor;
    tractor.engine.running = true;
    tractor.driveline.gear = plan.gear;
    tractor.engine.omega_rad_s = 0.8 * params.engine.rated_omega_rad_s;
    State state;
    double pedal = 1.0;
    for (int ms = 3000; ms <= 6000; ++ms) {
        pedal = input(plan, state, ms / 1000.0, tractor, params).clutch_pedal;
    }
    EXPECT_EQ(pedal, 0.0) << "held a second at most, then in over two";
    EXPECT_TRUE(state.launched);
}

// A driver who plays the throttle against wheelspin trims the fuel once the
// rear tires slip more than the plan's ease point, to the plan's spin fuel
// (kSpinFuel unless set) at full spin, at whatever speed the engine runs: never shut off, so the
// engine keeps its revs and its boost. Below the ease point the throttle
// stays as set.
TEST(Driver, EasesTheThrottleAgainstWheelspin) {
    const vehicle::Params params = vehicle::testing::reference_params();
    Plan plan = kPlan;
    plan.spin_ease_slip = 0.6;
    const double radius_m = params.rear_tire.size.radius_m;
    vehicle::State tractor;
    tractor.engine.running = true;
    const auto fuel_at = [&](double wheel_m_s, double ground_m_s, double engine_share) {
        tractor.driveline.output_omega_rad_s = wheel_m_s / radius_m;
        tractor.chassis.velocity_m_s = ground_m_s;
        tractor.engine.omega_rad_s = engine_share * params.engine.rated_omega_rad_s;
        State state;
        const double throttle = input(plan, state, 5.0, tractor, params).throttle;
        return engine::predict(tractor.engine, params.engine, throttle, 0.001).output.fuel;
    };
    EXPECT_EQ(fuel_at(10.0, 8.0, 0.9), 1.0) << "a fifth slip: as set";
    for (const double engine_share : {0.7, 0.9, 1.0}) {
        EXPECT_NEAR(fuel_at(10.0, 0.0, engine_share), kSpinFuel, 1e-9) << "full spin";
        EXPECT_NEAR(fuel_at(10.0, 2.0, engine_share), 1.0 - (1.0 - kSpinFuel) * 0.5, 1e-9)
            << "half way from the ease point to full spin";
    }
    plan.spin_fuel = 0.0;
    EXPECT_NEAR(fuel_at(10.0, 0.0, 0.9), 0.0, 1e-9) << "a farm tire's driver backs right off";
    plan.spin_fuel = 1.1;
    EXPECT_EQ(validate(plan, 8), ParamError::kSpinEaseOutOfRange);
    plan.spin_fuel = kSpinFuel;
    plan.spin_ease_slip = 1.0;
    EXPECT_EQ(validate(plan, 8), ParamError::kSpinEaseOutOfRange);
}

// The driver pulls at the plan's hand throttle: full, or eased.
TEST(Driver, PullsAtThePlansThrottle) {
    Plan plan = kPlan;
    EXPECT_EQ(input(plan, 5.0).throttle, 1.0);
    plan.throttle = 0.85;
    EXPECT_EQ(input(plan, 5.0).throttle, 0.85);
    plan.throttle = 0.0;
    EXPECT_EQ(validate(plan, 8), ParamError::kThrottleOutOfRange);
    plan.throttle = 1.5;
    EXPECT_EQ(validate(plan, 8), ParamError::kThrottleOutOfRange);
}

}  // namespace
}  // namespace tp::driver
