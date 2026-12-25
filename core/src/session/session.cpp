#include "tp/core/session/session.hpp"

#include "tp/core/chassis/chassis.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/math/trig.hpp"
#include "tp/core/soil/soil.hpp"
#include "tp/core/terrain/terrain.hpp"
#include "tp/core/tow/tow.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace tp::session {

namespace {

std::optional<FixedStepClock> make_clock(const Setup& setup) noexcept {
    return FixedStepClock::create(
        {.step_ns = kSimulationStepNs, .max_steps_per_advance = setup.max_steps_per_frame});
}

// std::lerp: exactly `to` at alpha 1 and monotonic in alpha, where
// from + alpha * (to - from) can miss `to` by a few ulp.
double lerp(double from, double to, double alpha) noexcept {
    return std::lerp(from, to, alpha);
}

// Between two headings the short way round: a tractor towed back up the
// track turns past ±π.
double turn_between(double from_rad, double to_rad, double alpha) noexcept {
    constexpr double kPi = std::numbers::pi;
    if (std::abs(to_rad - from_rad) <= kPi) {
        return lerp(from_rad, to_rad, alpha);
    }
    const double turned_rad = std::remainder(to_rad - from_rad, 2.0 * kPi);
    return std::remainder(from_rad + alpha * turned_rad, 2.0 * kPi);
}

Pickup blend(const Pickup& from, const Pickup& to, double alpha) noexcept {
    Pickup out = to;
    if (!from.present) {
        return out;
    }
    out.x_m = lerp(from.x_m, to.x_m, alpha);
    out.y_m = lerp(from.y_m, to.y_m, alpha);
    out.heading_rad = turn_between(from.heading_rad, to.heading_rad, alpha);
    out.speed_m_s = lerp(from.speed_m_s, to.speed_m_s, alpha);
    out.curvature_per_m = lerp(from.curvature_per_m, to.curvature_per_m, alpha);
    out.raised = lerp(from.raised, to.raised, alpha);
    out.rear_ground_m = lerp(from.rear_ground_m, to.rear_ground_m, alpha);
    out.front_ground_m = lerp(from.front_ground_m, to.front_ground_m, alpha);
    return out;
}

}  // namespace

std::optional<SetupError> validate(const Setup& setup) noexcept {
    if (vehicle::validate(setup.tractor)) {
        return SetupError::kTractor;
    }
    if (sled::validate(setup.sled)) {
        return SetupError::kSled;
    }
    if (track::validate(setup.ground)) {
        return SetupError::kTrack;
    }
    if (run::validate(setup.rules)) {
        return SetupError::kRules;
    }
    if (setup.layout == Layout::kEasy && controls::validate(setup.easy)) {
        return SetupError::kEasyControls;
    }
    if (setup.layout == Layout::kPro && controls::validate(setup.pro)) {
        return SetupError::kProControls;
    }
    // The whole tractor beside the lane: its rear tires' outer edges, from
    // the rear tires' back to the front tires' front.
    if (setup.parking &&
        turn::validate(*setup.parking, setup.rules, vehicle::footprint(setup.tractor))) {
        return SetupError::kParking;
    }
    if (setup.parking && setup.sled.body.length_m > 0.0) {
        // The pull alone starts hooked on: the fenders matter only backing up.
        const double stop_m = turn::fender_stop_m(setup.tractor, setup.sled.body);
        if (stop_m <= 0.0 || stop_m >= setup.sled.chain.length_m) {
            return SetupError::kFenders;
        }
    }
    if (!make_clock(setup)) {
        return SetupError::kMaxStepsPerFrame;
    }
    if (!std::isfinite(setup.start_y_m) ||
        std::abs(setup.start_y_m) > run::max_start_offset_m(setup.tractor, setup.rules)) {
        return SetupError::kStartPosition;
    }
    if (!collision::valid(setup.solids)) {
        return SetupError::kSolids;
    }
    if (!terrain::valid(setup.pile)) {
        return SetupError::kPile;
    }
    return std::nullopt;
}

