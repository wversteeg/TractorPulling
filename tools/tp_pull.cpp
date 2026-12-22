// Headless simulation runner. Commands:
//
//   tp_pull engine-dyno <engine.toml> [-o <out.csv>]
//   tp_pull pull <tractor.toml> [--gear N] [--resistance-kn F] [--dump]
//                [--steer-deg A] [--brake-left P] [--brake-right P]
//                [--ballast B] [--pressure BAR] [--hitch M] [--fuel-curve C]
//                [--boost BAR] [--water G] [--map M] [-o <out.csv>]
//   tp_pull run <tractor.toml> <sled.toml> <track.toml> [--gear N] [--dump]
//               [--steer-deg A] [--brake-left P] [--brake-right P]
//               [--easy <easy.toml> | --pro <pro.toml>] [--stick S] [--hash]
//               [--ballast B] [--pressure BAR] [--hitch M] [--downshift S]
//               [--launch-hold S] [--feather F] [--start-y M] [--log <log.csv>]
//               [--fuel-curve C] [--boost BAR] [--water G] [--map M]
//               [--wear W --break-draw D] [-o <out.csv>]
//   tp_pull compare-tracks <tractor.toml> <sled.toml> <track.toml>...
//                          [--gear N] [--dump] [--ballast B] [--pressure BAR]
//                          [--hitch M] [--fuel-curve C] [--boost BAR] [--water G]
//                          [--map M]
//   tp_pull event <event.toml> [--seed N] [--hash]
//   tp_pull season <season.toml> [--seed N]
//   tp_pull career <career.toml> [--seed N] [--class NAME [--money EUR]]
//   tp_pull check <tractor.toml> <class.toml>
//
// engine-dyno runs the engine alone on a virtual dynamometer: idle, rev up,
// then a slowly rising load until the engine stalls.
//
// pull drives the whole tractor: idle in neutral, select the gear with the
// clutch pressed, rev up, slip the clutch in over 3 s or, with --dump, drop
// it, and pull at full throttle until 100 m, a stall or 30 s, against a
// constant drawbar force: a test stand for the tractor. --steer-deg holds
// the front wheels at that angle (positive left) from the launch, and
// --brake-left and --brake-right press that side's brake pedal (0 to 1).
//
// run drives the same way against a sled on its chain, by the track's rules:
// the run ends at the sled's first stop or with a full pull, and every full
// pull is followed by a pull-off on a heavier sled. It prints each result.
// With --easy the driver uses the easy layout instead: the gear and full
// throttle, the steering control held at --stick (-1 right to 1 left) from
// the launch, and the clutch assist working the clutch. With --pro the
// pedals are as above, but the steering goes through the pro layout's dead
// zone and rate, as the game's pro layout steers: --steer-deg is then the
// angle the steering control asks for, before the dead zone (a small angle
// steers straight), and --stick holds the control itself instead.
// --launch-hold S lets the clutch in as the events' drivers do: eased back
// while the engine is below S of its rated speed, for up to 8 s.
// --feather F (with --launch-hold) works the held clutch smoothly within F
// of the rated speed about the hold, as the Supersport's drivers do.
//
// --start-y puts the sled (and the tractor in line with it) M metres to the
// left of the lane's middle at the start (negative to the right), as far as
// the lane allows (run::max_start_offset_m).
//
// --log writes each pull's data log (session::PullLog): a row every 50 ms
// of the pull from the green flag and one where it ended, in the units the
// game's log screen shows (km/h, rpm, hp, bar, kN, degrees).
//
// --hash prints each run's state hash at its end, to compare with another
// front end playing the same inputs (the Godot extension's headless test).
//
// --ballast, --pressure and --hitch tune the tractor first
// (vehicle::Tuning): its ballast moved to B (0 rearmost, 1 foremost), its
// rear tires at BAR and its adjustable pulling hitch at M metres; and the
// engine's settings (engine::SettingRanges): --fuel-curve C (-1 low end to
// 1 top end), --boost BAR (the wastegate's cap), --water G (the pump's
// flow at full boost, g/s) and --map M (an engine's custom map, 0 soft to
// 1 the sharpest).
//
// Both write one CSV row every 10 ms so curves can be plotted and checked
// for plausibility.
//
// compare-tracks runs the same tractor, sled and driving on several tracks
// and prints one line per track: its surface at the start line, the day's
// push-down and how far the run got.
//
// event runs one class at an event: a seeded field and running order, test
// pulls and the sled operator's changes, test pullers keeping or re-pulling,
// qualifying and pull-offs. It prints every pull and the standings, and with
// --hash a hash over the exact bits of every pull (field::log_hash).
//
// season plays a season: the same field at every event, each on its own
// track, with points per place. It prints each event's top four and the
// championship.
//
// check compares a tractor with a pulling class's rules and exits non-zero
// if it may not compete.

#include "tp/core/controls/controls.hpp"
#include "tp/core/driveline/driveline.hpp"
#include "tp/core/driver/driver.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/event/event.hpp"
#include "tp/core/field/field.hpp"
#include "tp/core/field/live_season.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/garage/garage.hpp"
#include "tp/core/math/random.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/rules/class_rules.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/season/season.hpp"
#include "tp/core/session/inspect.hpp"
#include "tp/core/session/session.hpp"
#include "tp/core/sled/sled.hpp"
#include "tp/core/soil/soil.hpp"
#include "tp/core/time/fixed_step_clock.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/core/units/conversions.hpp"
#include "tp/core/vehicle/tuning.hpp"
#include "tp/core/vehicle/vehicle.hpp"
#include "tp/data/career/career_loader.hpp"
#include "tp/data/career/career_sim.hpp"
#include "tp/data/controls/controls_loader.hpp"
#include "tp/data/engine/engine_loader.hpp"
#include "tp/data/event/event_loader.hpp"
#include "tp/data/garage/career_names.hpp"
#include "tp/data/rules/class_rules_loader.hpp"
#include "tp/data/season/season_loader.hpp"
#include "tp/data/session/run_setup.hpp"
#include "tp/data/sled/sled_loader.hpp"
#include "tp/data/track/track_loader.hpp"
#include "tp/data/vehicle/tractor_loader.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <ios>
#include <iostream>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <vector>

#include "parse_number.hpp"

