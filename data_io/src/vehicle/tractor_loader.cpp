#include "tp/data/vehicle/tractor_loader.hpp"

#include "tp/core/math/trig.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/core/units/conversions.hpp"
#include "tp/data/clutch/clutch_loader.hpp"
#include "tp/data/driveline/driveline_loader.hpp"
#include "tp/data/engine/engine_loader.hpp"
#include "tp/data/tire/tire_loader.hpp"

#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "../common/toml_reader.hpp"
#include "../tire/tire_fields.hpp"

namespace tp::data {

namespace {

struct FieldError {
    std::string_view field;
    std::string_view reason;
};

// The optional [tractor.chassis.ballast] table: without it, no weights to
// move.
chassis::Ballast read_ballast(detail::Reader& reader) {
    if (!reader.has("tractor.chassis.ballast")) {
        return {};
    }
    return {.mass_kg = reader.number("tractor.chassis.ballast.mass_kg"),
            .rear_ahead_of_rear_axle_m =
                reader.number("tractor.chassis.ballast.rear_ahead_of_rear_axle_m"),
            .front_ahead_of_rear_axle_m =
                reader.number("tractor.chassis.ballast.front_ahead_of_rear_axle_m"),
            .position = reader.number("tractor.chassis.ballast.position"),
            // Optional: weights not free to move are fixed at the back.
            .fixed_position =
                reader.optional_number("tractor.chassis.ballast.fixed_position").value_or(0.0)};
}

FieldError describe(chassis::ParamError error) {
    using chassis::ParamError;
    switch (error) {
        case ParamError::kNotFinite:
            return {"tractor.chassis", "all values must be finite"};
        case ParamError::kMassNotPositive:
            return {"tractor.chassis.mass_kg", "must be > 0"};
        case ParamError::kWheelbaseNotPositive:
            return {"tractor.chassis.wheelbase_m", "must be > 0"};
        case ParamError::kCgOutsideWheelbase:
            return {"tractor.chassis.cg_ahead_of_rear_axle_m", "must lie between the axles"};
        case ParamError::kCgHeightNotPositive:
            return {"tractor.chassis.cg_height_m", "must be > 0"};
        case ParamError::kPitchInertiaNotPositive:
            return {"tractor.chassis.pitch_inertia_kg_m2", "must be > 0"};
        case ParamError::kYawInertiaNotPositive:
            return {"tractor.chassis.yaw_inertia_kg_m2", "must be > 0"};
        case ParamError::kRearTrackNotPositive:
            return {"tractor.chassis.rear_track_m", "must be > 0"};
        case ParamError::kFrontTrackNotPositive:
            return {"tractor.chassis.front_track_m", "must be > 0"};
        case ParamError::kRearAxleHeightNotPositive:
            return {"tractor.rear_tire", "the tire radius (rear axle height) must be > 0"};
        case ParamError::kHitchHeightNegative:
            return {"tractor.chassis.hitch_height_m", "must not be negative"};
        case ParamError::kHitchAheadOfRearAxle:
            return {"tractor.chassis.hitch_behind_rear_axle_m", "must not be negative"};
        case ParamError::kHitchRangeInvalid:
            return {"tractor.chassis.hitch_min_height_m",
                    "must be from 0 to tractor.chassis.hitch_height_m"};
        case ParamError::kFrontTireStiffnessNotPositive:
            return {"tractor.chassis.front_tires.stiffness_n_per_m", "must be > 0"};
        case ParamError::kFrontTireDampingNegative:
            return {"tractor.chassis.front_tires.damping_n_s_per_m", "must not be negative"};
        // The rear tires' spring comes from the tire's deflection and its
        // load (vehicle::with_tire_springs): a valid tire always gives one,
        // and a measured deflection that is not negative, so these name the
        // tire for completeness; only squashing it to its radius at rest can
        // come from data.
        case ParamError::kRearTireStiffnessNotPositive:
            return {"tractor.rear_tire", "gives no spring: its deflection_m must be > 0"};
        case ParamError::kRearTireDampingNegative:
            return {"tractor.rear_tire", "gives a negative damping"};
        case ParamError::kRearTireDeflectionOutOfRange:
            return {"tractor.rear_tire",
                    "squashed to its radius under the tractor at rest (or a negative "
                    "measured deflection): too soft for the weight"};
        case ParamError::kWheelieBarNotBehindRearAxle:
            return {"tractor.chassis.wheelie_bar.behind_rear_axle_m", "must be > 0"};
        case ParamError::kWheelieBarTipNotAboveGround:
            return {"tractor.chassis.wheelie_bar.tip_height_m", "must be > 0"};
        case ParamError::kWheelieBarTooHigh:
            return {"tractor.chassis.wheelie_bar",
                    "the tip must touch down before 30° nose-up: make the bar longer or lower"};
        case ParamError::kWheelieBarStiffnessNotPositive:
            return {"tractor.chassis.wheelie_bar.stiffness_n_per_m", "must be > 0"};
        case ParamError::kWheelieBarDampingNegative:
            return {"tractor.chassis.wheelie_bar.damping_n_s_per_m", "must not be negative"};
        case ParamError::kWheelieBarRollingResistanceOutOfRange:
            return {"tractor.chassis.wheelie_bar.rolling_resistance_coefficient",
                    "must be in [0, 1)"};
        case ParamError::kBallastOutOfRange:
            return {"tractor.chassis.ballast",
                    "need mass_kg in [0, the tractor's mass), rear before front, position and "
                    "fixed_position in [0, 1], and the centre of gravity between the axles at "
                    "either end"};
        case ParamError::kFrontWeightOutOfRange:
            return {"tractor.chassis.front_weight_kg",
                    "must be >= 0, less than the tractor's mass with the free weights, and "
                    "needs coolant_tank_ahead_of_rear_axle_m > 0"};
    }
    return {"tractor.chassis", "invalid"};
}

// Loads a component the tractor names, or remembers why it could not.
template <typename T>
std::optional<T> component(const Result<T>& result, std::optional<LoadError>& error) {
    if (!result) {
        if (!error) {
            error = result.error();
        }
        return std::nullopt;
    }
    return result.value();
}

// vehicle::validate's verdict on the brakes, named by field.
std::optional<LoadError> check_brakes(const vehicle::Brakes& brakes, std::string_view source) {
    const std::optional<vehicle::BrakesError> error = vehicle::validate(brakes);
    if (!error) {
        return std::nullopt;
    }
    switch (*error) {
        case vehicle::BrakesError::kPedalTorque:
            return detail::make_error(source, "tractor.brakes.max_torque_nm",
                                      "must be a finite number, not negative");
    }
    return std::nullopt;
}

// vehicle::validate's verdict on the differential, named by field.
std::optional<LoadError> check_differential(const vehicle::Differential& differential,
                                            std::string_view source) {
    const std::optional<vehicle::DifferentialError> error = vehicle::validate(differential);
    if (!error) {
        return std::nullopt;
    }
    switch (*error) {
        case vehicle::DifferentialError::kCoupling:
            return detail::make_error(source, "tractor.differential.coupling_nm_s_per_rad",
                                      "must be a finite number, not negative");
        case vehicle::DifferentialError::kCouplingLimit:
            return detail::make_error(source, "tractor.differential.coupling_limit_nm",
                                      "must be a finite number, not negative");
    }
    return std::nullopt;
}

Result<vehicle::Params> read_tractor(const toml::table& root, std::string_view source,
                                     std::string_view base, const ReadFile& read) {
    detail::Reader reader{root, source};
    const std::string engine_path = reader.text("tractor.engine");
    const std::string clutch_path = reader.text("tractor.clutch");
    const std::string driveline_path = reader.text("tractor.driveline");
    const std::string tire_path = reader.text("tractor.rear_tire");
    const std::int64_t rear_tire_count = reader.integer("tractor.rear_tire_count");
    const double pto_efficiency = reader.number("tractor.pto_efficiency");
    constexpr std::string_view kFrontTire = "tractor.front_tire";
    const tire::Size front_tire = detail::read_tire_size(reader, kFrontTire);
    // The front tires' side grip sits with the steering, in the steering
    // table's `cornering` sub-table.
    constexpr std::string_view kSteering = "tractor.steering";
    const vehicle::Steering steering{
        .max_angle_rad = units::deg_to_rad(reader.number("tractor.steering.max_angle_deg")),
        .front_tires = detail::read_cornering(reader, "tractor.steering.cornering"),
    };
    const vehicle::Brakes brakes{.max_torque_nm = reader.number("tractor.brakes.max_torque_nm")};
    // Optional: an open differential without it.
    const vehicle::Differential differential{
        .coupling_nm_s_per_rad =
            reader.optional_number("tractor.differential.coupling_nm_s_per_rad").value_or(0.0),
        // Optional: a coupling without a limit without it.
        .coupling_limit_nm =
            reader.optional_number("tractor.differential.coupling_limit_nm").value_or(0.0)};
    chassis::Params chassis{
        .mass_kg = reader.number("tractor.chassis.mass_kg"),
        .wheelbase_m = reader.number("tractor.chassis.wheelbase_m"),
        .cg_ahead_of_rear_axle_m = reader.number("tractor.chassis.cg_ahead_of_rear_axle_m"),
        .cg_height_m = reader.number("tractor.chassis.cg_height_m"),
        .pitch_inertia_kg_m2 = reader.number("tractor.chassis.pitch_inertia_kg_m2"),
        .yaw_inertia_kg_m2 = reader.number("tractor.chassis.yaw_inertia_kg_m2"),
        .rear_axle_height_m = 0.0,  // the rear tire's radius, below
        .rear_track_m = reader.number("tractor.chassis.rear_track_m"),
        .front_track_m = reader.number("tractor.chassis.front_track_m"),
        .hitch_height_m = reader.number("tractor.chassis.hitch_height_m"),
        .hitch_behind_rear_axle_m = reader.number("tractor.chassis.hitch_behind_rear_axle_m"),
        .hitch_min_height_m =
            reader.optional_number("tractor.chassis.hitch_min_height_m").value_or(0.0),
        .front_tires =
            {
                .stiffness_n_per_m = reader.number("tractor.chassis.front_tires.stiffness_n_per_m"),
                .damping_n_s_per_m = reader.number("tractor.chassis.front_tires.damping_n_s_per_m"),
            },
        .rear_tires = {},  // from the rear tire (vehicle::with_tire_springs)
        .rear_tires_measured_deflection_m = 0.0,
        .wheelie_bar =
            {
                .behind_rear_axle_m =
                    reader.number("tractor.chassis.wheelie_bar.behind_rear_axle_m"),
                .tip_height_m = reader.number("tractor.chassis.wheelie_bar.tip_height_m"),
                .contact =
                    {
                        .stiffness_n_per_m =
                            reader.number("tractor.chassis.wheelie_bar.stiffness_n_per_m"),
                        .damping_n_s_per_m =
                            reader.number("tractor.chassis.wheelie_bar.damping_n_s_per_m"),
                    },
                .rolling_resistance_coefficient =
                    reader.number("tractor.chassis.wheelie_bar.rolling_resistance_coefficient"),
            },
        .ballast = read_ballast(reader),
        .protection = chassis::Protection::kCab,
        .coolant_tank_ahead_of_rear_axle_m =
            reader.optional_number("tractor.chassis.coolant_tank_ahead_of_rear_axle_m")
                .value_or(0.0),
        .front_weight_kg = reader.optional_number("tractor.chassis.front_weight_kg").value_or(0.0),
    };
    // A farm cab unless the tractor says otherwise.
    if (reader.has("tractor.chassis.protection")) {
        const std::string protection = reader.text("tractor.chassis.protection");
        if (protection == "roll_bar") {
            chassis.protection = chassis::Protection::kRollBar;
        } else if (protection != "cab") {
            reader.fail("tractor.chassis.protection", R"(must be "cab" or "roll_bar")");
        }
    }
    if (const std::optional<LoadError>& error = reader.error()) {
        return *error;
    }
    if (rear_tire_count < 2 || rear_tire_count > vehicle::kMaxRearTires ||
        rear_tire_count % 2 != 0) {
        return detail::make_error(source, "tractor.rear_tire_count",
                                  "must be 2, 4, 6 or 8: half on each side");
    }
    if (const auto tire_error = tire::validate(front_tire)) {
        const detail::TireFieldError field_error = detail::describe(*tire_error);
        return detail::make_error(source, detail::field_path(kFrontTire, field_error.field),
                                  field_error.reason);
    }
    if (const auto tire_error = tire::validate(steering.front_tires)) {
        const detail::TireFieldError field_error = detail::describe(*tire_error);
        return detail::make_error(source, detail::field_path(kSteering, field_error.field),
                                  field_error.reason);
    }
    // Written to reject NaN too.
    const bool angle_ok =
        steering.max_angle_rad > 0.0 && steering.max_angle_rad <= math::kSinCosMaxAngle_rad;
    if (!angle_ok) {
        return detail::make_error(source, "tractor.steering.max_angle_deg", "must be in (0, 45]");
    }

    if (auto brakes_error = check_brakes(brakes, source)) {
        return *std::move(brakes_error);
    }
    if (auto differential_error = check_differential(differential, source)) {
        return *std::move(differential_error);
    }

    std::optional<LoadError> error;
    const auto engine = component(load_engine(resolve(base, engine_path), read), error);
    const auto clutch = component(load_clutch(resolve(base, clutch_path), read), error);
    const auto driveline = component(load_driveline(resolve(base, driveline_path), read), error);
    const auto rear_tire = component(load_tire(resolve(base, tire_path), read), error);
    if (error) {
        return *error;
    }
    if (!engine || !clutch || !driveline || !rear_tire) {
        return detail::make_error(source, "tractor", "invalid component");
    }
    // The rear axle rides on the rear tires, at their radius unloaded; a
    // valid tire makes this positive.
    chassis.rear_axle_height_m = rear_tire->size.radius_m;
    const vehicle::Params params{
        .engine = *engine,
        .clutch = *clutch,
        .driveline = *driveline,
        .rear_tire = *rear_tire,
        .rear_tire_count = static_cast<int>(rear_tire_count),
        .front_tire = front_tire,
        .steering = steering,
        .brakes = brakes,
        .differential = differential,
        .chassis = chassis,
        .pto_efficiency = pto_efficiency,
    };
    // The chassis as it rides on the rear tires.
    if (const auto chassis_error = chassis::validate(vehicle::with_tire_springs(params).chassis)) {
        const FieldError field_error = describe(*chassis_error);
        return detail::make_error(source, field_error.field, field_error.reason);
    }
    // The components and chassis passed their own checks above; what is left
    // is how the tractor puts them together.
    if (const auto tractor_error = vehicle::validate(params)) {
        if (*tractor_error == vehicle::ParamError::kPtoEfficiencyOutOfRange) {
            return detail::make_error(source, "tractor.pto_efficiency", "must be in (0, 1]");
        }
        if (*tractor_error == vehicle::ParamError::kRearTiresSquashedFlat) {
            const long percent = std::lround(100.0 * tire::kMaxDeflectionShare);
            return detail::make_error(source, "tractor.rear_tire",
                                      "squashed past " + std::to_string(percent) +
                                          " % of its section height under the tractor at rest: "
                                          "too soft a pressure for the weight");
        }
        return detail::make_error(source, "tractor", "inconsistent components");
    }
    return params;
}

}  // namespace

Result<vehicle::Params> parse_tractor(std::string_view toml_text, std::string_view source_name,
                                      std::string_view base_directory, const ReadFile& read) {
    return detail::parse_then(toml_text, source_name, read_tractor, base_directory, read);
}

Result<vehicle::Params> parse_tractor(std::string_view toml_text, std::string_view source_name,
                                      const std::filesystem::path& base_directory) {
    return parse_tractor(toml_text, source_name, base_directory.generic_string(), read_from_disk);
}

Result<vehicle::Params> load_tractor(std::string_view path, const ReadFile& read) {
    const std::string name{path};
    const std::optional<std::string> text = read(name);
    if (!text) {
        return LoadError{name + ": cannot open file"};
    }
    return parse_tractor(*text, name, directory_of(name), read);
}

Result<vehicle::Params> load_tractor(const std::filesystem::path& path) {
    return load_tractor(path.generic_string(), read_from_disk);
}

}  // namespace tp::data
