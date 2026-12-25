#include "tp/core/tow/tow.hpp"

#include "tp/core/math/trig.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace tp::tow {

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kQuarter_rad = 0.5 * kPi;
// How closely a way is looked along for the pile [m].
constexpr double kLooksEvery_m = 1.0;
// A leg shorter than this is left out [m].
constexpr double kShortest_m = 1e-9;
// A bay whose line crosses the return lane flatter than this lies along the
// track (the sine of the angle): no turn into it.
constexpr double kAlongTheTrack = 0.3;
constexpr int kNewtonSteps = 8;

double wrapped(double angle_rad) noexcept {
    return std::remainder(angle_rad, 2.0 * kPi);
}

double side_of(const Site& site) noexcept {
    return site.bay.y_m < 0.0 ? -1.0 : 1.0;
}

// `pose` a signed distance on along an arc: the chord runs along the middle
// heading, shorter than the arc by a term far below a step's rounding; over
// a whole leg see along_leg().
Pose moved(const Pose& pose, double by_m, double curvature_per_m) noexcept {
    const double turned_rad = by_m * curvature_per_m;
    const math::SinCos middle = math::sin_cos_any(wrapped(pose.heading_rad + 0.5 * turned_rad));
    return {.x_m = pose.x_m + by_m * middle.cos,
            .y_m = pose.y_m + by_m * middle.sin,
            .heading_rad = wrapped(pose.heading_rad + turned_rad)};
}

// The exact end of a whole leg.
Pose along_leg(const Pose& pose, const Leg& leg) noexcept {
    const double by_m = leg.backwards ? -leg.length_m : leg.length_m;
    if (leg.curvature_per_m == 0.0) {
        return moved(pose, by_m, 0.0);
    }
    const double end_rad = wrapped(pose.heading_rad + by_m * leg.curvature_per_m);
    const math::SinCos from = math::sin_cos_any(pose.heading_rad);
    const math::SinCos to = math::sin_cos_any(end_rad);
    return {.x_m = pose.x_m + (to.sin - from.sin) / leg.curvature_per_m,
            .y_m = pose.y_m - (to.cos - from.cos) / leg.curvature_per_m,
            .heading_rad = end_rad};
}

// The angle whose arc moves 1 - cos(angle) = `share` of its radius aside,
// for a share of 0 to 1: Newton's method on our own cosine, since
// std::acos may round differently on another platform.
double angle_aside(double share) noexcept {
    if (share <= 0.0) {
        return 0.0;
    }
    // The start is a little under the answer and never 0.
    double angle_rad = std::sqrt(2.0 * share);
    for (int i = 0; i < kNewtonSteps; ++i) {
        const math::SinCos at = math::sin_cos_any(angle_rad);
        angle_rad -= (1.0 - at.cos - share) / at.sin;
    }
    return std::min(angle_rad, kQuarter_rad);
}

double top_speed_m_s(const Leg& leg) noexcept {
    return leg.curvature_per_m == 0.0 ? kStraight_m_s : kTurn_m_s;
}

// How far down the track the pickup gets, standing at `at`: its body's
// corners or the end of its pole.
double front_x_m(const Pose& at) noexcept {
    const math::SinCos heading = math::sin_cos_any(at.heading_rad);
    const double body_m = std::max(kLength_m * heading.cos, -kTail_m * heading.cos) +
                          kHalfWidth_m * std::abs(heading.sin);
    return at.x_m + std::max(body_m, -kPoleReach_m * heading.cos);
}

// Lays a route leg by leg and keeps where it has got to.
class Layer {
public:
    explicit Layer(const Pose& from) noexcept : at_(from) {}

    [[nodiscard]] const Pose& at() const noexcept { return at_; }

    // Backwards for a negative length.
    void straight(double length_m) noexcept { add(length_m, 0.0); }
    // Positive to the left.
    void turn(double angle_rad) noexcept {
        add(std::abs(angle_rad) * kTurnRadius_m, std::copysign(1.0 / kTurnRadius_m, angle_rad));
    }
    // Aside by `aside_m` (positive to the left), the heading kept: out on
    // one arc and back on another, straight across between them if they do
    // not reach.
    void aside(double aside_m) noexcept {
        const double share = std::abs(aside_m) / (2.0 * kTurnRadius_m);
        const double angle_rad = std::copysign(angle_aside(std::min(share, 1.0)), aside_m);
        turn(angle_rad);
        straight(std::max(share - 1.0, 0.0) * 2.0 * kTurnRadius_m);
        turn(-angle_rad);
    }