namespace {

using tp::units::deg_to_rad;
using tp::units::rad_s_to_rpm;
using tp::units::rad_to_deg;

constexpr double kDt_s = 0.001;
constexpr int kStepsPerRow = 10;
constexpr double kWattsPerKilowatt = 1000.0;
constexpr double kJoulesPerKilojoule = 1000.0;
constexpr double kNewtonsPerKilonewton = 1000.0;
constexpr double kPercent = 100.0;
constexpr double kGramsPerKilogram = 1000.0;
// The constant-force pull runs on the reference track's soil: moist, rolled
// clay and sand (data/tracks/ideal_clay_sand.toml).
constexpr tp::soil::Composition kReferenceSoil{
    .clay_fraction = 0.5, .moisture = 0.14, .compaction = 0.8};

// --- engine-dyno ------------------------------------------------------------

constexpr double kDynoIdleEnd_s = 1.0;
constexpr double kDynoThrottleRampEnd_s = 2.0;
constexpr double kDynoLoadStart_s = 5.0;
constexpr double kDynoLoadRate_nm_per_s = 25.0;
constexpr double kDynoMaxDuration_s = 30.0;

tp::engine::Input dyno_input(double t_s) {
    const double throttle =
        std::clamp((t_s - kDynoIdleEnd_s) / (kDynoThrottleRampEnd_s - kDynoIdleEnd_s), 0.0, 1.0);
    const double load_nm = std::max(0.0, (t_s - kDynoLoadStart_s) * kDynoLoadRate_nm_per_s);
    return {.throttle = throttle, .load_torque_nm = load_nm};
}

int engine_dyno(const tp::engine::Params& params, std::ostream& csv) {
    csv << "time_s,throttle,load_nm,rpm,fuel,boost,combustion_torque_nm,shaft_power_kw\n";

    tp::engine::State state = tp::engine::initial_state(params);
    double peak_power_kw = 0.0;
    double peak_power_rpm = 0.0;
    double stall_load_nm = 0.0;
    double t_s = 0.0;
    for (int i = 0; t_s < kDynoMaxDuration_s; ++i) {
        t_s = i * kDt_s;
        const tp::engine::Input input = dyno_input(t_s);
        const tp::engine::Output out = tp::engine::step(state, params, input, kDt_s);

        const double rpm = rad_s_to_rpm(state.omega_rad_s);
        const double power_kw = input.load_torque_nm * state.omega_rad_s / kWattsPerKilowatt;
        if (power_kw > peak_power_kw) {
            peak_power_kw = power_kw;
            peak_power_rpm = rpm;
        }
        if (i % kStepsPerRow == 0) {
            csv << t_s << ',' << input.throttle << ',' << input.load_torque_nm << ',' << rpm << ','
                << out.fuel << ',' << state.boost << ',' << out.combustion_torque_nm << ','
                << power_kw << '\n';
        }
        if (!state.running) {
            stall_load_nm = input.load_torque_nm;
            break;
        }
    }

    std::cerr << "peak shaft power " << peak_power_kw << " kW at " << peak_power_rpm << " rpm\n";
    if (state.running) {
        std::cerr << "no stall within " << kDynoMaxDuration_s << " s\n";
    } else {
        std::cerr << "stalled at " << t_s << " s under " << stall_load_nm << " N·m\n";
    }
    return EXIT_SUCCESS;
}

// --- pull -------------------------------------------------------------------

constexpr double kMetersPerSecondToKmh = 3.6;
constexpr double kTrackLength_m = 100.0;

constexpr double kPullSelectGear_s = 0.5;
constexpr double kPullRevUpEnd_s = 3.0;
constexpr double kPullSlipIn_s = 3.0;
// The longest a --launch-hold launch is held, as the events' drivers do.
constexpr double kPullLaunchHoldMax_s = 8.0;
constexpr double kPullMaxDuration_s = 30.0;

struct PullOptions {
    int gear = 4;
    double resistance_n = 8000.0;
    bool dump = false;
    double steering_rad = 0.0;
    double brake_left = 0.0;
    double brake_right = 0.0;
    /// The easy layout instead of the pedals above, and its steering
    /// control's position.
    std::optional<tp::controls::EasyParams> easy;
    /// The steering control held from the launch (-1 right to 1 left): the
    /// easy layout's, or with --pro the pro layout's instead of steering_rad.
    std::optional<double> stick;
    /// The pro layout's steering shaping; without it the steering is taken
    /// as it is.
    std::optional<tp::controls::ProParams> pro;
    /// Print each run's state hash, to compare with another front end
    /// (the Godot extension's test).
    bool print_hash = false;
    /// The tractor's tuning (vehicle::Tuning) where given: the ballast's
    /// position (0 rearmost, 1 foremost) and the rear tires' pressure [bar].
    std::optional<double> ballast_position;
    std::optional<double> rear_pressure_bar;
    /// The adjustable pulling hitch's height [m].
    std::optional<double> hitch_height_m;
    /// The engine's settings: the fuel curve (-1 to 1), the wastegate's cap
    /// [bar] and the water pump's flow [g/s].
    std::optional<double> fuel_curve;
    std::optional<double> boost_cap_bar;
    std::optional<double> water_g_s;
    /// The custom map, 0 (soft) to 1 (the sharpest).
    std::optional<double> map;
    /// The mixture on methanol, 0 (the engine's own, rich) to 1 (its
    /// leanest).
    std::optional<double> mixture;
    /// run: shift down under load (the gearbox's powershift step, the
    /// clutch in) once the sled pulls the engine below this share of its
    /// rated speed, after the launch; as the scripted pullers do.
    std::optional<double> downshift_share;
    /// --launch-hold: the clutch eased back while the engine is below this
    /// share of its rated speed, as the events' drivers launch.
    std::optional<double> launch_hold_share;
    /// --feather: with --launch-hold, the held clutch worked smoothly within
    /// this share of the rated speed about the hold (driver::Plan).
    std::optional<double> launch_feather_share;
    /// run: where the sled starts across the lane, to the left of the
    /// middle [m].
    double start_y_m = 0.0;
    /// run --break-draw: the engine may break in the pull as at an event
    /// (run::Breakdown), from --wear (0 to 1, default fresh) with this
    /// draw (0 to 1): a saved counting pull's (its setup's "breakdown").
    std::optional<double> break_draw;
    double wear_before = 0.0;
    /// run --log: each pull's data log (session::PullLog), as the game's
    /// log screen shows it, written here as CSV rows tagged with the round.
    std::ostream* log = nullptr;
};

// The tractor with `tuning` and the engine as --fuel-curve, --boost,
// --water, --map and --mixture set it; nothing (with a message) for a setting outside its range
// or one the engine does not have.
std::optional<tp::vehicle::Params> tune_engine(const tp::vehicle::Params& tractor,
                                               const PullOptions& options,
                                               tp::vehicle::Tuning tuning) {
    const tp::engine::Params& engine = tractor.engine;
    const tp::engine::SettingRanges& ranges = engine.settings;
    if (options.fuel_curve) {
        if (ranges.fuel_curve_tilt <= 0.0) {
            std::cerr << "--fuel-curve: this engine's fuel curve is fixed\n";
            return std::nullopt;
        }
        tuning.fuel_curve = *options.fuel_curve;
    }
    if (options.boost_cap_bar) {
        const double full_bar = tp::units::pa_to_bar(engine.full_boost_pressure_pa);
        const double low_bar = full_bar * (1.0 - ranges.wastegate_range);
        if (ranges.wastegate_range <= 0.0) {
            std::cerr << "--boost: this engine has no adjustable wastegate\n";
            return std::nullopt;
        }
        if (*options.boost_cap_bar < low_bar || *options.boost_cap_bar > full_bar) {
            std::cerr << "--boost: must be " << low_bar << " to " << full_bar
                      << " bar on this turbo\n";
            return std::nullopt;
        }
        // The share of the wastegate's range the cap takes off (Tuning::wastegate).
        tuning.wastegate = (1.0 - (*options.boost_cap_bar / full_bar)) / ranges.wastegate_range;
    }
    if (options.water_g_s) {
        const double max_g_s = ranges.water_max_kg_s * kGramsPerKilogram;
        if (max_g_s <= 0.0) {
            std::cerr << "--water: this engine's water pump is fixed\n";
            return std::nullopt;
        }
        const double own_g_s =
            engine.charge_air.value_or(tp::engine::ChargeAir{}).water_kg_s * kGramsPerKilogram;
        if (*options.water_g_s < own_g_s || *options.water_g_s > max_g_s) {
            std::cerr << "--water: must be " << own_g_s << " to " << max_g_s
                      << " g/s on this pump\n";
            return std::nullopt;
        }
        // From the engine's own flow to the pump's most (Tuning::water).
        tuning.water =
            max_g_s > own_g_s ? (*options.water_g_s - own_g_s) / (max_g_s - own_g_s) : 0.0;
    }
    if (options.map) {
        if (ranges.map_torque_gain <= 0.0) {
            std::cerr << "--map: this engine has no custom map\n";
            return std::nullopt;
        }
        tuning.map = *options.map;
    }
    if (options.mixture) {
        if (ranges.leanest_fuel_per_air <= 0.0) {
            std::cerr << "--mixture: this engine has no mixture to set\n";
            return std::nullopt;
        }
        tuning.mixture = *options.mixture;
    }
    return tp::vehicle::tuned(tractor, tuning);
}

// The tractor as --ballast, --pressure and --hitch tune it; nothing (with a message)
// for a setting outside its range or one the tractor does not have.
std::optional<tp::vehicle::Params> tune(const tp::vehicle::Params& tractor,
                                        const PullOptions& options) {
    tp::vehicle::Tuning tuning = tp::vehicle::as_built(tractor);
    if (options.ballast_position) {
        if (tractor.chassis.ballast.mass_kg <= 0.0) {
            std::cerr << "--ballast: this tractor has no ballast to move\n";
            return std::nullopt;
        }
        tuning.ballast_position = *options.ballast_position;
    }
    if (options.rear_pressure_bar) {
        const tp::tire::Pressure& pressure = tractor.rear_tire.pressure;
        if (pressure.reference_bar <= 0.0) {
            std::cerr << "--pressure: this tractor's rear tires have no pressure to set\n";
            return std::nullopt;
        }
        if (*options.rear_pressure_bar < pressure.min_bar ||
            *options.rear_pressure_bar > pressure.max_bar) {
            std::cerr << "--pressure: must be " << pressure.min_bar << " to " << pressure.max_bar
                      << " bar for these tires\n";
            return std::nullopt;
        }
        tuning.rear_tire_pressure_bar = *options.rear_pressure_bar;
    }
    if (options.hitch_height_m) {
        const tp::chassis::Params& chassis = tractor.chassis;
        if (chassis.hitch_min_height_m <= 0.0) {
            std::cerr << "--hitch: this tractor's hitch is fixed\n";
            return std::nullopt;
        }
        if (*options.hitch_height_m < chassis.hitch_min_height_m ||
            *options.hitch_height_m > chassis.hitch_height_m) {
            std::cerr << "--hitch: must be " << chassis.hitch_min_height_m << " to "
                      << chassis.hitch_height_m << " m on this tractor\n";
            return std::nullopt;
        }
        tuning.hitch_height_m = *options.hitch_height_m;
    }
    return tune_engine(tractor, options, tuning);
}

tp::vehicle::Input pull_input(double t_s, const PullOptions& options) {
    tp::vehicle::Input input{.throttle = 1.0, .clutch_pedal = 1.0, .gear = options.gear};
    if (t_s < kPullSelectGear_s) {
        return {.throttle = 0.0, .clutch_pedal = 1.0, .gear = tp::driveline::kNeutral};
    }
    if (t_s >= kPullRevUpEnd_s) {
        input.clutch_pedal =
            options.dump ? 0.0
                         : std::clamp(1.0 - (t_s - kPullRevUpEnd_s) / kPullSlipIn_s, 0.0, 1.0);
        input.steering_rad = options.steering_rad;
        input.brake_left = options.brake_left;
        input.brake_right = options.brake_right;
    }
    return input;
}

// The easy driver: the gear and full throttle at once, the steering
// control from the launch; the assist does the rest.
tp::controls::EasyInput easy_script(double t_s, const PullOptions& options) {
    if (t_s < kPullSelectGear_s) {
        return {};
    }
    return {.throttle = 1.0,
            .gear = options.gear,
            .steering = t_s >= kPullRevUpEnd_s ? options.stick.value_or(0.0) : 0.0};
}

int pull(const tp::vehicle::Model& model, const PullOptions& options, std::ostream& csv) {
    csv << "time_s,pedal,gear,engine_rpm,axle_rpm,speed_kmh,distance_m,slip_ratio,"
           "tire_force_kn,rear_load_kn,front_load_kn,wheelie_bar_load_kn,pitch_deg,"
           "clutch_torque_nm,clutch_slip_power_kw,locked,boost,lateral_m,heading_deg,"
           "front_side_force_kn,rear_side_force_kn,left_wheel_rpm,right_wheel_rpm,"
           "left_brake_nm,right_brake_nm\n";

    tp::vehicle::State state = tp::vehicle::initial_state(model);
    double max_slip = 0.0;
    double dissipated_j = 0.0;
    bool front_lifted = false;
    bool on_wheelie_bar = false;
    double max_pitch_rad = 0.0;
    const tp::soil::Surface surface = tp::soil::surface(kReferenceSoil);
    const tp::vehicle::Ground ground = tp::vehicle::even(surface);
    double t_s = 0.0;
    for (int i = 0; t_s < kPullMaxDuration_s; ++i) {
        t_s = i * kDt_s;
        const tp::vehicle::Input input = pull_input(t_s, options);
        const tp::vehicle::Output out =
            tp::vehicle::step(state, model, input, ground, {.pull_n = options.resistance_n}, kDt_s);
        if (out.shift_refused) {
            std::cerr << "cannot select gear " << options.gear << '\n';
            return EXIT_FAILURE;
        }
        if (t_s >= kPullRevUpEnd_s) {
            max_slip = std::max(max_slip, out.slip_ratio);
        }
        front_lifted = front_lifted || out.axle_loads.front_lifted;
        on_wheelie_bar = on_wheelie_bar || out.axle_loads.wheelie_bar_n > 0.0;
        max_pitch_rad = std::max(max_pitch_rad, state.chassis.pitch_rad);
        dissipated_j += out.clutch_slip_power_w * kDt_s;

        if (i % kStepsPerRow == 0) {
            csv << t_s << ',' << input.clutch_pedal << ',' << state.driveline.gear << ','
                << rad_s_to_rpm(state.engine.omega_rad_s) << ','
                << rad_s_to_rpm(state.driveline.output_omega_rad_s) << ','
                << state.chassis.velocity_m_s * kMetersPerSecondToKmh << ','
                << state.chassis.position_m << ',' << out.slip_ratio << ','
                << out.tire_force_n / kNewtonsPerKilonewton << ','
                << out.axle_loads.rear_n / kNewtonsPerKilonewton << ','
                << out.axle_loads.front_n / kNewtonsPerKilonewton << ','
                << out.axle_loads.wheelie_bar_n / kNewtonsPerKilonewton << ','
                << rad_to_deg(state.chassis.pitch_rad) << ',' << out.clutch_torque_nm << ','
                << out.clutch_slip_power_w / kWattsPerKilowatt << ','
                << (state.clutch.locked ? 1 : 0) << ',' << state.engine.boost << ','
                << state.chassis.lateral_position_m << ',' << rad_to_deg(state.chassis.heading_rad)
                << ',' << out.front_side_force_n / kNewtonsPerKilonewton << ','
                << out.rear_side_force_n / kNewtonsPerKilonewton << ','
                << rad_s_to_rpm(state.driveline.output_omega_rad_s - state.differential_rad_s)
                << ','
                << rad_s_to_rpm(state.driveline.output_omega_rad_s + state.differential_rad_s)
                << ',' << out.rear_left.brake_torque_nm << ',' << out.rear_right.brake_torque_nm
                << '\n';
        }
        if (!state.engine.running || state.chassis.position_m >= kTrackLength_m) {
            break;
        }
    }

    std::cerr << "gear " << options.gear << ", " << options.resistance_n / kNewtonsPerKilonewton
              << " kN, " << (options.dump ? "dumped" : "slipped in") << ": ";
    if (state.chassis.position_m >= kTrackLength_m) {
        std::cerr << "full pull, " << kTrackLength_m << " m in " << t_s << " s";
    } else if (!state.engine.running) {
        std::cerr << "engine stalled after " << state.chassis.position_m << " m";
    } else {
        std::cerr << state.chassis.position_m << " m after " << t_s << " s at "
                  << state.chassis.velocity_m_s * kMetersPerSecondToKmh << " km/h";
    }
    std::cerr << "; peak wheel slip " << max_slip * kPercent << " %; peak pitch "
              << rad_to_deg(max_pitch_rad) << "°" << (front_lifted ? ", front lifted" : "")
              << (on_wheelie_bar ? ", on the wheelie bar" : "") << "; heat into the clutch "
              << dissipated_j / kJoulesPerKilojoule << " kJ";
    if (options.steering_rad != 0.0 || options.brake_left != 0.0 || options.brake_right != 0.0) {
        std::cerr << "; ended " << state.chassis.lateral_position_m << " m to the left, heading "
                  << rad_to_deg(state.chassis.heading_rad) << "°";
    }
    std::cerr << '\n';
    return EXIT_SUCCESS;
}

// --- run --------------------------------------------------------------------

// A 64-bit hash in hex.
constexpr int kHashHexDigits = 16;

// Pull-offs after full pulls before the tool gives up making the sled heavier.
constexpr int kMaxPullOffs = 10;

std::string_view describe(tp::run::Ending ending) {
    switch (ending) {
        case tp::run::Ending::kFullPull:
            return "full pull";
        case tp::run::Ending::kStalled:
            return "engine stalled";
        case tp::run::Ending::kSpunOut:
            return "wheels spun out";
        case tp::run::Ending::kStopped:
            return "stopped";
        case tp::run::Ending::kTimedOut:
            return "timed out";
        case tp::run::Ending::kOutOfBounds:
            return "out of bounds: a tire touched the chalk line";
        case tp::run::Ending::kEngineBroke:
            return "engine broke: rolled out";
    }
    return "?";
}

// The run's driver as the game's controls: the scripted pedals, or the easy
// layout's script. The front wheel angle becomes a share of the steering's
// range.
tp::session::Controls run_controls(double t_s, const PullOptions& options,
                                   const tp::vehicle::Params& tractor) {
    if (options.easy) {
        const tp::controls::EasyInput easy = easy_script(t_s, options);
        return {.throttle = easy.throttle, .gear = easy.gear, .steering = easy.steering};
    }
    const tp::vehicle::Input input = pull_input(t_s, options);
    // The front wheel angle as a share of the steering's range, or the held
    // control from the launch.
    double steering = input.steering_rad / tractor.steering.max_angle_rad;
    if (options.stick && t_s >= kPullRevUpEnd_s) {
        steering = *options.stick;
    }
    return {.throttle = input.throttle,
            .clutch_pedal = input.clutch_pedal,
            .gear = input.gear,
            .steering = steering,
            .brake_left = input.brake_left,
            .brake_right = input.brake_right};
}

// A run of `tractor` on the class's sled at `track` (data::run_setup), after
// `pull_offs` pull-offs, driven as `options` say.
tp::session::Setup driven_setup(const tp::vehicle::Params& tractor,
                                const tp::sled::Params& class_sled, const tp::data::Track& track,
                                const PullOptions& options, int pull_offs) {
    tp::session::Setup setup = tp::data::run_setup(tractor, class_sled, track, pull_offs);
    if (options.easy) {
        setup.layout = tp::session::Layout::kEasy;
        setup.easy = *options.easy;
    }
    if (options.pro) {
        setup.pro = *options.pro;
    }
    setup.start_y_m = options.start_y_m;
    if (options.break_draw) {
        setup.breakdown =
            tp::run::Breakdown{.wear_before = options.wear_before, .draw = *options.break_draw};
    }
    return setup;
}

// How a run ended, and the session's state hash at its end.
struct RunOutcome {
    tp::run::Result result;
    std::uint64_t hash = 0;
};

// The data log's CSV header and rows, in the units the game's log screen
// shows.
void write_log_header(std::ostream& log) {
    log << "round,time_s,distance_m,ground_kmh,wheel_kmh,slip_pct,engine_rpm,engine_hp,boost_bar,"
           "stage_1_bar,stage_2_bar,stage_3_bar,"
           "charge_air_c,burn_pct,"
           "chain_kn,drawbar_hp,front_load_kn,rear_load_kn,wheelie_bar_kn,pitch_deg,throttle,"
           "clutch_pedal,gear,pull_wear_pct\n";
}

void write_log(const tp::session::PullLog& pull_log, int round, std::ostream& log) {
    // The log's floats widened for the sums.
    const auto d = [](float value) { return static_cast<double>(value); };
    for (const tp::session::LogSample& s : pull_log.samples()) {
        log << round << ',' << s.time_s << ',' << s.pulled_m << ','
            << d(s.ground_speed_m_s) * kMetersPerSecondToKmh << ','
            << d(s.wheel_speed_m_s) * kMetersPerSecondToKmh << ',' << d(s.slip_ratio) * kPercent
            << ',' << rad_s_to_rpm(d(s.engine_omega_rad_s)) << ','
            << tp::units::w_to_metric_hp(d(s.engine_power_w)) << ','
            << tp::units::pa_to_bar(d(s.boost_pa)) << ',' << tp::units::pa_to_bar(d(s.stage_pa[0]))
            << ',' << tp::units::pa_to_bar(d(s.stage_pa[1])) << ','
            << tp::units::pa_to_bar(d(s.stage_pa[2])) << ','
            << (s.charge_air_k > 0.0F ? d(s.charge_air_k) - tp::units::kZeroCelsius_k : 0.0) << ','
            << d(s.drowned_share) * kPercent << ',' << d(s.chain_tension_n) / kNewtonsPerKilonewton
            << ',' << tp::units::w_to_metric_hp(d(s.drawbar_power_w)) << ','
            << d(s.front_axle_load_n) / kNewtonsPerKilonewton << ','
            << d(s.rear_axle_load_n) / kNewtonsPerKilonewton << ','
            << d(s.wheelie_bar_load_n) / kNewtonsPerKilonewton << ',' << rad_to_deg(d(s.pitch_rad))
            << ',' << s.throttle << ',' << s.clutch_pedal << ',' << static_cast<int>(s.gear) << ','
            << d(s.pull_wear) * kPercent << '\n';
    }
}

// One run of `setup` through the game's session, a step at a time, writing
// CSV rows tagged with the pull-off `round`.
std::optional<RunOutcome> one_run(const tp::session::Setup& setup, const PullOptions& options,
                                  int round, std::ostream& csv) {
    std::optional<tp::session::Session> session = tp::session::Session::create(setup);
    if (!session) {
        if (tp::session::validate(setup) == tp::session::SetupError::kStartPosition) {
            std::cerr << "--start-y: at most "
                      << tp::run::max_start_offset_m(setup.tractor, setup.rules)
                      << " m from the lane's middle either way for this tractor\n";
        } else {
            std::cerr << "inconsistent tractor, sled or track\n";
        }
        return std::nullopt;
    }
    // --downshift: the scripted pullers' gear down under load, once; the
    // gear it went to (or, if the gearbox refused it, the gear it kept) is
    // held from then on.
    bool watching = false;
    bool downshifted = false;
    bool reported_shift = false;
    int gear = options.gear;
    // --launch-hold: the pedals as the events' scripted drivers work them.
    const tp::driver::Plan plan{.gear = options.gear,
                                .select_gear_s = kPullSelectGear_s,
                                .launch_s = kPullRevUpEnd_s,
                                .clutch_slip_in_s = kPullSlipIn_s,
                                .launch_hold_share = options.launch_hold_share.value_or(0.0),
                                .launch_hold_max_s = kPullLaunchHoldMax_s,
                                .launch_feather_share = options.launch_feather_share.value_or(0.0)};
    tp::driver::State driver;
    for (int i = 0; !session->result(); ++i) {
        const double t_s = i * kDt_s;
        tp::session::Controls controls = run_controls(t_s, options, setup.tractor);
        const tp::vehicle::State& tractor =
            tp::session::Inspector::run_state(*session).pull.tractor;
        if (options.launch_hold_share && !options.easy) {
            const tp::vehicle::Input held =
                tp::driver::input(plan, driver, t_s, tractor, setup.tractor);
            controls.throttle = held.throttle;
            controls.clutch_pedal = held.clutch_pedal;
            controls.gear = held.gear;
        }
        if (options.downshift_share && !downshifted &&
            tp::session::Inspector::last_input(*session).clutch_pedal == 0.0) {
            gear = tp::driver::under_load_gear(*options.downshift_share, watching, gear, tractor,
                                               setup.tractor);
            downshifted = gear != options.gear;
        }
        if (downshifted) {
            controls.gear = gear;
        }
        session->advance(controls, tp::kSimulationStepNs);
        const tp::pull::Output& out = tp::session::Inspector::last_output(*session);
        const tp::pull::State& after = tp::session::Inspector::run_state(*session).pull;
        if (downshifted && !reported_shift && !out.tractor.shift_refused &&
            after.tractor.driveline.gear == gear) {
            reported_shift = true;
            std::cout << "shifted down under load to gear " << gear << " at " << std::fixed
                      << std::setprecision(1)
                      << after.sled.position_m -
                             tp::session::Inspector::model(*session).sled_start_m()
                      << " m\n";
        }
        if (out.tractor.shift_refused) {
            if (!downshifted) {
                std::cerr << "cannot select gear " << options.gear << '\n';
                return std::nullopt;
            }
            reported_shift = true;  // nothing to report: the shift did not happen
            std::cerr << "--downshift: the gearbox refused gear " << gear << " under load; "
                      << "pulling on in "
                      << tp::session::Inspector::run_state(*session).pull.tractor.driveline.gear
                      << '\n';
            gear = tp::session::Inspector::run_state(*session).pull.tractor.driveline.gear;
        }
        if (i % kStepsPerRow == 0) {
            const tp::pull::State& pull = tp::session::Inspector::run_state(*session).pull;
            const double sled_start_m = tp::session::Inspector::model(*session).sled_start_m();
            // Output only: atan2 may differ in the last bit between platforms.
            const double chain_angle_rad = std::atan2(out.chain.direction_z, out.chain.direction_x);
            csv << round << ',' << t_s << ','
                << tp::session::Inspector::last_input(*session).clutch_pedal << ','
                << pull.tractor.driveline.gear << ','
                << rad_s_to_rpm(pull.tractor.engine.omega_rad_s) << ','
                << pull.sled.velocity_m_s * kMetersPerSecondToKmh << ','
                << pull.sled.position_m - sled_start_m << ',' << out.tractor.slip_ratio << ','
                << out.tractor.axle_loads.rear_n / kNewtonsPerKilonewton << ','
                << out.tractor.axle_loads.front_n / kNewtonsPerKilonewton << ','
                << rad_to_deg(pull.tractor.chassis.pitch_rad) << ','
                << out.chain.tension_n / kNewtonsPerKilonewton << ',' << rad_to_deg(chain_angle_rad)
                << ',' << out.sled.box_ahead_of_wheels_m << ',' << out.sled.pushdown << ','
                << out.sled.pan_n / kNewtonsPerKilonewton << ','
                << out.sled.resistance_n / kNewtonsPerKilonewton << ',' << pull.sled.berm_kg << ','
                << out.sled.berm_n / kNewtonsPerKilonewton << ','
                << pull.tractor.chassis.lateral_position_m << ','
                << rad_to_deg(pull.tractor.chassis.heading_rad) << ','
                << pull.sled.lateral_position_m << ',' << rad_to_deg(pull.sled.heading_rad) << ','
                << pull.sled.distance_m << ',' << pull.tractor.engine.boost << ','
                << pull.tractor.chassis.velocity_m_s * kMetersPerSecondToKmh << ','
                << out.tractor.tire_force_n / kNewtonsPerKilonewton << ','
                << out.tractor.throw_force_n / kNewtonsPerKilonewton << '\n';
        }
    }
    const std::optional<tp::run::Result>& result = session->result();
    if (!result) {
        return std::nullopt;
    }
    if (options.log != nullptr) {
        write_log(session->pull_log(), round, *options.log);
    }
    return RunOutcome{.result = *result, .hash = session->hash()};
}

// A run, and after every full pull a pull-off on a heavier sled.
int run(const tp::vehicle::Params& tractor, const tp::sled::Params& class_sled,
        const tp::data::Track& track, const PullOptions& options, std::ostream& csv) {
    csv << "round,time_s,pedal,gear,engine_rpm,speed_kmh,sled_distance_m,slip_ratio,rear_load_kn,"
           "front_load_kn,pitch_deg,chain_tension_kn,chain_angle_deg,box_m,pushdown,"
           "sled_pan_load_kn,sled_resistance_kn,berm_kg,berm_kn,tractor_lateral_m,heading_deg,"
           "sled_lateral_m,sled_heading_deg,sled_travel_m,boost,tractor_speed_kmh,tread_kn,"
           "throw_kn\n";
    for (int round = 0; round <= kMaxPullOffs; ++round) {
        const auto outcome =
            one_run(driven_setup(tractor, class_sled, track, options, round), options, round, csv);
        if (!outcome) {
            return EXIT_FAILURE;
        }
        const tp::run::Result& result = outcome->result;
        std::cout << (round == 0 ? std::string{"run"} : "pull-off " + std::to_string(round)) << ": "
                  << std::fixed << std::setprecision(2) << result.distance_m << " m, "
                  << describe(result.ending) << " (" << std::setprecision(1) << result.time_s
                  << " s, top " << result.top_speed_m_s * kMetersPerSecondToKmh << " km/h)\n";
        std::cout.unsetf(std::ios::fixed);
        if (options.print_hash) {
            std::cout << "  state hash " << std::hex << std::setw(kHashHexDigits)
                      << std::setfill('0') << outcome->hash << std::dec << std::setfill(' ')
                      << '\n';
        }
        if (result.ending != tp::run::Ending::kFullPull) {
            return EXIT_SUCCESS;
        }
    }
    std::cerr << "still full pulls after " << kMaxPullOffs << " pull-offs\n";
    return EXIT_SUCCESS;
}

// --- compare-tracks ---------------------------------------------------------

constexpr double kPascalsPerKilopascal = 1000.0;

// Runs the tractor once on each track (no pull-offs) and prints a table.
int compare_tracks(const tp::vehicle::Params& tractor, const tp::sled::Params& class_sled,
                   std::span<const std::string_view> track_paths, const PullOptions& options) {
    std::cout << "track                         cone index   grip  fall-off  push-down  result\n";
    // The runs' CSV rows go nowhere.
    std::ostream discard{nullptr};
    for (const std::string_view path : track_paths) {
        const auto track = tp::data::load_track(path);
        if (!track) {
            std::cerr << track.error().message << '\n';
            return EXIT_FAILURE;
        }
        const tp::session::Setup setup =
            driven_setup(tractor, class_sled, track.value(), options, 0);
        const auto model = tp::pull::Model::create(
            {.tractor = tractor, .sled = setup.sled, .track = setup.ground});
        if (!model) {
            std::cerr << path << ": inconsistent tractor, sled or track\n";
            return EXIT_FAILURE;
        }
        const auto outcome = one_run(setup, options, 0, discard);
        if (!outcome) {
            return EXIT_FAILURE;
        }
        const tp::run::Result& result = outcome->result;
        const tp::soil::Surface start = model->track().surface_at(0.0);
        const std::string name = std::filesystem::path{path}.stem().string();
        std::cout << std::left << std::setw(28) << name << std::right << std::fixed
                  << std::setprecision(0) << std::setw(9)
                  << start.cone_index_pa / kPascalsPerKilopascal << " kPa" << std::setprecision(2)
                  << std::setw(7) << tp::tire::track_grip(start) << std::setw(10)
                  << start.spin_fall_off << std::setprecision(1) << std::setw(9)
                  << setup.sled.pushdown_start_m << " m  " << std::setprecision(2)
                  << result.distance_m << " m, " << describe(result.ending) << '\n';
        std::cout.unsetf(std::ios::fixed);
    }
    return EXIT_SUCCESS;
}

// --- event ------------------------------------------------------------------

std::string_view describe(tp::event::PullKind kind) {
    switch (kind) {
        case tp::event::PullKind::kTest:
            return "test pull";
        case tp::event::PullKind::kCompetition:
            return "";
        case tp::event::PullKind::kRepull:
            return "re-pull";
        case tp::event::PullKind::kPullOff:
            return "pull-off";
    }
    return "?";
}

void report_change(const tp::field::LogEntry& entry) {
    switch (entry.outcome.change) {
        case tp::event::SledChange::kNone:
            return;
        case tp::event::SledChange::kLineExtended:
            std::cout << "      operator: full pull at " << entry.full_pull_m << " m\n";
            return;
        case tp::event::SledChange::kLighter:
        case tp::event::SledChange::kHeavier:
            std::cout << "      operator: "
                      << (entry.outcome.change == tp::event::SledChange::kLighter ? "lighter"
                                                                                  : "heavier")
                      << " by " << entry.outcome.steps << " step(s): " << entry.knives
                      << " knives, push-down at " << entry.pushdown_start_m << " m, box "
                      << entry.box_mass_kg << " kg; the next puller tests it\n";
            return;
        case tp::event::SledChange::kTroubleSuspected:
            std::cout << "      operator: far short for this tractor, sled kept; the next "
                         "puller tests it\n";
            return;
    }
}

std::string_view describe(tp::engine::Breakage breakage) {
    switch (breakage) {
        case tp::engine::Breakage::kNone:
            return "nothing";
        case tp::engine::Breakage::kBearings:
            return "the bearings";
        case tp::engine::Breakage::kRod:
            return "a rod";
        case tp::engine::Breakage::kHeadGasket:
            return "the head gasket";
        case tp::engine::Breakage::kPiston:
            return "a piston";
    }
    return "?";
}

// A broken engine, rebuilt before its tractor's next pull.
void report_breakage(const tp::field::LogEntry& entry) {
    if (entry.breakage != tp::engine::Breakage::kNone) {
        std::cout << "      engine broke: " << describe(entry.breakage) << "; rebuilt\n";
    }
}

// The mark after a distance: a full pull, a disqualified pull, or nothing.
std::string_view mark(bool full_pull, bool disqualified) {
    if (disqualified) {
        return " DQ       ";
    }
    return full_pull ? " full pull" : "          ";
}

void report_standings(tp::event::Event& event) {
    std::cout << "\nstandings\n";
    for (const tp::event::Standing& s : event.standings()) {
        std::cout << std::setw(4) << s.place << ".  #" << std::setw(2) << s.puller + 1 << "  "
                  << std::setw(7) << s.distance_m << " m";
        if (s.full_pull || s.disqualified) {
            std::cout << (s.disqualified ? " DQ" : " full pull");
        }
        if (s.pull_off_rounds > 0) {
            std::cout << ", pull-off " << s.pull_off_rounds << ": " << s.pull_off_distance_m()
                      << " m";
        }
        std::cout << '\n';
    }
}

int run_event(const tp::data::EventDefinition& definition, std::uint64_t seed, bool print_hash) {
    const auto field = tp::field::generate(definition.reference, definition.variation,
                                           definition.class_rules, definition.pullers, seed);
    // Separate draws for the field, the running order and the day.
    const auto order = tp::event::running_order(definition.pullers, seed + 1);
    const std::span<const int> running{order.data(), static_cast<std::size_t>(definition.pullers)};
    const tp::field::Venue venue = tp::data::venue(definition.sled, definition.track);
    const auto played =
        field ? tp::field::play_event(definition.rules, venue, *field, definition.variation,
                                      definition.pull_to_pull, running, seed + 2)
              : std::nullopt;
    if (!played) {
        std::cerr << "inconsistent event\n";
        return EXIT_FAILURE;
    }
    std::cout << std::fixed << std::setprecision(2) << definition.pullers << " pullers, seed "
              << seed << "; running order:";
    for (const int puller : running) {
        std::cout << " #" << puller + 1;
    }
    std::cout << "\n\n";
    int pull_number = 0;
    for (const tp::field::LogEntry& entry : played->entries()) {
        if (entry.deciding >= 0) {
            std::cout << "      #" << entry.deciding + 1
                      << (entry.keep ? " keeps the test pull\n"
                                     : " will re-pull after the 6th pull\n");
            continue;
        }
        const tp::event::Pull& pull = entry.pull;
        std::cout << std::setw(4) << ++pull_number << ".  #" << std::setw(2) << pull.puller + 1
                  << "  gear " << entry.gear << "  " << std::setw(7) << entry.reached_m << " m"
                  << mark(entry.reached_m >= entry.full_pull_m, entry.disqualified) << "  "
                  << describe(pull.kind);
        if (pull.kind == tp::event::PullKind::kPullOff) {
            std::cout << ' ' << pull.pull_off_round << " (" << entry.knives << " knives)";
        }
        std::cout << '\n';
        report_breakage(entry);
        report_change(entry);
    }
    tp::event::Event event = played->event;
    report_standings(event);
    std::cout.unsetf(std::ios::fixed);
    if (print_hash) {
        std::cout << "event hash " << std::hex << std::setw(kHashHexDigits) << std::setfill('0')
                  << tp::field::log_hash(played->entries()) << std::dec << std::setfill(' ')
                  << '\n';
    }
    return EXIT_SUCCESS;
}

// --- season -----------------------------------------------------------------

constexpr int kTopPlaces = 4;

// One event of the season, reported in a few lines.
void report_round(int number, const tp::data::SeasonRound& round,
                  const tp::field::PlayedEvent& played, tp::event::Event& event,
                  const tp::season::Points& points, int pullers) {
    int full_pulls = 0;
    int changes = 0;
    for (const tp::field::LogEntry& entry : played.entries()) {
        if (entry.deciding >= 0) {
            continue;
        }
        changes += entry.outcome.change == tp::event::SledChange::kLighter ||
                           entry.outcome.change == tp::event::SledChange::kHeavier
                       ? 1
                       : 0;
        full_pulls +=
            entry.pull.kind != tp::event::PullKind::kPullOff && entry.reached_m >= entry.full_pull_m
                ? 1
                : 0;
    }
    std::array<int, 8> gears{};
    for (int i = 0; i < pullers; ++i) {
        ++gears[static_cast<std::size_t>(played.gears[static_cast<std::size_t>(i)])];
    }
    std::cout << "\nEvent " << number << ": " << round.name << "\n  " << full_pulls
              << " full pull(s), " << changes << " sled change(s); line " << event.main_line_m()
              << " m; gears";
    for (std::size_t g = 1; g < gears.size(); ++g) {
        if (gears[g] > 0) {
            std::cout << ' ' << gears[g] << "x" << g;
        }
    }
    std::cout << '\n';
    const std::span<const tp::event::Standing> standings = event.standings();
    const std::array<int, tp::event::kMaxPullers> scored =
        tp::season::event_points(points, standings);
    for (std::size_t i = 0; i < standings.size(); ++i) {
        const tp::event::Standing& s = standings[i];
        if (s.place > kTopPlaces) {
            break;
        }
        std::cout << "  " << std::setw(2) << s.place << ". #" << std::setw(2) << s.puller + 1
                  << " gear " << played.gears[static_cast<std::size_t>(s.puller)] << ' '
                  << std::setw(7) << s.distance_m << " m"
                  << (s.full_pull ? " full pull" : "          ");
        if (s.pull_off_rounds > 0) {
            std::cout << "  pull-off " << std::setw(6) << s.pull_off_distance_m() << " m";
        }
        if (s.guest) {
            std::cout << "  guest\n";
        } else {
            std::cout << "  " << scored.at(i) << " pts\n";
        }
    }
}

// Each team's upkeep of its engine between events (garage::rival_upkeep),
// from the wear an event left (`worn`) into `wear` and `lasting`, for the
// first `pullers`; returns the new engines fitted.
int keep_engines(const tp::garage::Maintenance& maintenance, const tp::field::Wear& worn,
                 int pullers, tp::field::Wear& wear, tp::field::Wear& lasting) {
    int new_engines = 0;
    for (int i = 0; i < pullers; ++i) {
        const auto at = static_cast<std::size_t>(i);
        // A rebuilt engine (wear 0) is fresh through and through.
        const tp::garage::EngineWear engine{.wear = worn.at(at),
                                            .lasting = std::min(lasting.at(at), worn.at(at))};
        new_engines += tp::garage::new_engine_due(maintenance, engine) ? 1 : 0;
        const tp::garage::EngineWear kept = tp::garage::rival_upkeep(maintenance, engine);
        wear.at(at) = kept.wear;
        lasting.at(at) = kept.lasting;
    }
    return new_engines;
}

int run_season(const tp::data::SeasonDefinition& definition, std::uint64_t seed) {
    const tp::data::EventDefinition& base = definition.event;
    const auto field =
        tp::field::generate(base.reference, base.variation, base.class_rules, base.pullers, seed);
    // The game's guests at every event, as field::LiveSeason has them.
    const tp::field::Guests guests = base.game.season_guests();
    const auto pool = tp::field::guests_valid(guests, base.pullers)
                          ? tp::field::guest_pool(base.reference, guests, base.class_rules, seed)
                          : std::nullopt;
    auto championship = tp::season::Championship::create(definition.points, base.pullers);
    if (!field || !pool || !championship) {
        std::cerr << "inconsistent season\n";
        return EXIT_FAILURE;
    }
    std::cout << std::fixed << std::setprecision(2) << base.pullers << " pullers and "
              << guests.per_event << " guests, " << definition.rounds.size() << " events, seed "
              << seed << '\n';
    int number = 0;
    // The competitors' engines wear from event to event; each event's
    // guests start fresh.
    tp::field::Wear wear{};
    tp::field::Wear lasting{};
    const tp::garage::Maintenance& maintenance = definition.garage.catalogue.maintenance;
    int breakages = 0;
    int new_engines = 0;
    double worn = 0.0;
    int worn_pulls = 0;
    for (const tp::data::SeasonRound& round : definition.rounds) {
        // Every event its own draws: guests, running order, gears and pulls.
        const std::uint64_t event_seed = tp::field::event_seed(seed, number);
        const std::array<int, tp::field::kMaxGuests> chosen =
            tp::field::guests_at(seed, number, guests);
        const tp::field::Field today = tp::field::with_guests(
            *field, *pool, std::span{chosen.data(), static_cast<std::size_t>(guests.per_event)});
        const auto order = tp::event::running_order(today.count, event_seed, guests.per_event);
        const tp::field::Venue venue = tp::data::venue(base.sled, round.track);
        const auto played = tp::field::play_event(
            base.rules, venue, today, base.variation, base.pull_to_pull,
            std::span{order.data(), static_cast<std::size_t>(today.count)}, event_seed + 1,
            guests.per_event, std::span{wear.data(), static_cast<std::size_t>(base.pullers)});
        if (!played) {
            std::cerr << round.name << ": inconsistent event\n";
            return EXIT_FAILURE;
        }
        tp::field::Wear before = wear;
        for (const tp::field::LogEntry& entry : played->entries()) {
            if (entry.deciding >= 0 || entry.pull.puller >= base.pullers) {
                continue;
            }
            auto& was = before.at(static_cast<std::size_t>(entry.pull.puller));
            if (entry.breakage != tp::engine::Breakage::kNone) {
                ++breakages;
            } else {
                worn += entry.wear_after - was;
                ++worn_pulls;
            }
            was = entry.wear_after;
        }
        // Each team maintains its engine before the next event, as the
        // game's rivals do (field::LiveSeason::score_event). The tool has
        // no player: its puller 1 is scripted as the rivals are, so it is
        // maintained as they are, where in the game the player maintains
        // their own engine (or the career simulation, as deep as it pays).
        new_engines += keep_engines(maintenance, played->wear, base.pullers, wear, lasting);
        tp::event::Event event = played->event;
        championship->add(event.standings());
        report_round(++number, round, *played, event, definition.points, today.count);
    }
    if (worn > 0.0) {
        std::cout << "\nengines: " << breakages << " breakage(s) and " << new_engines
                  << " new engine(s) over the season; a pull wore one "
                  << kPercent * worn / worn_pulls << " % on average\n";
    }
    std::cout << "\nchampionship (* on the field's other tractor)\n  place  puller  points  wins   "
                 "points per event\n";
    for (const tp::season::Standing& s : championship->standings()) {
        // A mixed field (field::Variation::alternate): the pullers on the
        // other tractor's tires marked.
        const bool other_tires = field->pullers.at(static_cast<std::size_t>(s.puller)).alternate;
        std::cout << "  " << std::setw(4) << s.place << ".  #" << std::setw(2) << s.puller + 1
                  << (other_tires ? "*" : " ") << " " << std::setw(6) << s.points << "  "
                  << std::setw(4) << s.wins << "  ";
        for (int e = 0; e < championship->events(); ++e) {
            std::cout << std::setw(4) << s.event_points[static_cast<std::size_t>(e)];
        }
        std::cout << '\n';
    }
    std::cout.unsetf(std::ios::fixed);
    return EXIT_SUCCESS;
}

// --- check ------------------------------------------------------------------

void report_rule(std::string_view rule, double value, double limit, std::string_view unit,
                 bool broken) {
    std::cout << (broken ? "FAIL  " : "ok    ") << rule << ": " << value << ' ' << unit
              << " (limit " << limit << ' ' << unit << ")\n";
}

int check(const tp::vehicle::Params& tractor, const tp::rules::ClassRules& rules) {
    const tp::rules::Compliance result = tp::rules::check(rules, tractor);
    const tp::chassis::Params& chassis = tractor.chassis;
    report_rule("mass", chassis.mass_kg, rules.max_mass_kg, "kg", result.too_heavy);
    if (rules.max_pto_power_w) {
        report_rule("PTO power", tp::units::w_to_metric_hp(tp::rules::pto_power_w(tractor)),
                    tp::units::w_to_metric_hp(*rules.max_pto_power_w), "hp",
                    result.too_much_pto_power);
    } else {
        std::cout << "ok    PTO power: no limit in this class\n";
    }
    report_rule("unloaded engine speed", rad_s_to_rpm(tractor.engine.high_idle_omega_rad_s),
                rad_s_to_rpm(rules.max_engine_speed_rad_s), "rpm", result.engine_speed_too_high);
    report_rule("hitch height", chassis.hitch_height_m, rules.max_hitch_height_m, "m",
                result.hitch_too_high);
    report_rule("hitch below rear axle centre", chassis.hitch_height_m, chassis.rear_axle_height_m,
                "m", result.hitch_above_rear_axle);
    std::cout << (result.ok() ? "may compete\n" : "may not compete\n");
    return result.ok() ? EXIT_SUCCESS : EXIT_FAILURE;
}

// --- command line -----------------------------------------------------------

struct Options {
    std::vector<std::string_view> positional;
    std::optional<std::string_view> output_path;
    std::optional<std::uint64_t> seed;
    /// career --class: only that class's levels, from a new career.
    std::optional<std::string_view> class_name;
    /// career --money: the wallet a career started at --class brings, as
    /// a career arriving from the class below does, in place of the
    /// garage's start money [EUR].
    std::optional<std::int64_t> money_eur;
    std::optional<std::string_view> easy_path;
    std::optional<std::string_view> pro_path;
    /// run --log: where the pulls' data logs go.
    std::optional<std::string_view> log_path;
    bool stick_given = false;
    bool steer_deg_given = false;
    PullOptions pull;
};

using tp::tools::parse_number;

enum class Parsed : std::uint8_t { kUnknown, kOk, kInvalid };

// A driving option that takes a value: `--gear`, `--steer-deg` and so on.
Parsed parse_driving_option(std::string_view arg, std::string_view value, PullOptions& pull) {
    if (arg == "--gear") {
        const auto gear = parse_number<int>(value);
        pull.gear = gear.value_or(pull.gear);
        return gear ? Parsed::kOk : Parsed::kInvalid;
    }
    if (arg == "--steer-deg") {
        const auto degrees = parse_number<double>(value);
        pull.steering_rad = deg_to_rad(degrees.value_or(0.0));
        return degrees ? Parsed::kOk : Parsed::kInvalid;
    }
    if (arg == "--brake-left" || arg == "--brake-right") {
        const auto pedal = parse_number<double>(value);
        if (!pedal || *pedal < 0.0 || *pedal > 1.0) {
            return Parsed::kInvalid;
        }
        (arg == "--brake-left" ? pull.brake_left : pull.brake_right) = *pedal;
        return Parsed::kOk;
    }
    if (arg == "--stick") {
        const auto stick = parse_number<double>(value);
        if (!stick || *stick < -1.0 || *stick > 1.0) {
            return Parsed::kInvalid;
        }
        pull.stick = stick;
        return Parsed::kOk;
    }
    if (arg == "--resistance-kn") {
        const auto kilonewtons = parse_number<double>(value);
        if (!kilonewtons || *kilonewtons < 0.0) {
            return Parsed::kInvalid;
        }
        pull.resistance_n = *kilonewtons * kNewtonsPerKilonewton;
        return Parsed::kOk;
    }
    return Parsed::kUnknown;
}

// A tuning option: `--ballast` (0 to 1), `--pressure` [bar] or `--hitch`
// [m]; the tire's and hitch's own ranges are checked once the tractor is
// loaded.
// A share strictly between 0 and 1 into `share`.
Parsed parse_share(std::string_view value, std::optional<double>& share) {
    const auto parsed = parse_number<double>(value);
    if (!parsed || *parsed <= 0.0 || *parsed >= 1.0) {
        return Parsed::kInvalid;
    }
    share = parsed;
    return Parsed::kOk;
}

// The engine's settings: --fuel-curve, --boost, --water, --map and
// --mixture.
Parsed parse_engine_option(std::string_view arg, std::string_view value, PullOptions& pull) {
    if (arg == "--fuel-curve") {
        const auto curve = parse_number<double>(value);
        if (!curve || *curve < -1.0 || *curve > 1.0) {
            return Parsed::kInvalid;
        }
        pull.fuel_curve = curve;
        return Parsed::kOk;
    }
    if (arg == "--map" || arg == "--mixture") {
        const auto share = parse_number<double>(value);
        if (!share || *share < 0.0 || *share > 1.0) {
            return Parsed::kInvalid;
        }
        (arg == "--map" ? pull.map : pull.mixture) = share;
        return Parsed::kOk;
    }
    if (arg == "--boost" || arg == "--water") {
        const auto number = parse_number<double>(value);
        if (!number || *number <= 0.0) {
            return Parsed::kInvalid;
        }
        (arg == "--boost" ? pull.boost_cap_bar : pull.water_g_s) = number;
        return Parsed::kOk;
    }
    return Parsed::kUnknown;
}

// The breakdown an event draws for a pull: the engine's wear before it and
// the draw, each 0 to 1.
Parsed parse_breakdown_option(std::string_view arg, std::string_view value, PullOptions& pull) {
    if (arg != "--wear" && arg != "--break-draw") {
        return Parsed::kUnknown;
    }
    const auto share = parse_number<double>(value);
    if (!share || *share < 0.0 || *share > 1.0) {
        return Parsed::kInvalid;
    }
    if (arg == "--wear") {
        pull.wear_before = *share;
    } else {
        pull.break_draw = share;
    }
    return Parsed::kOk;
}

Parsed parse_tuning_option(std::string_view arg, std::string_view value, PullOptions& pull) {
    if (arg == "--ballast") {
        const auto position = parse_number<double>(value);
        if (!position || *position < 0.0 || *position > 1.0) {
            return Parsed::kInvalid;
        }
        pull.ballast_position = position;
        return Parsed::kOk;
    }
    if (arg == "--pressure") {
        const auto bar = parse_number<double>(value);
        if (!bar || *bar <= 0.0) {
            return Parsed::kInvalid;
        }
        pull.rear_pressure_bar = bar;
        return Parsed::kOk;
    }
    if (arg == "--hitch") {
        const auto height_m = parse_number<double>(value);
        if (!height_m || *height_m <= 0.0) {
            return Parsed::kInvalid;
        }
        pull.hitch_height_m = height_m;
        return Parsed::kOk;
    }
    if (const Parsed engine = parse_engine_option(arg, value, pull); engine != Parsed::kUnknown) {
        return engine;
    }
    if (arg == "--launch-hold") {
        return parse_share(value, pull.launch_hold_share);
    }
    if (arg == "--feather") {
        return parse_share(value, pull.launch_feather_share);
    }
    if (arg == "--start-y") {
        const auto y_m = parse_number<double>(value);
        pull.start_y_m = y_m.value_or(0.0);
        return y_m ? Parsed::kOk : Parsed::kInvalid;
    }
    if (arg == "--downshift") {
        return parse_share(value, pull.downshift_share);
    }
    return parse_breakdown_option(arg, value, pull);
}

// An option that takes a value: `-o`, `--seed`, `--easy`, `--pro`, or a
// driving or tuning one.
Parsed parse_valued_option(std::string_view arg, std::string_view value, Options& options) {
    if (arg == "-o") {
        options.output_path = value;
        return Parsed::kOk;
    }
    if (arg == "--easy") {
        options.easy_path = value;
        return Parsed::kOk;
    }
    if (arg == "--log") {
        options.log_path = value;
        return Parsed::kOk;
    }
    if (arg == "--pro") {
        options.pro_path = value;
        return Parsed::kOk;
    }
    if (arg == "--seed") {
        options.seed = parse_number<std::uint64_t>(value);
        return options.seed ? Parsed::kOk : Parsed::kInvalid;
    }
    if (arg == "--class") {
        options.class_name = value;
        return Parsed::kOk;
    }
    if (arg == "--money") {
        options.money_eur = parse_number<std::int64_t>(value);
        return options.money_eur && *options.money_eur >= 0 ? Parsed::kOk : Parsed::kInvalid;
    }
    options.stick_given = options.stick_given || arg == "--stick";
    options.steer_deg_given = options.steer_deg_given || arg == "--steer-deg";
    if (const Parsed tuning = parse_tuning_option(arg, value, options.pull);
        tuning != Parsed::kUnknown) {
        return tuning;
    }
    return parse_driving_option(arg, value, options.pull);
}

std::optional<Options> parse_options(std::span<char* const> args) {
    Options options;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg{args[i]};
        if (arg == "--dump") {
            options.pull.dump = true;
            continue;
        }
        if (arg == "--hash") {
            options.pull.print_hash = true;
            continue;
        }
        if (i + 1 < args.size()) {
            const Parsed parsed = parse_valued_option(arg, args[i + 1], options);
            if (parsed == Parsed::kInvalid) {
                return std::nullopt;
            }
            if (parsed == Parsed::kOk) {
                ++i;
                continue;
            }
        }
        if (arg.starts_with('-')) {
            return std::nullopt;
        }
        options.positional.push_back(arg);
    }
    return options;
}

