#pragma once

#include "tp/core/coupling/shaft_prediction.hpp"
#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/math/curve.hpp"
#include "tp/core/units/conversions.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace tp::engine {

/// Methanol as the fuel, sprayed into the air on its way to the cylinders:
/// it evaporates there and takes its heat of evaporation off the hot
/// compressed air, as injected water does, but there is far more of it, and
/// its flow follows the air at any speed and boost. So such an engine needs
/// neither water nor an intercooler. The mixture is a trade: rich cools the
/// air most (denser air, less wear), but off the mixture that burns best,
/// to either side, the burn makes less; lean of it the air is hotter and
/// thinner too.
struct Methanol {
    /// The mixture as set, fuel per kg of air [kg/kg], and the one the
    /// full-load curve was taken at, as the engine comes.
    double fuel_per_air = 0.0;
    double curve_fuel_per_air = 0.0;
    /// The mixture that burns best at the same charge air [kg/kg], and the
    /// torque lost off it: this share times the square of how far off it
    /// is, as a share of it.
    double best_fuel_per_air = 0.0;
    double burn_loss = 0.0;
    /// The share of the fuel that evaporates before the valves close, in
    /// [0, 1]: only that cools the charge air.
    double evaporating_share = 0.0;
};

/// Diesel engine as a single rotating mass:
///
///   I dω/dt = T_combustion(ω, fuel, boost) - T_friction(ω) - T_load
///
/// Throttle drives an all-speed governor, as on a farm tractor's hand
/// throttle: it sets a target speed between idle and high idle, and fuel falls
/// linearly from full to zero across the droop band (high idle - rated speed)
/// below that target. The governor is also the RPM limit: fuel is zero above
/// the target, which never exceeds high idle.
///
/// The turbo is a first-order lag. Without boost the engine makes
/// `na_torque_fraction` of full-load torque; boost raises that towards 1.
/// Turbos in stages (TurboStage) are each such a lag, driven by the exhaust
/// and by the boost of the stage before; their pressure ratios multiply.
///
/// The charge air (optional, ChargeAir): the compressor heats the air it
/// boosts; water injected before it evaporates in the hot, compressed air
/// and cools it by its heat of evaporation (taken off after the
/// compression: before it, the compression would multiply it), and the
/// intercooler takes out a share of the heat, less as its core soaks up
/// heat over a pull. Hotter air is thinner (ideal gas), so the engine's
/// torque scales with T_nominal / T_charge, where T_nominal is the charge
/// air's temperature at the same boost with the core at the ambient
/// temperature and the most water that still evaporates: the full-load
/// curve's own conditions. Water beyond that does not evaporate: it takes
/// the place of air and slows the burn.
struct ChargeAir {
    /// The air at the intake, and the atmosphere's pressure [K, Pa].
    double ambient_k = 0.0;
    double atmosphere_pa = 0.0;
    /// The compressor's isentropic efficiency, in (0, 1].
    double compressor_efficiency = 0.0;
    /// The share of the compressor's heat the intercooler takes out of the
    /// air: (T_out - T_charge) / (T_out - T_core), in [0, 1].
    double cooler_effectiveness = 0.0;
    /// How far the core warms towards the compressor's outlet temperature
    /// over a long pull, in [0, 1], and how quickly [s].
    double core_soak_share = 0.0;
    double core_time_constant_s = 0.0;
    /// The water pump's flow at full boost [kg/s]: its valve opens with the
    /// boost, so it injects water_kg_s times the boost's share
    /// (State::boost). A fixed flow against the air the engine breathes:
    /// right at one speed, too little above it (the air hotter), too much
    /// lugging below it (the rest drowns the burn).
    double water_kg_s = 0.0;
    /// The air the engine breathes: its swept volume [m³] and volumetric
    /// efficiency, in (0, 1], at the boost's pressure and the ambient
    /// temperature (water_per_air()).
    double displacement_m3 = 0.0;
    double volumetric_efficiency = 0.0;
    /// The most the evaporating water cools the compressed air [K]: the
    /// water that would cool it further stays liquid (the air is saturated);
    /// never more than the compressor heated it.
    double water_cooling_max_k = 0.0;
    /// A water-cooled intercooler (garage::Part::kCoolant): the water in its
    /// tank at a pull's start [K], ice water colder than the air, which the
    /// core starts at; 0: an air-to-air intercooler, its core at the
    /// ambient temperature.
    double coolant_start_k = 0.0;
    /// The tank's water [kg] and the core's own heat capacity [J/K]: with
    /// the tank the core warms (1 + m c_water / C_core) times slower.
    double tank_water_kg = 0.0;
    double core_heat_capacity_j_per_k = 0.0;
    /// The water-cooled intercooler's share of the heat, in [0, 1]: an
    /// air-to-water core takes out more than an air-to-air one
    /// (cooler_effectiveness, which the full-load curve's own charge air
    /// keeps).
    double water_cooled_effectiveness = 0.0;
    /// The torque lost per kg of water beyond that, per kg of air
    /// [1/(kg/kg)]: the water per kg of air past water_cooling_max_k ×
    /// kAirHeatCapacity_j_per_kg_k / kWaterEvaporation_j_per_kg, what the
    /// air takes.
    double drowned_torque_per_water = 0.0;
    /// The fuel map's charge-air limit: a map tuned for this much power
    /// holds it only while the charge air stays below map_limit_k; above,
    /// the exhaust would run too hot, and the map takes back
    /// map_derate_per_k of the torque per kelvin over. A colder intake (an
    /// ice-water intercooler) lets a stronger map run. 0: no limit [K, 1/K].
    double map_limit_k = 0.0;
    double map_derate_per_k = 0.0;
    /// Methanol, which cools the air in the water's place (water_kg_s must
    /// be 0); none: diesel.
    std::optional<Methanol> methanol = std::nullopt;
};

