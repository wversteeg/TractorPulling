#include "tp/data/engine/engine_loader.hpp"

#include "tp/core/math/curve.hpp"
#include "tp/core/units/conversions.hpp"

#include <cmath>
#include <optional>
#include <string_view>

#include "../common/toml_reader.hpp"

namespace tp::data {

namespace {

using units::rpm_to_rad_s;

// Rpm per "1000 rpm", for friction given per 1000 rpm in the data files.
constexpr double kRpmPerKiloRpm = 1000.0;
constexpr double kCubicMetresPerLitre = 1e-3;

// The message for engine.cylinders names the limit; it must follow it.
static_assert(engine::kMaxCylinders == 16, "update engine.cylinders' message below");

struct FieldError {
    std::string_view field;
    std::string_view reason;
};

FieldError describe(engine::ParamError error) {
    using engine::ParamError;
    switch (error) {
        case ParamError::kNotFinite:
            return {"engine", "all values must be finite"};
        case ParamError::kInertiaNotPositive:
            return {"engine.inertia_kg_m2", "must be > 0"};
        case ParamError::kStallNotPositive:
            return {"engine.stall_rpm", "must be > 0"};
        case ParamError::kStallNotBelowIdle:
            return {"engine.stall_rpm", "must be below idle_rpm"};
        case ParamError::kIdleNotBelowRated:
            return {"engine.idle_rpm", "must be below rated_rpm"};
        case ParamError::kRatedNotBelowHighIdle:
            return {"engine.rated_rpm", "must be below high_idle_rpm"};
        case ParamError::kDroopTooShort:
            return {"engine.rated_rpm", "must be at least 25 rpm below high_idle_rpm"};
        case ParamError::kMaxHighIdleBelowHighIdle:
            return {"engine.max_high_idle_rpm", "must not be below high_idle_rpm"};
        case ParamError::kFrictionNegative:
            return {"engine.friction", "must not be negative"};
        case ParamError::kNaTorqueFractionOutOfRange:
            return {"engine.turbo.na_torque_fraction", "must be in (0, 1]"};
        case ParamError::kTurboTimeConstantNotPositive:
            return {"engine.turbo.time_constant_s", "must be > 0"};
        case ParamError::kBoostRangeInvalid:
            return {"engine.turbo", "need 0 <= boost_onset_rpm < full_boost_rpm"};
        case ParamError::kBoostPressureNegative:
            return {"engine.turbo.full_boost_bar", "must not be negative"};
        case ParamError::kTurboUpgradeNegative:
            return {"engine.turbo.bigger",
                    "torque_gain_per_bar, spool_rpm_per_bar and lag_s_per_bar must not be "
                    "negative"};
        case ParamError::kTurboStagesInvalid:
            return {"engine.turbo.stages",
                    "every stage needs pressure_ratio above 1, 0 <= boost_onset_rpm < "
                    "full_boost_rpm and time_constant_s above 0, and turbo.full_boost_bar more "
                    "than the stages make together"};
        case ParamError::kCylindersOutOfRange:
            return {"engine.cylinders", "must be a whole number from 0 to 16"};
        case ParamError::kTorqueCurveNegative:
            return {"engine.torque_curve.torque_nm", "must not be negative"};
        case ParamError::kTorqueCurveDoesNotCoverRange:
            return {"engine.torque_curve.rpm",
                    "must span idle_rpm to high_idle_rpm and max_high_idle_rpm"};
        case ParamError::kDurabilityInvalid:
            return {"engine.durability",
                    "needs every value finite and not negative, rev_limit_rpm, "
                    "boost_limit_bar and heat_limit_c above 0, and wear_per_k_s 0 without "
                    "[engine.charge_air]"};
        case ParamError::kChargeAirInvalid:
            return {"engine.charge_air",
                    "needs turbo.full_boost_bar > 0, a positive ambient temperature, "
                    "atmosphere and core_time_constant_s, compressor_efficiency in (0, 1], "
                    "cooler_effectiveness and core_soak_share in [0, 1], water and its "
                    "cooling and loss not negative, the cooling below the ambient, "
                    "displacement_l > 0 and volumetric_efficiency in (0, 1]; with methanol no "
                    "water, fuel_per_air and best_fuel_per_air above 0, burn_loss not negative "
                    "and leaving some torque, and evaporating_share in [0, 1]"};
        case ParamError::kSettingsInvalid:
            return {"engine.settings",
                    "needs every value finite and not negative, fuel_curve_tilt and "
                    "wastegate_range below 1, turbo.full_boost_bar with a wastegate_range, "
                    "water_max_kg_s 0 without [engine.charge_air] or on methanol, map_torque_gain "
                    "below 1 and leanest_fuel_per_air 0 without methanol, else no more than its "
                    "fuel_per_air and leaving some torque"};
    }
    return {"engine", "invalid"};
}

// The turbo stages after the first (optional, [[engine.turbo.stages]], in
// the air's order; the first is [engine.turbo] itself).
void read_stages(const toml::table& root, detail::Reader& reader, engine::Params& params) {
    const toml::node_view<const toml::node> node = root.at_path("engine.turbo.stages");
    if (!node) {
        return;
    }
    const toml::array* stages = node.as_array();
    if (stages == nullptr || stages->empty() || stages->size() > params.later_stages.size()) {
        reader.fail("engine.turbo.stages", "must list the 1 or 2 stages after the first");
        return;
    }
    for (std::size_t i = 0; i < stages->size(); ++i) {
        const toml::table* stage = (*stages)[i].as_table();
        const auto value = [&](std::string_view key) {
            return stage != nullptr ? stage->at_path(key).value<double>() : std::nullopt;
        };
        const std::optional<double> ratio = value("pressure_ratio");
        const std::optional<double> onset_rpm = value("boost_onset_rpm");
        const std::optional<double> full_rpm = value("full_boost_rpm");
        const std::optional<double> time_constant_s = value("time_constant_s");
        if (!ratio || !onset_rpm || !full_rpm || !time_constant_s) {
            reader.fail("engine.turbo.stages",
                        "every stage needs its pressure_ratio, boost_onset_rpm, full_boost_rpm "
                        "and time_constant_s");
            return;
        }
        params.later_stages.at(i) = {.pressure_ratio = *ratio,
                                     .boost_onset_omega_rad_s = rpm_to_rad_s(*onset_rpm),
                                     .full_boost_omega_rad_s = rpm_to_rad_s(*full_rpm),
                                     .time_constant_s = *time_constant_s};
    }
    params.later_stage_count = stages->size();
}

// Methanol as the fuel (optional, [engine.charge_air.methanol]), at the
// mixture the torque curve was taken at.
std::optional<engine::Methanol> read_methanol(detail::Reader& reader) {
    if (!reader.has("engine.charge_air.methanol")) {
        return std::nullopt;
    }
    const double fuel_per_air = reader.number("engine.charge_air.methanol.fuel_per_air");
    return engine::Methanol{
        .fuel_per_air = fuel_per_air,
        .curve_fuel_per_air = fuel_per_air,
        .best_fuel_per_air = reader.number("engine.charge_air.methanol.best_fuel_per_air"),
        .burn_loss = reader.number("engine.charge_air.methanol.burn_loss"),
        .evaporating_share = reader.number("engine.charge_air.methanol.evaporating_share"),
    };
}

Result<engine::Params> read_engine(const toml::table& root, std::string_view source) {
    detail::Reader reader{root, source};

    const std::optional<math::Curve> torque_curve =
        reader.curve("engine.torque_curve", "rpm", "torque_nm", units::kRadPerSecPerRpm);
    const double inertia_kg_m2 = reader.number("engine.inertia_kg_m2");
    const double idle_rpm = reader.number("engine.idle_rpm");
    const double rated_rpm = reader.number("engine.rated_rpm");
    const double high_idle_rpm = reader.number("engine.high_idle_rpm");
    // Optional: without it the governor's cut-off has no stop.
    const double max_high_idle_rpm =
        reader.optional_number("engine.max_high_idle_rpm").value_or(0.0);
    const double stall_rpm = reader.number("engine.stall_rpm");
    const double friction_nm = reader.number("engine.friction.constant_nm");
    const double viscous_nm_per_krpm = reader.number("engine.friction.viscous_nm_per_1000_rpm");
    const double na_torque_fraction = reader.number("engine.turbo.na_torque_fraction");
    const double turbo_time_constant_s = reader.number("engine.turbo.time_constant_s");
    const double boost_onset_rpm = reader.number("engine.turbo.boost_onset_rpm");
    const double full_boost_rpm = reader.number("engine.turbo.full_boost_rpm");
    // Optional, for the boost gauge only.
    const double full_boost_bar =
        reader.optional_number("engine.turbo.full_boost_bar").value_or(0.0);
    // Optional: how a bigger turbo changes the engine (the garage's).
    const double torque_gain_per_bar =
        reader.optional_number("engine.turbo.bigger.torque_gain_per_bar").value_or(0.0);
    const double spool_rpm_per_bar =
        reader.optional_number("engine.turbo.bigger.spool_rpm_per_bar").value_or(0.0);
    const double lag_s_per_bar =
        reader.optional_number("engine.turbo.bigger.lag_s_per_bar").value_or(0.0);
    // Optional, for the engine's sound only.
    const double cylinders = reader.optional_number("engine.cylinders").value_or(0.0);
    // How it wears (engine::Durability): rpm, bar and °C in the file.
    std::optional<engine::Durability> durability;
    if (reader.has("engine.durability")) {
        durability = engine::Durability{
            .wear_per_full_load_s = reader.number("engine.durability.wear_per_full_load_s"),
            .rev_limit_rad_s = rpm_to_rad_s(reader.number("engine.durability.rev_limit_rpm")),
            .wear_per_rev_share_s = reader.number("engine.durability.wear_per_rev_share_s"),
            .boost_limit_pa = units::bar_to_pa(reader.number("engine.durability.boost_limit_bar")),
            .wear_per_bar_s = reader.number("engine.durability.wear_per_bar_s"),
            .heat_limit_k = reader.number("engine.durability.heat_limit_c") + units::kZeroCelsius_k,
            .wear_per_k_s = reader.number("engine.durability.wear_per_k_s"),
            .break_per_wear = reader.number("engine.durability.break_per_wear"),
            // Only for an engine that takes a custom map (the garage's).
            .map_wear_gain =
                reader.optional_number("engine.durability.map_wear_gain").value_or(0.0),
            .map_break_per_wear =
                reader.optional_number("engine.durability.map_break_per_wear").value_or(0.0),
            .typical_pull_wear =
                reader.optional_number("engine.durability.typical_pull_wear").value_or(0.0),
            .typical_boost_s =
                reader.optional_number("engine.durability.typical_boost_s").value_or(0.0),
        };
    }
    // The settings a puller turns, as the engine comes (a rival's; the
    // garage sets the player's).
    const engine::SettingRanges settings{
        .fuel_curve_tilt = reader.optional_number("engine.settings.fuel_curve_tilt").value_or(0.0),
        .wastegate_range = reader.optional_number("engine.settings.wastegate_range").value_or(0.0),
        .water_max_kg_s = reader.optional_number("engine.settings.water_max_kg_s").value_or(0.0),
        .map_torque_gain = reader.optional_number("engine.settings.map_torque_gain").value_or(0.0),
        .leanest_fuel_per_air =
            reader.optional_number("engine.settings.leanest_fuel_per_air").value_or(0.0),
    };
    // The charge air (engine::ChargeAir): temperatures in °C in the file.
    std::optional<engine::ChargeAir> charge_air;
    if (reader.has("engine.charge_air")) {
        // Methanol cools the air in the water's place: such an engine has
        // no water to set.
        const std::optional<engine::Methanol> methanol = read_methanol(reader);
        const auto water = [&](std::string_view field) {
            return methanol ? reader.optional_number(field).value_or(0.0) : reader.number(field);
        };
        charge_air = engine::ChargeAir{
            .ambient_k = reader.number("engine.charge_air.ambient_c") + units::kZeroCelsius_k,
            .atmosphere_pa = reader.number("engine.charge_air.atmosphere_pa"),
            .compressor_efficiency = reader.number("engine.charge_air.compressor_efficiency"),
            .cooler_effectiveness = reader.number("engine.charge_air.cooler_effectiveness"),
            .core_soak_share = reader.number("engine.charge_air.core_soak_share"),
            .core_time_constant_s = reader.number("engine.charge_air.core_time_constant_s"),
            .water_kg_s = water("engine.charge_air.water_kg_s"),
            .displacement_m3 =
                reader.number("engine.charge_air.displacement_l") * kCubicMetresPerLitre,
            .volumetric_efficiency = reader.number("engine.charge_air.volumetric_efficiency"),
            .water_cooling_max_k = water("engine.charge_air.water_cooling_max_k"),
            .coolant_start_k =
                reader.has("engine.charge_air.coolant_start_c")
                    ? reader.number("engine.charge_air.coolant_start_c") + units::kZeroCelsius_k
                    : 0.0,
            .tank_water_kg =
                reader.optional_number("engine.charge_air.tank_water_kg").value_or(0.0),
            .core_heat_capacity_j_per_k =
                reader.optional_number("engine.charge_air.core_heat_capacity_j_per_k")
                    .value_or(0.0),
            .water_cooled_effectiveness =
                reader.optional_number("engine.charge_air.water_cooled_effectiveness")
                    .value_or(0.0),
            .drowned_torque_per_water = water("engine.charge_air.drowned_torque_per_water"),
            .map_limit_k =
                reader.has("engine.charge_air.map_limit_c")
                    ? reader.number("engine.charge_air.map_limit_c") + units::kZeroCelsius_k
                    : 0.0,
            .map_derate_per_k =
                reader.optional_number("engine.charge_air.map_derate_per_k").value_or(0.0),
            .methanol = methanol,
        };
    }
    if (const std::optional<LoadError>& error = reader.error()) {
        return *error;
    }
    if (!torque_curve) {
        return detail::make_error(source, "engine.torque_curve", "invalid");
    }
    // The map's limit and what it gives back above it go together: either
    // alone would be silently ignored.
    if (reader.has("engine.charge_air.map_limit_c") !=
        reader.has("engine.charge_air.map_derate_per_k")) {
        return detail::make_error(source, "engine.charge_air.map_limit_c",
                                  "needs map_derate_per_k with it, and the other way round");
    }
    // Out of range or not whole: validate() names it, from a value it
    // rejects.
    const int whole_cylinders =
        std::isfinite(cylinders) && cylinders == std::floor(cylinders) &&
                std::abs(cylinders) <= static_cast<double>(engine::kMaxCylinders)
            ? static_cast<int>(cylinders)
            : -1;

    engine::Params params{
        .full_load_torque_nm = *torque_curve,
        .inertia_kg_m2 = inertia_kg_m2,
        .idle_omega_rad_s = rpm_to_rad_s(idle_rpm),
        .rated_omega_rad_s = rpm_to_rad_s(rated_rpm),
        .high_idle_omega_rad_s = rpm_to_rad_s(high_idle_rpm),
        .max_high_idle_omega_rad_s = rpm_to_rad_s(max_high_idle_rpm),
        .stall_omega_rad_s = rpm_to_rad_s(stall_rpm),
        .friction_torque_nm = friction_nm,
        .viscous_friction_nm_s_rad = viscous_nm_per_krpm / rpm_to_rad_s(kRpmPerKiloRpm),
        .na_torque_fraction = na_torque_fraction,
        .turbo_time_constant_s = turbo_time_constant_s,
        .boost_onset_omega_rad_s = rpm_to_rad_s(boost_onset_rpm),
        .full_boost_omega_rad_s = rpm_to_rad_s(full_boost_rpm),
        .full_boost_pressure_pa = units::bar_to_pa(full_boost_bar),
        .turbo_torque_gain_per_bar = torque_gain_per_bar,
        .turbo_spool_omega_per_bar_rad_s = rpm_to_rad_s(spool_rpm_per_bar),
        .turbo_lag_s_per_bar = lag_s_per_bar,
        .settings = settings,
        .cylinders = whole_cylinders,
        .charge_air = charge_air,
        .durability = durability,
    };
    read_stages(root, reader, params);
    if (const std::optional<LoadError>& error = reader.error()) {
        return *error;
    }
    if (const auto error = engine::validate(params)) {
        const FieldError field_error = describe(*error);
        return detail::make_error(source, field_error.field, field_error.reason);
    }
    return params;
}

}  // namespace

Result<engine::Params> parse_engine(std::string_view toml_text, std::string_view source_name) {
    return detail::parse_with<engine::Params>(toml_text, source_name, &read_engine);
}

Result<engine::Params> load_engine(std::string_view path, const ReadFile& read) {
    return detail::load_file_with<engine::Params>(path, read, &read_engine);
}

Result<engine::Params> load_engine(const std::filesystem::path& path) {
    return load_engine(path.generic_string(), read_from_disk);
}

}  // namespace tp::data
