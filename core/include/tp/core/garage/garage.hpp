#pragma once

#include "tp/core/driveline/driveline.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/event/event.hpp"
#include "tp/core/rules/class_rules.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/core/vehicle/vehicle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tp::garage {

inline constexpr std::size_t kMaxUpgrades = 16;
inline constexpr std::size_t kMaxLevels = 12;
inline constexpr std::size_t kMaxChoices = 4;
inline constexpr std::size_t kMaxAlternatives = 4;
inline constexpr std::size_t kMaxModels = 8;
inline constexpr std::size_t kMaxPaints = 12;
inline constexpr std::size_t kMaxMaintenanceStages = 4;
/// An upgrade that belongs to no choice's alternative: it always counts.
inline constexpr int kNoChoice = -1;
/// An upgrade that starts from no other's level when bought (Upgrade::carries_from).
inline constexpr int kNoUpgrade = -1;
/// A career whose tractor is not bought yet (Career::model).
inline constexpr int kNoModel = -1;

/// What an upgrade changes on the tractor. Each level sets the part's value
/// outright, so the levels of different parts never interact:
enum class Part : std::uint8_t {
    /// The full-load torque, as a scale on the tractor's own curve (the
    /// injection pump and turbo set to the maker's figures, up to the
    /// class's PTO power).
    kEngineTorque,
    /// The rear tires' grade, a whole number (tire::with_grade, 0 the
    /// worst): worn tires, new ones, hand cut. The grade's grip is the
    /// tire's own, the same on whatever tractor (tire::Grades).
    kRearTireGrade,
    /// The free weight [kg] (chassis::with_free_weight): the tractor is at
    /// its class's mass with its weights fixed at the back; each level
    /// frees more of them to be moved, up to all of them.
    kBallastMass,
    /// The drawbar's height [m]: higher transfers more weight to the rear
    /// tires, up to the class's limit.
    kHitchHeight,
    /// How many gears the gearbox shifts down under load (a whole number;
    /// driveline::Params::load_downshift_gears), as often a pull as the
    /// tractor's driveline allows (load_shifts_per_pull).
    kLoadDownshift,
    /// The governor's rated speed [rad/s] (engine::with_rated_speed): full
    /// fuel up to a higher speed, the cut-off moved with it up to its stop
    /// (the class's unloaded engine speed), then the droop shortened: a
    /// pulling governor, so that under load the engine runs up against the
    /// limit.
    kRatedSpeed,
    /// The turbo's boost pressure at full boost [Pa] above the atmosphere
    /// (engine::with_boost_pressure): a bigger turbo, more torque at the
    /// top, coming later and slower.
    kBoostPressure,
    /// A water-cooled intercooler [K]: its tank's water at a pull's start
    /// (engine::ChargeAir::coolant_start_k), colder with ice; 0 the
    /// air-to-air intercooler as it comes. The tank (ChargeAir::
    /// tank_water_kg) sits fixed at the front
    /// (chassis::Params::coolant_tank_ahead_of_rear_axle_m), in place of
    /// the fixed front weight there, then of as much of its free weights
    /// (chassis::with_tank): list it after the free weight (kBallastMass).
    kCoolant,
    /// The adjustable fuel pump (engine::SettingRanges::fuel_curve_tilt): how
    /// far the puller may tilt the fuel curve, a share of the torque; 0
    /// fixed as it comes.
    kFuelCurve,
    /// An adjustable wastegate (engine::SettingRanges::wastegate_range): how
    /// far below the turbo's full boost the puller may cap it, a share; 0
    /// none.
    kWastegate,
    /// An adjustable water pump (engine::SettingRanges::water_max_kg_s): its
    /// most flow [kg/s]; 0 the engine's own fixed flow. Needs the engine's
    /// charge air model.
    kWaterPump,
    /// Custom map tuning (engine::SettingRanges::map_torque_gain): how much
    /// torque the sharpest map adds, a share; 0 the map as it comes, fixed.
    kMap,
    /// How many of the engine's turbo stages are fitted (a whole number from
    /// 1; engine::with_turbo_stages): each one more boost, coming in after
    /// the ones before it. List it after the turbo (kBoostPressure), whose
    /// pressure is all stages' together: the bigger turbo is a bigger first
    /// stage, and stays with the later ones off.
    kTurboStages,
    /// An adjustable mixture on methanol (engine::SettingRanges::
    /// leanest_fuel_per_air): the leanest it goes, fuel per kg of air; 0
    /// the engine's own, fixed.
    kMixture,
};

