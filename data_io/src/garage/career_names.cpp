#include "tp/data/garage/career_names.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tp::data {

namespace {

// The engines' names in `garage`, in Career::engine_wear's order: the
// engine choice's alternatives, or "" for the one engine where it is no
// choice.
std::vector<std::string> engine_names(const GarageDefinition& garage) {
    const std::optional<std::size_t> choice = garage::engine_choice(garage.catalogue);
    if (!choice || *choice >= garage.choice_texts.size()) {
        return {""};
    }
    return garage.choice_texts[*choice].alternative_labels;
}

}  // namespace

void name_career(const garage::Career& career, const GarageDefinition& garage, SavedCareer& out) {
    out.upgrades.clear();
    for (std::size_t i = 0; i < garage.texts.size() && i < garage::kMaxUpgrades; ++i) {
        out.upgrades.push_back({.name = garage.texts[i].name, .level = career.levels.at(i)});
    }
    out.choices.clear();
    for (std::size_t c = 0; c < garage.choice_texts.size() && c < garage::kMaxChoices; ++c) {
        const std::vector<std::string>& labels = garage.choice_texts[c].alternative_labels;
        SavedChoice choice{.name = garage.choice_texts[c].name,
                           .fitted = labels.at(garage::fitted(garage.catalogue, career, c)),
                           .owned = {}};
        // The first comes with the tractor: only those bought are kept.
        for (std::size_t a = 1; a < labels.size(); ++a) {
            if (garage::owns(career, c, a)) {
                choice.owned.push_back(labels[a]);
            }
        }
        out.choices.push_back(std::move(choice));
    }
    const auto model = static_cast<std::size_t>(career.model);
    const auto paint = static_cast<std::size_t>(career.paint);
    out.look =
        SavedLook{.model = career.model != garage::kNoModel && model < garage.model_texts.size()
                               ? garage.model_texts[model].name
                               : "",
                  .paint = paint < garage.paint_texts.size() ? garage.paint_texts[paint].name : ""};
    out.maintained = career.maintained;
    out.sponsored = career.sponsored;
    out.engine_wear.clear();
    const std::vector<std::string> engines = engine_names(garage);
    for (std::size_t e = 0; e < engines.size() && e < garage::kMaxAlternatives; ++e) {
        if (career.engine_wear.at(e) > 0.0) {
            out.engine_wear.push_back({.engine = engines[e],
                                       .wear = career.engine_wear.at(e),
                                       .lasting = career.engine_lasting.at(e)});
        }
    }
}

namespace {

// Saved choice `saved` into choice `c` of `career`, which `labels` name.
void read_choice(const SavedChoice& saved, std::size_t c, const std::vector<std::string>& labels,
                 garage::Career& career) {
    for (std::size_t a = 1; a < labels.size() && a < garage::kMaxAlternatives; ++a) {
        if (std::ranges::find(saved.owned, labels[a]) != saved.owned.end()) {
            career.owned.at(c) = static_cast<std::uint8_t>(career.owned.at(c) | (1U << a));
        }
    }
    const auto fitted = std::ranges::find(labels, saved.fitted);
    const auto alternative = static_cast<std::size_t>(fitted - labels.begin());
    if (fitted != labels.end() && garage::owns(career, c, alternative)) {
        career.fitted.at(c) = static_cast<int>(alternative);
    }
}

// The model and paint `look` names in `garage`, into `career`: before the
// dealers (no look), the tractor the player had, as the first model; a
// model the dealer does not sell, none (to buy again); a paint it does not
// offer, its first.
void read_look(const std::optional<SavedLook>& look, const GarageDefinition& garage,
               garage::Career& career) {
    const std::vector<ModelText>& models = garage.model_texts;
    const std::vector<PaintText>& paints = garage.paint_texts;
    career.model = garage::kNoModel;
    career.paint = 0;
    if (models.empty()) {
        return;
    }
    if (!look) {
        career.model = 0;
        return;
    }
    const auto model = std::ranges::find(models, look->model, &ModelText::name);
    if (model != models.end()) {
        career.model = static_cast<int>(model - models.begin());
    }
    const auto paint = std::ranges::find(paints, look->paint, &PaintText::name);
    if (paint != paints.end()) {
        career.paint = static_cast<int>(paint - paints.begin());
    }
}

}  // namespace

