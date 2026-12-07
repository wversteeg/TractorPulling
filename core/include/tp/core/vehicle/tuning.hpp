#pragma once

#include "tp/core/vehicle/vehicle.hpp"

#include <array>

namespace tp::vehicle {

/// What the puller sets on the tractor before a pull: where the ballast
/// sits (chassis::Ballast, 0 rearmost to 1 foremost), the rear tires'
/// inflation pressure (tire::Pressure) [bar] and the hitch's height on an
/// adjustable pulling hitch (chassis::Params::hitch_min_height_m) [m]; 0
/// leaves the hitch in its top hole. Parameters only: the simulation runs
/// the tuned tractor as any other.
///
/// A higher hitch puts more of the sled's pull on the rear tires (more
/// grip) but lifts the front sooner.
///
/// The engine's settings (engine::SettingRanges), each held to its range
/// and ignored by an engine without it: the fuel curve, from -1 (torque to
/// the low end) to 1 (the top end; engine::with_fuel_curve); the
/// wastegate's cap on the boost [Pa] above the atmosphere
/// (engine::Params::boost_cap_pa), 0 the turbo's own; and the water pump's
/// flow at full boost [kg/s] (engine::ChargeAir::water_kg_s), 0 the
/// engine's own.
struct Tuning {
    double ballast_position = 0.0;
    double rear_tire_pressure_bar = 0.0;
    double hitch_height_m = 0.0;
    double fuel_curve = 0.0;
    double boost_cap_pa = 0.0;
    double water_kg_s = 0.0;
};

/// The engine settings' steps, as a puller turns them (and a rival team
/// tries them, field::engine_for_the_day()): the fuel curve's tilt; the
/// share of the wastegate's range taken off the turbo's full boost; the
/// share of the water pump's most flow.
inline constexpr std::array<double, 3> kFuelCurveSteps = {-1.0, 0.0, 1.0};
inline constexpr std::array<double, 3> kWastegateSteps = {0.0, 0.5, 1.0};
inline constexpr std::array<double, 4> kWaterSteps = {0.25, 0.5, 0.75, 1.0};

/// The boost cap (Tuning::boost_cap_pa) the wastegate's step `share` of
/// kWastegateSteps sets on `params`' engine: 0 (the turbo's own) at 0 or
/// without a wastegate.
[[nodiscard]] double boost_cap_step_pa(const Params& params, double share) noexcept;

/// The water flow (Tuning::water_kg_s) the pump's step `share` of
/// kWaterSteps sets on `params`' engine: 0 (its own) without the pump.
[[nodiscard]] double water_step_kg_s(const Params& params, double share) noexcept;

/// The tractor as built: its ballast where it sits, its rear tires at their
/// reference pressure, its hitch in the top hole.
[[nodiscard]] Tuning as_built(const Params& params) noexcept;

/// What Tuning::hitch_height_m keeps for a hitch the puller sets at
/// `wanted_m`: 0 (the top hole) at or above `params`' top hole, so that a
/// higher drawbar bought later raises it; below, the height itself.
[[nodiscard]] double hitch_setting(const Params& params, double wanted_m) noexcept;

/// The tractor with `tuning` applied, each setting held to its range. A
/// tractor without ballast, a set tire pressure, an adjustable hitch or an
/// engine setting keeps that part as it is;
/// as_built() gives `params` unchanged, bit for bit.
[[nodiscard]] Params tuned(const Params& params, const Tuning& tuning) noexcept;

}  // namespace tp::vehicle