    // Round into the lane at `lane_y_m` on `side` of the track, to face up the
    // track there: turning to that side only, past the lane as far as
    // `widest_m` from the track's middle and back into it; where that is not
    // room enough, first swinging out the other way.
    void round_into(double lane_y_m, double side, double widest_m) noexcept {
        const math::SinCos at = math::sin_cos_any(at_.heading_rad);
        const double needs_m = kTurnRadius_m * (1.0 + std::abs(at.cos));
        const double lane_m = side * lane_y_m;
        const double turns_at_m =
            std::clamp(side * at_.y_m + needs_m, lane_m, std::max(widest_m, lane_m));
        round_to(side * turns_at_m, side);
        aside(side * (turns_at_m - lane_m));
    }

    // Round to face up the track at `lane_y_m` on `side` of it.
    void round_to(double lane_y_m, double side) noexcept {
        // As on the right: the lane at heading -π/2, up the track -π.
        const double from_rad = -side * at_.heading_rad;
        const double cos = math::sin_cos_any(from_rad).cos;
        const double out_m = side * (lane_y_m - at_.y_m);
        const auto turn_to = [&](double was_rad, double to_rad) {
            turn(side * (was_rad - to_rad));
        };
        // Square to the lane, straight out, and round.
        const double squared_m = kTurnRadius_m * (from_rad >= -kQuarter_rad ? cos : -cos);
        const double straight_m = out_m - squared_m - kTurnRadius_m;
        // round_into picks a lane it just fits in: rounding must not tip
        // that into a swing.
        if (straight_m > -kShortest_m) {
            turn_to(from_rad, -kQuarter_rad);
            straight(straight_m);
            turn_to(-kQuarter_rad, -kPi);
            return;
        }
        // Too near: out the other way, just so far that the turn ends there.
        const double swing_cos = 0.5 * (out_m / kTurnRadius_m - 1.0 + cos);
        if (swing_cos >= 0.0) {
            const double swing_rad = angle_aside(std::min(1.0 - swing_cos, 1.0));
            turn_to(from_rad, swing_rad);
            turn_to(swing_rad, -kPi);
            return;
        }
        const double away_m = kTurnRadius_m * (from_rad <= kQuarter_rad ? cos : -cos);
        turn_to(from_rad, kQuarter_rad);
        straight(std::max(kTurnRadius_m - away_m - out_m, 0.0));
        turn_to(kQuarter_rad, -kPi);
    }

    // The furthest down the track the pickup's body gets on the way [m].
    [[nodiscard]] double furthest_x_m(const Pose& from) const noexcept {
        Pose at = from;
        double furthest_m = front_x_m(at);
        for (std::size_t i = 0; i < route_.count; ++i) {
            const Leg& leg = route_.legs.at(i);
            const double parts = std::ceil(leg.length_m / kLooksEvery_m);
            const double by_m = (leg.backwards ? -leg.length_m : leg.length_m) / parts;
            for (int part = 0; part < static_cast<int>(parts); ++part) {
                at = moved(at, by_m, leg.curvature_per_m);
                furthest_m = std::max(furthest_m, front_x_m(at));
            }
        }
        return furthest_m;
    }

    // The route, each leg's end slow enough for all that follows.
    [[nodiscard]] Route finish() noexcept {
        double end_m_s = 0.0;
        bool next_backwards = false;
        for (std::size_t i = route_.count; i-- > 0;) {
            Leg& leg = route_.legs.at(i);
            const bool turns_back = i + 1 < route_.count && leg.backwards != next_backwards;
            leg.end_speed_m_s = turns_back ? 0.0 : std::min(end_m_s, top_speed_m_s(leg));
            end_m_s =
                std::min(top_speed_m_s(leg), std::sqrt(leg.end_speed_m_s * leg.end_speed_m_s +
                                                       2.0 * kAcceleration_m_s2 * leg.length_m));
            next_backwards = leg.backwards;
        }
        return route_;
    }

    // The way back from here to where it was laid from.
    [[nodiscard]] Route finish_backwards() noexcept {
        const std::span<Leg> legs{route_.legs.data(), route_.count};
        std::ranges::reverse(legs);
        std::ranges::for_each(legs, [](Leg& leg) { leg.backwards = !leg.backwards; });
        return finish();
    }

private:
    void add(double length_m, double curvature_per_m) noexcept {
        if (std::abs(length_m) < kShortest_m || route_.count == kMaxLegs) {
            return;
        }
        const Leg leg{.length_m = std::abs(length_m),
                      .curvature_per_m = curvature_per_m,
                      .backwards = length_m < 0.0};
        route_.legs.at(route_.count++) = leg;
        at_ = along_leg(at_, leg);
    }

    Pose at_;
    Route route_;
};

// The pickup with its pole at the nose of a puller at `puller`.
Pose at_the_nose(const Pose& puller, double nose_m) noexcept {
    return moved(puller, nose_m + kPoleReach_m, 0.0);
}