struct Level {
    /// The part's value at this level, in the part's unit (see Part).
    double value = 0.0;
    /// What this level costs, bought from the one below; level 0 is what
    /// the tractor starts with, and costs nothing [EUR].
    std::int64_t cost_eur = 0;
};

struct Upgrade {
    Part part = Part::kEngineTorque;
    std::array<Level, kMaxLevels> levels{};
    std::size_t level_count = 0;
    /// The choice and its alternative this upgrade belongs to (an engine's
    /// own build): it counts only while that alternative is fitted, and its
    /// levels stay bought while it is not. kNoChoice: it always counts.
    int choice = kNoChoice;
    int alternative = 0;
    /// The upgrade of the same part whose experience this one starts from
    /// when its alternative is bought (the 8.36 l's build from the 9.0 l's:
    /// the team knows the work): that upgrade's level less
    /// `carry_back_levels`, if higher than its own, held to the levels there
    /// are. Only at buying: fitting either alternative later changes nothing.
    /// kNoUpgrade: it starts from its own level.
    int carries_from = kNoUpgrade;
    int carry_back_levels = 0;
};

/// What a choice swaps on the tractor: a whole component, for one of the
/// same kind. The tractor's other parts stay as they are.
enum class Slot : std::uint8_t {
    /// engine::Params: another engine, or the same one with another turbo.
    kEngine,
    /// tire::Params, the rear tires: another grip, size of section or
    /// radius; the tractor rides on them (vehicle::with_rear_tire).
    kRearTire,
    /// driveline::Params: another gearbox or final drive.
    kDriveline,
};

/// One of a choice's alternatives: the component for the choice's slot (the
/// others are not read; the slot's must be there) and what it costs to buy.
struct Alternative {
    std::optional<engine::Params> engine;
    std::optional<tire::Params> rear_tire;
    std::optional<driveline::Params> driveline;
    /// Nothing for the first alternative, the one the tractor comes with
    /// [EUR].
    std::int64_t cost_eur = 0;
    /// The alternative of another choice this one is made for (a final
    /// drive for the tires it gears up for: suited()); kNoChoice: any.
    int suits_choice = kNoChoice;
    int suits_alternative = 0;
};

/// A part the player chooses rather than builds up: alternatives that are
/// each better somewhere (a turbo that boosts early or one with more top
/// power). Bought once, an alternative is owned for good and fitted or
/// taken off again as often as the player likes.
struct Choice {
    Slot slot = Slot::kEngine;
    std::array<Alternative, kMaxAlternatives> alternatives{};
    std::size_t alternative_count = 0;
};

/// The class's tractor dealer: the models a player buys their tractor in the
/// class as, and the paints. For now a model and a paint only change how
/// the tractor looks (the game draws them; the core counts their money):
/// each class's tractor pulls the same whatever its model.
struct Dealer {
    /// What each model costs [EUR]. None: the class's tractor comes with
    /// the career, as before there were dealers.
    std::array<std::int64_t, kMaxModels> model_cost_eur{};
    std::size_t model_count = 0;
    std::size_t paint_count = 0;
    /// Painting the tractor another colour after buying it [EUR]; the first
    /// colour comes with the tractor.
    std::int64_t paint_cost_eur = 0;
};

/// One stage of the engine's maintenance, with every stage before it
/// (oil and filters, then valves and injectors, ...): the deeper, the more
/// it takes off and the more it costs, never all of the wear.
struct MaintenanceStage {
    /// The share it takes off of the wear above the lasting wear
    /// (EngineWear), in (0, 1).
    double takes_off = 0.0;
    /// What it costs, with the stages before it [EUR].
    std::int64_t cost_eur = 0;
};

