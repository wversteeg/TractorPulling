#include "tractor_pull_run.hpp"

#include "tp/core/chassis/chassis.hpp"
#include "tp/core/collision/collision.hpp"
#include "tp/core/crew/log_reading.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/track/track.hpp"
#include "tp/core/turn/turn.hpp"
#include "tp/core/units/constants.hpp"
#include "tp/core/units/conversions.hpp"
#include "tp/data/controls/controls_loader.hpp"
#include "tp/data/crew/log_reading_loader.hpp"
#include "tp/data/files.hpp"
#include "tp/data/result.hpp"
#include "tp/data/session/run_setup.hpp"
#include "tp/data/sled/sled_loader.hpp"
#include "tp/data/track/track_loader.hpp"
#include "tp/data/vehicle/tractor_loader.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "godot_files.hpp"
#include "tractor_pull_event.hpp"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace tp::godot_binding {

namespace {

std::string to_std(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data()};
}

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str());
}

// `value` in as many significant digits as it takes to read it back
// exactly (17 for a double).
std::string exact_text(double value, int digits) {
    std::ostringstream text;
    text.imbue(std::locale::classic());
    text << std::setprecision(digits) << value;
    return text.str();
}

// GDScript's integers are 64-bit: held to the int range before they narrow,
// so an out-of-range gear is held to the gearbox by the session, not wrapped
// into another gear.
constexpr std::int64_t kMinGear = std::numeric_limits<int>::min();
constexpr std::int64_t kMaxGear = std::numeric_limits<int>::max();

const char* ending_name(run::Ending ending) {
    switch (ending) {
        case run::Ending::kFullPull:
            return "full_pull";
        case run::Ending::kStalled:
            return "stalled";
        case run::Ending::kSpunOut:
            return "spun_out";
        case run::Ending::kStopped:
            return "stopped";
        case run::Ending::kTimedOut:
            return "timed_out";
        case run::Ending::kOutOfBounds:
            return "out_of_bounds";
        case run::Ending::kEngineBroke:
            return "engine_broke";
    }
    return "unknown";
}

const char* describe(session::SetupError error) {
    switch (error) {
        case session::SetupError::kTractor:
            return "invalid tractor";
        case session::SetupError::kSled:
            return "invalid sled";
        case session::SetupError::kTrack:
            return "invalid track";
        case session::SetupError::kRules:
            return "invalid run rules";
        case session::SetupError::kEasyControls:
            return "invalid easy controls";
        case session::SetupError::kProControls:
            return "invalid pro controls";
        case session::SetupError::kParking:
            return "the parking must be beside the track, out of the lane";
        case session::SetupError::kFenders:
            return "the sled's fenders stop this tractor out of the chain's reach";
        case session::SetupError::kMaxStepsPerFrame:
            return "invalid steps per frame";
        case session::SetupError::kStartPosition:
            return "the sled must start well inside the lane";
        case session::SetupError::kSolids:
            return "invalid solids round the track";
        case session::SetupError::kPile:
            return "invalid pile past the track's end";
    }
    return "invalid setup";
}

const char* stage_name(turn::Stage stage) {
    switch (stage) {
        case turn::Stage::kToTheSled:
            return "to_the_sled";
        case turn::Stage::kTakingUpSlack:
            return "taking_up_slack";
        case turn::Stage::kWaitingForTheFlag:
            return "waiting_for_the_flag";
        case turn::Stage::kPulling:
            return "pulling";
        case turn::Stage::kReleasing:
            return "releasing";
        case turn::Stage::kToTheParking:
            return "to_the_parking";
        case turn::Stage::kParked:
            return "parked";
        case turn::Stage::kClearingTheSled:
            return "clearing_the_sled";
        case turn::Stage::kPickedUp:
            return "picked_up";
        case turn::Stage::kTowedBack:
            return "towed_back";
    }
    return "unknown";
}

}  // namespace

godot::String TractorPullRun::setup(const godot::String& tractor_path,
                                    const godot::String& sled_path, const godot::String& track_path,
                                    const godot::String& controls_path) {
    reset();
    const data::ReadFile read = read_godot_file;
    const auto tractor = data::load_tractor(to_std(tractor_path), read);
    if (!tractor) {
        return to_godot(tractor.error().message);
    }
    const auto sled = data::load_sled(to_std(sled_path), read);
    if (!sled) {
        return to_godot(sled.error().message);
    }
    const auto track = data::load_track(to_std(track_path), read);
    if (!track) {
        return to_godot(track.error().message);
    }
    return start(data::run_setup(tractor.value(), sled.value(), track.value()), controls_path,
                 read);
}

godot::String TractorPullRun::setup_event_pull(const godot::Ref<TractorPullEvent>& event,
                                               const godot::String& controls_path) {
    reset();
    if (event.is_null()) {
        return "no event";
    }
    const std::optional<session::Setup> setup = event->player_setup();
    if (!setup) {
        return "no pull of the player's is due";
    }
    godot::String error = start(*setup, controls_path, read_godot_file, event->towed_back());
    if (error.is_empty()) {
        event_pull_ = event->pull_key();
    }
    return error;
}

godot::String TractorPullRun::setup_practice(const godot::Ref<TractorPullEvent>& event,
                                             const godot::String& controls_path,
                                             const godot::String& track_path) {
    reset();
    if (event.is_null()) {
        return "no event";
    }
    std::optional<data::Track> track;
    if (!track_path.is_empty()) {
        auto loaded = data::load_track(to_std(track_path), read_godot_file);
        if (!loaded) {
            return to_godot(loaded.error().message);
        }
        track = std::move(loaded).value();
    }
    const std::optional<session::Setup> setup = event->practice_setup(track ? &*track : nullptr);
    if (!setup) {
        return "no event to practise at";
    }
    return start(*setup, controls_path, read_godot_file, event->towed_back());
}

void TractorPullRun::reset() {
    session_.reset();
    frames_.clear();
    setup_.reset();
    event_pull_.reset();
    dropped_ns_ = 0;
}

