#pragma once

#include "tp/core/engine/engine.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/event/event.hpp"
#include "tp/core/math/random.hpp"

#include <array>
#include <cstdint>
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
    /// before the tractor pulls again).
    double wear_after = 0.0;
    engine::Breakage breakage = engine::Breakage::kNone;
};

/// The wear a pull with `stress` leaves an engine of `params` at, and
/// whether it broke (engine::breaks, one draw from `draws`). An engine
/// without a durability never wears and takes no draw.
[[nodiscard]] Worn wear_pull(const engine::Params& params, double wear_before,
                             const engine::Stress& stress, math::SplitMix64& draws) noexcept;

/// `wear`'s value for `puller`, 0 outside it (a field that starts fresh).
[[nodiscard]] double wear_of(std::span<const double> wear, int puller) noexcept;

}  // namespace tp::field
