#pragma once

#include "tp/core/crew/crew.hpp"
#include "tp/core/driver/driver.hpp"
#include "tp/core/event/event.hpp"
#include "tp/core/math/random.hpp"
#include "tp/core/rules/class_rules.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/session/pull_log.hpp"
#include "tp/core/sled/sled.hpp"
#include "tp/core/track/track.hpp"
#include "tp/core/vehicle/tuning.hpp"
#include "tp/core/vehicle/vehicle.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace tp::field {

/// One competitor: a tractor and the way its driver pulls.
struct Puller {
    vehicle::Params tractor;
    driver::Plan driver;
    /// How often the driver picks the best gear for the day's track, 0 to 1.
    double track_reading = 1.0;
    /// Drawn from the field's other tractor (Variation::alternate).
    bool alternate = false;
};

struct Range {
    double low = 0.0;
    double high = 0.0;
};

/// The rear tire's grades a field's pullers draw from, inclusive
/// (tire::Grades, 0 the worst), each as often. A grade's grip is the
/// tire's own: two pullers on the same tire and grade grip alike. Both -1
/// (the default): the tire as the tractor has it.
struct GradeRange {
    int lowest = -1;
    int highest = -1;
};

/// A group of a field's pullers with draws of their own (Variation::
/// tiers): the front runners, a subtop behind them, the rest of the field
/// below. Where power is more than grip, the tires and how well a team
/// reads the track part the field more than the torque does. Each range
/// left unset is the field's; one set is checked as the field's own.
struct Tier {
    int count = 0;
    std::optional<Range> torque_scale;
    /// The rear tires' grades, of whichever tractor the puller starts from
    /// (the reference's or the alternate's).
    std::optional<GradeRange> tire_grades;
    std::optional<Range> track_reading;
    /// The turbo's boost pressure [Pa] (Variation::boost_pressure_pa), only
    /// in a field that sets one: the others' draws stay as they are.
    std::optional<Range> boost_pressure_pa;
};

/// The most tiers a field is set in.
inline constexpr std::size_t kMaxTiers = 4;

/// How much the pullers in a class differ from the reference tractor and
/// driver. Each puller draws every value uniformly from its range.
struct Variation {
    /// Scale on the engine's full-load torque.
    Range torque_scale;
    /// The whole tractor as weighed [kg].
    Range mass_kg;
    /// The rear tires' grades.
    GradeRange tire_grades;
    /// Gears the drivers choose between for each track, inclusive.
    int lowest_gear = 0;
    int highest_gear = 0;
    Range clutch_slip_in_s;
    /// How often a driver picks the best gear for the day's track.
    Range track_reading;
    /// When a driver shifts down under load (driver::Plan): within [0, 1).
    Range downshift_share;
    /// The drawbar's height [m]: farm drawbars sit lower than the class
    /// allows. Above 0, held to the class's limit; {0, 0} keeps the
    /// reference's.
    Range hitch_height_m;
    /// How many gears the powershift steps down under load
    /// (driveline::Params::load_downshift_gears), inclusive: a puller draws
    /// each count as often. Both -1 keep the reference's.
    int fewest_load_downshift_gears = -1;
    int most_load_downshift_gears = -1;
    /// The governor's rated speed [rad/s] (engine::with_rated_speed), the
    /// cut-off's stop held to the class's unloaded engine speed: near it
    /// the droop shortens. The whole range must lie at least the shortest
    /// droop (engine::kMinDroop_rad_s) below the stop, so below the class's
    /// limit: a rated speed there is refused, not clamped. {0, 0} keeps the
    /// reference's.
    Range rated_omega_rad_s;
    /// The turbo's boost pressure at full boost [Pa] above the atmosphere
    /// (engine::with_boost_pressure): a bigger turbo than the reference's.
    /// {0, 0} keeps the reference's; drawn only when set, so a field
    /// without it draws as before.
    Range boost_pressure_pa;
    /// A field of two kinds of tractor (the Supersport's promotion level:
    /// some on modified farm tires and their short drive, the rest on
    /// puller tires): this share of the pullers starts from `alternate`
    /// rather than the reference, their rear tires' grade drawn from
    /// `alternate_tire_grades` (of the alternate's tire); every other range
    /// applies to both.
    /// 0 (the default): none, drawn only when set, so a field without it
    /// draws as before.
    double alternate_share = 0.0;
    std::optional<vehicle::Params> alternate;
    GradeRange alternate_tire_grades;
    /// How the other tractor's drivers handle wheelspin (driver::Plan::
    /// spin_fuel): a farm tire smears spun, so its drivers back right off
    /// the fuel; the reference driver's when not set.
    std::optional<double> alternate_spin_fuel;
    /// A field in tiers, as a class's top level is: a few front runners, a
    /// subtop behind them, the rest further back. The field's last
    /// tiers[0].count pullers draw from the first tier's ranges, the ones
    /// before them from the next tier's, and so on; every other puller
    /// from the field's. The last pullers, as puller 0 is the player's
    /// place in a season (LiveSeason::kPlayer). The same draws either way,
    /// so a field without tiers (count 0) draws as before.
    std::array<Tier, kMaxTiers> tiers{};
    std::size_t tier_count = 0;
};

