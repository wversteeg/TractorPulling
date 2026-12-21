#include "tp/core/tire/tire.hpp"

#include "tp/core/math/exp.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace tp::tire {

namespace {

constexpr double kFullSlip = 1.0;
// Traction coefficients above this are a data error.
constexpr double kMaxTractionLimit = 2.0;

// Brixius' constants for the mobility number and motion resistance.
constexpr double kDeflectionWeight = 5.0;
constexpr double kAspectWeight = 3.0;
constexpr double kSlipSinkage = 0.5;
constexpr double kTireLosses = 0.04;
constexpr double kPaPerBar = 1.0e5;

// The share of the track's cohesion each tread's bars shear
// (tread_shear_bite): the blunt farm lugs the least, the sharper the more;
// the cut radial's bars on its long, flat footprint the most.
constexpr double kFarmShearBite = 0.3;
constexpr double kCutShearBite = 0.5;
constexpr double kPullerShearBite = 0.55;
constexpr double kRadialShearBite = 0.6;

// The reference footprint for showing a track's grip (track_grip): a
// pulling tire's patch for each newton of its load, about 0.25 m² under
// 20 kN [m²/N]; on its cut tread.
constexpr double kReferenceFootprint_m2_per_n = 1.25e-5;

double reference_speed(const Params& params, double wheel_m_s, double ground_m_s) noexcept {
    return std::max({std::abs(wheel_m_s), std::abs(ground_m_s), params.min_reference_speed_m_s});
}

// k(v) and dk/dv for a tread that rises over spin_speed_m_s and falls over
// fall_speed_m_s (TractionCurve::fall_speed_m_s).
struct SpinShare {
    double share = 1.0;
    double per_slip_speed = 0.0;  // [per m/s]
};

SpinShare rise_and_fall(const TractionCurve& curve, double fall_speed_m_s, double fast_spin_grip,
                        double slip_speed_m_s) noexcept {
    const double unspun = math::exp(-slip_speed_m_s / curve.spin_speed_m_s);
    const double unfallen = math::exp(-slip_speed_m_s / fall_speed_m_s);
    const double rise = 1.0 - (1.0 - curve.slow_spin_grip) * unspun;
    const double fall = fast_spin_grip + (1.0 - fast_spin_grip) * unfallen;
    const double rise_slope = (1.0 - curve.slow_spin_grip) * unspun / curve.spin_speed_m_s;
    const double fall_slope = -(1.0 - fast_spin_grip) * unfallen / fall_speed_m_s;
    return {.share = rise * fall, .per_slip_speed = rise_slope * fall + rise * fall_slope};
}

}  // namespace

