#include "tp/core/garage/garage.hpp"

#include "tp/core/chassis/chassis.hpp"
#include "tp/core/engine/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace tp::garage {

namespace {

// `tractor` with the range of the engine setting `part` (kFuelCurve,
// kWastegate, kWaterPump, kMap or kMixture) set to `value`; nothing if the engine cannot
// take it (engine::validate).
std::optional<vehicle::Params> with_setting_range(const vehicle::Params& tractor, Part part,
                                                  double value) noexcept {
    vehicle::Params out = tractor;
    engine::SettingRanges& ranges = out.engine.settings;
    if (part == Part::kFuelCurve) {
        ranges.fuel_curve_tilt = value;
    } else if (part == Part::kWastegate) {
        ranges.wastegate_range = value;
    } else if (part == Part::kMap) {
        ranges.map_torque_gain = value;
    } else if (part == Part::kMixture) {
        ranges.leanest_fuel_per_air = value;
    } else {
        ranges.water_max_kg_s = value;
    }
    if (engine::validate(out.engine)) {
        return std::nullopt;
    }
    return out;
}

// The tire at grade `value` (a whole number from 0); nothing if it has no
// such grade.
std::optional<tire::Params> tire_at_grade(const tire::Params& tire, double value) noexcept {
    if (value != std::floor(value) || value < 0.0 ||
        value >= static_cast<double>(tire::kMaxGrades)) {
        return std::nullopt;
    }
    return tire::with_grade(tire, static_cast<std::size_t>(value));
}

// `tractor` with the first `value` of its engine's turbo stages; nothing if
// it is not a whole number or the engine has no such stages.
std::optional<vehicle::Params> with_stages(const vehicle::Params& tractor, double value) noexcept {
    if (value != std::floor(value) || value < 1.0 ||
        value > static_cast<double>(engine::kMaxTurboStages)) {
        return std::nullopt;
    }
    const std::optional<engine::Params> engine =
        engine::with_turbo_stages(tractor.engine, static_cast<std::size_t>(value));
    if (!engine) {
        return std::nullopt;
    }
    vehicle::Params out = tractor;
    out.engine = *engine;
    return out;
}

// `tractor` with `part` set to `value`; nothing if it cannot be.
std::optional<vehicle::Params> with_part(const vehicle::Params& tractor, Part part,
                                         double value) noexcept {
    if (!std::isfinite(value)) {
        return std::nullopt;
    }
    vehicle::Params out = tractor;
    switch (part) {
        case Part::kEngineTorque: {
            const std::optional<engine::Params> engine =
                engine::with_torque_scale(tractor.engine, value);
            if (!engine || value <= 0.0) {
                return std::nullopt;
            }
            out.engine = *engine;
            break;
        }
        case Part::kRearTireGrade: {
            const std::optional<tire::Params> graded = tire_at_grade(out.rear_tire, value);
            if (!graded) {
                return std::nullopt;
            }
            out.rear_tire = *graded;
            break;
        }
        case Part::kBallastMass:
            // The tractor's weights, free to move up to all of them.
            if (value < 0.0 || value > tractor.chassis.ballast.mass_kg) {
                return std::nullopt;
            }
            out.chassis = chassis::with_free_weight(tractor.chassis, value);
            break;
        case Part::kHitchHeight:
            out.chassis.hitch_height_m = value;
            break;
        case Part::kLoadDownshift:
            if (value != std::floor(value) || value < 0.0 ||
                value > static_cast<double>(driveline::kMaxGears)) {
                return std::nullopt;
            }
            out.driveline.load_downshift_gears = static_cast<int>(value);
            break;
        case Part::kRatedSpeed: {
            const std::optional<engine::Params> engine =
                engine::with_rated_speed(tractor.engine, value);
            if (!engine) {
                return std::nullopt;
            }
            out.engine = *engine;
            break;
        }
        case Part::kBoostPressure: {
            const std::optional<engine::Params> engine =
                engine::with_boost_pressure(tractor.engine, value);
            if (!engine) {
                return std::nullopt;
            }
            out.engine = *engine;
            break;
        }
        case Part::kTurboStages:
            return with_stages(tractor, value);
        case Part::kCoolant: {
            if (value == 0.0) {
                break;
            }
            if (value < 0.0 || !tractor.engine.charge_air ||
                tractor.engine.charge_air->tank_water_kg <= 0.0) {
                return std::nullopt;
            }
            out.engine.charge_air->coolant_start_k = value;
            if (engine::validate(out.engine)) {
                return std::nullopt;
            }
            out.chassis =
                chassis::with_tank(tractor.chassis, tractor.engine.charge_air->tank_water_kg,
                                   tractor.chassis.coolant_tank_ahead_of_rear_axle_m);
            break;
        }
        case Part::kFuelCurve:
        case Part::kWastegate:
        case Part::kWaterPump:
        case Part::kMap:
        case Part::kMixture:
            return with_setting_range(tractor, part, value);
    }
    return out;
}

// `tractor` with `alternative` in `slot`; nothing if it has no component
// for the slot.
std::optional<vehicle::Params> with_alternative(const vehicle::Params& tractor, Slot slot,
                                                const Alternative& alternative) noexcept {
    vehicle::Params out = tractor;
    switch (slot) {
        case Slot::kEngine:
            if (!alternative.engine) {
                return std::nullopt;
            }
            out.engine = *alternative.engine;
            break;
        case Slot::kRearTire:
            if (!alternative.rear_tire) {
                return std::nullopt;
            }
            if (const std::optional<vehicle::Params> on_them =
                    vehicle::with_rear_tire(tractor, *alternative.rear_tire)) {
                out = *on_them;
            } else {
                return std::nullopt;
            }
            break;
        case Slot::kDriveline:
            if (!alternative.driveline) {
                return std::nullopt;
            }
            out.driveline = *alternative.driveline;
            break;
    }
    return out;
}

bool alternatives_valid(const Choice& choice) noexcept {
    return choice.alternative_count >= 1 && choice.alternative_count <= kMaxAlternatives;
}

int level_of(const Upgrade& upgrade, const Career& career, std::size_t index) noexcept {
    const int top = static_cast<int>(upgrade.level_count) - 1;
    return std::clamp(career.levels[index], 0, std::max(top, 0));
}

bool levels_valid(const Upgrade& upgrade) noexcept {
    return upgrade.level_count >= 1 && upgrade.level_count <= kMaxLevels;
}

// Whether upgrades `a` and `b` can both count at once: unless they belong to
// different alternatives of one choice.
bool can_count_together(const Upgrade& a, const Upgrade& b) noexcept {
    return a.choice == kNoChoice || a.choice != b.choice || a.alternative == b.alternative;
}

// Whether upgrade `upgrade`'s choice and alternative are in the catalogue.
bool owner_valid(const Catalogue& catalogue, const Upgrade& upgrade) noexcept {
    if (upgrade.choice == kNoChoice) {
        return true;
    }
    if (upgrade.choice < 0 || static_cast<std::size_t>(upgrade.choice) >= catalogue.choice_count) {
        return false;
    }
    const Choice& choice = catalogue.choices[static_cast<std::size_t>(upgrade.choice)];
    return upgrade.alternative >= 0 &&
           static_cast<std::size_t>(upgrade.alternative) < choice.alternative_count;
}

// What is wrong with upgrade `i` alone, or with it beside the ones before.
std::optional<ParamError> upgrade_error(const Catalogue& catalogue, std::size_t i) noexcept {
    const std::span<const Upgrade> offer = catalogue.offer();
    const Upgrade& upgrade = offer[i];
    if (!owner_valid(catalogue, upgrade)) {
        return ParamError::kNoSuchAlternative;
    }
    if (!levels_valid(upgrade)) {
        return ParamError::kNoLevels;
    }
    const std::span<const Level> levels{upgrade.levels.data(), upgrade.level_count};
    if (!std::ranges::all_of(levels, [](const Level& l) { return std::isfinite(l.value); })) {
        return ParamError::kNotFinite;
    }
    if (std::ranges::any_of(levels, [](const Level& l) { return l.cost_eur < 0; })) {
        return ParamError::kCostNegative;
    }
    if (levels.front().cost_eur != 0) {
        return ParamError::kFirstLevelNotFree;
    }
    const auto before = offer.first(i);
    if (std::ranges::any_of(before, [&](const Upgrade& u) {
            return u.part == upgrade.part && can_count_together(u, upgrade);
        })) {
        return ParamError::kPartTwice;
    }
    if (upgrade.part == Part::kBallastMass &&
        std::ranges::any_of(before, [](const Upgrade& u) { return u.part == Part::kCoolant; })) {
        return ParamError::kTankBeforeWeights;
    }
    if (upgrade.part == Part::kBoostPressure && std::ranges::any_of(before, [](const Upgrade& u) {
            return u.part == Part::kTurboStages;
        })) {
        return ParamError::kStagesBeforeTurbo;
    }
    return std::nullopt;
}

// Whether upgrade `i` carries from nothing, or from another upgrade of the
// same part, back zero levels or more, and belongs to an alternative it is
// bought with.
bool carry_valid(const Catalogue& catalogue, std::size_t i) noexcept {
    const Upgrade& upgrade = catalogue.upgrades[i];
    if (upgrade.carries_from == kNoUpgrade) {
        return true;
    }
    if (upgrade.carries_from < 0 ||
        static_cast<std::size_t>(upgrade.carries_from) >= catalogue.count ||
        static_cast<std::size_t>(upgrade.carries_from) == i) {
        return false;
    }
    const Upgrade& from = catalogue.upgrades[static_cast<std::size_t>(upgrade.carries_from)];
    return from.part == upgrade.part && upgrade.carry_back_levels >= 0 &&
           upgrade.carry_back_levels < static_cast<int>(kMaxLevels) && upgrade.choice != kNoChoice;
}

// Whether every alternative made for another choice's alternative names
// one there is, in another choice.
bool suits_valid(const Catalogue& catalogue) noexcept {
    for (std::size_t c = 0; c < catalogue.choice_count; ++c) {
        const Choice& choice = catalogue.choices[c];
        for (std::size_t a = 0; a < choice.alternative_count && a < kMaxAlternatives; ++a) {
            const Alternative& alternative = choice.alternatives[a];
            if (alternative.suits_choice == kNoChoice) {
                continue;
            }
            if (alternative.suits_choice < 0 ||
                static_cast<std::size_t>(alternative.suits_choice) >= catalogue.choice_count ||
                static_cast<std::size_t>(alternative.suits_choice) == c) {
                return false;
            }
            const Choice& other =
                catalogue.choices[static_cast<std::size_t>(alternative.suits_choice)];
            if (alternative.suits_alternative < 0 ||
                static_cast<std::size_t>(alternative.suits_alternative) >=
                    other.alternative_count) {
                return false;
            }
        }
    }
    return true;
}

// What is wrong with choice `choice`'s alternatives, apart from the tractor
// they give.
std::optional<ParamError> choice_error(const Choice& choice) noexcept {
    if (!alternatives_valid(choice)) {
        return ParamError::kNoAlternatives;
    }
    const std::span<const Alternative> alternatives{choice.alternatives.data(),
                                                    choice.alternative_count};
    if (std::ranges::any_of(alternatives, [](const Alternative& a) { return a.cost_eur < 0; })) {
        return ParamError::kCostNegative;
    }
    if (alternatives.front().cost_eur != 0) {
        return ParamError::kFirstLevelNotFree;
    }
    return std::nullopt;
}

// Fits the next combination of alternatives into `career` (the first choice
// counting fastest); false once every combination has been.
bool next_fitting(const Catalogue& catalogue, Career& career) noexcept {
    for (std::size_t c = 0; c < catalogue.choice_count; ++c) {
        ++career.fitted[c];
        if (static_cast<std::size_t>(career.fitted[c]) < catalogue.choices[c].alternative_count) {
            return true;
        }
        career.fitted[c] = 0;
    }
    return false;
}

// Whether, with `fitting`'s alternatives fitted, each upgrade's every level
// beside every other's highest gives a valid tractor within the class.
std::optional<ParamError> fitting_error(const Catalogue& catalogue, const Career& fitting,
                                        const vehicle::Params& tractor,
                                        const rules::ClassRules& class_rules) noexcept {
    const std::span<const Upgrade> offer = catalogue.offer();
    Career top = fitting;
    for (std::size_t i = 0; i < offer.size(); ++i) {
        top.levels[i] = static_cast<int>(offer[i].level_count) - 1;
    }
    // The tractor with nothing but the choices, then each level in turn.
    for (std::size_t i = 0; i <= offer.size(); ++i) {
        const std::size_t level_count = i < offer.size() ? offer[i].level_count : 1;
        for (std::size_t l = 0; l < level_count; ++l) {
            Career career = top;
            if (i < offer.size()) {
                career.levels[i] = static_cast<int>(l);
            }
            const std::optional<vehicle::Params> built = equipped(tractor, catalogue, career);
            if (!built) {
                return ParamError::kValueInvalid;
            }
            if (!rules::check(class_rules, *built).ok()) {
                return ParamError::kOutsideTheClass;
            }
        }
    }
    return std::nullopt;
}

}  // namespace

