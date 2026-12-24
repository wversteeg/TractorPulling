#include "tp/data/season/season_loader.hpp"

#include "tp/core/field/play.hpp"
#include "tp/core/garage/garage.hpp"
#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/math/random.hpp"
#include "tp/core/season/season.hpp"
#include "tp/core/vehicle/tuning.hpp"
#include "tp/core/vehicle/vehicle.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tp::data {
namespace {

const std::filesystem::path kSeasons = std::filesystem::path{TP_DATA_DIR} / "seasons";

constexpr std::string_view kTwoEvents = R"(
[season]
event = "../events/club_pull.toml"
seed = 7
points = [20, 17, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3]
prize_money_eur = [700, 500, 400]
garage = "../garages/ntto_standard_3500.toml"

[[season.events]]
name = "Clay-sand"
track = "../tracks/ideal_clay_sand.toml"

[[season.events]]
name = "Covered heavy clay"
track = "../tracks/covered_heavy_clay.toml"
)";

std::string with(std::string_view from, std::string_view to) {
    std::string text{kTwoEvents};
    const auto pos = text.find(from);
    EXPECT_NE(pos, std::string::npos) << "test bug: '" << from << "' not found";
    if (pos != std::string::npos) {
        text.replace(pos, from.size(), to);
    }
    return text;
}

std::string error_of(std::string_view text) {
    const auto result = parse_season(text, "season.toml", kSeasons);
    EXPECT_FALSE(result.ok());
    return result.ok() ? std::string{} : result.error().message;
}

TEST(SeasonLoader, LoadsTheShippedSeason) {
    const auto result = load_season(kSeasons / "club_season.toml");
    ASSERT_TRUE(result.ok()) << result.error().message;
    const SeasonDefinition& season = result.value();
    EXPECT_EQ(season.rounds.size(), 10U);
    EXPECT_EQ(season.event.pullers, 15);
    EXPECT_EQ(season.points.places, 15);
    EXPECT_EQ(season::points_for(season.points, 1), 20);
    EXPECT_EQ(season::points_for(season.points, 2), 17);
    EXPECT_EQ(season::points_for(season.points, 3), 15);
    EXPECT_EQ(season::points_for(season.points, 4), 14);
    EXPECT_EQ(season.rounds.front().name, "Spring opener, watered start");
    ASSERT_EQ(season.prize_money_eur.size(), 10U);
    EXPECT_EQ(season.prize_money_eur.front(), 1500);
    ASSERT_EQ(season.season_prize_eur.size(), 15U);
    EXPECT_EQ(season.season_prize_eur.front(), 2250);
    EXPECT_EQ(season.garage.catalogue.count, 6U);
    EXPECT_EQ(season.garage.texts.size(), 6U);
    EXPECT_EQ(season.garage.texts.front().name, "Injection pump");
    EXPECT_EQ(season.garage.catalogue.start_money_eur, 1000);
    EXPECT_TRUE(season.crew_advice);
}

// The crew chief says what to try unless the season says not to: only
// Pro Stock's and Super Stock's top levels, whose teams find their own
// (their promo still teaches the settings).
TEST(SeasonLoader, ReadsWhetherTheCrewChiefAdvises) {
    const auto top = load_season(kSeasons / "supersport_4500_top.toml");
    ASSERT_TRUE(top.ok()) << top.error().message;
    EXPECT_TRUE(top.value().crew_advice);
    const auto pro_promo = load_season(kSeasons / "pro_stock_promo.toml");
    ASSERT_TRUE(pro_promo.ok()) << pro_promo.error().message;
    EXPECT_TRUE(pro_promo.value().crew_advice);
    const auto pro_top = load_season(kSeasons / "pro_stock_top.toml");
    ASSERT_TRUE(pro_top.ok()) << pro_top.error().message;
    EXPECT_FALSE(pro_top.value().crew_advice);
    const auto super_promo = load_season(kSeasons / "super_stock_promo.toml");
    ASSERT_TRUE(super_promo.ok()) << super_promo.error().message;
    EXPECT_TRUE(super_promo.value().crew_advice);
    const auto super_top = load_season(kSeasons / "super_stock_top.toml");
    ASSERT_TRUE(super_top.ok()) << super_top.error().message;
    EXPECT_FALSE(super_top.value().crew_advice);
    const auto quiet =
        parse_season(with("seed = 7", "crew_advice = false\nseed = 7"), "season.toml", kSeasons);
    ASSERT_TRUE(quiet.ok()) << quiet.error().message;
    EXPECT_FALSE(quiet.value().crew_advice);
    EXPECT_NE(error_of(with("seed = 7", "crew_advice = 1\nseed = 7"))
                  .find("season.crew_advice: must be true or false"),
              std::string::npos);
}

