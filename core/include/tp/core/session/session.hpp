#pragma once

#include "tp/core/collision/collision.hpp"
#include "tp/core/controls/controls.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/session/pull_log.hpp"
#include "tp/core/sled/sled.hpp"
#include "tp/core/time/fixed_step_clock.hpp"
#include "tp/core/track/track.hpp"
#include "tp/core/turn/turn.hpp"
#include "tp/core/vehicle/vehicle.hpp"

#include <cstdint>
#include <optional>

namespace tp::session {

/// How the player drives: every control on its own, or the easy layout
/// with the clutch assist (see tp::controls).
enum class Layout : std::uint8_t {
    kPro,
    kEasy,
};

/// Everything one run needs, given once at the start.
struct Setup {
    vehicle::Params tractor;
    /// The sled as it is pulled today: the class's sled with the track's
    /// conditions (sled::with_conditions), or a heavier one for a pull-off
    /// (sled::heavier).
    sled::Params sled;
    track::Params ground;
    run::Rules rules;
    Layout layout = Layout::kPro;
    /// Used with the easy layout only.
    controls::EasyParams easy;
    /// Used with the pro layout only; the default steers as the control is.
    controls::ProParams pro;
    /// The most steps one frame may run; a longer frame drops the rest of
    /// its time instead of catching up (see FixedStepClock).
    std::uint32_t max_steps_per_frame = FixedStepClock::Config{}.max_steps_per_advance;
    /// Where the tractor waits beside the track: given, the session plays
    /// the whole turn from there (turn::from_the_parking); without it, the
    /// pull alone, hooked at the start line.
    std::optional<turn::Parking> parking = std::nullopt;
    /// Where the team puts the sled across the lane, to the left of the
    /// centre line (pull::Params::start_y_m); at most
    /// run::max_start_offset_m either way [m].
    double start_y_m = 0.0;
    /// Whether and when the engine may break in the pull (a counting pull
    /// at an event: field::LiveEvent::player_breakdown); none: it never
    /// does.
    std::optional<run::Breakdown> breakdown = std::nullopt;
    /// What the tractor stops against round the track (its fences, banks and
    /// parked tractors: pull::Params::solids), besides the sled.
    collision::Solids solids = {};
    /// The pile of dirt past the track's end (pull::Params::pile).
    terrain::Mound pile = {};
};

enum class SetupError : std::uint8_t {
    kTractor,
    kSled,
    kTrack,
    kRules,
    kEasyControls,
    kProControls,
    kParking,
    /// The sled's fenders stop this tractor's hitch where the chain cannot
    /// hook on: at or behind the hook, or out of the chain's reach.
    kFenders,
    kMaxStepsPerFrame,
    /// The start offset is not finite or further from the centre line than
    /// run::max_start_offset_m.
    kStartPosition,
    /// See collision::valid().
    kSolids,
    /// See terrain::valid().
    kPile,
};

/// What went wrong with `setup`, if anything.
[[nodiscard]] std::optional<SetupError> validate(const Setup& setup) noexcept;

/// The player's controls, held for a whole frame. Both layouts read the
/// throttle, the gear and the steering; the pro layout also reads the
/// clutch and the brakes, which the easy layout works itself. Values
/// outside their range, infinities too, are held to it; a value that is not
/// a number (a NaN from a front end's maths) reads as the control at rest:
/// throttle closed, clutch pressed, steering straight, brakes off.
struct Controls {
    /// 0 to 1.
    double throttle = 0.0;
    /// 0 released (engaged) to 1 pressed.
    double clutch_pedal = 1.0;
    /// 0 is neutral, driveline::kReverse reverse.
    int gear = driveline::kNeutral;
    /// -1 (full right) to 1 (full left): the share of the steering's
    /// range; in the easy layout its last stretch brakes the inner rear
    /// wheels.
    double steering = 0.0;
    /// 0 to 1. Outside the pull (getting to the sled, waiting for the flag,
    /// releasing the chain, going back) the pedals are latched: the harder
    /// pressed brakes both sides; in the pull each brakes its own side.
    double brake_left = 0.0;
    double brake_right = 0.0;
};

/// The pickup tractor that fetches the tractor after its pull (tp::tow), in
/// the same coordinates. Not there (`present` false) where the tractors
/// drive back themselves, or no pickup has a parking to tow to.
struct Pickup {
    bool present = false;
    /// Its rear axle's middle, and its heading (positive turned left).
    double x_m = 0.0;
    double y_m = 0.0;
    double heading_rad = 0.0;
    /// Negative backing up.
    double speed_m_s = 0.0;
    /// Of the turn it is in, positive to the left [1/m]: for its front
    /// wheels' angle.
    double curvature_per_m = 0.0;
    /// How far its pole has raised the tractor's nose, 0 to 1.
    double raised = 0.0;
    /// The ground under its rear and front wheels above the flat (the pile
    /// past the track's end) [m].
    double rear_ground_m = 0.0;
    double front_ground_m = 0.0;
};

/// What a front end draws and shows after a step: plain data in SI units.
/// Positions are on the track: x down the track from the start line, y to
/// the left of the lane's centre line, the ground at z = 0 (see
/// docs/conventions.md).
struct Snapshot {
    /// The pull's clock: steps since the green flag × dt; 0 before it.
    double time_s = 0.0;
    /// Where the turn is (turn::Stage).
    turn::Stage stage = turn::Stage::kPulling;

