#include "tp/data/career/career_sim.hpp"

#include "tp/core/garage/garage.hpp"
#include "tp/data/career/career_loader.hpp"
#include "tp/data/season/season_loader.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <stdexcept>

namespace tp::data {
namespace {

data::SeasonDefinition season_named(const char* file) {
    auto season = data::load_season(std::filesystem::path{TP_DATA_DIR} / "seasons" / file);
    if (!season) {
        throw std::runtime_error(season.error().message);
    }
    return season.value();
}

// A season's field: eleven rivals, two guests and the player.
constexpr int kLastPlace = 14;
// From this event on (counted from 1) a new tractor is no longer last,
// but for two events where the player reads the track wrong.
constexpr int kOffTheBottomBy = 6;
constexpr int kLastPlacesAllowed = 2;
// Its average place over the season's last events: out of the bottom
// three, about mid-field.
constexpr std::size_t kLateEvents = 3;
constexpr double kLateAveragePlace = 11.0;
// One season is noisy (a track read wrong), so the average is over a few.
constexpr std::array<std::uint64_t, 3> kSeeds{0, 1, 2};
// What the shipped career brings into each class (tp_pull career).
constexpr std::int64_t kIntoSport25_eur = 0;
constexpr std::int64_t kIntoSport45_eur = 0;

// A class's first season as the career simulation's player pulls it, from
// a new tractor and the money a career brings up from the class below
// (tp_pull career): at the back at first, then off the bottom within about
// half a season and about mid-field in the event results by its end.
void expect_first_season_climbs(const char* file, std::int64_t money_eur) {
    const SeasonDefinition d = season_named(file);
    double late = 0.0;
    for (const std::uint64_t seed : kSeeds) {
        garage::Career career = garage::new_career(d.garage.catalogue);
        career.money_eur = money_eur;
        const auto seasons = simulate_level(d, career, 1, seed);
        if (!seasons || seasons->empty()) {
            ADD_FAILURE() << file << ": the season was refused";
            return;
        }
        const SimSeason& s = seasons->front();
        ASSERT_GE(s.events, kOffTheBottomBy);
        int last = 0;
        for (int e = kOffTheBottomBy - 1; e < s.events; ++e) {
            last += s.places.at(static_cast<std::size_t>(e)) >= kLastPlace ? 1 : 0;
        }
        EXPECT_LE(last, kLastPlacesAllowed) << file << ", seed " << seed;
        for (std::size_t i = 0; i < kLateEvents; ++i) {
            late += s.places.at(static_cast<std::size_t>(s.events) - 1 - i);
        }
    }
    EXPECT_LE(late / static_cast<double>(kLateEvents * kSeeds.size()), kLateAveragePlace) << file;
}

TEST(CareerSim, ASport25TractorGetsOffTheBottomOfItsFirstPromoSeason) {
    expect_first_season_climbs("sport_2500_promo.toml", kIntoSport25_eur);
}

TEST(CareerSim, ASport45TractorGetsOffTheBottomOfItsFirstPromoSeason) {
    expect_first_season_climbs("sport_4500_promo.toml", kIntoSport45_eur);
}

// What the shipped career brings into the Supersport 4.5 t and the Pro
// Stock (tp_pull career, seed 0). Copied, not derived: deriving them would
// play the whole career below first. They may drift as the classes below
// change, even by half, and change nothing: each class's dealer takes all
// the money (K-22), so the class starts from nothing either way.
constexpr std::int64_t kIntoSupersport45_eur = 141910;
constexpr std::int64_t kIntoProStock_eur = 82850;
// The Super Stock's a round guess about as much, not the tool's.
constexpr std::int64_t kIntoSuperStock_eur = 90000;
// Their promo level is two seasons, and a player is promoted about half
// built (owner): the rest of the garage is bought over the top seasons.
// The band is loose: the seeds draw other fields than the tool's.
constexpr int kPromoSeasons = 2;
constexpr double kPromotedShareMin = 0.35;
constexpr double kPromotedShareMax = 0.65;
// The last championship place that moves up in the shipped career.
int promotion_place() {
    const auto career =
        load_career(std::filesystem::path{TP_DATA_DIR} / "careers" / "tractor_path.toml");
    if (!career) {
        throw std::runtime_error(career.error().message);
    }
    return career.value().ladder.promotion_place;
}

void expect_promoted_about_half_built(const char* file, std::int64_t money_eur,
                                      int worst_place = kLastPlace) {
    const SeasonDefinition d = season_named(file);
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        garage::Career career = garage::new_career(d.garage.catalogue);
        career.money_eur = money_eur;
        const auto seasons = simulate_level(d, career, kPromoSeasons, seed);
        if (!seasons || seasons->size() != static_cast<std::size_t>(kPromoSeasons)) {
            ADD_FAILURE() << file << ": the seasons were refused";
            return;
        }
        const double share = seasons->back().garage_share;
        EXPECT_GE(share, kPromotedShareMin) << file << ", seed " << seed;
        EXPECT_LE(share, kPromotedShareMax) << file << ", seed " << seed;
        EXPECT_LE(seasons->back().championship_place, worst_place) << file << ", seed " << seed;
    }
}

// Promo is easier than top: there to learn the tractor and start its
// upgrades, not to be stuck in for a third season (owner).
TEST(CareerSim, ASupersport45PlayerIsPromotedAboutHalfBuilt) {
    expect_promoted_about_half_built("supersport_4500_promo.toml", kIntoSupersport45_eur,
                                     promotion_place());
}

TEST(CareerSim, AProStockPlayerIsPromotedAboutHalfBuilt) {
    expect_promoted_about_half_built("pro_stock_promo.toml", kIntoProStock_eur);
}

TEST(CareerSim, ASuperStockPlayerIsPromotedAboutHalfBuilt) {
    expect_promoted_about_half_built("super_stock_promo.toml", kIntoSuperStock_eur);
}

// The player's places over a season at each seed, all summed.
int places_over_the_seeds(const SeasonDefinition& d, double track_reading) {
    int sum = 0;
    for (const std::uint64_t seed : kSeeds) {
        garage::Career career = garage::new_career(d.garage.catalogue);
        const auto seasons = simulate_level(d, career, 1, seed, track_reading);
        if (!seasons || seasons->empty()) {
            ADD_FAILURE() << "the season was refused";
            return 0;
        }
        for (int e = 0; e < seasons->front().events; ++e) {
            sum += seasons->front().places.at(static_cast<std::size_t>(e));
        }
    }
    return sum;
}

TEST(CareerSim, APlayerWhoReadsTheTrackRightPlacesHigher) {
    const SeasonDefinition d = season_named("sport_2500_promo.toml");
    EXPECT_LT(places_over_the_seeds(d, 1.0), places_over_the_seeds(d, 0.0));
}

}  // namespace
}  // namespace tp::data