namespace {

// Within its limits, every model with paints to choose from, no cost
// below 0.
bool dealer_error(const Dealer& dealer) noexcept {
    if (dealer.model_count > kMaxModels || dealer.paint_count > kMaxPaints ||
        (dealer.model_count > 0 && dealer.paint_count == 0) || dealer.paint_cost_eur < 0) {
        return true;
    }
    return std::ranges::any_of(std::span{dealer.model_cost_eur.data(), dealer.model_count},
                               [](std::int64_t cost_eur) { return cost_eur < 0; });
}

// Whether the tractor's engine, or any the garage sells, wears
// (engine::Durability).
bool engines_wear(const Catalogue& catalogue, const vehicle::Params& tractor) noexcept {
    if (tractor.engine.durability) {
        return true;
    }
    return std::ranges::any_of(catalogue.choice_offer(), [](const Choice& choice) {
        return std::ranges::any_of(
            std::span{choice.alternatives.data(), choice.alternative_count},
            [](const Alternative& a) { return a.engine && a.engine->durability; });
    });
}

}  // namespace

// Each stage takes off more and costs more than the one before it, never
// all of the wear.
bool maintenance_refused(const Maintenance& m) noexcept {
    if (m.stage_count > kMaxMaintenanceStages || m.rebuild_cost_eur < 0 ||
        m.new_engine_cost_eur < 0) {
        return true;
    }
    double takes_off = 0.0;
    std::int64_t cost_eur = -1;
    for (const MaintenanceStage& stage : m.offer()) {
        if (!(stage.takes_off > takes_off) || !(stage.takes_off < 1.0) ||
            stage.cost_eur <= cost_eur) {
            return true;
        }
        takes_off = stage.takes_off;
        cost_eur = stage.cost_eur;
    }
    // Written so that NaN is refused too.
    return m.stage_count > 0 &&
           (!(m.maintain_from > 0.0) || !(m.maintain_from < 1.0) || !(m.new_engine_from > 0.0) ||
            !(m.new_engine_from < 1.0) || m.rivals_stage >= m.stage_count);
}

