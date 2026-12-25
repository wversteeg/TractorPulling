#include "tp/core/turn/turn.hpp"

#include "tp/core/clutch/clutch.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/math/trig.hpp"
#include "tp/core/terrain/terrain.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <numbers>

namespace tp::turn {

std::optional<ParamError> validate(const Parking& parking, const run::Rules& rules,
                                   const vehicle::Footprint& footprint) noexcept {
    if (!std::isfinite(parking.x_m) || !std::isfinite(parking.y_m) ||
        !std::isfinite(parking.heading_rad)) {
        return ParamError::kNotFinite;
    }
    // The footprint's four corners, across the track from the centre line,
    // all past the chalk line on the parking's side.
    const math::SinCos heading = math::sin_cos_any(parking.heading_rad);
    const double side = parking.y_m < 0.0 ? -1.0 : 1.0;
    for (const double ahead_m : {-footprint.behind_m, footprint.ahead_m}) {
        for (const double left_m : {-footprint.half_width_m, footprint.half_width_m}) {
            const double y_m = parking.y_m + ahead_m * heading.sin + left_m * heading.cos;
            if (side * y_m < 0.5 * rules.lane_width_m) {
                return ParamError::kInTheLane;
            }
        }
    }
    return std::nullopt;
}

State at_the_line(const pull::Model& model, std::optional<run::Breakdown> breakdown) noexcept {
    return State{.stage = Stage::kPulling,
                 .run = run::start(model, breakdown),
                 .from_the_parking = false,
                 .ready_steps = 0,
                 .sled_back = false};
}

State from_the_parking(const pull::Model& model, const Parking& parking,
                       std::optional<run::Breakdown> breakdown) noexcept {
    State state{.stage = Stage::kToTheSled,
                .run = run::start(model, breakdown),
                .from_the_parking = true,
                .ready_steps = 0,
                .sled_back = false};
    pull::State& pull = state.run.pull;
    pull.hooked = false;
    pull.sled_mode = pull::SledMode::kHeld;
    pull.tractor.chassis.position_m = model.start_line_m() + parking.x_m;
    pull.tractor.chassis.lateral_position_m = parking.y_m;
    pull.tractor.chassis.heading_rad = parking.heading_rad;
    return state;
}

HitchToHook hitch_to_hook(const pull::Model& model, const pull::State& state) noexcept {
    const pull::ChainEnd hitch = pull::hitch_end(model, state);
    const pull::ChainEnd hook = pull::hook_end(model, state);
    const double dx_m = hitch.x_m - hook.x_m;
    const double dy_m = hitch.y_m - hook.y_m;
    const math::SinCos sled = math::sin_cos_any(state.sled.heading_rad);
    return {.distance_m = std::sqrt(dx_m * dx_m + dy_m * dy_m),
            .along_m = dx_m * sled.cos + dy_m * sled.sin,
            .across_m = dy_m * sled.cos - dx_m * sled.sin};
}

namespace {

// Pushed along its own line while that runs up the track by at least this
// share (a heading's cosine).
constexpr double kPushedAlong = 0.5;

bool stands(const pull::State& state) noexcept {
    return std::abs(state.tractor.chassis.velocity_m_s) <= kAtRest_m_s;
}

// The chain's span from the hitch to the hook, the height between them
// included [m].
double chain_span_m(const pull::Model& model, const pull::State& state) noexcept {
    const pull::ChainEnd hitch = pull::hitch_end(model, state);
    const pull::ChainEnd hook = pull::hook_end(model, state);
    const double dx_m = hitch.x_m - hook.x_m;
    const double dy_m = hitch.y_m - hook.y_m;
    const double dz_m = hitch.z_m - hook.z_m;
    return std::sqrt(dx_m * dx_m + dy_m * dy_m + dz_m * dz_m);
}

// Moves the standing tractor `by_m` back along its heading.
void ease_back(chassis::State& body, double by_m) noexcept {
    const math::SinCos heading = math::sin_cos_any(body.heading_rad);
    body.position_m -= by_m * heading.cos;
    body.lateral_position_m -= by_m * heading.sin;
}

bool parked(const pull::Model& model, const pull::State& state, const Parking& parking) noexcept {
    const chassis::State& body = state.tractor.chassis;
    const double dx_m = body.position_m - (model.start_line_m() + parking.x_m);
    const double dy_m = body.lateral_position_m - parking.y_m;
    return stands(state) && std::sqrt(dx_m * dx_m + dy_m * dy_m) <= kParkedWithin_m;
}

// Outside the pull, and in it before the sled has moved
// (run::kStallRestartsWithin_m), the driver starts a stalled engine again,
// the clutch pressed or the gear out, as a real one would before driving on.
// Not a broken engine: it stays dead.
void restart_if_stalled(run::State& run, const pull::Model& model,
                        const vehicle::Input& input) noexcept {
    engine::State& engine = run.pull.tractor.engine;
    const bool may_start = input.clutch_pedal >= kRestartPedal ||
                           run.pull.tractor.driveline.gear == driveline::kNeutral;
    if (!engine.running && may_start && run.broke == engine::Breakage::kNone) {
        engine = engine::initial_state(model.tractor().params().engine);
    }
}

// The slack is taken up once the chain is tight to within the ready band
// (kReadyTautWithin_m), or pulls on the hook.
bool taken_up(const pull::Model& model, const pull::State& state,
              const pull::ChainForce& chain) noexcept {
    return chain.tension_n >= kTakeUpTension_n ||
           chain_span_m(model, state) >= model.sled().chain.length_m - kReadyTautWithin_m;
}

// kWaitingForTheFlag, after the step: the count while the tractor stands
// ready, the green flag after kFlagAfter_s, or back to taking up the slack.
void wait_for_the_flag(State& state, const pull::Model& model, const vehicle::Input& input,
                       double dt_s) noexcept {
    pull::State& pull = state.run.pull;
    const double span_m = chain_span_m(model, pull);
    const double chain_m = model.sled().chain.length_m;
    if (span_m < chain_m - kReleaseSlack_m) {
        // Backed off: the slack is to be taken up again.
        state.ready_steps = 0;
        state.stage = Stage::kTakingUpSlack;
        return;
    }
    const bool drive_out =
        pull.tractor.driveline.gear == driveline::kNeutral ||
        clutch::capacity_nm(model.tractor().params().clutch, input.clutch_pedal) == 0.0;
    if (drive_out && stands(pull) && span_m > chain_m) {
        ease_back(pull.tractor.chassis, std::min(span_m - chain_m, kChainEasesBack_m_s * dt_s));
    }
    // Measured after easing back, so the step that eases the last of the
    // jolt out may count.
    const double eased_m = chain_span_m(model, pull);
    const bool ready = stands(pull) && eased_m >= chain_m - kReadyTautWithin_m &&
                       eased_m <= chain_m + kReadyStretched_m && drive_out;
    state.ready_steps = ready ? state.ready_steps + 1 : 0;
    if (static_cast<double>(state.ready_steps) * dt_s >= kFlagAfter_s) {
        // The green flag: the sled is free. The pull's clock starts now
        // (run::step has not run before the flag), from a standstill, in
        // the gear the driver has picked.
        pull.sled_mode = pull::SledMode::kOnTheChain;
        state.stage = Stage::kPulling;
    }
}

tow::Pose pose_of(const chassis::State& body) noexcept {
    return {
        .x_m = body.position_m, .y_m = body.lateral_position_m, .heading_rad = body.heading_rad};
}

// The pickup's room before the pile, for the tractor standing at `at`.
double pickup_room_m(const pull::Model& model, const run::Rules& rules, const Parking& parking,
                     const tow::Pose& at) noexcept {
    return tow::room_m(tow_site(model, rules, parking), at,
                       vehicle::pickup_hook_ahead_m(model.tractor().params()));
}

// How far a tractor that is to be towed back drives clear of the sled, the
// pickup having `room_m` where it stands now: kClearOfSled_m, or less where
// the pickup needs the room [m].
double clear_by_m(double room_m) noexcept {
    return std::clamp(room_m - kStopsWithin_m, 0.0, kClearOfSled_m);
}

// The pickup sets off to the tractor where it stands.
void send_the_pickup(State& state, const pull::Model& model, const run::Rules& rules,
                     const Parking& parking) noexcept {
    const chassis::State& body = state.run.pull.tractor.chassis;
    tow::send(state.tow, tow_site(model, rules, parking), pose_of(body),
              vehicle::pickup_hook_ahead_m(model.tractor().params()));
    state.stage = Stage::kPickedUp;
}

// The pull is as good as over, or over with no restart to choose: the
// pickup may come.
bool pickup_called(const State& state, const pull::Model& model, const Parking& parking) noexcept {
    if (!to_be_towed(state, parking)) {
        return false;
    }
    if (state.tow.phase == tow::Phase::kComing) {
        return true;
    }
    const sled::State& sled = state.run.pull.sled;
    if (state.stage == Stage::kPulling) {
        return sled.position_m - model.sled_start_m() >= kRestartBefore_m &&
               sled.velocity_m_s < kPickupCalledBelow * state.run.top_speed_m_s;
    }
    return state.run.result.has_value() && !may_restart(state);
}

// The pickup comes along beside the lane to where the tractor, `room_m`
// before the pickup would get onto the pile and driving on
// `still_to_drive_m`, will stand.
void bring_the_pickup(State& state, const pull::Model& model, const run::Rules& rules,
                      const Parking& parking, double room_m, double still_to_drive_m,
                      double dt_s) noexcept {
    // It does not set off before the tractor is where it can get at it.
    if (state.tow.phase == tow::Phase::kWaiting && room_m < still_to_drive_m) {
        return;
    }
    tow::Pose stands_at = pose_of(state.run.pull.tractor.chassis);
    stands_at.x_m += still_to_drive_m;
    tow::come(state.tow, tow_site(model, rules, parking), stands_at,
              vehicle::pickup_hook_ahead_m(model.tractor().params()), dt_s);
}

// In the pull's end and the release, after the step: the pickup comes once
// it is called.
void call_the_pickup(State& state, const pull::Model& model, const run::Rules& rules,
                     const Parking& parking, double dt_s) noexcept {
    if (!pickup_called(state, model, parking)) {
        return;
    }
    const double room_m =
        pickup_room_m(model, rules, parking, pose_of(state.run.pull.tractor.chassis));
    const bool broke = state.run.broke != engine::Breakage::kNone;
    bring_the_pickup(state, model, rules, parking, room_m, broke ? 0.0 : clear_by_m(room_m), dt_s);
}

// kPickedUp and kTowedBack, after the step: the pickup's step, and the
// tractor where its pole has it. The engine idles on; the body is placed,
// and the rear wheels roll along with it.
void be_towed(State& state, const pull::Model& model, const run::Rules& rules,
              const Parking& parking, const chassis::State& before, double dt_s) noexcept {
    const vehicle::Params& tractor = model.tractor().params();
    chassis::State& body = state.run.pull.tractor.chassis;
    tow::Towed towed{.pose = {.x_m = before.position_m,
                              .y_m = before.lateral_position_m,
                              .heading_rad = before.heading_rad}};
    tow::step(state.tow, tow_site(model, rules, parking), towed,
              vehicle::pickup_hook_ahead_m(tractor), dt_s);
    body.position_m = towed.pose.x_m;
    body.lateral_position_m = towed.pose.y_m;
    body.heading_rad = towed.pose.heading_rad;
    body.velocity_m_s = towed.speed_m_s;
    body.lateral_velocity_m_s = 0.0;
    body.yaw_rate_rad_s = towed.yaw_rate_rad_s;
    // In neutral nothing holds the wheels: they turn as the ground passes
    // under them, those on the outside of a bend faster.
    const double radius_m = tractor.rear_tire.size.radius_m;
    state.run.pull.tractor.driveline.output_omega_rad_s = towed.speed_m_s / radius_m;
    state.run.pull.tractor.differential_rad_s =
        towed.yaw_rate_rad_s * 0.5 * tractor.chassis.rear_track_m / radius_m;
    if (state.tow.raised > 0.0) {
        // The small angle that has the hook so high.
        body.pitch_rad = state.tow.raised * tow::kRaise_m / vehicle::pickup_hook_ahead_m(tractor);
        body.pitch_rate_rad_s = 0.0;
    }
    if (state.tow.phase == tow::Phase::kDone) {
        state.stage = Stage::kParked;
    } else if (state.tow.phase == tow::Phase::kTowing) {
        state.stage = Stage::kTowedBack;
    }
}

// kReleasing, after the step: the sled held once it stops, the chain off
// once it is slack. A tractor with a broken engine cannot back off: the
// officials take its chain off as it stands.
void release(State& state, const pull::Model& model, const run::Rules& rules,
             const Parking& parking) noexcept {
    pull::State& pull = state.run.pull;
    if (pull.sled_mode == pull::SledMode::kOnTheChain && pull.sled.velocity_m_s == 0.0) {
        // Stopped after the pull: the official holds it from now on.
        pull.sled_mode = pull::SledMode::kHeld;
    }
    // Off only once the sled stands too: one still rolling can run up on
    // the tractor and slacken the chain by itself. Nor while the driver
    // may still choose to pull again: the chain stays on for it.
    const bool broke = state.run.broke != engine::Breakage::kNone;
    if (pull.sled_mode != pull::SledMode::kHeld || !stands(pull) || may_restart(state) ||
        (!broke && chain_span_m(model, pull) > model.sled().chain.length_m - kReleaseSlack_m)) {
        return;
    }
    pull.hooked = false;
    pull.sled_mode = pull::SledMode::kDrivingBack;
    const chassis::State& body = pull.tractor.chassis;
    const double room_m = pickup_room_m(model, rules, parking, pose_of(body));
    if (broke && room_m >= 0.0) {
        send_the_pickup(state, model, rules, parking);
    } else if (broke || parking.towed_back) {
        state.unhooked_x_m = body.position_m;
        state.unhooked_y_m = body.lateral_position_m;
        state.unhooked_heading_rad = body.heading_rad;
        state.clear_by_m = clear_by_m(room_m);
        state.stage = Stage::kClearingTheSled;
    } else {
        state.stage = Stage::kToTheParking;
    }
}

// The officials push the tractor back off the pile along its own line, or
// drag it up the track where it stands across it.
void push_back(chassis::State& body, double by_m) noexcept {
    const math::SinCos heading = math::sin_cos_any(body.heading_rad);
    if (std::abs(heading.cos) >= kPushedAlong) {
        ease_back(body, std::copysign(by_m, heading.cos));
    } else {
        body.position_m -= by_m;
    }
}

// kClearingTheSled, after the step: the pickup comes along; the tractor is
// stopped once it is clear of the sled, or has backed off the pile far
// enough for the pickup, which comes once it stands.
void clear_the_sled(State& state, const pull::Model& model, const run::Rules& rules,
                    const Parking& parking, double dt_s) noexcept {
    chassis::State& body = state.run.pull.tractor.chassis;
    ++state.clearing_steps;
    const double room_m = pickup_room_m(model, rules, parking, pose_of(body));
    // Only a tractor to be towed gets here: the pickup is called.
    assert(pickup_called(state, model, parking));
    bring_the_pickup(state, model, rules, parking, room_m, clear_to_go_m(state), dt_s);
    if (room_m < 0.0) {
        state.backing_off = true;
        state.cleared = false;
        if (state.run.broke != engine::Breakage::kNone) {
            push_back(body, kPushedBack_m_s * dt_s);
        }
    } else if (state.backing_off) {
        state.cleared =
            state.cleared || room_m >= kRoomToSpare_m || state.run.broke != engine::Breakage::kNone;
    } else {
        state.cleared = state.cleared || clear_to_go_m(state) <= 0.0 ||
                        static_cast<double>(state.clearing_steps) * dt_s >= kClearWithin_s;
    }
    if (state.cleared && stands(state.run.pull)) {
        send_the_pickup(state, model, rules, parking);
    }
}

}  // namespace

bool to_be_towed(const State& state, const Parking& parking) noexcept {
    return state.from_the_parking &&
           (parking.towed_back || state.run.broke != engine::Breakage::kNone);
}

double clear_to_go_m(const State& state) noexcept {
    if (state.stage != Stage::kClearingTheSled || state.cleared || state.backing_off) {
        return 0.0;
    }
    const chassis::State& body = state.run.pull.tractor.chassis;
    const double dx_m = body.position_m - state.unhooked_x_m;
    const double dy_m = body.lateral_position_m - state.unhooked_y_m;
    const math::SinCos ahead = math::sin_cos_any(state.unhooked_heading_rad);
    return std::max(state.clear_by_m - (dx_m * ahead.cos + dy_m * ahead.sin), 0.0);
}

double make_room_m(const State& state, const pull::Model& model, const run::Rules& rules,
                   const Parking& parking) noexcept {
    if (state.stage != Stage::kClearingTheSled || state.cleared || !state.backing_off) {
        return 0.0;
    }
    return std::max(kRoomToSpare_m - pickup_room_m(model, rules, parking,
                                                   pose_of(state.run.pull.tractor.chassis)),
                    0.0);
}

tow::Site tow_site(const pull::Model& model, const run::Rules& rules,
                   const Parking& parking) noexcept {
    const double half_lane_m = 0.5 * rules.lane_width_m;
    const terrain::Mound& pile = model.pile();
    const bool has_pile = pile.height_m > 0.0;
    const double return_lane_m = half_lane_m + tow::kReturnLane_m;
    const double beside_pile_m = pile.half_width_m + pile.end_length_m + tow::kBesidePile_m;
    return {.wait_x_m = has_pile
                            ? pile.x_m
                            : model.start_line_m() + rules.full_pull_line_m + tow::kWaitsPastLine_m,
            .wait_out_m = has_pile ? std::max(return_lane_m, beside_pile_m) : return_lane_m,
            .half_lane_m = half_lane_m,
            .pile_from_x_m =
                has_pile ? pile.x_m - pile.half_length_m : std::numeric_limits<double>::infinity(),
            .bay = {.x_m = model.start_line_m() + parking.x_m,
                    .y_m = parking.y_m,
                    .heading_rad = parking.heading_rad}};
}

double fender_stop_m(const vehicle::Params& tractor, const sled::Body& sled) noexcept {
    // The rear tires' backs are a tire's radius behind the axle, the hitch
    // its own distance behind it.
    return tractor.rear_tire.size.radius_m - tractor.chassis.hitch_behind_rear_axle_m -
           sled.front_behind_hook_m;
}

double fender_stop_m(const pull::Model& model) noexcept {
    return fender_stop_m(model.tractor().params(), model.sled().body);
}

double chain_slack_m(const pull::Model& model, const pull::State& state) noexcept {
    return model.sled().chain.length_m - chain_span_m(model, state);
}

bool hooks_on(const pull::Model& model, const pull::State& state) noexcept {
    const HitchToHook gap = hitch_to_hook(model, state);
    const double turned_rad = std::abs(std::remainder(
        state.tractor.chassis.heading_rad - state.sled.heading_rad, 2.0 * std::numbers::pi));
    return stands(state) && gap.along_m > 0.0 && gap.distance_m <= model.sled().chain.length_m &&
           std::abs(gap.across_m) <= kHookOffLine_m && turned_rad <= kHookTurned_rad;
}

bool pull_rules_apply(const State& state) noexcept {
    return state.stage == Stage::kPulling ||
           (state.stage == Stage::kReleasing &&
            state.run.pull.sled_mode == pull::SledMode::kOnTheChain);
}

bool may_restart(const State& state) noexcept {
    const std::optional<run::Result>& result = state.run.result;
    const bool just_stopped =
        state.from_the_parking ? state.stage == Stage::kReleasing : state.stage == Stage::kParked;
    if (!result || !just_stopped || state.restarts >= kMaxRestarts || state.restart_declined) {
        return false;
    }
    // A broken engine pulls no more.
    if (result->breakage != engine::Breakage::kNone) {
        return false;
    }
    // A sled nudged less than the stop counts from stands until the time is
    // up (run::kStopCountsFrom_m): a stop too.
    const bool nudged =
        result->ending == run::Ending::kTimedOut && result->distance_m < run::kStopCountsFrom_m;
    const bool stopped = result->ending == run::Ending::kStalled ||
                         result->ending == run::Ending::kSpunOut ||
                         result->ending == run::Ending::kStopped || nudged;
    // Out of bounds before the restart line is a short pull too: pulled
    // again from the start, it no longer counts as disqualified.
    if (result->ending == run::Ending::kOutOfBounds) {
        return result->out_of_bounds_at_m < kRestartBefore_m;
    }
    return stopped && result->distance_m < kRestartBefore_m;
}

void decline_restart(State& state) noexcept {
    // Only a restart on offer can be declined: an early call must not take
    // a later one away.
    if (may_restart(state)) {
        state.restart_declined = true;
    }
}

void restart(State& state, const pull::Model& model) noexcept {
    if (!may_restart(state)) {
        return;
    }
    // Pulled back by the officials: the tractor at the line on the chain as
    // run::start has it, in neutral, its engine idling.
    state.run = run::start(model, state.run.breakdown);
    state.ready_steps = 0;
    state.sled_back = false;
    state.tow = {};
    ++state.restarts;
    if (state.from_the_parking) {
        state.run.pull.sled_mode = pull::SledMode::kHeld;
        state.stage = Stage::kTakingUpSlack;
    } else {
        state.stage = Stage::kPulling;
    }
}

namespace {

// One step of the pull itself.
pull::Output step_the_pull(State& state, const pull::Model& model, const run::Rules& rules,
                           const Parking& parking, vehicle::Input input, double dt_s) noexcept {
    const pull::State& pull = state.run.pull;
    input.pull_on = true;
    // A stall before the sled has moved is no stop (run::stopped): the
    // driver starts the engine again, ready to pull.
    // Not a broken engine: it stays dead (run::step).
    if (pull.sled.position_m - model.sled_start_m() < run::kStallRestartsWithin_m &&
        state.run.broke == engine::Breakage::kNone) {
        restart_if_stalled(state.run, model, input);
    }
    // The driver starts a stall at the start again (above): no stop.
    run::Rules with_a_driver = rules;
    with_a_driver.restarts_a_stall = true;
    const pull::Output out = run::step(state.run, model, with_a_driver, input, dt_s);
    if (state.run.result && !state.from_the_parking) {
        // At the line the pull is the whole turn.
        state.stage = Stage::kParked;
    } else if (state.run.result) {
        // The chain stays on until the tractor backs off; a sled still
        // rolling (a full pull, a disqualification) rolls on until it
        // stops, and is then held (kReleasing).
        state.stage = Stage::kReleasing;
    }
    call_the_pickup(state, model, rules, parking, dt_s);
    return out;
}

// What drives the tractor off the pull: the driver, until it is parked,
// stopped clear of the sled or on the pickup's pole.
vehicle::Input driven_by(const State& state, const vehicle::Input& driver) noexcept {
    switch (state.stage) {
        case Stage::kParked:
        case Stage::kPickedUp:
        case Stage::kTowedBack:
            // Idling in neutral: the engine cools down on the way back, the
            // sled finishes driving back once the tractor is there.
            return {.pull_on = false};
        case Stage::kClearingTheSled:
            return state.cleared || state.run.broke != engine::Breakage::kNone
                       ? vehicle::Input{.brake_left = 1.0, .brake_right = 1.0}
                       : driver;
        default:
            return driver;
    }
}

}  // namespace

pull::Output step(State& state, const pull::Model& model, const run::Rules& rules,
                  const Parking& parking, vehicle::Input input, double dt_s) noexcept {
    pull::State& pull = state.run.pull;
    if (state.stage == Stage::kPulling) {
        return step_the_pull(state, model, rules, parking, input, dt_s);
    }
    if (state.stage == Stage::kParked && !state.from_the_parking) {
        return {};
    }
    input = driven_by(state, input);
    // Past a full pull the sled rolls on, and the pull's rules with it,
    // until it stops.
    input.pull_on = pull_rules_apply(state);
    restart_if_stalled(state.run, model, input);
    const chassis::State before = pull.tractor.chassis;
    const pull::Output out = pull::step(pull, model, input, dt_s);
    state.sled_back = state.sled_back || (pull.sled_mode == pull::SledMode::kDrivingBack &&
                                          pull.sled.position_m == model.sled_start_m() &&
                                          pull.sled.velocity_m_s == 0.0);

    switch (state.stage) {
        case Stage::kToTheSled:
            if (hooks_on(model, pull)) {
                pull.hooked = true;
                state.stage = Stage::kTakingUpSlack;
            }
            break;
        case Stage::kTakingUpSlack:
            if (taken_up(model, pull, out.chain)) {
                state.ready_steps = 0;
                state.stage = Stage::kWaitingForTheFlag;
            }
            break;
        case Stage::kWaitingForTheFlag:
            wait_for_the_flag(state, model, input, dt_s);
            break;
        case Stage::kReleasing:
            call_the_pickup(state, model, rules, parking, dt_s);
            release(state, model, rules, parking);
            break;
        case Stage::kToTheParking:
            if (parked(model, pull, parking)) {
                state.stage = Stage::kParked;
            }
            break;
        case Stage::kClearingTheSled:
            clear_the_sled(state, model, rules, parking, dt_s);
            break;
        case Stage::kPickedUp:
        case Stage::kTowedBack:
            be_towed(state, model, rules, parking, before, dt_s);
            break;
        case Stage::kPulling:
        case Stage::kParked:
            break;
    }
    return out;
}

}  // namespace tp::turn
