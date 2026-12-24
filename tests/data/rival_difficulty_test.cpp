#include "tp/core/field/field.hpp"
#include "tp/core/field/live_season.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/garage/garage.hpp"
#include "tp/data/season/season_loader.hpp"
#include "tp/data/session/run_setup.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <tuple>

namespace tp::field {
namespace {

// The game's event (twelve competitors and two guests) at the season's
// first round, as shipped; a few seeds, each a different field. Places
// count the guests: a place is what the event pays by.
constexpr std::array<std::uint64_t, 3> kSeeds{1, 2, 3};
constexpr std::int64_t kSlice = 1'000'000;

data::SeasonDefinition season_named(const char* file) {
    auto season = data::load_season(std::filesystem::path{TP_DATA_DIR} / "seasons" / file);
    if (!season) {
        throw std::runtime_error(season.error().message);
    }
    return season.value();
}

data::SeasonDefinition club_season() {
    return season_named("club_season.toml");
}

// Where the player ends at the first event with this career's tractor,
// driving as the reference driver does and always in their best gear.
// The pulling gears the player tries: the field's (`lowest` 0), or these.
struct Gears {
    int lowest = 0;
    int highest = 0;
};

// Where `player`, its tractor set for `day`, ends at the season's next
// event, picking its best gear before every pull.
int played_place(const data::SeasonDefinition& d, LiveSeason& season, const Venue& day,
                 Puller player, Gears gears) {
    const data::EventDefinition& e = d.event;
    if (!season.start_event(day, player.tractor)) {
        throw std::runtime_error("the event was refused");
    }
    LiveEvent& event = *season.event();
    for (int guard = 0; guard < 10'000; ++guard) {
        switch (event.turn()) {
            case LiveEvent::Turn::kRivals:
                event.advance(kSlice);
                break;
            case LiveEvent::Turn::kPlayerPull: {
                const track::Params& track = event.venue().track;
                const int lowest = gears.lowest > 0 ? gears.lowest : e.variation.lowest_gear;
                const int highest = gears.lowest > 0 ? gears.highest : e.variation.highest_gear;
                const std::optional<GearTrial> trial = best_gear_trial(
                    player, event.sled(), track, lowest, highest, event.pull_rules());
                player.driver.gear = trial ? trial->gear : e.reference.driver.gear;
                player.driver.throttle = trial ? trial->throttle : 1.0;
                event.record_player(run_pull(player, event.sled(), track, event.pull_rules())
                                        .value_or(run::Result{}),
                                    player.driver.gear);
                break;
            }
            case LiveEvent::Turn::kPlayerDecision:
                event.decide_player(event.suggested_keep());
                break;
            case LiveEvent::Turn::kFinished:
                for (const event::Standing& s : event.standings()) {
                    if (s.puller == LiveSeason::kPlayer) {
                        return s.place;
                    }
                }
                throw std::runtime_error("the player has no place");
            case LiveEvent::Turn::kFailed:
                throw std::runtime_error("the event failed");
        }
    }
    throw std::runtime_error("the event did not finish");
}

int place(const data::SeasonDefinition& d, const garage::Career& career, std::uint64_t seed,
          Gears gears = {}) {
    const data::EventDefinition& e = d.event;
    const std::optional<LiveSeason> created = LiveSeason::create(
        e.rules, e.reference, e.variation, e.class_rules, e.pull_to_pull, d.points, e.game.pullers,
        static_cast<int>(d.rounds.size()), seed, e.game.season_guests());
    if (!created) {
        throw std::runtime_error("the season was refused");
    }
    const auto season = std::make_unique<LiveSeason>(*created);
    Puller player = season->player();
    const std::optional<vehicle::Params> tractor =
        garage::equipped(e.reference.tractor, d.garage.catalogue, career);
    if (!tractor) {
        throw std::runtime_error("the career's tractor was refused");
    }
    player.tractor = *tractor;
    // The weights set for the day as the field sets theirs, read right
    // (field::weights_for_the_day), in the tractor's best gear.
    const Venue day = data::venue(e.sled, d.rounds.front().track);
    {
        const int lowest = gears.lowest > 0 ? gears.lowest : e.variation.lowest_gear;
        const int highest = gears.lowest > 0 ? gears.highest : e.variation.highest_gear;
        const run::Rules trial_rules = trial_pull_rules(e.rules, day, e.rules.full_pull_m);
        if (const auto trial =
                best_gear_trial(player, day.sled, day.track, lowest, highest, trial_rules)) {
            Puller reading = player;
            reading.track_reading = 1.0;
            reading.driver.gear = trial->gear;
            reading.driver.throttle = trial->throttle;
            math::SplitMix64 unused{seed};
            if (const auto weighed =
                    weights_for_the_day(reading, day.sled, day.track, trial_rules, unused)) {
                player.tractor = weighed->tractor;
            }
        }
    }
    return played_place(d, *season, day, player, gears);
}

// Every part `steps` levels up from the start, or as far as it goes.
garage::Career levels_up(const garage::Catalogue& catalogue, int steps) {
    garage::Career career = garage::new_career(catalogue);
    for (std::size_t i = 0; i < catalogue.count; ++i) {
        const int top = static_cast<int>(catalogue.upgrades[i].level_count) - 1;
        career.levels[i] = std::min(steps, top);
    }
    return career;
}

constexpr int kFullyUpgraded = static_cast<int>(garage::kMaxLevels);

// The field spans the garage, one step above it: its weakest rivals about
// a new career's tractor with a level or two bought, its strongest about a
// fully upgraded one. So a new tractor starts at the back, climbs with
// every level, and a fully upgraded one is on the podium, though not
// always on top: the strongest few are close, and the spot on the track
// (field::PullToPull) decides between them. On the 15 t sled the push-down
// stops every tractor within a few metres of each other, so the field
// finishes closer than it did on a light sled, and a step in the garage
// is worth more places in the middle of the field.
struct Places {
    int best = 0;
    int worst = 0;
};

constexpr Places kNew{.best = 9, .worst = 14};
// One level up: the middle of the field, the top four on a good day, even
// second on the best.
constexpr Places kOneLevelUp{.best = 2, .worst = 13};
// The sled operator sets the sled for the field's average, so the field
// finishes close together: halfway may win on a good day.
constexpr Places kHalfway{.best = 1, .worst = 10};
constexpr Places kOnThePodium{.best = 1, .worst = 3};
// Halfway: every part at its second level of three or four.
constexpr int kHalfwayLevels = 2;

TEST(RivalDifficulty, ANewTractorStartsAtTheBackAndAFullyUpgradedOneIsOnThePodium) {
    const data::SeasonDefinition d = club_season();
    const garage::Catalogue& catalogue = d.garage.catalogue;
    const garage::Career full = levels_up(catalogue, kFullyUpgraded);
    ASSERT_TRUE(garage::fully_upgraded(catalogue, full));
    const auto expect_within = [](int place, Places places, std::uint64_t seed, const char* who) {
        EXPECT_GE(place, places.best) << who << ", seed " << seed;
        EXPECT_LE(place, places.worst) << who << ", seed " << seed;
    };
    for (const std::uint64_t seed : kSeeds) {
        expect_within(place(d, garage::new_career(catalogue), seed), kNew, seed, "new");
        expect_within(place(d, levels_up(catalogue, 1), seed), kOneLevelUp, seed, "one level up");
        expect_within(place(d, levels_up(catalogue, kHalfwayLevels), seed), kHalfway, seed,
                      "halfway");
        expect_within(place(d, full, seed), kOnThePodium, seed, "fully upgraded");
    }
}

// Past this share of the garage the player owns every choice's
// alternatives (Sport 4.5 t's 68 mm turbo).
constexpr double kOwnsTheChoicesFrom = 0.5;

// `career` with the owned alternatives of its choices (a turbo; an engine,
// tires and a final drive) that take the tractor furthest on the season's
// first track, in its best gear: the player fits them for the day. Every
// combination is tried; there are few. Combinations that full-pull the
// class's sled are told apart on a heavier one, as the day's sled will be.
constexpr int kTieBreakSteps = 4;
constexpr int kMostTieBreakSteps = 40;
garage::Career fitted_for_the_day(const data::SeasonDefinition& d, garage::Career career,
                                  Gears gears) {
    const data::EventDefinition& e = d.event;
    const garage::Catalogue& catalogue = d.garage.catalogue;
    if (catalogue.choice_count == 0) {
        return career;
    }
    const Venue venue = data::venue(e.sled, d.rounds.front().track);
    const run::Rules rules = trial_pull_rules(e.rules, venue, e.rules.full_pull_m);
    double furthest_m = -1.0;
    garage::Career best = career;
    garage::Career trying = career;
    trying.fitted.fill(0);
    for (bool more = true; more;) {
        bool owned = true;
        for (std::size_t c = 0; c < catalogue.choice_count; ++c) {
            owned = owned && garage::owns(career, c, static_cast<std::size_t>(trying.fitted.at(c)));
        }
        if (owned) {
            Puller puller = e.reference;
            puller.tractor = garage::equipped(e.reference.tractor, catalogue, trying)
                                 .value_or(e.reference.tractor);
            std::optional<GearTrial> trial = best_gear_trial(puller, venue.sled, venue.track,
                                                             gears.lowest, gears.highest, rules);
            // Full pulls tied: told apart on sleds kTieBreakSteps heavier at a
            // time, as long as it still full-pulls (data::simulate_level).
            double full_m = 0.0;
            for (int steps = kTieBreakSteps;
                 trial && trial->distance_m >= e.rules.full_pull_m && steps <= kMostTieBreakSteps;
                 steps += kTieBreakSteps) {
                full_m += trial->distance_m;
                trial = best_gear_trial(puller, sled::heavier(venue.sled, steps), venue.track,
                                        gears.lowest, gears.highest, rules);
            }
            if (trial) {
                trial->distance_m += full_m;
            }
            if (trial && trial->distance_m > furthest_m) {
                furthest_m = trial->distance_m;
                best = trying;
            }
        }
        // The next combination, the first choice counting fastest.
        more = false;
        for (std::size_t c = 0; c < catalogue.choice_count && !more; ++c) {
            if (static_cast<std::size_t>(++trying.fitted.at(c)) <
                catalogue.choices.at(c).alternative_count) {
                more = true;
            } else {
                trying.fitted.at(c) = 0;
            }
        }
    }
    return best;
}

// The best possible tractor's route: of the class garage fully bought, the
// alternatives that pull furthest (fitted_for_the_day), by choice.
std::array<int, garage::kMaxChoices> best_route(const data::SeasonDefinition& d, Gears gears) {
    const garage::Catalogue& catalogue = d.garage.catalogue;
    garage::Career full = garage::new_career(catalogue);
    for (std::size_t i = 0; i < catalogue.count; ++i) {
        full.levels.at(i) = static_cast<int>(catalogue.upgrades.at(i).level_count) - 1;
    }
    full.owned.fill(std::numeric_limits<std::uint8_t>::max());
    return fitted_for_the_day(d, full, gears).fitted;
}

// The best possible tractor (`route`) built to `share` of what it costs
// (garage::build_share): its upgrades to `share` of their levels, rounded
// to the nearest level, and from kOwnsTheChoicesFrom its alternatives owned
// and fitted (below that, the ones the tractor comes with). Parts off the
// route stay as they come: the other engine's build is not bought.
garage::Career share_up(const garage::Catalogue& catalogue, double share,
                        const std::array<int, garage::kMaxChoices>& route) {
    garage::Career career = garage::new_career(catalogue);
    career.fitted = route;
    if (share >= kOwnsTheChoicesFrom) {
        for (std::size_t c = 0; c < catalogue.choice_count; ++c) {
            career.owned.at(c) = static_cast<std::uint8_t>(
                career.owned.at(c) | (1U << static_cast<unsigned>(route.at(c))));
        }
    }
    for (std::size_t i = 0; i < catalogue.count; ++i) {
        const garage::Upgrade& upgrade = catalogue.upgrades.at(i);
        const bool on_route =
            upgrade.choice == garage::kNoChoice ||
            route.at(static_cast<std::size_t>(upgrade.choice)) == upgrade.alternative;
        if (on_route) {
            const int top = static_cast<int>(upgrade.level_count) - 1;
            career.levels.at(i) = static_cast<int>(std::lround(share * top));
        }
    }
    return career;
}

// Each career level's field, in share of the best possible tractor built
// (garage::build_share of its route; docs/career.md). The player picks their best of the pulling
// gears, as in the game.
constexpr Gears kPullingGears{.lowest = 5, .highest = 7};

struct Expectation {
    double share = 0.0;
    Places places;
};

void expect_level(const char* file, std::initializer_list<Expectation> expectations,
                  Gears gears = kPullingGears) {
    const data::SeasonDefinition d = season_named(file);
    const std::array<int, garage::kMaxChoices> route = best_route(d, gears);
    for (const Expectation& x : expectations) {
        for (const std::uint64_t seed : kSeeds) {
            const int at =
                place(d, fitted_for_the_day(d, share_up(d.garage.catalogue, x.share, route), gears),
                      seed, gears);
            EXPECT_GE(at, x.places.best) << file << ", share " << x.share << ", seed " << seed;
            EXPECT_LE(at, x.places.worst) << file << ", share " << x.share << ", seed " << seed;
        }
    }
}

// The standard class, the career's warming-up at one level: a new tractor
// finishes near the back, and about two thirds of the garage fights for
// the win (the top five). The sled set for the field's average, not its
// strongest, lets the weakest gain a place now and then.
TEST(RivalDifficulty, ANewStandardTractorIsNearTheBackAndTwoThirdsOfItsGarageWins) {
    expect_level("standard_3500.toml", {{.share = 0.0, .places = {.best = 11, .worst = 15}},
                                        {.share = 0.45, .places = {.best = 1, .worst = 7}},
                                        {.share = 0.66, .places = {.best = 1, .worst = 5}}});
}

// The Sport classes pull in tall, close gears (3rd to 8th), launching with
// the clutch eased back while the revs are low: a gear too tall for the
// track bogs or stalls, one too low spins out, and the powershift saves a
// tall gear at the end. The player picks their best of them.
constexpr Gears kSportGears{.lowest = 3, .highest = 8};

// The Sport 2.5 t class's two levels (promo and top), its own tractor and
// garage: a new Sport tractor finishes at the back of promo, a quarter of
// its garage is about the middle, a third about the top five, and a bit
// under half fights for the win; promo's winner
// starts at the back at top, and only a nearly or fully built tractor wins
// there.
TEST(RivalDifficulty, ANewSportTractorIsAtTheBackOfPromoAndAThirdOfItsGarageFightsForTheWin) {
    expect_level("sport_2500_promo.toml",
                 {{.share = 0.0, .places = {.best = 11, .worst = 14}},
                  {.share = 0.25, .places = {.best = 2, .worst = 10}},
                  {.share = 0.35, .places = {.best = 1, .worst = 7}},
                  {.share = 0.45, .places = {.best = 1, .worst = 3}}},
                 kSportGears);
}

TEST(RivalDifficulty, OnlyAFullyBuiltSportTractorWinsAtTop) {
    expect_level("sport_2500_top.toml",
                 {{.share = 0.45, .places = {.best = 12, .worst = 14}},
                  {.share = 0.8, .places = {.best = 1, .worst = 10}},
                  {.share = 1.0, .places = {.best = 1, .worst = 2}}},
                 kSportGears);
}

// The Sport 4.5 t class's two levels, its own tractor and garage: a new
// tractor is at the back of promo and about two thirds of its garage wins
// it; promo's winner is at the back at top, where about 90 % of the
// garage is about the front half, winning now and then, and only a fully
// built tractor is sure of the podium.
TEST(RivalDifficulty, ANewSport45TractorIsAtTheBackOfPromoAndTwoThirdsWinIt) {
    expect_level("sport_4500_promo.toml",
                 {{.share = 0.0, .places = {.best = 8, .worst = 14}},
                  {.share = 0.45, .places = {.best = 1, .worst = 10}},
                  {.share = 0.66, .places = {.best = 1, .worst = 3}}},
                 kSportGears);
}

TEST(RivalDifficulty, OnlyAFullyBuiltSport45TractorIsSureToWinAtTop) {
    expect_level("sport_4500_top.toml",
                 {{.share = 0.75, .places = {.best = 2, .worst = 15}},
                  {.share = 0.9, .places = {.best = 1, .worst = 10}},
                  {.share = 1.0, .places = {.best = 1, .worst = 2}}},
                 kSportGears);
}

// The Supersport 3.6 t class's two levels, its own tractor and garage,
// the player fitting the engine, tires and final drive that pull furthest
// on the season's first track (once they own the alternatives): a new
// tractor, on its worn farm tires, is at the back of promo, whose field is
// mixed, four in ten still on farm tires; half the garage is mid-field and
// about 70 % in the top three, still on the 7.0 l. At top 60 % is at the back,
// about 75 % in the low to middle range, and a nearly or fully built
// tractor wins (the 6.06 l on puller tires). Every share is of the best
// possible tractor: the other engine's build is not bought. The rivals at
// top gear for wheel speed; the player may choose any pulling gear.
constexpr Gears kSupersportGears{.lowest = 3, .highest = 6};

TEST(RivalDifficulty, ANewSupersportTractorIsAtTheBackOfPromoAndSeventyPercentIsInTheTopThree) {
    expect_level("supersport_3600_promo.toml",
                 {{.share = 0.0, .places = {.best = 8, .worst = 14}},
                  {.share = 0.5, .places = {.best = 1, .worst = 10}},
                  {.share = 0.7, .places = {.best = 1, .worst = 3}}},
                 Gears{.lowest = 2, .highest = 6});
}

// At top four front runners are as strong as a fully built tractor on a
// good day, so 90 % of the garage is on the podium, not always in the top
// two (owner: the title season won with some 2nds and a 3rd or two).
TEST(RivalDifficulty, OnlyANearlyFullyBuiltSupersportTractorWinsAtTop) {
    expect_level("supersport_3600_top.toml",
                 {{.share = 0.6, .places = {.best = 7, .worst = 15}},
                  {.share = 0.75, .places = {.best = 4, .worst = 14}},
                  {.share = 0.9, .places = {.best = 1, .worst = 3}},
                  {.share = 1.0, .places = {.best = 1, .worst = 2}}},
                 kSupersportGears);
}

// The Supersport 4.5 t class's two levels, as the 3.6 t's: its own
// tractor and garage (the engine and final drive chosen for the day), all
// on puller tires. A new tractor is at the back of promo, half its garage
// in the top five (promo is the easier level: owner) and about 70 % in the top three; at top 60 %
// is at the back, about 75 % in the low to middle range, and a nearly or fully built tractor wins.
TEST(RivalDifficulty, ANewSupersport45TractorIsAtTheBackOfPromoAndSeventyPercentIsInTheTopThree) {
    expect_level("supersport_4500_promo.toml",
                 {{.share = 0.0, .places = {.best = 8, .worst = 14}},
                  {.share = 0.5, .places = {.best = 1, .worst = 5}},
                  {.share = 0.7, .places = {.best = 1, .worst = 3}}},
                 kSupersportGears);
}

TEST(RivalDifficulty, OnlyANearlyFullyBuiltSupersport45TractorIsOnThePodiumAtTop) {
    expect_level("supersport_4500_top.toml",
                 {{.share = 0.6, .places = {.best = 5, .worst = 15}},
                  // The intercooler's ice tank (bought by then: its three
                  // levels round up) and the puller tires cut for the
                  // heavier tractor lift it to the podium at an event now
                  // and then, even a win on the watered start, wet only
                  // where a tractor gets its sled going.
                  {.share = 0.75, .places = {.best = 1, .worst = 14}},
                  // Behind the front runners now and then: they are nearly or
                  // fully built.
                  {.share = 0.9, .places = {.best = 1, .worst = 3}},
                  {.share = 1.0, .places = {.best = 1, .worst = 2}}},
                 kSupersportGears);
}

// `puller` with its gear, throttle, weights and engine set right for `sled`.
Puller set_right(Puller puller, const sled::Params& sled, const track::Params& track,
                 const run::Rules& rules) {
    const auto trial = best_gear_trial(puller, sled, track, kSupersportGears.lowest,
                                       kSupersportGears.highest, rules);
    if (!trial) {
        throw std::runtime_error("the gear trial was refused");
    }
    puller.track_reading = 1.0;
    puller.driver.gear = trial->gear;
    puller.driver.throttle = trial->throttle;
    math::SplitMix64 unused{1};
    const auto weighed = weights_for_the_day(puller, sled, track, rules, unused);
    const auto set = weighed ? engine_for_the_day(*weighed, sled, track, rules, unused) : weighed;
    if (!set) {
        throw std::runtime_error("the day's setup was refused");
    }
    return *set;
}

double reached_m(const Puller& puller, const sled::Params& sled, const track::Params& track,
                 const run::Rules& rules) {
    const auto pull = run_pull(puller, sled, track, rules);
    if (!pull) {
        throw std::runtime_error("the pull was refused");
    }
    return pull->distance_m;
}

// How far the best of the field's first tier pulls `sled`, each set right.
double front_runners_reach_m(const data::EventDefinition& e, std::uint64_t seed,
                             const sled::Params& sled, const track::Params& track,
                             const run::Rules& rules) {
    const auto field = generate(e.reference, e.variation, e.class_rules, e.game.pullers, seed);
    if (!field) {
        throw std::runtime_error("the field was refused");
    }
    double best_m = 0.0;
    for (int i = field->count - e.variation.tiers[0].count; i < field->count; ++i) {
        const Puller rival =
            set_right(field->pullers.at(static_cast<std::size_t>(i)), sled, track, rules);
        best_m = std::max(best_m, reached_m(rival, sled, track, rules));
    }
    return best_m;
}

// The Supersport 4.5 t top's front runners leave a fully built player a
// small lead (owner: it should win most events, a slightly wrong setup may
// cost the win): on every track of the season, on a sled nobody full-pulls,
// everyone set up right, the player is no more than 2.5 m ahead of
// the best of them, and a gear too low puts it behind that one.
TEST(RivalDifficulty, TheSupersport45TopsFrontRunnersPunishAWrongGear) {
    constexpr double kMostLead_m = 2.5;
    constexpr double kMostBehind_m = 0.5;
    constexpr double kShortOfTheLine_m = 112.0;
    constexpr int kSledSteps = 3;
    constexpr int kMostSledSteps = 60;
    const data::SeasonDefinition d = season_named("supersport_4500_top.toml");
    const data::EventDefinition& e = d.event;
    ASSERT_EQ(e.variation.tier_count, 1U);
    const garage::Catalogue& catalogue = d.garage.catalogue;
    const auto built = garage::equipped(e.reference.tractor, catalogue,
                                        share_up(catalogue, 1.0, best_route(d, kSupersportGears)));
    if (!built) {
        FAIL() << "the fully built tractor was refused";
    }
    Puller player = e.reference;
    player.tractor = *built;
    std::set<std::tuple<double, double, double, double>> grounds;
    for (const data::SeasonRound& round : d.rounds) {
        const track::Params& ground = round.track.ground;
        if (!grounds
                 .insert({ground.soil.clay_fraction, ground.soil.moisture, ground.soil.compaction,
                          ground.grip_scale})
                 .second) {
            continue;
        }
        const Venue venue = data::venue(e.sled, round.track);
        const run::Rules rules = trial_pull_rules(e.rules, venue, e.rules.pull_off_full_pull_m);
        sled::Params sled = venue.sled;
        Puller right = set_right(player, sled, venue.track, rules);
        double right_m = reached_m(right, sled, venue.track, rules);
        for (int steps = kSledSteps; right_m >= kShortOfTheLine_m && steps <= kMostSledSteps;
             steps += kSledSteps) {
            sled = sled::heavier(venue.sled, steps);
            right = set_right(player, sled, venue.track, rules);
            right_m = reached_m(right, sled, venue.track, rules);
        }
        ASSERT_LT(right_m, kShortOfTheLine_m) << round.name << ": still a full pull";
        ASSERT_GT(right.driver.gear, kSupersportGears.lowest) << round.name;
        // Only the gear wrong: the throttle, weights and engine as set.
        Puller low_gear = right;
        --low_gear.driver.gear;
        const double low_gear_m = reached_m(low_gear, sled, venue.track, rules);
        for (const std::uint64_t seed : kSeeds) {
            const double best_m = front_runners_reach_m(e, seed, sled, venue.track, rules);
            EXPECT_LT(right_m - best_m, kMostLead_m) << round.name << ", seed " << seed;
            EXPECT_GT(right_m - best_m, -kMostBehind_m) << round.name << ", seed " << seed;
            EXPECT_LT(low_gear_m, best_m) << round.name << ", seed " << seed;
        }
    }
}

// A fully built player set up right wins most of the top's events, not all
// (owner; about 8 in 10 over more seeds): every event of the season, each
// on a field of its own.
TEST(RivalDifficulty, AFullyBuiltSupersport45TractorWinsMostTopEventsNotAll) {
    constexpr double kFewestWon = 0.6;
    constexpr double kMostWon = 0.95;
    const data::SeasonDefinition d = season_named("supersport_4500_top.toml");
    const data::EventDefinition& e = d.event;
    const garage::Catalogue& catalogue = d.garage.catalogue;
    const auto built = garage::equipped(e.reference.tractor, catalogue,
                                        share_up(catalogue, 1.0, best_route(d, kSupersportGears)));
    if (!built) {
        FAIL() << "the fully built tractor was refused";
    }
    int wins = 0;
    int events = 0;
    for (const std::uint64_t seed : {std::uint64_t{1}, std::uint64_t{2}}) {
        for (std::size_t r = 0; r < d.rounds.size(); ++r) {
            const std::optional<LiveSeason> created =
                LiveSeason::create(e.rules, e.reference, e.variation, e.class_rules, e.pull_to_pull,
                                   d.points, e.game.pullers, static_cast<int>(d.rounds.size()),
                                   seed + (1000 * r), e.game.season_guests());
            if (!created) {
                FAIL() << "the season was refused";
            }
            const auto season = std::make_unique<LiveSeason>(*created);
            const Venue day = data::venue(e.sled, d.rounds[r].track);
            Puller player = season->player();
            player.tractor = *built;
            player = set_right(player, day.sled, day.track,
                               trial_pull_rules(e.rules, day, e.rules.full_pull_m));
            wins += played_place(d, *season, day, player, kSupersportGears) == 1 ? 1 : 0;
            ++events;
        }
    }
    EXPECT_GE(wins, kFewestWon * events) << wins << " of " << events;
    EXPECT_LE(wins, kMostWon * events) << wins << " of " << events;
}

// The Pro Stock class's two levels, as the Supersport 4.5 t's: its own
// tractor and garage (the final drive chosen for the day), all on cut
// radials. A new tractor is in the back half of promo (its weights fixed
// on the plate just behind the rear axle cost it little), half its garage on the
// podium (the promo field is weaker: a player is promoted about half
// built, owner) and 70 % in the top three; at top 60 % is at the back,
// about 75 % in the low to middle range, and a nearly or fully built
// tractor wins.
TEST(RivalDifficulty, ANewProStockTractorIsAtTheBackOfPromoAndSeventyPercentIsInTheTopThree) {
    expect_level("pro_stock_promo.toml",
                 {{.share = 0.0, .places = {.best = 7, .worst = 14}},
                  {.share = 0.5, .places = {.best = 1, .worst = 3}},
                  {.share = 0.7, .places = {.best = 1, .worst = 3}}},
                 kSupersportGears);
}

TEST(RivalDifficulty, OnlyANearlyFullyBuiltProStockTractorWinsAtTop) {
    expect_level("pro_stock_top.toml",
                 {{.share = 0.6, .places = {.best = 7, .worst = 15}},
                  {.share = 0.75, .places = {.best = 2, .worst = 14}},
                  {.share = 0.9, .places = {.best = 1, .worst = 2}},
                  {.share = 1.0, .places = {.best = 1, .worst = 2}}},
                 kSupersportGears);
}

// The Super Stock class's two levels, as the Pro Stock's: a new tractor, on
// one turbo stage, is in the back half of promo and half its garage wins
// there; at top 60 % is at the back, 75 % in the middle, and a nearly or
// fully built tractor is on the podium.
TEST(RivalDifficulty, ANewSuperStockTractorIsAtTheBackOfPromoAndHalfBuiltWins) {
    expect_level("super_stock_promo.toml",
                 {{.share = 0.0, .places = {.best = 8, .worst = 14}},
                  {.share = 0.5, .places = {.best = 1, .worst = 3}},
                  {.share = 0.7, .places = {.best = 1, .worst = 2}}},
                 kSupersportGears);
}

TEST(RivalDifficulty, OnlyANearlyFullyBuiltSuperStockTractorWinsAtTop) {
    expect_level("super_stock_top.toml",
                 {{.share = 0.6, .places = {.best = 11, .worst = 15}},
                  {.share = 0.75, .places = {.best = 4, .worst = 11}},
                  {.share = 0.9, .places = {.best = 1, .worst = 4}},
                  {.share = 1.0, .places = {.best = 1, .worst = 3}}},
                 kSupersportGears);
}

// The Super Stock's scripted drivers ease off against wheelspin only where
// it costs them little: a tractor held at full throttle, as a player may,
// gains little on the same one driven as the rivals drive, each set up
// right, on every track of the season.
void expect_full_throttle_gains_little(const char* file, double share) {
    constexpr double kMostGain_m = 1.0;
    constexpr double kShortOfTheLine_m = 112.0;
    constexpr int kSledSteps = 3;
    constexpr int kMostSledSteps = 60;
    const data::SeasonDefinition d = season_named(file);
    const data::EventDefinition& e = d.event;
    const garage::Catalogue& catalogue = d.garage.catalogue;
    const auto built =
        garage::equipped(e.reference.tractor, catalogue,
                         share_up(catalogue, share, best_route(d, kSupersportGears)));
    if (!built) {
        FAIL() << file << ": the tractor was refused";
    }
    Puller easing = e.reference;
    easing.tractor = *built;
    Puller floored = easing;
    floored.driver.spin_ease_slip = 0.0;
    std::set<std::tuple<double, double, double, double>> grounds;
    for (const data::SeasonRound& round : d.rounds) {
        const track::Params& ground = round.track.ground;
        if (!grounds
                 .insert({ground.soil.clay_fraction, ground.soil.moisture, ground.soil.compaction,
                          ground.grip_scale})
                 .second) {
            continue;
        }
        const Venue venue = data::venue(e.sled, round.track);
        const run::Rules rules = trial_pull_rules(e.rules, venue, e.rules.pull_off_full_pull_m);
        sled::Params sled = venue.sled;
        const auto furthest_m = [&](const Puller& puller) {
            return reached_m(set_right(puller, sled, venue.track, rules), sled, venue.track, rules);
        };
        double floored_m = furthest_m(floored);
        for (int steps = kSledSteps; floored_m >= kShortOfTheLine_m && steps <= kMostSledSteps;
             steps += kSledSteps) {
            sled = sled::heavier(venue.sled, steps);
            floored_m = furthest_m(floored);
        }
        ASSERT_LT(floored_m, kShortOfTheLine_m)
            << file << ", " << round.name << ": still a full pull";
        EXPECT_LT(floored_m - furthest_m(easing), kMostGain_m)
            << file << ", share " << share << ", " << round.name;
    }
}

TEST(RivalDifficulty, FullThrottleGainsLittleOnTheSuperStocksPromoRivals) {
    expect_full_throttle_gains_little("super_stock_promo.toml", 0.5);
}

TEST(RivalDifficulty, FullThrottleGainsLittleOnTheSuperStocksTopRivals) {
    expect_full_throttle_gains_little("super_stock_top.toml", 1.0);
}

// A new tractor is at the back, but it pulls: on every track of its class's
// first season, in its best gear, it gets the 15 t sled well going. (On
// its farm drawbar and worn tires a new standard tractor once could not
// move it at all; the class's sled starts its box at the back for that.)
TEST(RivalDifficulty, ANewTractorGetsTheSledGoingOnEveryTrack) {
    constexpr double kWellGoing_m = 40.0;
    for (const char* file :
         {"standard_3500.toml", "club_season.toml", "sport_2500_promo.toml",
          "sport_4500_promo.toml", "supersport_3600_promo.toml", "supersport_4500_promo.toml",
          "pro_stock_promo.toml", "super_stock_promo.toml"}) {
        const data::SeasonDefinition d = season_named(file);
        const data::EventDefinition& e = d.event;
        const std::optional<vehicle::Params> fresh = garage::equipped(
            e.reference.tractor, d.garage.catalogue, garage::new_career(d.garage.catalogue));
        if (!fresh) {
            FAIL() << file << ": the new tractor was refused";
        }
        std::set<std::tuple<double, double, double, double>> grounds;
        for (const data::SeasonRound& round : d.rounds) {
            const track::Params& ground = round.track.ground;
            if (!grounds
                     .insert({ground.soil.clay_fraction, ground.soil.moisture,
                              ground.soil.compaction, ground.grip_scale})
                     .second) {
                continue;
            }
            const Venue venue = data::venue(e.sled, round.track);
            Puller puller = e.reference;
            puller.tractor = *fresh;
            const std::optional<GearTrial> trial = best_gear_trial(
                puller, venue.sled, venue.track, e.variation.lowest_gear, e.variation.highest_gear,
                trial_pull_rules(e.rules, venue, e.rules.full_pull_m));
            if (!trial) {
                FAIL() << file << ", " << round.name << ": the trial was refused";
            }
            EXPECT_GT(trial->distance_m, kWellGoing_m) << file << ", " << round.name;
        }
    }
}

// A field in tiers (the Pro Stock top) finishes in about the tiers'
// order: over a season's events on a few seeds, the four front runners
// (the field's last pullers) place higher on average than the three in the
// subtop, and those higher than the rest. The guests and the player's
// place (puller 0, pulled here as a scripted rival) are left out.
TEST(RivalDifficulty, TheProStockTopFinishesInItsTiersOrder) {
    const data::SeasonDefinition d = season_named("pro_stock_top.toml");
    const data::EventDefinition& e = d.event;
    ASSERT_EQ(e.variation.tier_count, 2U);
    const int front = e.variation.tiers[0].count;
    const int subtop = e.variation.tiers[1].count;
    const int pullers = e.pullers;
    const Guests guests = e.game.season_guests();
    // Summed places and how many, per tier: the front runners, the subtop, the rest.
    std::array<double, 3> sum{};
    std::array<int, 3> n{};
    for (const std::uint64_t seed : kSeeds) {
        const auto field = generate(e.reference, e.variation, e.class_rules, pullers, seed);
        const auto pool = guest_pool(e.reference, guests, e.class_rules, seed);
        if (!field || !pool) {
            ADD_FAILURE() << "the field was refused";
            return;
        }
        for (std::size_t r = 0; r < d.rounds.size(); ++r) {
            const int number = static_cast<int>(r);
            const std::uint64_t event_seed = field::event_seed(seed, number);
            const std::array<int, kMaxGuests> chosen = guests_at(seed, number, guests);
            const Field today =
                with_guests(*field, *pool,
                            std::span{chosen.data(), static_cast<std::size_t>(guests.per_event)});
            const auto order = event::running_order(today.count, event_seed, guests.per_event);
            std::optional<PlayedEvent> played = play_event(
                e.rules, data::venue(e.sled, d.rounds[r].track), today, e.variation, e.pull_to_pull,
                std::span{order.data(), static_cast<std::size_t>(today.count)}, event_seed + 1,
                guests.per_event);
            if (!played) {
                ADD_FAILURE() << "the event was refused";
                return;
            }
            for (const event::Standing& st : played->event.standings()) {
                if (st.puller == 0 || st.puller >= pullers) {
                    continue;
                }
                std::size_t tier = 2;
                if (st.puller >= pullers - front) {
                    tier = 0;
                } else if (st.puller >= pullers - front - subtop) {
                    tier = 1;
                }
                sum.at(tier) += static_cast<double>(st.place);
                ++n.at(tier);
            }
        }
    }
    const double front_place = sum[0] / static_cast<double>(n[0]);
    const double subtop_place = sum[1] / static_cast<double>(n[1]);
    const double rest_place = sum[2] / static_cast<double>(n[2]);
    EXPECT_LT(front_place, subtop_place);
    EXPECT_LT(subtop_place, rest_place);
}

}  // namespace
}  // namespace tp::field
