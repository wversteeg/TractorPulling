#include "tp/core/engine/wear.hpp"

#include "tp/core/units/conversions.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace tp::engine {

namespace {

struct Parts {
    double full_load = 0.0;
    double revs = 0.0;
    double boost = 0.0;
    double heat = 0.0;
};

Parts wear_parts(const Durability& d, const Stress& s) noexcept {
    return {.full_load = d.wear_per_full_load_s * s.full_load_s,
            .revs = d.wear_per_rev_share_s * s.rev_share_s,
            .boost = d.wear_per_bar_s * s.boost_bar_s,
            .heat = d.wear_per_k_s * s.heat_k_s};
}

}  // namespace

void add_stress(Stress& stress, const Params& params, const State& state, const Output& output,
                double dt_s) noexcept {
    if (!params.durability) {
        return;
    }
    const Durability& d = *params.durability;
    stress.map = params.map;
    if (output.fuel >= kFullLoadFuel) {
        stress.full_load_s += dt_s;
    }
    if (d.rev_limit_rad_s > 0.0) {
        const double over_share = state.omega_rad_s / d.rev_limit_rad_s - 1.0;
        stress.rev_share_s += std::max(over_share, 0.0) * dt_s;
    }
    const double boost_pa = state.boost * params.full_boost_pressure_pa;
    stress.boost_bar_s += std::max(units::pa_to_bar(boost_pa - d.boost_limit_pa), 0.0) * dt_s;
    if (output.charge_air_k > 0.0) {
        stress.heat_k_s += std::max(output.charge_air_k - d.heat_limit_k, 0.0) * dt_s;
    }
}

double wear_of(const Durability& durability, const Stress& stress) noexcept {
    const Parts p = wear_parts(durability, stress);
    const double wear = p.full_load + p.revs + p.boost + p.heat;
    // On the soft map exactly the parts' sum.
    if (!(stress.map > 0.0)) {
        return wear;
    }
    return wear * (1.0 + (durability.map_wear_gain * stress.map));
}

double break_chance(const Durability& durability, double wear_before, double pull_wear,
                    double map) noexcept {
    const double after = wear_before + pull_wear;
    // A pull that adds no wear (an engine never driven at full load) cannot
    // break it; the event rebuilds a worn-out one before it pulls again.
    if (pull_wear <= 0.0) {
        return 0.0;
    }
    if (after >= 1.0) {
        return 1.0;
    }
    // The cube of the wear after the pull: a fresh or well-kept engine
    // hardly ever breaks, a neglected one soon does. Multiplied out, as
    // std::pow is not bound to round alike on every platform.
    const double worn =
        std::clamp(durability.break_per_wear * pull_wear * after * after * after, 0.0, 1.0);
    // On the soft map exactly the wear's chance.
    if (!(map > 0.0)) {
        return worn;
    }
    const double mapped =
        std::clamp(durability.map_break_per_wear * std::min(map, 1.0) * pull_wear, 0.0, 1.0);
    return 1.0 - ((1.0 - worn) * (1.0 - mapped));
}

namespace {

double held_map(double map) noexcept {
    return std::isfinite(map) ? std::clamp(map, 0.0, 1.0) : 0.0;
}

}  // namespace

double typical_pull_wear(const Durability& durability, double boost_pa, double map) noexcept {
    const double over_bar =
        std::isfinite(boost_pa)
            ? std::max(units::pa_to_bar(boost_pa - durability.boost_limit_pa), 0.0)
            : 0.0;
    const double wear = durability.typical_pull_wear +
                        (durability.wear_per_bar_s * over_bar * durability.typical_boost_s);
    return wear * (1.0 + (durability.map_wear_gain * held_map(map)));
}

double estimated_break_chance(const Durability& durability, double wear_before, double boost_pa,
                              double map, int pulls) noexcept {
    // Nothing shown for an engine without a typical pull to go by.
    if (!(durability.typical_pull_wear > 0.0)) {
        return 0.0;
    }
    const double held = held_map(map);
    const double pull_wear = typical_pull_wear(durability, boost_pa, held);
    // Each pull it survives leaves it more worn for the next.
    double survives = 1.0;
    double wear = wear_before;
    for (int pull = 0; pull < pulls; ++pull) {
        survives *= 1.0 - break_chance(durability, wear, pull_wear, held);
        wear += pull_wear;
    }
    return 1.0 - survives;
}

Breakage weakest(const Durability& durability, const Stress& stress) noexcept {
    const Parts p = wear_parts(durability, stress);
    // On a tie the first: the order is the parts' from the bottom end up.
    const std::array<std::pair<double, Breakage>, 4> parts{{{p.full_load, Breakage::kBearings},
                                                            {p.revs, Breakage::kRod},
                                                            {p.boost, Breakage::kHeadGasket},
                                                            {p.heat, Breakage::kPiston}}};
    std::pair<double, Breakage> worst = parts[0];
    for (const auto& part : parts) {
        if (part.first > worst.first) {
            worst = part;
        }
    }
    return worst.second;
}

Breakage breaks(const Durability& durability, double wear_before, const Stress& stress,
                double draw) noexcept {
    const double chance =
        break_chance(durability, wear_before, wear_of(durability, stress), stress.map);
    return draw < chance ? weakest(durability, stress) : Breakage::kNone;
}

bool valid(const Durability& d) noexcept {
    const std::array values{d.wear_per_full_load_s, d.rev_limit_rad_s,   d.wear_per_rev_share_s,
                            d.boost_limit_pa,       d.wear_per_bar_s,    d.heat_limit_k,
                            d.wear_per_k_s,         d.break_per_wear,    d.map_wear_gain,
                            d.map_break_per_wear,   d.typical_pull_wear, d.typical_boost_s};
    return std::ranges::all_of(values, [](double v) { return std::isfinite(v) && v >= 0.0; }) &&
           d.rev_limit_rad_s > 0.0 && d.boost_limit_pa > 0.0 && d.heat_limit_k > 0.0;
}

}  // namespace tp::engine