int usage() {
    std::cerr << "usage: tp_pull engine-dyno <engine.toml> [-o <out.csv>]\n"
                 "       tp_pull pull <tractor.toml> [--gear N] [--resistance-kn F] [--dump]\n"
                 "                    [--steer-deg A] [--brake-left P] [--brake-right P]\n"
                 "                    [--ballast B] [--pressure BAR] [--hitch M]\n"
                 "                    [--fuel-curve C] [--boost BAR] [--water G] [--map M]\n"
                 "                    [--mixture X]\n"
                 "                    [-o <out.csv>]\n"
                 "       tp_pull run <tractor.toml> <sled.toml> <track.toml> [--gear N]\n"
                 "                   [--dump] [--steer-deg A] [--brake-left P] [--brake-right P]\n"
                 "                   [--easy <easy.toml> | --pro <pro.toml>] [--stick S]\n"
                 "                   [--hash] [--ballast B] [--pressure BAR] [--hitch M]\n"
                 "                   [--downshift S] [--launch-hold S] [--start-y M]\n"
                 "                   [--fuel-curve C] [--boost BAR] [--water G] [--map M]\n"
                 "                   [--mixture X]\n"
                 "                   [--wear W --break-draw D] [--log <log.csv>] [-o <out.csv>]\n"
                 "       tp_pull compare-tracks <tractor.toml> <sled.toml> <track.toml>...\n"
                 "                              [--gear N] [--dump] [--ballast B]\n"
                 "                              [--pressure BAR] [--hitch M]\n"
                 "                              [--fuel-curve C] [--boost BAR] [--water G]\n"
                 "                              [--map M] [--mixture X]\n"
                 "       tp_pull event <event.toml> [--seed N] [--hash]\n"
                 "       tp_pull season <season.toml> [--seed N]\n"
                 "       tp_pull career <career.toml> [--seed N] [--class NAME [--money "
                 "EUR]]\n"
                 "       tp_pull check <tractor.toml> <class.toml>\n";
    return EXIT_FAILURE;
}