godot::String TractorPullRun::start(session::Setup setup, const godot::String& controls_path,
                                    const data::ReadFile& read, bool towed_back) {
    if (parking_) {
        // Right of the lane: y is negative, past the right-hand chalk line.
        setup.parking =
            turn::Parking{.x_m = parking_->x_m,
                          .y_m = -(0.5 * setup.rules.lane_width_m + parking_->right_of_lane_m),
                          .heading_rad = parking_->heading_rad,
                          .towed_back = towed_back};
    }
    if (!controls_path.is_empty()) {
        const auto controls = data::load_control_layout(to_std(controls_path), read);
        if (!controls) {
            return to_godot(controls.error().message);
        }
        setup.layout = controls.value().layout;
        setup.easy = controls.value().easy;
        setup.pro = controls.value().pro;
    }
    if (const auto error = session::validate(setup)) {
        return describe(*error);
    }
    session_ = session::Session::create(setup);
    frames_.clear();
    if (session_) {
        setup_ = setup;
    }
    return session_ ? godot::String{} : godot::String{"inconsistent tractor, sled or track"};
}

void TractorPullRun::set_parking(double x_m, double right_of_lane_m, double heading_rad) {
    // Kept as given; start() places it beside the setup's lane.
    parking_ = ParkingBesideLane{
        .x_m = x_m, .right_of_lane_m = right_of_lane_m, .heading_rad = heading_rad};
}

void TractorPullRun::clear_parking() {
    parking_.reset();
}

godot::String TractorPullRun::set_solids(const godot::Array& solids, const godot::Array& parked) {
    if (!setup_ || !frames_.empty()) {
        return "the solids are placed after a setup, before the run starts";
    }
    session::Setup setup = *setup_;
    setup.solids = {};
    const auto add = [&](const collision::Solid& solid) {
        if (setup.solids.count == collision::kMaxSolids) {
            return false;
        }
        setup.solids.at[setup.solids.count] = solid;
        ++setup.solids.count;
        return true;
    };
    bool fits = true;
    for (const godot::Variant& given : solids) {
        const godot::Dictionary solid = given;
        fits = add({.x_m = solid.get("x_m", 0.0),
                    .y_m = solid.get("y_m", 0.0),
                    .heading_rad = solid.get("heading_rad", 0.0),
                    .length_m = solid.get("length_m", 0.0),
                    .width_m = solid.get("width_m", 0.0)}) &&
               fits;
    }
    for (const godot::Variant& given : parked) {
        const godot::Vector3 at = given;
        fits = add(pull::parked(setup.tractor, static_cast<double>(at.x), static_cast<double>(at.y),
                                static_cast<double>(at.z))) &&
               fits;
    }
    if (!fits) {
        return "too many solids round the track";
    }
    return rebuild(setup);
}

godot::String TractorPullRun::set_pile(const godot::Dictionary& pile) {
    if (!setup_ || !frames_.empty()) {
        return "the pile is placed after a setup, before the run starts";
    }
    session::Setup setup = *setup_;
    const double length_m = pile.get("length_m", 0.0);
    const double ridge_m = pile.get("ridge_m", 0.0);
    setup.pile = {.x_m = pile.get("x_m", 0.0),
                  .height_m = pile.get("height_m", 0.0),
                  .half_length_m = 0.5 * length_m,
                  .half_width_m = 0.5 * ridge_m,
                  .end_length_m = pile.get("end_m", 0.0)};
    return rebuild(setup);
}

godot::String TractorPullRun::rebuild(const session::Setup& setup) {
    if (const auto error = session::validate(setup)) {
        return describe(*error);
    }
    session_ = session::Session::create(setup);
    setup_ = setup;
    return session_ ? godot::String{} : godot::String{"inconsistent tractor, sled or track"};
}

void TractorPullRun::set_controls(double throttle, double clutch_pedal, std::int64_t gear,
                                  double steering, double brake_left, double brake_right) {
    controls_ = {.throttle = throttle,
                 .clutch_pedal = clutch_pedal,
                 .gear = static_cast<int>(std::clamp<std::int64_t>(gear, kMinGear, kMaxGear)),
                 .steering = steering,
                 .brake_left = brake_left,
                 .brake_right = brake_right};
}

std::int64_t TractorPullRun::advance(std::int64_t elapsed_ns) {
    if (!session_) {
        return 0;
    }
    frames_.push_back(
        {.kind = FrameKind::kAdvance, .elapsed_ns = elapsed_ns, .controls = controls_});
    const session::Frame frame = session_->advance(controls_, elapsed_ns);
    dropped_ns_ = frame.dropped_ns;
    return frame.steps;
}

std::int64_t TractorPullRun::get_dropped_ns() const {
    return dropped_ns_;
}