std::optional<ParamError> validate(const Catalogue& catalogue, const vehicle::Params& tractor,
                                   const rules::ClassRules& class_rules) noexcept {
    if (catalogue.count > kMaxUpgrades || catalogue.choice_count > kMaxChoices) {
        return ParamError::kTooMany;
    }
    if (catalogue.start_money_eur < 0) {
        return ParamError::kStartMoneyNegative;
    }
    if (catalogue.sponsor_up_to_eur < 0) {
        return ParamError::kSponsorNegative;
    }
    if (dealer_error(catalogue.dealer)) {
        return ParamError::kDealer;
    }
    if (maintenance_refused(catalogue.maintenance) ||
        (catalogue.maintenance.stage_count == 0 && engines_wear(catalogue, tractor))) {
        return ParamError::kMaintenance;
    }
    for (const Choice& choice : catalogue.choice_offer()) {
        if (const std::optional<ParamError> error = choice_error(choice)) {
            return error;
        }
    }
    if (!suits_valid(catalogue)) {
        return ParamError::kNoSuchAlternative;
    }
    for (std::size_t i = 0; i < catalogue.count; ++i) {
        if (const std::optional<ParamError> error = upgrade_error(catalogue, i)) {
            return error;
        }
    }
    for (std::size_t i = 0; i < catalogue.count; ++i) {
        if (!carry_valid(catalogue, i)) {
            return ParamError::kCarry;
        }
    }
    // Every combination of alternatives, each owned so that it is fitted.
    Career fitting;
    fitting.owned.fill(std::numeric_limits<std::uint8_t>::max());
    for (bool more = true; more; more = next_fitting(catalogue, fitting)) {
        if (const std::optional<ParamError> error =
                fitting_error(catalogue, fitting, tractor, class_rules)) {
            return error;
        }
    }
    return std::nullopt;
}