/// Water's heat of evaporation, and air's heat capacity at constant
/// pressure [J/kg, J/(kg·K)].
inline constexpr double kWaterEvaporation_j_per_kg = 2.26e6;
/// Methanol's heat of evaporation [J/kg].
inline constexpr double kMethanolEvaporation_j_per_kg = 1.10e6;
inline constexpr double kAirHeatCapacity_j_per_kg_k = 1005.0;
/// Liquid water's heat capacity [J/(kg·K)].
inline constexpr double kWaterHeatCapacity_j_per_kg_k = 4186.0;
/// Dry air's specific gas constant [J/(kg·K)].
inline constexpr double kAirGasConstant_j_per_kg_k = 287.05;

/// How far the engine's settings go (vehicle::Tuning, which a puller turns
/// before a pull; the garage sets the ranges, garage::Part). 0: the engine
/// has no such setting, it runs as it comes.
struct SettingRanges {
    /// The fuel curve (with_fuel_curve): the most a full tilt moves the
    /// torque at the ends of the band the engine works in, as a share of it.
    double fuel_curve_tilt = 0.0;
    /// An adjustable wastegate: how far below the turbo's full boost it
    /// caps the boost (Params::boost_cap_pa), as a share of it, below 1:
    /// a share, so it goes with whichever turbo is fitted.
    double wastegate_range = 0.0;
    /// An adjustable water pump: its most flow [kg/s]
    /// (ChargeAir::water_kg_s), at least the engine's own; only with a
    /// charge air model.
    double water_max_kg_s = 0.0;
    /// A custom map (the garage's custom map tuning): the most its sharpest
    /// setting (vehicle::Tuning::map) raises the full-load torque, as a
    /// share of it, below 1 (with_map). More fuel and timing than the
    /// engine is built for: it wears faster and may break (Durability::
    /// map_wear_gain, map_break_per_wear).
    double map_torque_gain = 0.0;
    /// An adjustable mixture, on methanol only: the leanest it goes, fuel
    /// per kg of air [kg/kg], from the engine's own (Methanol::
    /// fuel_per_air) down.
    double leanest_fuel_per_air = 0.0;
};

