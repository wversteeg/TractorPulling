#include "tp/core/vehicle/tuning.hpp"

#include <algorithm>
#include <optional>

namespace tp::vehicle {

Tuning as_built(const Params& params) noexcept {
    return {.ballast_position = params.chassis.ballast.position,
            .rear_tire_pressure_bar = params.rear_tire.pressure.reference_bar,
            .hitch_height_m = params.chassis.hitch_height_m};
}

double hitch_setting(const Params& params, double wanted_m) noexcept {
    // Written so that NaN is the top hole too.
    if (!(wanted_m < params.chassis.hitch_height_m) || !(wanted_m > 0.0)) {
        return 0.0;
    }
    return wanted_m;
}

double water_flow_kg_s(const engine::Params& engine, double share) noexcept {
    if (!engine.charge_air) {
        return 0.0;
    }
    const double own_kg_s = engine.charge_air->water_kg_s;
    const double max_kg_s = engine.settings.water_max_kg_s;
    // Written so that NaN keeps the engine's own flow too.
    if (!(max_kg_s > 0.0) || !(share > 0.0)) {
        return own_kg_s;
    }
    return own_kg_s + (std::min(share, 1.0) * (max_kg_s - own_kg_s));
}

namespace {

// The engine with its settings applied, each held to its range; one it
// does not have, or a fuel curve it cannot take, stays as it comes.
engine::Params tuned_engine(const engine::Params& params, const Tuning& tuning) noexcept {
    engine::Params out = params;
    if (std::optional<engine::Params> curved = engine::with_fuel_curve(params, tuning.fuel_curve)) {
        out = *curved;
    }
    // Written so that NaN keeps the turbo's own boost and the engine's own
    // flow too.
    const double range = params.settings.wastegate_range;
    if (range > 0.0 && tuning.wastegate > 0.0) {
        out.boost_cap_pa =
            params.full_boost_pressure_pa * (1.0 - (std::min(tuning.wastegate, 1.0) * range));
    }
    if (out.charge_air && tuning.water > 0.0) {
        out.charge_air->water_kg_s = water_flow_kg_s(params, tuning.water);
    }
    const double leanest = params.settings.leanest_fuel_per_air;
    if (out.charge_air && out.charge_air->methanol && leanest > 0.0 && tuning.mixture > 0.0) {
        double& fuel_per_air = out.charge_air->methanol->fuel_per_air;
        fuel_per_air += std::min(tuning.mixture, 1.0) * (leanest - fuel_per_air);
    }
    // The map last, on the curve as tilted.
    if (std::optional<engine::Params> mapped = engine::with_map(out, tuning.map)) {
        out = *mapped;
    }
    return out;
}

}  // namespace

Params tuned(const Params& params, const Tuning& tuning) noexcept {
    Params out = params;
    out.chassis = chassis::with_ballast_at(params.chassis, tuning.ballast_position);
    out.rear_tire = tire::at_pressure(params.rear_tire, tuning.rear_tire_pressure_bar);
    out.engine = tuned_engine(params.engine, tuning);
    // Written so that NaN keeps the top hole too.
    const double low_m = params.chassis.hitch_min_height_m;
    if (low_m > 0.0 && tuning.hitch_height_m > 0.0) {
        out.chassis.hitch_height_m =
            std::clamp(tuning.hitch_height_m, low_m, params.chassis.hitch_height_m);
    }
    return out;
}

}  // namespace tp::vehicle