Career new_career(const Catalogue& catalogue) noexcept {
    return {.money_eur = catalogue.start_money_eur,
            .levels = {},
            .fitted = {},
            .owned = {},
            .model = kNoModel,
            .paint = 0};
}

bool needs_tractor(const Catalogue& catalogue, const Career& career) noexcept {
    return catalogue.dealer.model_count > 0 && career.model == kNoModel;
}

std::int64_t model_price_eur(const Catalogue& catalogue, std::size_t model,
                             std::int64_t money_eur) noexcept {
    const Dealer& dealer = catalogue.dealer;
    if (model >= dealer.model_count || model >= kMaxModels) {
        return 0;
    }
    const std::int64_t cost_eur = dealer.model_cost_eur[model];
    const auto models = std::span{dealer.model_cost_eur.data(), dealer.model_count};
    const bool cheapest =
        std::ranges::all_of(models, [&](std::int64_t c) { return c >= cost_eur; });
    return cheapest ? std::min(cost_eur, std::max<std::int64_t>(money_eur, 0)) : cost_eur;
}

std::optional<BuyError> buy_model(Career& career, const Catalogue& catalogue, std::size_t model,
                                  std::size_t paint) noexcept {
    const Dealer& dealer = catalogue.dealer;
    if (model >= dealer.model_count || model >= kMaxModels || paint >= dealer.paint_count ||
        paint >= kMaxPaints) {
        return BuyError::kNoSuchUpgrade;
    }
    if (career.model != kNoModel) {
        return BuyError::kOwned;
    }
    const std::int64_t price_eur = model_price_eur(catalogue, model, career.money_eur);
    if (price_eur > career.money_eur) {
        return BuyError::kNotEnoughMoney;
    }
    career.money_eur -= price_eur;
    career.model = static_cast<int>(model);
    career.paint = static_cast<int>(paint);
    return std::nullopt;
}