/// How an engine wears with what a pull asks of it, and how likely a worn
/// engine is to break (engine/wear.hpp). Wear runs from 0 (fresh) to 1
/// (worn out). Each stress wears it only beyond its limit, so a mild
/// setting costs little and an aggressive one a lot.
struct Durability {
    /// Every second at full fuel wears it this much, whatever the setting.
    double wear_per_full_load_s = 0.0;
    /// Revs above this wear it (the speed the engine is built for, not the
    /// governor's setting: a governor set higher wears it more) [rad/s],
    /// above 0...
    double rev_limit_rad_s = 0.0;
    /// ... this much per second and per share of the limit above it.
    double wear_per_rev_share_s = 0.0;
    /// Boost above this wears it (cylinder pressure) [Pa], above 0...
    double boost_limit_pa = 0.0;
    /// ... this much per second and per bar above.
    double wear_per_bar_s = 0.0;
    /// Charge air hotter than this wears it (pistons, exhaust heat) [K],
    /// above 0; only an engine with a charge air model has one, so without
    /// it wear_per_k_s must be 0...
    double heat_limit_k = 0.0;
    /// ... this much per second and per kelvin above.
    double wear_per_k_s = 0.0;
    /// A pull breaks it with this chance per unit of the pull's wear, times
    /// the engine's wear after the pull cubed: a fresh or well-kept engine
    /// hardly ever breaks, a worn one driven hard often.
    double break_per_wear = 0.0;
    /// A sharper map (Params::map) wears it faster: a pull's wear times
    /// 1 + this × the map ...
    double map_wear_gain = 0.0;
    /// ... and may break it on its own, beside the wear: with this chance
    /// per unit of the pull's wear, times the map (so a heavy pull, which
    /// wears it more, breaks it more often than a light one).
    double map_break_per_wear = 0.0;
    /// Only for the risk shown before a pull (estimated_break_chance),
    /// never in the simulation: a typical pull's wear on the soft map
    /// apart from its boost (full load, revs, heat); 0: none shown ...
    double typical_pull_wear = 0.0;
    /// ... and its time at full boost [s], which wears it by the boost
    /// over boost_limit_pa as wear_per_bar_s does, so the risk shown
    /// follows the turbo fitted and the wastegate as set.
    double typical_boost_s = 0.0;
};

/// The most pressure stages of turbos an engine may have in series.
inline constexpr std::size_t kMaxTurboStages = 3;

/// A turbo stage after the first, breathing the air the stage before it
/// has compressed: the pressures multiply, and it gets going only on that
/// stage's boost, so the boost comes in one stage after the other.
struct TurboStage {
    /// Its outlet over its inlet pressure at full boost, above 1.
    double pressure_ratio = 0.0;
    /// The exhaust starts to drive it at this speed, and drives it fully
    /// from this one (with the stage before it at its full boost) [rad/s].
    double boost_onset_omega_rad_s = 0.0;
    double full_boost_omega_rad_s = 0.0;
    /// Its spool time constant [s].
    double time_constant_s = 0.0;
};