template <typename T>
std::optional<T> load_or_report(const tp::data::Result<T>& result) {
    if (!result) {
        std::cerr << result.error().message << '\n';
        return std::nullopt;
    }
    return result.value();
}

// Runs `command` with CSV going to the -o file, or to stdout.
int with_output(const Options& options, const std::function<int(std::ostream&)>& command) {
    if (!options.output_path) {
        return command(std::cout);
    }
    std::ofstream file{std::string{*options.output_path}};
    if (!file) {
        std::cerr << *options.output_path << ": cannot open for writing\n";
        return EXIT_FAILURE;
    }
    return command(file);
}

// Each command loads its files and runs; positional arguments are checked
// against the command's range before.
int engine_dyno_command(const Options& options) {
    const auto engine = load_or_report(tp::data::load_engine(options.positional[0]));
    if (!engine) {
        return EXIT_FAILURE;
    }
    return with_output(options, [&](std::ostream& csv) { return engine_dyno(*engine, csv); });
}

int pull_command(const Options& options) {
    const auto loaded = load_or_report(tp::data::load_tractor(options.positional[0]));
    const auto params = loaded ? tune(*loaded, options.pull) : std::nullopt;
    if (!params) {
        return EXIT_FAILURE;
    }
    const auto model = tp::vehicle::Model::create(*params);
    if (!model) {
        std::cerr << options.positional[0] << ": inconsistent tractor\n";
        return EXIT_FAILURE;
    }
    return with_output(options, [&](std::ostream& csv) { return pull(*model, options.pull, csv); });
}

