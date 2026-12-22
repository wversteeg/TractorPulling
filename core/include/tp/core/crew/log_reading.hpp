#pragma once

#include "tp/core/engine/engine.hpp"
#include "tp/core/session/pull_log.hpp"
#include "tp/core/vehicle/tuning.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tp::crew {

/// The crew chief reads a pull's data log (session::PullLog) for where the
/// engine's setting lost it, and names the setting to try. They read the
/// pull beyond the launch, where every pull spins and works the clutch,
/// and know how the engine was set (LogContext).

/// What the crew chief sees in the log.
enum class Sight : std::uint8_t {
    /// The revs sag well below the rated speed, and below the torque peak,
    /// long before the pull's end: the engine bogs as the sled loads.
    kBog,
    /// Water reaches the cylinders that does not evaporate: white smoke,
    /// the burn drowned (session::LogSample::drowned_share).
    kDrowned,
    /// The engine at its governor nearly all the pull: it has revs to
    /// spare.
    kAtTheGovernor,
    /// On methanol, more fuel than burns well (session::LogSample::
    /// drowned_share): the mixture too rich.
    kTooRich,
    /// On methanol, the charge air hotter than the engine stands
    /// (engine::Durability::heat_limit_k), or a burn past its best: the
    /// mixture too lean.
    kTooLean,
};

/// What the crew chief says to try, only a setting the engine has and is
/// not already at its end; kNone when nothing on the engine would help.
enum class Advice : std::uint8_t {
    kNone,
    /// The fuel curve towards the low end (vehicle::Tuning::fuel_curve).
    kFuelCurveLowEnd,
    /// The fuel curve towards the top end.
    kFuelCurveTopEnd,
    /// Less water (vehicle::Tuning::water).
    kLessWater,
    /// A leaner mixture (vehicle::Tuning::mixture), or a richer one.
    kLeaner,
    kRicher,
    /// A lower gear: the fuel curve is at its low end, or fixed.
    kLowerGear,
};

/// How the crew chief reads a log (data/crew/log_reading.toml): each a
/// share or a distance [m].
struct ReadingParams {
    /// The first metres, the launch, are not read: every pull spins and
    /// works the clutch there [m].
    double launch_m = 0.0;
    /// Revs below this share of the rated speed, and below the torque peak
    /// (LogContext): the engine bogs; for at least `bog_min_m` of the pull
    /// beyond the launch, in all. Above the peak a loaded engine holds its
    /// revs, however hard its wheels spin: it works there.
    double bog_speed_share = 0.0;
    double bog_min_m = 0.0;
    /// The burn below this share (drowned_share): drowned; for at least
    /// `drowned_min_m`.
    double drowned_share = 0.0;
    double drowned_min_m = 0.0;
    /// On methanol the burn below this share: too rich a mixture; for at
    /// least `rich_min_m`. Lower than the water's: the mixture that pulls
    /// best is a little rich, as the fuel cools the air.
    double rich_share = 0.0;
    double rich_min_m = 0.0;
    /// On methanol the charge air over the engine's limit, or the burn
    /// below rich_share past its best, for at least this far: too lean.
    double lean_min_m = 0.0;
    /// Revs at or above this share of the rated speed: at the governor; for
    /// at least `governor_pull_share` of the distance pulled beyond the
    /// launch, at least `governor_min_m` of it.
    double governor_speed_share = 0.0;
    double governor_pull_share = 0.0;
    double governor_min_m = 0.0;
};

enum class ReadingError : std::uint8_t {
    kNotFinite,
    /// A share not above 0 and at most 1.
    kShareInvalid,
    /// The launch below 0, or another distance not above 0.
    kDistanceInvalid,
    /// The bog's speed share not below the governor's.
    kBogNotBelowGovernor,
};

[[nodiscard]] std::optional<ReadingError> validate(const ReadingParams& params) noexcept;

/// What the crew knows of the engine the pull was on: its rated speed
/// [rad/s] and its settings (vehicle::Tuning; whether it has each).
struct LogContext {
    double rated_omega_rad_s = 0.0;
    /// The full-load curve's torque peak (engine::torque_peak_omega_rad_s)
    /// of the engine the pull was on, its fuel curve tilted as set: where
    /// that engine falls off; 0 if not known [rad/s].
    double torque_peak_omega_rad_s = 0.0;
    bool fuel_curve_adjustable = false;
    /// -1 (low end) to 1 (top end).
    double fuel_curve = 0.0;
    bool water_adjustable = false;
    /// 0 (the engine's own flow) to 1 (the pump's most).
    double water = 0.0;
    /// On methanol the burn and the heat are the mixture's, not the water's.
    bool methanol = false;
    bool mixture_adjustable = false;
    /// 0 (the engine's own, rich) to 1 (its leanest).
    double mixture = 0.0;
    /// Whether the mixture as set is richer than the one that burns best.
    bool richer_than_best = false;
    /// Charge air hotter than this wears the engine; 0 if not known [K].
    double heat_limit_k = 0.0;
};

/// The context of a pull on `engine` (as tuned: the torque peak and the
/// mixture are read from it), set as `tuning` says.
[[nodiscard]] LogContext log_context(const engine::Params& engine,
                                     const vehicle::Tuning& tuning) noexcept;

/// A sight, where in the pull it is (the distance pulled, from and to
/// [m]) and what to try.
struct Mark {
    Sight sight = Sight::kBog;
    double from_m = 0.0;
    double to_m = 0.0;
    Advice advice = Advice::kNone;
};

/// At most one mark of each sight.
inline constexpr std::size_t kMaxMarks = 5;

struct Reading {
    std::array<Mark, kMaxMarks> marks{};
    std::size_t count = 0;
};

/// The crew chief's reading of `samples` (a pull's log, in time order),
/// the marks in the order of where they start. Nothing for a log too short
/// to read; `params` must be valid.
[[nodiscard]] Reading read_log(std::span<const session::LogSample> samples,
                               const LogContext& context, const ReadingParams& params) noexcept;

}  // namespace tp::crew