godot::Dictionary TractorPullRun::get_snapshot() const {
    godot::Dictionary out;
    if (!session_ || !setup_) {
        return out;
    }
    const session::Snapshot s =
        session::blend(session_->previous(), session_->current(), session_->alpha());
    out["time_s"] = s.time_s;
    out["tractor_x_m"] = s.tractor_x_m;
    out["tractor_y_m"] = s.tractor_y_m;
    out["tractor_heading_rad"] = s.tractor_heading_rad;
    out["tractor_pitch_rad"] = s.tractor_pitch_rad;
    out["tractor_speed_m_s"] = s.tractor_speed_m_s;
    out["steering_rad"] = s.steering_rad;
    out["rear_left_omega_rad_s"] = s.rear_left_omega_rad_s;
    out["rear_right_omega_rad_s"] = s.rear_right_omega_rad_s;
    out["slip_ratio"] = s.slip_ratio;
    out["front_axle_load_n"] = s.front_axle_load_n;
    out["rear_tire_deflection_m"] = s.rear_tire_deflection_m;
    out["front_tire_deflection_m"] = s.front_tire_deflection_m;
    out["rear_sink_m"] = s.rear_sink_m;
    out["rear_ground_m"] = s.rear_ground_m;
    out["front_ground_m"] = s.front_ground_m;
    out["engine_omega_rad_s"] = s.engine_omega_rad_s;
    out["engine_running"] = s.engine_running;
    out["boost"] = s.boost;
    out["fuel"] = s.fuel;
    out["engine_power_w"] = s.engine_power_w;
    out["gear"] = s.gear;
    out["lowest_gear"] = s.lowest_gear;
    out["throttle"] = s.throttle;
    out["clutch_pedal"] = s.clutch_pedal;
    out["sled_x_m"] = s.sled_x_m;
    out["pulled_m"] = s.pulled_m;
    out["sled_y_m"] = s.sled_y_m;
    out["sled_heading_rad"] = s.sled_heading_rad;
    out["sled_speed_m_s"] = s.sled_speed_m_s;
    out["box_ahead_of_wheels_m"] = s.box_ahead_of_wheels_m;
    out["pushdown"] = s.pushdown;
    out["pan_back_up"] = s.pan_back_up;
    out["berm_m3"] = s.berm_m3;
    out["berm_x_m"] = s.berm_x_m;
    out["berm_y_m"] = s.berm_y_m;
    out["berm_heading_rad"] = std::atan2(s.berm_heading_sin, s.berm_heading_cos);
    out["chain_tension_n"] = s.chain_tension_n;
    out["stage"] = stage_name(s.stage);
    // To be towed back: how far still to drive clear of the sled.
    out["clear_to_go_m"] = s.clear_to_go_m;
    out["make_room_m"] = s.make_room_m;
    out["chain_hooked"] = s.chain_hooked;
    out["pull_rules"] = s.pull_rules;
    out["hitch_to_hook_m"] = s.hitch_to_hook_m;
    out["hitch_along_m"] = s.hitch_along_m;
    out["hitch_across_m"] = s.hitch_across_m;
    out["chain_slack_m"] = s.chain_slack_m;
    out["flag_progress"] = s.flag_progress;
    out["sled_back"] = s.sled_back;
    // The pickup tractor (session::Pickup); empty where there is none.
    godot::Dictionary pickup;
    if (s.pickup.present) {
        pickup["x_m"] = s.pickup.x_m;
        pickup["y_m"] = s.pickup.y_m;
        pickup["heading_rad"] = s.pickup.heading_rad;
        pickup["speed_m_s"] = s.pickup.speed_m_s;
        pickup["curvature_per_m"] = s.pickup.curvature_per_m;
        pickup["raised"] = s.pickup.raised;
        pickup["rear_ground_m"] = s.pickup.rear_ground_m;
        pickup["front_ground_m"] = s.pickup.front_ground_m;
    }
    out["pickup"] = pickup;
    return out;
}

// The tread's name, for drawing (tire::Tread, from the tire's file).
const char* TractorPullRun::tread_name(tire::Tread tread) {
    switch (tread) {
        case tire::Tread::kCut:
            return "cut";
        case tire::Tread::kPuller:
            return "puller";
        case tire::Tread::kRadial:
            return "radial";
        case tire::Tread::kFarm:
            break;
    }
    return "farm";
}

godot::Dictionary TractorPullRun::tractor_dimensions(const vehicle::Params& as_given) {
    godot::Dictionary out;
    // Riding on its rear tires, as the simulation has it.
    const vehicle::Params tractor = vehicle::with_tire_springs(as_given);
    const chassis::Params& chassis = tractor.chassis;
    out["wheelbase_m"] = chassis.wheelbase_m;
    // The rear axle's height at rest on its tires as measured: the body's
    // heights hang from it.
    out["rear_axle_height_m"] =
        chassis.rear_axle_height_m - chassis.rear_tires_measured_deflection_m;
    // Where it stands at rest as tuned: the weights and the tires'
    // pressure let it sit lower or higher than as measured.
    out["rear_axle_rest_height_m"] =
        chassis.rear_axle_height_m - chassis::rear_tires_rest_deflection_m(chassis);
    out["rear_track_m"] = chassis.rear_track_m;
    out["front_track_m"] = chassis.front_track_m;
    out["pickup_hook_ahead_m"] = vehicle::pickup_hook_ahead_m(tractor);
    out["rear_tire_radius_m"] = tractor.rear_tire.size.radius_m;
    out["rear_tire_width_m"] = tractor.rear_tire.size.section_width_m;
    out["rear_tire_tread"] = tread_name(tractor.rear_tire.tread);
    out["front_tire_radius_m"] = tractor.front_tire.radius_m;
    out["front_tire_width_m"] = tractor.front_tire.section_width_m;
    out["hitch_behind_rear_axle_m"] = chassis.hitch_behind_rear_axle_m;
    out["hitch_height_m"] = chassis.hitch_height_m;
    out["protection"] = chassis.protection == chassis::Protection::kRollBar ? "roll_bar" : "cab";
    out["wheelie_bar_behind_rear_axle_m"] = chassis.wheelie_bar.behind_rear_axle_m;
    out["wheelie_bar_tip_height_m"] = chassis.wheelie_bar.tip_height_m;
    // How far the nose may come up before it stands on the bar: the HUD
    // shows how high it is against it.
    out["wheelie_bar_contact_pitch_rad"] = chassis::wheelie_bar_contact_pitch_rad(chassis);
    // The weights as the puller set them, for drawing: how much, and where
    // between their rearmost and foremost places (0 to 1).
    out["ballast_mass_kg"] = chassis.ballast.mass_kg;
    out["ballast_position"] = chassis.ballast.position;
    // What the front axle carries at rest, as the tractor is tuned.
    out["front_axle_rest_load_n"] = chassis::axle_loads_at_rest(chassis).front_n;
    // The tires squashed at rest, as tuned: the rear ones as the
    // simulation rides on them; the front ones drawn that much larger than
    // their rolling radius, so that at rest they stand flattened on the
    // ground with the axle where the physics has it.
    const vehicle::TireDeflections at_rest =
        vehicle::tire_deflections(tractor, chassis::axle_loads_at_rest(chassis));
    out["rear_tire_rest_deflection_m"] = chassis::rear_tires_rest_deflection_m(chassis);
    out["front_tire_rest_deflection_m"] = at_rest.front_m;
    out["gear_count"] = static_cast<std::int64_t>(tractor.driveline.gear_count);
    out["has_reverse"] = tractor.driveline.reverse_ratio > 0.0;
    const engine::Params& engine = tractor.engine;
    out["stall_omega_rad_s"] = engine.stall_omega_rad_s;
    out["rated_omega_rad_s"] = engine.rated_omega_rad_s;
    out["full_boost_bar"] = units::pa_to_bar(engine.full_boost_pressure_pa);
    out["high_idle_omega_rad_s"] = engine.high_idle_omega_rad_s;
    out["idle_omega_rad_s"] = engine.idle_omega_rad_s;
    out["engine_cylinders"] = engine.cylinders;
    // The engine's peak power, for how much smoke it makes [W].
    out["max_net_power_w"] = engine::max_net_power_w(engine);
    out["turbo_stages"] = static_cast<std::int64_t>(engine.later_stage_count) + 1;
    // On methanol it burns without soot: a haze and a pale flame.
    out["methanol"] = engine.charge_air && engine.charge_air->methanol;
    const clutch::EngagementRange clutch = clutch::engagement_range(tractor.clutch);
    out["clutch_full_grip_pedal"] = clutch.full_grip_pedal;
    out["clutch_bite_pedal"] = clutch.bite_pedal;
    return out;
}