std::optional<ParamError> validate(const Size& size) noexcept {
    const std::array scalars = {size.radius_m, size.section_width_m, size.section_height_m,
                                size.deflection_m};
    if (!std::ranges::all_of(scalars, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (size.radius_m <= 0.0) {
        return ParamError::kRadiusNotPositive;
    }
    if (size.section_width_m <= 0.0 || size.section_height_m <= 0.0) {
        return ParamError::kSectionNotPositive;
    }
    if (size.deflection_m <= 0.0 || size.deflection_m >= size.section_height_m) {
        return ParamError::kDeflectionOutOfRange;
    }
    return std::nullopt;
}

std::optional<ParamError> validate(const Cornering& cornering) noexcept {
    const std::array scalars = {cornering.stiffness_per_rad, cornering.limit,
                                cornering.mobility_rate, cornering.relaxation_length_m};
    if (!std::ranges::all_of(scalars, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (cornering.stiffness_per_rad <= 0.0 || cornering.mobility_rate <= 0.0 ||
        cornering.relaxation_length_m <= 0.0) {
        return ParamError::kCorneringNotPositive;
    }
    if (cornering.limit <= 0.0 || cornering.limit > kMaxTractionLimit) {
        return ParamError::kCorneringLimitOutOfRange;
    }
    return std::nullopt;
}

namespace {

// A pressure range around the reference, a squirm under 1, and a tire that
// keeps some sidewall and a valid limit across the range.
bool pressure_valid(const Params& params) noexcept {
    const Pressure& pressure = params.pressure;
    const std::array scalars = {pressure.reference_bar,    pressure.min_bar,
                                pressure.max_bar,          pressure.lug_squirm,
                                pressure.squirm_speed_m_s, pressure.carcass_loss};
    if (!std::ranges::all_of(scalars, [](double v) { return std::isfinite(v); })) {
        return false;
    }
    if (pressure.reference_bar == 0.0) {
        return true;
    }
    if (pressure.min_bar <= 0.0 || pressure.min_bar > pressure.reference_bar ||
        pressure.reference_bar > pressure.max_bar || pressure.lug_squirm < 0.0 ||
        pressure.lug_squirm >= 1.0 || pressure.squirm_speed_m_s < 0.0 ||
        pressure.carcass_loss < 0.0) {
        return false;
    }
    return std::ranges::all_of(
        std::array{pressure.min_bar, pressure.max_bar}, [&params](double bar) {
            const Params set = at_pressure(params, bar);
            return set.size.deflection_m < set.size.section_height_m && set.traction.limit > 0.0 &&
                   set.traction.limit <= kMaxTractionLimit;
        });
}

// Each grade grips more than the one before, within the traction limit's
// range.
bool grades_valid(const Grades& grades) noexcept {
    if (grades.count > kMaxGrades) {
        return false;
    }
    double before = 0.0;
    for (std::size_t i = 0; i < grades.count; ++i) {
        const double limit = grades.limit.at(i);
        if (!std::isfinite(limit) || limit <= before || limit > kMaxTractionLimit) {
            return false;
        }
        before = limit;
    }
    return true;
}

}  // namespace

std::optional<ParamError> validate(const Params& params) noexcept {
    if (const auto error = validate(params.size)) {
        return error;
    }
    if (const auto error = validate(params.cornering)) {
        return error;
    }
    const std::array scalars = {params.traction.limit,
                                params.traction.mobility_rate,
                                params.traction.slip_rate,
                                params.traction.load_sensitivity,
                                params.traction.reference_load_n,
                                params.traction.slow_spin_grip,
                                params.traction.fast_spin_grip,
                                params.traction.spin_speed_m_s,
                                params.wheel_inertia_kg_m2,
                                params.min_reference_speed_m_s};
    if (!std::ranges::all_of(scalars, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (params.traction.limit <= 0.0 || params.traction.limit > kMaxTractionLimit) {
        return ParamError::kTractionLimitOutOfRange;
    }
    if (params.traction.mobility_rate <= 0.0 || params.traction.slip_rate <= 0.0) {
        return ParamError::kTractionRateNotPositive;
    }
    // At 1 or more the pull µ W / (1 + k (W / W_ref - 1)) stops growing
    // (or falls) with load: a tire pressed harder must still pull harder.
    if (params.traction.load_sensitivity < 0.0 || params.traction.load_sensitivity >= 1.0 ||
        (params.traction.load_sensitivity > 0.0 && params.traction.reference_load_n <= 0.0)) {
        return ParamError::kLoadSensitivityInvalid;
    }
    const TractionCurve& curve = params.traction;
    const std::array more = {curve.lug_bearing_pa, curve.unsunk_lug_grip, params.digging.rate,
                             params.digging.escape_speed_m_s};
    if (!std::ranges::all_of(more, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (curve.lug_bearing_pa < 0.0 || curve.unsunk_lug_grip <= 0.0 || curve.unsunk_lug_grip > 1.0) {
        return ParamError::kLugGripOutOfRange;
    }
    if (!std::isfinite(curve.shear_bite) || curve.shear_bite < 0.0 || curve.shear_bite > 1.0 ||
        (curve.shear_bite > 0.0 && !(params.pressure.reference_bar > 0.0))) {
        return ParamError::kShearBiteOutOfRange;
    }
    if (params.digging.rate < 0.0 || params.digging.escape_speed_m_s <= 0.0) {
        return ParamError::kDiggingOutOfRange;
    }
    if (curve.slow_spin_grip <= 0.0 || curve.slow_spin_grip > 1.0 || curve.fast_spin_grip <= 0.0 ||
        curve.fast_spin_grip > 1.0 || curve.spin_speed_m_s <= 0.0 ||
        !std::isfinite(curve.fall_speed_m_s) || curve.fall_speed_m_s < 0.0) {
        return ParamError::kSpinGripOutOfRange;
    }
    if (params.wheel_inertia_kg_m2 <= 0.0) {
        return ParamError::kInertiaNotPositive;
    }
    if (params.min_reference_speed_m_s <= 0.0) {
        return ParamError::kMinReferenceSpeedNotPositive;
    }
    if (!pressure_valid(params)) {
        return ParamError::kPressureOutOfRange;
    }
    if (!grades_valid(params.grades)) {
        return ParamError::kGradesOutOfRange;
    }
    return std::nullopt;
}

std::optional<Params> with_grade(const Params& params, std::size_t grade) noexcept {
    if (grade >= params.grades.count || grade >= kMaxGrades) {
        return std::nullopt;
    }
    Params graded = params;
    graded.traction.limit = params.grades.limit.at(grade);
    return graded;
}

Params at_pressure(const Params& params, double pressure_bar) noexcept {
    const Pressure& pressure = params.pressure;
    if (pressure.reference_bar <= 0.0 || !std::isfinite(pressure_bar)) {
        return params;
    }
    const double bar = std::clamp(pressure_bar, pressure.min_bar, pressure.max_bar);
    if (bar == pressure.reference_bar) {
        return params;
    }
    Params out = params;
    out.inflation_bar = bar;
    const double deflection_m = params.size.deflection_m * pressure.reference_bar / bar;
    out.size.deflection_m = deflection_m;
    // Only a softer carcass squirms: harder than the reference, the lugs
    // gain nothing, and the smaller footprint (a smaller mobility number)
    // costs grip.
    const double extra_m = std::max(deflection_m - params.size.deflection_m, 0.0);
    const double squirm = pressure.lug_squirm * extra_m / params.size.section_height_m;
    if (pressure.squirm_speed_m_s > 0.0) {
        out.traction.squirm = squirm;
        out.traction.squirm_speed_m_s = pressure.squirm_speed_m_s;
    } else {
        out.traction.limit = params.traction.limit * (1.0 - squirm);
    }
    // The carcass flexes more, or less, than at the reference.
    out.carcass_resistance = pressure.carcass_loss * (deflection_m - params.size.deflection_m) /
                             params.size.section_height_m;
    return out;
}

double deflection_m(const Size& size, double load_n, double working_load_n) noexcept {
    if (!(working_load_n > 0.0)) {
        return size.deflection_m;
    }
    const double load_share = std::max(load_n, 0.0) / working_load_n;
    return std::min(size.deflection_m * load_share, kMaxDeflectionShare * size.section_height_m);
}

double mobility_number(const Size& size, double load_n, const soil::Surface& surface) noexcept {
    if (load_n <= 0.0) {
        return std::numeric_limits<double>::infinity();
    }
    const double diameter_m = 2.0 * size.radius_m;
    return surface.cone_index_pa * size.section_width_m * diameter_m / load_n *
           (1.0 + kDeflectionWeight * size.deflection_m / size.section_height_m) /
           (1.0 + kAspectWeight * size.section_width_m / diameter_m);
}

double slip_ratio(const Params& params, double wheel_surface_speed_m_s,
                  double ground_speed_m_s) noexcept {
    // With wheel and ground moving in opposite directions the raw ratio
    // exceeds 1 in magnitude; that is simply full slip.
    return std::clamp((wheel_surface_speed_m_s - ground_speed_m_s) /
                          reference_speed(params, wheel_surface_speed_m_s, ground_speed_m_s),
                      -kFullSlip, kFullSlip);
}

Traction traction(const Params& params, double wheel_surface_speed_m_s, double ground_speed_m_s,
                  double load_n, const soil::Surface& surface) noexcept {
    return traction(params, footing(params, load_n, surface), wheel_surface_speed_m_s,
                    ground_speed_m_s, load_n, surface);
}

Footing footing(const Params& params, double load_n, const soil::Surface& surface) noexcept {
    const double mobility = mobility_number(params.size, load_n, surface);
    return {.mobility_number = mobility,
            .root_mobility = std::sqrt(mobility),
            .full_bite = load_n > 0.0 ? full_bite(params, load_n, surface) : 0.0};
}

Traction traction(const Params& params, const Footing& footing, double wheel_surface_speed_m_s,
                  double ground_speed_m_s, double load_n, const soil::Surface& surface) noexcept {
    Traction out;
    if (load_n <= 0.0) {
        return out;
    }
    const double reference_m_s = reference_speed(params, wheel_surface_speed_m_s, ground_speed_m_s);
    out.slip_ratio = slip_ratio(params, wheel_surface_speed_m_s, ground_speed_m_s);
    const double s = std::abs(out.slip_ratio);

    const TractionCurve& curve = params.traction;
    const double bite = footing.full_bite;
    out.full_bite = bite;
    const double slip_term = math::exp(-curve.slip_rate * s);
    const double built = 1.0 - slip_term;
    const double kept = 1.0 - surface.spin_fall_off * s * s;
    out.force_n = std::copysign(bite * built * kept * load_n, out.slip_ratio);

    // dμ/d|s| = bite · (slip_rate e^(-slip_rate s) kept - built 2 f s); the
    // slope is per change in slip speed, with the reference speed held. μ is
    // mirrored for braking, so the slope is the same on both sides.
    const double dmu_ds =
        bite * (curve.slip_rate * slip_term * kept - built * 2.0 * surface.spin_fall_off * s);
    out.force_per_slip_speed = std::max(load_n * dmu_ds / reference_m_s, 0.0);

    // The tread's response to its slip speed v (TractionCurve), when it has
    // one: F = F_s k(v), dF/dv = (dF_s/dv) k + F_s (fast - slow) e^(-v/v0) / v0.
    if (curve.slow_spin_grip != 1.0 || curve.fast_spin_grip != 1.0) {
        const double slip_speed_m_s = std::abs(wheel_surface_speed_m_s - ground_speed_m_s);
        const double unscaled_n = out.force_n;
        double share = 0.0;
        double change_n_per_m_s = 0.0;
        if (curve.fall_speed_m_s > 0.0) {
            // The track decides how long and how well the grip holds up
            // spun fast: a loose one lets it fall all the way, quickly; a
            // tough clay spares most of the fall.
            const double spared = std::clamp(
                (surface.spin_hold - soil::kLooseSpinHold) / (1.0 - soil::kLooseSpinHold), 0.0,
                1.0);
            const double fast_spin_grip =
                curve.fast_spin_grip + ((1.0 - curve.fast_spin_grip) * spared);
            // A surface holds at least as loosely as kLooseSpinHold: the
            // fall's length never reaches 0.
            const SpinShare spin = rise_and_fall(
                curve, curve.fall_speed_m_s * std::max(surface.spin_hold, soil::kLooseSpinHold),
                fast_spin_grip, slip_speed_m_s);
            share = spin.share;
            change_n_per_m_s = std::abs(unscaled_n) * spin.per_slip_speed;
        } else {
            const double unspun = math::exp(-slip_speed_m_s / curve.spin_speed_m_s);
            const double change = curve.fast_spin_grip - curve.slow_spin_grip;
            share = curve.slow_spin_grip + change * (1.0 - unspun);
            change_n_per_m_s = std::abs(unscaled_n) * change * unspun / curve.spin_speed_m_s;
        }
        out.force_n = unscaled_n * share;
        out.full_bite = bite * share;
        out.grip_share = share;
        out.force_per_slip_speed =
            std::max(load_n * dmu_ds / reference_m_s * share + change_n_per_m_s, 0.0);
    }
    if (curve.squirm > 0.0 && curve.squirm_speed_m_s > 0.0) {
        // A soft carcass's lugs fold the more the faster they are spun.
        // The slope the solve uses is the product's: the unfolded force's
        // slope less the force times how fast the lugs fold (none once they
        // fold no further, at kMostSquirm).
        const double slip_speed_m_s = std::abs(wheel_surface_speed_m_s - ground_speed_m_s);
        const double speeds_m_s = slip_speed_m_s + curve.squirm_speed_m_s;
        const double folded = 2.0 * curve.squirm * slip_speed_m_s / speeds_m_s;
        const double unfolded = 1.0 - std::min(folded, kMostSquirm);
        const double folding_per_m_s =
            folded < kMostSquirm
                ? 2.0 * curve.squirm * curve.squirm_speed_m_s / (speeds_m_s * speeds_m_s)
                : 0.0;
        out.force_per_slip_speed = std::max(
            out.force_per_slip_speed * unfolded - std::abs(out.force_n) * folding_per_m_s, 0.0);
        out.force_n *= unfolded;
        out.full_bite *= unfolded;
    }
    return out;
}

double driven_rolling_resistance(const Size& size, double load_n, double slip_ratio,
                                 const soil::Surface& surface) noexcept {
    const double mobility = mobility_number(size, load_n, surface);
    return driven_rolling_resistance(
        Footing{.mobility_number = mobility, .root_mobility = std::sqrt(mobility)}, slip_ratio);
}

double driven_rolling_resistance(const Footing& footing, double slip_ratio) noexcept {
    return 1.0 / footing.mobility_number +
           kSlipSinkage * std::abs(slip_ratio) / footing.root_mobility;
}

double thrown_soil_m3_s(const Size& size, double load_n, double slip_ratio,
                        double wheel_surface_speed_m_s, const soil::Surface& surface) noexcept {
    const double mobility = mobility_number(size, load_n, surface);
    return thrown_soil_m3_s(
        size, Footing{.mobility_number = mobility, .root_mobility = std::sqrt(mobility)}, load_n,
        slip_ratio, wheel_surface_speed_m_s);
}

double thrown_soil_m3_s(const Size& size, const Footing& footing, double load_n, double slip_ratio,
                        double wheel_surface_speed_m_s) noexcept {
    if (load_n <= 0.0) {
        return 0.0;
    }
    const double sinkage_m = 2.0 * size.radius_m * driven_rolling_resistance(footing, slip_ratio);
    return size.section_width_m * sinkage_m * std::abs(wheel_surface_speed_m_s);
}

double throw_force_n(double thrown_soil_m3_s, double slip_speed_m_s,
                     double loose_density_kg_m3) noexcept {
    return kThrownShare * loose_density_kg_m3 * std::max(thrown_soil_m3_s, 0.0) * slip_speed_m_s;
}

double towed_rolling_resistance(const Size& size, double load_n,
                                const soil::Surface& surface) noexcept {
    return towed_rolling_resistance(size, load_n, surface, kTireLosses);
}

double towed_rolling_resistance(const Size& size, double load_n, const soil::Surface& surface,
                                double own_losses) noexcept {
    return 1.0 / mobility_number(size, load_n, surface) + own_losses;
}

double load_factor(const TractionCurve& curve, double load_n) noexcept {
    if (curve.load_sensitivity <= 0.0 || load_n <= curve.reference_load_n) {
        return 1.0;
    }
    return 1.0 / (1.0 + curve.load_sensitivity * (load_n / curve.reference_load_n - 1.0));
}

double lug_grip(const TractionCurve& curve, double cone_index_pa) noexcept {
    if (curve.lug_bearing_pa <= 0.0 || cone_index_pa <= curve.lug_bearing_pa) {
        return 1.0;
    }
    return curve.unsunk_lug_grip +
           (1.0 - curve.unsunk_lug_grip) * curve.lug_bearing_pa / cone_index_pa;
}

double dig_depth_m(const Params& params, double depth_m, double slip_speed_m_s,
                   double ground_speed_m_s, double dt_s) noexcept {
    const Digging& digging = params.digging;
    if (digging.rate <= 0.0 && depth_m == 0.0) {
        return 0.0;
    }
    const double ground_m_s = std::abs(ground_speed_m_s);
    const double scooped_m_s =
        digging.rate * std::abs(slip_speed_m_s) * math::exp(-ground_m_s / digging.escape_speed_m_s);
    const double next_m =
        (depth_m + dt_s * scooped_m_s) / (1.0 + dt_s * ground_m_s / params.size.radius_m);
    return std::min(next_m, params.size.section_height_m);
}

double dig_resistance(const Size& size, double depth_m) noexcept {
    if (depth_m <= 0.0) {
        return 0.0;
    }
    // The deflected tire rests on a patch about sqrt(2 r δ) long either side
    // of the axle: it climbs the hole's edge over that length, a slope of
    // depth over it. A rigid wheel (δ = 0) would take the circle's own
    // slope, sqrt(2 h / r); the patch never makes it steeper than that.
    const double half_patch_m = std::sqrt(2.0 * size.radius_m * size.deflection_m);
    const double rigid = std::sqrt(2.0 * depth_m / size.radius_m);
    const double slope = half_patch_m > 0.0 ? std::min(depth_m / half_patch_m, rigid) : rigid;
    return std::min(slope, kMaxDigSlope);
}

double footprint_m2(const Params& params, double load_n) noexcept {
    const Size& size = params.size;
    const double reference_bar = params.pressure.reference_bar;
    // At its reference pressure: a carcass let down softer lays a longer
    // patch, but its lugs fold and squirm in it rather than cut (at_pressure),
    // and a harder one still cuts its bars in as deep.
    const double deflection_m = params.inflation_bar > 0.0 && reference_bar > 0.0
                                    ? size.deflection_m * params.inflation_bar / reference_bar
                                    : size.deflection_m;
    const double patch_m2 =
        size.section_width_m * 2.0 * std::sqrt(2.0 * size.radius_m * deflection_m);
    if (!(reference_bar > 0.0)) {
        return patch_m2;
    }
    return std::min(patch_m2, std::max(load_n, 0.0) / (reference_bar * kPaPerBar));
}

double tread_shear_bite(Tread tread) noexcept {
    switch (tread) {
        case Tread::kFarm:
            return kFarmShearBite;
        case Tread::kCut:
            return kCutShearBite;
        case Tread::kPuller:
            return kPullerShearBite;
        case Tread::kRadial:
            return kRadialShearBite;
    }
    return 0.0;
}

double shear_n(const Params& params, double load_n, const soil::Surface& surface) noexcept {
    return params.traction.shear_bite * surface.cohesion_pa * footprint_m2(params, load_n);
}

double track_grip(const soil::Surface& surface) noexcept {
    return surface.grip_factor *
           (1.0 + kCutShearBite * surface.cohesion_pa * kReferenceFootprint_m2_per_n);
}

double full_bite(const Params& params, double load_n, const soil::Surface& surface) noexcept {
    const TractionCurve& curve = params.traction;
    const double friction =
        curve.limit * load_factor(curve, load_n) * lug_grip(curve, surface.cone_index_pa) *
        (1.0 - math::exp(-curve.mobility_rate * mobility_number(params.size, load_n, surface)));
    // The bars shear the soil's cohesion over the footprint: a pull that
    // does not grow with load, so per unit of load it is largest on a
    // light tire with a long, soft footprint.
    return surface.grip_factor * (friction + shear_n(params, load_n, surface) / load_n);
}

SideGrip side_grip(const Size& size, const Cornering& cornering, double load_n,
                   const soil::Surface& surface, double shear_n) noexcept {
    return side_grip(cornering, Footing{.mobility_number = mobility_number(size, load_n, surface)},
                     load_n, surface, shear_n);
}

SideGrip side_grip(const Cornering& cornering, const Footing& footing, double load_n,
                   const soil::Surface& surface, double shear_n) noexcept {
    if (load_n <= 0.0) {
        return {};
    }
    // The cohesion the bars shear holds the patch sideways too, without
    // growing with the load.
    const double grip_n =
        surface.grip_factor *
        ((1.0 - math::exp(-cornering.mobility_rate * footing.mobility_number)) * load_n +
         std::max(shear_n, 0.0));
    return {
        .stiffness_n_per_m = cornering.stiffness_per_rad * grip_n / cornering.relaxation_length_m,
        .limit_n = cornering.limit * grip_n};
}

SideGrip with_traction(SideGrip grip, double traction_n, double full_bite_n,
                       double slip_ratio) noexcept {
    const double used = full_bite_n > 0.0 ? std::min(std::abs(traction_n) / full_bite_n, 1.0) : 1.0;
    const double sliding = std::min(std::abs(slip_ratio), kFullSlip);
    grip.limit_n *= std::sqrt(1.0 - used * used) * (kFullSlip - sliding);
    return grip;
}

SideGrip with_traction(SideGrip grip, const Traction& traction, double load_n) noexcept {
    // The share is of the grip, how much side force the patch holds before
    // it slides (on top of with_traction's loss to slip); the patch's
    // stiffness, how far it deflects first, is the carcass's and stays.
    grip.limit_n *= traction.grip_share;
    return with_traction(grip, traction.force_n, traction.full_bite * load_n, traction.slip_ratio);
}

double side_force_n(const SideGrip& grip, double deflection_m) noexcept {
    return std::clamp(-grip.stiffness_n_per_m * deflection_m, -grip.limit_n, grip.limit_n);
}

double relax_deflection_m(const SideGrip& grip, const Cornering& cornering, double deflection_m,
                          double lateral_m_s, double rolling_m_s, double min_rolling_m_s,
                          double dt_s) noexcept {
    if (grip.stiffness_n_per_m <= 0.0) {
        // Off the ground: the patch springs back.
        return 0.0;
    }
    const double rolling = std::max(std::abs(rolling_m_s), min_rolling_m_s);
    const double next_m = (deflection_m + dt_s * lateral_m_s) /
                          (1.0 + dt_s * rolling / cornering.relaxation_length_m);
    const double sliding_m = grip.limit_n / grip.stiffness_n_per_m;
    return std::clamp(next_m, -sliding_m, sliding_m);
}

}  // namespace tp::tire
