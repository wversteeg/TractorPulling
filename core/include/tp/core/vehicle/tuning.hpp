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
/// wastegate, the share of its range (engine::SettingRanges::
/// wastegate_range) it takes off the turbo's full boost, 0 the turbo's own;
/// and the water pump, from the engine's own flow (0) to the pump's most
/// (1; engine::SettingRanges::water_max_kg_s), water_flow_kg_s(); and the
/// custom map, from soft (0, as it comes) to the sharpest (1;
/// engine::with_map); and on methanol the mixture, from the engine's own
/// (0, rich) to its leanest (1; engine::SettingRanges::
/// leanest_fuel_per_air). Shares, so a setting goes with the turbo and the
/// pump: a bigger one bought later keeps it.
struct Tuning {
    double ballast_position = 0.0;
    double rear_tire_pressure_bar = 0.0;
    double hitch_height_m = 0.0;
    double fuel_curve = 0.0;
    double wastegate = 0.0;
    double water = 0.0;
    double map = 0.0;
    double mixture = 0.0;
};

/// The engine settings' steps, as a puller turns them (and a rival team
/// tries them, field::engine_for_the_day()): the fuel curve's tilt; the
/// share of the wastegate's range taken off the turbo's full boost; the
/// water from the engine's own flow to the pump's most, the own flow one;
/// the mixture from the engine's own, rich, to its leanest.
inline constexpr std::array<double, 3> kFuelCurveSteps = {-1.0, 0.0, 1.0};
inline constexpr std::array<double, 3> kWastegateSteps = {0.0, 0.5, 1.0};
inline constexpr std::array<double, 4> kWaterSteps = {0.0, 1.0 / 3.0, 2.0 / 3.0, 1.0};
inline constexpr std::array<double, 4> kMixtureSteps = {0.0, 1.0 / 3.0, 2.0 / 3.0, 1.0};

/// The water flow the pump's setting `share` (Tuning::water, held to 0 to
/// 1) sets on `engine` [kg/s]: from its own flow at 0 to the pump's most
/// at 1, so it only rises; its own without the pump or a charge air model.
[[nodiscard]] double water_flow_kg_s(const engine::Params& engine, double share) noexcept;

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