godot::Dictionary TractorPullRun::get_dimensions() const {
    if (!setup_) {
        return {};
    }
    godot::Dictionary out = tractor_dimensions(setup_->tractor);
    const sled::Params& sled = setup_->sled;
    out["sled_wheel_radius_m"] = sled.wheel.radius_m;
    out["sled_wheel_width_m"] = sled.wheel.section_width_m;
    out["hook_ahead_of_wheels_m"] = sled.hook_ahead_of_wheels_m;
    out["hook_height_m"] = sled.hook_height_m;
    out["pan_ahead_of_wheels_m"] = sled.pan_ahead_of_wheels_m;
    // The knives under the pan, for the furrows they leave.
    out["knives"] = sled.knives.count;
    // The weight box's mass for this pull, as the operator has set it [kg].
    out["box_mass_kg"] = sled.box_mass_kg;
    out["box_start_ahead_of_wheels_m"] = sled.box_start_ahead_of_wheels_m;
    out["box_end_ahead_of_wheels_m"] = sled.box_end_ahead_of_wheels_m;
    // Where the push-down starts and has the wheels fully off, as the sled
    // is set for this pull [m along the track].
    out["pushdown_start_m"] = sled.pushdown_start_m;
    out["pushdown_full_m"] = sled.pushdown_start_m + sled.pushdown_ramp_m;
    out["chain_length_m"] = sled.chain.length_m;
    // How far off the sled's line the hitch may be for the chain to go on.
    out["hook_off_line_m"] = turn::kHookOffLine_m;
    // How much shorter than its length the chain may be to count as tight
    // for the flag.
    out["ready_taut_within_m"] = turn::kReadyTautWithin_m;
    const run::Rules& rules = setup_->rules;
    out["track_length_m"] = rules.track_length_m;
    out["lane_width_m"] = rules.lane_width_m;
    out["full_pull_line_m"] = rules.full_pull_line_m;
    // The track's soil at the start line, for its colour.
    const soil::Composition soil = track::composition_at(setup_->ground, 0.0);
    out["clay_fraction"] = soil.clay_fraction;
    out["moisture"] = soil.moisture;
    out["fender_behind_hook_m"] = setup_->sled.body.front_behind_hook_m;
    out["sled_length_m"] = setup_->sled.body.length_m;
    out["sled_width_m"] = setup_->sled.body.width_m;
    out["take_up_tension_n"] = turn::kTakeUpTension_n;
    out["restart_before_m"] = turn::kRestartBefore_m;
    return out;
}

godot::String TractorPullRun::get_layout() const {
    if (!setup_) {
        return {};
    }
    return setup_->layout == session::Layout::kEasy ? "easy" : "pro";
}

bool TractorPullRun::is_finished() const {
    return session_ && session_->result().has_value();
}

bool TractorPullRun::is_over() const {
    return session_ && session_->over();
}

bool TractorPullRun::may_restart() const {
    return session_ && session_->may_restart();
}

void TractorPullRun::restart() {
    if (session_) {
        frames_.push_back({.kind = FrameKind::kRestart, .elapsed_ns = 0, .controls = {}});
        session_->restart();
    }
}

void TractorPullRun::decline_restart() {
    if (session_) {
        frames_.push_back({.kind = FrameKind::kDeclineRestart, .elapsed_ns = 0, .controls = {}});
        session_->decline_restart();
    }
}

const char* TractorPullRun::frame_kind_name(FrameKind kind) {
    switch (kind) {
        case FrameKind::kAdvance:
            return "advance";
        case FrameKind::kRestart:
            return "restart";
        case FrameKind::kDeclineRestart:
            return "decline_restart";
    }
    return "";
}

godot::Dictionary TractorPullRun::get_frames() const {
    godot::PackedStringArray kinds;
    godot::PackedInt64Array elapsed_ns;
    godot::PackedInt32Array gears;
    godot::PackedFloat64Array throttle;
    godot::PackedFloat64Array clutch_pedal;
    godot::PackedFloat64Array steering;
    godot::PackedFloat64Array brake_left;
    godot::PackedFloat64Array brake_right;
    for (const RecordedFrame& frame : frames_) {
        kinds.push_back(frame_kind_name(frame.kind));
        elapsed_ns.push_back(frame.elapsed_ns);
        gears.push_back(frame.controls.gear);
        throttle.push_back(frame.controls.throttle);
        clutch_pedal.push_back(frame.controls.clutch_pedal);
        steering.push_back(frame.controls.steering);
        brake_left.push_back(frame.controls.brake_left);
        brake_right.push_back(frame.controls.brake_right);
    }
    godot::Dictionary out;
    out["kind"] = kinds;
    out["elapsed_ns"] = elapsed_ns;
    out["gear"] = gears;
    out["throttle"] = throttle;
    out["clutch_pedal"] = clutch_pedal;
    out["steering"] = steering;
    out["brake_left"] = brake_left;
    out["brake_right"] = brake_right;
    return out;
}

