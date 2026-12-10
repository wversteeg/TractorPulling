#include "tp/core/field/wear.hpp"

#include <cstddef>

namespace tp::field {

std::optional<run::Breakdown> breakdown_for(const engine::Params& params, double wear_before,
                                            math::SplitMix64& draws) noexcept {
    if (!params.durability) {
        return std::nullopt;
    }
    return run::Breakdown{.wear_before = wear_before, .draw = draws.uniform()};
}

Worn worn_by(const engine::Params& params, double wear_before, const run::Result& result) noexcept {
    if (!params.durability) {
        return {.wear_after = wear_before, .breakage = engine::Breakage::kNone};
    }
    if (result.breakage != engine::Breakage::kNone) {
        return {.wear_after = 0.0, .breakage = result.breakage};
    }
    return {.wear_after = wear_before + engine::wear_of(*params.durability, result.stress),
            .breakage = engine::Breakage::kNone};
}

double wear_of(std::span<const double> wear, int puller) noexcept {
    return puller >= 0 && static_cast<std::size_t>(puller) < wear.size()
               ? wear[static_cast<std::size_t>(puller)]
               : 0.0;
}

}  // namespace tp::field
