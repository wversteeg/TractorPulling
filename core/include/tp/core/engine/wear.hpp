#pragma once

#include "tp/core/engine/engine.hpp"

#include <cstdint>
#include <optional>

namespace tp::engine {

/// What a pull asked of the engine beyond its limits (Durability), summed
/// over the pull: plain data, derived from the run's state.
struct Stress {
    /// Time at full fuel [s].
    double full_load_s = 0.0;
    /// Revs above the limit, integrated: share of the rated speed × s.
    double rev_share_s = 0.0;
    /// Boost above the limit, integrated [bar·s].
    double boost_bar_s = 0.0;
    /// Charge air above the limit, integrated [K·s].
    double heat_k_s = 0.0;
    /// The custom map the pull ran on (Params::map), 0 to 1.
    double map = 0.0;
};

/// Above this fuel command the engine counts as at full load.
inline constexpr double kFullLoadFuel = 0.9;

/// Adds one step of `dt_s` at the engine's `state` and `output` to
/// `stress`. Nothing for an engine without a Durability.
void add_stress(Stress& stress, const Params& params, const State& state, const Output& output,
                double dt_s) noexcept;

/// The wear a pull's `stress` adds: its parts', times 1 + map_wear_gain ×
/// the map it ran on.
[[nodiscard]] double wear_of(const Durability& durability, const Stress& stress) noexcept;

/// The chance that a pull adding `pull_wear` to an engine worn
/// `wear_before` on the custom map `map` (0 to 1) breaks it, 0 to 1; a
/// worn-out engine (wear 1) always. The wear's chance and the map's
/// (map_break_per_wear × map × pull_wear) are independent: either breaks it.
[[nodiscard]] double break_chance(const Durability& durability, double wear_before,
                                  double pull_wear, double map = 0.0) noexcept;

/// The wear a typical pull adds (Durability::typical_pull_wear, plus
/// typical_boost_s at `boost_pa`, the engine's full boost as capped),
/// worn faster on the custom map `map` as wear_of(); not the simulation's.
[[nodiscard]] double typical_pull_wear(const Durability& durability, double boost_pa,
                                       double map) noexcept;

/// The chance shown before a pull that `pulls` typical pulls in a row
/// (typical_pull_wear) break an engine worn `wear_before` at `boost_pa`
/// on its custom map at `map`, each wearing it further; 0 without a
/// typical pull's wear.
[[nodiscard]] double estimated_break_chance(const Durability& durability, double wear_before,
                                            double boost_pa, double map, int pulls) noexcept;

/// What breaks: the part the pull's worst stress loads.
enum class Breakage : std::uint8_t {
    kNone,
    /// Full load for long: the bearings.
    kBearings,
    /// Revs: a connecting rod.
    kRod,
    /// Boost: the head gasket.
    kHeadGasket,
    /// Heat: a piston.
    kPiston,
};

/// The part `stress` loads most, by the wear each stress adds.
[[nodiscard]] Breakage weakest(const Durability& durability, const Stress& stress) noexcept;

/// Whether the pull breaks the engine: `draw` is a uniform number in
/// [0, 1) from the event's seeded stream.
[[nodiscard]] Breakage breaks(const Durability& durability, double wear_before,
                              const Stress& stress, double draw) noexcept;

/// Every value finite and not negative, the rev limit at least 1.
[[nodiscard]] bool valid(const Durability& durability) noexcept;

}  // namespace tp::engine