std::optional<BuyError> repaint(Career& career, const Catalogue& catalogue,
                                std::size_t paint) noexcept {
    const Dealer& dealer = catalogue.dealer;
    if (paint >= dealer.paint_count || paint >= kMaxPaints) {
        return BuyError::kNoSuchUpgrade;
    }
    if (career.model == kNoModel || career.paint == static_cast<int>(paint)) {
        return BuyError::kOwned;
    }
    if (dealer.paint_cost_eur > career.money_eur) {
        return BuyError::kNotEnoughMoney;
    }
    career.money_eur -= dealer.paint_cost_eur;
    career.paint = static_cast<int>(paint);
    return std::nullopt;
}

std::optional<vehicle::Params> equipped(const vehicle::Params& tractor, const Catalogue& catalogue,
                                        const Career& career) noexcept {
    const std::span<const Upgrade> offer = catalogue.offer();
    if (offer.size() > kMaxUpgrades || catalogue.choice_count > kMaxChoices) {
        return std::nullopt;
    }
    vehicle::Params out = tractor;
    for (std::size_t c = 0; c < catalogue.choice_count; ++c) {
        const Choice& choice = catalogue.choices[c];
        if (!alternatives_valid(choice)) {
            return std::nullopt;
        }
        const std::optional<vehicle::Params> next =
            with_alternative(out, choice.slot, choice.alternatives[fitted(catalogue, career, c)]);
        if (!next) {
            return std::nullopt;
        }
        out = *next;
    }
    for (std::size_t i = 0; i < offer.size(); ++i) {
        const Upgrade& upgrade = offer[i];
        if (!levels_valid(upgrade) || !owner_valid(catalogue, upgrade)) {
            return std::nullopt;
        }
        if (!counts(catalogue, career, i)) {
            continue;
        }
        const Level& level = upgrade.levels[static_cast<std::size_t>(level_of(upgrade, career, i))];
        const std::optional<vehicle::Params> next = with_part(out, upgrade.part, level.value);
        if (!next) {
            return std::nullopt;
        }
        out = *next;
    }
    if (vehicle::validate(out)) {
        return std::nullopt;
    }
    return out;
}

namespace {

// Whether alternative `a` of a choice suits what `career` has fitted.
bool suits(const Catalogue& catalogue, const Career& career, const Alternative& a) noexcept {
    return a.suits_choice == kNoChoice ||
           fitted(catalogue, career, static_cast<std::size_t>(a.suits_choice)) ==
               static_cast<std::size_t>(a.suits_alternative);
}

}  // namespace

