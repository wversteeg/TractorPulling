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

// The burn drowned by water that does not evaporate.
void read_water(Reading& reading, std::span<const session::LogSample> samples,
                const LogContext& context, const ReadingParams& params) noexcept {
    const Seen drowned = seen(samples, params.launch_m, [&](const session::LogSample& s) {
        return static_cast<double>(s.drowned_share) < params.drowned_share;
    });
    if (drowned.stretch && drowned.total_m >= params.drowned_min_m) {
        add(reading, Sight::kDrowned, *drowned.stretch,
            context.water_adjustable && context.water > kAtTheEnd ? Advice::kLessWater
                                                                  : Advice::kNone);
    }
}

// On methanol: a burn off its best while richer than it, or charge air
// hotter than the engine stands (or a burn off its best while leaner).
// Never both, as they ask for opposite settings: a rich engine that runs
// hot is still too rich, but gets no advice to go leaner, which would heat
// it more.
void read_mixture(Reading& reading, std::span<const session::LogSample> samples,
                  const LogContext& context, const ReadingParams& params) noexcept {
    const Seen rich = seen(samples, params.launch_m, [&](const session::LogSample& s) {
        return static_cast<double>(s.drowned_share) < params.rich_share;
    });
    const Seen hot = seen(samples, params.launch_m, [&](const session::LogSample& s) {
        const bool too_hot = context.heat_limit_k > 0.0 &&
                             static_cast<double>(s.charge_air_k) > context.heat_limit_k;
        const bool past_its_best =
            !context.richer_than_best && static_cast<double>(s.drowned_share) < params.rich_share;
        return too_hot || past_its_best;
    });
    const bool runs_hot = hot.stretch && hot.total_m >= params.lean_min_m;
    if (context.richer_than_best && rich.stretch && rich.total_m >= params.rich_min_m) {
        const bool can_go_leaner =
            context.mixture_adjustable && context.mixture < 1.0 - kAtTheEnd && !runs_hot;
        add(reading, Sight::kTooRich, *rich.stretch,
            can_go_leaner ? Advice::kLeaner : Advice::kNone);
        return;
    }
    if (hot.stretch && runs_hot) {
        add(reading, Sight::kTooLean, *hot.stretch,
            context.mixture_adjustable && context.mixture > kAtTheEnd ? Advice::kRicher
                                                                      : Advice::kNone);
    }
}

}  // namespace

std::optional<ReadingError> validate(const ReadingParams& p) noexcept {
    const std::array values = {p.launch_m,
                               p.bog_speed_share,
                               p.bog_min_m,
                               p.drowned_share,
                               p.drowned_min_m,
                               p.rich_share,
                               p.rich_min_m,
                               p.lean_min_m,
                               p.governor_speed_share,
                               p.governor_pull_share,
                               p.governor_min_m};
    if (!std::ranges::all_of(values, [](double v) { return std::isfinite(v); })) {
        return ReadingError::kNotFinite;
    }
    if (!share_valid(p.bog_speed_share) || !share_valid(p.drowned_share) ||
        !share_valid(p.rich_share) || !share_valid(p.governor_speed_share) ||
        !share_valid(p.governor_pull_share)) {
        return ReadingError::kShareInvalid;
    }
    if (p.launch_m < 0.0 || p.bog_min_m <= 0.0 || p.drowned_min_m <= 0.0 || p.rich_min_m <= 0.0 ||
        p.lean_min_m <= 0.0 || p.governor_min_m <= 0.0) {
        return ReadingError::kDistanceInvalid;
    }
    if (p.bog_speed_share >= p.governor_speed_share) {
        return ReadingError::kBogNotBelowGovernor;
    }
    return std::nullopt;
}

LogContext log_context(const engine::Params& engine, const vehicle::Tuning& tuning) noexcept {
    const engine::ChargeAir air = engine.charge_air.value_or(engine::ChargeAir{});
    const bool adjustable = air.methanol && engine.settings.leanest_fuel_per_air > 0.0;
    return {
        .rated_omega_rad_s = engine.rated_omega_rad_s,
        .torque_peak_omega_rad_s = engine::torque_peak_omega_rad_s(engine),
        .fuel_curve_adjustable = engine.settings.fuel_curve_tilt > 0.0,
        .fuel_curve = tuning.fuel_curve,
        .water_adjustable = engine.charge_air.has_value() && engine.settings.water_max_kg_s > 0.0,
        .water = tuning.water,
        .methanol = air.methanol.has_value(),
        .mixture_adjustable = adjustable,
        .mixture = tuning.mixture,
        .richer_than_best =
            air.methanol && air.methanol->fuel_per_air > air.methanol->best_fuel_per_air,
        .heat_limit_k = engine.durability ? engine.durability->heat_limit_k : 0.0};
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
    if (context.methanol) {
        read_mixture(out, samples, context, params);
    } else {
        read_water(out, samples, context, params);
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