/// An engine's wear, 0 fresh to below 1 (engine::Durability), and the part
/// of it no maintenance takes off any more. Maintenance takes off a share
/// of the wear above that, and the share of it even the deepest stage
/// could not take off lasts from then on (after_maintenance), so an engine
/// maintained event after event still ages until a new one (or a rebuild
/// after a breakage) is due; a shallow stage leaves the rest for a deeper
/// one later.
struct EngineWear {
    double wear = 0.0;
    double lasting = 0.0;
};

/// What the class's garage does for a wearing engine (engine::Durability):
/// maintenance in stages between events, a rebuild after a breakage and a
/// new engine, the only ways to a fresh one. A garage whose tractor's engine,
/// or one it sells, wears must offer it (validate: kMaintenance); one
/// without stages offers none of it.
struct Maintenance {
    std::array<MaintenanceStage, kMaxMaintenanceStages> stages{};
    std::size_t stage_count = 0;
    /// A broken engine rebuilt [EUR]: wear back to 0.
    std::int64_t rebuild_cost_eur = 0;
    /// A new engine of the kind fitted [EUR]: wear back to 0.
    std::int64_t new_engine_cost_eur = 0;
    /// A team maintains its engine between events once this much wear has
    /// built up above its lasting wear, in (0, 1) (maintenance_due(): the
    /// rivals; the career simulation's player).
    double maintain_from = 0.0;
    /// The stage the rivals' teams then do (an index into the stages).
    std::size_t rivals_stage = 0;
    /// A team fits a new engine between events instead once the wear its
    /// maintenance can no longer take off (EngineWear::lasting) is this,
    /// in (0, 1) (the rivals; the career simulation's player).
    double new_engine_from = 0.0;

    [[nodiscard]] std::span<const MaintenanceStage> offer() const noexcept {
        return {stages.data(), stage_count};
    }
};

/// The garage's offer for one class: the parts the player can upgrade, each
/// from the level the tractor starts at, and the money a career starts with.
struct Catalogue {
    std::array<Upgrade, kMaxUpgrades> upgrades{};
    std::size_t count = 0;
    std::int64_t start_money_eur = 0;
    /// What a sponsor tops a new career's money up to after its first event
    /// [EUR] (sponsor()); 0 for no sponsor.
    std::int64_t sponsor_up_to_eur = 0;
    std::array<Choice, kMaxChoices> choices{};
    std::size_t choice_count = 0;
    Dealer dealer;
    Maintenance maintenance;

    [[nodiscard]] std::span<const Upgrade> offer() const noexcept {
        return {upgrades.data(), count};
    }
    [[nodiscard]] std::span<const Choice> choice_offer() const noexcept {
        return {choices.data(), choice_count};
    }
};

/// The player's money and how far each upgrade is bought (by the
/// catalogue's order). Plain data: it is saved and carries from season to
/// season.
struct Career {
    std::int64_t money_eur = 0;
    std::array<int, kMaxUpgrades> levels{};
    /// Each choice's fitted alternative (by the catalogue's order); one not
    /// owned counts as the first.
    std::array<int, kMaxChoices> fitted{};
    /// Each choice's alternatives bought, bit i for alternative i. The first
    /// is always owned, whatever its bit says.
    std::array<std::uint8_t, kMaxChoices> owned{};
    /// The dealer's model the tractor was bought as and its paint (by the
    /// dealer's order); kNoModel before it is bought.
    int model = kNoModel;
    int paint = 0;
    /// Each engine's wear, 0 fresh to below 1 (engine::Durability): by the
    /// alternative of the engine choice (engine_choice()), [0] with none.
    /// An engine not fitted keeps its wear.
    std::array<double, kMaxAlternatives> engine_wear{};
    /// Each engine's lasting wear (EngineWear::lasting), as engine_wear,
    /// never above it.
    std::array<double, kMaxAlternatives> engine_lasting{};
    /// Whether the player has maintained an engine since the last event:
    /// once between events (after_event() clears it).
    bool maintained = false;
    /// Whether the career's first event is behind it, and with it the
    /// sponsor (sponsor()).
    bool sponsored = false;
};

