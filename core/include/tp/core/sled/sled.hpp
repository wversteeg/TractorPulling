#pragma once

#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/soil/soil.hpp"
#include "tp/core/terrain/terrain.hpp"
#include "tp/core/tire/tire.hpp"

#include <cstdint>
#include <optional>

namespace tp::sled {

/// The chain (or drawbar) between the tractor's hitch and the sled's hook:
/// a one-sided spring-damper that pulls only when taut.
struct Chain {
    double length_m = 0.0;
    /// Chain, shackles and hitch together [N/m].
    double stiffness_n_per_m = 0.0;
    double damping_n_s_per_m = 0.0;
};

/// Blades under the pan that cut grooves in the track. Each cuts with a
/// force that grows with the soil's strength and the groove's cross-section
/// (width × depth), so knives bite hardest on a firm track. They cut while
/// the pan carries load.
struct Knives {
    int count = 0;
    double depth_m = 0.0;
    /// One knife's cutting width [m].
    double width_m = 0.0;
};

/// The sled's outline from above, which a tractor stops against: from the
/// faces of the rubber fenders either side of the hook, this far behind it,
/// where one backing up stops with its rear tires (turn::fender_stop_m), to
/// its rear, this far behind the hook, this wide across [m]. No length: a
/// sled a tractor drives through.
struct Body {
    double front_behind_hook_m = 0.0;
    double length_m = 0.0;
    double width_m = 0.0;
};

/// Soil the tractor's rear tires throw back piles up in front of the pan,
/// which has to push it along: a berm. It grows with what the tires throw
/// (more when they spin, even with the sled standing still) and spills off
/// to the sides as the sled moves, so over a pull it builds up and then
/// levels off.
struct Berm {
    /// Share of the thrown soil that lands in front of the pan.
    double collected_share = 0.0;
    /// Sled travel over which the berm spills off its own size [m].
    double spill_distance_m = 0.0;
    /// Pushing it costs this times its weight (soil sliding on soil).
    double friction_coefficient = 0.0;
};

/// The weight box's gearbox: the sled operator chooses the sled travel by
/// which the box reaches its end, from first_m in steps of step_m, one of
/// `gears` settings (a Dutch sled's: 75, 80, 85 or 90 m). No gears: a sled
/// without a gearbox, whose box may take any travel.
struct BoxGearbox {
    double first_m = 0.0;
    double step_m = 0.0;
    int gears = 0;
};

inline constexpr int kMaxBoxGears = 16;

/// Sled travel over which the pan's back drops once tripped: the
/// hydraulics let go at once; a short ramp keeps the step stable [m].
inline constexpr double kPanDrop_m = 1.0;

inline constexpr int kMaxKnives = 24;
/// Knives deeper than this would dig the pan in: a data error [m].
inline constexpr double kMaxKnifeDepth_m = 0.15;
/// How much deeper a heavier step sets the knives once the box is full and
/// every knife is in (heavier()) [m].
inline constexpr double kDeeperKnivesStep_m = 0.01;

/// A change to the sled's setting, as the sled operator makes it between
/// pulls: each field is added (negative makes the sled lighter, or the
/// push-down later for pushdown_earlier_m). After a test pull operators
/// prefer knives and push-down; the box takes longer to change.
struct Adjustment {
    double box_mass_kg = 0.0;
    int knives = 0;
    double knife_depth_m = 0.0;
    /// Moves the push-down this much earlier [m].
    double pushdown_earlier_m = 0.0;
};

/// Simplified: every sled's pan is taken as this wide either side of its
/// middle where it meets the track's hard and weak spots (the sleds' data
/// give its area, not its width) [m].
inline constexpr double kPanHalfWidth_m = 1.0;

/// A transfer sled: a frame on rear wheels with a pan (a steel plate) at the
/// front that drags on the track, and a weight box that moves forward as the
/// sled advances. Lengths along the sled are measured forward from the rear
/// wheels' contact.
///
/// The sled is two bodies, quasi-statically (neither pitches): the pan,
/// with the front and the hook on it, and the frame with the weight box,
/// which stands on the rear wheels and on a pivot in the pan's middle.
/// The chain pulls the pan; the pan tows the frame through the pivot. The
/// frame's weights and the box are shared between the wheels and the
/// pivot by their levers, and the frame's own drag (its wheels' rolling),
/// pulled at the pivot's height, tips it a little onto the pan. The
/// chain's vertical part lifts or presses the pan itself, one for one,
/// leaving the wheels' load as it was; its pull along the track acts on
/// the pan alone.
///
/// The push-down's cylinders stand between the frame and the pan's back:
/// pressing, they lift the frame off its wheels onto the pan.
///
/// Simplified: the pan lies flat on the track. The chain's upward pull at
/// the hook lightens it, but does not tip its front up: with these
/// classes' tractors a real sled's pan stays down.
///
/// Until the push-down engages, the cylinders may hold the pan's back up,
/// its front on the track, putting a share of its load on the wheels: the
/// sled starts lighter. As the push-down engages the pan drops.
///
/// As the box moves forward, more weight goes onto the pan, which
/// drags far harder than the wheels roll. At a set distance the push-down
/// engages: over a short ramp it presses the pan down and takes the weight
/// off the wheels, until the pan carries its set share of the sled (all of
/// it, or less: a sled set so its pan carries half of its weight at most
/// leaves the strongest tractors room to go on, so a field spreads out
/// instead of all stopping at the push-down as at a wall).
///
/// On soil the pan sinks in until the ground carries its pressure, and
/// pushes soil ahead of it: the softer the track for the pan's pressure p,
/// the harder it drags. Its friction coefficient becomes
///
///   μ = μ_pan (1 + plough · p / CI)
///
/// with CI the soil's cone index. Knives under the pan cut grooves on top
/// of that, and throw the soil they cut up to the sled's speed: the one
/// drag that grows with speed (as its square), so a fast tractor pays for
/// its speed. The rear wheels roll as towed tires (Brixius), sinking further
/// into softer ground.
///
/// Sideways the sled is a trailer on the chain: it moves and turns (yaws)
/// in the ground plane under the chain's pull at the hook, its rear wheels'
/// side grip (tire::Cornering) and the pan's friction. Sliding friction
/// acts against the pan's sliding direction, so while the sled slides
/// forward, a sideways speed v turns only a share v / √(u² + v²) of the
/// pan's drag against it: a sliding sled swings sideways easily (the
/// dog-tail), one at rest holds. The weight box moves the centre of gravity
/// and the yaw inertia as it travels.
struct Params {
    /// Sled without the weight box [kg].
    double frame_mass_kg = 0.0;
    double frame_cg_ahead_of_wheels_m = 0.0;
    /// The frame's yaw inertia about its own centre of gravity; the box
    /// adds its own as a point mass [kg·m²].
    double frame_yaw_inertia_kg_m2 = 0.0;
    /// Centre of the pan's contact with the track, and the pivot over it
    /// on which the frame stands [m].
    double pan_ahead_of_wheels_m = 0.0;
    /// The pan with the front on it: part of frame_mass_kg, at its middle
    /// [kg].
    double pan_mass_kg = 0.0;
    /// The pan's length along the track [m]: it reaches back from the
    /// pivot by half of it, where the cylinders press.
    double pan_length_m = 0.0;
    /// The pivot's height over the track, where the pan tows the frame [m].
    double pivot_height_m = 0.0;
    /// The push-down's cylinders, between the frame and the pan's back:
    /// on the pan, behind the pivot [m].
    double cylinders_ahead_of_wheels_m = 0.0;
    double hook_ahead_of_wheels_m = 0.0;
    double hook_height_m = 0.0;
    double box_mass_kg = 0.0;
    /// What the weight box holds at most: the sled operator sets the
    /// class's weight within it, and may change it between qualifying and
    /// the pull-off [kg].
    double box_max_mass_kg = 0.0;
    double box_start_ahead_of_wheels_m = 0.0;
    double box_end_ahead_of_wheels_m = 0.0;
    /// Sled travel over which the box moves from start to end: one of the
    /// gearbox's settings, where it has one [m].
    double box_travel_distance_m = 0.0;
    BoxGearbox box_gearbox;
    /// Sled travel at which the push-down starts to engage [m]; set per
    /// event from the test pull and the track's state.
    double pushdown_start_m = 0.0;
    /// As on a real sled, the arm that kicks the box's drive out at the end
    /// of its travel switches the push-down on: then pushdown_start_m is
    /// the box's travel, and the operator moves the push-down by the box
    /// gear (a change to the push-down takes the nearest gear at or before
    /// it, which moves the pan's trip too).
    bool pushdown_at_box_end = false;
    /// Further travel until it is fully engaged [m].
    double pushdown_ramp_m = 0.0;
    /// The most of the sled's weight the push-down puts on the pan, fully
    /// engaged: 1 lifts the wheels off; less leaves them that share. The
    /// box over the pan may put more there by itself.
    double pushdown_most_pan_share = 1.0;
    /// Until the push-down engages the cylinders hold the pan's back up,
    /// its front on the track: this share of the pan's load stays on the
    /// wheels, which roll far more easily, and the start is lighter. As the
    /// push-down engages the pan drops onto the track ("de sleepvoet
    /// valt"). 0 holds nothing.
    double pan_held_share = 0.0;
    /// Where the box trips the cylinders' hold, a share of its travel from
    /// its start: a bolt under the box opens the hydraulics as it passes,
    /// and the pan's back drops onto the track over kPanDrop_m of travel.
    /// The point is fixed on the sled, so the box gear sets where on the
    /// track the pan drops. 0: no trip, the pan drops with the push-down.
    double pan_trip_share = 0.0;
    /// Knives the push-down's cylinders press into the track as it comes
    /// on, cutting in proportion to how far it is engaged, on top of the
    /// fixed knives. None by default.
    Knives pushdown_knives;
    /// At rest the sled holds against this many times what it drags moving
    /// with the chain pulling as it pulls now (static friction: its wheels
    /// sunk in, its pan settled in the soil), every time it starts from a
    /// standstill. The chain's upward pull at the hook unloads the pan as
    /// it does moving, and soft ground, where the pan ploughs and the wheels
    /// sink, holds it harder. 1: no more than moving; at least 1.
    double breakaway_ratio = 1.0;
    /// Sliding friction of the steel pan on a firm track.
    double pan_friction_coefficient = 0.0;
    /// The pan's contact with the track [m²].
    double pan_area_m2 = 0.0;
    /// How much harder the pan drags per unit of its pressure over the
    /// soil's strength.
    double pan_plough_coefficient = 0.0;
    Knives knives;
    Berm berm;
    tire::Size wheel;
    /// Side grip of one rear wheel.
    tire::Cornering wheel_cornering;
    int wheel_count = 2;
    /// One rear wheel's own rolling losses per unit of load, on top of its
    /// sinking in (1/Bn): hard-pumped sled tires lose less than a
    /// tractor's soft ones (tire::towed_rolling_resistance).
    double wheel_rolling_losses = 0.0;
    Chain chain;
    /// One pull-off step, about 5 m of pull on this class's sled; a pull-off
    /// may take several.
    Adjustment pull_off_step;
    Body body;
};

enum class ParamError : std::uint8_t {
    kNotFinite,
    kFrameMassNotPositive,
    kYawInertiaNotPositive,
    kBoxMassNegative,
    /// The box holds more than its maximum.
    kBoxOverMax,
    kPanNotAheadOfWheels,
    /// The pan is not part of the frame's mass (0 to frame_mass_kg), its
    /// length is not positive or reaches back past the wheels, or the
    /// pivot is below the track.
    kPanInvalid,
    /// The push-down's cylinders are not on the pan behind the pivot.
    kCylindersInvalid,
    kFrameCgOutsideSled,
    kBoxOutsideSled,
    /// The box starts so far behind the wheels that the sled's centre of
    /// gravity is behind them: it would sit on its tail.
    kSledTipsBack,
    kBoxTravelNotPositive,
    /// The gearbox's first setting or step is not positive, or it has
    /// more than kMaxBoxGears gears.
    kBoxGearboxInvalid,
    /// The box's travel is not one of the gearbox's settings.
    kBoxTravelNotAGear,
    kHookInvalid,
    kPushdownStartNegative,
    /// A push-down at the box's end that does not start at its travel.
    kPushdownNotAtBoxEnd,
    kPushdownRampNotPositive,
    /// The push-down's share of the sled on the pan is not in (0, 1].
    kPushdownShareOutOfRange,
    /// The share of the pan's load held up until the push-down is not in
    /// [0, 1).
    kPanHeldShareOutOfRange,
    /// The trip's share of the box's travel is not in [0, 1], or a trip is
    /// set on a sled that holds none of the pan up.
    kPanTripShareOutOfRange,
    /// The breakaway ratio below 1.
    kBreakawayOutOfRange,
    kPanFrictionOutOfRange,
    kPanAreaNotPositive,
    kPanPloughNegative,
    kKnivesOutOfRange,
    kBermOutOfRange,
    kWheel,
    kWheelCornering,
    kWheelCountOutOfRange,
    kWheelLossesOutOfRange,
    kChainInvalid,
    /// The pull-off step would not make the sled heavier.
    kPullOffStepNotHeavier,
    kBodyInvalid,
};

inline constexpr int kMaxWheels = 8;
/// A tire losing more than this share of its load rolling, on hard ground,
/// is a data error.
inline constexpr double kMaxWheelRollingLosses = 0.2;

[[nodiscard]] std::optional<ParamError> validate(const Params& params) noexcept;

/// What the day's track changes about a class's sled: the sled operator
/// keeps the class's sled but may set the push-down, and the weight box's
/// gear (the travel by which it reaches its end), for the track's state.
/// Unset keeps the sled's value.
struct Conditions {
    std::optional<double> pushdown_start_m;
    std::optional<double> box_travel_distance_m;
};

/// A sled whose push-down comes on at the box's end, with its push-down
/// moved to `start_m`: the box takes the gear that reaches its end there or
/// before (the first gear at the earliest). Other sleds just move it.
[[nodiscard]] Params with_pushdown_at(const Params& params, double start_m) noexcept;

/// The sled with the day's conditions applied.
[[nodiscard]] Params with_conditions(const Params& params, const Conditions& conditions) noexcept;

/// Positions are in the world: x along the track, y to the left of its
/// centre line. Speeds are in the sled's own frame.
struct State {
    /// Rear wheels' contact along the track [m].
    double position_m = 0.0;
    /// Forward speed [m/s].
    double velocity_m_s = 0.0;
    /// Travelled along the sled's heading since the start: drives the box
    /// and the push-down. Not track x: a sled that weaves travels further
    /// than it pulls down the track [m].
    double distance_m = 0.0;
    /// Soil piled up in front of the pan [kg].
    double berm_kg = 0.0;
    /// Rear wheels' contact to the left of the centre line [m].
    double lateral_position_m = 0.0;
    /// The sled's x from the track's direction, positive turned left [rad].
    double heading_rad = 0.0;
    /// Sideways speed of the rear wheels' contact, to the left [m/s].
    double lateral_velocity_m_s = 0.0;
    /// Positive turning left [rad/s].
    double yaw_rate_rad_s = 0.0;
    /// Sideways deflection of each rear wheel's contact patch [m].
    double wheel_side_deflection_m = 0.0;
};

/// What the chain puts on the sled at the hook, in the sled's frame [N].
struct HookForce {
    double forward_n = 0.0;
    /// Negative when the chain runs up from the hook to the tractor's hitch.
    double up_n = 0.0;
    /// To the sled's left.
    double side_n = 0.0;
};

/// The hook in the world and how it moves [m, m/s].
struct Hook {
    double x_m = 0.0;
    double y_m = 0.0;
    double z_m = 0.0;
    double velocity_x_m_s = 0.0;
    double velocity_y_m_s = 0.0;
};

[[nodiscard]] Hook hook(const Params& params, const State& state) noexcept;

/// The ground under the pan and under the rear wheels, some metres apart.
struct Ground {
    soil::Surface pan;
    soil::Surface wheels;
};

struct Loads {
    /// The track's vertical forces on the pan and the rear wheels [N].
    double pan_n = 0.0;
    double wheels_n = 0.0;
    /// The frame's weight on the pivot (negative: the pivot holds the frame
    /// down) and the push-down's cylinders' force between frame and pan
    /// [N].
    double pivot_n = 0.0;
    double cylinders_n = 0.0;
    double box_ahead_of_wheels_m = 0.0;
    /// 0 off to 1 fully engaged.
    double pushdown = 0.0;
    /// How far the cylinders hold the pan's back up: 1 held up (its fixed
    /// knives out of the track), 0 down on the track (dropped, pressed
    /// down by the push-down, or never held).
    double pan_back_up = 0.0;
    /// The pan's friction coefficient with ploughing.
    double pan_friction = 0.0;
    /// All knives' cutting force [N].
    double knives_n = 0.0;
    /// Throwing the soil the knives cut out of their grooves up to the
    /// sled's speed: grows with its square, nothing at rest [N].
    double knives_throwing_n = 0.0;
    /// Pushing the berm [N].
    double berm_n = 0.0;
    /// Pan friction, knives (cutting and throwing), the berm and wheel
    /// rolling resistance, at rest Params::breakaway_ratio times that; it holds the sled at rest
    /// but never pushes it back [N].
    double resistance_n = 0.0;
};

[[nodiscard]] double total_mass_kg(const Params& params) noexcept;

/// The sled after `adjustment`, applied `times` over. Box mass (up to its
/// maximum), knife count
/// and depth and the push-down stay within what validate() accepts; a box
/// made heavier behind the wheels starts no further back than the sled
/// balances on them.
[[nodiscard]] Params adjusted(const Params& params, const Adjustment& adjustment,
                              int times = 1) noexcept;

/// The pull-off sled, `steps` pull-off steps heavier, one after the other:
/// the same as a call for each (the push-down's box gear and the box's
/// balance are settled at every step). Once a step changes nothing any
/// more (the box full and every knife in), it sets the knives
/// kDeeperKnivesStep_m deeper instead, up to kMaxKnifeDepth_m. Negative
/// `steps` take the step's own changes off again, not that extra depth.
[[nodiscard]] Params heavier(const Params& params, int steps = 1) noexcept;

/// Loads for the sled's travel so far and the chain's force on the hook, on
/// `ground`.
[[nodiscard]] Loads loads(const Params& params, const State& state, const HookForce& hook,
                          const Ground& ground) noexcept;

/// Speed at the end of a step as a line in the chain's forward pull.
struct Prediction {
    double free_velocity_m_s = 0.0;
    double velocity_per_n = 0.0;
};

/// A turning sled's sideways motion feeds its forward speed (v_cg r).
[[nodiscard]] Prediction predict(const State& state, const Params& params, double resistance_n,
                                 double dt_s) noexcept;

/// Sideways motion and yaw over the step, before advance(): the hook's
/// side pull, the rear wheels' side grip on `wheel_ground` and the pan's
/// sliding friction (implicit, so it holds a sled at rest without
/// stiffness trouble), with the loads of this step.
void advance_lateral(State& state, const Params& params, const Loads& loads, double hook_side_n,
                     const soil::Surface& wheel_ground, double dt_s) noexcept;

/// Forward speed over the step, then position along the heading.
void advance(State& state, const Prediction& prediction, double forward_n, double dt_s) noexcept;

/// The berm over a step, after advance(): soil the tractor threw back
/// [m³/s] lands in front of the pan, and the berm spills by the distance
/// the sled moved. Implicit in the spill, so it never goes negative.
void collect(State& state, const Params& params, double thrown_soil_m3_s, double dt_s) noexcept;

/// How fast the sled drives itself back to its start after a pull, on its
/// own engine [m/s].
inline constexpr double kDriveBack_m_s = 2.0;

/// A heap of loose soil on the track: the berm, in front of the pan while
/// the sled pushes it, and left lying there once the sled drives back.
struct Heap {
    double mass_kg = 0.0;
    /// Its middle, x along the track and y to the left [m].
    double x_m = 0.0;
    double y_m = 0.0;
    /// The way the sled that pushed it stood.
    math::SinCos heading{.sin = 0.0, .cos = 1.0};
};

/// The berm where the sled has it now, its foot no further ahead of the
/// sled's front than kHeapFoot_m.
[[nodiscard]] Heap heap(const Params& params, const State& state) noexcept;

/// Loose soil under a tire packs: a heap is this share of its loose volume
/// once driven over (loose soil against the packed track's about
/// 2000 kg/m³).
inline constexpr double kPackedShare = 0.75;
/// The tires press a heap out to flanks of one in this many.
inline constexpr double kHeapFlank = 3.0;
/// How far ahead of the sled's front the heap's foot lies at most [m]: the
/// pan pushed it up behind the rear tires, which keep it off where they run
/// (their axle about 1.6 m ahead as a pull stops). A big heap lies further
/// back, under the pan, so it does not lift a tractor that has just stopped,
/// only one that backs up onto it.
inline constexpr double kHeapFoot_m = 1.5;

/// The heap as a tire driving over it feels it: packed to kPackedShare and
/// pressed out to its flanks, across the sled's width, where it lies.
[[nodiscard]] terrain::Mound mound(const Params& params, const Heap& heap) noexcept;

/// How fast the operator runs the weight box back along the rails after a
/// pull, the sled standing, before it drives back [m/s].
inline constexpr double kBoxBack_m_s = 0.75;

/// The sled after a pull, the chain off: the operator runs the weight box
/// back to its start at kBoxBack_m_s, the sled standing, so it drives back
/// light (the push-down eases off with the box, and at once past where the
/// box stops); then it drives
/// itself back, the pan lifted off its berm (it has none any more: where it
/// lay is the caller's to keep, see heap()), straight towards its start at `start_x_m`, `start_y_m`
/// across the track, at kDriveBack_m_s. Returns true once it stands there, straight, ready for the
/// next pull. Its velocity is negative while it drives.
bool drive_back(State& state, const Params& params, double start_x_m, double start_y_m,
                double dt_s) noexcept;

constexpr void hash_append(hash::Fnv1a& hash, const Heap& heap) noexcept {
    hash.add(heap.mass_kg);
    hash.add(heap.x_m);
    hash.add(heap.y_m);
    hash.add(heap.heading.sin);
    hash.add(heap.heading.cos);
}

constexpr void hash_append(hash::Fnv1a& hash, const State& state) noexcept {
    hash.add(state.position_m);
    hash.add(state.velocity_m_s);
    hash.add(state.distance_m);
    hash.add(state.berm_kg);
    hash.add(state.lateral_position_m);
    hash.add(state.heading_rad);
    hash.add(state.lateral_velocity_m_s);
    hash.add(state.yaw_rate_rad_s);
    hash.add(state.wheel_side_deflection_m);
}

}  // namespace tp::sled
