#pragma once

#include "tp/core/engine/engine.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/event/event.hpp"
#include "tp/core/math/random.hpp"
#include "tp/core/run/run.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace tp::field {

/// Each puller's engine wear, 0 fresh to 1 worn out, by their index in the
/// field.
using Wear = std::array<double, event::kMaxPullers>;

/// The breakage draws (`seed ^ kWearStream`), apart from the gear guesses
/// and the pulls, so that they shift neither.
inline constexpr std::uint64_t kWearStream = 0xd1b54a32d192ed03ULL;

/// What a pull did to an engine.
struct Worn {
    /// The wear after the pull; 0 after a breakage (the engine is rebuilt
    /// after the event, its puller out of it).
    double wear_after = 0.0;
    engine::Breakage breakage = engine::Breakage::kNone;
};

/// Whether and when a counting pull may break an engine of `params` worn
/// `wear_before` (run::Breakdown): one draw from `draws`, taken before the
/// pull. An engine without a durability never breaks and takes no draw.
[[nodiscard]] std::optional<run::Breakdown> breakdown_for(const engine::Params& params,
                                                          double wear_before,
                                                          math::SplitMix64& draws) noexcept;

/// What the pull that ended in `result` did to an engine of `params` worn
/// `wear_before`: its wear added, or what broke in it.
[[nodiscard]] Worn worn_by(const engine::Params& params, double wear_before,
                           const run::Result& result) noexcept;

/// `wear`'s value for `puller`, 0 outside it (a field that starts fresh).
[[nodiscard]] double wear_of(std::span<const double> wear, int puller) noexcept;

}  // namespace tp::field