godot::Dictionary TractorPullRun::get_result() const {
    godot::Dictionary out;
    if (!session_) {
        return out;
    }
    const std::optional<run::Result>& result = session_->result();
    if (!result) {
        return out;
    }
    out["ending"] = ending_name(result->ending);
    out["distance_m"] = result->distance_m;
    out["full_pull"] = result->ending != run::Ending::kOutOfBounds && setup_ &&
                       result->distance_m >= setup_->rules.full_pull_line_m;
    out["time_s"] = result->time_s;
    out["top_speed_m_s"] = result->top_speed_m_s;
    out["out_of_bounds_at_m"] = result->out_of_bounds_at_m;
    return out;
}

godot::Dictionary TractorPullRun::get_pull_log() const {
    godot::Dictionary out;
    if (!session_ || !setup_) {
        return out;
    }
    const auto samples = session_->pull_log().samples();
    const auto size = static_cast<std::int64_t>(samples.size());
    // A channel: the member `field` of every sample.
    const auto channel = [&](float session::LogSample::*field) {
        godot::PackedFloat32Array values;
        values.resize(size);
        for (std::int64_t i = 0; i < size; ++i) {
            values.set(i, static_cast<double>(samples[static_cast<std::size_t>(i)].*field));
        }
        return values;
    };
    out["time_s"] = channel(&session::LogSample::time_s);
    out["pulled_m"] = channel(&session::LogSample::pulled_m);
    out["ground_speed_m_s"] = channel(&session::LogSample::ground_speed_m_s);
    out["wheel_speed_m_s"] = channel(&session::LogSample::wheel_speed_m_s);
    out["slip_ratio"] = channel(&session::LogSample::slip_ratio);
    out["engine_omega_rad_s"] = channel(&session::LogSample::engine_omega_rad_s);
    out["engine_power_w"] = channel(&session::LogSample::engine_power_w);
    out["boost_pa"] = channel(&session::LogSample::boost_pa);
    // The pressure behind each turbo stage, for an engine with several.
    out["stages"] = static_cast<std::int64_t>(setup_->tractor.engine.later_stage_count) + 1;
    if (setup_->tractor.engine.later_stage_count > 0) {
        for (std::size_t stage = 0; stage <= setup_->tractor.engine.later_stage_count; ++stage) {
            godot::PackedFloat32Array values;
            values.resize(size);
            for (std::int64_t i = 0; i < size; ++i) {
                values.set(i, static_cast<double>(
                                  samples[static_cast<std::size_t>(i)].stage_pa.at(stage)));
            }
            out[godot::vformat("stage_%d_pa", static_cast<std::int64_t>(stage) + 1)] = values;
        }
    }
    out["charge_air_k"] = channel(&session::LogSample::charge_air_k);
    out["drowned_share"] = channel(&session::LogSample::drowned_share);
    out["pull_wear"] = channel(&session::LogSample::pull_wear);
    out["chain_tension_n"] = channel(&session::LogSample::chain_tension_n);
    out["drawbar_power_w"] = channel(&session::LogSample::drawbar_power_w);
    out["front_axle_load_n"] = channel(&session::LogSample::front_axle_load_n);
    out["rear_axle_load_n"] = channel(&session::LogSample::rear_axle_load_n);
    out["wheelie_bar_load_n"] = channel(&session::LogSample::wheelie_bar_load_n);
    out["pitch_rad"] = channel(&session::LogSample::pitch_rad);
    out["throttle"] = channel(&session::LogSample::throttle);
    out["clutch_pedal"] = channel(&session::LogSample::clutch_pedal);
    godot::PackedInt32Array gears;
    gears.resize(size);
    for (std::int64_t i = 0; i < size; ++i) {
        gears.set(i, samples[static_cast<std::size_t>(i)].gear);
    }
    out["gear"] = gears;
    out["tractor_weight_n"] = setup_->tractor.chassis.mass_kg * units::kStandardGravity_m_s2;
    out["engine_wears"] = setup_->tractor.engine.durability.has_value();
    // What the crew chief needs to read it (read_log()); the game adds the
    // settings the pull was on (fuel_curve, water, mixture).
    const crew::LogContext context = crew::log_context(setup_->tractor.engine, vehicle::Tuning{});
    out["rated_omega_rad_s"] = context.rated_omega_rad_s;
    out["torque_peak_omega_rad_s"] = context.torque_peak_omega_rad_s;
    out["fuel_curve_adjustable"] = context.fuel_curve_adjustable;
    out["water_adjustable"] = context.water_adjustable;
    out["methanol"] = context.methanol;
    out["mixture_adjustable"] = context.mixture_adjustable;
    out["richer_than_best"] = context.richer_than_best;
    out["heat_limit_k"] = context.heat_limit_k;
    return out;
}