std::optional<Advice> advice(const Catalogue& catalogue, const Career& career) noexcept {
    for (std::size_t c = 0; c < catalogue.choice_count && c < kMaxChoices; ++c) {
        const Choice& choice = catalogue.choices[c];
        const std::size_t now = fitted(catalogue, career, c);
        if (suits(catalogue, career, choice.alternatives[now])) {
            continue;
        }
        for (std::size_t a = 0; a < choice.alternative_count && a < kMaxAlternatives; ++a) {
            if (a != now && choice.alternatives[a].suits_choice != kNoChoice &&
                suits(catalogue, career, choice.alternatives[a])) {
                return Advice{.choice = c, .alternative = a};
            }
        }
    }
    return std::nullopt;
}

double build_share(const Catalogue& catalogue, const Career& career) noexcept {
    std::int64_t total_eur = 0;
    std::int64_t spent_eur = 0;
    const std::span<const Upgrade> offer = catalogue.offer();
    for (std::size_t i = 0; i < offer.size(); ++i) {
        if (!counts(catalogue, career, i)) {
            continue;
        }
        for (std::size_t l = 1; l < offer[i].level_count && l < kMaxLevels; ++l) {
            total_eur += offer[i].levels[l].cost_eur;
            spent_eur += static_cast<int>(l) <= career.levels[i] ? offer[i].levels[l].cost_eur : 0;
        }
    }
    for (std::size_t c = 0; c < catalogue.choice_count && c < kMaxChoices; ++c) {
        const std::size_t a = fitted(catalogue, career, c);
        // The fitted alternative is owned (fitted() says the first when not).
        total_eur += catalogue.choices[c].alternatives[a].cost_eur;
        spent_eur += catalogue.choices[c].alternatives[a].cost_eur;
    }
    return total_eur > 0 ? static_cast<double>(spent_eur) / static_cast<double>(total_eur) : 1.0;
}

bool fully_upgraded(const Catalogue& catalogue, const Career& career) noexcept {
    const std::span<const Upgrade> offer = catalogue.offer();
    for (std::size_t i = 0; i < offer.size(); ++i) {
        if (career.levels[i] < static_cast<int>(offer[i].level_count) - 1) {
            return false;
        }
    }
    for (std::size_t c = 0; c < catalogue.choice_count; ++c) {
        for (std::size_t a = 0; a < catalogue.choices[c].alternative_count; ++a) {
            if (!owns(career, c, a)) {
                return false;
            }
        }
    }
    return true;
}

bool owns(const Career& career, std::size_t choice, std::size_t alternative) noexcept {
    if (alternative == 0) {
        return true;
    }
    if (choice >= kMaxChoices || alternative >= kMaxAlternatives) {
        return false;
    }
    return (career.owned[choice] & (1U << alternative)) != 0U;
}

std::size_t fitted(const Catalogue& catalogue, const Career& career, std::size_t choice) noexcept {
    if (choice >= catalogue.choice_count || choice >= kMaxChoices) {
        return 0;
    }
    const int wanted = career.fitted[choice];
    if (wanted < 0 ||
        static_cast<std::size_t>(wanted) >= catalogue.choices[choice].alternative_count ||
        !owns(career, choice, static_cast<std::size_t>(wanted))) {
        return 0;
    }
    return static_cast<std::size_t>(wanted);
}

bool counts(const Catalogue& catalogue, const Career& career, std::size_t upgrade) noexcept {
    if (upgrade >= catalogue.count || upgrade >= kMaxUpgrades) {
        return false;
    }
    const Upgrade& u = catalogue.upgrades[upgrade];
    return u.choice == kNoChoice ||
           (u.choice >= 0 && fitted(catalogue, career, static_cast<std::size_t>(u.choice)) ==
                                 static_cast<std::size_t>(u.alternative));
}

std::optional<BuyError> buy(Career& career, const Catalogue& catalogue,
                            std::size_t upgrade) noexcept {
    if (upgrade >= catalogue.count || upgrade >= kMaxUpgrades ||
        !levels_valid(catalogue.upgrades[upgrade])) {
        return BuyError::kNoSuchUpgrade;
    }
    const Upgrade& offered = catalogue.upgrades[upgrade];
    const int next = level_of(offered, career, upgrade) + 1;
    if (next >= static_cast<int>(offered.level_count)) {
        return BuyError::kTopLevel;
    }
    const std::int64_t cost_eur = offered.levels[static_cast<std::size_t>(next)].cost_eur;
    if (cost_eur > career.money_eur) {
        return BuyError::kNotEnoughMoney;
    }
    career.money_eur -= cost_eur;
    career.levels[upgrade] = next;
    return std::nullopt;
}

