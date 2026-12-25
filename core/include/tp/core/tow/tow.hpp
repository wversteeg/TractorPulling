#pragma once

#include "tp/core/hash/fnv1a.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace tp::tow {

/// The pickup tractor that fetches a puller after its pull: it waits at
/// the end of the track beside the pile of dirt there, backs up to the hook
/// on the puller's nose with a pole on its three-point linkage, raises the
/// nose with it and tows the puller home along the return lane, round into
/// its bay. Every `nose_m` here is how far that hook is ahead of the
/// puller's rear axle (vehicle::pickup_hook_ahead_m).
///
/// Simplified: the pickup follows a planned route of straights and arcs at
/// a set pace, without an engine or tires of its own, and nothing stops it.
/// The puller trails from the pole on its rear wheels, which roll without
/// slipping sideways, as a trailer's do. Positions are in the pull's
/// coordinates (docs/conventions.md).

/// Where a tractor stands: its rear axle's middle [m] and its heading, 0
/// down the track, positive turned left, within ±π [rad].
struct Pose {
    double x_m = 0.0;
    double y_m = 0.0;
    double heading_rad = 0.0;
};

/// From the pickup's rear axle back to where its pole holds the puller's
/// nose, and forward to its front axle [m].
inline constexpr double kPoleReach_m = 2.6;
inline constexpr double kWheelbase_m = 2.6;
/// Its front tires' front ahead of its rear axle [m].
inline constexpr double kLength_m = 3.1;
/// The turns it takes [m]: about a farm tractor's tightest.
inline constexpr double kTurnRadius_m = 5.0;
/// The middle of the return lane, out from the chalk line [m].
inline constexpr double kReturnLane_m = 3.0;
/// Turning round it may go out so far from the chalk line, and comes back
/// into the lane from there [m]. Its front corner swings 1.8 m further out;
/// the game's distance boards start 11.75 m out, its bales 13.2 m.
inline constexpr double kTurnsOut_m = 9.5;
/// It waits level with the middle of the pile past the track's end, its own
/// middle this far out from the pile's foot; without a pile, in the return
/// lane this far past the full-pull line [m].
inline constexpr double kBesidePile_m = 2.0;
inline constexpr double kWaitsPastLine_m = 12.0;
/// The last of the way to the nose is straight back [m].
inline constexpr double kStraightBack_m = 1.0;
/// Its body for keeping off the pile: its rear tires behind its rear axle and
/// half its width [m].
inline constexpr double kTail_m = 0.8;
inline constexpr double kHalfWidth_m = 1.1;
/// How fast it drives on a straight and round a turn [m/s], and how
/// quickly it speeds up and slows down [m/s²].
inline constexpr double kStraight_m_s = 4.5;
inline constexpr double kTurn_m_s = 2.2;
inline constexpr double kAcceleration_m_s2 = 0.9;
/// The hardest it brakes [m/s²]: a little harder than it plans to, so that it
/// keeps to its plan step by step.
inline constexpr double kHardestBraking_m_s2 = 1.25 * kAcceleration_m_s2;
/// The pole raises the puller's nose this far, in this long [m, s].
inline constexpr double kRaise_m = 0.3;
inline constexpr double kRaise_s = 2.5;

/// The ground the pickup works on.
struct Site {
    /// Where the pickup waits: down the track, and out from the lane's
    /// middle on the bay's side; and half the lane's width [m].
    double wait_x_m = 0.0;
    double wait_out_m = 0.0;
    double half_lane_m = 0.0;
    /// Where the pile past the track's end begins: the pickup turns before
    /// it [m].
    double pile_from_x_m = std::numeric_limits<double>::infinity();
    /// The puller's bay: which side of the lane it is on, the return lane
    /// is too.
    Pose bay = {};
};

enum class Phase : std::uint8_t {
    /// Beside the lane, or no pickup at all.
    kWaiting,
    /// Called while the puller still moves: driving beside the lane to
    /// where it will turn in, and keeping level with it from there.
    kComing,
    /// On its way to the puller's nose.
    kFetching,
    /// Raising the nose.
    kRaising,
    /// Towing the puller home.
    kTowing,
    /// Setting the nose down in the bay.
    kLowering,
    kDone,
};