namespace {

const char* sight_name(crew::Sight sight) {
    switch (sight) {
        case crew::Sight::kBog:
            return "bog";
        case crew::Sight::kDrowned:
            return "drowned";
        case crew::Sight::kAtTheGovernor:
            return "governor";
        case crew::Sight::kTooRich:
            return "rich";
        case crew::Sight::kTooLean:
            return "lean";
    }
    return "";
}

const char* advice_name(crew::Advice advice) {
    switch (advice) {
        case crew::Advice::kNone:
            return "";
        case crew::Advice::kFuelCurveLowEnd:
            return "low_end";
        case crew::Advice::kFuelCurveTopEnd:
            return "top_end";
        case crew::Advice::kLessWater:
            return "less_water";
        case crew::Advice::kLeaner:
            return "leaner";
        case crew::Advice::kRicher:
            return "richer";
        case crew::Advice::kLowerGear:
            return "lower_gear";
    }
    return "";
}

// The samples of a log as get_pull_log() gives it, as far as the crew
// chief reads them: the distance, the engine speed, the burn and the charge
// air.
std::vector<session::LogSample> samples_of(const godot::Dictionary& log) {
    const godot::PackedFloat32Array pulled = log.get("pulled_m", godot::PackedFloat32Array());
    const godot::PackedFloat32Array omega =
        log.get("engine_omega_rad_s", godot::PackedFloat32Array());
    const godot::PackedFloat32Array drowned = log.get("drowned_share", godot::PackedFloat32Array());
    const godot::PackedFloat32Array charge_air =
        log.get("charge_air_k", godot::PackedFloat32Array());
    const std::int64_t size = std::min(pulled.size(), omega.size());
    std::vector<session::LogSample> out(static_cast<std::size_t>(std::max<std::int64_t>(size, 0)));
    for (std::int64_t i = 0; i < size; ++i) {
        session::LogSample& s = out[static_cast<std::size_t>(i)];
        s.pulled_m = pulled[i];
        s.engine_omega_rad_s = omega[i];
        // An older saved log has no burn: not drowned.
        s.drowned_share = i < drowned.size() ? drowned[i] : 1.0F;
        s.charge_air_k = i < charge_air.size() ? charge_air[i] : 0.0F;
    }
    return out;
}

}  // namespace

godot::Dictionary TractorPullRun::read_log(const godot::Dictionary& log,
                                           const godot::String& reading_path) {
    godot::Dictionary out;
    const data::Result<crew::ReadingParams> params =
        data::load_log_reading(to_std(reading_path), read_godot_file);
    if (!params) {
        out["error"] = to_godot(params.error().message);
        out["marks"] = godot::Array();
        return out;
    }
    const crew::LogContext context{
        .rated_omega_rad_s = log.get("rated_omega_rad_s", 0.0),
        .torque_peak_omega_rad_s = log.get("torque_peak_omega_rad_s", 0.0),
        .fuel_curve_adjustable = log.get("fuel_curve_adjustable", false),
        .fuel_curve = log.get("fuel_curve", 0.0),
        .water_adjustable = log.get("water_adjustable", false),
        .water = log.get("water", 0.0),
        .methanol = log.get("methanol", false),
        .mixture_adjustable = log.get("mixture_adjustable", false),
        .mixture = log.get("mixture", 0.0),
        .richer_than_best = log.get("richer_than_best", false),
        .heat_limit_k = log.get("heat_limit_k", 0.0),
    };
    const std::vector<session::LogSample> samples = samples_of(log);
    const crew::Reading reading = crew::read_log(samples, context, params.value());
    godot::Array marks;
    for (std::size_t i = 0; i < reading.count; ++i) {
        const crew::Mark& mark = reading.marks.at(i);
        godot::Dictionary m;
        m["sight"] = sight_name(mark.sight);
        m["from_m"] = mark.from_m;
        m["to_m"] = mark.to_m;
        m["advice"] = advice_name(mark.advice);
        marks.push_back(m);
    }
    out["error"] = "";
    out["marks"] = marks;
    return out;
}