namespace {

// Each upgrade of alternative `alternative` of choice `choice` that carries
// from another starts from that one's level less its carry_back_levels.
void carry_levels(Career& career, const Catalogue& catalogue, std::size_t choice,
                  std::size_t alternative) noexcept {
    for (std::size_t i = 0; i < catalogue.count && i < kMaxUpgrades; ++i) {
        const Upgrade& upgrade = catalogue.upgrades[i];
        if (upgrade.carries_from < 0 ||
            static_cast<std::size_t>(upgrade.carries_from) >= catalogue.count ||
            upgrade.choice != static_cast<int>(choice) ||
            upgrade.alternative != static_cast<int>(alternative)) {
            continue;
        }
        const int from = career.levels[static_cast<std::size_t>(upgrade.carries_from)];
        const int top = static_cast<int>(upgrade.level_count) - 1;
        const int carried = std::clamp(from - upgrade.carry_back_levels, 0, top);
        career.levels[i] = std::max(career.levels[i], carried);
    }
}

}  // namespace

std::optional<BuyError> buy_alternative(Career& career, const Catalogue& catalogue,
                                        std::size_t choice, std::size_t alternative) noexcept {
    if (choice >= catalogue.choice_count || choice >= kMaxChoices ||
        alternative >= catalogue.choices[choice].alternative_count ||
        alternative >= kMaxAlternatives) {
        return BuyError::kNoSuchUpgrade;
    }
    if (owns(career, choice, alternative)) {
        return BuyError::kOwned;
    }
    const std::int64_t cost_eur = catalogue.choices[choice].alternatives[alternative].cost_eur;
    if (cost_eur > career.money_eur) {
        return BuyError::kNotEnoughMoney;
    }
    career.money_eur -= cost_eur;
    career.owned[choice] = static_cast<std::uint8_t>(career.owned[choice] | (1U << alternative));
    career.fitted[choice] = static_cast<int>(alternative);
    carry_levels(career, catalogue, choice, alternative);
    return std::nullopt;
}

std::optional<FitError> fit(Career& career, const Catalogue& catalogue, std::size_t choice,
                            std::size_t alternative) noexcept {
    if (choice >= catalogue.choice_count || choice >= kMaxChoices ||
        alternative >= catalogue.choices[choice].alternative_count) {
        return FitError::kNoSuchAlternative;
    }
    if (!owns(career, choice, alternative)) {
        return FitError::kNotOwned;
    }
    career.fitted[choice] = static_cast<int>(alternative);
    return std::nullopt;
}

std::optional<std::size_t> engine_choice(const Catalogue& catalogue) noexcept {
    for (std::size_t i = 0; i < catalogue.choice_count; ++i) {
        if (catalogue.choices.at(i).slot == Slot::kEngine) {
            return i;
        }
    }
    return std::nullopt;
}

namespace {

// The fitted engine's place in Career::engine_wear.
std::size_t engine_slot(const Catalogue& catalogue, const Career& career) noexcept {
    const std::optional<std::size_t> choice = engine_choice(catalogue);
    return choice ? fitted(catalogue, career, *choice) : 0;
}

}  // namespace

double engine_wear(const Catalogue& catalogue, const Career& career) noexcept {
    return career.engine_wear.at(engine_slot(catalogue, career));
}

EngineWear engine_condition(const Catalogue& catalogue, const Career& career) noexcept {
    const std::size_t slot = engine_slot(catalogue, career);
    return {.wear = career.engine_wear.at(slot), .lasting = career.engine_lasting.at(slot)};
}

EngineWear after_maintenance(const Maintenance& maintenance, std::size_t stage,
                             EngineWear engine) noexcept {
    const std::span<const MaintenanceStage> stages = maintenance.offer();
    if (stage >= stages.size()) {
        return engine;
    }
    const double lasting = std::min(engine.lasting, engine.wear);
    const double above = engine.wear - lasting;
    // Stages take off more the deeper they go: the last is the deepest.
    const double deepest = stages.back().takes_off;
    return {.wear = lasting + above * (1.0 - stages[stage].takes_off),
            .lasting = lasting + above * (1.0 - deepest)};
}

