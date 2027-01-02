#include "tp/core/engine/engine.hpp"

#include "tp/core/engine/wear.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>

namespace tp::engine {

namespace {

// Samples of the governed band for with_fuel_curve()'s mean torque.
constexpr int kCurveSamples = 512;

}  // namespace

std::optional<Params> with_torque_scale(const Params& params, double scale) noexcept {
    std::array<math::CurvePoint, math::Curve::kMaxPoints> points{};
    const auto source = params.full_load_torque_nm.points();
    for (std::size_t i = 0; i < source.size(); ++i) {
        points[i] = {.x = source[i].x, .y = source[i].y * scale};
    }
    const auto curve = math::Curve::create(std::span{points.data(), source.size()});
    if (!curve) {
        return std::nullopt;
    }
    Params out = params;
    out.full_load_torque_nm = *curve;
    return out;
}

std::optional<Params> with_map(const Params& params, double map) noexcept {
    const double gain = params.settings.map_torque_gain;
    // NaN is the soft map too.
    if (!(gain > 0.0) || !(map > 0.0)) {
        return params;
    }
    const double held = std::min(map, 1.0);
    std::optional<Params> out = with_torque_scale(params, 1.0 + (held * gain));
    if (!out) {
        return std::nullopt;
    }
    out->map = held;
    if (validate(*out)) {
        return std::nullopt;
    }
    return out;
}

std::optional<Params> with_rated_speed(const Params& params, double rated_omega_rad_s) noexcept {
    Params out = params;
    out.high_idle_omega_rad_s =
        rated_omega_rad_s + (params.high_idle_omega_rad_s - params.rated_omega_rad_s);
    if (params.max_high_idle_omega_rad_s > 0.0) {
        out.high_idle_omega_rad_s =
            std::min(out.high_idle_omega_rad_s, params.max_high_idle_omega_rad_s);
    }
    out.rated_omega_rad_s = rated_omega_rad_s;
    if (validate(out)) {
        return std::nullopt;
    }
    return out;
}

std::optional<Params> with_boost_pressure(const Params& params, double pressure_pa) noexcept {
    if (params.full_boost_pressure_pa <= 0.0 || !std::isfinite(pressure_pa)) {
        return std::nullopt;
    }
    const double more_bar = units::pa_to_bar(pressure_pa - params.full_boost_pressure_pa);
    const bool takes_another = params.turbo_torque_gain_per_bar > 0.0 ||
                               params.turbo_spool_omega_per_bar_rad_s > 0.0 ||
                               params.turbo_lag_s_per_bar > 0.0;
    if (more_bar != 0.0 && !takes_another) {
        // A turbo that would change nothing but the gauge.
        return std::nullopt;
    }
    const double gain = 1.0 + (params.turbo_torque_gain_per_bar * more_bar);
    if (gain <= 0.0) {
        return std::nullopt;
    }
    std::optional<Params> out = with_torque_scale(params, gain);
    if (!out) {
        return std::nullopt;
    }
    // The torque without boost stays: its share of the bigger curve shrinks.
    out->na_torque_fraction = params.na_torque_fraction / gain;
    const double later_rad_s = params.turbo_spool_omega_per_bar_rad_s * more_bar;
    out->boost_onset_omega_rad_s += later_rad_s;
    out->full_boost_omega_rad_s += later_rad_s;
    out->turbo_time_constant_s += params.turbo_lag_s_per_bar * more_bar;
    out->full_boost_pressure_pa = pressure_pa;
    if (validate(*out)) {
        return std::nullopt;
    }
    return out;
}

namespace {

// The pressure the boost is above [Pa]: the charge air model's, or a
// standard atmosphere without one.
double atmosphere_pa(const Params& params) noexcept {
    constexpr double kStandardAtmosphere_pa = 101325.0;
    return params.charge_air ? params.charge_air->atmosphere_pa : kStandardAtmosphere_pa;
}

std::span<const TurboStage> later_stages(const Params& params) noexcept {
    return std::span{params.later_stages}.first(params.later_stage_count);
}

// All stages' outlet pressure at full boost over the atmosphere.
double full_pressure_ratio(const Params& params) noexcept {
    return 1.0 + (params.full_boost_pressure_pa / atmosphere_pa(params));
}

// The first stage's: what the later ones leave of all of them.
double first_stage_ratio(const Params& params) noexcept {
    double ratio = full_pressure_ratio(params);
    for (const TurboStage& stage : later_stages(params)) {
        ratio /= stage.pressure_ratio;
    }
    return ratio;
}

}  // namespace

std::optional<Params> with_turbo_stages(const Params& params, std::size_t stages) noexcept {
    if (stages < 1 || stages > params.later_stage_count + 1) {
        return std::nullopt;
    }
    if (stages == params.later_stage_count + 1) {
        return params;
    }
    double ratio = full_pressure_ratio(params);
    for (const TurboStage& off : later_stages(params).subspan(stages - 1)) {
        ratio /= off.pressure_ratio;
    }
    const double pressure_pa = (ratio - 1.0) * atmosphere_pa(params);
    const double less_bar = units::pa_to_bar(params.full_boost_pressure_pa - pressure_pa);
    const double share = 1.0 - (params.turbo_torque_gain_per_bar * less_bar);
    if (params.turbo_torque_gain_per_bar <= 0.0 || share <= 0.0) {
        return std::nullopt;
    }
    std::optional<Params> out = with_torque_scale(params, share);
    if (!out) {
        return std::nullopt;
    }
    out->na_torque_fraction = params.na_torque_fraction / share;
    out->full_boost_pressure_pa = pressure_pa;
    out->later_stage_count = stages - 1;
    std::ranges::fill(std::span{out->later_stages}.subspan(stages - 1), TurboStage{});
    if (validate(*out)) {
        return std::nullopt;
    }
    return out;
}

std::array<double, kMaxTurboStages> stage_pressures_pa(const Params& params,
                                                       const State& state) noexcept {
    std::array<double, kMaxTurboStages> out{};
    if (params.later_stage_count == 0) {
        return out;
    }
    // The wastegate holds every stage to the pressure of all of them.
    const double most_pa = state.boost * params.full_boost_pressure_pa;
    double ratio = 1.0 + (state.stage_boost.front() * (first_stage_ratio(params) - 1.0));
    const auto behind_pa = [&] { return std::min((ratio - 1.0) * atmosphere_pa(params), most_pa); };
    out.front() = behind_pa();
    std::size_t i = 1;
    for (const TurboStage& stage : later_stages(params)) {
        ratio *= 1.0 + (state.stage_boost.at(i) * (stage.pressure_ratio - 1.0));
        out.at(i++) = behind_pa();
    }
    return out;
}

double torque_peak_omega_rad_s(const Params& params) noexcept {
    const auto points = params.full_load_torque_nm.points();
    const auto peak = std::ranges::max_element(
        points, [](const math::CurvePoint& a, const math::CurvePoint& b) { return a.y < b.y; });
    return peak == points.end() ? 0.0 : peak->x;
}

std::optional<Params> with_fuel_curve(const Params& params, double tilt) noexcept {
    const double share = std::clamp(tilt, -1.0, 1.0) * params.settings.fuel_curve_tilt;
    // NaN is the curve as it comes too.
    if (share == 0.0 || !std::isfinite(share)) {
        return params;
    }
    // The band a pulling engine works in under load: from its torque peak
    // (lugged below it, it stalls) up to the rated speed.
    const double low_rad_s = torque_peak_omega_rad_s(params);
    const double high_rad_s = params.rated_omega_rad_s;
    if (!(low_rad_s < high_rad_s)) {
        return std::nullopt;
    }
    const auto factor = [&](double omega_rad_s) {
        const double x = std::clamp(
            ((2.0 * (omega_rad_s - low_rad_s)) / (high_rad_s - low_rad_s)) - 1.0, -1.0, 1.0);
        return 1.0 + (share * x);
    };
    // The tilt goes on the curve's points; the curve between them stays
    // linear, so the mean is taken of the tilted curve itself.
    std::array<math::CurvePoint, math::Curve::kMaxPoints> points{};
    const auto source = params.full_load_torque_nm.points();
    for (std::size_t i = 0; i < source.size(); ++i) {
        points[i] = {.x = source[i].x, .y = source[i].y * factor(source[i].x)};
    }
    const auto tilted = math::Curve::create(std::span{points.data(), source.size()});
    if (!tilted) {
        return std::nullopt;
    }
    const auto band_mean_nm = [&](const math::Curve& curve) {
        double sum_nm = 0.0;
        for (int i = 0; i <= kCurveSamples; ++i) {
            sum_nm += curve.evaluate(low_rad_s + ((high_rad_s - low_rad_s) * i / kCurveSamples));
        }
        return sum_nm;
    };
    const double tilted_nm = band_mean_nm(*tilted);
    if (!(tilted_nm > 0.0)) {
        return std::nullopt;
    }
    const double keep = band_mean_nm(params.full_load_torque_nm) / tilted_nm;
    for (std::size_t i = 0; i < source.size(); ++i) {
        points[i].y *= keep;
    }
    const auto curve = math::Curve::create(std::span{points.data(), source.size()});
    if (!curve) {
        return std::nullopt;
    }
    Params out = params;
    out.full_load_torque_nm = *curve;
    if (validate(out)) {
        return std::nullopt;
    }
    return out;
}

double boost_cap_share(const Params& params) noexcept {
    if (params.boost_cap_pa <= 0.0 || params.full_boost_pressure_pa <= 0.0) {
        return 1.0;
    }
    return std::min(params.boost_cap_pa / params.full_boost_pressure_pa, 1.0);
}

double capped_full_boost_pa(const Params& params) noexcept {
    return params.full_boost_pressure_pa * boost_cap_share(params);
}

namespace {

// The share of its torque the burn keeps at the mixture `fuel_per_air`.
double burn_share(const Methanol& m, double fuel_per_air) noexcept {
    const double off = (fuel_per_air / m.best_fuel_per_air) - 1.0;
    return std::max(1.0 - (m.burn_loss * off * off), 0.0);
}

// Mixtures above 0, and a burn left at the one set and the curve's.
bool methanol_valid(const ChargeAir& c) noexcept {
    if (!c.methanol) {
        return true;
    }
    const Methanol& m = *c.methanol;
    const auto positive = [](double v) { return std::isfinite(v) && v > 0.0; };
    return c.water_kg_s == 0.0 && positive(m.fuel_per_air) && positive(m.curve_fuel_per_air) &&
           positive(m.best_fuel_per_air) && std::isfinite(m.burn_loss) && m.burn_loss >= 0.0 &&
           m.evaporating_share >= 0.0 && m.evaporating_share <= 1.0 &&
           burn_share(m, m.curve_fuel_per_air) > 0.0 && burn_share(m, m.fuel_per_air) > 0.0;
}

// A charge air model needs the turbo's pressure, and its own values in range.
bool charge_air_valid(const ChargeAir& c, const Params& params) noexcept {
    const bool positive = c.ambient_k > 0.0 && c.atmosphere_pa > 0.0 &&
                          c.core_time_constant_s > 0.0 && params.full_boost_pressure_pa > 0.0;
    const auto share = [](double v) { return v >= 0.0 && v <= 1.0; };
    const bool in_range = c.compressor_efficiency > 0.0 && c.compressor_efficiency <= 1.0 &&
                          share(c.cooler_effectiveness) && share(c.core_soak_share) &&
                          c.water_kg_s >= 0.0 && c.displacement_m3 > 0.0 &&
                          c.volumetric_efficiency > 0.0 && c.volumetric_efficiency <= 1.0 &&
                          c.water_cooling_max_k >= 0.0 && c.water_cooling_max_k < c.ambient_k &&
                          c.drowned_torque_per_water >= 0.0 && c.map_limit_k >= 0.0 &&
                          c.map_derate_per_k >= 0.0;
    const bool finite =
        std::isfinite(c.ambient_k) && std::isfinite(c.atmosphere_pa) &&
        std::isfinite(c.compressor_efficiency) && std::isfinite(c.cooler_effectiveness) &&
        std::isfinite(c.core_soak_share) && std::isfinite(c.core_time_constant_s) &&
        std::isfinite(c.water_kg_s) && std::isfinite(c.displacement_m3) &&
        std::isfinite(c.volumetric_efficiency) && std::isfinite(c.water_cooling_max_k) &&
        std::isfinite(c.drowned_torque_per_water) && std::isfinite(c.map_limit_k) &&
        std::isfinite(c.map_derate_per_k);
    // A water-cooled one needs its tank and core.
    const bool tank =
        c.coolant_start_k == 0.0 ||
        (c.coolant_start_k > 0.0 && c.tank_water_kg > 0.0 && c.core_heat_capacity_j_per_k > 0.0 &&
         c.water_cooled_effectiveness > 0.0 && c.water_cooled_effectiveness <= 1.0);
    const bool tank_finite = std::isfinite(c.coolant_start_k) && std::isfinite(c.tank_water_kg) &&
                             std::isfinite(c.core_heat_capacity_j_per_k) &&
                             std::isfinite(c.water_cooled_effectiveness) &&
                             c.tank_water_kg >= 0.0 && c.core_heat_capacity_j_per_k >= 0.0;
    return positive && in_range && finite && tank && tank_finite && methanol_valid(c);
}

// The settings' ranges and the wastegate's cap: none negative or not
// finite, a tilt that leaves every torque positive, and water to set only
// with the charge air it cools, not on methanol.
bool settings_valid(const Params& params) noexcept {
    const SettingRanges& r = params.settings;
    const bool finite = std::isfinite(params.boost_cap_pa) && std::isfinite(r.fuel_curve_tilt) &&
                        std::isfinite(r.wastegate_range) && std::isfinite(r.water_max_kg_s) &&
                        std::isfinite(r.map_torque_gain) && std::isfinite(params.map) &&
                        std::isfinite(r.leanest_fuel_per_air);
    // A burn left at the leanest too, and so at every mixture up to it.
    const bool mixture =
        r.leanest_fuel_per_air == 0.0 ||
        (r.leanest_fuel_per_air > 0.0 && params.charge_air && params.charge_air->methanol &&
         r.leanest_fuel_per_air <= params.charge_air->methanol->fuel_per_air &&
         burn_share(*params.charge_air->methanol, r.leanest_fuel_per_air) > 0.0);
    const bool map = r.map_torque_gain >= 0.0 && r.map_torque_gain < 1.0 && params.map >= 0.0 &&
                     params.map <= 1.0;
    // A wastegate needs a turbo's pressure to cap, and leaves some boost.
    const bool wastegate =
        r.wastegate_range == 0.0 ||
        (r.wastegate_range > 0.0 && r.wastegate_range < 1.0 && params.full_boost_pressure_pa > 0.0);
    return finite && params.boost_cap_pa >= 0.0 && r.fuel_curve_tilt >= 0.0 &&
           r.fuel_curve_tilt < 1.0 && wastegate && r.water_max_kg_s >= 0.0 &&
           (r.water_max_kg_s == 0.0 || (params.charge_air && !params.charge_air->methanol &&
                                        r.water_max_kg_s >= params.charge_air->water_kg_s)) &&
           map && mixture;
}

// Every stage compresses, spools over a range of speeds and lags; the first
// keeps some of the pressure. Checked after the charge air's atmosphere.
bool stages_valid(const Params& params) noexcept {
    if (params.later_stage_count == 0) {
        return true;
    }
    if (params.later_stage_count > params.later_stages.size() ||
        params.full_boost_pressure_pa <= 0.0) {
        return false;
    }
    const bool each = std::ranges::all_of(later_stages(params), [](const TurboStage& s) {
        return std::isfinite(s.pressure_ratio) && s.pressure_ratio > 1.0 &&
               std::isfinite(s.full_boost_omega_rad_s) && s.boost_onset_omega_rad_s >= 0.0 &&
               s.boost_onset_omega_rad_s < s.full_boost_omega_rad_s &&
               std::isfinite(s.time_constant_s) && s.time_constant_s > 0.0;
    });
    return each && first_stage_ratio(params) > 1.0;
}

// The turbo's own values, and its charge air's.
std::optional<ParamError> turbo_error(const Params& params) noexcept {
    if (params.turbo_time_constant_s <= 0.0) {
        return ParamError::kTurboTimeConstantNotPositive;
    }
    if (params.boost_onset_omega_rad_s < 0.0 ||
        params.boost_onset_omega_rad_s >= params.full_boost_omega_rad_s) {
        return ParamError::kBoostRangeInvalid;
    }
    if (params.full_boost_pressure_pa < 0.0) {
        return ParamError::kBoostPressureNegative;
    }
    if (params.turbo_torque_gain_per_bar < 0.0 || params.turbo_spool_omega_per_bar_rad_s < 0.0 ||
        params.turbo_lag_s_per_bar < 0.0) {
        return ParamError::kTurboUpgradeNegative;
    }
    if (params.charge_air && !charge_air_valid(*params.charge_air, params)) {
        return ParamError::kChargeAirInvalid;
    }
    if (!stages_valid(params)) {
        return ParamError::kTurboStagesInvalid;
    }
    if (!settings_valid(params)) {
        return ParamError::kSettingsInvalid;
    }
    // Heat wear needs the charge air's temperature, which only the charge
    // air model gives.
    if (params.durability && (!valid(*params.durability) ||
                              (!params.charge_air && params.durability->wear_per_k_s > 0.0))) {
        return ParamError::kDurabilityInvalid;
    }
    return std::nullopt;
}

}  // namespace

std::optional<ParamError> validate(const Params& params) noexcept {
    const std::array scalars = {
        params.inertia_kg_m2,
        params.idle_omega_rad_s,
        params.rated_omega_rad_s,
        params.high_idle_omega_rad_s,
        params.max_high_idle_omega_rad_s,
        params.stall_omega_rad_s,
        params.friction_torque_nm,
        params.viscous_friction_nm_s_rad,
        params.na_torque_fraction,
        params.turbo_time_constant_s,
        params.boost_onset_omega_rad_s,
        params.full_boost_omega_rad_s,
        params.full_boost_pressure_pa,
        params.turbo_torque_gain_per_bar,
        params.turbo_spool_omega_per_bar_rad_s,
        params.turbo_lag_s_per_bar,
    };
    if (!std::ranges::all_of(scalars, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (params.inertia_kg_m2 <= 0.0) {
        return ParamError::kInertiaNotPositive;
    }
    if (params.stall_omega_rad_s <= 0.0) {
        return ParamError::kStallNotPositive;
    }
    if (params.stall_omega_rad_s >= params.idle_omega_rad_s) {
        return ParamError::kStallNotBelowIdle;
    }
    if (params.idle_omega_rad_s >= params.rated_omega_rad_s) {
        return ParamError::kIdleNotBelowRated;
    }
    if (params.rated_omega_rad_s >= params.high_idle_omega_rad_s) {
        return ParamError::kRatedNotBelowHighIdle;
    }
    if (params.high_idle_omega_rad_s - params.rated_omega_rad_s < kMinDroop_rad_s) {
        return ParamError::kDroopTooShort;
    }
    if (params.max_high_idle_omega_rad_s != 0.0 &&
        params.max_high_idle_omega_rad_s < params.high_idle_omega_rad_s) {
        return ParamError::kMaxHighIdleBelowHighIdle;
    }
    if (params.friction_torque_nm < 0.0 || params.viscous_friction_nm_s_rad < 0.0) {
        return ParamError::kFrictionNegative;
    }
    if (params.na_torque_fraction <= 0.0 || params.na_torque_fraction > 1.0) {
        return ParamError::kNaTorqueFractionOutOfRange;
    }
    if (const std::optional<ParamError> error = turbo_error(params)) {
        return error;
    }
    if (params.cylinders < 0 || params.cylinders > kMaxCylinders) {
        return ParamError::kCylindersOutOfRange;
    }
    const auto points = params.full_load_torque_nm.points();
    if (std::ranges::any_of(points, [](const math::CurvePoint& p) { return p.y < 0.0; })) {
        return ParamError::kTorqueCurveNegative;
    }
    if (params.full_load_torque_nm.min_x() > params.idle_omega_rad_s ||
        params.full_load_torque_nm.max_x() <
            std::max(params.high_idle_omega_rad_s, params.max_high_idle_omega_rad_s)) {
        return ParamError::kTorqueCurveDoesNotCoverRange;
    }
    return std::nullopt;
}

State initial_state(const Params& params) noexcept {
    // The intercooler's core: at its coolant's temperature if water-cooled,
    // else at the air's; none without a charge air model.
    double core_k = 0.0;
    if (params.charge_air) {
        core_k = params.charge_air->coolant_start_k > 0.0 ? params.charge_air->coolant_start_k
                                                          : params.charge_air->ambient_k;
    }
    return State{.omega_rad_s = params.idle_omega_rad_s,
                 .boost = 0.0,
                 .running = true,
                 .cooler_core_k = core_k};
}

namespace {

// Air's isentropic temperature ratio, (p2 / p1)^((γ - 1) / γ) with γ = 1.4,
// so the exponent is 2/7: y with y^7 = x^2, by Newton's method with + × ÷
// only, a fixed number of times: the same bits on every platform, where
// std::pow is not bound to round alike. It starts from x^(1/4), two square
// roots (correctly rounded everywhere), within 10 % for the pressure ratios
// of a pulling turbo: from there y^7 - x^2, convex, converges quadratically
// after the first step, to the last bit within six.
constexpr int kNewtonSteps = 6;
constexpr double kSevenths = 7.0;

double isentropic_ratio(double pressure_ratio) noexcept {
    const double x = std::max(pressure_ratio, 1.0);
    const double square = x * x;
    double y = std::sqrt(std::sqrt(x));
    for (int i = 0; i < kNewtonSteps; ++i) {
        const double y3 = y * y * y;
        const double y6 = y3 * y3;
        y -= ((y6 * y) - square) / (kSevenths * y6);
    }
    return y;
}

}  // namespace

namespace {

// The air leaving the intercooler, from the compressor's outlet at `out_k`.
double cooled_k(double effectiveness, double out_k, double core_k) noexcept {
    return out_k - (effectiveness * (out_k - core_k));
}

// The most the evaporating water cools the compressed air [K]: what the
// air takes, and no more than the compressor heated it (with no boost the
// water finds no hot air to evaporate in).
double water_cooling_k(const ChargeAir& c, double dry_out_k) noexcept {
    return std::min(c.water_cooling_max_k, dry_out_k - c.ambient_k);
}

// What the evaporating methanol cools it [K] at the mixture `fuel_per_air`:
// as the water, no more than the compressor heated it.
double methanol_cooling_k(const ChargeAir& c, const Methanol& m, double fuel_per_air,
                          double dry_out_k) noexcept {
    const double evaporating_k = m.evaporating_share * fuel_per_air *
                                 kMethanolEvaporation_j_per_kg / kAirHeatCapacity_j_per_kg_k;
    return std::min(evaporating_k, dry_out_k - c.ambient_k);
}

// What the air takes, per kg of it: the water that cools it by
// water_cooling_max_k [kg/kg].
double saturated_per_air(const ChargeAir& c) noexcept {
    return c.water_cooling_max_k * kAirHeatCapacity_j_per_kg_k / kWaterEvaporation_j_per_kg;
}

ChargeAirAt charge_air_with(const ChargeAir& c, double isentropic, double water_per_air,
                            double core_k) noexcept {
    // The compressor heats the air it boosts; the water injected before it
    // evaporates in the hot compressed air, as far as the air takes it, and
    // takes its heat of evaporation off there; the rest stays liquid.
    const double dry_out_k = c.ambient_k * (1.0 + ((isentropic - 1.0) / c.compressor_efficiency));
    const double effectiveness =
        c.coolant_start_k > 0.0 ? c.water_cooled_effectiveness : c.cooler_effectiveness;
    if (c.methanol) {
        const Methanol& m = *c.methanol;
        const double out_k = dry_out_k - methanol_cooling_k(c, m, m.fuel_per_air, dry_out_k);
        return {.charge_k = cooled_k(effectiveness, out_k, core_k),
                .compressor_out_k = out_k,
                .drowned_share = burn_share(m, m.fuel_per_air)};
    }
    const double evaporating_k =
        water_per_air * kWaterEvaporation_j_per_kg / kAirHeatCapacity_j_per_kg_k;
    // Only water past what saturates the air drowns the burn. At low boost,
    // where the compressor heats the air by less than water_cooling_max_k,
    // part of the water below that stays liquid too; it is not counted: the
    // pump's flow falls with the boost (water_per_air), so it is little
    // there, and the burn at low boost is not where a pull is won or lost (a
    // simplification, docs/future_improvements.md).
    const double excess_per_air = std::max(water_per_air - saturated_per_air(c), 0.0);
    const double out_k = dry_out_k - std::min(evaporating_k, water_cooling_k(c, dry_out_k));
    return {.charge_k = cooled_k(effectiveness, out_k, core_k),
            .compressor_out_k = out_k,
            .drowned_share = std::max(1.0 - (c.drowned_torque_per_water * excess_per_air), 0.0)};
}

// The share of its torque the fuel map holds at this charge air: all of it
// below the map's limit, less per kelvin above it.
double map_share(const ChargeAir& c, double charge_k) noexcept {
    if (c.map_limit_k <= 0.0) {
        return 1.0;
    }
    return std::clamp(1.0 - (c.map_derate_per_k * (charge_k - c.map_limit_k)), 0.0, 1.0);
}

}  // namespace

double water_per_air(const ChargeAir& c, double boost, double pressure_ratio,
                     double omega_rad_s) noexcept {
    // Speed density: a four-stroke fills its swept volume every other turn,
    // with air at the boost's pressure; at the ambient temperature, so the
    // flow does not depend on the charge air it cools.
    const double air_kg_s = c.volumetric_efficiency * c.displacement_m3 *
                            (omega_rad_s / (4.0 * std::numbers::pi)) * c.atmosphere_pa *
                            std::max(pressure_ratio, 1.0) /
                            (kAirGasConstant_j_per_kg_k * c.ambient_k);
    if (!(air_kg_s > 0.0)) {
        return 0.0;
    }
    return c.water_kg_s * std::clamp(boost, 0.0, 1.0) / air_kg_s;
}

ChargeAirAt charge_air_at(const ChargeAir& c, double pressure_ratio, double water_per_air,
                          double core_k) noexcept {
    return charge_air_with(c, isentropic_ratio(pressure_ratio), water_per_air, core_k);
}

namespace {

// Below this the turbo is at rest. The lag decays geometrically and would
// otherwise reach subnormal values after ~10 minutes without fuel, which are
// very slow on many CPUs.
constexpr double kBoostAtRest = 1e-9;

double governor_target_rad_s(const Params& params, double throttle) noexcept {
    return params.idle_omega_rad_s +
           throttle * (params.high_idle_omega_rad_s - params.idle_omega_rad_s);
}

double droop_rad_s(const Params& params) noexcept {
    return params.high_idle_omega_rad_s - params.rated_omega_rad_s;
}

double governor_fuel(const Params& params, double throttle, double omega_rad_s) noexcept {
    return std::clamp((governor_target_rad_s(params, throttle) - omega_rad_s) / droop_rad_s(params),
                      0.0, 1.0);
}

// Exhaust energy available to spin a turbo, 0 to 1, rising linearly with
// engine speed between its boost onset and full boost.
double exhaust_energy(double onset_rad_s, double full_rad_s, double omega_rad_s) noexcept {
    return std::clamp((omega_rad_s - onset_rad_s) / (full_rad_s - onset_rad_s), 0.0, 1.0);
}
double exhaust_energy(const Params& params, double omega_rad_s) noexcept {
    return exhaust_energy(params.boost_onset_omega_rad_s, params.full_boost_omega_rad_s,
                          omega_rad_s);
}

// The first-order lag of a turbo towards `target` in its implicit (backward
// Euler) form: stable for any dt, with basic arithmetic only, as exp() is
// not guaranteed to be bit-identical across platforms' math libraries.
double spooled(double boost, double target, double time_constant_s, double dt_s) noexcept {
    const double next = boost + (target - boost) * dt_s / (time_constant_s + dt_s);
    return next < kBoostAtRest ? 0.0 : next;
}

struct StagedBoost {
    /// All stages together (State::boost).
    double total = 0.0;
    std::array<double, kMaxTurboStages> stage{};
};

// The boost of an engine's turbo stages at `fuel` and `omega_rad_s`, each
// brought by `lag(boost now, target, time constant)` towards its target:
// the share of the exhaust that drives it, times the boost of the stage
// before, whose air it breathes and burns. That one's boost already fell
// with the fuel, and a turbine's energy is the fuel burnt in the air it
// gets: so at part fuel each stage falls off faster than the one before
// (fuel, fuel², fuel³), as meant. The wastegate opens before the
// first stage that would take the pressure over its cap.
template <class Lag>
StagedBoost staged_boost(const Params& params, double fuel, double omega_rad_s,
                         const std::array<double, kMaxTurboStages>& now, Lag lag) noexcept {
    const double cap = boost_cap_share(params);
    const double most_ratio = 1.0 + (cap * (full_pressure_ratio(params) - 1.0));
    StagedBoost out;
    double ratio = 1.0;
    double fed = 1.0;
    const auto add = [&](std::size_t i, const TurboStage& stage) {
        const double gain = stage.pressure_ratio - 1.0;
        const double held = std::clamp(((most_ratio / ratio) - 1.0) / gain, 0.0, 1.0);
        const double driven = fuel * fed *
                              exhaust_energy(stage.boost_onset_omega_rad_s,
                                             stage.full_boost_omega_rad_s, omega_rad_s);
        fed = lag(now.at(i), std::min(driven, held), stage.time_constant_s);
        out.stage.at(i) = fed;
        ratio *= 1.0 + (gain * fed);
    };
    add(0, {.pressure_ratio = first_stage_ratio(params),
            .boost_onset_omega_rad_s = params.boost_onset_omega_rad_s,
            .full_boost_omega_rad_s = params.full_boost_omega_rad_s,
            .time_constant_s = params.turbo_time_constant_s});
    std::size_t i = 1;
    for (const TurboStage& stage : later_stages(params)) {
        add(i++, stage);
    }
    // A stage still slowing down as the ones before it come up may pass the
    // cap for a moment: the wastegate holds that too.
    out.total = std::min((ratio - 1.0) / (full_pressure_ratio(params) - 1.0), cap);
    return out;
}

// The boost held at `fuel` and `omega_rad_s` once every turbo has settled.
double settled_boost(const Params& params, double fuel, double omega_rad_s) noexcept {
    if (params.later_stage_count == 0) {
        return std::min(fuel * exhaust_energy(params, omega_rad_s), boost_cap_share(params));
    }
    return staged_boost(params, fuel, omega_rad_s, {},
                        [](double, double target, double) { return target; })
        .total;
}

// Samples for peak_power_w(): under 0.5 rpm apart over a typical range.
constexpr int kPowerSamples = 4096;

}  // namespace

namespace {

// The charge air at `boost` and `omega_rad_s`, the intercooler's core at
// `core_k`, and the share of the full-load curve's torque it gives: the
// curve's own charge air over this one's, the drowned share and the fuel
// map's limit.
struct ChargeAirTorque {
    ChargeAirAt at;
    double share = 1.0;
};

ChargeAirTorque charge_air_torque(const Params& params, const ChargeAir& c, double boost,
                                  double omega_rad_s, double core_k) noexcept {
    const double pressure_ratio = 1.0 + (boost * params.full_boost_pressure_pa / c.atmosphere_pa);
    const double isentropic = isentropic_ratio(pressure_ratio);
    const ChargeAirAt now = charge_air_with(
        c, isentropic, water_per_air(c, boost, pressure_ratio, omega_rad_s), core_k);
    // The curve's own charge air: the core at the ambient temperature, all
    // the water that evaporates (the right water), or methanol at the
    // mixture it was taken at, whose burn the curve already has.
    const double dry_out_k = c.ambient_k * (1.0 + ((isentropic - 1.0) / c.compressor_efficiency));
    const double nominal_cooling_k =
        c.methanol ? methanol_cooling_k(c, *c.methanol, c.methanol->curve_fuel_per_air, dry_out_k)
                   : water_cooling_k(c, dry_out_k);
    const double nominal_burn =
        c.methanol ? burn_share(*c.methanol, c.methanol->curve_fuel_per_air) : 1.0;
    const double nominal_out_k = dry_out_k - nominal_cooling_k;
    const double nominal_k = cooled_k(c.cooler_effectiveness, nominal_out_k, c.ambient_k);
    return {.at = now,
            .share = (nominal_k / now.charge_k) * (now.drowned_share / nominal_burn) *
                     map_share(c, now.charge_k)};
}

}  // namespace

double full_throttle_net_torque_nm(const Params& params, double omega_rad_s) noexcept {
    return governor_fuel(params, 1.0, omega_rad_s) *
               params.full_load_torque_nm.evaluate(omega_rad_s) -
           params.friction_torque_nm - params.viscous_friction_nm_s_rad * omega_rad_s;
}

double settled_net_torque_nm(const Params& params, double omega_rad_s) noexcept {
    const double fuel = governor_fuel(params, 1.0, omega_rad_s);
    const double boost = settled_boost(params, fuel, omega_rad_s);
    const double boost_factor =
        params.na_torque_fraction + ((1.0 - params.na_torque_fraction) * boost);
    double combustion_nm = fuel * params.full_load_torque_nm.evaluate(omega_rad_s) * boost_factor;
    if (params.charge_air) {
        // As the pull starts: the intercooler's core not yet warmed.
        combustion_nm *= charge_air_torque(params, *params.charge_air, boost, omega_rad_s,
                                           initial_state(params).cooler_core_k)
                             .share;
    }
    return combustion_nm - params.friction_torque_nm -
           (params.viscous_friction_nm_s_rad * omega_rad_s);
}

namespace {

// The highest power `net_torque_nm(omega_rad_s)` gives between idle and high
// idle, none below 0.
template <class NetTorque>
double peak_power_w(const Params& params, NetTorque net_torque_nm) noexcept {
    const double span_rad_s = params.high_idle_omega_rad_s - params.idle_omega_rad_s;
    double best_w = 0.0;
    for (int i = 0; i <= kPowerSamples; ++i) {
        const double omega_rad_s = params.idle_omega_rad_s + span_rad_s * i / kPowerSamples;
        best_w = std::max(best_w, net_torque_nm(omega_rad_s) * omega_rad_s);
    }
    return best_w;
}

}  // namespace

double max_net_power_w(const Params& params) noexcept {
    return peak_power_w(params, [&](double omega_rad_s) {
        return full_throttle_net_torque_nm(params, omega_rad_s);
    });
}

double max_settled_net_power_w(const Params& params) noexcept {
    return peak_power_w(
        params, [&](double omega_rad_s) { return settled_net_torque_nm(params, omega_rad_s); });
}

double full_fuel_omega_rad_s(const Params& params, double throttle) noexcept {
    return governor_target_rad_s(params, std::clamp(throttle, 0.0, 1.0)) - droop_rad_s(params);
}

double throttle_for_fuel(const Params& params, double omega_rad_s, double fuel) noexcept {
    // The governor's fuel falls linearly across the droop below its target
    // (governor_fuel); its target rises linearly with the throttle.
    const double target_rad_s = omega_rad_s + std::clamp(fuel, 0.0, 1.0) * droop_rad_s(params);
    return std::clamp((target_rad_s - params.idle_omega_rad_s) /
                          (params.high_idle_omega_rad_s - params.idle_omega_rad_s),
                      0.0, 1.0);
}

Prediction predict(const State& state, const Params& params, double throttle,
                   double dt_s) noexcept {
    throttle = std::clamp(throttle, 0.0, 1.0);
    const double omega_rad_s = state.omega_rad_s;

    Prediction p;
    p.output.fuel = state.running ? governor_fuel(params, throttle, omega_rad_s) : 0.0;

    if (params.later_stage_count == 0) {
        p.boost_next = spooled(state.boost, settled_boost(params, p.output.fuel, omega_rad_s),
                               params.turbo_time_constant_s, dt_s);
    } else {
        const StagedBoost staged =
            staged_boost(params, p.output.fuel, omega_rad_s, state.stage_boost,
                         [dt_s](double boost, double target, double time_constant_s) {
                             return spooled(boost, target, time_constant_s, dt_s);
                         });
        p.boost_next = staged.total;
        p.stage_boost_next = staged.stage;
    }

    const double boost_factor =
        params.na_torque_fraction + (1.0 - params.na_torque_fraction) * p.boost_next;
    p.output.combustion_torque_nm =
        p.output.fuel * params.full_load_torque_nm.evaluate(omega_rad_s) * boost_factor;
    if (params.charge_air) {
        const ChargeAir& c = *params.charge_air;
        const ChargeAirTorque charged =
            charge_air_torque(params, c, p.boost_next, omega_rad_s, state.cooler_core_k);
        const ChargeAirAt& now = charged.at;
        p.output.combustion_torque_nm *= charged.share;
        p.output.charge_air_k = now.charge_k;
        p.output.drowned_share = now.drowned_share;
        // The core soaks up heat towards a share of the compressor's outlet
        // temperature: a first-order lag, backward Euler as the turbo's. A
        // water-cooled core heads for the same temperature, above the
        // ambient air, from its colder start, only slower: the tank's water
        // warms with it (intended; the tank is not cooled again in a pull).
        const double core_target_k =
            c.ambient_k + (c.core_soak_share * (now.compressor_out_k - c.ambient_k));
        // A water-cooled core warms with its tank's water too.
        const double time_constant_s =
            c.coolant_start_k > 0.0
                ? c.core_time_constant_s * (1.0 + (c.tank_water_kg * kWaterHeatCapacity_j_per_kg_k /
                                                   c.core_heat_capacity_j_per_k))
                : c.core_time_constant_s;
        p.cooler_core_next_k = state.cooler_core_k + ((core_target_k - state.cooler_core_k) * dt_s /
                                                      (time_constant_s + dt_s));
    }
    p.output.friction_torque_nm =
        params.friction_torque_nm + params.viscous_friction_nm_s_rad * omega_rad_s;

    // Semi-implicit Euler: explicit in combustion and load torque, implicit in
    // the viscous term so strong damping cannot destabilise the step.
    p.omega_rad_s = omega_rad_s;
    p.drive_torque_nm = p.output.combustion_torque_nm - params.friction_torque_nm;
    p.dt_over_inertia = dt_s / params.inertia_kg_m2;
    p.viscous_divisor = 1.0 + p.dt_over_inertia * params.viscous_friction_nm_s_rad;
    return p;
}

coupling::ShaftPrediction shaft_prediction(const Prediction& p) noexcept {
    return {
        .free_omega_next_rad_s =
            (p.omega_rad_s + p.dt_over_inertia * p.drive_torque_nm) / p.viscous_divisor,
        .omega_per_torque = p.dt_over_inertia / p.viscous_divisor,
    };
}

void advance(State& state, const Params& params, const Prediction& p,
             double load_torque_nm) noexcept {
    state.boost = p.boost_next;
    state.stage_boost = p.stage_boost_next;
    if (params.charge_air) {
        state.cooler_core_k = p.cooler_core_next_k;
    }
    const double next_omega_rad_s =
        (p.omega_rad_s + p.dt_over_inertia * (p.drive_torque_nm - load_torque_nm)) /
        p.viscous_divisor;

    // Friction only opposes forward rotation, so it must not drive the engine
    // backwards; it holds the crankshaft at rest instead.
    state.omega_rad_s = std::max(next_omega_rad_s, 0.0);

    if (state.running && state.omega_rad_s < params.stall_omega_rad_s) {
        state.running = false;
    }
}

Output step(State& state, const Params& params, const Input& input, double dt_s) noexcept {
    const Prediction p = predict(state, params, input.throttle, dt_s);
    advance(state, params, p, input.load_torque_nm);
    return p.output;
}

}  // namespace tp::engine