Snapshot blend(const Snapshot& from, const Snapshot& to, double alpha) noexcept {
    Snapshot out = to;
    out.time_s = lerp(from.time_s, to.time_s, alpha);
    out.tractor_x_m = lerp(from.tractor_x_m, to.tractor_x_m, alpha);
    out.tractor_y_m = lerp(from.tractor_y_m, to.tractor_y_m, alpha);
    out.tractor_heading_rad = turn_between(from.tractor_heading_rad, to.tractor_heading_rad, alpha);
    out.tractor_pitch_rad = lerp(from.tractor_pitch_rad, to.tractor_pitch_rad, alpha);
    out.tractor_speed_m_s = lerp(from.tractor_speed_m_s, to.tractor_speed_m_s, alpha);
    out.steering_rad = lerp(from.steering_rad, to.steering_rad, alpha);
    out.rear_left_omega_rad_s = lerp(from.rear_left_omega_rad_s, to.rear_left_omega_rad_s, alpha);
    out.rear_right_omega_rad_s =
        lerp(from.rear_right_omega_rad_s, to.rear_right_omega_rad_s, alpha);
    out.slip_ratio = lerp(from.slip_ratio, to.slip_ratio, alpha);
    out.front_axle_load_n = lerp(from.front_axle_load_n, to.front_axle_load_n, alpha);
    out.rear_tire_deflection_m =
        lerp(from.rear_tire_deflection_m, to.rear_tire_deflection_m, alpha);
    out.front_tire_deflection_m =
        lerp(from.front_tire_deflection_m, to.front_tire_deflection_m, alpha);
    out.rear_sink_m = lerp(from.rear_sink_m, to.rear_sink_m, alpha);
    out.rear_ground_m = lerp(from.rear_ground_m, to.rear_ground_m, alpha);
    out.front_ground_m = lerp(from.front_ground_m, to.front_ground_m, alpha);
    out.engine_omega_rad_s = lerp(from.engine_omega_rad_s, to.engine_omega_rad_s, alpha);
    out.boost = lerp(from.boost, to.boost, alpha);
    out.fuel = lerp(from.fuel, to.fuel, alpha);
    out.engine_power_w = lerp(from.engine_power_w, to.engine_power_w, alpha);
    out.throttle = lerp(from.throttle, to.throttle, alpha);
    out.clutch_pedal = lerp(from.clutch_pedal, to.clutch_pedal, alpha);
    out.sled_x_m = lerp(from.sled_x_m, to.sled_x_m, alpha);
    out.pulled_m = lerp(from.pulled_m, to.pulled_m, alpha);
    out.sled_y_m = lerp(from.sled_y_m, to.sled_y_m, alpha);
    out.sled_heading_rad = lerp(from.sled_heading_rad, to.sled_heading_rad, alpha);
    out.sled_speed_m_s = lerp(from.sled_speed_m_s, to.sled_speed_m_s, alpha);
    out.box_ahead_of_wheels_m = lerp(from.box_ahead_of_wheels_m, to.box_ahead_of_wheels_m, alpha);
    out.pushdown = lerp(from.pushdown, to.pushdown, alpha);
    out.pan_back_up = lerp(from.pan_back_up, to.pan_back_up, alpha);
    out.berm_m3 = lerp(from.berm_m3, to.berm_m3, alpha);
    out.berm_x_m = lerp(from.berm_x_m, to.berm_x_m, alpha);
    out.berm_y_m = lerp(from.berm_y_m, to.berm_y_m, alpha);
    out.chain_tension_n = lerp(from.chain_tension_n, to.chain_tension_n, alpha);
    out.hitch_to_hook_m = lerp(from.hitch_to_hook_m, to.hitch_to_hook_m, alpha);
    out.hitch_along_m = lerp(from.hitch_along_m, to.hitch_along_m, alpha);
    out.hitch_across_m = lerp(from.hitch_across_m, to.hitch_across_m, alpha);
    out.chain_slack_m = lerp(from.chain_slack_m, to.chain_slack_m, alpha);
    out.flag_progress = lerp(from.flag_progress, to.flag_progress, alpha);
    out.clear_to_go_m = lerp(from.clear_to_go_m, to.clear_to_go_m, alpha);
    out.make_room_m = lerp(from.make_room_m, to.make_room_m, alpha);
    out.pickup = blend(from.pickup, to.pickup, alpha);
    return out;
}