bool new_engine_due(const Maintenance& maintenance, EngineWear engine) noexcept {
    return maintenance.stage_count > 0 && engine.lasting >= maintenance.new_engine_from;
}

bool maintenance_due(const Maintenance& maintenance, EngineWear engine) noexcept {
    return maintenance.stage_count > 0 && engine.wear - engine.lasting >= maintenance.maintain_from;
}

std::optional<BuyError> maintain(Career& career, const Catalogue& catalogue,
                                 std::size_t stage) noexcept {
    const std::span<const MaintenanceStage> stages = catalogue.maintenance.offer();
    if (stage >= stages.size()) {
        return BuyError::kNoSuchUpgrade;
    }
    const std::size_t slot = engine_slot(catalogue, career);
    double& wear = career.engine_wear.at(slot);
    double& lasting = career.engine_lasting.at(slot);
    if (career.maintained) {
        return BuyError::kMaintained;
    }
    if (wear <= lasting) {
        return BuyError::kNotWorn;
    }
    const MaintenanceStage& done = stages[stage];
    if (career.money_eur < done.cost_eur) {
        return BuyError::kNotEnoughMoney;
    }
    career.money_eur -= done.cost_eur;
    const EngineWear after =
        after_maintenance(catalogue.maintenance, stage, {.wear = wear, .lasting = lasting});
    wear = after.wear;
    lasting = after.lasting;
    career.maintained = true;
    return std::nullopt;
}

EngineWear rival_upkeep(const Maintenance& maintenance, EngineWear engine) noexcept {
    if (new_engine_due(maintenance, engine)) {
        return {};
    }
    if (!maintenance_due(maintenance, engine)) {
        return engine;
    }
    return after_maintenance(maintenance, maintenance.rivals_stage, engine);
}

std::optional<BuyError> new_engine(Career& career, const Catalogue& catalogue) noexcept {
    if (catalogue.maintenance.stage_count == 0) {
        return BuyError::kNoSuchUpgrade;
    }
    const std::size_t slot = engine_slot(catalogue, career);
    if (career.engine_wear.at(slot) <= 0.0) {
        return BuyError::kNotWorn;
    }
    const std::int64_t cost_eur = catalogue.maintenance.new_engine_cost_eur;
    if (career.money_eur < cost_eur) {
        return BuyError::kNotEnoughMoney;
    }
    career.money_eur -= cost_eur;
    career.engine_wear.at(slot) = 0.0;
    career.engine_lasting.at(slot) = 0.0;
    return std::nullopt;
}

std::int64_t after_event(Career& career, const Catalogue& catalogue, double wear_after,
                         int breakages) noexcept {
    const std::size_t slot = engine_slot(catalogue, career);
    career.engine_wear.at(slot) = wear_after;
    // A rebuilt engine (wear 0) is fresh through and through.
    double& lasting = career.engine_lasting.at(slot);
    lasting = std::min(lasting, wear_after);
    career.maintained = false;
    std::int64_t paid_eur = 0;
    for (int i = 0; i < breakages; ++i) {
        const std::int64_t cost_eur = std::min(catalogue.maintenance.rebuild_cost_eur,
                                               std::max<std::int64_t>(career.money_eur, 0));
        career.money_eur -= cost_eur;
        paid_eur += cost_eur;
    }
    return paid_eur;
}

std::int64_t sponsor(Career& career, const Catalogue& catalogue) noexcept {
    if (career.sponsored) {
        return 0;
    }
    career.sponsored = true;
    const std::int64_t given_eur =
        std::max<std::int64_t>(catalogue.sponsor_up_to_eur - career.money_eur, 0);
    career.money_eur += given_eur;
    return given_eur;
}

std::int64_t prize_eur(std::span<const std::int64_t> by_place,
                       const event::Standing& standing) noexcept {
    if (standing.disqualified || standing.did_not_start || standing.place < 1 ||
        static_cast<std::size_t>(standing.place) > by_place.size()) {
        return 0;
    }
    return by_place[static_cast<std::size_t>(standing.place) - 1];
}

std::int64_t season_prize_eur(std::span<const std::int64_t> by_place, int place) noexcept {
    if (place < 1 || static_cast<std::size_t>(place) > by_place.size()) {
        return 0;
    }
    return by_place[static_cast<std::size_t>(place) - 1];
}

}  // namespace tp::garage
