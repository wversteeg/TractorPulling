#include "tp/core/chassis/chassis.hpp"

#include "tp/core/math/trig.hpp"
#include "tp/core/units/constants.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace tp::chassis {

namespace {

using math::SinCos;
using units::kStandardGravity_m_s2;

double weight_n(const Params& params) noexcept {
    return params.mass_kg * kStandardGravity_m_s2;
}

// The rear axle's height above the ground as the body points are measured
// [m].
double measured_axle_height_m(const Params& params) noexcept {
    return params.rear_axle_height_m - params.rear_tires_measured_deflection_m;
}

// Centre of gravity above the rear axle with the tractor level [m].
double cg_above_axle_m(const Params& params) noexcept {
    return params.cg_height_m - measured_axle_height_m(params);
}

// Wheelie bar tip relative to the rear axle with the tractor level [m].
double bar_tip_z_m(const Params& params) noexcept {
    return params.wheelie_bar.tip_height_m - measured_axle_height_m(params);
}

// The weight on the rear axle at rest [N].
double rest_rear_n(const Params& params) noexcept {
    return weight_n(params) * (1.0 - params.cg_ahead_of_rear_axle_m / params.wheelbase_m);
}

// The rear axle's height above the ground now [m].
double axle_height_m(const Params& params, const State& state) noexcept {
    return params.rear_axle_height_m - rear_tires_rest_deflection_m(params) - state.rear_sink_m;
}

// A body point (x, z) relative to the rear axle, after pitching by θ.
struct Point {
    double x_m;
    double z_m;
};

Point rotate(const SinCos& pitch, double x_m, double z_m) noexcept {
    return {.x_m = x_m * pitch.cos - z_m * pitch.sin, .z_m = x_m * pitch.sin + z_m * pitch.cos};
}

// How far a contact point is pressed into the ground, how that changes
// with the rear axle's sink and with pitch (δ, dδ/ds and dδ/dθ), and the
// depth at which its damper works in full (a share of its working deflection).
struct Penetration {
    double depth_m;
    double per_m;
    double per_rad_m;
    double full_damping_m;
    // How fast the ground itself rises into it [m/s].
    double ground_rate_m_s;
};

// The front tires' damper works in full from half their static deflection:
// a front riding light under the pull (a few kN) still has most of its
// damping, or it hops on its tires, and a front coming down hard is not
// struck by the whole damper at first touch.
constexpr double kFrontFullDampingShare = 0.5;

// On raised ground every contact is that much deeper in, and on a slope
// pitching moves the point along it too.
Penetration front_tires(const Params& params, const SinCos& pitch, double sink_m,
                        const Rise& ground) noexcept {
    // Preloaded so that the front tires carry their static share at θ = 0.
    const double static_front_n =
        weight_n(params) * params.cg_ahead_of_rear_axle_m / params.wheelbase_m;
    const double preload_m = static_front_n / params.front_tires.stiffness_n_per_m;
    // The front tires act at the front axle's x, at rear axle height.
    return {.depth_m = preload_m + sink_m - params.wheelbase_m * pitch.sin + ground.height_m,
            .per_m = 1.0,
            .per_rad_m =
                -params.wheelbase_m * pitch.cos - ground.slope * params.wheelbase_m * pitch.sin,
            .full_damping_m = kFrontFullDampingShare * preload_m,
            .ground_rate_m_s = ground.rate_m_s};
}

Penetration wheelie_bar(const Params& params, const SinCos& pitch, double sink_m,
                        const Rise& ground) noexcept {
    const double behind_m = params.wheelie_bar.behind_rear_axle_m;
    const double tip_z_m = bar_tip_z_m(params);
    const Point tip = rotate(pitch, -behind_m, tip_z_m);
    const double rest_axle_m = params.rear_axle_height_m - rear_tires_rest_deflection_m(params);
    // Its working deflection: under the tractor's whole weight.
    return {.depth_m = sink_m - (rest_axle_m + tip.z_m) + ground.height_m,
            .per_m = 1.0,
            .per_rad_m = behind_m * pitch.cos + tip_z_m * pitch.sin - ground.slope * tip.z_m,
            .full_damping_m = weight_n(params) / params.wheelie_bar.contact.stiffness_n_per_m,
            .ground_rate_m_s = ground.rate_m_s};
}

// The line of the ground through both axles' tires, at the bar's tip.
Rise under_the_bar(const Params& params, const Relief& relief) noexcept {
    const double back = params.wheelie_bar.behind_rear_axle_m / params.wheelbase_m;
    const auto drawn_on = [back](double rear, double front) {
        return rear - back * (front - rear);
    };
    return {.height_m = drawn_on(relief.rear.height_m, relief.front.height_m),
            .slope = drawn_on(relief.rear.slope, relief.front.slope),
            .rate_m_s = drawn_on(relief.rear.rate_m_s, relief.front.rate_m_s)};
}

// The rear tires, squashed at rest and by the sink; they act through the
// axle, so pitch does not press them in.
Penetration rear_tires(const Params& params, double sink_m, const Rise& ground) noexcept {
    const double rest_m = rear_tires_rest_deflection_m(params);
    return {.depth_m = rest_m + sink_m + ground.height_m,
            .per_m = 1.0,
            .per_rad_m = 0.0,
            .full_damping_m = rest_m,
            .ground_rate_m_s = ground.rate_m_s};
}

// A contact's vertical force and its rate of change with the sink and the
// pitch, for the implicit step: F = k δ + c_δ δ' with δ' = dδ/ds s' +
// dδ/dθ θ'. The damper works in proportion to the depth up to the working
// deflection δ_w, c_δ = c min(δ / δ_w, 1) (Hunt and Crossley's contact): it
// takes hold as the contact presses in, so a contact meeting the ground
// fast is not struck by the whole damper's force at once, and it lets go
// smoothly as it leaves.
// The implicit step linearizes with c_δ held, so d(c_δ δ')/dδ is left
// explicit: K and C stay negative semi-definite and the step stable.
struct ContactLoad {
    double force_n = 0.0;
    Penetration p{.depth_m = 0.0,
                  .per_m = 0.0,
                  .per_rad_m = 0.0,
                  .full_damping_m = 0.0,
                  .ground_rate_m_s = 0.0};
    double stiffness_n_per_m = 0.0;
    double damping_n_s_per_m = 0.0;
};

ContactLoad contact_load(const Contact& contact, const Penetration& p, double sink_rate_m_s,
                         double pitch_rate_rad_s) noexcept {
    if (p.depth_m <= 0.0) {
        return {};
    }
    const double rate_m_s =
        p.per_m * sink_rate_m_s + p.per_rad_m * pitch_rate_rad_s + p.ground_rate_m_s;
    const double damping_n_s_per_m = p.full_damping_m > p.depth_m
                                         ? contact.damping_n_s_per_m * p.depth_m / p.full_damping_m
                                         : contact.damping_n_s_per_m;
    const double force_n = contact.stiffness_n_per_m * p.depth_m + damping_n_s_per_m * rate_m_s;
    if (force_n <= 0.0) {
        // Separating faster than the damper can follow: no grip on the ground.
        return {};
    }
    return {.force_n = force_n,
            .p = p,
            .stiffness_n_per_m = contact.stiffness_n_per_m,
            .damping_n_s_per_m = damping_n_s_per_m};
}

}  // namespace