// Each event's size, time of day and weather: a sunny club event in the day
// when the file says nothing, the names it gives otherwise; other names are
// errors.
TEST(SeasonLoader, ReadsEachEventsSizeAndTime) {
    const auto plain = parse_season(kTwoEvents, "season.toml", kSeasons);
    ASSERT_TRUE(plain.ok()) << plain.error().message;
    EXPECT_EQ(plain.value().rounds[0].size, EventSize::kClub);
    EXPECT_EQ(plain.value().rounds[0].time_of_day, TimeOfDay::kDay);
    EXPECT_EQ(plain.value().rounds[0].weather, Weather::kSunny);
    const auto dressed =
        parse_season(with("name = \"Clay-sand\"\n",
                          "name = \"Clay-sand\"\nsize = \"big\"\ntime = \"evening\"\n"
                          "weather = \"overcast\"\n"),
                     "season.toml", kSeasons);
    ASSERT_TRUE(dressed.ok()) << dressed.error().message;
    EXPECT_EQ(dressed.value().rounds[0].size, EventSize::kBig);
    EXPECT_EQ(dressed.value().rounds[0].time_of_day, TimeOfDay::kEvening);
    EXPECT_EQ(dressed.value().rounds[0].weather, Weather::kOvercast);
    EXPECT_EQ(dressed.value().rounds[1].weather, Weather::kSunny);
    EXPECT_EQ(dressed.value().rounds[1].size, EventSize::kClub);
    EXPECT_NE(error_of(with("name = \"Clay-sand\"\n", "name = \"Clay-sand\"\nsize = \"huge\"\n"))
                  .find("season.events.size: must be \"small\", \"club\" or \"big\""),
              std::string::npos);
    EXPECT_NE(error_of(with("name = \"Clay-sand\"\n", "name = \"Clay-sand\"\ntime = \"night\"\n"))
                  .find("season.events.time"),
              std::string::npos);
    EXPECT_NE(error_of(with("name = \"Clay-sand\"\n", "name = \"Clay-sand\"\nweather = \"rain\"\n"))
                  .find(R"(season.events.weather: must be "sunny", "cloudy" or "overcast")"),
              std::string::npos);
    // A name of the wrong type is no name either.
    EXPECT_NE(error_of(with("name = \"Clay-sand\"\n", "name = \"Clay-sand\"\nsize = 3\n"))
                  .find("season.events.size"),
              std::string::npos);
    EXPECT_NE(error_of(with("name = \"Clay-sand\"\n", "name = \"Clay-sand\"\ntime = true\n"))
                  .find("season.events.time"),
              std::string::npos);
    // The shipped season mixes them.
    const auto club = load_season(kSeasons / "club_season.toml");
    ASSERT_TRUE(club.ok()) << club.error().message;
    EXPECT_EQ(club.value().rounds.front().size, EventSize::kClub);
    EXPECT_EQ(club.value().rounds.back().size, EventSize::kBig);
    EXPECT_EQ(club.value().rounds.back().time_of_day, TimeOfDay::kEvening);
    EXPECT_EQ(club.value().rounds.back().weather, Weather::kSunny);
    // The rainy day's event pulls under a grey sky, on its covered track.
    EXPECT_EQ(club.value().rounds[2].weather, Weather::kOvercast);
    EXPECT_EQ(name_of(EventSize::kSmall), "small");
    EXPECT_EQ(name_of(TimeOfDay::kSunset), "sunset");
    EXPECT_EQ(name_of(Weather::kCloudy), "cloudy");
}

