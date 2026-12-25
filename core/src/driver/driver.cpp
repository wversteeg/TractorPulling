#include "tp/core/driver/driver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace tp::driver {

std::optional<ParamError> validate(const Plan& plan, int gear_count) noexcept {
    const std::array times = {plan.select_gear_s, plan.launch_s, plan.clutch_slip_in_s,
                              plan.start_y_m};
    if (!std::ranges::all_of(times, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (plan.gear < 1 || plan.gear > gear_count) {
        return ParamError::kGearOutOfRange;
    }
    if (plan.select_gear_s < 0.0 || plan.launch_s < plan.select_gear_s ||
        plan.clutch_slip_in_s < 0.0) {
        return ParamError::kTimesOutOfOrder;
    }
    if (!std::isfinite(plan.throttle) || plan.throttle <= 0.0 || plan.throttle > 1.0) {
        return ParamError::kThrottleOutOfRange;
    }
    if (!std::isfinite(plan.spin_ease_slip) || plan.spin_ease_slip < 0.0 ||
        plan.spin_ease_slip >= 1.0 || !std::isfinite(plan.spin_fuel) || plan.spin_fuel < 0.0 ||
        plan.spin_fuel > 1.0) {
        return ParamError::kSpinEaseOutOfRange;
    }
    if (!std::isfinite(plan.downshift_share) || plan.downshift_share < 0.0 ||
        plan.downshift_share >= 1.0) {
        return ParamError::kDownshiftShareOutOfRange;
    }
    if (!std::isfinite(plan.launch_hold_share) || plan.launch_hold_share < 0.0 ||
        plan.launch_hold_share >= 1.0 || !std::isfinite(plan.launch_hold_max_s) ||
        plan.launch_hold_max_s < 0.0 || !std::isfinite(plan.launch_feather_share) ||
        plan.launch_feather_share < 0.0 || plan.launch_feather_share >= 1.0) {
        return ParamError::kLaunchHoldOutOfRange;
    }
    return std::nullopt;
}

namespace {

// How far past the plan's ease point the rear tires slip, 0 (at or below
// it, or no ease) to 1 (full spin).
double spin_past(const Plan& plan, const vehicle::State& tractor,
                 const vehicle::Params& params) noexcept {
    if (plan.spin_ease_slip <= 0.0) {
        return 0.0;
    }
    const double wheel_m_s = tractor.driveline.output_omega_rad_s * params.rear_tire.size.radius_m;
    const double slip =
        std::abs(tire::slip_ratio(params.rear_tire, wheel_m_s, tractor.chassis.velocity_m_s));
    return std::max(slip - plan.spin_ease_slip, 0.0) / (1.0 - plan.spin_ease_slip);
}

// The clutch up linearly over the slip-in time from the launch.
double timed_clutch_pedal(const Plan& plan, double t_s) noexcept {
    const double slipping_s = t_s - plan.launch_s;
    return plan.clutch_slip_in_s > 0.0
               ? std::clamp(1.0 - slipping_s / plan.clutch_slip_in_s, 0.0, 1.0)
               : 0.0;
}

// As timed, but the clutch stays where it is while the engine is below the
// hold share, until the hold has lasted its longest.
double held_clutch_pedal(const Plan& plan, State& state, double t_s, const vehicle::State& tractor,
                         const vehicle::Params& params) noexcept {
    // The time since the last input, counted from the launch at the first.
    const double dt_s = std::max(t_s - std::max(state.last_t_s, plan.launch_s), 0.0);
    state.last_t_s = t_s;
    const double omega_rad_s = tractor.engine.omega_rad_s;
    const double last_rad_s = std::exchange(state.last_engine_omega_rad_s, omega_rad_s);
    if (state.launched) {
        return 0.0;
    }
    const double hold_rad_s = plan.launch_hold_share * params.engine.rated_omega_rad_s;
    if (plan.launch_feather_share > 0.0 && state.held_s < plan.launch_hold_max_s) {
        // Up or back at a share of the full rate, by how far the revs will
        // be from the hold: smooth about it.
        const double trend_rad_s2 =
            dt_s > 0.0 && last_rad_s > 0.0 ? (omega_rad_s - last_rad_s) / dt_s : 0.0;
        const double heading_for_rad_s = omega_rad_s + (kRevsAhead_s * trend_rad_s2);
        const double band_rad_s = plan.launch_feather_share * params.engine.rated_omega_rad_s;
        double rate = std::clamp((heading_for_rad_s - hold_rad_s) / band_rad_s, -1.0, 1.0);
        // Wheels flaring past the ease point: the clutch eases back, faster
        // the further, so they catch again with the engine kept up.
        const double past = spin_past(plan, tractor, params);
        if (past > 0.0) {
            rate = std::min(rate, -kSpinClutchRate * past);
        }
        // Every moment of the feathered launch counts towards its longest:
        // a clutch creeping up near the hold still comes fully in in time.
        state.held_s += dt_s;
        state.clutch_in =
            std::clamp(state.clutch_in + (rate * dt_s / plan.clutch_slip_in_s), 0.0, 1.0);
        state.launched = state.clutch_in >= 1.0;
        return 1.0 - state.clutch_in;
    }
    const bool low = omega_rad_s < hold_rad_s;
    if (low && state.held_s < plan.launch_hold_max_s) {
        // Eased back, as fast as it came up, until the revs come back.
        state.held_s += dt_s;
        state.clutch_in = std::max(state.clutch_in - dt_s / plan.clutch_slip_in_s, 0.0);
    } else {
        state.clutch_in = std::min(state.clutch_in + dt_s / plan.clutch_slip_in_s, 1.0);
    }
    state.launched = state.clutch_in >= 1.0;
    return 1.0 - state.clutch_in;
}

// The hand throttle eased against wheelspin (Plan::spin_ease_slip): the
// fuel trimmed in proportion to the slip past the ease point, to the plan's
// spin fuel at full spin, at the engine's speed now. Setting the governor below the
// engine's speed would shut the fuel off: the wheels stop and the turbo
// empties. While a feathered launch still works the clutch, the clutch
// catches the wheels instead (held_clutch_pedal) and the throttle stays.
double eased_throttle(const Plan& plan, const State& state, const vehicle::State& tractor,
                      const vehicle::Params& params) noexcept {
    const bool feathering = plan.launch_hold_share > 0.0 && plan.launch_feather_share > 0.0 &&
                            !state.launched && state.held_s < plan.launch_hold_max_s;
    const double past = feathering ? 0.0 : spin_past(plan, tractor, params);
    if (past <= 0.0) {
        return plan.throttle;
    }
    const double fuel = 1.0 - (1.0 - plan.spin_fuel) * past;
    return std::min(plan.throttle,
                    engine::throttle_for_fuel(params.engine, tractor.engine.omega_rad_s, fuel));
}

}  // namespace

vehicle::Input input(const Plan& plan, State& state, double t_s, const vehicle::State& tractor,
                     const vehicle::Params& params) noexcept {
    if (t_s < plan.select_gear_s) {
        return {.throttle = 0.0, .clutch_pedal = 1.0, .gear = driveline::kNeutral};
    }
    vehicle::Input in{.throttle = plan.throttle, .clutch_pedal = 1.0, .gear = plan.gear};
    if (t_s >= plan.launch_s) {
        in.clutch_pedal = plan.launch_hold_share > 0.0 && plan.clutch_slip_in_s > 0.0
                              ? held_clutch_pedal(plan, state, t_s, tractor, params)
                              : timed_clutch_pedal(plan, t_s);
    }
    in.throttle = eased_throttle(plan, state, tractor, params);
    // A gear down once, as the sled pulls the engine down: after it, the
    // gear that went in stays (under way the gearbox goes no lower). A
    // scripted driver takes one gear of a two-gear step, never the second.
    if (in.clutch_pedal == 0.0 && plan.downshift_share > 0.0) {
        in.gear = under_load_gear(plan.downshift_share, state.watching, in.gear, tractor, params);
    }
    return in;
}

int under_load_gear(double downshift_share, bool& watching, int gear, const vehicle::State& tractor,
                    const vehicle::Params& params) noexcept {
    const driveline::State& gearbox = tractor.driveline;
    const double share = tractor.engine.omega_rad_s / params.engine.rated_omega_rad_s;
    watching = watching || share >= downshift_share;
    const bool pulled_down = share < downshift_share - kPulledDown_share;
    if (gearbox.load_shift_gears > 0) {
        return gearbox.gear;
    }
    if (watching && pulled_down && tractor.engine.running &&
        driveline::shifts_under_load(gearbox, params.driveline, gearbox.gear - 1)) {
        return gearbox.gear - 1;
    }
    return gear;
}

}  // namespace tp::driver
