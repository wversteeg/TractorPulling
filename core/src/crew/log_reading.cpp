#include "tp/core/crew/log_reading.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

namespace tp::crew {

namespace {

// A setting within this of its end is at it (vehicle::Tuning's shares).
constexpr double kAtTheEnd = 1e-6;

bool share_valid(double share) noexcept {
    return share > 0.0 && share <= 1.0;
}

// Where something holds beyond the launch: over how many metres pulled in
// all, and the stretch from the first to the last metre of it [m]. Summed
// rather than the longest unbroken run, as a driver working the clutch
// breaks a bog into pieces as the revs recover and fall again.
struct Stretch {
    double from_m = 0.0;
    double to_m = 0.0;
};

struct Seen {
    double total_m = 0.0;
    std::optional<Stretch> stretch;
};

template <typename Holds>
Seen seen(std::span<const session::LogSample> samples, double launch_m, Holds holds) noexcept {
    Seen out;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        const session::LogSample& s = samples[i];
        const auto pulled_m = static_cast<double>(s.pulled_m);
        if (pulled_m <= launch_m || !holds(s)) {
            continue;
        }
        // Only the part beyond the launch, where the step crosses it.
        out.total_m += pulled_m - std::max(static_cast<double>(samples[i - 1].pulled_m), launch_m);
        if (!out.stretch) {
            out.stretch = Stretch{.from_m = pulled_m, .to_m = pulled_m};
        }
        out.stretch->to_m = pulled_m;
    }
    return out;
}

Advice bog_advice(const LogContext& context) noexcept {
    return context.fuel_curve_adjustable && context.fuel_curve > -1.0 + kAtTheEnd
               ? Advice::kFuelCurveLowEnd
               : Advice::kLowerGear;
}

Advice governor_advice(const LogContext& context) noexcept {
    return context.fuel_curve_adjustable && context.fuel_curve < 1.0 - kAtTheEnd
               ? Advice::kFuelCurveTopEnd
               : Advice::kNone;
}

void add(Reading& reading, Sight sight, const Stretch& stretch, Advice advice) noexcept {
    reading.marks.at(reading.count++) =
        Mark{.sight = sight, .from_m = stretch.from_m, .to_m = stretch.to_m, .advice = advice};
}

}  // namespace

std::optional<ReadingError> validate(const ReadingParams& p) noexcept {
    const std::array values = {
        p.launch_m,      p.bog_speed_share,      p.bog_min_m,           p.drowned_share,
        p.drowned_min_m, p.governor_speed_share, p.governor_pull_share, p.governor_min_m};
    if (!std::ranges::all_of(values, [](double v) { return std::isfinite(v); })) {
        return ReadingError::kNotFinite;
    }
    if (!share_valid(p.bog_speed_share) || !share_valid(p.drowned_share) ||
        !share_valid(p.governor_speed_share) || !share_valid(p.governor_pull_share)) {
        return ReadingError::kShareInvalid;
    }
    if (p.launch_m < 0.0 || p.bog_min_m <= 0.0 || p.drowned_min_m <= 0.0 ||
        p.governor_min_m <= 0.0) {
        return ReadingError::kDistanceInvalid;
    }
    if (p.bog_speed_share >= p.governor_speed_share) {
        return ReadingError::kBogNotBelowGovernor;
    }
    return std::nullopt;
}

LogContext log_context(const engine::Params& engine, const vehicle::Tuning& tuning) noexcept {
    return {
        .rated_omega_rad_s = engine.rated_omega_rad_s,
        .torque_peak_omega_rad_s = engine::torque_peak_omega_rad_s(engine),
        .fuel_curve_adjustable = engine.settings.fuel_curve_tilt > 0.0,
        .fuel_curve = tuning.fuel_curve,
        .water_adjustable = engine.charge_air.has_value() && engine.settings.water_max_kg_s > 0.0,
        .water = tuning.water};
}

Reading read_log(std::span<const session::LogSample> samples, const LogContext& context,
                 const ReadingParams& params) noexcept {
    Reading out;
    if (samples.size() < 2 || !(context.rated_omega_rad_s > 0.0)) {
        return out;
    }
    const double below_rated_rad_s = params.bog_speed_share * context.rated_omega_rad_s;
    const double bog_rad_s = context.torque_peak_omega_rad_s > 0.0
                                 ? std::min(below_rated_rad_s, context.torque_peak_omega_rad_s)
                                 : below_rated_rad_s;
    const Seen bog = seen(samples, params.launch_m, [&](const session::LogSample& s) {
        return static_cast<double>(s.engine_omega_rad_s) < bog_rad_s;
    });
    if (bog.stretch && bog.total_m >= params.bog_min_m) {
        add(out, Sight::kBog, *bog.stretch, bog_advice(context));
    }
    const Seen drowned = seen(samples, params.launch_m, [&](const session::LogSample& s) {
        return static_cast<double>(s.drowned_share) < params.drowned_share;
    });
    if (drowned.stretch && drowned.total_m >= params.drowned_min_m) {
        add(out, Sight::kDrowned, *drowned.stretch,
            context.water_adjustable && context.water > kAtTheEnd ? Advice::kLessWater
                                                                  : Advice::kNone);
    }
    // At the governor for most of the pull beyond the launch.
    const double governor_rad_s = params.governor_speed_share * context.rated_omega_rad_s;
    const Seen pulled =
        seen(samples, params.launch_m, [](const session::LogSample&) { return true; });
    const Seen governed = seen(samples, params.launch_m, [&](const session::LogSample& s) {
        return static_cast<double>(s.engine_omega_rad_s) >= governor_rad_s;
    });
    if (pulled.stretch && pulled.total_m >= params.governor_min_m &&
        governed.total_m >= params.governor_pull_share * pulled.total_m) {
        add(out, Sight::kAtTheGovernor, *pulled.stretch, governor_advice(context));
    }
    // At most kMaxMarks: by insertion, in the order of where they start.
    for (std::size_t i = 1; i < out.count; ++i) {
        for (std::size_t j = i; j > 0 && out.marks.at(j - 1).from_m > out.marks.at(j).from_m; --j) {
            std::swap(out.marks.at(j - 1), out.marks.at(j));
        }
    }
    return out;
}

}  // namespace tp::crew