enum class ParamError : std::uint8_t {
    /// More than kMaxUpgrades upgrades or kMaxChoices choices.
    kTooMany,
    kNoLevels,
    kNotFinite,
    kCostNegative,
    kFirstLevelNotFree,
    kStartMoneyNegative,
    kSponsorNegative,
    /// Two upgrades of one part that could count at once: the same part
    /// is allowed twice only for different alternatives of one choice.
    kPartTwice,
    /// A choice without alternatives, or more than kMaxAlternatives.
    kNoAlternatives,
    /// An upgrade belongs to a choice or alternative there is not, or an
    /// alternative is made for one there is not (or for its own choice).
    kNoSuchAlternative,
    /// A level gives a tractor that is not valid (e.g. a gear count the
    /// gearbox does not have, a scale that breaks the torque curve).
    kValueInvalid,
    /// A level gives a tractor the class does not allow.
    kOutsideTheClass,
    /// A dealer with more than kMaxModels models or kMaxPaints paints,
    /// models without paints, or a cost below 0.
    kDealer,
    /// An upgrade carries from one there is not, from itself, from another
    /// part, or back a negative number of levels; or it belongs to no
    /// choice's alternative (it is never bought as one).
    kCarry,
    /// Maintenance stages beyond kMaxMaintenanceStages, a share not in
    /// (0, 1), shares or costs that do not rise stage by stage, or a cost
    /// below 0, a maintain_from or new_engine_from not in (0, 1) or no such
    /// rivals' stage; or
    /// none for an engine that wears.
    kMaintenance,
    /// An intercooler's tank (Part::kCoolant) listed before the free
    /// weight (Part::kBallastMass): the tank takes its mass from the
    /// weights, so it must come after them.
    kTankBeforeWeights,
    /// The turbo stages (Part::kTurboStages) listed before the turbo
    /// (Part::kBoostPressure), whose pressure is all stages' together.
    kStagesBeforeTurbo,
};

/// Whether, with every combination of the choices' alternatives fitted,
/// every level of every upgrade, together with every other upgrade's
/// highest level, gives a valid tractor within the class, and the money
/// adds up. That covers every combination because each of the class's
/// limits (rules::check) reads one part alone, or rises with each of its
/// parts: the mass the ballast, the PTO power the torque and the rated
/// speed (more of either never gives less power), the engine speed the
/// rated speed, the hitch the drawbar. A rule coupling parts any other way
/// (power to weight) would need every combination checked. The
/// alternatives are few (at most kMaxAlternatives^kMaxChoices
/// combinations), so each is tried.
[[nodiscard]] std::optional<ParamError> validate(const Catalogue& catalogue,
                                                 const vehicle::Params& tractor,
                                                 const rules::ClassRules& class_rules) noexcept;

/// Whether `maintenance` is refused (ParamError::kMaintenance; validate()
/// checks it too).
[[nodiscard]] bool maintenance_refused(const Maintenance& maintenance) noexcept;

/// A career at its start: the catalogue's start money, every part at level 0,
/// each choice's first alternative fitted.
[[nodiscard]] Career new_career(const Catalogue& catalogue) noexcept;

/// `tractor` with each choice's fitted alternative put in, then the career's
/// level of every upgrade that counts (each held to the levels there are);
/// nothing if the result is not a valid tractor.
[[nodiscard]] std::optional<vehicle::Params> equipped(const vehicle::Params& tractor,
                                                      const Catalogue& catalogue,
                                                      const Career& career) noexcept;

/// What the crew chief advises fitting: alternative `alternative` of
/// choice `choice`, made for what is fitted where the one fitted now is
/// not.
struct Advice {
    std::size_t choice = 0;
    std::size_t alternative = 0;
};

