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

double boost_cap_step_pa(const Params& params, double share) noexcept {
    const engine::Params& e = params.engine;
    if (!(share > 0.0) || e.settings.wastegate_range <= 0.0) {
        return 0.0;
    }
    return e.full_boost_pressure_pa * (1.0 - (std::min(share, 1.0) * e.settings.wastegate_range));
}

double water_step_kg_s(const Params& params, double share) noexcept {
    if (!(share > 0.0)) {
        return 0.0;
    }
    return std::min(share, 1.0) * params.engine.settings.water_max_kg_s;
}

namespace {

// The engine with its settings applied, each held to its range; one it
// does not have, or a fuel curve it cannot take, stays as it comes.
engine::Params tuned_engine(const engine::Params& params, const Tuning& tuning) noexcept {
    engine::Params out = params;
    if (std::optional<engine::Params> curved = engine::with_fuel_curve(params, tuning.fuel_curve)) {
        out = *curved;
    }
    const double full_pa = params.full_boost_pressure_pa;
    // Written so that NaN keeps the turbo's own boost too.
    if (params.settings.wastegate_range > 0.0 && tuning.boost_cap_pa > 0.0) {
        out.boost_cap_pa = std::clamp(tuning.boost_cap_pa,
                                      full_pa * (1.0 - params.settings.wastegate_range), full_pa);
    }
    const double water_max_kg_s = params.settings.water_max_kg_s;
    if (out.charge_air && water_max_kg_s > 0.0 && tuning.water_kg_s > 0.0) {
        out.charge_air->water_kg_s = std::min(tuning.water_kg_s, water_max_kg_s);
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