struct Params {
    /// Full-load torque at full boost [N·m] against engine speed [rad/s].
    math::Curve full_load_torque_nm;
    /// Crankshaft, flywheel and everything rotating with them [kg·m²].
    double inertia_kg_m2 = 0.0;
    /// Governed speed at zero throttle [rad/s].
    double idle_omega_rad_s = 0.0;
    /// Speed at which the engine delivers full fuel at full throttle [rad/s].
    double rated_omega_rad_s = 0.0;
    /// Governed no-load speed at full throttle [rad/s]: the governor's
    /// cut-off, no fuel from here up.
    double high_idle_omega_rad_s = 0.0;
    /// The highest the governor's cut-off can be set [rad/s]
    /// (with_rated_speed): the class's unloaded engine speed, which a
    /// puller sets it to. 0: no such stop, the cut-off moves with the rated
    /// speed.
    double max_high_idle_omega_rad_s = 0.0;
    /// Below this speed the engine stalls [rad/s].
    double stall_omega_rad_s = 0.0;
    /// Constant part of friction and pumping losses [N·m].
    double friction_torque_nm = 0.0;
    /// Speed-proportional part of the losses [N·m per rad/s].
    double viscous_friction_nm_s_rad = 0.0;
    /// Fraction of full-load torque available without boost, in (0, 1].
    double na_torque_fraction = 0.0;
    /// Turbo spool time constant [s].
    double turbo_time_constant_s = 0.0;
    /// Exhaust energy starts to build boost at this speed [rad/s].
    double boost_onset_omega_rad_s = 0.0;
    /// Full boost is available from this speed [rad/s].
    double full_boost_omega_rad_s = 0.0;
    /// The boost pressure at full boost, above the atmosphere [Pa], for a
    /// gauge: the model works from the boost's share (State::boost), so
    /// this only scales what a boost gauge shows. 0 when not known.
    double full_boost_pressure_pa = 0.0;
    /// A bigger turbo (with_boost_pressure): the full-boost torque gained
    /// per bar more boost than full_boost_pressure_pa, as a share of the
    /// engine's own (more air, the fuel matched to it, short of the head's
    /// and pistons' limits) [1/bar]. 0: the engine takes no other turbo.
    double turbo_torque_gain_per_bar = 0.0;
    /// How much later a bigger turbo spools per bar more boost: the boost's
    /// onset and full boost move up by this [rad/s per bar] ...
    double turbo_spool_omega_per_bar_rad_s = 0.0;
    /// ... and its time constant grows by this [s per bar]: a bigger
    /// turbine is heavier and needs more exhaust to get going.
    double turbo_lag_s_per_bar = 0.0;
    /// The turbo stages after the first, which is the turbo above. With any,
    /// full_boost_pressure_pa is the boost of all stages together (so the
    /// first stage's ratio is what the later ones leave of it), and a
    /// bigger turbo is a bigger first stage. None: one turbo.
    std::array<TurboStage, kMaxTurboStages - 1> later_stages{};
    std::size_t later_stage_count = 0;
    /// The wastegate's cap on the boost, above the atmosphere [Pa]: the
    /// boost rises with the revs as the turbo's own and stops at it, so a
    /// lower cap flattens the top, not the onset or the lag; 0, or at or
    /// above full_boost_pressure_pa: the turbo's own full boost.
    double boost_cap_pa = 0.0;
    /// How far the puller's settings go (vehicle::Tuning).
    SettingRanges settings = {};
    /// The custom map as set (with_map), from 0 (soft: as it comes) to 1
    /// (the sharpest); the full-load torque already carries it. For the
    /// wear (Durability::map_wear_gain).
    double map = 0.0;
    /// For the engine's sound only: a four-stroke fires cylinders / 2 times
    /// a turn. 0 when not known.
    int cylinders = 0;
    /// The charge air's temperature (ChargeAir); none: the full-load curve
    /// as it is, whatever the boost and however long the pull.
    std::optional<ChargeAir> charge_air = std::nullopt;
    /// How the engine wears and breaks (engine/wear.hpp); none: it never
    /// wears.
    std::optional<Durability> durability = std::nullopt;
};

/// The most cylinders an engine may have.
inline constexpr int kMaxCylinders = 16;

enum class ParamError : std::uint8_t {
    kNotFinite,
    kInertiaNotPositive,
    kStallNotPositive,
    kStallNotBelowIdle,
    kIdleNotBelowRated,
    kRatedNotBelowHighIdle,
    /// The droop (high idle - rated speed) shorter than kMinDroop_rad_s.
    kDroopTooShort,
    /// A stop for the cut-off below the high idle.
    kMaxHighIdleBelowHighIdle,
    kFrictionNegative,
    kNaTorqueFractionOutOfRange,
    kTurboTimeConstantNotPositive,
    kBoostRangeInvalid,
    kBoostPressureNegative,
    kTurboUpgradeNegative,
    /// Too many turbo stages, one with a value out of its range, stages
    /// without a boost pressure, or no pressure left for the first.
    kTurboStagesInvalid,
    kCylindersOutOfRange,
    kTorqueCurveNegative,
    kTorqueCurveDoesNotCoverRange,
    /// A charge air model without the boost pressure it needs, or with a
    /// value out of its range.
    kChargeAirInvalid,
    /// A durability with a value negative or not finite, or a rev limit
    /// below the rated speed.
    kDurabilityInvalid,
    /// A setting's range or the wastegate's cap negative or not finite, a
    /// fuel curve tilt of 1 or more, a leanest mixture richer than the
    /// engine's own or without methanol, a wastegate range not below the
    /// turbo's full boost, water to set without a charge air model, or a
    /// map's torque gain of 1 or more or a map out of 0 to 1.
    kSettingsInvalid,
};

/// The shortest droop a governor may have [rad/s] (25 rpm). The governor's
/// fuel is explicit in the engine speed, so its gain is the full-load
/// torque over the droop: much shorter and it would overshoot from step
/// to step at 1 kHz and chatter (on a 1 kg·m² engine with 300 N·m from
/// about 1.5 rpm). A pulling governor's 50 rpm is well clear of it.
inline constexpr double kMinDroop_rad_s = units::rpm_to_rad_s(25.0);

