#pragma once

#include "tp/core/session/session.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/data/files.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "tractor_pull_event.hpp"
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

namespace tp::godot_binding {

/// One run, for GDScript: tp::session behind Godot types. The scene sets
/// the player's controls and advances it by each frame's time, then draws
/// the blended snapshot. Values are SI, on the track (x down the track from
/// the start line, y to the left; docs/conventions.md); turning them into
/// Godot's axes is the scene's business.
class TractorPullRun : public godot::RefCounted {
    GDCLASS(TractorPullRun, godot::RefCounted)

public:
    /// Loads the tractor, the class's sled and the track (res:// paths
    /// work) and starts a run on them (data::run_setup), in the layout
    /// `controls_path` names (easy.toml, pro.toml: data::load_control_layout),
    /// or with "" the pro layout steering as the control is. Returns "" or
    /// what is wrong, naming the file and field. A setup ends the run before
    /// it, even one that fails: there is then no run until a setup succeeds.
    godot::String setup(const godot::String& tractor_path, const godot::String& sled_path,
                        const godot::String& track_path, const godot::String& controls_path);

    /// Starts the player's next pull at `event`'s event (TractorPullEvent):
    /// the reference tractor on the event's sled as the operator has set
    /// it, the run going on past the full-pull line until the sled stops,
    /// in the layout `controls_path` names, as setup(). Returns "" or what is
    /// wrong (no pull of the player's is due). Hand the finished run to
    /// event.record_pull().
    godot::String setup_event_pull(const godot::Ref<TractorPullEvent>& event,
                                   const godot::String& controls_path);
    /// A practice pull at `event`'s event, as setup_event_pull() but at any
    /// time and not for the event: the sled as the event has it now. With
    /// `track_path` (a track file) on that track instead, the class's sled
    /// as its operator first sets it there.
    godot::String setup_practice(const godot::Ref<TractorPullEvent>& event,
                                 const godot::String& controls_path,
                                 const godot::String& track_path = godot::String());

    /// From the next setup on, each run is the player's whole turn from a
    /// parking beside the track (turn::Parking): x_m down the track from
    /// the start line (negative behind it), right_of_lane_m to the right of
    /// the lane's right-hand chalk line, whatever the track's lane width,
    /// facing heading_rad (0 down the track, positive turned left).
    /// The turn drives to the sled, pulls, and comes back. clear_parking()
    /// goes back to the pull alone, hooked at the line (the default). A
    /// parking with the tractor (partly) in the lane makes the setup fail.
    void set_parking(double x_m, double right_of_lane_m, double heading_rad = 0.0);
    void clear_parking();
    /// What the tractor stops against round the track (session::Setup's
    /// solids), as the scene draws it: after a setup and before its first
    /// advance(). `solids`: a Dictionary each, x_m, y_m (its middle, from
    /// the start line and to the left of the centre line), heading_rad,
    /// length_m (along its heading) and width_m; `parked`: a Vector3 each, a
    /// tractor as the player's standing with its rear axle at x, y [m],
    /// turned z [rad]. Returns "" or what is wrong, the run then as it was.
    godot::String set_solids(const godot::Array& solids,
                             const godot::Array& parked = godot::Array());
    /// The pile of dirt across the track past its end (session::Setup's
    /// pile), as the scene draws it, to drive over: x_m (its ridge, from the
    /// start line), height_m, length_m (foot to foot along the track),
    /// ridge_m (its ridge's length across the track) and end_m (from there
    /// down to the foot at either end). When and what it returns: as
    /// set_solids().
    godot::String set_pile(const godot::Dictionary& pile);
    /// The controls held from now on (see session::Controls: held to their
    /// range, and a value that is not a number reads as the control at rest).
    void set_controls(double throttle, double clutch_pedal, std::int64_t gear, double steering,
                      double brake_left, double brake_right);

    /// Runs the whole 1 ms steps `elapsed_ns` of real time makes up; returns
    /// how many. Nothing before setup().
    std::int64_t advance(std::int64_t elapsed_ns);
    /// The real time the last advance() dropped beyond the steps one frame
    /// may run (a hitch): the run fell that far behind the clock [ns].
    [[nodiscard]] std::int64_t get_dropped_ns() const;

    /// The state to draw now: the last two steps blended (session::blend).
    [[nodiscard]] godot::Dictionary get_snapshot() const;