/// The first choice whose fitted alternative is made for another choice's
/// alternative that is not fitted (Alternative::suits_choice), with the
/// alternative of it made for what is fitted there (owned or not: the crew
/// says what suits, the player buys it); nothing when everything fitted
/// suits, or no alternative suits.
[[nodiscard]] std::optional<Advice> advice(const Catalogue& catalogue,
                                           const Career& career) noexcept;

/// How far the tractor as fitted is built, 0 to 1: what the career has
/// spent on the alternatives fitted and on the upgrades that count with them
/// (counts()), over what all of that costs fully built. A part not fitted
/// (the other engine, its build) does not count either way: switched to it,
/// the share is of its own route. 1 when there is nothing to buy.
[[nodiscard]] double build_share(const Catalogue& catalogue, const Career& career) noexcept;

/// Whether every upgrade is at its highest level and every alternative is
/// owned.
[[nodiscard]] bool fully_upgraded(const Catalogue& catalogue, const Career& career) noexcept;

enum class BuyError : std::uint8_t {
    kNoSuchUpgrade,
    kTopLevel,
    kNotEnoughMoney,
    /// The alternative is owned already.
    kOwned,
    /// Maintenance on an engine with no wear to take off.
    kNotWorn,
    /// Maintenance a second time between events.
    kMaintained,
};

/// Whether alternative `alternative` of choice `choice` is owned (the first
/// always is).
[[nodiscard]] bool owns(const Career& career, std::size_t choice, std::size_t alternative) noexcept;

/// The alternative of choice `choice` the tractor has fitted: the career's,
/// or the first if that is not owned or not there.
[[nodiscard]] std::size_t fitted(const Catalogue& catalogue, const Career& career,
                                 std::size_t choice) noexcept;

/// Whether upgrade `upgrade` counts on the tractor as fitted: it belongs to
/// no choice, or its alternative is fitted.
[[nodiscard]] bool counts(const Catalogue& catalogue, const Career& career,
                          std::size_t upgrade) noexcept;

/// Buys the next level of upgrade `upgrade`, paying its cost; the career is
/// unchanged if that cannot be done.
std::optional<BuyError> buy(Career& career, const Catalogue& catalogue,
                            std::size_t upgrade) noexcept;

/// Buys alternative `alternative` of choice `choice`, paying its cost, and
/// fits it; each upgrade belonging to it that carries from another
/// (Upgrade::carries_from) starts from that one's level less its
/// carry_back_levels. The career is unchanged if that cannot be done
/// (kNoSuchUpgrade: no such choice or alternative).
std::optional<BuyError> buy_alternative(Career& career, const Catalogue& catalogue,
                                        std::size_t choice, std::size_t alternative) noexcept;

/// Whether the career has to buy its tractor before it can pull: the
/// dealer sells models and none is bought yet.
[[nodiscard]] bool needs_tractor(const Catalogue& catalogue, const Career& career) noexcept;

/// What model `model` costs a career with `money_eur`: its price, but the
/// cheapest model is never dearer than all the money there is (the dealer
/// takes what the player has rather than leave them without a tractor).
[[nodiscard]] std::int64_t model_price_eur(const Catalogue& catalogue, std::size_t model,
                                           std::int64_t money_eur) noexcept;

/// Buys the career's tractor as model `model` in paint `paint`, paying
/// model_price_eur; once (kOwned after). The career is unchanged if that
/// cannot be done (kNoSuchUpgrade: no such model or paint).
std::optional<BuyError> buy_model(Career& career, const Catalogue& catalogue, std::size_t model,
                                  std::size_t paint) noexcept;

/// Paints the bought tractor in paint `paint`, paying the dealer's paint
/// cost (kOwned: it is that colour already, or no tractor is bought yet).
std::optional<BuyError> repaint(Career& career, const Catalogue& catalogue,
                                std::size_t paint) noexcept;

enum class FitError : std::uint8_t {
    kNoSuchAlternative,
    kNotOwned,
};