std::optional<Session> Session::create(const Setup& setup) noexcept {
    if (validate(setup)) {
        return std::nullopt;
    }
    const std::optional<pull::Model> model = pull::Model::create({.tractor = setup.tractor,
                                                                  .sled = setup.sled,
                                                                  .track = setup.ground,
                                                                  .start_y_m = setup.start_y_m,
                                                                  .solids = setup.solids,
                                                                  .pile = setup.pile});
    const std::optional<FixedStepClock> clock = make_clock(setup);
    if (!model || !clock) {
        return std::nullopt;
    }
    return Session{*model, setup, *clock};
}

Session::Session(const pull::Model& model, const Setup& setup, const FixedStepClock& clock) noexcept
    : model_(model),
      rules_(setup.rules),
      parking_(setup.parking.value_or(turn::Parking{})),
      layout_(setup.layout),
      easy_(setup.easy),
      pro_(setup.pro),
      clock_(clock),
      turn_(setup.parking ? turn::from_the_parking(model, *setup.parking, setup.breakdown)
                          : turn::at_the_line(model, setup.breakdown)),
      assist_(),
      input_(),
      output_(),
      log_every_steps_(static_cast<std::uint64_t>(
          std::max(std::llround(kLogInterval_s / clock.step_s()), 1LL))) {
    show_at_rest();
}

void Session::show_at_rest() noexcept {
    // Before the first step the weight box stands where it starts, and the
    // tractor stands on its tires at rest.
    output_ = {};
    output_.sled.box_ahead_of_wheels_m = model_.sled().box_start_ahead_of_wheels_m;
    output_.tractor.axle_loads = chassis::axle_loads_at_rest(model_.tractor().params().chassis);
    current_ = snapshot();
    previous_ = current_;
}

Frame Session::advance(const Controls& controls, std::int64_t elapsed_ns) noexcept {
    const FixedStepClock::Advance time = clock_.advance(elapsed_ns);
    if (time.steps > 0) {
        // Only the last two steps are drawn: their snapshots are all that
        // is taken.
        for (std::uint32_t i = 1; i < time.steps; ++i) {
            step(controls);
        }
        previous_ = snapshot();
        step(controls);
        current_ = snapshot();
    }
    return {.steps = time.steps, .dropped_ns = time.dropped_ns};
}

void Session::restart() noexcept {
    if (!may_restart()) {
        return;
    }
    turn::restart(turn_, model_);
    assist_ = {};
    input_ = {};
    log_.clear();
    log_steps_ = 0;
    log_ended_ = false;
    show_at_rest();
}

