#pragma once

#include "tp/core/hash/fnv1a.hpp"

#include <cstdint>
#include <optional>

namespace tp::chassis {

/// A one-sided spring-damper ground contact: it pushes, never pulls.
struct Contact {
    double stiffness_n_per_m = 0.0;
    double damping_n_s_per_m = 0.0;
};

/// The bar behind the rear axle that catches the tractor in a wheelie. NTTO
/// requires one in the standard classes.
struct WheelieBar {
    /// Tip behind the rear axle [m].
    double behind_rear_axle_m = 0.0;
    /// Tip above the ground with the tractor level [m].
    double tip_height_m = 0.0;
    Contact contact;
    /// Drag of the skids or wheels at the tip per unit of load.
    double rolling_resistance_coefficient = 0.0;
};

/// Weights the puller moves along the tractor before a pull, from behind
/// the rear axle to the front weight bracket: more on the rear axle grips
/// harder but lifts the nose sooner. They are part of the tractor's mass,
/// and its centre of gravity and inertias are given with them where they
/// sit as built. Treated as a point mass at the centre of gravity's height
/// (it moves only along the tractor) and on its centre line.
struct Ballast {
    /// 0 for none [kg].
    double mass_kg = 0.0;
    /// Where the weights sit at their rearmost (position 0) and foremost
    /// (position 1), ahead of the rear axle; negative is behind it [m].
    double rear_ahead_of_rear_axle_m = 0.0;
    double front_ahead_of_rear_axle_m = 0.0;
    /// Where they sit as built, 0 (rearmost) to 1 (foremost).
    double position = 0.0;
    /// Where those not free to move are bolted (with_free_weight), 0
    /// (rearmost, a weight carrier by the hitch) to 1 (foremost, a farm
    /// tractor's front weights).
    double fixed_position = 0.0;
};

/// The tractor body: it moves along the track, pitches about the rear axle
/// and rides up and down on the rear tires.
///
/// Planar rigid body. The rear axle is the pitch pivot; pitch θ is positive
/// nose-up. It rides on the rear tires, one-sided springs and dampers under
/// it (the tractor has no suspension: the tires are its only give), so it
/// sinks as they carry more and rises as they carry less: s, how far it
/// sits below its height at rest, positive down. A softer tire (less
/// pressure) sits lower and gives more. Body points are given relative to
/// the ground with the tractor level, standing at rest on its rear tires
/// squashed by rear_tires_measured_deflection_m (as a tractor is measured);
/// the rear axle then sits that much below the tire's radius. Two more
/// one-sided contacts hold the body up: the front tires, below the front
/// axle, and the wheelie bar tip. The front tires are preloaded and the
/// rear tires squashed so that θ = 0, s = 0 is the balance at rest.
///
/// With the body's mass m on the axle, x_c and z_c the centre of gravity
/// from it (pitched), and I the pitch inertia about the axle, its vertical
/// motion and its moments about the axle (nose-up positive) are
///
///   m s'' - m x_c θ'' = m g - F_rear - F_front - F_bar - F_lift - m θ'² z_c
///   I θ'' - m x_c s'' = τ_axle + F_pull z_hitch(θ) + F_lift x_hitch(θ)
///                       - m g x_c + m a z_c + front tires + wheelie bar
///
/// with τ_axle the torque the gearbox puts on the rear axle (its reaction
/// lifts the nose) and m a the inertial load of the accelerating pivot. The
/// rear tires' force acts through the axle: it moves the body up and down
/// but does not pitch it.
///
/// The drawbar (the chain to the sled) pulls at the hitch along its own
/// line, so it can pull the hitch down or up as well as back; that also
/// shifts load between the rear tires and the contacts.
///
/// In the ground plane the body moves forward and sideways and turns
/// (yaws) as a rigid body, written in the body frame at the centre of
/// gravity: with u forward and v_cg sideways (to the left) at the centre of
/// gravity and r the yaw rate (positive turning left),
///
///   m (u' - v_cg r) = ΣF_x      m (v_cg' + u r) = ΣF_y      I_z r' = ΣM_z
///
/// Side forces act at the front axle (front tires), the rear axle (rear
/// tires) and the hitch (the chain); unequal pull of the left and right rear
/// tires adds a yaw moment. The state keeps the sideways speed at
/// the rear axle, v = v_cg - b r, which is what the rear tires feel.
///
/// Left out: the centre of gravity moving along x as the body pitches does
/// not feed back into the longitudinal motion; the body does not roll, so
/// side forces shift no load between left and right; pitch and yaw do not
/// couple; the rear tires' rolling radius does not change as they squash.
/// On a mound (Relief) the speed along the body stays the speed over the
/// flat, and a slope across the body does not push it sideways.

/// What protects the driver if the tractor rolls over: the class rules ask
/// for one (a farm cab in the standard classes, a roll bar or a roll cage
/// from Sport on). Its mass is in the chassis's; the simulation draws it.
enum class Protection : std::uint8_t {
    kCab,
    kRollBar,
};

struct Params {
    /// Whole tractor, wheels included [kg].
    double mass_kg = 0.0;
    double wheelbase_m = 0.0;
    /// Centre of gravity ahead of the rear axle, between the axles [m].
    double cg_ahead_of_rear_axle_m = 0.0;
    /// Centre of gravity above the ground [m].
    double cg_height_m = 0.0;
    /// Pitch inertia of the whole tractor about its centre of gravity [kg·m²].
    double pitch_inertia_kg_m2 = 0.0;
    /// Yaw inertia of the whole tractor about its centre of gravity [kg·m²].
    double yaw_inertia_kg_m2 = 0.0;
    /// The rear tire's radius, unloaded: the rear axle's height above the
    /// ground on tires that carry nothing [m].
    double rear_axle_height_m = 0.0;
    /// Between the left and right rear tires' centres [m].
    double rear_track_m = 0.0;
    /// Between the left and right front tires' centres [m].
    double front_track_m = 0.0;
    /// Drawbar hitch point above the ground [m].
    double hitch_height_m = 0.0;
    /// Drawbar hitch point behind the rear axle [m].
    double hitch_behind_rear_axle_m = 0.0;
    /// The lowest hole of an adjustable pulling hitch [m]: the puller sets
    /// the hitch before each pull from here up to hitch_height_m, the top
    /// hole (vehicle::Tuning). 0: a fixed hitch.
    double hitch_min_height_m = 0.0;
    /// Both front tires together, acting below the front axle.
    Contact front_tires;
    /// All rear tires together, acting below the rear axle: their carcasses'
    /// spring and damping (vehicle::Model sets them from the rear tire).
    Contact rear_tires;
    /// How far the rear tires are squashed with the tractor standing as its
    /// body points (cg_height_m, hitch_height_m, the wheelie bar's tip) are
    /// measured [m].
    double rear_tires_measured_deflection_m = 0.0;
    WheelieBar wheelie_bar;
    Ballast ballast;
    Protection protection = Protection::kCab;
    /// Where a water-cooled intercooler's tank sits, ahead of the rear axle
    /// (garage::Part::kCoolant): at the front, by the front weights [m].
    double coolant_tank_ahead_of_rear_axle_m = 0.0;
    /// Weights fixed at the tank's place (coolant_tank_ahead_of_rear_axle_m),
    /// part of mass_kg and of the centre of gravity as given: the tank takes
    /// their place first (with_tank), so it leaves the free weights alone [kg].
    double front_weight_kg = 0.0;
};

/// The wheelie bar must touch down before the tractor pitches this far
/// [rad]: 30°.
inline constexpr double kMaxWheelieBarContactPitch_rad = 0.523598775598298873077;

enum class ParamError : std::uint8_t {
    kNotFinite,
    kMassNotPositive,
    kWheelbaseNotPositive,
    kCgOutsideWheelbase,
    kCgHeightNotPositive,
    kPitchInertiaNotPositive,
    kYawInertiaNotPositive,
    kRearAxleHeightNotPositive,
    kRearTrackNotPositive,
    kFrontTrackNotPositive,
    kHitchHeightNegative,
    kHitchAheadOfRearAxle,
    /// hitch_min_height_m negative or above hitch_height_m.
    kHitchRangeInvalid,
    kFrontTireStiffnessNotPositive,
    kFrontTireDampingNegative,
    kRearTireStiffnessNotPositive,
    kRearTireDampingNegative,
    /// rear_tires_measured_deflection_m negative or not less than the rear
    /// axle's height, or the rear tires squashed that far at rest.
    kRearTireDeflectionOutOfRange,
    kWheelieBarNotBehindRearAxle,
    kWheelieBarTipNotAboveGround,
    kWheelieBarTooHigh,
    kWheelieBarStiffnessNotPositive,
    kWheelieBarDampingNegative,
    kWheelieBarRollingResistanceOutOfRange,
    /// Negative or not less than the tractor's mass, its positions not
    /// rear to front, its position outside [0, 1], or the centre of gravity
    /// leaving the wheelbase as the weights move.
    kBallastOutOfRange,
    /// Negative, with the free weights not less than the tractor's mass, or
    /// with no tank place (coolant_tank_ahead_of_rear_axle_m not > 0).
    kFrontWeightOutOfRange,
};

[[nodiscard]] std::optional<ParamError> validate(const Params& params) noexcept;

/// The tractor with its ballast moved to `position` (held to [0, 1]; a
/// position that is not finite, NaN or ±inf, leaves it where it was built): the
/// centre of gravity moves by the ballast's share of the mass, and the
/// pitch and yaw inertias follow (parallel axes). The ballast as built
/// gives `params` unchanged, bit for bit.
[[nodiscard]] Params with_ballast_at(const Params& params, double position) noexcept;

/// The tractor with only `free_kg` of its weights free to move: the rest
/// is fixed where Ballast::fixed_position puts them (at their rearmost
/// place by default), the whole mass the same. The centre of gravity moves
/// towards where the fixed weights sit and the pitch and yaw inertias
/// follow (parallel axes; the
/// weights as a point at the centre of gravity's height). All its weights
/// free gives `params` unchanged, bit for bit; so does a mass that is not
/// finite, below 0, or more than the weights it has.
[[nodiscard]] Params with_free_weight(const Params& params, double free_kg) noexcept;

/// The tractor with `mass_kg` of its own mass moved from its centre of
/// gravity to `ahead_of_rear_axle_m`, fixed there (a tank of water at the
/// front, in place of as much built-in weight: the whole mass the same).
/// The centre of gravity and the inertias follow (parallel axes; a point
/// at the centre of gravity's height). 0 gives `params` unchanged.
[[nodiscard]] Params with_mass_moved(const Params& params, double mass_kg,
                                     double ahead_of_rear_axle_m) noexcept;

/// The tractor with a tank of `mass_kg` fixed at `ahead_of_rear_axle_m`, in
/// place of as much of its fixed front weights (Params::front_weight_kg,
/// from the tank's place), then of its free weights (Ballast, from where
/// they sit as built; with_free_weight first), and of its own mass at its
/// centre of gravity for what neither covers: the whole mass the same, the
/// weights it replaces that much less.
[[nodiscard]] Params with_tank(const Params& params, double mass_kg,
                               double ahead_of_rear_axle_m) noexcept;

/// The pitch at which the wheelie bar's tip touches the ground [rad]: how
/// far the nose may come up before it stands on the bar. Within
/// kMaxWheelieBarContactPitch_rad for valid params (found by bisection, the
/// same bits on every platform); for a game showing how high the nose is,
/// not for the step.
[[nodiscard]] double wheelie_bar_contact_pitch_rad(const Params& params) noexcept;

/// How far the rear tires are squashed at rest, the tractor level and
/// nothing on the drawbar: its weight on the rear axle on their spring [m].
[[nodiscard]] double rear_tires_rest_deflection_m(const Params& params) noexcept;

/// The share of the tractor's weight on the rear axle at rest, 0 to 1:
/// from the centre of gravity alone, as a setup screen shows it (the front
/// tires' spring and the hitch do not enter).
[[nodiscard]] double rear_axle_share(const Params& params) noexcept;

/// Positions are in the world: x along the track from where the rear axle
/// started, y to its left. Speeds are in the body frame.
struct State {
    /// Rear axle along the track [m].
    double position_m = 0.0;
    /// Forward speed [m/s].
    double velocity_m_s = 0.0;
    /// Over the last step; feeds the pitch moment and the rear axle load.
    double acceleration_m_s2 = 0.0;
    double pitch_rad = 0.0;
    double pitch_rate_rad_s = 0.0;
    /// How far the rear axle sits below its height at rest, the rear tires
    /// squashed that much more than at rest [m]; positive down.
    double rear_sink_m = 0.0;
    /// [m/s], positive down.
    double rear_sink_rate_m_s = 0.0;
    /// Rear axle to the left of the track's centre line [m].
    double lateral_position_m = 0.0;
    /// Body x from the track's direction, positive turned left [rad].
    double heading_rad = 0.0;
    /// Sideways speed of the rear axle, to the left [m/s].
    double lateral_velocity_m_s = 0.0;
    /// Positive turning left [rad/s].
    double yaw_rate_rad_s = 0.0;
};

/// What the drawbar puts on the tractor at the hitch [N].
struct Drawbar {
    /// Backward: the pull the tractor works against.
    double pull_n = 0.0;
    /// Upward; negative when the drawbar runs down from the hitch.
    double lift_n = 0.0;
    /// To the tractor's left, in the body frame.
    double side_n = 0.0;
};

/// The hitch point in the world: x along the track from where the rear axle
/// started, y to its left, z above the ground [m, m/s].
struct Hitch {
    double x_m = 0.0;
    double y_m = 0.0;
    double z_m = 0.0;
    double velocity_x_m_s = 0.0;
    double velocity_y_m_s = 0.0;
    double velocity_z_m_s = 0.0;
};

/// Where the hitch is and how it moves, with the body's pitch and how low
/// it rides on the rear tires. The rear axle is at `state.position_m`.
[[nodiscard]] Hitch hitch(const Params& params, const State& state) noexcept;

/// The ground's vertical forces on the tractor [N].
struct AxleLoads {
    double rear_n = 0.0;
    double front_n = 0.0;
    double wheelie_bar_n = 0.0;
    /// The front tires are off the ground.
    bool front_lifted = false;
};

/// Raised ground under one of the body's contacts.
struct Rise {
    /// Above the flat ground [m].
    double height_m = 0.0;
    /// How much it rises per metre forward along the body.
    double slope = 0.0;
    /// How fast it rises under the contact as the body moves over it [m/s].
    double rate_m_s = 0.0;
};

/// The ground under the body where it is not flat (a mound it drives over):
/// under the rear tires and the front tires. The sink and the pitch stay as
/// on the flat: a tractor on a mound has sunk less than nothing, by the
/// mound's height.
///
/// Simplified: the wheelie bar meets the line of the ground through both
/// axles' tires, drawn on behind. So it catches a wheelie on a slope as on
/// the flat, but digs through a mound's foot or crest instead of standing
/// on it with the driven wheels in the air, as a bar this low would.
struct Relief {
    Rise rear;
    Rise front;
};

/// How far the front axle stands ahead of the rear axle over the ground
/// [m]: closer with the body pitched.
[[nodiscard]] double front_ahead_m(const Params& params, const State& state) noexcept;

/// Loads at the start of a step, from the state: each contact's spring and
/// damper force, the rear tires' included.
[[nodiscard]] AxleLoads axle_loads(const Params& params, const State& state,
                                   const Relief& relief = {}) noexcept;

/// What sloping ground holds the body back with (negative: pushes it on)
/// [N]: it carries the loads square to itself, so each leans back by its
/// slope. The work it takes to climb.
[[nodiscard]] double slope_force_n(const Params& params, const AxleLoads& loads,
                                   const Relief& relief) noexcept;

/// How far the rear tires are squashed now: at rest and the sink (one-sided:
/// 0 in the air) [m].
[[nodiscard]] double rear_tires_deflection_m(const Params& params, const State& state,
                                             const Rise& ground = {}) noexcept;

/// The loads with the tractor standing level, at rest, nothing on the
/// drawbar: what each axle carries of the weight.
[[nodiscard]] AxleLoads axle_loads_at_rest(const Params& params) noexcept;

/// Speed at the end of a step as a line in the drive force: free + k · F.
struct Prediction {
    double free_velocity_m_s = 0.0;
    double velocity_per_n = 0.0;
    /// The way the body travels: 1 forwards, -1 backwards (in reverse).
    double direction = 1.0;
};

/// `resisting_force_n` opposes forward motion (drawbar pull, rolling
/// resistance; negative against a body travelling backwards). It can hold
/// the body at rest but never push it against `direction`. A turning
/// body's sideways motion adds v_cg r.
[[nodiscard]] Prediction predict(const State& state, const Params& params, double resisting_force_n,
                                 double dt_s, double direction = 1.0) noexcept;

/// Forward speed at the end of the step under `drive_force_n`, as advance()
/// sets it: the resistance holds the body at rest but never pushes it
/// against its direction of travel.
[[nodiscard]] double end_velocity_m_s(const Prediction& prediction, double drive_force_n) noexcept;

/// Side forces on the body, to its left [N], and the yaw moment of forces
/// along it.
struct SideForces {
    /// Front tires, at the front axle.
    double front_n = 0.0;
    /// Rear tires, at the rear axle.
    double rear_n = 0.0;
    /// The drawbar, at the hitch.
    double hitch_n = 0.0;
    /// From forces along the body that differ left and right, turning left
    /// positive [N·m].
    double yaw_moment_nm = 0.0;
};

/// Sideways motion and yaw over the step, semi-implicit Euler: the forces
/// are this step's, the speeds advance first and the heading follows with
/// the new yaw rate. Comes before advance(), which moves the body along its
/// new heading.
void advance_lateral(State& state, const Params& params, const SideForces& forces,
                     double dt_s) noexcept;

/// Forward speed over the step, then position: the rear axle moves with its
/// new forward and sideways speeds along the heading.
void advance(State& state, const Prediction& prediction, double drive_force_n,
             double dt_s) noexcept;

/// Pitch and the rear axle's sink over the step, after advance() has set
/// this step's acceleration. The contacts are linearized and integrated
/// with the implicit midpoint rule: stable however stiff the wheelie bar,
/// and free of the numerical damping backward Euler would add to the
/// tires' bounce.
/// `front_rolling_resistance` is the front tires' motion resistance per unit
/// of load on today's ground (see tire::towed_rolling_resistance).
void advance_pitch(State& state, const Params& params, double axle_torque_nm,
                   const Drawbar& drawbar, double front_rolling_resistance, double dt_s,
                   const Relief& relief = {}) noexcept;

/// Something solid the body has run into: the way out (a unit vector in the
/// world), where they touch and how fast that spot of the obstacle moves,
/// and how lightly it gives way: 0 for a wall, 1/m for a free mass [1/kg].
struct Obstacle {
    double normal_x = 0.0;
    double normal_y = 0.0;
    double x_m = 0.0;
    double y_m = 0.0;
    double velocity_x_m_s = 0.0;
    double velocity_y_m_s = 0.0;
    double inverse_mass_per_kg = 0.0;
};

/// The body stops against `obstacle` as a rigid body without a bounce: what
/// speed the spot that touches has into it is gone after an impulse there,
/// square to the obstacle, which also turns the body when it hits off its
/// centre of gravity. Along the obstacle it slides on freely (no friction).
/// Returns the impulse [N·s], 0 for a body already moving away.
double stop_against(State& state, const Params& params, const Obstacle& obstacle) noexcept;

constexpr void hash_append(hash::Fnv1a& hash, const State& state) noexcept {
    hash.add(state.position_m);
    hash.add(state.velocity_m_s);
    hash.add(state.acceleration_m_s2);
    hash.add(state.pitch_rad);
    hash.add(state.pitch_rate_rad_s);
    hash.add(state.rear_sink_m);
    hash.add(state.rear_sink_rate_m_s);
    hash.add(state.lateral_position_m);
    hash.add(state.heading_rad);
    hash.add(state.lateral_velocity_m_s);
    hash.add(state.yaw_rate_rad_s);
}

}  // namespace tp::chassis