// A season without a season prize pays only its events.
TEST(SeasonLoader, TheSeasonPrizeIsOptional) {
    const auto result = parse_season(kTwoEvents, "season.toml", kSeasons);
    ASSERT_TRUE(result.ok()) << result.error().message;
    EXPECT_TRUE(result.value().season_prize_eur.empty());
    const auto with_prize = parse_season(
        with("prize_money_eur = [700, 500, 400]\n",
             "prize_money_eur = [700, 500, 400]\nseason_prize_eur = [2100, 1500, 350]\n"),
        "season.toml", kSeasons);
    ASSERT_TRUE(with_prize.ok()) << with_prize.error().message;
    EXPECT_EQ(with_prize.value().season_prize_eur, (std::vector<std::int64_t>{2100, 1500, 350}));
}

TEST(SeasonLoader, RejectsNonsense) {
    EXPECT_NE(error_of(with("points = [20, 17", "points = [17, 20"))
                  .find("season.points: must be >= 0, never more for a lower place"),
              std::string::npos);
    EXPECT_NE(error_of(with("points = [20,", "points = [20.5,"))
                  .find("season.points: must be whole numbers"),
              std::string::npos);
    EXPECT_NE(error_of(with("name = \"Clay-sand\"\n", ""))
                  .find("season.events: every event needs a name and a track"),
              std::string::npos);
    EXPECT_NE(error_of(with("ideal_clay_sand.toml", "missing.toml")).find("cannot open file"),
              std::string::npos);
    EXPECT_NE(error_of(with("seed = 7", "seed = -7")).find("season.seed: must not be negative"),
              std::string::npos);
    for (const char* prizes : {"[700, 800, 400]", "[700, 500.5, 400]", "[700, 500, -1]"}) {
        EXPECT_NE(error_of(with("[700, 500, 400]", prizes)).find("season.prize_money_eur"),
                  std::string::npos)
            << prizes;
    }
    for (const char* prizes : {"[700, 800]", "[700.5]", "[-1]", "\"many\""}) {
        EXPECT_NE(
            error_of(with("prize_money_eur = [700, 500, 400]\n",
                          std::string{"prize_money_eur = [700, 500, 400]\nseason_prize_eur = "} +
                              prizes + "\n"))
                .find("season.season_prize_eur"),
            std::string::npos)
            << prizes;
    }
    EXPECT_NE(error_of(with("garage = \"../garages/ntto_standard_3500.toml\"\n", ""))
                  .find("season.garage"),
              std::string::npos);
}

// Two events, played as tp_pull season plays them: every event scores the
// table's points once, the champion has the most, and the same file gives
// the same season to the last bit.
TEST(ShippedSeason, TwoEventsScoreAndReplay) {
    const auto loaded = parse_season(kTwoEvents, "season.toml", kSeasons);
    ASSERT_TRUE(loaded.ok()) << loaded.error().message;
    const SeasonDefinition& season = loaded.value();
    const EventDefinition& base = season.event;
    const auto field = field::generate(base.reference, base.variation, base.class_rules,
                                       base.pullers, season.seed);
    auto championship = season::Championship::create(season.points, base.pullers);
    if (!field || !championship) {
        FAIL() << "the field or championship";
    }
    hash::Fnv1a hash;
    std::uint64_t number = 0;
    for (const SeasonRound& round : season.rounds) {
        const std::uint64_t event_seed = math::SplitMix64{season.seed + number++}.next();
        const auto order = event::running_order(base.pullers, event_seed);
        const field::Venue venue{.track = round.track.ground,
                                 .sled = sled::with_conditions(base.sled, round.track.sled),
                                 .max_duration_s = round.track.rules.max_duration_s,
                                 .lane_width_m = round.track.rules.lane_width_m};
        const auto played = field::play_event(
            base.rules, venue, *field, base.variation, base.pull_to_pull,
            std::span{order.data(), static_cast<std::size_t>(base.pullers)}, event_seed + 1);
        if (!played) {
            FAIL() << round.name;
        }
        for (const field::LogEntry& entry : played->entries()) {
            hash.add(entry.reached_m);
        }
        event::Event ev = played->event;
        ASSERT_TRUE(championship->add(ev.standings()));
    }
    const auto standings = championship->standings();
    const int awarded =
        std::accumulate(standings.begin(), standings.end(), 0,
                        [](int sum, const season::Standing& s) { return sum + s.points; });
    int table_total = 0;
    for (int place = 1; place <= base.pullers; ++place) {
        table_total += season::points_for(season.points, place);
    }
    // Pullers sharing a place both score it, so ties only add points.
    EXPECT_GE(awarded, 2 * table_total);
    EXPECT_LT(awarded, 2 * table_total + 20);
    EXPECT_EQ(standings[0].place, 1);
    EXPECT_GE(standings[0].points, standings[1].points);
    EXPECT_EQ(hash.value(), 0xa05c51ea9d893330ULL);
}

