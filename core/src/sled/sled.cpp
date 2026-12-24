#include "tp/core/sled/sled.hpp"

#include "tp/core/math/trig.hpp"
#include "tp/core/units/constants.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace tp::sled {

namespace {

// A steel pan on a pulling track; anything above is a data error.
constexpr double kMaxPanFrictionCoefficient = 2.0;

bool within(double value, double low, double high) noexcept {
    return value >= low && value <= high;
}

bool knives_valid(const Knives& knives) noexcept {
    return knives.count >= 0 && knives.count <= kMaxKnives &&
           within(knives.depth_m, 0.0, kMaxKnifeDepth_m) && knives.width_m >= 0.0 &&
           (knives.count == 0 || knives.width_m > 0.0);
}

// Every part of a step adds resistance or none, at least one adds some, and
// knives added need a width to cut with.
bool makes_heavier(const Adjustment& step, const Knives& knives) noexcept {
    const bool none_lighter = step.box_mass_kg >= 0.0 && step.knives >= 0 &&
                              step.knife_depth_m >= 0.0 && step.pushdown_earlier_m >= 0.0;
    const bool some_heavier = step.box_mass_kg > 0.0 || step.knives > 0 ||
                              step.knife_depth_m > 0.0 || step.pushdown_earlier_m > 0.0;
    return none_lighter && some_heavier && (step.knives == 0 || knives.width_m > 0.0);
}

// The box's travel must be one of the gearbox's settings (a sled without
// one takes any): first_m + k step_m for a gear k, to rounding.
std::optional<ParamError> gearbox_error(const BoxGearbox& gearbox, double travel_m) noexcept {
    if (gearbox.gears == 0) {
        return std::nullopt;
    }
    if (!std::isfinite(gearbox.first_m) || !std::isfinite(gearbox.step_m) ||
        gearbox.first_m <= 0.0 || gearbox.step_m <= 0.0 || gearbox.gears < 0 ||
        gearbox.gears > kMaxBoxGears) {
        return ParamError::kBoxGearboxInvalid;
    }
    constexpr double kGearTolerance_m = 1e-9;
    for (int gear = 0; gear < gearbox.gears; ++gear) {
        if (std::abs(travel_m - (gearbox.first_m + gear * gearbox.step_m)) <= kGearTolerance_m) {
            return std::nullopt;
        }
    }
    return ParamError::kBoxTravelNotAGear;
}

// The masses and where the parts sit along the sled.
std::optional<ParamError> layout_error(const Params& params) noexcept {
    if (params.frame_mass_kg <= 0.0) {
        return ParamError::kFrameMassNotPositive;
    }
    if (params.frame_yaw_inertia_kg_m2 <= 0.0) {
        return ParamError::kYawInertiaNotPositive;
    }
    if (params.box_mass_kg < 0.0) {
        return ParamError::kBoxMassNegative;
    }
    if (params.box_mass_kg > params.box_max_mass_kg) {
        return ParamError::kBoxOverMax;
    }
    const double pan_m = params.pan_ahead_of_wheels_m;
    if (pan_m <= 0.0) {
        return ParamError::kPanNotAheadOfWheels;
    }
    // The pan reaches back no further than the wheels; the cylinders press
    // on it behind the pivot.
    const double pan_back_m = pan_m - params.pan_length_m / 2.0;
    if (!within(params.pan_mass_kg, 0.0, params.frame_mass_kg) || params.pan_length_m <= 0.0 ||
        pan_back_m <= 0.0 || params.pivot_height_m < 0.0) {
        return ParamError::kPanInvalid;
    }
    if (params.cylinders_ahead_of_wheels_m < pan_back_m ||
        params.cylinders_ahead_of_wheels_m >= pan_m) {
        return ParamError::kCylindersInvalid;
    }
    if (!within(params.frame_cg_ahead_of_wheels_m, 0.0, pan_m)) {
        return ParamError::kFrameCgOutsideSled;
    }
    // The box may start behind the wheels (a negative distance), where its
    // weight levers the pan up for the start; no further back than the pan
    // is ahead of them. It ends over the sled, between the wheels and the
    // pan.
    if (!within(params.box_start_ahead_of_wheels_m, -pan_m, pan_m) ||
        !within(params.box_end_ahead_of_wheels_m, 0.0, pan_m)) {
        return ParamError::kBoxOutsideSled;
    }
    // Behind the wheels the box levers the pan up, but the whole sled's
    // weight must stay at or ahead of them: further back it would tip onto
    // its tail, which the model (the pan's load held at 0) does not hold.
    // At rest only the frame's and the box's moments count: the chain's
    // pull only presses the pan down harder.
    if (params.frame_mass_kg * params.frame_cg_ahead_of_wheels_m +
            params.box_mass_kg * params.box_start_ahead_of_wheels_m <
        0.0) {
        return ParamError::kSledTipsBack;
    }
    if (params.box_travel_distance_m <= 0.0) {
        return ParamError::kBoxTravelNotPositive;
    }
    if (const auto error = gearbox_error(params.box_gearbox, params.box_travel_distance_m)) {
        return error;
    }
    if (params.hook_ahead_of_wheels_m <= 0.0 || params.hook_height_m <= 0.0) {
        return ParamError::kHookInvalid;
    }
    return std::nullopt;
}

// The push-down's start, ramp and shares (finite: checked first).
std::optional<ParamError> pushdown_error(const Params& params) noexcept {
    if (params.pushdown_start_m < 0.0) {
        return ParamError::kPushdownStartNegative;
    }
    if (params.pushdown_at_box_end && params.pushdown_start_m != params.box_travel_distance_m) {
        return ParamError::kPushdownNotAtBoxEnd;
    }
    if (params.pushdown_ramp_m <= 0.0) {
        return ParamError::kPushdownRampNotPositive;
    }
    if (params.pushdown_most_pan_share <= 0.0 || params.pushdown_most_pan_share > 1.0) {
        return ParamError::kPushdownShareOutOfRange;
    }
    if (params.pan_held_share < 0.0 || params.pan_held_share >= 1.0) {
        return ParamError::kPanHeldShareOutOfRange;
    }
    if (params.pan_trip_share < 0.0 || params.pan_trip_share > 1.0 ||
        (params.pan_trip_share > 0.0 && params.pan_held_share <= 0.0)) {
        return ParamError::kPanTripShareOutOfRange;
    }
    if (params.breakaway_ratio < 1.0) {
        return ParamError::kBreakawayOutOfRange;
    }
    return std::nullopt;
}

}  // namespace