    /// The run's fixed sizes, to build the scene from (SI). The tractor's:
    /// wheelbase_m, rear_axle_height_m (at rest on its tires as measured:
    /// the body hangs from it), rear_axle_rest_height_m (at rest as tuned),
    /// rear_track_m, front_track_m,
    /// rear_tire_radius_m, rear_tire_width_m, rear_tire_tread, front_tire_radius_m,
    /// front_tire_width_m, hitch_behind_rear_axle_m, hitch_height_m,
    /// wheelie_bar_behind_rear_axle_m, wheelie_bar_tip_height_m, the
    /// weights as set (ballast_mass_kg, and ballast_position from 0
    /// rearmost to 1 foremost), gear_count, its forward gears, and
    /// has_reverse, whether it has a reverse gear (gear -1). The
    /// sled's: sled_length_m (hook to rear), sled_width_m,
    /// sled_wheel_radius_m, sled_wheel_width_m,
    /// hook_ahead_of_wheels_m, hook_height_m, pan_ahead_of_wheels_m,
    /// box_start_ahead_of_wheels_m, box_end_ahead_of_wheels_m and
    /// chain_length_m. The track's: track_length_m, lane_width_m and
    /// full_pull_line_m. The engine's speeds for a rev counter:
    /// stall_omega_rad_s, rated_omega_rad_s and high_idle_omega_rad_s. And
    /// where the clutch slips along the pedal's travel:
    /// clutch_full_grip_pedal and clutch_bite_pedal
    /// (clutch::engagement_range); methanol, whether the engine burns it,
    /// and turbo_stages, how many it has (their boosts in get_snapshot()'s
    /// stage_boost, with more than one).
    /// {} before setup().
    [[nodiscard]] godot::Dictionary get_dimensions() const;
    /// get_dimensions()'s keys that are the tractor's alone, for `as_given`
    /// (TractorPullEvent::get_tractor_dimensions()).
    [[nodiscard]] static godot::Dictionary tractor_dimensions(const vehicle::Params& as_given);
    /// A tread's name for drawing (rear_tire_tread): "farm", "cut",
    /// "puller" or "radial", as the tire's file sets it (tire::Tread).
    [[nodiscard]] static const char* tread_name(tire::Tread tread);

    /// "easy" or "pro", the layout the run is played in; "" before setup().
    [[nodiscard]] godot::String get_layout() const;