    /// The tractor's rear axle, at the middle of the axle.
    double tractor_x_m = 0.0;
    double tractor_y_m = 0.0;
    /// Positive turning left.
    double tractor_heading_rad = 0.0;
    /// Positive nose up.
    double tractor_pitch_rad = 0.0;
    double tractor_speed_m_s = 0.0;
    /// The front wheels' angle, positive to the left.
    double steering_rad = 0.0;
    /// Each side's rear wheels; the front end turns them by these.
    double rear_left_omega_rad_s = 0.0;
    double rear_right_omega_rad_s = 0.0;
    double slip_ratio = 0.0;
    /// What the ground carries under the front tires [N]: it falls as the
    /// pull lifts the nose, and is 0 with the front in the air.
    double front_axle_load_n = 0.0;
    /// How far one rear and one front tire are squashed under their loads
    /// now (vehicle::tire_deflections), for drawing them flattened on the
    /// ground [m].
    double rear_tire_deflection_m = 0.0;
    double front_tire_deflection_m = 0.0;
    /// How far the rear axle has sunk below its rest height on the rear
    /// tires (chassis::State::rear_sink_m), negative above it: past their
    /// rest squash the tires are off the ground [m].
    double rear_sink_m = 0.0;
    /// How high the ground under the rear and the front tires is above the
    /// flat: on the berm, or the pile past the track's end [m].
    double rear_ground_m = 0.0;
    double front_ground_m = 0.0;

    double engine_omega_rad_s = 0.0;
    bool engine_running = false;
    /// The turbo's boost, 0 (none) to 1 (full): engine::State::boost.
    double boost = 0.0;
    /// The governor's fuel command, 0 to 1 (engine::Output::fuel): with
    /// the boost, how rich the engine burns, for its smoke.
    double fuel = 0.0;
    /// What the engine gives at its flywheel: its combustion less its
    /// friction, negative as it holds the tractor back [W]. For its sound.
    double engine_power_w = 0.0;
    int gear = driveline::kNeutral;
    /// The lowest gear the gearbox goes into now (driveline::lowest_gear):
    /// once the pull is under way, down only as far as the powershift allows.
    int lowest_gear = 1;
    double throttle = 0.0;
    /// The clutch pedal as the car has it: the player's, or the assist's
    /// in the easy layout. 0 engaged, 1 pressed.
    double clutch_pedal = 1.0;

