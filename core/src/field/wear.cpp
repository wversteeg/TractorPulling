#include "tp/core/field/wear.hpp"

#include <cstddef>

namespace tp::field {

Worn wear_pull(const engine::Params& params, double wear_before, const engine::Stress& stress,
               math::SplitMix64& draws) noexcept {
    if (!params.durability) {
        return {.wear_after = wear_before, .breakage = engine::Breakage::kNone};
    }
    const engine::Durability& d = *params.durability;
    const engine::Breakage broke = engine::breaks(d, wear_before, stress, draws.uniform());
    if (broke != engine::Breakage::kNone) {
        return {.wear_after = 0.0, .breakage = broke};
    }
    return {.wear_after = wear_before + engine::wear_of(d, stress),
            .breakage = engine::Breakage::kNone};
}

double wear_of(std::span<const double> wear, int puller) noexcept {
    return puller >= 0 && static_cast<std::size_t>(puller) < wear.size()
               ? wear[static_cast<std::size_t>(puller)]
               : 0.0;
}

}  // namespace tp::field