int run_command(const Options& options) {
    const auto loaded = load_or_report(tp::data::load_tractor(options.positional[0]));
    const auto tractor = loaded ? tune(*loaded, options.pull) : std::nullopt;
    const auto sled = load_or_report(tp::data::load_sled(options.positional[1]));
    const auto track = load_or_report(tp::data::load_track(options.positional[2]));
    if (!tractor || !sled || !track) {
        return EXIT_FAILURE;
    }
    if (options.stick_given && !options.easy_path && !options.pro_path) {
        std::cerr << "--stick is a layout's steering control: it needs --easy or --pro\n";
        return EXIT_FAILURE;
    }
    if (options.stick_given && options.steer_deg_given) {
        std::cerr << "--stick and --steer-deg both set the steering: pick one\n";
        return EXIT_FAILURE;
    }
    if (options.easy_path && options.pro_path) {
        std::cerr << "--easy and --pro are two layouts: pick one\n";
        return EXIT_FAILURE;
    }
    if (options.pull.launch_hold_share && (options.pull.dump || options.easy_path)) {
        std::cerr << "--launch-hold works the clutch as the events' drivers do: not with "
                     "--dump or --easy\n";
        return EXIT_FAILURE;
    }
    PullOptions pull = options.pull;
    if (options.pro_path) {
        pull.pro = load_or_report(tp::data::load_pro_controls(*options.pro_path));
        if (!pull.pro) {
            return EXIT_FAILURE;
        }
        // --steer-deg is the control's angle here: a small one is lost in the
        // dead zone and steers straight.
        const double control = pull.steering_rad / tractor->steering.max_angle_rad;
        if (!pull.stick && control != 0.0 && std::abs(control) <= pull.pro->steer_dead_zone) {
            std::cerr << "warning: --steer-deg is within the pro layout's dead zone ("
                      << rad_to_deg(pull.pro->steer_dead_zone * tractor->steering.max_angle_rad)
                      << "°): the run steers straight\n";
        }
    }
    if (options.easy_path) {
        pull.easy = load_or_report(tp::data::load_easy_controls(*options.easy_path));
        if (!pull.easy) {
            return EXIT_FAILURE;
        }
    }
    std::ofstream log;
    if (options.log_path) {
        log.open(std::string{*options.log_path});
        if (!log) {
            std::cerr << "cannot write " << *options.log_path << '\n';
            return EXIT_FAILURE;
        }
        write_log_header(log);
        pull.log = &log;
    }
    return with_output(options,
                       [&](std::ostream& csv) { return run(*tractor, *sled, *track, pull, csv); });
}