std::optional<ParamError> validate(const Params& params) noexcept {
    const std::array scalars = {params.frame_mass_kg,
                                params.frame_cg_ahead_of_wheels_m,
                                params.frame_yaw_inertia_kg_m2,
                                params.pan_ahead_of_wheels_m,
                                params.pan_mass_kg,
                                params.pan_length_m,
                                params.pivot_height_m,
                                params.cylinders_ahead_of_wheels_m,
                                params.hook_ahead_of_wheels_m,
                                params.hook_height_m,
                                params.box_mass_kg,
                                params.box_max_mass_kg,
                                params.box_start_ahead_of_wheels_m,
                                params.box_end_ahead_of_wheels_m,
                                params.box_travel_distance_m,
                                params.pushdown_start_m,
                                params.pushdown_ramp_m,
                                params.pushdown_most_pan_share,
                                params.pan_held_share,
                                params.pan_trip_share,
                                params.breakaway_ratio,
                                params.pan_friction_coefficient,
                                params.pan_area_m2,
                                params.pan_plough_coefficient,
                                params.wheel_rolling_losses,
                                params.chain.length_m,
                                params.chain.stiffness_n_per_m,
                                params.chain.damping_n_s_per_m,
                                params.knives.depth_m,
                                params.knives.width_m,
                                params.pushdown_knives.depth_m,
                                params.pushdown_knives.width_m,
                                params.berm.collected_share,
                                params.berm.spill_distance_m,
                                params.berm.friction_coefficient,
                                params.pull_off_step.box_mass_kg,
                                params.pull_off_step.knife_depth_m,
                                params.pull_off_step.pushdown_earlier_m};
    if (!std::ranges::all_of(scalars, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (const auto error = layout_error(params)) {
        return error;
    }
    if (const auto error = pushdown_error(params)) {
        return error;
    }
    if (params.pan_friction_coefficient <= 0.0 ||
        params.pan_friction_coefficient > kMaxPanFrictionCoefficient) {
        return ParamError::kPanFrictionOutOfRange;
    }
    if (params.pan_area_m2 <= 0.0) {
        return ParamError::kPanAreaNotPositive;
    }
    if (params.pan_plough_coefficient < 0.0) {
        return ParamError::kPanPloughNegative;
    }
    if (!knives_valid(params.knives) || !knives_valid(params.pushdown_knives)) {
        return ParamError::kKnivesOutOfRange;
    }
    if (!within(params.berm.collected_share, 0.0, 1.0) || params.berm.spill_distance_m <= 0.0 ||
        params.berm.friction_coefficient < 0.0) {
        return ParamError::kBermOutOfRange;
    }
    if (tire::validate(params.wheel)) {
        return ParamError::kWheel;
    }
    if (tire::validate(params.wheel_cornering)) {
        return ParamError::kWheelCornering;
    }
    if (params.wheel_count < 1 || params.wheel_count > kMaxWheels) {
        return ParamError::kWheelCountOutOfRange;
    }
    if (!within(params.wheel_rolling_losses, 0.0, kMaxWheelRollingLosses)) {
        return ParamError::kWheelLossesOutOfRange;
    }
    if (params.chain.length_m <= 0.0 || params.chain.stiffness_n_per_m <= 0.0 ||
        params.chain.damping_n_s_per_m < 0.0) {
        return ParamError::kChainInvalid;
    }
    if (!makes_heavier(params.pull_off_step, params.knives)) {
        return ParamError::kPullOffStepNotHeavier;
    }
    const Body& body = params.body;
    if (!std::isfinite(body.front_behind_hook_m) || !std::isfinite(body.length_m) ||
        !std::isfinite(body.width_m) || body.front_behind_hook_m < 0.0 || body.length_m < 0.0 ||
        (body.length_m > 0.0 &&
         (body.length_m <= body.front_behind_hook_m || body.width_m <= 0.0))) {
        return ParamError::kBodyInvalid;
    }
    return std::nullopt;
}

double total_mass_kg(const Params& params) noexcept {
    return params.frame_mass_kg + params.box_mass_kg;
}

Params with_conditions(const Params& params, const Conditions& conditions) noexcept {
    Params out = params;
    out.box_travel_distance_m =
        conditions.box_travel_distance_m.value_or(params.box_travel_distance_m);
    if (params.pushdown_at_box_end) {
        return conditions.box_travel_distance_m || !conditions.pushdown_start_m
                   ? with_pushdown_at(out, out.box_travel_distance_m)
                   : with_pushdown_at(out, *conditions.pushdown_start_m);
    }
    out.pushdown_start_m = conditions.pushdown_start_m.value_or(params.pushdown_start_m);
    return out;
}

Params with_pushdown_at(const Params& params, double start_m) noexcept {
    Params out = params;
    if (!params.pushdown_at_box_end) {
        out.pushdown_start_m = std::max(start_m, 0.0);
        return out;
    }
    const BoxGearbox& gearbox = params.box_gearbox;
    if (gearbox.gears > 0) {
        // The last gear whose travel is at most start_m, with a hair of
        // slack so a travel exactly on a gear keeps it.
        constexpr double kSlack = 1e-9;
        const double gear = std::floor((start_m - gearbox.first_m) / gearbox.step_m + kSlack);
        const double clamped = std::clamp(gear, 0.0, static_cast<double>(gearbox.gears - 1));
        out.box_travel_distance_m = gearbox.first_m + clamped * gearbox.step_m;
    } else if (start_m > 0.0) {
        out.box_travel_distance_m = start_m;
    }
    out.pushdown_start_m = out.box_travel_distance_m;
    return out;
}

Params adjusted(const Params& params, const Adjustment& adjustment, int times) noexcept {
    const double n = times;
    Params out = params;
    // max then min, not clamp: safe even on a sled whose maximum is
    // negative (validate() refuses one, but this need not have seen it).
    out.box_mass_kg = std::min(std::max(params.box_mass_kg + n * adjustment.box_mass_kg, 0.0),
                               params.box_max_mass_kg);
    out.knives.count = std::clamp(params.knives.count + times * adjustment.knives, 0, kMaxKnives);
    out.knives.depth_m =
        std::clamp(params.knives.depth_m + n * adjustment.knife_depth_m, 0.0, kMaxKnifeDepth_m);
    out = with_pushdown_at(out, params.pushdown_start_m - n * adjustment.pushdown_earlier_m);
    // A box made heavier behind the wheels starts no further back than the
    // sled balances on them: further, it would tip onto its tail.
    if (out.box_mass_kg > 0.0) {
        const double frame_moment_kg_m = params.frame_mass_kg * params.frame_cg_ahead_of_wheels_m;
        double balance_m = -frame_moment_kg_m / out.box_mass_kg;
        // The quotient may round a hair too far back; validate() checks
        // the moments themselves. Forward always adds to the sum, whatever
        // the frame's moment.
        while (frame_moment_kg_m + out.box_mass_kg * balance_m < 0.0) {
            balance_m = std::nextafter(balance_m, std::numeric_limits<double>::infinity());
        }
        out.box_start_ahead_of_wheels_m = std::max(out.box_start_ahead_of_wheels_m, balance_m);
    }
    return out;
}

Params heavier(const Params& params, int steps) noexcept {
    Params out = adjusted(params, params.pull_off_step, std::min(steps, 0));
    for (int i = 0; i < steps; ++i) {
        const Params next = adjusted(out, params.pull_off_step);
        // Once a step changes nothing an Adjustment does (the box full,
        // every knife in), none after it would either, and a pull-off's
        // full pulls would only be pulled again: the operator sets the
        // knives deeper instead.
        const bool unchanged = next.box_mass_kg == out.box_mass_kg &&
                               next.knives.count == out.knives.count &&
                               next.knives.depth_m == out.knives.depth_m &&
                               next.pushdown_start_m == out.pushdown_start_m;
        const bool used_up = unchanged && out.knives.count > 0;
        out = used_up ? adjusted(next, {.knife_depth_m = kDeeperKnivesStep_m}) : next;
    }
    return out;
}

namespace {

// Below this sliding speed the pan's friction is taken as a stiff, viscous
// hold rather than Coulomb's jump, which a fixed step cannot follow [m/s].
constexpr double kPanStickSpeed_m_s = 0.05;
// Below this rolling speed the rear wheels' side grip relaxes as if they
// rolled this fast, so a sled at rest creeps rather than holds for ever
// [m/s].
constexpr double kWheelMinRolling_m_s = 0.5;

// The pan sinks in until the soil carries its pressure and pushes soil
// ahead of it: the ploughing grows with pressure over strength.
double pan_friction(const Params& params, double pan_n, const soil::Surface& surface) noexcept {
    const double pressure_pa = pan_n / params.pan_area_m2;
    return params.pan_friction_coefficient *
           (1.0 + params.pan_plough_coefficient * pressure_pa / surface.cone_index_pa);
}

// Soil cutting by a narrow blade: the draft is about this share of the
// soil's strength times the groove's cross-section (a narrow-tine estimate,
// lowered for blades that only skim the prepared top of the track).
constexpr double kKnifeCutting = 0.2;
// Above this strength the sled's weight no longer presses the knives to
// their full depth: in harder ground they cut shallower, so their draft
// stops growing with strength [Pa].
constexpr double kKnifeFullDepthStrength_pa = 2.0e6;

double groove_area_m2(const Knives& knives) noexcept {
    return knives.count * knives.width_m * knives.depth_m;
}

double knives_n(const Knives& knives, const soil::Surface& surface) noexcept {
    const double strength_pa = std::min(surface.cone_index_pa, kKnifeFullDepthStrength_pa);
    return kKnifeCutting * strength_pa * groove_area_m2(knives);
}

// The soil a knife cuts out of its groove leaves the blade at about the
// sled's speed, thrown up and aside: a momentum flux the sled pays on top
// of the cutting, F = ρ A v² (A the grooves' cross-section, ρ the track's
// bulk density in place). A crawling sled hardly feels it; at 10 m/s the
// Supersport sleds' grooves cost about 15 kN. Tillage tines show the same
// draft rising with the square of the speed.
constexpr double kGrooveSoilDensity_kg_m3 = 1600.0;

// Where the box is after `distance_m` of sled travel [m ahead of the wheels].
double box_ahead_m(const Params& params, double distance_m) noexcept {
    const double travel = std::clamp(distance_m / params.box_travel_distance_m, 0.0, 1.0);
    return params.box_start_ahead_of_wheels_m +
           travel * (params.box_end_ahead_of_wheels_m - params.box_start_ahead_of_wheels_m);
}

// How far the pan's back has dropped after `distance_m` of sled travel:
// 0 held up, 1 on the track. A sled without a trip holds it until the
// push-down.
double pan_dropped(const Params& params, double distance_m) noexcept {
    if (params.pan_trip_share <= 0.0) {
        return 0.0;
    }
    const double trip_m = params.pan_trip_share * params.box_travel_distance_m;
    return std::clamp((distance_m - trip_m) / kPanDrop_m, 0.0, 1.0);
}

// The centre of gravity, frame and box together [m ahead of the wheels].
double cg_ahead_m(const Params& params, double box_m) noexcept {
    return (params.frame_mass_kg * params.frame_cg_ahead_of_wheels_m + params.box_mass_kg * box_m) /
           total_mass_kg(params);
}

// The frame (with the box) on its wheels and the pivot, towing at
// `tow_n` through the pivot; the pan under the pivot, the chain lifting it
// by `up_n`; and the push-down's cylinders moving weight off the wheels
// onto the pan, up to its set share of the sled.
struct Split {
    double pan_n = 0.0;
    double wheels_n = 0.0;
    double pivot_n = 0.0;
    double cylinders_n = 0.0;
};

Split split(const Params& params, double box_m, double up_n, double pushdown, double dropped,
            double tow_n) noexcept {
    using units::kStandardGravity_m_s2;
    const double frame_n = params.frame_mass_kg * kStandardGravity_m_s2;
    const double pan_weight_n = params.pan_mass_kg * kStandardGravity_m_s2;
    const double box_n = params.box_mass_kg * kStandardGravity_m_s2;
    const double pivot_m = params.pan_ahead_of_wheels_m;
    // Moments about the rear wheels' contact: the frame without its pan,
    // the box, and the tow at the pivot's height tipping it forward.
    const double frame_moment_nm = frame_n * params.frame_cg_ahead_of_wheels_m -
                                   pan_weight_n * pivot_m + box_n * box_m +
                                   tow_n * params.pivot_height_m;
    double pivot_n = frame_moment_nm / pivot_m;
    const double down_n = std::max(frame_n + box_n - up_n, 0.0);
    double pan_n = std::clamp(pan_weight_n + pivot_n - up_n, 0.0, down_n);
    double wheels_n = down_n - pan_n;

    // The cylinders, behind the pivot, lift the frame there: the wheels
    // lose (1 - cylinders / pivot) of their force, the pivot the rest.
    const double room_n = std::max(params.pushdown_most_pan_share * down_n - pan_n, 0.0);
    const double moved_n = std::min(pushdown * wheels_n, pushdown * room_n);
    // Until the push-down engages they hold the pan's back up instead,
    // pulling the other way: a share of the pan's load back on the wheels,
    // dropped onto the pan when the box trips them or the push-down comes
    // on, whichever is first.
    const double held_n = params.pan_held_share * (1.0 - std::max(pushdown, dropped)) * pan_n;
    const double lever = 1.0 - params.cylinders_ahead_of_wheels_m / pivot_m;
    const double cylinders_n = (moved_n - held_n) / lever;
    pivot_n -= cylinders_n * params.cylinders_ahead_of_wheels_m / pivot_m;
    pan_n += moved_n - held_n;
    wheels_n -= moved_n - held_n;
    return {.pan_n = pan_n, .wheels_n = wheels_n, .pivot_n = pivot_n, .cylinders_n = cylinders_n};
}

}  // namespace

Hook hook(const Params& params, const State& state) noexcept {
    const math::SinCos heading = math::sin_cos_any(state.heading_rad);
    const double ahead_m = params.hook_ahead_of_wheels_m;
    // The hook is ahead of the wheels: turning left moves it left at x r.
    const double side_m_s = state.lateral_velocity_m_s + ahead_m * state.yaw_rate_rad_s;
    return {.x_m = state.position_m + ahead_m * heading.cos,
            .y_m = state.lateral_position_m + ahead_m * heading.sin,
            .z_m = params.hook_height_m,
            .velocity_x_m_s = state.velocity_m_s * heading.cos - side_m_s * heading.sin,
            .velocity_y_m_s = state.velocity_m_s * heading.sin + side_m_s * heading.cos};
}

Loads loads(const Params& params, const State& state, const HookForce& hook,
            const Ground& ground) noexcept {
    using units::kStandardGravity_m_s2;
    const double box_m = box_ahead_m(params, state.distance_m);
    const double pushdown =
        std::clamp((state.distance_m - params.pushdown_start_m) / params.pushdown_ramp_m, 0.0, 1.0);
    const double dropped = pan_dropped(params, state.distance_m);

    // The frame's tow is its wheels' rolling, which depends on their load,
    // which the tow's lever changes a little: one pass with no tow, then
    // one with the tow it gives (the lever is a few percent at most). The
    // pan tows the frame with no more than the chain pulls it: at rest,
    // nothing.
    const double wheel_count = params.wheel_count;
    const auto rolling_of = [&](double wheels_n) {
        return wheels_n > 0.0
                   ? tire::towed_rolling_resistance(params.wheel, wheels_n / wheel_count,
                                                    ground.wheels, params.wheel_rolling_losses)
                   : 0.0;
    };
    const Split still = split(params, box_m, hook.up_n, pushdown, dropped, 0.0);
    const double tow_n =
        std::min(rolling_of(still.wheels_n) * still.wheels_n, std::max(hook.forward_n, 0.0));
    const Split shared = split(params, box_m, hook.up_n, pushdown, dropped, tow_n);
    const double rolling = rolling_of(shared.wheels_n);

    // On a hard spot the pan and the knives drag harder. The fixed knives
    // sit at the pan's back: held up, they are out of the soil, and they
    // cut as it comes down. The push-down's knives cut as it engages.
    const double friction = pan_friction(params, shared.pan_n, ground.pan) * ground.pan.drag_scale;
    const double back_down = params.pan_held_share > 0.0 ? std::max(pushdown, dropped) : 1.0;
    const double cutting_n = shared.pan_n > 0.0
                                 ? (back_down * knives_n(params.knives, ground.pan) +
                                    pushdown * knives_n(params.pushdown_knives, ground.pan)) *
                                       ground.pan.drag_scale
                                 : 0.0;
    const double speed_m_s = std::max(state.velocity_m_s, 0.0);
    const double throwing_n = shared.pan_n > 0.0
                                  ? kGrooveSoilDensity_kg_m3 *
                                        (back_down * groove_area_m2(params.knives) +
                                         pushdown * groove_area_m2(params.pushdown_knives)) *
                                        speed_m_s * speed_m_s
                                  : 0.0;
    const double berm_n = params.berm.friction_coefficient * state.berm_kg * kStandardGravity_m_s2;
    const double moving_n =
        (friction * shared.pan_n) + cutting_n + throwing_n + berm_n + (rolling * shared.wheels_n);
    return {
        .pan_n = shared.pan_n,
        .wheels_n = shared.wheels_n,
        .pivot_n = shared.pivot_n,
        .cylinders_n = shared.cylinders_n,
        .box_ahead_of_wheels_m = box_m,
        .pushdown = pushdown,
        .pan_back_up = params.pan_held_share > 0.0 ? 1.0 - back_down : 0.0,
        .pan_friction = friction,
        .knives_n = cutting_n,
        .knives_throwing_n = throwing_n,
        .berm_n = berm_n,
        .resistance_n = state.velocity_m_s > 0.0 ? moving_n : params.breakaway_ratio * moving_n};
}

Prediction predict(const State& state, const Params& params, double resistance_n,
                   double dt_s) noexcept {
    const double velocity_per_n = dt_s / total_mass_kg(params);
    const double cg_side_m_s =
        state.lateral_velocity_m_s +
        cg_ahead_m(params, box_ahead_m(params, state.distance_m)) * state.yaw_rate_rad_s;
    return {.free_velocity_m_s = state.velocity_m_s - velocity_per_n * resistance_n +
                                 dt_s * cg_side_m_s * state.yaw_rate_rad_s,
            .velocity_per_n = velocity_per_n};
}

void advance_lateral(State& state, const Params& params, const Loads& loads, double hook_side_n,
                     const soil::Surface& wheel_ground, double dt_s) noexcept {
    const double mass_kg = total_mass_kg(params);
    const double box_m = loads.box_ahead_of_wheels_m;
    const double cg_m = cg_ahead_m(params, box_m);
    const double frame_arm_m = params.frame_cg_ahead_of_wheels_m - cg_m;
    const double box_arm_m = box_m - cg_m;
    const double inertia_kg_m2 = params.frame_yaw_inertia_kg_m2 +
                                 params.frame_mass_kg * frame_arm_m * frame_arm_m +
                                 params.box_mass_kg * box_arm_m * box_arm_m;

    // Explicit: the hook's pull and the wheels' side grip from their patch.
    const double wheel_count = params.wheel_count;
    const tire::SideGrip grip = tire::side_grip(params.wheel, params.wheel_cornering,
                                                loads.wheels_n / wheel_count, wheel_ground);
    const double wheels_n = wheel_count * tire::side_force_n(grip, state.wheel_side_deflection_m);
    const double hook_arm_m = params.hook_ahead_of_wheels_m - cg_m;
    const double side_n = hook_side_n + wheels_n;
    const double moment_nm = hook_side_n * hook_arm_m - wheels_n * cg_m;

    // Implicit: the pan's sliding friction against its sideways speed at the
    // step's end, F = -c v_pan with c = drag / sliding speed (held below
    // the stick speed). With v_cg and r the unknowns and a the pan's arm
    // from the centre of gravity:
    //
    //   (m/dt + c) v_cg' + c a r'       = m/dt v_cg + F - m u r
    //   c a v_cg' + (I/dt + c a²) r'    = I/dt r + M
    const double pan_arm_m = params.pan_ahead_of_wheels_m - cg_m;
    const double pan_side_m_s =
        state.lateral_velocity_m_s + params.pan_ahead_of_wheels_m * state.yaw_rate_rad_s;
    const double sliding_m_s =
        std::max(std::sqrt(state.velocity_m_s * state.velocity_m_s + pan_side_m_s * pan_side_m_s),
                 kPanStickSpeed_m_s);
    const double drag_n = loads.pan_friction * loads.pan_n + loads.knives_n;
    const double c = drag_n / sliding_m_s;
    const double cg_side_m_s = state.lateral_velocity_m_s + cg_m * state.yaw_rate_rad_s;
    const double a11 = mass_kg / dt_s + c;
    const double a12 = c * pan_arm_m;
    const double a22 = inertia_kg_m2 / dt_s + c * pan_arm_m * pan_arm_m;
    const double b1 =
        mass_kg / dt_s * cg_side_m_s + side_n - mass_kg * state.velocity_m_s * state.yaw_rate_rad_s;
    const double b2 = inertia_kg_m2 / dt_s * state.yaw_rate_rad_s + moment_nm;
    const double determinant = a11 * a22 - a12 * a12;
    const double next_cg_side_m_s = (b1 * a22 - a12 * b2) / determinant;
    const double yaw_rate_rad_s = (a11 * b2 - a12 * b1) / determinant;

    state.yaw_rate_rad_s = yaw_rate_rad_s;
    state.lateral_velocity_m_s = next_cg_side_m_s - cg_m * yaw_rate_rad_s;
    // Kept within ±π, where sin_cos_any() works.
    constexpr double kFullTurn_rad = 2.0 * std::numbers::pi;
    double heading_rad = state.heading_rad + yaw_rate_rad_s * dt_s;
    if (heading_rad > std::numbers::pi) {
        heading_rad -= kFullTurn_rad;
    } else if (heading_rad < -std::numbers::pi) {
        heading_rad += kFullTurn_rad;
    }
    state.heading_rad = heading_rad;
    state.wheel_side_deflection_m = tire::relax_deflection_m(
        grip, params.wheel_cornering, state.wheel_side_deflection_m, state.lateral_velocity_m_s,
        state.velocity_m_s, kWheelMinRolling_m_s, dt_s);
}

void advance(State& state, const Prediction& prediction, double forward_n, double dt_s) noexcept {
    // Friction holds the sled but never drives it backwards.
    const double velocity_m_s =
        std::max(prediction.free_velocity_m_s + prediction.velocity_per_n * forward_n, 0.0);
    state.velocity_m_s = velocity_m_s;
    const math::SinCos heading = math::sin_cos_any(state.heading_rad);
    state.position_m +=
        (velocity_m_s * heading.cos - state.lateral_velocity_m_s * heading.sin) * dt_s;
    state.lateral_position_m +=
        (velocity_m_s * heading.sin + state.lateral_velocity_m_s * heading.cos) * dt_s;
    state.distance_m += velocity_m_s * dt_s;
}

namespace {

// The berm lies across the sled's width and a little past it, from this far
// ahead of the sled's front; its middle moves ahead as it grows, by this
// times the root of its cross-section [m].
constexpr double kBermPastSled_m = 0.1;
constexpr double kBermAheadOfFront_m = 0.2;
constexpr double kBermGrowsAhead = 0.62;

double berm_half_width_m(const Params& params) noexcept {
    return std::max(0.5 * params.body.width_m, kPanHalfWidth_m) + kBermPastSled_m;
}

// Of a heap this heavy, along the sled [m²].
double cross_section_m2(const Params& params, double mass_kg) noexcept {
    return mass_kg / soil::kLooseDensity_kg_m3 / (2.0 * berm_half_width_m(params));
}

// Packed under a tire, a ridge h high with flanks of 1 in n has a
// cross-section of n h²; their length [m].
double heap_flank_m(const Params& params, double mass_kg) noexcept {
    return std::sqrt(kHeapFlank * kPackedShare * cross_section_m2(params, mass_kg));
}

// The middle of a berm this heavy, ahead of the sled's front [m]: its foot
// no further than kHeapFoot_m.
double ahead_of_front_m(const Params& params, double mass_kg) noexcept {
    return std::min(
        kBermAheadOfFront_m + kBermGrowsAhead * std::sqrt(cross_section_m2(params, mass_kg)),
        kHeapFoot_m - terrain::kRounding_m - heap_flank_m(params, mass_kg));
}

}  // namespace

Heap heap(const Params& params, const State& state) noexcept {
    const double ahead_m = params.hook_ahead_of_wheels_m - params.body.front_behind_hook_m +
                           ahead_of_front_m(params, state.berm_kg);
    const math::SinCos heading = math::sin_cos_any(state.heading_rad);
    return {.mass_kg = state.berm_kg,
            .x_m = state.position_m + ahead_m * heading.cos,
            .y_m = state.lateral_position_m + ahead_m * heading.sin,
            .heading = heading};
}

terrain::Mound mound(const Params& params, const Heap& heap) noexcept {
    const double flank_m = heap_flank_m(params, heap.mass_kg);
    return {.x_m = heap.x_m,
            .y_m = heap.y_m,
            .heading = heap.heading,
            .height_m = flank_m / kHeapFlank,
            .half_length_m = flank_m,
            .half_width_m = berm_half_width_m(params),
            .end_length_m = flank_m};
}

bool drive_back(State& state, const Params& params, double start_x_m, double start_y_m,
                double dt_s) noexcept {
    state.berm_kg = 0.0;
    state.velocity_m_s = 0.0;
    state.lateral_velocity_m_s = 0.0;
    state.yaw_rate_rad_s = 0.0;
    state.wheel_side_deflection_m = 0.0;
    // The box and the push-down follow the sled's travel: past the box's
    // stop the box stands at its end and the push-down comes off at once;
    // then the travel winds back at the pace the box runs back.
    state.distance_m = std::min(state.distance_m, params.box_travel_distance_m);
    if (state.distance_m > 0.0) {
        const double box_run_m =
            params.box_end_ahead_of_wheels_m - params.box_start_ahead_of_wheels_m;
        // A box that does not ride along the rails is back at once.
        state.distance_m =
            box_run_m > 0.0
                ? std::max(state.distance_m -
                               kBoxBack_m_s * dt_s * params.box_travel_distance_m / box_run_m,
                           0.0)
                : 0.0;
        return false;
    }
    const double remaining_m = state.position_m - start_x_m;
    const double step_m = kDriveBack_m_s * dt_s;
    if (remaining_m <= step_m) {
        state.position_m = start_x_m;
        state.velocity_m_s = 0.0;
        state.distance_m = 0.0;
        state.lateral_position_m = start_y_m;
        state.heading_rad = 0.0;
        return true;
    }
    // Straight back to the start: what is left across and of the turn
    // shrinks in step with what is left along.
    const double kept = (remaining_m - step_m) / remaining_m;
    state.position_m -= step_m;
    state.velocity_m_s = -kDriveBack_m_s;
    state.lateral_position_m = start_y_m + (state.lateral_position_m - start_y_m) * kept;
    state.heading_rad *= kept;
    return false;
}

void collect(State& state, const Params& params, double thrown_soil_m3_s, double dt_s) noexcept {
    const double landed_kg = params.berm.collected_share * soil::kLooseDensity_kg_m3 *
                             std::max(thrown_soil_m3_s, 0.0) * dt_s;
    const double spilled_share = state.velocity_m_s * dt_s / params.berm.spill_distance_m;
    state.berm_kg = (state.berm_kg + landed_kg) / (1.0 + spilled_share);
}

}  // namespace tp::sled