// From the nose round to face up the track, level with the waiting place
// beside the lane: driven backwards it is the way in to the nose.
Layer laid_from_the_nose(const Site& site, const Pose& puller, double nose_m) noexcept {
    Layer layer{at_the_nose(puller, nose_m)};
    layer.straight(kStraightBack_m);
    layer.round_into(waiting_place(site).y_m, side_of(site), site.half_lane_m + kTurnsOut_m);
    return layer;
}

// How the bay is driven into from the return lane.
struct Entry {
    // The return lane's line [m].
    double lane_y_m = 0.0;
    // Where the turn into the bay starts, or the pickup stops [m].
    double x_m = 0.0;
    // Out of the return lane [rad], and on through the bay after it [m].
    double turn_rad = 0.0;
    double through_m = 0.0;
};

Entry entry_to(const Site& site, double nose_m) noexcept {
    const Pose& bay = site.bay;
    const double side = side_of(site);
    const double behind_m = nose_m + kPoleReach_m;
    math::SinCos in = math::sin_cos_any(wrapped(bay.heading_rad));
    if (std::abs(in.sin) < kAlongTheTrack) {
        return {.lane_y_m = bay.y_m, .x_m = bay.x_m - behind_m};
    }
    // Away from the lane along the bay's line, whichever way the bay faces.
    double in_rad = wrapped(bay.heading_rad);
    if (in.sin * side < 0.0) {
        in_rad = wrapped(in_rad + kPi);
        in = math::sin_cos_any(in_rad);
    }
    const double lane_y_m = side * (site.half_lane_m + kReturnLane_m);
    // The return lane runs up the track, heading π.
    const double turn_rad = wrapped(in_rad - kPi);
    const math::SinCos turn = math::sin_cos_any(turn_rad);
    const double turned_y_m = lane_y_m + side * kTurnRadius_m * (1.0 - turn.cos);
    // Along the bay's line from its spot to where the turn ends on it.
    const double on_line_m = (turned_y_m - bay.y_m) / in.sin;
    return {.lane_y_m = lane_y_m,
            .x_m = bay.x_m + on_line_m * in.cos + kTurnRadius_m * std::abs(turn.sin),
            .turn_rad = turn_rad,
            .through_m = std::max(behind_m - on_line_m, 0.0)};
}

// The pickup one step on along its route; true once it stands at its end.
// Still rolling the other way as it sets off, it brakes first, the leg that
// much longer.
bool drive(State& state, double dt_s) noexcept {
    if (state.leg >= state.route.count) {
        state.speed_m_s = 0.0;
        state.curvature_per_m = 0.0;
        return true;
    }
    const Leg& leg = state.route.legs.at(state.leg);
    const double left_m = leg.length_m - state.along_m;
    const double braking_m_s =
        std::sqrt(leg.end_speed_m_s * leg.end_speed_m_s + 2.0 * kAcceleration_m_s2 * left_m);
    const double way = leg.backwards ? -1.0 : 1.0;
    // Come in faster than the leg allows, it brakes no harder than it can.
    const double now_m_s = way * state.speed_m_s;
    const double wanted_m_s =
        std::min({now_m_s + kAcceleration_m_s2 * dt_s, top_speed_m_s(leg), braking_m_s});
    const double speed_m_s = std::max(wanted_m_s, now_m_s - kHardestBraking_m_s2 * dt_s);
    const double by_m = std::min(speed_m_s * dt_s, left_m);
    state.pickup = moved(state.pickup, way * by_m, leg.curvature_per_m);
    state.speed_m_s = way * speed_m_s;
    state.curvature_per_m = leg.curvature_per_m;
    state.along_m += by_m;
    if (by_m >= left_m) {
        ++state.leg;
        state.along_m = 0.0;
    }
    return false;
}

// The end of the pickup's pole, where it holds the puller's nose.
Pose pole_end(const Pose& pickup) noexcept {
    return moved(pickup, -kPoleReach_m, 0.0);
}

// The puller after the pickup's step from `before`: its nose at the pole's pin,
// its rear wheels rolling along its heading only, so what the pole moved
// across it turns it.
void trail(const State& state, const Pose& before, Towed& puller, double nose_m,
           double dt_s) noexcept {
    const Pose from = pole_end(before);
    const Pose to = pole_end(state.pickup);
    const math::SinCos old = math::sin_cos_any(puller.pose.heading_rad);
    const double turned_rad =
        ((to.y_m - from.y_m) * old.cos - (to.x_m - from.x_m) * old.sin) / nose_m;
    puller.yaw_rate_rad_s = turned_rad / dt_s;
    puller.pose.heading_rad = wrapped(puller.pose.heading_rad + turned_rad);
    const math::SinCos own = math::sin_cos_any(puller.pose.heading_rad);
    puller.pose.x_m = to.x_m - nose_m * own.cos;
    puller.pose.y_m = to.y_m - nose_m * own.sin;
    // The pole's end moves along the pickup and swings with its turn.
    const math::SinCos fold =
        math::sin_cos_any(wrapped(state.pickup.heading_rad - puller.pose.heading_rad));
    puller.speed_m_s =
        state.speed_m_s * (fold.cos + kPoleReach_m * state.curvature_per_m * fold.sin);
}

}  // namespace

