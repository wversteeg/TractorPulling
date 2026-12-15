#include "tire_fields.hpp"

namespace tp::data::detail {

tire::Size read_tire_size(Reader& reader, std::string_view table) {
    return {
        .radius_m = reader.number(field_path(table, "radius_m")),
        .section_width_m = reader.number(field_path(table, "section_width_m")),
        .section_height_m = reader.number(field_path(table, "section_height_m")),
        .deflection_m = reader.number(field_path(table, "deflection_m")),
    };
}

tire::Cornering read_cornering(Reader& reader, std::string_view table) {
    return {
        .stiffness_per_rad = reader.number(field_path(table, "stiffness_per_rad")),
        .limit = reader.number(field_path(table, "limit")),
        .mobility_rate = reader.number(field_path(table, "mobility_rate")),
        .relaxation_length_m = reader.number(field_path(table, "relaxation_length_m")),
    };
}

TireFieldError describe(tire::ParamError error) {
    using tire::ParamError;
    switch (error) {
        case ParamError::kNotFinite:
            return {"", "all values must be finite"};
        case ParamError::kRadiusNotPositive:
            return {"radius_m", "must be > 0"};
        case ParamError::kSectionNotPositive:
            return {"section_width_m", "section width and height must be > 0"};
        case ParamError::kDeflectionOutOfRange:
            return {"deflection_m", "must be at least 0 and less than the section height"};
        case ParamError::kTractionLimitOutOfRange:
            return {"traction.limit", "must be in (0, 2]"};
        case ParamError::kTractionRateNotPositive:
            return {"traction", "mobility_rate and slip_rate must be > 0"};
        case ParamError::kLoadSensitivityInvalid:
            return {"traction.load_sensitivity",
                    "must be >= 0 and below 1, with reference_load_n > 0 when set"};
        case ParamError::kSpinGripOutOfRange:
            return {"traction",
                    "slow_spin_grip and fast_spin_grip must be in (0, 1], spin_speed_m_s > 0, "
                    "fall_speed_m_s >= 0"};
        case ParamError::kLugGripOutOfRange:
            return {"traction", "lug_bearing_mpa must be >= 0 and unsunk_lug_grip in (0, 1]"};
        case ParamError::kShearBiteOutOfRange:
            return {"traction.shear_bite",
                    "must be in [0, 1], and needs the tire's reference pressure when above 0"};
        case ParamError::kDiggingOutOfRange:
            return {"digging", "rate must be >= 0 and escape_speed_m_s > 0"};
        case ParamError::kInertiaNotPositive:
            return {"wheel_inertia_kg_m2", "must be > 0"};
        case ParamError::kMinReferenceSpeedNotPositive:
            return {"min_reference_speed_m_s", "must be > 0"};
        case ParamError::kCorneringNotPositive:
            return {"cornering",
                    "stiffness_per_rad, mobility_rate and relaxation_length_m must be > 0"};
        case ParamError::kCorneringLimitOutOfRange:
            return {"cornering.limit", "must be in (0, 2]"};
        case ParamError::kGradesOutOfRange:
            return {"grades", "each grade's limit must be in (0, 2] and above the one before"};
        case ParamError::kPressureOutOfRange:
            return {"pressure",
                    "need 0 < min_bar <= reference_bar <= max_bar, lug_squirm in [0, 1), "
                    "squirm_speed_m_s and carcass_loss >= 0, "
                    "and the deflection at min_bar under the section height"};
    }
    return {"", "invalid"};
}

std::string field_path(std::string_view table, std::string_view field) {
    std::string path{table};
    if (!field.empty()) {
        path += '.';
        path += field;
    }
    return path;
}

}  // namespace tp::data::detail
