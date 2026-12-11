#include "tp/core/run/run.hpp"

#include "tp/core/math/trig.hpp"

#include <algorithm>
#include <cmath>

namespace tp::run {

namespace {

// With the sled stopped, wheels slipping more than this are spinning out
// rather than gripping.
constexpr double kSpinningSlip = 0.5;

Ending why_it_stopped(const pull::State& pull, const pull::Output& out) noexcept {
    if (!pull.tractor.engine.running) {
        return Ending::kStalled;
    }
    return out.tractor.slip_ratio > kSpinningSlip ? Ending::kSpunOut : Ending::kStopped;
}

// Whether the sled has stopped for good, and why: any stop ends the run,
// measured where the sled stands, except a sled nudged a few centimetres
// with the tractor still able to pull (kStopCountsFrom_m). A stall before
// the sled has pulled kStallRestartsWithin_m: a driver who starts the
// engine again (Rules::restarts_a_stall) has not begun the pull; without
// one, it ends the run there, the sled moved or not.
std::optional<Ending> stopped(const pull::State& pull, const pull::Output& out, const Rules& rules,
                              bool sled_was_moving, double pulled_m) noexcept {
    if (pull.sled.velocity_m_s != 0.0) {
        return std::nullopt;
    }
    if (!pull.tractor.engine.running && pulled_m < kStallRestartsWithin_m) {
        return rules.restarts_a_stall ? std::nullopt : std::optional{Ending::kStalled};
    }
    if (!sled_was_moving) {
        return std::nullopt;
    }
    const Ending ending = why_it_stopped(pull, out);
    if (ending == Ending::kStopped && pulled_m < kStopCountsFrom_m) {
        return std::nullopt;
    }
    return ending;
}

}  // namespace

std::optional<ParamError> validate(const Rules& rules) noexcept {
    if (!std::isfinite(rules.track_length_m) || !std::isfinite(rules.max_duration_s) ||
        !std::isfinite(rules.lane_width_m) || !std::isfinite(rules.full_pull_line_m)) {
        return ParamError::kNotFinite;
    }
    if (rules.track_length_m <= 0.0) {
        return ParamError::kTrackLengthNotPositive;
    }
    if (rules.max_duration_s <= 0.0) {
        return ParamError::kMaxDurationNotPositive;
    }
    if (!(rules.lane_width_m > 0.0)) {
        return ParamError::kLaneWidthNotPositive;
    }
    if (!(rules.full_pull_line_m > 0.0)) {
        return ParamError::kFullPullLineNotPositive;
    }
    if (rules.full_pull_line_m > rules.track_length_m) {
        return ParamError::kFullPullLinePastTrackEnd;
    }
    return std::nullopt;
}

namespace {

// One tire's outer edge: whether it touches a chalk line, at its place
// along the track. `ahead_m` and `side_m` place the edge on the body
// (forward of the rear axle, to the left).
bool edge_touches(const chassis::State& body, const math::SinCos& heading, double start_line_m,
                  double ahead_m, double side_m, const Rules& rules) noexcept {
    const double along_m =
        body.position_m + ahead_m * heading.cos - side_m * heading.sin - start_line_m;
    const double across_m = body.lateral_position_m + ahead_m * heading.sin + side_m * heading.cos;
    return along_m < rules.full_pull_line_m && std::abs(across_m) >= 0.5 * rules.lane_width_m;
}

// How far each pair of tires' outer edges reach to either side of the
// tractor's middle [m].
struct TireEdges {
    double rear_m = 0.0;
    double front_m = 0.0;
};

TireEdges tire_edges(const vehicle::Params& tractor) noexcept {
    return {.rear_m = 0.5 * (tractor.chassis.rear_track_m + tractor.rear_tire.size.section_width_m),
            .front_m = 0.5 * (tractor.chassis.front_track_m + tractor.front_tire.section_width_m)};
}

}  // namespace

double max_start_offset_m(const vehicle::Params& tractor, const Rules& rules) noexcept {
    const TireEdges edges = tire_edges(tractor);
    return std::max(
        0.5 * rules.lane_width_m - std::max(edges.rear_m, edges.front_m) - kStartClearance_m, 0.0);
}

bool touches_line(const pull::Model& model, const pull::State& state, const Rules& rules) noexcept {
    const vehicle::Params& tractor = model.tractor().params();
    const chassis::State& body = state.tractor.chassis;
    const math::SinCos heading = math::sin_cos_any(body.heading_rad);
    const auto [rear_m, front_m] = tire_edges(tractor);
    const double wheelbase_m = tractor.chassis.wheelbase_m;
    const double start_m = model.start_line_m();
    return edge_touches(body, heading, start_m, 0.0, rear_m, rules) ||
           edge_touches(body, heading, start_m, 0.0, -rear_m, rules) ||
           edge_touches(body, heading, start_m, wheelbase_m, front_m, rules) ||
           edge_touches(body, heading, start_m, wheelbase_m, -front_m, rules);
}

State start(const pull::Model& model, std::optional<Breakdown> breakdown) noexcept {
    return State{.pull = pull::initial_state(model),
                 .steps = 0,
                 .top_speed_m_s = 0.0,
                 .stress = {},
                 .breakdown = breakdown,
                 .broke = engine::Breakage::kNone,
                 .result = {}};
}

namespace {

// Whether the pull so far breaks the engine: what breaks, else nothing.
engine::Breakage breaks_now(const State& state, const engine::Params& engine) noexcept {
    if (!state.breakdown || !engine.durability || state.broke != engine::Breakage::kNone) {
        return engine::Breakage::kNone;
    }
    const engine::Durability& d = *engine.durability;
    const double chance = engine::break_chance(d, state.breakdown->wear_before,
                                               engine::wear_of(d, state.stress), state.stress.map);
    return state.breakdown->draw < chance ? engine::weakest(d, state.stress)
                                          : engine::Breakage::kNone;
}

}  // namespace

pull::Output step(State& state, const pull::Model& model, const Rules& rules,
                  const vehicle::Input& input, double dt_s) noexcept {
    if (state.result) {
        return {};
    }
    const bool sled_was_moving = state.pull.sled.distance_m > 0.0;
    const bool broken = state.broke != engine::Breakage::kNone;
    // A broken engine stays dead; the driver has the clutch pressed and the
    // throttle shut, and steers on as they roll out.
    vehicle::Input held = input;
    if (broken) {
        held.throttle = 0.0;
        held.clutch_pedal = 1.0;
        state.pull.tractor.engine.running = false;
    }
    const pull::Output out = pull::step(state.pull, model, held, dt_s);
    ++state.steps;
    const double time_s = static_cast<double>(state.steps) * dt_s;
    const sled::State& sled = state.pull.sled;
    state.top_speed_m_s = std::max(state.top_speed_m_s, sled.velocity_m_s);
    const engine::Params& engine = model.tractor().params().engine;
    if (!broken) {
        engine::add_stress(state.stress, engine, state.pull.tractor.engine, out.tractor.engine,
                           dt_s);
        state.broke = breaks_now(state, engine);
        if (state.broke != engine::Breakage::kNone) {
            state.pull.tractor.engine.running = false;
        }
    }
    // Measured down the track at the sled's front, like the chalk lines: a
    // sled that weaves travels further than it pulls (sled.distance_m is
    // that travel).
    const double pulled_m = sled.position_m - model.sled_start_m();

    const auto finish = [&](Ending ending, double distance_m, double out_of_bounds_at_m = 0.0) {
        state.result = Result{.ending = ending,
                              .distance_m = distance_m,
                              .time_s = time_s,
                              .top_speed_m_s = state.top_speed_m_s,
                              .stress = state.stress,
                              .out_of_bounds_at_m = out_of_bounds_at_m,
                              .breakage = state.broke};
    };
    // Broken, the run ends once the sled stands, rolled out or never moved
    // (not moving forward: the sled's speed is held at 0 or more).
    const bool rolled_out = state.broke != engine::Breakage::kNone && !(sled.velocity_m_s > 0.0);
    if (touches_line(model, state.pull, rules)) {
        finish(Ending::kOutOfBounds, 0.0, std::max(pulled_m, 0.0));
    } else if (pulled_m >= rules.track_length_m) {
        finish(Ending::kFullPull, rules.track_length_m);
    } else if (rolled_out) {
        finish(Ending::kEngineBroke, pulled_m);
    } else if (const std::optional<Ending> stop =
                   stopped(state.pull, out, rules, sled_was_moving, pulled_m)) {
        finish(*stop, pulled_m);
    } else if (time_s >= rules.max_duration_s) {
        finish(Ending::kTimedOut, pulled_m);
    }
    return out;
}

}  // namespace tp::run