/// Fits alternative `alternative` of choice `choice`, which must be owned;
/// free, and as often as the player likes. The alternative taken off keeps
/// its upgrades' levels.
std::optional<FitError> fit(Career& career, const Catalogue& catalogue, std::size_t choice,
                            std::size_t alternative) noexcept;

/// The first choice whose slot is the engine (Slot::kEngine); none if the
/// tractor's engine is not a choice.
[[nodiscard]] std::optional<std::size_t> engine_choice(const Catalogue& catalogue) noexcept;

/// The fitted engine's wear (Career::engine_wear).
[[nodiscard]] double engine_wear(const Catalogue& catalogue, const Career& career) noexcept;
/// The fitted engine's wear and lasting wear.
[[nodiscard]] EngineWear engine_condition(const Catalogue& catalogue,
                                          const Career& career) noexcept;

/// `engine` after maintenance stage `stage` of `maintenance`: that share
/// off the wear above the lasting wear; of that wear, the share even the
/// deepest stage leaves lasts from now on, whichever stage is done.
[[nodiscard]] EngineWear after_maintenance(const Maintenance& maintenance, std::size_t stage,
                                           EngineWear engine) noexcept;

/// Whether a team fits a new engine between events: its lasting wear is
/// new_engine_from (the rivals; the career simulation's player).
[[nodiscard]] bool new_engine_due(const Maintenance& maintenance, EngineWear engine) noexcept;
/// Whether a team maintains between events: maintain_from of wear has
/// built up above the lasting wear (the rivals; the career simulation's
/// player does its deepest stage then).
[[nodiscard]] bool maintenance_due(const Maintenance& maintenance, EngineWear engine) noexcept;

/// Maintains the fitted engine with stage `stage` (which includes the
/// stages before it): after_maintenance(), paying its cost. Once between events
/// (Career::maintained). The career is unchanged if that cannot be done
/// (kNoSuchUpgrade: no such stage; kNotWorn: no wear above the lasting
/// wear; kMaintained: maintained already since the last event).
std::optional<BuyError> maintain(Career& career, const Catalogue& catalogue,
                                 std::size_t stage) noexcept;

/// A rival team's engine after the team's upkeep between events, by the
/// player's rules: a new engine once new_engine_due(), else the rivals'
/// stage once maintenance_due(), else as it is. The rivals pay nothing:
/// their money is not modelled.
[[nodiscard]] EngineWear rival_upkeep(const Maintenance& maintenance, EngineWear engine) noexcept;

/// Fits a new engine of the kind fitted, paying its cost: wear and lasting
/// wear 0, whether or not the player has maintained (kNoSuchUpgrade: the
/// garage sells none; kNotWorn: the fitted one is fresh).
std::optional<BuyError> new_engine(Career& career, const Catalogue& catalogue) noexcept;

/// After an event: the fitted engine's wear as the event left it
/// (`wear_after`; a rebuilt engine's lasting wear goes with it), a rebuild
/// paid for each of its `breakages` (the engine is rebuilt after the
/// event, whatever the money: a team short of it pays what it has), and
/// the player may maintain again. Returns what was paid [EUR].
std::int64_t after_event(Career& career, const Catalogue& catalogue, double wear_after,
                         int breakages) noexcept;

/// After the career's first event, once: a sponsor tops its money up to the
/// catalogue's sponsor_up_to_eur, so that any result pays for a first part;
/// one with as much already gets nothing, and neither does any later event.
/// Returns what was given [EUR].
std::int64_t sponsor(Career& career, const Catalogue& catalogue) noexcept;

/// What an event pays for `standing`: `by_place[place - 1]` [EUR], nothing
/// past the list, when disqualified or for a did-not-start.
[[nodiscard]] std::int64_t prize_eur(std::span<const std::int64_t> by_place,
                                     const event::Standing& standing) noexcept;

/// What a season pays for finishing `place` in its championship (1 the
/// champion): `by_place[place - 1]` [EUR], nothing past the list.
[[nodiscard]] std::int64_t season_prize_eur(std::span<const std::int64_t> by_place,
                                            int place) noexcept;

}  // namespace tp::garage