Pose waiting_place(const Site& site) noexcept {
    return {.x_m = site.wait_x_m, .y_m = side_of(site) * site.wait_out_m, .heading_rad = kPi};
}

Route route_to_the_nose(const Site& site, double from_x_m, const Pose& puller,
                        double nose_m) noexcept {
    Layer layer = laid_from_the_nose(site, puller, nose_m);
    layer.straight(layer.at().x_m - from_x_m);
    return layer.finish_backwards();
}

double room_m(const Site& site, const Pose& puller, double nose_m) noexcept {
    if (std::isinf(site.pile_from_x_m)) {
        return site.pile_from_x_m;
    }
    const Pose nose = at_the_nose(puller, nose_m);
    Layer out{nose};
    out.round_into(side_of(site) * (site.half_lane_m + kReturnLane_m), side_of(site),
                   site.half_lane_m + kTurnsOut_m);
    return site.pile_from_x_m -
           std::max(laid_from_the_nose(site, puller, nose_m).furthest_x_m(nose),
                    out.furthest_x_m(nose));
}

Route route_home(const Site& site, const Pose& from, double nose_m) noexcept {
    const Entry entry = entry_to(site, nose_m);
    const double side = side_of(site);
    Layer layer{from};
    // Forward first where the bay is further down the track than the turn.
    if (entry.x_m > layer.at().x_m - kTurnRadius_m) {
        layer.turn(-layer.at().heading_rad);
        layer.straight(std::max(entry.x_m - layer.at().x_m, 0.0));
    }
    layer.round_into(entry.lane_y_m, side, site.half_lane_m + kTurnsOut_m);
    layer.straight(layer.at().x_m - entry.x_m);
    layer.turn(entry.turn_rad);
    layer.straight(entry.through_m);
    return layer.finish();
}

void come(State& state, const Site& site, const Pose& puller, double nose_m, double dt_s) noexcept {
    if (state.phase == Phase::kWaiting) {
        state.pickup = waiting_place(site);
        state.phase = Phase::kComing;
    }
    const double turn_in_x_m = laid_from_the_nose(site, puller, nose_m).at().x_m;
    // Forward is up the track.
    const double to_go_m = state.pickup.x_m - std::min(turn_in_x_m, site.wait_x_m);
    // As fast as it can still stop there.
    const double wanted_m_s = std::copysign(
        std::min(kStraight_m_s, std::sqrt(2.0 * kAcceleration_m_s2 * std::abs(to_go_m))), to_go_m);
    const double change_m_s = kAcceleration_m_s2 * dt_s;
    state.speed_m_s =
        std::clamp(wanted_m_s, state.speed_m_s - change_m_s, state.speed_m_s + change_m_s);
    state.pickup.x_m -= state.speed_m_s * dt_s;
}

void send(State& state, const Site& site, const Pose& puller, double nose_m) noexcept {
    if (state.phase == Phase::kWaiting) {
        state.pickup = waiting_place(site);
    }
    state.phase = Phase::kFetching;
    state.route = route_to_the_nose(site, state.pickup.x_m, puller, nose_m);
    state.leg = 0;
    state.along_m = 0.0;
}

void step(State& state, const Site& site, Towed& puller, double nose_m, double dt_s) noexcept {
    const Pose before = state.pickup;
    switch (state.phase) {
        case Phase::kWaiting:
        case Phase::kComing:
        case Phase::kDone:
            break;
        case Phase::kFetching:
            if (drive(state, dt_s)) {
                state.phase = Phase::kRaising;
            }
            break;
        case Phase::kRaising:
            state.raised = std::min(state.raised + dt_s / kRaise_s, 1.0);
            if (state.raised >= 1.0) {
                state.route = route_home(site, state.pickup, nose_m);
                state.leg = 0;
                state.along_m = 0.0;
                state.phase = Phase::kTowing;
            }
            break;
        case Phase::kTowing:
            if (drive(state, dt_s)) {
                state.phase = Phase::kLowering;
            }
            trail(state, before, puller, nose_m, dt_s);
            break;
        case Phase::kLowering:
            state.raised = std::max(state.raised - dt_s / kRaise_s, 0.0);
            if (state.raised <= 0.0) {
                state.phase = Phase::kDone;
            }
            break;
    }
}

}  // namespace tp::tow