void Session::step(const Controls& controls) noexcept {
    if (over() && !turn_.from_the_parking) {
        // Over: nothing moves, and the last step's output stays.
        return;
    }
    const vehicle::Params& tractor = model_.tractor().params();
    const double dt_s = clock_.step_s();
    if (layout_ == Layout::kEasy) {
        const controls::EasyInput easy{
            .throttle = controls.throttle, .gear = controls.gear, .steering = controls.steering};
        input_ = controls::easy(easy, easy_, assist_, tractor, turn_.run.pull.tractor, dt_s);
    } else {
        const controls::ProInput pro{.throttle = controls.throttle,
                                     .clutch_pedal = controls.clutch_pedal,
                                     .gear = controls.gear,
                                     .steering = controls.steering,
                                     .brake_left = controls.brake_left,
                                     .brake_right = controls.brake_right};
        input_ = controls::pro(pro, pro_, assist_, tractor, turn_.run.pull.tractor, dt_s);
        // Outside the pull the pedals are latched together, as on a road
        // tractor: either brakes both. In the pull, until the sled stops,
        // they are each side's, to steer the tractor on the track.
        if (!turn::pull_rules_apply(turn_)) {
            const double both = std::max(input_.brake_left, input_.brake_right);
            input_.brake_left = both;
            input_.brake_right = both;
        }
    }
    const std::uint64_t pull_steps = turn_.run.steps;
    const bool rolling_on = turn_.run.result.has_value() && sled_rolls_on();
    output_ = turn::step(turn_, model_, rules_, parking_, input_, dt_s);
    // The log runs with the pull's clock and on past its result while the
    // sled still rolls on the chain (in a whole turn: past a full pull's
    // line, past a disqualification), until it stops.
    if (turn_.run.steps != pull_steps || rolling_on) {
        ++log_steps_;
        log_step();
    }
}

bool Session::sled_rolls_on() const noexcept {
    // Whatever the result (a full pull, a disqualification): the run goes
    // on while the sled still moves on the chain.
    return turn::pull_rules_apply(turn_) && turn_.run.pull.sled.velocity_m_s > 0.0;
}

void Session::log_step() noexcept {
    const bool ended = turn_.run.result.has_value() && !sled_rolls_on();
    if (log_ended_ || (!ended && log_steps_ % log_every_steps_ != 0)) {
        return;
    }
    log_ended_ = ended;
    const LogSample sample = sample_of(turn_.run, model_, output_, input_,
                                       static_cast<double>(log_steps_) * clock_.step_s());
    if (ended) {
        log_.record_end(sample);
    } else {
        log_.record(sample);
    }
}

Pickup Session::pickup() const noexcept {
    if (!turn::to_be_towed(turn_, parking_)) {
        return {};
    }
    const tow::State& tow = turn_.tow;
    const tow::Pose at = tow.phase == tow::Phase::kWaiting
                             ? tow::waiting_place(turn::tow_site(model_, rules_, parking_))
                             : tow.pickup;
    const math::SinCos heading = math::sin_cos_any(at.heading_rad);
    const terrain::Mound& pile = model_.pile();
    return {.present = true,
            .x_m = at.x_m - model_.start_line_m(),
            .y_m = at.y_m,
            .heading_rad = at.heading_rad,
            .speed_m_s = tow.speed_m_s,
            .curvature_per_m = tow.curvature_per_m,
            .raised = tow.raised,
            .rear_ground_m = terrain::spot(pile, at.x_m, at.y_m).height_m,
            .front_ground_m = terrain::spot(pile, at.x_m + tow::kWheelbase_m * heading.cos,
                                            at.y_m + tow::kWheelbase_m * heading.sin)
                                  .height_m};
}