// In every class the hitch is set per pull once a drawbar above the farm
// one is bought: a new career's tractor has one hole (its farm drawbar at
// the tractor's lowest hole), and with every drawbar bought its top hole
// stands above the lowest (P-17). The game shows the hitch as fixed only
// with the one hole.
TEST(ShippedSeason, ABoughtDrawbarMakesTheHitchAdjustableInEveryClass) {
    for (const char* file :
         {"standard_3500.toml", "sport_2500_promo.toml", "sport_4500_promo.toml"}) {
        const auto season = load_season(kSeasons / file);
        ASSERT_TRUE(season.ok()) << season.error().message;
        const garage::Catalogue& catalogue = season.value().garage.catalogue;
        const vehicle::Params& base = season.value().event.reference.tractor;
        garage::Career career = garage::new_career(catalogue);
        const std::optional<vehicle::Params> stock = garage::equipped(base, catalogue, career);
        if (!stock) {
            FAIL() << file << ": the stock tractor was refused";
        }
        const chassis::Params& farm = stock.value().chassis;
        EXPECT_EQ(farm.hitch_min_height_m, 0.40) << file;
        EXPECT_EQ(farm.hitch_height_m, farm.hitch_min_height_m)
            << file << ": one hole on the farm drawbar";
        for (std::size_t i = 0; i < catalogue.count; ++i) {
            career.levels.at(i) = static_cast<int>(catalogue.upgrades.at(i).level_count) - 1;
        }
        const std::optional<vehicle::Params> built = garage::equipped(base, catalogue, career);
        if (!built) {
            FAIL() << file << ": the built tractor was refused";
        }
        const chassis::Params& pulling = built.value().chassis;
        EXPECT_GT(pulling.hitch_height_m, pulling.hitch_min_height_m)
            << file << ": holes to choose from";
    }
}

// Every tractor a garage can build stays a valid tractor however the
// puller sets it before a pull: on each of its choices' alternatives, every
// part at its top level, its weights all back (the most on the rear tires)
// and its rear tires at their softest. A setup the game offers must never
// be refused at the start of a run (vehicle::validate: the rear tires
// squashed flat).
TEST(ShippedSeason, EveryGarageSetupIsAValidTractor) {
    const std::filesystem::path seasons = std::filesystem::path{TP_DATA_DIR} / "seasons";
    int checked = 0;
    for (const auto& file : std::filesystem::directory_iterator{seasons}) {
        const auto loaded = load_season(file.path());
        ASSERT_TRUE(loaded.ok()) << loaded.error().message;
        const SeasonDefinition& d = loaded.value();
        const garage::Catalogue& catalogue = d.garage.catalogue;
        garage::Career built = garage::new_career(catalogue);
        built.owned.fill(std::numeric_limits<std::uint8_t>::max());
        for (std::size_t i = 0; i < catalogue.count; ++i) {
            built.levels.at(i) = static_cast<int>(catalogue.upgrades.at(i).level_count) - 1;
        }
        std::vector<garage::Career> setups{garage::new_career(catalogue)};
        for (std::size_t c = 0; c < catalogue.choice_count; ++c) {
            for (std::size_t a = 0; a < catalogue.choices.at(c).alternative_count; ++a) {
                garage::Career career = built;
                career.fitted.at(c) = static_cast<int>(a);
                setups.push_back(career);
            }
        }
        for (const garage::Career& career : setups) {
            const auto tractor = garage::equipped(d.event.reference.tractor, catalogue, career);
            ASSERT_TRUE(tractor.has_value()) << file.path().filename();
            vehicle::Tuning tuning = vehicle::as_built(*tractor);
            tuning.ballast_position = 0.0;
            tuning.rear_tire_pressure_bar = tractor->rear_tire.pressure.min_bar;
            EXPECT_EQ(vehicle::validate(vehicle::tuned(*tractor, tuning)), std::nullopt)
                << file.path().filename();
            ++checked;
        }
    }
    EXPECT_GT(checked, 0);
}

}  // namespace
}  // namespace tp::data