    /// The sled's rear wheels, at the middle of their axle, from the start
    /// line (which is at the sled's front as it starts: sled_x_m starts at
    /// minus the sled's length to its hook).
    double sled_x_m = 0.0;
    /// How far the sled has pulled: its front past the start line, down
    /// the track [m].
    double pulled_m = 0.0;
    double sled_y_m = 0.0;
    double sled_heading_rad = 0.0;
    double sled_speed_m_s = 0.0;
    /// The weight box, forward of the sled's rear wheels.
    double box_ahead_of_wheels_m = 0.0;
    /// The push-down, 0 off to 1 fully set: the sled's rear wheels off the
    /// track, all its weight on the pan, its drag at its most.
    double pushdown = 0.0;
    /// The pan's back held up, 1, to down on the track, 0
    /// (sled::Loads::pan_back_up).
    double pan_back_up = 0.0;
    /// The loose soil heaped in front of the pan, which it pushes along: the
    /// berm (sled::Berm), as a volume to draw [m³].
    double berm_m3 = 0.0;
    /// Its middle and the way it was pushed: before the pan, and once the
    /// sled drives back where it was left.
    double berm_x_m = 0.0;
    double berm_y_m = 0.0;
    double berm_heading_sin = 0.0;
    double berm_heading_cos = 1.0;
    double chain_tension_n = 0.0;
    /// The chain is on the hitch; off, it lies from the sled's hook.
    bool chain_hooked = true;
    /// The tractor's hitch from the sled's hook (turn::HitchToHook):
    /// apart, along the sled's line (positive ahead of it) and across it
    /// (positive to its left) [m]. Backing up to the sled, the chain hooks
    /// on within its length, close to the line.
    double hitch_to_hook_m = 0.0;
    double hitch_along_m = 0.0;
    double hitch_across_m = 0.0;
    /// How far the chain is short of tight (turn::chain_slack_m): positive
    /// slack, negative stretched [m]. Taking up the slack the driver creeps
    /// until it is less than turn::kReadyTautWithin_m.
    double chain_slack_m = 0.0;
    /// Taking up the slack: how far the official is towards the green flag,
    /// 0 to 1 (the chain has held its tension that share of the time).
    double flag_progress = 0.0;
    /// After the pull, the sled stands back at the start line.
    bool sled_back = false;
    /// The pull's rules hold (turn::pull_rules_apply): in the pull, and
    /// after it until the sled stops. The brake pedals are each side's and
    /// the gearbox goes down only by its powershift; off, they are latched.
    bool pull_rules = true;
    /// To be towed back: how far the tractor still has to drive clear of
    /// the sled (turn::clear_to_go_m) [m].
    double clear_to_go_m = 0.0;
    /// How far it still has to back off from the pile for the pickup
    /// (turn::make_room_m) [m].
    double make_room_m = 0.0;
    Pickup pickup = {};
};

/// The snapshot `alpha` of the way from `from` to `to` (0 to 1), for drawing
/// between two steps. What changes in jumps (the gear, the engine running)
/// is taken from `to`.
[[nodiscard]] Snapshot blend(const Snapshot& from, const Snapshot& to, double alpha) noexcept;

/// What one frame did.
struct Frame {
    /// Fixed steps run this frame.
    std::uint32_t steps = 0;
    /// Frame time dropped beyond max_steps_per_frame [ns].
    std::int64_t dropped_ns = 0;
};

/// One run as the game plays it: the player's controls in, once per frame,
/// with the frame's real time; the run stepped at the fixed 1 kHz rate; a
/// snapshot to draw out. The frame time decides only how many steps run,
/// never their length, so the same controls on the same steps give the
/// same run however the time is split into frames.
///
/// No heap: create() copies the setup, and nothing after it allocates.
/// After a full pull the game starts a new session on the heavier sled.
class Session {
public:
    /// Nothing if `setup` is invalid (see validate()).
    [[nodiscard]] static std::optional<Session> create(const Setup& setup) noexcept;

    /// Adds `elapsed_ns` of real time and runs the whole steps it makes up,
    /// all with `controls`. Once the pull has ended at the line the steps
    /// still count, but nothing moves; from the parking the turn goes on
    /// (turn::step).
    Frame advance(const Controls& controls, std::int64_t elapsed_ns) noexcept;