namespace {

godot::Dictionary curve_of(const math::Curve& curve) {
    godot::PackedFloat64Array xs;
    godot::PackedFloat64Array ys;
    for (const math::CurvePoint& point : curve.points()) {
        xs.push_back(point.x);
        ys.push_back(point.y);
    }
    godot::Dictionary out;
    out["x"] = xs;
    out["y"] = ys;
    return out;
}

godot::Dictionary engine_of(const engine::Params& e) {
    godot::Dictionary out;
    out["full_load_torque_nm_by_omega_rad_s"] = curve_of(e.full_load_torque_nm);
    out["inertia_kg_m2"] = e.inertia_kg_m2;
    out["idle_omega_rad_s"] = e.idle_omega_rad_s;
    out["rated_omega_rad_s"] = e.rated_omega_rad_s;
    out["high_idle_omega_rad_s"] = e.high_idle_omega_rad_s;
    out["max_high_idle_omega_rad_s"] = e.max_high_idle_omega_rad_s;
    out["stall_omega_rad_s"] = e.stall_omega_rad_s;
    out["friction_torque_nm"] = e.friction_torque_nm;
    out["viscous_friction_nm_s_rad"] = e.viscous_friction_nm_s_rad;
    out["na_torque_fraction"] = e.na_torque_fraction;
    out["turbo_time_constant_s"] = e.turbo_time_constant_s;
    out["boost_onset_omega_rad_s"] = e.boost_onset_omega_rad_s;
    out["full_boost_omega_rad_s"] = e.full_boost_omega_rad_s;
    out["full_boost_pressure_pa"] = e.full_boost_pressure_pa;
    out["turbo_torque_gain_per_bar"] = e.turbo_torque_gain_per_bar;
    out["turbo_spool_omega_per_bar_rad_s"] = e.turbo_spool_omega_per_bar_rad_s;
    out["turbo_lag_s_per_bar"] = e.turbo_lag_s_per_bar;
    out["cylinders"] = e.cylinders;
    // The turbo stages after the first and the methanol's mixture, where the
    // engine has them.
    godot::Array stages;
    for (std::size_t i = 0; i < e.later_stage_count; ++i) {
        const engine::TurboStage& stage = e.later_stages.at(i);
        godot::Dictionary s;
        s["pressure_ratio"] = stage.pressure_ratio;
        s["boost_onset_omega_rad_s"] = stage.boost_onset_omega_rad_s;
        s["full_boost_omega_rad_s"] = stage.full_boost_omega_rad_s;
        s["time_constant_s"] = stage.time_constant_s;
        stages.push_back(s);
    }
    out["later_stages"] = stages;
    if (e.charge_air && e.charge_air->methanol) {
        out["fuel_per_air"] = e.charge_air->methanol->fuel_per_air;
    }
    return out;
}

godot::Dictionary tire_of(const tire::Params& t) {
    godot::Dictionary out;
    out["radius_m"] = t.size.radius_m;
    out["section_width_m"] = t.size.section_width_m;
    out["section_height_m"] = t.size.section_height_m;
    out["deflection_m"] = t.size.deflection_m;
    out["tread"] = TractorPullRun::tread_name(t.tread);
    out["traction_limit"] = t.traction.limit;
    out["mobility_rate"] = t.traction.mobility_rate;
    out["slip_rate"] = t.traction.slip_rate;
    out["load_sensitivity"] = t.traction.load_sensitivity;
    out["reference_load_n"] = t.traction.reference_load_n;
    out["slow_spin_grip"] = t.traction.slow_spin_grip;
    out["fast_spin_grip"] = t.traction.fast_spin_grip;
    out["spin_speed_m_s"] = t.traction.spin_speed_m_s;
    out["fall_speed_m_s"] = t.traction.fall_speed_m_s;
    out["wheel_inertia_kg_m2"] = t.wheel_inertia_kg_m2;
    out["pressure_reference_bar"] = t.pressure.reference_bar;
    out["pressure_min_bar"] = t.pressure.min_bar;
    out["pressure_max_bar"] = t.pressure.max_bar;
    out["lug_squirm"] = t.pressure.lug_squirm;
    out["carcass_resistance"] = t.carcass_resistance;
    return out;
}

godot::Dictionary tractor_of(const vehicle::Params& v) {
    godot::Dictionary out;
    out["engine"] = engine_of(v.engine);
    godot::Dictionary clutch;
    clutch["static_torque_capacity_nm"] = v.clutch.static_torque_capacity_nm;
    clutch["kinetic_ratio"] = v.clutch.kinetic_ratio;
    clutch["engagement_by_pedal"] = curve_of(v.clutch.engagement);
    out["clutch"] = clutch;
    godot::Dictionary driveline;
    godot::PackedFloat64Array ratios;
    for (std::size_t i = 0; i < v.driveline.gear_count; ++i) {
        ratios.push_back(v.driveline.gear_ratios.at(i));
    }
    driveline["gear_ratios"] = ratios;
    driveline["reverse_ratio"] = v.driveline.reverse_ratio;
    driveline["final_drive_ratio"] = v.driveline.final_drive_ratio;
    driveline["efficiency"] = v.driveline.efficiency;
    driveline["input_inertia_kg_m2"] = v.driveline.input_inertia_kg_m2;
    driveline["output_inertia_kg_m2"] = v.driveline.output_inertia_kg_m2;
    driveline["drag_torque_nm"] = v.driveline.drag_torque_nm;
    driveline["viscous_drag_nm_s_rad"] = v.driveline.viscous_drag_nm_s_rad;
    driveline["load_downshift_gears"] = v.driveline.load_downshift_gears;
    out["driveline"] = driveline;
    out["rear_tire"] = tire_of(v.rear_tire);
    out["rear_tire_count"] = v.rear_tire_count;
    godot::Dictionary front;
    front["radius_m"] = v.front_tire.radius_m;
    front["section_width_m"] = v.front_tire.section_width_m;
    out["front_tire"] = front;
    out["brakes_max_torque_nm"] = v.brakes.max_torque_nm;
    out["differential_coupling_nm_s_per_rad"] = v.differential.coupling_nm_s_per_rad;
    out["differential_coupling_limit_nm"] = v.differential.coupling_limit_nm;
    out["steering_max_angle_rad"] = v.steering.max_angle_rad;
    const chassis::Params& c = v.chassis;
    godot::Dictionary body;
    body["mass_kg"] = c.mass_kg;
    body["wheelbase_m"] = c.wheelbase_m;
    body["cg_ahead_of_rear_axle_m"] = c.cg_ahead_of_rear_axle_m;
    body["cg_height_m"] = c.cg_height_m;
    body["pitch_inertia_kg_m2"] = c.pitch_inertia_kg_m2;
    body["yaw_inertia_kg_m2"] = c.yaw_inertia_kg_m2;
    body["rear_axle_height_m"] = c.rear_axle_height_m;
    body["rear_track_m"] = c.rear_track_m;
    body["hitch_height_m"] = c.hitch_height_m;
    body["hitch_behind_rear_axle_m"] = c.hitch_behind_rear_axle_m;
    body["hitch_min_height_m"] = c.hitch_min_height_m;
    body["ballast_mass_kg"] = c.ballast.mass_kg;
    body["ballast_position"] = c.ballast.position;
    body["ballast_rear_ahead_of_rear_axle_m"] = c.ballast.rear_ahead_of_rear_axle_m;
    body["ballast_front_ahead_of_rear_axle_m"] = c.ballast.front_ahead_of_rear_axle_m;
    body["wheelie_bar_behind_rear_axle_m"] = c.wheelie_bar.behind_rear_axle_m;
    body["wheelie_bar_tip_height_m"] = c.wheelie_bar.tip_height_m;
    out["chassis"] = body;
    out["pto_efficiency"] = v.pto_efficiency;
    return out;
}

godot::Dictionary sled_of(const sled::Params& s) {
    godot::Dictionary out;
    out["frame_mass_kg"] = s.frame_mass_kg;
    out["box_mass_kg"] = s.box_mass_kg;
    out["box_start_ahead_of_wheels_m"] = s.box_start_ahead_of_wheels_m;
    out["box_end_ahead_of_wheels_m"] = s.box_end_ahead_of_wheels_m;
    out["box_travel_distance_m"] = s.box_travel_distance_m;
    out["pushdown_start_m"] = s.pushdown_start_m;
    out["pushdown_ramp_m"] = s.pushdown_ramp_m;
    out["pushdown_most_pan_share"] = s.pushdown_most_pan_share;
    out["pan_held_share"] = s.pan_held_share;
    out["pan_trip_share"] = s.pan_trip_share;
    out["breakaway_ratio"] = s.breakaway_ratio;
    out["pan_friction_coefficient"] = s.pan_friction_coefficient;
    out["pan_plough_coefficient"] = s.pan_plough_coefficient;
    out["knives"] = s.knives.count;
    out["knife_depth_m"] = s.knives.depth_m;
    out["hook_height_m"] = s.hook_height_m;
    out["wheel_rolling_losses"] = s.wheel_rolling_losses;
    return out;
}

}  // namespace