/// How one pull differs from the next for the same puller: the spot on the
/// track under the tires, and the driver's timing. Each pull draws both
/// uniformly within plus or minus these.
struct PullToPull {
    /// Share of the rear tires' grip.
    double grip_share = 0.0;
    /// On the time the driver lets the clutch in [s].
    double clutch_slip_in_s = 0.0;
    /// Share of the sled pan's drag: the spot on the track it ploughs
    /// through. Pulls that end on the engine (a stall, not wheelspin) are
    /// what this spreads; the grip spreads those that spin out.
    double pan_drag_share = 0.0;
};

enum class ParamError : std::uint8_t {
    kNotFinite,
    kRangeOutOfOrder,
    kGearsOutOfRange,
    /// A tire grade range out of order, or past the tire's grades.
    kTireGradesOutOfRange,
    /// The powershift's counts out of order, or not fewer than the gears.
    kLoadDownshiftsOutOfRange,
    kCountOutOfRange,
    /// The reference tractor, driver or class rules themselves.
    kReference,
    /// A governor the reference engine cannot take: not above its idle, not
    /// below the cut-off's stop (held to the class's unloaded engine
    /// speed), or a cut-off past its torque curve.
    kGovernorOutOfRange,
    /// A boost pressure the reference engine cannot take
    /// (engine::with_boost_pressure).
    kBoostOutOfRange,
    /// The field's other tractor (Variation::alternate): its share not
    /// within [0, 1], or set without the tractor, its tire grades or a spin
    /// fuel within [0, 1]; or a tractor, governor or turbo the field's
    /// ranges and the class rules do not take, as the reference.
    kAlternate,
    /// The tiers (Variation::tiers): more than kMaxTiers, a tier without a
    /// puller or with a range the field's checks refuse, a boost where the
    /// field sets none, or more pullers in them than the field has.
    kTiers,
};

/// The first `count` pullers are the field; the rest are unused copies of
/// the reference (a puller has no empty state).
struct Field {
    std::array<Puller, event::kMaxPullers> pullers;
    int count = 0;
};

/// A field of `count` pullers for `seed`, each the reference varied within
/// `variation` and kept within the class's rules: the engine never makes
/// more PTO power than allowed and the tractor never weighs more. The same
/// seed gives the same field on every platform.
[[nodiscard]] std::optional<Field> generate(const Puller& reference, const Variation& variation,
                                            const rules::ClassRules& class_rules, int count,
                                            std::uint64_t seed) noexcept;

/// Where the sled stops when `puller` pulls it on `track`: the scripted
/// driver keeps pulling past the line until the sled stops, at the rules'
/// track length at the latest (or after their max duration). A tractor
/// tire touching a chalk line before the full-pull line ends it out of
/// bounds at 0 m. Nothing if the puller, sled, track or rules are invalid.
/// With `breakdown` (a counting pull at an event) the engine may break in
/// it (run::Breakdown). Runs a whole pull: for setup and scripted events,
/// not inside a frame.
[[nodiscard]] std::optional<run::Result> run_pull(
    const Puller& puller, const sled::Params& sled, const track::Params& track,
    const run::Rules& rules, std::optional<run::Breakdown> breakdown = std::nullopt) noexcept;

/// As run_pull(), with the pull's data log in `log` as the tractor's logger
/// records it (session::PullLog, a sample every session::kLogInterval_s and
/// one where the pull ended), for reading a scripted pull's log.
[[nodiscard]] std::optional<run::Result> logged_pull(const Puller& puller, const sled::Params& sled,
                                                     const track::Params& track,
                                                     const run::Rules& rules,
                                                     session::PullLog& log) noexcept;

[[nodiscard]] std::optional<ParamError> validate(const Puller& reference,
                                                 const Variation& variation,
                                                 const rules::ClassRules& class_rules,
                                                 int count) noexcept;