int compare_tracks_command(const Options& options) {
    const auto loaded = load_or_report(tp::data::load_tractor(options.positional[0]));
    const auto tractor = loaded ? tune(*loaded, options.pull) : std::nullopt;
    const auto sled = load_or_report(tp::data::load_sled(options.positional[1]));
    if (!tractor || !sled) {
        return EXIT_FAILURE;
    }
    return compare_tracks(*tractor, *sled, std::span{options.positional}.subspan(2), options.pull);
}

int event_command(const Options& options) {
    const auto definition = load_or_report(tp::data::load_event(options.positional[0]));
    if (!definition) {
        return EXIT_FAILURE;
    }
    return run_event(*definition, options.seed.value_or(definition->seed), options.pull.print_hash);
}

int season_command(const Options& options) {
    const auto definition = load_or_report(tp::data::load_season(options.positional[0]));
    if (!definition) {
        return EXIT_FAILURE;
    }
    return run_season(*definition, options.seed.value_or(definition->seed));
}

// --- career -----------------------------------------------------------------

// Seasons a sensible player pulls at a level before moving up: two, and
// three at a class's last level (its top), as the career is meant to go.
constexpr int kSeasonsPerLevel = 2;
constexpr int kSeasonsAtTheTop = 3;

// The career simulated rung by rung (data::simulate_level): each class's
// levels in turn, the money carried on and each class its own tractor; a
// line per season.
int career_command(const Options& options) {
    if (options.money_eur && !options.class_name) {
        std::cerr << "--money needs --class: a whole career starts with the garage's money\n";
        return EXIT_FAILURE;
    }
    const auto career = load_or_report(tp::data::load_career(options.positional[0]));
    if (!career) {
        return EXIT_FAILURE;
    }
    const std::uint64_t seed = options.seed.value_or(1);
    std::optional<tp::garage::Career> player;
    std::optional<tp::data::GarageDefinition> garage;
    std::string class_name;
    std::vector<tp::data::SavedTractor> parked;
    std::cout
        << "class            level    season  events                         champ  wins  garage  "
           "money     breaks  new  upkeep\n";
    for (std::size_t r = 0; r < career->rungs.size(); ++r) {
        const tp::data::CareerRung& rung = career->rungs[r];
        if (options.class_name && rung.class_name != *options.class_name) {
            continue;
        }
        const auto season = load_or_report(tp::data::load_season(rung.season));
        if (!season) {
            return EXIT_FAILURE;
        }
        // From a class's second level on, the crew knows the tractor.
        const bool knows_it = player && rung.class_name == class_name;
        if (!player) {
            player = tp::garage::new_career(season->garage.catalogue);
            player->money_eur = options.money_eur.value_or(player->money_eur);
        } else if (rung.class_name != class_name) {
            tp::data::ClassTractors moved =
                tp::data::switch_class(player.value(), garage.value_or(season->garage), class_name,
                                       std::move(parked), season->garage, rung.class_name);
            player = moved.career;
            parked = std::move(moved.parked);
        }
        garage = season->garage;
        class_name = rung.class_name;
        const bool top =
            r + 1 == career->rungs.size() || career->rungs[r + 1].class_name != rung.class_name;
        const auto seasons = tp::data::simulate_level(
            *season, player.value(), top ? kSeasonsAtTheTop : kSeasonsPerLevel, seed + (100 * r),
            knows_it ? tp::data::kExperiencedTrackReading : tp::data::kClubTrackReading);
        if (!seasons) {
            std::cerr << rung.class_name << " " << rung.level_name << ": refused\n";
            return EXIT_FAILURE;
        }
        const std::vector<tp::data::SimSeason>& played =
            *seasons;  // NOLINT(bugprone-unchecked-optional-access): checked above
        for (std::size_t s = 0; s < played.size(); ++s) {
            const tp::data::SimSeason& got = played[s];
            std::ostringstream first;
            for (int e = 0; e < got.events; ++e) {
                first << got.places.at(static_cast<std::size_t>(e)) << ' ';
            }
            std::cout << std::left << std::setw(17) << rung.class_name << std::setw(9)
                      << rung.level_name << std::setw(8) << (s + 1) << std::setw(31) << first.str()
                      << std::setw(7) << got.championship_place << std::setw(6) << got.wins
                      << std::setw(8) << std::fixed << std::setprecision(2) << got.garage_share
                      << std::setw(10) << got.money_eur << std::setw(8) << got.breakages
                      << std::setw(5) << got.new_engines << got.upkeep_eur << '\n';
        }
    }
    return EXIT_SUCCESS;
}