godot::Dictionary TractorPullRun::get_run_setup() const {
    godot::Dictionary out;
    if (!setup_) {
        return out;
    }
    const session::Setup& s = *setup_;
    out["tractor"] = tractor_of(s.tractor);
    out["sled"] = sled_of(s.sled);
    godot::Dictionary ground;
    ground["clay_fraction"] = s.ground.soil.clay_fraction;
    ground["moisture"] = s.ground.soil.moisture;
    ground["compaction"] = s.ground.soil.compaction;
    ground["grip_scale"] = s.ground.grip_scale;
    if (s.ground.moisture_along_m) {
        ground["moisture_along_m"] = curve_of(*s.ground.moisture_along_m);
    }
    if (s.ground.compaction_along_m) {
        ground["compaction_along_m"] = curve_of(*s.ground.compaction_along_m);
    }
    ground["hard_spots"] = s.ground.hard_spots.has_value();
    ground["weak_spots"] = s.ground.weak_spots.has_value();
    out["ground"] = ground;
    godot::Dictionary rules;
    rules["track_length_m"] = s.rules.track_length_m;
    rules["max_duration_s"] = s.rules.max_duration_s;
    rules["lane_width_m"] = s.rules.lane_width_m;
    rules["full_pull_line_m"] = s.rules.full_pull_line_m;
    out["rules"] = rules;
    out["layout"] = s.layout == session::Layout::kEasy ? "easy" : "pro";
    out["start_y_m"] = s.start_y_m;
    out["from_the_parking"] = s.parking.has_value();
    out["towed_back"] = s.parking && s.parking->towed_back;
    // A counting pull's breakdown, exactly: the text round-trips the
    // doubles (tp_pull run --wear W --break-draw D replays it).
    if (s.breakdown) {
        constexpr int kRoundTripDigits = 17;
        godot::Dictionary breakdown;
        breakdown["wear_before"] = s.breakdown->wear_before;
        breakdown["draw"] = s.breakdown->draw;
        breakdown["wear_before_text"] =
            to_godot(exact_text(s.breakdown->wear_before, kRoundTripDigits));
        breakdown["draw_text"] = to_godot(exact_text(s.breakdown->draw, kRoundTripDigits));
        out["breakdown"] = breakdown;
    }
    return out;
}

godot::String TractorPullRun::get_state_hash() const {
    if (!session_) {
        return {};
    }
    constexpr int kHexDigits = 16;
    constexpr int kBitsPerDigit = 4;
    constexpr std::uint64_t kDigitMask = 0xfU;
    constexpr std::array<char, kHexDigits> kDigits = {'0', '1', '2', '3', '4', '5', '6', '7',
                                                      '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
    const std::uint64_t hash = session_->hash();
    std::string hex(kHexDigits, '0');
    for (int i = 0; i < kHexDigits; ++i) {
        const auto shift = static_cast<unsigned>((kHexDigits - 1 - i) * kBitsPerDigit);
        hex[static_cast<std::size_t>(i)] = kDigits.at((hash >> shift) & kDigitMask);
    }
    return to_godot(hex);
}

void TractorPullRun::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    ClassDB::bind_method(
        D_METHOD("setup", "tractor_path", "sled_path", "track_path", "controls_path"),
        &TractorPullRun::setup);
    ClassDB::bind_method(D_METHOD("setup_event_pull", "event", "controls_path"),
                         &TractorPullRun::setup_event_pull);
    ClassDB::bind_method(D_METHOD("setup_practice", "event", "controls_path", "track_path"),
                         &TractorPullRun::setup_practice, DEFVAL(godot::String()));
    ClassDB::bind_method(D_METHOD("set_parking", "x_m", "right_of_lane_m", "heading_rad"),
                         &TractorPullRun::set_parking, DEFVAL(0.0));
    ClassDB::bind_method(D_METHOD("clear_parking"), &TractorPullRun::clear_parking);
    ClassDB::bind_method(D_METHOD("set_solids", "solids", "parked"), &TractorPullRun::set_solids,
                         DEFVAL(godot::Array()));
    ClassDB::bind_method(D_METHOD("set_pile", "pile"), &TractorPullRun::set_pile);
    ClassDB::bind_method(D_METHOD("set_controls", "throttle", "clutch_pedal", "gear", "steering",
                                  "brake_left", "brake_right"),
                         &TractorPullRun::set_controls);
    ClassDB::bind_method(D_METHOD("advance", "elapsed_ns"), &TractorPullRun::advance);
    ClassDB::bind_method(D_METHOD("get_dropped_ns"), &TractorPullRun::get_dropped_ns);
    ClassDB::bind_method(D_METHOD("get_snapshot"), &TractorPullRun::get_snapshot);
    ClassDB::bind_method(D_METHOD("get_dimensions"), &TractorPullRun::get_dimensions);
    ClassDB::bind_method(D_METHOD("get_layout"), &TractorPullRun::get_layout);
    ClassDB::bind_method(D_METHOD("is_finished"), &TractorPullRun::is_finished);
    ClassDB::bind_method(D_METHOD("is_over"), &TractorPullRun::is_over);
    ClassDB::bind_method(D_METHOD("get_result"), &TractorPullRun::get_result);
    ClassDB::bind_method(D_METHOD("get_pull_log"), &TractorPullRun::get_pull_log);
    ClassDB::bind_static_method("TractorPullRun", D_METHOD("read_log", "log", "reading_path"),
                                &TractorPullRun::read_log);
    ClassDB::bind_method(D_METHOD("get_run_setup"), &TractorPullRun::get_run_setup);
    ClassDB::bind_method(D_METHOD("get_frames"), &TractorPullRun::get_frames);
    ClassDB::bind_method(D_METHOD("may_restart"), &TractorPullRun::may_restart);
    ClassDB::bind_method(D_METHOD("restart"), &TractorPullRun::restart);
    ClassDB::bind_method(D_METHOD("decline_restart"), &TractorPullRun::decline_restart);
    ClassDB::bind_method(D_METHOD("get_state_hash"), &TractorPullRun::get_state_hash);
}

}  // namespace tp::godot_binding