    /// The pull has ended: its result is in (get_result()).
    [[nodiscard]] bool is_finished() const;
    /// The turn is over: the pull at the line has ended, or after a turn
    /// from the parking the tractor stands there again.
    [[nodiscard]] bool is_over() const;
    /// The pull stopped, or went out of bounds, short of the restart line
    /// (turn::kRestartBefore_m): restart() pulls it again from the start
    /// line.
    [[nodiscard]] bool may_restart() const;
    void restart();
    /// The pull counts as it is: no restart, the chain off once the
    /// tractor backs off (session::Session::decline_restart). Until the
    /// player chooses, the chain stays on.
    void decline_restart();
    /// {ending, distance_m, time_s, top_speed_m_s, full_pull,
    /// out_of_bounds_at_m} once finished, else {}. full_pull: the sled got
    /// past the full-pull line, not out of bounds (at an event the run goes
    /// on past it until the sled stops); out_of_bounds_at_m: where the sled
    /// was when a tire touched the line (0 if none).
    [[nodiscard]] godot::Dictionary get_result() const;
    /// The pull's data log (session::PullLog): one PackedFloat32Array per
    /// channel, a value per sample, in SI units as LogSample names them
    /// (time_s, pulled_m, ground_speed_m_s, wheel_speed_m_s, slip_ratio,
    /// engine_omega_rad_s, engine_power_w, boost_pa, charge_air_k,
    /// drowned_share, pull_wear, and with turbo stages stage_1_pa and on,
    /// one for each, chain_tension_n,
    /// drawbar_power_w, front_axle_load_n, rear_axle_load_n,
    /// wheelie_bar_load_n, pitch_rad, throttle, clutch_pedal), gear as a
    /// PackedInt32Array, and the tractor's weight (tractor_weight_n) to
    /// read the loads against, whether its engine wears (engine_wears),
    /// its rated speed and torque peak (rated_omega_rad_s,
    /// torque_peak_omega_rad_s) and whether it has an
    /// adjustable fuel curve and water (fuel_curve_adjustable,
    /// water_adjustable), how many turbo stages it has (stages), and on
    /// methanol its mixture (methanol, mixture_adjustable,
    /// richer_than_best, heat_limit_k: crew::LogContext); {} without a
    /// session.
    [[nodiscard]] godot::Dictionary get_pull_log() const;
    /// The crew chief's reading of `log` (get_pull_log()'s, with the
    /// settings it was pulled on added: fuel_curve, water and mixture, as
    /// vehicle::Tuning has them; a saved one too), how the file
    /// `reading_path` says (data/crew/log_reading.toml, crew::read_log):
    /// {error, marks}, error "" or what is wrong with the file, marks an
    /// Array of {sight ("bog", "drowned", "governor", "rich", "lean"),
    /// from_m, to_m, advice ("" for none, "low_end", "top_end", "less_water", "leaner",
    /// "richer", "lower_gear")} in the order of where they start.
    [[nodiscard]] static godot::Dictionary read_log(const godot::Dictionary& log,
                                                    const godot::String& reading_path);
    /// Everything the run was set up with, for a saved run's diagnosis: the
    /// tractor as fitted and tuned (engine with its torque curve, turbo and
    /// governor; clutch; driveline and gears; rear and front tires; brakes,
    /// differential and steering; chassis, weights, hitch, wheelie bar),
    /// the sled as set today, the ground and the rules, the layout and the
    /// start; nested dictionaries, SI units as the core names them, the
    /// curves as {x: PackedFloat64Array, y: PackedFloat64Array}. {} before
    /// a setup.
    [[nodiscard]] godot::Dictionary get_run_setup() const;
    /// The run's inputs, frame by frame since the session started: one
    /// entry per advance() (kind "advance", its elapsed_ns and the
    /// controls held for it: throttle, clutch_pedal, gear, steering,
    /// brake_left, brake_right) or per restart() or decline_restart()
    /// (kind "restart", "decline_restart"), as parallel arrays: kind
    /// (PackedStringArray), elapsed_ns (PackedInt64Array), gear
    /// (PackedInt32Array) and the rest as PackedFloat64Array.
    [[nodiscard]] godot::Dictionary get_frames() const;
    /// The replay hash (session::Session::hash) as 16 hex digits, the way
    /// `tp_pull run --hash` prints it.
    [[nodiscard]] godot::String get_state_hash() const;

    /// For TractorPullEvent: the session, if any, and for a run
    /// setup_event_pull() started, the pull it was set up for (else none),
    /// so the event knows the result is of its pending pull.
    [[nodiscard]] const session::Session* session() const {
        return session_ ? &*session_ : nullptr;
    }
    [[nodiscard]] const std::optional<PullKey>& event_pull() const { return event_pull_; }

protected:
    static void _bind_methods();

private:
    /// The session again with `setup`: "", or what is wrong with it, the
    /// run then as it was.
    godot::String rebuild(const session::Setup& setup);
    /// Applies the controls file and starts the session; "" or the error.
    godot::String start(session::Setup setup, const godot::String& controls_path,
                        const data::ReadFile& read);
    void reset();

    std::optional<session::Session> session_;
    std::optional<PullKey> event_pull_;
    /// The setup the session was created from, for get_dimensions().
    std::optional<session::Setup> setup_;
    session::Controls controls_;
    /// Every advance() since the session started, with the controls it
    /// was given, and the restarts and declines between them: the run's
    /// inputs, for a saved run's diagnosis (get_frames()). The binding may
    /// allocate; the core does not.
    enum class FrameKind : std::uint8_t { kAdvance, kRestart, kDeclineRestart };
    struct RecordedFrame {
        FrameKind kind = FrameKind::kAdvance;
        std::int64_t elapsed_ns = 0;
        session::Controls controls;
    };
    std::vector<RecordedFrame> frames_;
    [[nodiscard]] static const char* frame_kind_name(FrameKind kind);
    /// The parking as set_parking() was given it, to place beside each
    /// setup's lane.
    struct ParkingBesideLane {
        double x_m = 0.0;
        double right_of_lane_m = 0.0;
        double heading_rad = 0.0;
    };
    std::optional<ParkingBesideLane> parking_;
    std::int64_t dropped_ns_ = 0;
};

}  // namespace tp::godot_binding
