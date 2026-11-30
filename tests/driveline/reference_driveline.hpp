#pragma once

#include "tp/core/driveline/driveline.hpp"
#include "tp/core/units/conversions.hpp"

namespace tp::driveline::testing {

// Mirrors data/drivelines/farm_stock_light.toml: 8 forward gears and a
// reverse; with a 0.8 m tire at 2200 rpm, 1st is ~2 km/h, 4th ~7 km/h, the
// pulling gears 5th and 6th ~11-13 km/h, the road gears 7th ~23 km/h and
// 8th ~30 km/h, reverse ~9 km/h.
inline Params reference_params() {
    return Params{
        .gear_ratios = {15.0, 10.5, 7.0, 4.2, 2.65, 2.4, 1.3, 1.0},
        .gear_count = 8,
        .reverse_ratio = 3.4,
        .final_drive_ratio = 22.0,
        .efficiency = 0.9,
        .input_inertia_kg_m2 = 0.05,
        .output_inertia_kg_m2 = 2.0,
        .drag_torque_nm = 2.0,
        .viscous_drag_nm_s_rad = 1.05 / units::rpm_to_rad_s(1000.0),
        .load_downshift_gears = 1,
    };
}

// Without losses, for conservation tests.
inline Params lossless_params() {
    Params p = reference_params();
    p.efficiency = 1.0;
    p.drag_torque_nm = 0.0;
    p.viscous_drag_nm_s_rad = 0.0;
    return p;
}

}  // namespace tp::driveline::testing