namespace {

// Where the ballast sits at `position`, ahead of the rear axle [m].
double ballast_x_m(const Ballast& ballast, double position) noexcept {
    return ballast.rear_ahead_of_rear_axle_m +
           position * (ballast.front_ahead_of_rear_axle_m - ballast.rear_ahead_of_rear_axle_m);
}

// Its mass less than the tractor's, its positions rear to front, the
// centre of gravity between the axles wherever the weights go, and the
// inertias positive there too.
bool ballast_valid(const Params& params) noexcept {
    const Ballast& ballast = params.ballast;
    if (ballast.mass_kg == 0.0) {
        return true;
    }
    if (ballast.mass_kg < 0.0 || ballast.mass_kg >= params.mass_kg ||
        ballast.rear_ahead_of_rear_axle_m >= ballast.front_ahead_of_rear_axle_m ||
        ballast.position < 0.0 || ballast.position > 1.0 || ballast.fixed_position < 0.0 ||
        ballast.fixed_position > 1.0) {
        return false;
    }
    // The centre of gravity is linear in the weights' position: the ends
    // bound it.
    const bool cg_inside = std::ranges::all_of(std::array{0.0, 1.0}, [&params](double end) {
        const double cg_m = with_ballast_at(params, end).cg_ahead_of_rear_axle_m;
        return cg_m > 0.0 && cg_m < params.wheelbase_m;
    });
    // An inertia is I_rest + μ (x - c_rest)² with the weights at x, c_rest
    // the centre of gravity of the rest of the tractor and μ = m_b (M - m_b)
    // / M: lowest with the weights at c_rest, which may lie between the
    // ends. So the rest of the tractor's own inertia must be positive.
    const double mass_kg = params.mass_kg;
    const double built_m = ballast_x_m(ballast, ballast.position);
    const double rest_cg_m =
        (mass_kg * params.cg_ahead_of_rear_axle_m - ballast.mass_kg * built_m) /
        (mass_kg - ballast.mass_kg);
    const double reduced_kg = ballast.mass_kg * (mass_kg - ballast.mass_kg) / mass_kg;
    const double own_kg_m2 = reduced_kg * (built_m - rest_cg_m) * (built_m - rest_cg_m);
    return cg_inside && params.pitch_inertia_kg_m2 > own_kg_m2 &&
           params.yaw_inertia_kg_m2 > own_kg_m2;
}

// The fixed front weight: none, or at the tank's place, and with the free
// weights less than the whole tractor.
bool front_weight_valid(const Params& params) noexcept {
    const double kg = params.front_weight_kg;
    return kg >= 0.0 && kg + params.ballast.mass_kg < params.mass_kg &&
           (kg == 0.0 || params.coolant_tank_ahead_of_rear_axle_m > 0.0);
}

// The free weights and the fixed front weight.
std::optional<ParamError> tires_error(const Params& params) noexcept {
    if (params.front_tires.stiffness_n_per_m <= 0.0) {
        return ParamError::kFrontTireStiffnessNotPositive;
    }
    if (params.front_tires.damping_n_s_per_m < 0.0) {
        return ParamError::kFrontTireDampingNegative;
    }
    if (params.rear_tires.stiffness_n_per_m <= 0.0) {
        return ParamError::kRearTireStiffnessNotPositive;
    }
    if (params.rear_tires.damping_n_s_per_m < 0.0) {
        return ParamError::kRearTireDampingNegative;
    }
    if (params.rear_tires_measured_deflection_m < 0.0 ||
        params.rear_tires_measured_deflection_m >= params.rear_axle_height_m ||
        rear_tires_rest_deflection_m(params) >= params.rear_axle_height_m) {
        return ParamError::kRearTireDeflectionOutOfRange;
    }
    return std::nullopt;
}

std::optional<ParamError> wheelie_bar_error(const Params& params) noexcept {
    const WheelieBar& bar = params.wheelie_bar;
    if (bar.behind_rear_axle_m <= 0.0) {
        return ParamError::kWheelieBarNotBehindRearAxle;
    }
    if (bar.tip_height_m <= 0.0) {
        return ParamError::kWheelieBarTipNotAboveGround;
    }
    if (wheelie_bar(params, math::sin_cos(kMaxWheelieBarContactPitch_rad), 0.0, {}).depth_m <=
        0.0) {
        return ParamError::kWheelieBarTooHigh;
    }
    if (bar.contact.stiffness_n_per_m <= 0.0) {
        return ParamError::kWheelieBarStiffnessNotPositive;
    }
    if (bar.contact.damping_n_s_per_m < 0.0) {
        return ParamError::kWheelieBarDampingNegative;
    }
    if (bar.rolling_resistance_coefficient < 0.0 || bar.rolling_resistance_coefficient >= 1.0) {
        return ParamError::kWheelieBarRollingResistanceOutOfRange;
    }
    return std::nullopt;
}

std::optional<ParamError> weights_error(const Params& params) noexcept {
    if (!ballast_valid(params)) {
        return ParamError::kBallastOutOfRange;
    }
    if (!front_weight_valid(params)) {
        return ParamError::kFrontWeightOutOfRange;
    }
    return std::nullopt;
}

}  // namespace