int check_command(const Options& options) {
    const auto tractor = load_or_report(tp::data::load_tractor(options.positional[0]));
    const auto rules = load_or_report(tp::data::load_class_rules(options.positional[1]));
    if (!tractor || !rules) {
        return EXIT_FAILURE;
    }
    return check(*tractor, *rules);
}

struct Command {
    std::string_view name;
    std::size_t min_files;
    std::size_t max_files;
    int (*run)(const Options&);
};

constexpr std::size_t kAnyNumber = 1000;

constexpr std::array kCommands = {
    Command{"engine-dyno", 1, 1, &engine_dyno_command},
    Command{"pull", 1, 1, &pull_command},
    Command{"run", 3, 3, &run_command},
    Command{"compare-tracks", 3, kAnyNumber, &compare_tracks_command},
    Command{"event", 1, 1, &event_command},
    Command{"season", 1, 1, &season_command},
    Command{"career", 1, 1, &career_command},
    Command{"check", 2, 2, &check_command},
};

}  // namespace

int main(int argc, char** argv) {
    const std::span<char* const> args{argv, static_cast<std::size_t>(argc)};
    if (args.size() < 2) {
        return usage();
    }
    const std::string_view name{args[1]};
    const std::optional<Options> options = parse_options(args.subspan(2));
    if (!options) {
        return usage();
    }
    const std::size_t files = options->positional.size();
    for (const Command& command : kCommands) {
        if (command.name == name && files >= command.min_files && files <= command.max_files) {
            // Only a run drives with a layout's controls file.
            if (name != "run" &&
                (options->easy_path || options->pro_path || options->stick_given)) {
                return usage();
            }
            return command.run(*options);
        }
    }
    return usage();
}