/// Returns the first physically meaningless value in `params`, if any.
/// `step` assumes valid parameters.
[[nodiscard]] std::optional<ParamError> validate(const Params& params) noexcept;

/// The engine with its full-load torque scaled by `scale` (as a pump set
/// richer or leaner would); nothing if the scaled curve is not a valid
/// curve. A scale of 1 gives `params` unchanged.
[[nodiscard]] std::optional<Params> with_torque_scale(const Params& params, double scale) noexcept;

/// The engine with its governor set to `rated_omega_rad_s`: full fuel at
/// full throttle up to that speed, and the cut-off (the high idle) moved
/// with it, the droop kept (as a governor spring set higher would), up to
/// the cut-off's stop (max_high_idle_omega_rad_s). Past that the cut-off
/// stays at its stop and the droop shortens: a pulling governor, full fuel
/// to just below the class's limit, so that under load the engine runs up
/// against it (the "regelaar" the commentator hears it hit). The torque
/// curve stays. Nothing if the result is not a valid engine (the rated
/// speed not above idle, or not at least kMinDroop_rad_s below the stop).
///
/// The droop kept is `params`' own: apply it to the engine as it comes
/// (the reference), not to one already governed, whose droop may have
/// been shortened at the stop (turned up to the stop and back down, the
/// cut-off would not come back to where it was).
[[nodiscard]] std::optional<Params> with_rated_speed(const Params& params,
                                                     double rated_omega_rad_s) noexcept;

/// The engine with a turbo that boosts `pressure_pa` above the atmosphere
/// at full boost, in place of its own (full_boost_pressure_pa): the
/// full-load curve scaled by 1 + turbo_torque_gain_per_bar per bar more,
/// the torque without boost kept (the same engine breathing on its own),
/// the boost coming later and slower by the turbo_spool and turbo_lag
/// rates. Nothing if the engine has no boost pressure of its own, takes no
/// other turbo (all three rates 0) or the result is not a valid engine.
/// Its own pressure gives `params` unchanged; applied to an engine with
/// another turbo, it measures from that one (the spool and lag add up, the
/// torque gain compounds).
[[nodiscard]] std::optional<Params> with_boost_pressure(const Params& params,
                                                        double pressure_pa) noexcept;

/// The engine with the first `stages` of its turbo stages fitted, the
/// others taken off: their pressure gone from the full boost, and the
/// full-load curve scaled down by turbo_torque_gain_per_bar per bar less,
/// the torque without boost kept. All of them gives `params` unchanged.
/// Nothing if the engine does not have that many stages, takes no other
/// turbo (turbo_torque_gain_per_bar 0) or the result is not a valid engine.
/// Fit a bigger turbo (with_boost_pressure, all stages' pressure together)
/// before taking stages off: it is a bigger first stage, which stays.
[[nodiscard]] std::optional<Params> with_turbo_stages(const Params& params,
                                                      std::size_t stages) noexcept;

/// The speed of the full-load curve's highest point, the first if several
/// [rad/s]: the low end of the band a pulling engine works in. Below it the
/// torque falls as the engine slows, so a loaded engine falls on to a stall.
[[nodiscard]] double torque_peak_omega_rad_s(const Params& params) noexcept;

/// The engine with its fuel curve tilted by `tilt`, from -1 (all of
/// settings.fuel_curve_tilt to the low end) to 1 (to the top end), held to
/// that range: each point of the full-load curve scaled by 1 + tilt ×
/// fuel_curve_tilt × x, x running from -1 at the curve's torque peak to 1
/// at the rated speed (held there beyond either): the band a pulling
/// engine works in under load. Then the whole curve is scaled so that its
/// mean over that band stays as it was: torque moved between the ends,
/// none added. Nothing if the result is not a valid engine. 0, or an
/// engine without the setting, gives `params` unchanged.
[[nodiscard]] std::optional<Params> with_fuel_curve(const Params& params, double tilt) noexcept;