/// A piece of the route: a straight, or an arc of a fixed curvature
/// (positive to the left) [1/m], driven forwards or backwards, and the
/// speed it may still have at its end [m/s].
struct Leg {
    double length_m = 0.0;
    double curvature_per_m = 0.0;
    bool backwards = false;
    double end_speed_m_s = 0.0;
};

inline constexpr std::size_t kMaxLegs = 12;

struct Route {
    std::array<Leg, kMaxLegs> legs{};
    std::size_t count = 0;
};

struct State {
    Phase phase = Phase::kWaiting;
    Pose pickup = {};
    /// Negative backing up [m/s].
    double speed_m_s = 0.0;
    /// Of the arc it is on, positive to the left [1/m].
    double curvature_per_m = 0.0;
    /// How far the nose is raised, 0 on the ground to 1.
    double raised = 0.0;
    Route route = {};
    std::size_t leg = 0;
    /// Along the leg [m].
    double along_m = 0.0;
};

/// The puller on the pole.
struct Towed {
    Pose pose = {};
    /// Forward [m/s].
    double speed_m_s = 0.0;
    /// Positive turning left [rad/s].
    double yaw_rate_rad_s = 0.0;
};

/// Where the pickup waits, facing back up the track.
[[nodiscard]] Pose waiting_place(const Site& site) noexcept;

/// The way from `from_x_m` down the track, level with the waiting place, to
/// the nose of a puller standing at `puller`, `nose_m` ahead of its rear
/// axle: up the track past it, and round backwards in front of it.
[[nodiscard]] Route route_to_the_nose(const Site& site, double from_x_m, const Pose& puller,
                                      double nose_m) noexcept;

/// How much room the pickup has before the pile, turning in to the nose of a
/// puller standing at `puller` and out again with it [m]: negative, it would
/// drive that far onto the pile. Less is needed the further the puller's nose
/// is turned to the return lane.
[[nodiscard]] double room_m(const Site& site, const Pose& puller, double nose_m) noexcept;

/// The way home from `from`, the puller `nose_m` long behind the pole:
/// round into the return lane, along it, and through the bay until the
/// puller's rear axle stands on its spot, its tail to the lane. A bay lying
/// along the track is driven into straight.
[[nodiscard]] Route route_home(const Site& site, const Pose& from, double nose_m) noexcept;

/// One step of the pickup towards a puller that still moves, expected to
/// stop at `puller`: along beside the lane only, no further down the track
/// than its waiting place.
void come(State& state, const Site& site, const Pose& puller, double nose_m, double dt_s) noexcept;

/// The pickup turns in to a standing puller, from its waiting place or on
/// from where it has come.
void send(State& state, const Site& site, const Pose& puller, double nose_m) noexcept;

/// One step of the pickup, and of `puller` while it is on the pole.
void step(State& state, const Site& site, Towed& puller, double nose_m, double dt_s) noexcept;

constexpr void hash_append(hash::Fnv1a& hash, const Leg& leg) noexcept {
    hash.add(leg.length_m);
    hash.add(leg.curvature_per_m);
    hash.add(leg.backwards);
    hash.add(leg.end_speed_m_s);
}

constexpr void hash_append(hash::Fnv1a& hash, const State& state) noexcept {
    hash.add(static_cast<std::uint64_t>(state.phase));
    hash.add(state.pickup.x_m);
    hash.add(state.pickup.y_m);
    hash.add(state.pickup.heading_rad);
    hash.add(state.speed_m_s);
    hash.add(state.curvature_per_m);
    hash.add(state.raised);
    hash.add(static_cast<std::uint64_t>(state.route.count));
    for (const Leg& leg : state.route.legs) {
        hash_append(hash, leg);
    }
    hash.add(static_cast<std::uint64_t>(state.leg));
    hash.add(state.along_m);
}

}  // namespace tp::tow
