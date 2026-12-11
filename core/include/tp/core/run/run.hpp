#pragma once

#include "tp/core/engine/wear.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/vehicle/vehicle.hpp"

#include <cstdint>
#include <optional>

namespace tp::run {

/// The track a run is pulled on, and its lane.
struct Rules {
    /// The run ends when the sled reaches this far [m].
    double track_length_m = 0.0;
    /// Safety cut-off; a real pull always ends long before [s].
    double max_duration_s = 0.0;
    /// Between the chalk lines, centred on the track [m].
    double lane_width_m = 0.0;
    /// Before this line (from the start line) a tractor tire touching a
    /// chalk line disqualifies the pull; past it, it may [m]. The sled may
    /// always cross the lines.
    double full_pull_line_m = 0.0;
    /// A driver at the wheel starts an engine stalled before the sled has
    /// pulled kStallRestartsWithin_m again (turn::step), so such a stall is
    /// no stop. Without one (a scripted puller) it ends the run, stalled.
    bool restarts_a_stall = false;
};

enum class ParamError : std::uint8_t {
    kNotFinite,
    kTrackLengthNotPositive,
    kMaxDurationNotPositive,
    kLaneWidthNotPositive,
    kFullPullLineNotPositive,
    kFullPullLinePastTrackEnd,
};

[[nodiscard]] std::optional<ParamError> validate(const Rules& rules) noexcept;

/// How a run ended.
enum class Ending : std::uint8_t {
    /// The sled reached the end of the track: the tractor reruns on a
    /// heavier sled (see sled::pull_off).
    kFullPull,
    /// The sled stopped because the engine stalled.
    kStalled,
    /// The sled stopped with the wheels spinning.
    kSpunOut,
    /// The sled stopped with the engine running and the tires gripping:
    /// the driver backed off.
    kStopped,
    kTimedOut,
    /// A tractor tire touched a chalk line before the full-pull line: the
    /// pull is disqualified and counts 0 m.
    kOutOfBounds,
    /// The engine broke in the pull (Breakdown): it died, the driver
    /// pressed the clutch and the tractor rolled out until the sled stopped,
    /// where the pull is measured.
    kEngineBroke,
};

/// The chance that the engine breaks in a pull (a counting pull at an
/// event; a practice pull never breaks): it breaks the moment the chance
/// that the pull so far breaks it (engine::break_chance, from the wear it
/// has added so far) passes `draw`. That chance only grows through the
/// pull, so a pull breaks it exactly when the whole pull's chance is over
/// the draw, as engine::breaks after it.
struct Breakdown {
    /// The engine's wear before the pull, 0 to 1.
    double wear_before = 0.0;
    /// A uniform number in [0, 1) from the event's seeded stream.
    double draw = 1.0;
};

struct Result {
    Ending ending = Ending::kTimedOut;
    /// How far down the track the sled pulled from the start line; 0 out
    /// of bounds [m].
    double distance_m = 0.0;
    double time_s = 0.0;
    double top_speed_m_s = 0.0;
    /// What the pull asked of the engine beyond its limits (engine wear);
    /// empty for an engine that does not wear.
    engine::Stress stress{};
    /// Out of bounds: how far down the track the sled had pulled when the
    /// tire touched the line (the distance counts 0 m); 0 otherwise [m].
    double out_of_bounds_at_m = 0.0;
    /// What broke in the engine (Ending::kEngineBroke, or a full pull it
    /// rolled out over the end after), else nothing.
    engine::Breakage breakage = engine::Breakage::kNone;
};

/// Before the sled has pulled this far, a stop with the engine running and
/// the tires gripping (the jolt of the launch, or the driver easing off) does
/// not end the run: the tractor may pull on [m].
inline constexpr double kStopCountsFrom_m = 0.5;

/// An engine that stalls before the sled has pulled this far (the clutch
/// let in too hard) does not end the run:
/// the pull has not begun, and the driver starts the engine again
/// (turn::step) [m].
inline constexpr double kStallRestartsWithin_m = 0.1;

/// A run: the pull, its clock, and its result once it has ended. Before the
/// sled first moves the run is waiting for the launch; after that, the
/// first time the sled stops (or reaches the end of the track) ends it,
/// except an Ending::kStopped stop in the first kStopCountsFrom_m.
struct State {
    pull::State pull;
    /// Steps since the start; the run's clock is steps × dt, exact where a
    /// running sum of dt would drift.
    std::uint64_t steps = 0;
    double top_speed_m_s = 0.0;
    /// Derived from the steps, so not in the hash, as the top speed.
    engine::Stress stress{};
    /// Whether and when the engine may break in this pull; none: it never
    /// does.
    std::optional<Breakdown> breakdown;
    /// What broke, once it has: the engine stays dead and the clutch
    /// pressed to the end of the run.
    engine::Breakage broke = engine::Breakage::kNone;
    std::optional<Result> result;
};

/// Whether a tractor tire's outer edge touches a chalk line before the
/// full-pull line. The tires are taken at the axles: the rear pair a rear
/// track apart, the front pair a front track apart, each as wide as its
/// section.
[[nodiscard]] bool touches_line(const pull::Model& model, const pull::State& state,
                                const Rules& rules) noexcept;

/// The team keeps the tractor at least this far inside the chalk lines at
/// the start: room to steer back before a tire touches one [m].
inline constexpr double kStartClearance_m = 1.5;

/// How far from the centre line the team may put the sled (and the tractor
/// in line with it) at the start, either way: the tractor's widest tire
/// edges kStartClearance_m inside the chalk lines; 0 for a lane too narrow
/// for that [m].
[[nodiscard]] double max_start_offset_m(const vehicle::Params& tractor,
                                        const Rules& rules) noexcept;

/// The tractor at the start line, ready to pull; with `breakdown`, its
/// engine may break in the pull.
[[nodiscard]] State start(const pull::Model& model,
                          std::optional<Breakdown> breakdown = std::nullopt) noexcept;

/// One step of the pull while the run is on; once it has ended, nothing
/// moves and the output is empty.
pull::Output step(State& state, const pull::Model& model, const Rules& rules,
                  const vehicle::Input& input, double dt_s) noexcept;

constexpr void hash_append(hash::Fnv1a& hash, const State& state) noexcept {
    pull::hash_append(hash, state.pull);
    hash.add(state.steps);
    // Only once broken, so a pull that cannot break hashes as before.
    if (state.broke != engine::Breakage::kNone) {
        hash.add(static_cast<std::uint64_t>(state.broke));
    }
}

}  // namespace tp::run