/// The engine on its custom map set to `map`, from 0 (soft) to 1 (the
/// sharpest), held to that range: the full-load torque scaled by 1 + map ×
/// settings.map_torque_gain and Params::map set. Nothing if the result is
/// not a valid engine. 0, or an engine without the setting, gives `params`
/// unchanged.
[[nodiscard]] std::optional<Params> with_map(const Params& params, double map) noexcept;

/// The boost's share (State::boost) the wastegate lets the turbo reach: 1
/// without a cap.
[[nodiscard]] double boost_cap_share(const Params& params) noexcept;
/// The boost the engine reaches at full boost, as the wastegate caps it
/// (full_boost_pressure_pa × boost_cap_share) [Pa above the atmosphere].
[[nodiscard]] double capped_full_boost_pa(const Params& params) noexcept;

struct State {
    double omega_rad_s = 0.0;
    /// Turbo boost, from 0 (none) to 1 (full).
    double boost = 0.0;
    bool running = false;
    /// The intercooler's core (ChargeAir) [K]; 0 for an engine without a
    /// charge air model.
    double cooler_core_k = 0.0;
    /// Each turbo stage's own boost, 0 to 1, for an engine with several
    /// (`boost` is then all of them together); 0 for one turbo.
    std::array<double, kMaxTurboStages> stage_boost{};
};

/// The pressure behind each turbo stage above the atmosphere [Pa], in
/// `state`: the last one fitted gives the whole boost. All 0 for an engine
/// with one turbo.
[[nodiscard]] std::array<double, kMaxTurboStages> stage_pressures_pa(const Params& params,
                                                                     const State& state) noexcept;

struct Input {
    /// Hand throttle position, clamped to [0, 1].
    double throttle = 0.0;
    /// Torque the driveline draws from the crankshaft [N·m]. Negative when
    /// the driveline drives the engine.
    double load_torque_nm = 0.0;
};

struct Output {
    /// Fuel command from the governor, 0 to 1.
    double fuel = 0.0;
    /// Torque from combustion [N·m].
    double combustion_torque_nm = 0.0;
    /// Friction and pumping losses at the start of the step [N·m].
    double friction_torque_nm = 0.0;
    /// The charge air's temperature behind the intercooler [K]; 0 without
    /// a charge air model.
    double charge_air_k = 0.0;
    /// The share of torque the water beyond what evaporates leaves, or a
    /// methanol mixture off its best (ChargeAirAt::drowned_share): 1 for a
    /// dry burn, and without a charge air model.
    double drowned_share = 1.0;
};

/// What the engine gave at its flywheel in a step at `omega_rad_s`: its
/// combustion less its friction, negative as it holds back [W].
[[nodiscard]] constexpr double output_power_w(const Output& output, double omega_rad_s) noexcept {
    return (output.combustion_torque_nm - output.friction_torque_nm) * omega_rad_s;
}

/// Feeds every field of `state` into `hash`, for replay and determinism tests.
/// The intercooler's core only for an engine with a charge air model, and
/// the turbo stages' boost only where there is any, so every other engine's
/// hash stays as it was.
constexpr void hash_append(hash::Fnv1a& hash, const State& state) noexcept {
    hash.add(state.omega_rad_s);
    hash.add(state.boost);
    hash.add(state.running);
    if (state.cooler_core_k != 0.0) {
        hash.add(state.cooler_core_k);
    }
    // Any of them: after a lift the first may be at rest before the others.
    if (std::ranges::any_of(state.stage_boost, [](double boost) { return boost != 0.0; })) {
        for (const double boost : state.stage_boost) {
            hash.add(boost);
        }
    }
}

/// First half of a step: everything that does not depend on the load torque.
/// Splitting the step lets a coupling such as the clutch compute the load
/// from the engine's predicted speed before the engine integrates.
struct Prediction {
    Output output;
    /// Turbo boost at the end of the step.
    double boost_next = 0.0;
    /// Each turbo stage's at the end of the step (State::stage_boost).
    std::array<double, kMaxTurboStages> stage_boost_next{};
    /// The intercooler's core at the end of the step [K].
    double cooler_core_next_k = 0.0;
    // Terms of the semi-implicit speed update, kept so advance() reproduces
    // the step bit for bit.
    double omega_rad_s = 0.0;
    double drive_torque_nm = 0.0;
    double dt_over_inertia = 0.0;
    double viscous_divisor = 1.0;
};