Snapshot Session::snapshot() const noexcept {
    const pull::State& pull = turn_.run.pull;
    const vehicle::State& tractor = pull.tractor;
    const chassis::State& body = tractor.chassis;
    const double start_m = model_.start_line_m();
    const double axle_rad_s = tractor.driveline.output_omega_rad_s;
    const chassis::Relief relief = pull::relief(model_, pull);
    const sled::Heap berm = pull::berm(model_, pull);
    const turn::HitchToHook gap = turn::hitch_to_hook(model_, pull);
    const vehicle::TireDeflections squashed =
        vehicle::tire_deflections(model_.tractor().params(), output_.tractor.axle_loads);
    // None before the tractor stands ready, all of it once the flag is
    // green.
    double flag_progress = 1.0;
    if (turn_.stage == turn::Stage::kToTheSled || turn_.stage == turn::Stage::kTakingUpSlack) {
        flag_progress = 0.0;
    } else if (turn_.stage == turn::Stage::kWaitingForTheFlag) {
        flag_progress = std::min(
            static_cast<double>(turn_.ready_steps) * clock_.step_s() / turn::kFlagAfter_s, 1.0);
    }
    return {.time_s = static_cast<double>(turn_.run.steps) * clock_.step_s(),
            .stage = turn_.stage,
            .tractor_x_m = body.position_m - start_m,
            .tractor_y_m = body.lateral_position_m,
            .tractor_heading_rad = body.heading_rad,
            .tractor_pitch_rad = body.pitch_rad,
            .tractor_speed_m_s = body.velocity_m_s,
            .steering_rad = input_.steering_rad,
            .rear_left_omega_rad_s = axle_rad_s - tractor.differential_rad_s,
            .rear_right_omega_rad_s = axle_rad_s + tractor.differential_rad_s,
            .slip_ratio = output_.tractor.slip_ratio,
            .front_axle_load_n = output_.tractor.axle_loads.front_n,
            .rear_tire_deflection_m = chassis::rear_tires_deflection_m(
                model_.tractor().params().chassis, body, relief.rear),
            .front_tire_deflection_m = squashed.front_m,
            .rear_sink_m = body.rear_sink_m,
            .rear_ground_m = relief.rear.height_m,
            .front_ground_m = relief.front.height_m,
            .engine_omega_rad_s = tractor.engine.omega_rad_s,
            .engine_running = tractor.engine.running,
            .boost = tractor.engine.boost,
            .fuel = output_.tractor.engine.fuel,
            .engine_power_w =
                engine::output_power_w(output_.tractor.engine, tractor.engine.omega_rad_s),
            .gear = tractor.driveline.gear,
            .lowest_gear = driveline::lowest_gear(tractor.driveline, model_.tractor().driveline()),
            .throttle = input_.throttle,
            .clutch_pedal = input_.clutch_pedal,
            .sled_x_m = pull.sled.position_m - start_m,
            .pulled_m = pull.sled.position_m - model_.sled_start_m(),
            .sled_y_m = pull.sled.lateral_position_m,
            .sled_heading_rad = pull.sled.heading_rad,
            .sled_speed_m_s = pull.sled.velocity_m_s,
            .box_ahead_of_wheels_m = output_.sled.box_ahead_of_wheels_m,
            .pushdown = output_.sled.pushdown,
            .pan_back_up = output_.sled.pan_back_up,
            .berm_m3 = berm.mass_kg / soil::kLooseDensity_kg_m3,
            .berm_x_m = berm.x_m - start_m,
            .berm_y_m = berm.y_m,
            .berm_heading_sin = berm.heading.sin,
            .berm_heading_cos = berm.heading.cos,
            .chain_tension_n = output_.chain.tension_n,
            .chain_hooked = pull.hooked,
            .hitch_to_hook_m = gap.distance_m,
            .hitch_along_m = gap.along_m,
            .hitch_across_m = gap.across_m,
            .chain_slack_m = turn::chain_slack_m(model_, pull),
            .flag_progress = flag_progress,
            .sled_back = turn_.sled_back,
            .pull_rules = turn::pull_rules_apply(turn_),
            .clear_to_go_m = turn::clear_to_go_m(turn_),
            .make_room_m = turn::make_room_m(turn_, model_, rules_, parking_),
            .pickup = pickup()};
}

run::Result Session::so_far() const noexcept {
    if (turn_.run.result) {
        return *turn_.run.result;
    }
    return {.stress = turn_.run.stress, .breakage = turn_.run.broke};
}

std::uint64_t Session::hash() const noexcept {
    hash::Fnv1a hash;
    turn::hash_append(hash, turn_);
    controls::hash_append(hash, assist_);
    return hash.value();
}

}  // namespace tp::session
