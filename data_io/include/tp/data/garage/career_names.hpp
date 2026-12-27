#pragma once

#include "tp/core/garage/garage.hpp"
#include "tp/data/garage/garage_loader.hpp"
#include "tp/data/season/season_save.hpp"

#include <string>
#include <vector>

namespace tp::data {

/// The career's upgrade levels, choices, model, paint and engines' wear by
/// the garage's names for them,
/// as a save keeps them (money and the career's ladder are left as they
/// are in `out`).
void name_career(const garage::Career& career, const GarageDefinition& garage, SavedCareer& out);

/// A career from `saved`'s money, upgrades, choices, model and paint,
/// matched by name to `garage` (an upgrade by its name or a former one): an
/// upgrade, choice or alternative the garage does not offer is left behind,
/// one it offers that was not saved starts at its first level or
/// alternative, and a fitted alternative not owned gives way to the first.
/// A level past its top is held to it (garage::equipped). A model the
/// dealer does not sell is not bought (and a paint it does not offer is its
/// first); a save from before the dealers (no SavedLook) has the dealer's
/// first model. An engine's wear goes to the engine of its name; an engine
/// the garage does not have is left behind, one not saved is fresh.
[[nodiscard]] garage::Career career_from_names(const SavedCareer& saved,
                                               const GarageDefinition& garage);

/// `career`, bought in garage `from`, carried into garage `to` by name (as
/// a save is read): a new class's tractor keeps what fits it (its model
/// too, if the dealer sells one by that name).
[[nodiscard]] garage::Career carry_career(const garage::Career& career,
                                          const GarageDefinition& from, const GarageDefinition& to);

/// The player's tractor in a class and the ones parked in the others.
struct ClassTractors {
    garage::Career career;
    std::vector<SavedTractor> parked;
};

/// The player moving from class `from_class` (`career`, bought in garage
/// `from`, with the tractors `parked` in other classes) to class `to_class`
/// (garage `to`): each class has its own tractor. The one left is parked
/// by name; the one parked in the new class comes back as it was left; in
/// a class not pulled in yet the career starts anew (garage::new_career):
/// no part carries from another class, and its tractor is not bought yet
/// (the class's dealer sells it: garage::needs_tractor). The money is one
/// wallet: it goes along as it is.
[[nodiscard]] ClassTractors switch_class(const garage::Career& career, const GarageDefinition& from,
                                         const std::string& from_class,
                                         std::vector<SavedTractor> parked,
                                         const GarageDefinition& to, const std::string& to_class);

/// A saved career in class `to_class` (garage `to`). Saved in that class (or
/// before saves named one), it is `saved` by name (career_from_names). Saved
/// in a class the career no longer has, the player moves as switch_class()
/// moves them: that class's tractor is parked, the new class's comes back or
/// is still to buy, and the wallet goes along, filled up to the garage's
/// start money: there is no class below to earn it in.
[[nodiscard]] ClassTractors career_in_class(const SavedCareer& saved, const GarageDefinition& to,
                                            const std::string& to_class);

}  // namespace tp::data