/// The water per kg of air [kg/kg] the pump injects at `boost` (State::
/// boost) into the air the engine breathes at `omega_rad_s` and
/// `pressure_ratio` (the compressor's outlet over its inlet pressure):
/// water_kg_s × boost over the swept volume's air at that pressure and the
/// ambient temperature. 0 when it breathes no air.
[[nodiscard]] double water_per_air(const ChargeAir& charge_air, double boost, double pressure_ratio,
                                   double omega_rad_s) noexcept;

/// The charge air for `charge_air` at `pressure_ratio` with
/// `water_per_air` kg of water per kg of air, the intercooler's core at
/// `core_k`: its temperature behind the intercooler [K], the compressor's
/// outlet temperature [K], and the share of torque the excess water leaves,
/// or on methanol the mixture (Methanol::burn_loss).
struct ChargeAirAt {
    double charge_k = 0.0;
    double compressor_out_k = 0.0;
    double drowned_share = 1.0;
};
[[nodiscard]] ChargeAirAt charge_air_at(const ChargeAir& charge_air, double pressure_ratio,
                                        double water_per_air, double core_k) noexcept;

/// Running at idle speed, no boost; the intercooler's core at the ambient
/// temperature, or at its coolant's (ChargeAir::coolant_start_k).
[[nodiscard]] State initial_state(const Params& params) noexcept;

/// Highest steady shaft power at full throttle and full boost, net of
/// friction [W]: what a dynamometer on the crankshaft would read. Sampled
/// finely between idle and high idle, governor droop included. For data and
/// class checks, not for the simulation step.
[[nodiscard]] double max_net_power_w(const Params& params) noexcept;

/// The torque on the crankshaft at full throttle and full boost at
/// `omega_rad_s`, the governor's droop and the friction taken off [N·m]:
/// the dynamometer's curve that max_net_power_w() takes its peak from. For
/// data and the garage's charts, not for the simulation step.
[[nodiscard]] double full_throttle_net_torque_nm(const Params& params, double omega_rad_s) noexcept;

/// As full_throttle_net_torque_nm(), with the boost the turbo holds at
/// `omega_rad_s` once settled instead of full boost [N·m]: an engine
/// dynamometer's curve, where a big turbo makes little torque low down.
/// With a charge air model, the charge air as a pull starts (the
/// intercooler's core not yet warmed, the water as set): the right water
/// and a cold core gain, too much water drowns.
/// For the garage's charts, not for the simulation step.
[[nodiscard]] double settled_net_torque_nm(const Params& params, double omega_rad_s) noexcept;

/// The peak of settled_net_torque_nm()'s curve [W]: the power the engine
/// makes as it is set, its mixture, water, wastegate and cooling counted,
/// which max_net_power_w() (the full-load curve's own conditions) leaves
/// out. For the garage's charts, not for the simulation step.
[[nodiscard]] double max_settled_net_power_w(const Params& params) noexcept;

/// The speed below which the governor gives full fuel at `throttle`
/// (clamped to [0, 1], as in predict()): its target less the droop.
/// Under more load the engine lugs down its torque curve [rad/s].
[[nodiscard]] double full_fuel_omega_rad_s(const Params& params, double throttle) noexcept;

/// The hand throttle at which the governor gives `fuel` (0 to 1) at
/// `omega_rad_s`, within [0, 1]: a driver who backs off a little against
/// wheelspin trims the fuel this way, never shutting it off.
[[nodiscard]] double throttle_for_fuel(const Params& params, double omega_rad_s,
                                       double fuel) noexcept;

/// Computes fuel, boost and torques for a step of `dt_s` seconds. Pure.
[[nodiscard]] Prediction predict(const State& state, const Params& params, double throttle,
                                 double dt_s) noexcept;

/// The engine's end-of-step speed as a function of torque applied to the
/// crankshaft (the negative of the load torque).
[[nodiscard]] coupling::ShaftPrediction shaft_prediction(const Prediction& prediction) noexcept;

/// Second half of a step: integrates speed under `load_torque_nm` and checks
/// for a stall.
void advance(State& state, const Params& params, const Prediction& prediction,
             double load_torque_nm) noexcept;

/// predict() then advance(): a whole step with a known load torque.
Output step(State& state, const Params& params, const Input& input, double dt_s) noexcept;

}  // namespace tp::engine