std::optional<ParamError> validate(const Params& params) noexcept {
    const WheelieBar& bar = params.wheelie_bar;
    const std::array scalars = {params.mass_kg,
                                params.wheelbase_m,
                                params.cg_ahead_of_rear_axle_m,
                                params.cg_height_m,
                                params.pitch_inertia_kg_m2,
                                params.yaw_inertia_kg_m2,
                                params.rear_axle_height_m,
                                params.rear_track_m,
                                params.front_track_m,
                                params.hitch_height_m,
                                params.hitch_behind_rear_axle_m,
                                params.front_tires.stiffness_n_per_m,
                                params.front_tires.damping_n_s_per_m,
                                params.rear_tires.stiffness_n_per_m,
                                params.rear_tires.damping_n_s_per_m,
                                params.rear_tires_measured_deflection_m,
                                bar.behind_rear_axle_m,
                                bar.tip_height_m,
                                bar.contact.stiffness_n_per_m,
                                bar.contact.damping_n_s_per_m,
                                bar.rolling_resistance_coefficient,
                                params.ballast.mass_kg,
                                params.ballast.rear_ahead_of_rear_axle_m,
                                params.ballast.front_ahead_of_rear_axle_m,
                                params.ballast.position,
                                params.ballast.fixed_position,
                                params.coolant_tank_ahead_of_rear_axle_m,
                                params.front_weight_kg};
    if (!std::ranges::all_of(scalars, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (params.mass_kg <= 0.0) {
        return ParamError::kMassNotPositive;
    }
    if (params.wheelbase_m <= 0.0) {
        return ParamError::kWheelbaseNotPositive;
    }
    if (params.cg_ahead_of_rear_axle_m <= 0.0 ||
        params.cg_ahead_of_rear_axle_m >= params.wheelbase_m) {
        return ParamError::kCgOutsideWheelbase;
    }
    if (params.cg_height_m <= 0.0) {
        return ParamError::kCgHeightNotPositive;
    }
    if (params.pitch_inertia_kg_m2 <= 0.0) {
        return ParamError::kPitchInertiaNotPositive;
    }
    if (params.yaw_inertia_kg_m2 <= 0.0) {
        return ParamError::kYawInertiaNotPositive;
    }
    if (params.rear_axle_height_m <= 0.0) {
        return ParamError::kRearAxleHeightNotPositive;
    }
    if (params.rear_track_m <= 0.0) {
        return ParamError::kRearTrackNotPositive;
    }
    if (params.front_track_m <= 0.0) {
        return ParamError::kFrontTrackNotPositive;
    }
    if (params.hitch_height_m < 0.0) {
        return ParamError::kHitchHeightNegative;
    }
    if (params.hitch_behind_rear_axle_m < 0.0) {
        return ParamError::kHitchAheadOfRearAxle;
    }
    if (std::isnan(params.hitch_min_height_m) || params.hitch_min_height_m < 0.0 ||
        params.hitch_min_height_m > params.hitch_height_m) {
        return ParamError::kHitchRangeInvalid;
    }
    if (const auto error = tires_error(params)) {
        return error;
    }
    if (const auto error = wheelie_bar_error(params)) {
        return error;
    }
    return weights_error(params);
}

Params with_ballast_at(const Params& params, double position) noexcept {
    const Ballast& ballast = params.ballast;
    if (!std::isfinite(position)) {
        return params;
    }
    const double moved_m = ballast_x_m(ballast, std::clamp(position, 0.0, 1.0));
    const double built_m = ballast_x_m(ballast, ballast.position);
    if (ballast.mass_kg <= 0.0 || moved_m == built_m) {
        return params;
    }
    Params out = params;
    const double cg_m = params.cg_ahead_of_rear_axle_m;
    const double new_cg_m = cg_m + ballast.mass_kg * (moved_m - built_m) / params.mass_kg;
    // About the old centre of gravity only the ballast's term changes; then
    // the parallel axis theorem moves the sum to the new one. The weights
    // sit at the centre of gravity's height, so only x enters.
    const double about_old_cg = ballast.mass_kg * ((moved_m - cg_m) * (moved_m - cg_m) -
                                                   (built_m - cg_m) * (built_m - cg_m));
    const double shift = params.mass_kg * (new_cg_m - cg_m) * (new_cg_m - cg_m);
    out.cg_ahead_of_rear_axle_m = new_cg_m;
    out.pitch_inertia_kg_m2 = params.pitch_inertia_kg_m2 + about_old_cg - shift;
    out.yaw_inertia_kg_m2 = params.yaw_inertia_kg_m2 + about_old_cg - shift;
    out.ballast.position = std::clamp(position, 0.0, 1.0);
    return out;
}

Params with_free_weight(const Params& params, double free_kg) noexcept {
    const Ballast& ballast = params.ballast;
    if (!std::isfinite(free_kg) || free_kg < 0.0 || free_kg >= ballast.mass_kg) {
        return params;
    }
    // The fixed weights go from where the ballast sits to where they are
    // bolted: about the old centre of gravity only their term changes, then
    // the parallel axis theorem moves the sum to the new one.
    const double fixed_kg = ballast.mass_kg - free_kg;
    const double from_m = ballast_x_m(ballast, ballast.position);
    const double to_m = ballast_x_m(ballast, ballast.fixed_position);
    const double cg_m = params.cg_ahead_of_rear_axle_m;
    const double new_cg_m = cg_m + fixed_kg * (to_m - from_m) / params.mass_kg;
    const double about_old_cg =
        fixed_kg * ((to_m - cg_m) * (to_m - cg_m) - (from_m - cg_m) * (from_m - cg_m));
    const double shift = params.mass_kg * (new_cg_m - cg_m) * (new_cg_m - cg_m);
    Params out = params;
    out.cg_ahead_of_rear_axle_m = new_cg_m;
    out.pitch_inertia_kg_m2 = params.pitch_inertia_kg_m2 + about_old_cg - shift;
    out.yaw_inertia_kg_m2 = params.yaw_inertia_kg_m2 + about_old_cg - shift;
    out.ballast.mass_kg = free_kg;
    return out;
}

Params with_mass_moved(const Params& params, double mass_kg, double ahead_of_rear_axle_m) noexcept {
    if (mass_kg == 0.0) {
        return params;
    }
    // From the centre of gravity: about it only the moved mass's term
    // changes, then the parallel axis theorem moves the sum to the new one.
    const double cg_m = params.cg_ahead_of_rear_axle_m;
    const double arm_m = ahead_of_rear_axle_m - cg_m;
    const double new_cg_m = cg_m + (mass_kg * arm_m / params.mass_kg);
    const double about_old_cg = mass_kg * arm_m * arm_m;
    const double shift = params.mass_kg * (new_cg_m - cg_m) * (new_cg_m - cg_m);
    Params out = params;
    out.cg_ahead_of_rear_axle_m = new_cg_m;
    out.pitch_inertia_kg_m2 = params.pitch_inertia_kg_m2 + about_old_cg - shift;
    out.yaw_inertia_kg_m2 = params.yaw_inertia_kg_m2 + about_old_cg - shift;
    return out;
}

namespace {

// `params` with `moved_kg` of its mass moved from `from_m` to `to_m` ahead
// of the rear axle: about the old centre of gravity only the moved mass's
// term changes, then the parallel axis theorem.
Params with_mass_from(const Params& params, double moved_kg, double from_m, double to_m) noexcept {
    if (moved_kg <= 0.0) {
        return params;
    }
    const double cg_m = params.cg_ahead_of_rear_axle_m;
    const double new_cg_m = cg_m + (moved_kg * (to_m - from_m) / params.mass_kg);
    const double about_old_cg =
        moved_kg * (((to_m - cg_m) * (to_m - cg_m)) - ((from_m - cg_m) * (from_m - cg_m)));
    const double shift = params.mass_kg * (new_cg_m - cg_m) * (new_cg_m - cg_m);
    Params out = params;
    out.cg_ahead_of_rear_axle_m = new_cg_m;
    out.pitch_inertia_kg_m2 = params.pitch_inertia_kg_m2 + about_old_cg - shift;
    out.yaw_inertia_kg_m2 = params.yaw_inertia_kg_m2 + about_old_cg - shift;
    return out;
}

}  // namespace

Params with_tank(const Params& params, double mass_kg, double ahead_of_rear_axle_m) noexcept {
    // The fixed front weights first: at the tank's own place nothing moves.
    const double from_front_kg = std::clamp(mass_kg, 0.0, params.front_weight_kg);
    Params out = with_mass_from(params, from_front_kg, params.coolant_tank_ahead_of_rear_axle_m,
                                ahead_of_rear_axle_m);
    out.front_weight_kg = params.front_weight_kg - from_front_kg;
    const Ballast& ballast = params.ballast;
    const double from_weights_kg = std::clamp(mass_kg - from_front_kg, 0.0, ballast.mass_kg);
    out = with_mass_from(out, from_weights_kg, ballast_x_m(ballast, ballast.position),
                         ahead_of_rear_axle_m);
    out.ballast.mass_kg = ballast.mass_kg - from_weights_kg;
    return with_mass_moved(out, mass_kg - from_front_kg - from_weights_kg, ahead_of_rear_axle_m);
}

AxleLoads axle_loads_at_rest(const Params& params) noexcept {
    return axle_loads(params, State{});
}

double wheelie_bar_contact_pitch_rad(const Params& params) noexcept {
    // The tip's depth rises with the pitch up to the contact: bisect between
    // level, where it is clear of the ground, and the most the bar may
    // allow, where it is in.
    constexpr int kHalvings = 60;
    double clear_rad = 0.0;
    double in_rad = kMaxWheelieBarContactPitch_rad;
    for (int i = 0; i < kHalvings; ++i) {
        const double middle_rad = 0.5 * (clear_rad + in_rad);
        if (wheelie_bar(params, math::sin_cos(middle_rad), 0.0, {}).depth_m > 0.0) {
            in_rad = middle_rad;
        } else {
            clear_rad = middle_rad;
        }
    }
    return in_rad;
}

double rear_tires_rest_deflection_m(const Params& params) noexcept {
    // Without a spring (params not yet riding on their tires) the tires are
    // rigid.
    const double stiffness_n_per_m = params.rear_tires.stiffness_n_per_m;
    return stiffness_n_per_m > 0.0 ? rest_rear_n(params) / stiffness_n_per_m : 0.0;
}

double rear_axle_share(const Params& params) noexcept {
    return 1.0 - params.cg_ahead_of_rear_axle_m / params.wheelbase_m;
}

namespace {

Point hitch_offset(const Params& params, const SinCos& pitch) noexcept {
    return rotate(pitch, -params.hitch_behind_rear_axle_m,
                  params.hitch_height_m - measured_axle_height_m(params));
}

}  // namespace

Hitch hitch(const Params& params, const State& state) noexcept {
    const Point offset = hitch_offset(params, math::sin_cos(state.pitch_rad));
    const SinCos heading = math::sin_cos_any(state.heading_rad);
    // A point at (x, z) from the axle, turning nose-up at θ', moves at
    // (-z θ', x θ') relative to the axle; turning left at r, it moves
    // sideways at x r. Body-frame speeds, then turned into the world.
    const double forward_m_s = state.velocity_m_s - offset.z_m * state.pitch_rate_rad_s;
    const double side_m_s = state.lateral_velocity_m_s + offset.x_m * state.yaw_rate_rad_s;
    return {.x_m = state.position_m + offset.x_m * heading.cos,
            .y_m = state.lateral_position_m + offset.x_m * heading.sin,
            .z_m = axle_height_m(params, state) + offset.z_m,
            .velocity_x_m_s = forward_m_s * heading.cos - side_m_s * heading.sin,
            .velocity_y_m_s = forward_m_s * heading.sin + side_m_s * heading.cos,
            .velocity_z_m_s = offset.x_m * state.pitch_rate_rad_s - state.rear_sink_rate_m_s};
}

double front_ahead_m(const Params& params, const State& state) noexcept {
    return params.wheelbase_m * math::sin_cos(state.pitch_rad).cos;
}

double slope_force_n(const Params& params, const AxleLoads& loads, const Relief& relief) noexcept {
    return loads.rear_n * relief.rear.slope + loads.front_n * relief.front.slope +
           loads.wheelie_bar_n * under_the_bar(params, relief).slope;
}

AxleLoads axle_loads(const Params& params, const State& state, const Relief& relief) noexcept {
    const SinCos pitch = math::sin_cos(state.pitch_rad);
    const double sink_m = state.rear_sink_m;
    const double sink_rate_m_s = state.rear_sink_rate_m_s;
    const Penetration front = front_tires(params, pitch, sink_m, relief.front);
    return {
        .rear_n = contact_load(params.rear_tires, rear_tires(params, sink_m, relief.rear),
                               sink_rate_m_s, state.pitch_rate_rad_s)
                      .force_n,
        .front_n =
            contact_load(params.front_tires, front, sink_rate_m_s, state.pitch_rate_rad_s).force_n,
        .wheelie_bar_n =
            contact_load(params.wheelie_bar.contact,
                         wheelie_bar(params, pitch, sink_m, under_the_bar(params, relief)),
                         sink_rate_m_s, state.pitch_rate_rad_s)
                .force_n,
        .front_lifted = front.depth_m <= 0.0};
}

double rear_tires_deflection_m(const Params& params, const State& state,
                               const Rise& ground) noexcept {
    return std::max(rear_tires(params, state.rear_sink_m, ground).depth_m, 0.0);
}

Prediction predict(const State& state, const Params& params, double resisting_force_n, double dt_s,
                   double direction) noexcept {
    const double velocity_per_n = dt_s / params.mass_kg;
    const double cg_side_m_s =
        state.lateral_velocity_m_s + params.cg_ahead_of_rear_axle_m * state.yaw_rate_rad_s;
    return {.free_velocity_m_s = state.velocity_m_s - velocity_per_n * resisting_force_n +
                                 dt_s * cg_side_m_s * state.yaw_rate_rad_s,
            .velocity_per_n = velocity_per_n,
            .direction = direction};
}

void advance_lateral(State& state, const Params& params, const SideForces& forces,
                     double dt_s) noexcept {
    const double b_m = params.cg_ahead_of_rear_axle_m;
    // Yaw moments about the centre of gravity, left turn positive. The
    // hitch's pitch is left out: it moves the hitch by centimetres.
    const double moment_nm = forces.front_n * (params.wheelbase_m - b_m) - forces.rear_n * b_m -
                             forces.hitch_n * (b_m + params.hitch_behind_rear_axle_m) +
                             forces.yaw_moment_nm;
    const double side_n = forces.front_n + forces.rear_n + forces.hitch_n;
    const double cg_side_m_s = state.lateral_velocity_m_s + b_m * state.yaw_rate_rad_s;

    const double yaw_rate_rad_s =
        state.yaw_rate_rad_s + dt_s * moment_nm / params.yaw_inertia_kg_m2;
    const double next_cg_side_m_s =
        cg_side_m_s + dt_s * (side_n / params.mass_kg - state.velocity_m_s * state.yaw_rate_rad_s);
    state.yaw_rate_rad_s = yaw_rate_rad_s;
    state.lateral_velocity_m_s = next_cg_side_m_s - b_m * yaw_rate_rad_s;
    // Kept within ±π, where sin_cos_any() works.
    constexpr double kFullTurn_rad = 2.0 * std::numbers::pi;
    double heading_rad = state.heading_rad + yaw_rate_rad_s * dt_s;
    if (heading_rad > std::numbers::pi) {
        heading_rad -= kFullTurn_rad;
    } else if (heading_rad < -std::numbers::pi) {
        heading_rad += kFullTurn_rad;
    }
    state.heading_rad = heading_rad;
}

double end_velocity_m_s(const Prediction& prediction, double drive_force_n) noexcept {
    const double velocity_m_s =
        prediction.free_velocity_m_s + prediction.velocity_per_n * drive_force_n;
    return prediction.direction > 0.0 ? std::max(velocity_m_s, 0.0) : std::min(velocity_m_s, 0.0);
}

void advance(State& state, const Prediction& prediction, double drive_force_n,
             double dt_s) noexcept {
    const double velocity_m_s = end_velocity_m_s(prediction, drive_force_n);
    state.acceleration_m_s2 = (velocity_m_s - state.velocity_m_s) / dt_s;
    state.velocity_m_s = velocity_m_s;
    // Semi-implicit Euler: position advances with the new velocities.
    const SinCos heading = math::sin_cos_any(state.heading_rad);
    state.position_m +=
        (velocity_m_s * heading.cos - state.lateral_velocity_m_s * heading.sin) * dt_s;
    state.lateral_position_m +=
        (velocity_m_s * heading.sin + state.lateral_velocity_m_s * heading.cos) * dt_s;
}

void advance_pitch(State& state, const Params& params, double axle_torque_nm,
                   const Drawbar& drawbar, double front_rolling_resistance, double dt_s,
                   const Relief& relief) noexcept {
    const SinCos pitch = math::sin_cos(state.pitch_rad);
    const double mass_kg = params.mass_kg;
    const double b_m = params.cg_ahead_of_rear_axle_m;
    const double h_m = cg_above_axle_m(params);
    const Point cg = rotate(pitch, b_m, h_m);
    const Point hitch = hitch_offset(params, pitch);
    const double inertia_kg_m2 = params.pitch_inertia_kg_m2 + mass_kg * (b_m * b_m + h_m * h_m);

    const double sink_m = state.rear_sink_m;
    const double sink_rate_m_s = state.rear_sink_rate_m_s;
    const double pitch_rate_rad_s = state.pitch_rate_rad_s;
    const std::array contacts = {
        contact_load(params.rear_tires, rear_tires(params, sink_m, relief.rear), sink_rate_m_s,
                     pitch_rate_rad_s),
        contact_load(params.front_tires, front_tires(params, pitch, sink_m, relief.front),
                     sink_rate_m_s, pitch_rate_rad_s),
        contact_load(params.wheelie_bar.contact,
                     wheelie_bar(params, pitch, sink_m, under_the_bar(params, relief)),
                     sink_rate_m_s, pitch_rate_rad_s)};
    const ContactLoad& front = contacts[1];
    const ContactLoad& bar = contacts[2];

    // Generalized forces on the sink (down positive) and the pitch (nose-up
    // positive). A contact's force F pushes its point up, against the
    // depth: -F dδ/ds and -F dδ/dθ. Moment of a force (F_x, F_z) at (x, z)
    // from the axle: x F_z - z F_x; the drawbar pulls back (F_x = -pull) and
    // lifts (F_z = lift) at the hitch.
    double sink_force_n =
        weight_n(params) - drawbar.lift_n - mass_kg * pitch_rate_rad_s * pitch_rate_rad_s * cg.z_m;
    double moment_nm = axle_torque_nm + drawbar.pull_n * hitch.z_m + drawbar.lift_n * hitch.x_m -
                       weight_n(params) * cg.x_m + mass_kg * state.acceleration_m_s2 * cg.z_m;
    // Their derivatives in (s, θ) and (s', θ'), both ≤ 0 (negative
    // semi-definite): K = -Σ k J Jᵀ and C = -Σ c J Jᵀ with J = (dδ/ds, dδ/dθ).
    std::array<double, 3> stiffness{};  // ss, sθ, θθ
    std::array<double, 3> damping{};
    for (const ContactLoad& contact : contacts) {
        const double js = contact.p.per_m;
        const double jt = contact.p.per_rad_m;
        sink_force_n -= js * contact.force_n;
        moment_nm -= jt * contact.force_n;
        stiffness[0] -= contact.stiffness_n_per_m * js * js;
        stiffness[1] -= contact.stiffness_n_per_m * js * jt;
        stiffness[2] -= contact.stiffness_n_per_m * jt * jt;
        damping[0] -= contact.damping_n_s_per_m * js * js;
        damping[1] -= contact.damping_n_s_per_m * js * jt;
        damping[2] -= contact.damping_n_s_per_m * jt * jt;
    }
    if (state.velocity_m_s != 0.0) {
        // Rolling drag of the front tires and the bar acts against the
        // motion at the ground, below the axle: nose-down going forwards,
        // nose-up backwards. Like all rolling resistance it only acts while
        // moving.
        const double drag_n = front_rolling_resistance * front.force_n +
                              params.wheelie_bar.rolling_resistance_coefficient * bar.force_n;
        // Each at its own ground.
        const double raised_nm = front_rolling_resistance * front.force_n * relief.front.height_m +
                                 params.wheelie_bar.rolling_resistance_coefficient * bar.force_n *
                                     under_the_bar(params, relief).height_m;
        // On the pile the front tires can stand above the rear axle, which
        // turns the moment round.
        moment_nm -= std::copysign(1.0, state.velocity_m_s) *
                     (drag_n * axle_height_m(params, state) - raised_nm);
    }

    // Implicit midpoint on the linearized contacts, explicit in everything
    // else: with Δq = dt (v + v') / 2 for q = (s, θ) and the mass matrix
    //
    //   M = [ m        -m x_c ]
    //       [ -m x_c    I     ],
    //
    //   M (v' - v) / dt = Q + K Δq / 2 + C (v' - v) / 2,
    //
    // so (M / dt - K dt / 4 - C / 2) v' = (M / dt + K dt / 4 - C / 2) v + Q.
    // M is positive definite and K and C negative semi-definite: stable for
    // any contact stiffness, and unlike backward Euler it keeps a spring's
    // energy instead of damping it numerically.
    const double coupling_kg_m = -mass_kg * cg.x_m;
    const std::array<double, 3> mass{mass_kg, coupling_kg_m, inertia_kg_m2};
    std::array<double, 3> lhs{};
    std::array<double, 3> rhs{};
    for (std::size_t i = 0; i < lhs.size(); ++i) {
        lhs[i] = mass[i] / dt_s - 0.25 * stiffness[i] * dt_s - 0.5 * damping[i];
        rhs[i] = mass[i] / dt_s + 0.25 * stiffness[i] * dt_s - 0.5 * damping[i];
    }
    const double b_sink = rhs[0] * sink_rate_m_s + rhs[1] * pitch_rate_rad_s + sink_force_n;
    const double b_pitch = rhs[1] * sink_rate_m_s + rhs[2] * pitch_rate_rad_s + moment_nm;
    const double determinant = lhs[0] * lhs[2] - lhs[1] * lhs[1];
    const double next_sink_rate_m_s = (b_sink * lhs[2] - lhs[1] * b_pitch) / determinant;
    const double next_pitch_rate_rad_s = (lhs[0] * b_pitch - lhs[1] * b_sink) / determinant;

    state.rear_sink_rate_m_s = next_sink_rate_m_s;
    state.rear_sink_m += 0.5 * (sink_rate_m_s + next_sink_rate_m_s) * dt_s;
    state.pitch_rate_rad_s = next_pitch_rate_rad_s;
    // The bar holds pitch far inside sin_cos's range; the clamp only guards
    // it against absurd inputs.
    state.pitch_rad =
        std::clamp(state.pitch_rad + 0.5 * (pitch_rate_rad_s + next_pitch_rate_rad_s) * dt_s,
                   -math::kSinCosMaxAngle_rad, math::kSinCosMaxAngle_rad);
}

double stop_against(State& state, const Params& params, const Obstacle& obstacle) noexcept {
    const double b_m = params.cg_ahead_of_rear_axle_m;
    const SinCos heading = math::sin_cos_any(state.heading_rad);
    const double forward = obstacle.normal_x * heading.cos + obstacle.normal_y * heading.sin;
    const double left = obstacle.normal_y * heading.cos - obstacle.normal_x * heading.sin;
    // The spot from the centre of gravity, in the body frame.
    const double dx_m = obstacle.x_m - state.position_m;
    const double dy_m = obstacle.y_m - state.lateral_position_m;
    const double ahead_m = dx_m * heading.cos + dy_m * heading.sin - b_m;
    const double aside_m = dy_m * heading.cos - dx_m * heading.sin;
    const double arm_m = ahead_m * left - aside_m * forward;

    const double cg_side_m_s = state.lateral_velocity_m_s + b_m * state.yaw_rate_rad_s;
    const double apart_m_s =
        state.velocity_m_s * forward + cg_side_m_s * left + state.yaw_rate_rad_s * arm_m -
        (obstacle.velocity_x_m_s * obstacle.normal_x + obstacle.velocity_y_m_s * obstacle.normal_y);
    if (apart_m_s >= 0.0) {
        return 0.0;
    }
    const double impulse_n_s =
        -apart_m_s / (1.0 / params.mass_kg + arm_m * arm_m / params.yaw_inertia_kg_m2 +
                      obstacle.inverse_mass_per_kg);
    const double velocity_m_s = state.velocity_m_s + impulse_n_s * forward / params.mass_kg;
    // Exactly at rest where only rounding is left: a speed's sign says which
    // way the tractor rolls (vehicle::travel_direction).
    constexpr double kRounding_m_s = 1.0e-9;
    state.velocity_m_s = std::abs(velocity_m_s) < kRounding_m_s ? 0.0 : velocity_m_s;
    state.yaw_rate_rad_s += impulse_n_s * arm_m / params.yaw_inertia_kg_m2;
    state.lateral_velocity_m_s =
        cg_side_m_s + impulse_n_s * left / params.mass_kg - b_m * state.yaw_rate_rad_s;
    return impulse_n_s;
}

}  // namespace tp::chassis
