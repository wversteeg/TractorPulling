#pragma once

#include "tp/core/garage/garage.hpp"
#include "tp/data/files.hpp"
#include "tp/data/result.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace tp::data {

/// How the game names an upgrade and each of its levels.
struct UpgradeText {
    std::string name;
    std::vector<std::string> level_labels;
    /// Names the upgrade had before (`formerly` in the file): a save that
    /// knows it by one of them still finds it (career_from_names).
    std::vector<std::string> former_names;
};

/// How the game names a choice and each of its alternatives.
struct ChoiceText {
    std::string name;
    std::vector<std::string> alternative_labels;
};

/// How the game shows a model the dealer sells: its name, the look the
/// game draws it in (`style`, the game's own names) and a line about it.
struct ModelText {
    std::string name;
    std::string style;
    std::string about;
};

/// A paint the dealer offers: its name and its colours, "#rrggbb" each
/// (the body, the trim and the rims).
struct PaintText {
    std::string name;
    std::string paint;
    std::string trim;
    std::string rims;
};

/// A garage file (see data/garages/): the catalogue, and its names in the
/// catalogue's order.
struct GarageDefinition {
    garage::Catalogue catalogue;
    /// The class's tractors come with a data logger (`[garage]
    /// data_logger`, false if absent): the game offers each pull's data
    /// log (session::PullLog) after it. A front-end feature, not a rule.
    bool data_logger = false;
    std::vector<UpgradeText> texts;
    std::vector<ChoiceText> choice_texts;
    std::vector<ModelText> model_texts;
    std::vector<PaintText> paint_texts;
    /// The maintenance stages' names, in their order.
    std::vector<std::string> stage_names;
};

/// A garage from TOML text; `source_name` names it in error messages, and
/// the component files its choices name are read through `read`, relative
/// to `base_directory`. Refuses an unknown part or slot, a part listed
/// twice where both could count, a level or alternative without its value
/// (or file), cost or label, a negative cost, a first level or alternative
/// that costs anything, more upgrades, levels, choices or alternatives than
/// the catalogue holds, a name used twice, an upgrade naming a choice or
/// alternative there is not, and a component file that does not load (with
/// that file's own message). Its dealer (`[garage.dealer]`, optional) must
/// list 1 to garage::kMaxModels models, each with a name, style, cost_eur
/// and about, and 1 to garage::kMaxPaints paints, each with a name and
/// three "#rrggbb" colours; no name twice, no negative cost. Its
/// maintenance (`[garage.maintenance]`, optional, for engines that wear)
/// must list 1 to garage::kMaxMaintenanceStages stages, each with a name,
/// takes_off (a share in (0, 1)) and cost_eur, each taking off more and
/// costing more than the one before, and the rebuild_cost_eur and
/// new_engine_cost_eur (0 or more). Whether the levels fit a tractor and
/// its class is garage::validate's (the season loader checks).
[[nodiscard]] Result<GarageDefinition> parse_garage(std::string_view toml_text,
                                                    std::string_view source_name,
                                                    std::string_view base_directory,
                                                    const ReadFile& read);

/// As parse_garage, the files from the disk relative to the working
/// directory.
[[nodiscard]] Result<GarageDefinition> parse_garage(std::string_view toml_text,
                                                    std::string_view source_name);

/// As parse_garage, reading the file through `read` (see files.hpp).
[[nodiscard]] Result<GarageDefinition> load_garage(std::string_view path, const ReadFile& read);

}  // namespace tp::data
