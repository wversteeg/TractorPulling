#pragma once

#include "tp/core/soil/soil.hpp"
#include "tp/core/tire/tire.hpp"

namespace tp::tire::testing {

// Mirrors data/tires/pulling_rear.toml: a large rear tractor tire with
// pulling lugs.
inline Params reference_params() {
    return Params{
        .size = {.radius_m = 0.8,
                 .section_width_m = 0.47,
                 .section_height_m = 0.4,
                 .deflection_m = 0.05},
        .traction = {.limit = 0.63,
                     .mobility_rate = 0.1,
                     .slip_rate = 18.0,
                     .slow_spin_grip = 1.0,
                     .fast_spin_grip = 0.95,
                     .spin_speed_m_s = 4.0,
                     .lug_bearing_pa = 1.5e6,
                     .unsunk_lug_grip = 0.5,
                     .shear_bite = 0.75},
        .cornering = {.stiffness_per_rad = 4.0,
                      .limit = 0.8,
                      .mobility_rate = 0.1,
                      .relaxation_length_m = 0.8},
        .wheel_inertia_kg_m2 = 30.0,
        .min_reference_speed_m_s = 0.5,
        .pressure = {.reference_bar = 0.8,
                     .min_bar = 0.4,
                     .max_bar = 1.3,
                     .lug_squirm = 0.5,
                     .squirm_speed_m_s = 5.0,
                     .carcass_loss = 0.12},
        .digging = {.rate = 0.005, .escape_speed_m_s = 0.5},
    };
}

// Mirrors the front tires in data/tractors/farm_stock_light.toml.
inline Size front_size() {
    return Size{
        .radius_m = 0.5, .section_width_m = 0.28, .section_height_m = 0.25, .deflection_m = 0.025};
}

// Mirrors the front tires' side grip in data/tractors/farm_stock_light.toml.
inline Cornering front_cornering() {
    return Cornering{
        .stiffness_per_rad = 5.0, .limit = 0.7, .mobility_rate = 0.1, .relaxation_length_m = 0.5};
}

// The reference track's soil: moist, rolled clay and sand.
inline soil::Composition reference_soil() {
    return soil::Composition{.clay_fraction = 0.5, .moisture = 0.14, .compaction = 0.8};
}

inline soil::Surface reference_surface() {
    return soil::surface(reference_soil());
}

}  // namespace tp::tire::testing