/// A puller's best gear on a sled and how far it got there [m].
struct GearTrial {
    int gear = 0;
    double distance_m = 0.0;
    /// The hand throttle it went furthest at (driver::Plan::throttle).
    double throttle = 1.0;
};

/// The hand throttles a driver tries each gear at: eased, where a lower
/// governed speed spins the tires less on a soft track, and full. On a tie
/// the full one.
inline constexpr std::array<double, 2> kTrialThrottles = {0.85, 1.0};

/// A gear trial that takes the sled no further than this has not got it
/// going [m]: on a heavy, wet track the start is all the gears show.
inline constexpr double kGetsTheSledGoing_m = 2.0;

/// The gear among `lowest` to `highest`, each at the kTrialThrottles, that
/// takes `puller` furthest on this
/// sled and track: what a driver who reads the track right picks. When no
/// gear gets the sled going (kGetsTheSledGoing_m), the lowest: it pulls
/// hardest, where a tie would otherwise go to the gear that merely jolts the
/// sled a little further. Runs a pull per gear; for setup, not inside a
/// frame.
[[nodiscard]] std::optional<GearTrial> best_gear_trial(const Puller& puller,
                                                       const sled::Params& sled,
                                                       const track::Params& track, int lowest,
                                                       int highest,
                                                       const run::Rules& rules) noexcept;
/// The gear for the day from the trials: `best`, unless it did not get the
/// sled going (short of kGetsTheSledGoing_m), then `lowest`, the lowest
/// gear's own trial (its gear and how far it went).
[[nodiscard]] GearTrial gear_for_the_day(const GearTrial& best, const GearTrial& lowest) noexcept;
/// best_gear_trial()'s gear.
[[nodiscard]] std::optional<int> best_gear(const Puller& puller, const sled::Params& sled,
                                           const track::Params& track, int lowest, int highest,
                                           const run::Rules& rules) noexcept;

/// The driver's guess: the best gear as often as they read the track
/// right, otherwise one gear off (within `lowest` to `highest`).
[[nodiscard]] int guess_gear(const Puller& puller, int best, int lowest, int highest,
                             math::SplitMix64& random) noexcept;

/// Whether a driver picks their gear again for a pull on `now`, having
/// picked it for `geared_for`: in a pull-off, when the sled has been made
/// heavier since (its box, its knives' number or depth or where its
/// push-down starts), the
/// teams see it and gear for it, as they did for the day.
[[nodiscard]] bool gears_again(event::PullKind kind, const sled::Params& geared_for,
                               const sled::Params& now) noexcept;

/// Where a crew may set the weights for the day (vehicle::Tuning::
/// ballast_position, 0 rearmost to 1 foremost): on a grippy track the
/// rear tires have grip to spare and the weights go forward to keep the
/// nose down; on a loose one further back.
inline constexpr std::array<double, 4> kWeightPositions = {0.25, 0.5, 0.75, 1.0};

/// The weights are tried on the day's sled made this many pull-off steps
/// heavier: the sled the operator soon sets, where the weights show.
inline constexpr int kWeightsSteps = 4;

/// Whether `puller`'s tractor has weights to set.
[[nodiscard]] bool sets_weights(const Puller& puller) noexcept;

/// `puller` with its weights at kWeightPositions[`index`].
[[nodiscard]] Puller with_weights(const Puller& puller, std::size_t index) noexcept;

/// The best of the weights' `reached_m` (one trial pull per
/// kWeightPositions): the furthest; on a tie (full pulls, which show no
/// difference) the one nearest `as_built` (0 rearmost to 1 foremost).
[[nodiscard]] std::size_t best_weights(const std::array<double, kWeightPositions.size()>& reached_m,
                                       double as_built) noexcept;

/// The weights a driver sets for the day: the best as often as they read
/// the track right, otherwise one position off.
[[nodiscard]] std::size_t guess_weights(const Puller& puller, std::size_t best,
                                        math::SplitMix64& random) noexcept;

/// `puller` (its gear and throttle for the day set) with the weights the
/// driver sets for `sled` and `track`: a trial pull per kWeightPositions on
/// `sled` kWeightsSteps heavier,
/// then guess_weights. `puller` unchanged if it has no weights to set;
/// nothing if a trial is refused. Runs a pull per position; for setup, not
/// inside a frame.
[[nodiscard]] std::optional<Puller> weights_for_the_day(const Puller& puller,
                                                        const sled::Params& sled,
                                                        const track::Params& track,
                                                        const run::Rules& rules,
                                                        math::SplitMix64& random) noexcept;