    /// The state before the last step and after it; draw blend(previous(),
    /// current(), alpha()).
    [[nodiscard]] const Snapshot& previous() const noexcept { return previous_; }
    [[nodiscard]] const Snapshot& current() const noexcept { return current_; }
    /// How far the time not yet stepped is into the next step, 0 to 1.
    [[nodiscard]] double alpha() const noexcept { return clock_.alpha(); }

    /// The pull's result, once it has ended.
    [[nodiscard]] const std::optional<run::Result>& result() const noexcept {
        return turn_.run.result;
    }
    /// The pull as far as it has run: its result once it has ended, else
    /// what it has asked of the engine so far (stress) and what broke in
    /// it, if anything, the rest left as they start: for an engine's wear in
    /// a pull its driver leaves mid-way (field::LiveEvent::withdraw_player).
    [[nodiscard]] run::Result so_far() const noexcept;
    /// The pull stopped short of turn::kRestartBefore_m: restart() may pull
    /// it again from the start.
    [[nodiscard]] bool may_restart() const noexcept { return turn::may_restart(turn_); }
    /// The pull again from the start line (turn::restart), the controls'
    /// assist as at the start; nothing unless may_restart().
    void restart() noexcept;
    /// The pull counts as it is (turn::decline_restart): no restart, the
    /// chain off once slack.
    void decline_restart() noexcept { turn::decline_restart(turn_); }
    /// The turn is over: the pull ended (at the line), or the tractor
    /// stands in the parking again. In a whole turn a pull that stopped
    /// short holds the chain on until restart() or decline_restart(): a
    /// front end that never chooses never gets back to the parking.
    [[nodiscard]] bool over() const noexcept { return turn_.stage == turn::Stage::kParked; }
    /// The replay hash: the run's state and the layout's (the clutch
    /// assist's and the steering's, controls::AssistState). It leaves
    /// out the frame time not yet stepped, so two sessions with the same
    /// hash may run a different number of steps on their next frame: compare
    /// it at the same step (a replay's end), not to detect a desync mid-run
    /// or to save and restore a session.
    [[nodiscard]] std::uint64_t hash() const noexcept;
    /// The pull's data log (PullLog): from the green flag to where the pull
    /// ended, and in a whole turn on past its result (a full pull's line, a
    /// disqualification) until the sled stops: the whole run, whatever
    /// its ending; a restarted pull's afresh. Output only: not in the hash.
    [[nodiscard]] const PullLog& pull_log() const noexcept { return log_; }

private:
    // Tools and tests look at the whole simulation through it (inspect.hpp);
    // the binding reads the snapshots only.
    friend class Inspector;

    Session(const pull::Model& model, const Setup& setup, const FixedStepClock& clock) noexcept;

    void step(const Controls& controls) noexcept;
    /// The output and both snapshots as the state stands, before any step.
    void show_at_rest() noexcept;
    [[nodiscard]] Snapshot snapshot() const noexcept;
    [[nodiscard]] Pickup pickup() const noexcept;
    /// After a step of the pull, or of the sled rolling on past its result:
    /// a log sample every log_every_steps_ of the log's clock, and one where
    /// the sled stopped (or the pull ended, where it rolls no further).
    void log_step() noexcept;
    /// After the pull's result the sled still moves on the chain, its
    /// pull's rules holding (in a whole turn: past a full pull's line or a
    /// disqualification), until it stops.
    [[nodiscard]] bool sled_rolls_on() const noexcept;

    pull::Model model_;
    run::Rules rules_;
    turn::Parking parking_;
    Layout layout_;
    controls::EasyParams easy_;
    controls::ProParams pro_;
    FixedStepClock clock_;
    turn::State turn_;
    controls::AssistState assist_;
    vehicle::Input input_;
    pull::Output output_;
    Snapshot previous_;
    Snapshot current_;
    std::uint64_t log_every_steps_ = 1;
    /// Steps logged: the pull's, then the sled's rolling on.
    std::uint64_t log_steps_ = 0;
    bool log_ended_ = false;
    PullLog log_;
};

}  // namespace tp::session