garage::Career career_from_names(const SavedCareer& saved, const GarageDefinition& garage) {
    garage::Career career{.money_eur = saved.money_eur,
                          .levels = {},
                          .fitted = {},
                          .owned = {},
                          .model = garage::kNoModel,
                          .paint = 0,
                          .engine_wear = {},
                          .engine_lasting = {},
                          .maintained = saved.maintained,
                          .sponsored = saved.sponsored};
    read_look(saved.look, garage, career);
    // An engine the garage does not have is left behind; one not saved is
    // fresh.
    const std::vector<std::string> engines = engine_names(garage);
    for (const SavedWear& worn : saved.engine_wear) {
        const auto engine = std::ranges::find(engines, worn.engine);
        const auto e = static_cast<std::size_t>(engine - engines.begin());
        if (engine != engines.end() && e < garage::kMaxAlternatives) {
            career.engine_wear.at(e) = worn.wear;
            career.engine_lasting.at(e) = std::clamp(worn.lasting, 0.0, worn.wear);
        }
    }
    for (const SavedUpgrade& upgrade : saved.upgrades) {
        for (std::size_t i = 0; i < garage.texts.size() && i < garage::kMaxUpgrades; ++i) {
            const UpgradeText& text = garage.texts[i];
            if (text.name == upgrade.name ||
                std::ranges::find(text.former_names, upgrade.name) != text.former_names.end()) {
                // Held to this garage's top: a class with fewer stages of
                // the part (Sport 4.5 t's free weight into Supersport's), or
                // a garage that has lost stages since the save.
                const int top = static_cast<int>(garage.catalogue.upgrades.at(i).level_count) - 1;
                career.levels.at(i) = std::clamp(upgrade.level, 0, std::max(top, 0));
            }
        }
    }
    for (const SavedChoice& choice : saved.choices) {
        for (std::size_t c = 0; c < garage.choice_texts.size() && c < garage::kMaxChoices; ++c) {
            if (garage.choice_texts[c].name == choice.name) {
                read_choice(choice, c, garage.choice_texts[c].alternative_labels, career);
            }
        }
    }
    return career;
}

garage::Career carry_career(const garage::Career& career, const GarageDefinition& from,
                            const GarageDefinition& to) {
    SavedCareer named;
    named.money_eur = career.money_eur;
    name_career(career, from, named);
    return career_from_names(named, to);
}

namespace {

// switch_class(), the tractor left behind already by name in `left`.
ClassTractors move_to_class(const SavedCareer& left, const std::string& from_class,
                            std::vector<SavedTractor> parked, const GarageDefinition& to,
                            const std::string& to_class) {
    std::erase_if(parked, [&](const SavedTractor& t) {
        return t.class_name == from_class || t.class_name.empty();
    });
    // A class not pulled in yet: its own tractor, bought from its dealer
    // (garage::buy_model) as it comes. No part carries from another class:
    // each class's parts are its own (game choice).
    ClassTractors out{.career = garage::new_career(to.catalogue), .parked = {}};
    out.career.model = garage::kNoModel;
    for (const SavedTractor& kept : parked) {
        if (kept.class_name == to_class) {
            SavedCareer back = left;
            back.upgrades = kept.upgrades;
            back.choices = kept.choices;
            back.look = kept.look;
            back.engine_wear = kept.engine_wear;
            out.career = career_from_names(back, to);
        }
    }
    // One wallet, one break between events and one sponsor, whatever the
    // class.
    out.career.money_eur = left.money_eur;
    out.career.maintained = left.maintained;
    out.career.sponsored = left.sponsored;
    std::erase_if(parked, [&](const SavedTractor& t) { return t.class_name == to_class; });
    parked.push_back({.class_name = from_class,
                      .upgrades = left.upgrades,
                      .choices = left.choices,
                      .look = left.look,
                      .engine_wear = left.engine_wear});
    out.parked = std::move(parked);
    return out;
}

}  // namespace

ClassTractors switch_class(const garage::Career& career, const GarageDefinition& from,
                           const std::string& from_class, std::vector<SavedTractor> parked,
                           const GarageDefinition& to, const std::string& to_class) {
    SavedCareer left;
    name_career(career, from, left);
    left.money_eur = career.money_eur;
    left.maintained = career.maintained;
    left.sponsored = career.sponsored;
    return move_to_class(left, from_class, std::move(parked), to, to_class);
}

ClassTractors career_in_class(const SavedCareer& saved, const GarageDefinition& to,
                              const std::string& to_class) {
    if (saved.class_name.empty() || to_class.empty() || saved.class_name == to_class) {
        return {.career = career_from_names(saved, to), .parked = saved.other_tractors};
    }
    ClassTractors moved =
        move_to_class(saved, saved.class_name, saved.other_tractors, to, to_class);
    if (garage::needs_tractor(to.catalogue, moved.career)) {
        moved.career.money_eur = std::max(moved.career.money_eur, to.catalogue.start_money_eur);
    }
    return moved;
}

}  // namespace tp::data