/// The engine's settings a crew sets for the day (vehicle::Tuning), in the
/// order it tries them: a coordinate search, one setting at a time with
/// the others as already set. Not the wastegate: a cap on the boost only
/// takes power (it saves the engine, engine::Durability), so a team
/// pulling for distance leaves it open.
enum class EngineSetting : std::uint8_t { kFuelCurve, kWater, kMixture };
inline constexpr std::array<EngineSetting, 3> kEngineSettings = {
    EngineSetting::kFuelCurve, EngineSetting::kWater, EngineSetting::kMixture};
/// The most steps a setting has (vehicle::kWaterSteps, kMixtureSteps).
inline constexpr std::size_t kMaxEngineSteps = 4;

/// How many steps `setting` has (vehicle::kFuelCurveSteps, kWaterSteps,
/// kMixtureSteps).
[[nodiscard]] std::size_t step_count(EngineSetting setting) noexcept;

/// Whether `puller`'s engine has `setting` to turn (engine::SettingRanges).
[[nodiscard]] bool sets_engine(const Puller& puller, EngineSetting setting) noexcept;

/// `tuning` with `setting` at its step `step` on `tractor`'s engine.
[[nodiscard]] vehicle::Tuning with_engine_step(const vehicle::Params& tractor,
                                               vehicle::Tuning tuning, EngineSetting setting,
                                               std::size_t step) noexcept;

/// The best of a setting's steps' `reached_m` (one trial pull per step,
/// the first `step_count` of them): the furthest; on a tie (full pulls)
/// the one nearest the engine as it comes on `tractor` (the fuel curve
/// even, the water nearest the pump's own flow, the mixture its own).
[[nodiscard]] std::size_t best_engine_step(const std::array<double, kMaxEngineSteps>& reached_m,
                                           const vehicle::Params& tractor,
                                           EngineSetting setting) noexcept;

/// The step a driver sets of `count`: the best as often as they read the
/// track right, otherwise one step off (as guess_weights).
[[nodiscard]] std::size_t guess_step(const Puller& puller, std::size_t best, std::size_t count,
                                     math::SplitMix64& random) noexcept;

/// `puller` (its gear, throttle and weights for the day set) with the
/// engine settings the crew sets for `sled` and `track`: each setting in
/// kEngineSettings's order its engine has, a trial pull per step on `sled`
/// kWeightsSteps heavier with the settings before it as set, then
/// guess_step. `puller` unchanged if its engine has no settings; nothing if
/// a trial is refused. Runs a pull per step; for setup, not inside a frame.
[[nodiscard]] std::optional<Puller> engine_for_the_day(const Puller& puller,
                                                       const sled::Params& sled,
                                                       const track::Params& track,
                                                       const run::Rules& rules,
                                                       math::SplitMix64& random) noexcept;

/// `puller` with each engine setting it has at the step that pulls `sled`
/// furthest, as engine_for_the_day but on `sled` itself and without a
/// guess: how far the settings can take a tractor (good_buy()).
[[nodiscard]] std::optional<Puller> best_engine(const Puller& puller, const sled::Params& sled,
                                                const track::Params& track,
                                                const run::Rules& rules) noexcept;

/// One pull as it goes for a scripted puller: the puller as they are on
/// it (grip and clutch timing), and the sled on the spot it ploughs.
struct ThisPull {
    Puller puller;
    sled::Params sled;
};

/// The puller and `sled` as they are on this pull, drawn within
/// `variation`.
[[nodiscard]] ThisPull on_this_pull(const Puller& puller, const sled::Params& sled,
                                    const PullToPull& variation, math::SplitMix64& random) noexcept;

/// The seed of `puller`'s crew's report before a pull at an event seeded
/// `event_seed`, with `pulls_seen` pulls pulled before it: a stream of its
/// own, apart from the gear guesses and the pulls.
[[nodiscard]] std::uint64_t crew_seed(std::uint64_t event_seed, int puller,
                                      int pulls_seen) noexcept;

/// What `puller`'s crew reports of `track` before a pull of `kind` with
/// `pulls_seen` pulls pulled before it, up to `rules`' full-pull line.
[[nodiscard]] crew::Report crew_report(const track::Model& track, event::PullKind kind,
                                       int pulls_seen, const run::Rules& rules,
                                       std::uint64_t seed) noexcept;

/// Where `puller`'s crew puts the sled across the lane from `report`:
/// crew::best_line_m within the start offsets `rules` allow the tractor.
[[nodiscard]] double crew_line(const crew::Report& report, const Puller& puller,
                               const run::Rules& rules) noexcept;

}  // namespace tp::field
